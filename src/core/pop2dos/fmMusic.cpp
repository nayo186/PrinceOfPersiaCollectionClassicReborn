#include "core/pop2dos/fmMusic.h"

#include <cstring>

#include "opl3.h"

namespace pop2dos {

namespace {
// Where MSB_PRO.DRV keeps its tables (loaded at offset 0 of its segment)
constexpr size_t kFnumbers = 0x14F;
constexpr size_t kSlots = 0x2B6;
constexpr size_t kPercussionSlot = 0x2DE;
constexpr size_t kPercussionVoice = 0x2E4;
constexpr size_t kPercussionBit = 0x2EA;
constexpr size_t kBendRange = 0x334;
constexpr size_t kDriverSize = 0x335;
constexpr char kDriverName[] = "Sound Blaster Pro";

constexpr int kVoices = 9;          // +0x2af: always 9 (no rhythm mode)
constexpr int kPresetSize = 16;
constexpr uint8_t kKeyOn = 0x20;
constexpr uint8_t kSilent = 0x80;   // a channel's bit in DS:2073
// The game's own system exclusive messages: 00 00 34 (its maker), the card
// (0: all; 0x21 the Sound Blaster Pro), a command and its data
constexpr uint8_t kMaker = 0x34;
constexpr uint8_t kThisCard = 0x21;
} // namespace

FmMusic::FmMusic() : chip_(new opl3_chip()) {}

FmMusic::~FmMusic() = default;

bool FmMusic::load(const std::vector<uint8_t>& driver, const std::vector<uint8_t>& presets)
{
    if (driver.size() < kDriverSize || std::memcmp(driver.data(), kDriverName, sizeof kDriverName - 1) != 0 ||
        presets.empty() || presets.size() < 1 + size_t(presets[0]) * kPresetSize)
        return false;
    std::lock_guard<std::mutex> lock(mutex_);
    for (size_t i = 0; i < fnumbers_.size(); ++i)
        fnumbers_[i] = uint16_t(driver[kFnumbers + i * 2] | (driver[kFnumbers + i * 2 + 1] << 8));
    for (size_t i = 0; i < slots_.size(); ++i)
        slots_[i] = driver[kSlots + i];
    for (size_t i = 0; i < percussionSlot_.size(); ++i) {
        percussionSlot_[i] = driver[kPercussionSlot + i];
        percussionVoice_[i] = driver[kPercussionVoice + i];
        percussionBit_[i] = driver[kPercussionBit + i];
    }
    bendRange_ = driver[kBendRange];
    // The game's table of channels (DS:2073): each to itself
    for (size_t i = 0; i < channelMap_.size(); ++i)
        channelMap_[i] = uint8_t(i);
    OPL3_Reset(chip_.get(), kRate);
    registers_.fill(0);
    // Function 1 (0339): the chip's test register, rhythm off, waveforms on
    write(0x01, 0x00);
    write(0xBD, 0x00);
    write(0x01, 0x20);
    // Function 6 (04e2): the instruments, then the channels' programs
    presets_.assign(presets.begin() + 1, presets.begin() + 1 + size_t(presets[0]) * kPresetSize);
    reset();
    // Function 5 (0449) with 15, the game's full volume: no level is raised
    // above the instruments' own
    loaded_ = true;
    return true;
}

void FmMusic::play(const util::MidiSong* song, bool loops, double fromMs)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (!loaded_)
        return;
    // 2129:2df0: the channels' silences undone (where they go stays), the
    // flag cleared, the driver reset (function 4)
    for (uint8_t& entry : channelMap_)
        entry &= 0x0F;
    skipChannel15_ = false;
    reset();
    song_ = song;
    loops_ = loops;
    nextMessage_ = 0;
    timeMs_ = 0;
    if (song_ == nullptr || fromMs <= 0)
        return;
    while (nextMessage_ < song_->messages.size() && song_->messages[nextMessage_].timeMs < fromMs) {
        const util::MidiMessage& message = song_->messages[nextMessage_++];
        if ((message.status & 0xF0) != 0x90 && (message.status & 0xF0) != 0x80)
            send(message);
    }
    timeMs_ = fromMs;
}

bool FmMusic::playing(const util::MidiSong* song)
{
    std::lock_guard<std::mutex> lock(mutex_);
    return song != nullptr && song_ == song;
}

void FmMusic::stop()
{
    std::lock_guard<std::mutex> lock(mutex_);
    song_ = nullptr;
    if (loaded_)
        reset();
}

void FmMusic::render(int16_t* stereo, int frames)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (!loaded_) {
        std::memset(stereo, 0, size_t(frames) * 2 * sizeof(int16_t));
        return;
    }
    for (int i = 0; i < frames; ++i) {
        if (song_ != nullptr) {
            while (nextMessage_ < song_->messages.size() && song_->messages[nextMessage_].timeMs <= timeMs_)
                send(song_->messages[nextMessage_++]);
            timeMs_ += 1000.0 / kRate;
            if (nextMessage_ >= song_->messages.size() && timeMs_ >= song_->lengthMs) {
                if (loops_) {
                    nextMessage_ = 0;
                    timeMs_ = 0;
                } else {
                    song_ = nullptr;
                }
            }
        }
        OPL3_Generate(chip_.get(), stereo + i * 2);
    }
}

void FmMusic::send(const util::MidiMessage& message)
{
    if (message.status == 0xF0 || message.status == 0xF7) {
        // 2129:306e: the game's own commands for this card (or all) are done
        // here; command 0 and those for other cards go to the driver
        const std::vector<uint8_t>& data = message.sysex;
        if (data.size() < 6 || data[0] != 0 || data[1] != 0 || data[2] != kMaker ||
            (data[3] != 0 && data[3] != kThisCard)) {
            systemExclusive(data);
            return;
        }
        const uint8_t command = data[4];
        const uint8_t channel = data[5] & 0x0F;
        switch (command) {
        case 0:
            systemExclusive(data);
            break;
        case 1:   // a channel silent (its notes are not played)
            channelMap_[channel] |= kSilent;
            break;
        case 2:   // heard again
            channelMap_[channel] &= uint8_t(~kSilent);
            break;
        case 3:   // played on another channel
            if (data.size() > 6)
                channelMap_[channel] = uint8_t((channelMap_[channel] & kSilent) | data[6]);
            break;
        case 4:   // each channel to itself (the first 15)
            for (size_t i = 0; i < 15; ++i)
                channelMap_[i] = uint8_t((channelMap_[i] & kSilent) | i);
            break;
        case 5: {
            // all silent (data 0) or heard; the game counts the channels with
            // the message's length
            const size_t count = data.size() < channelMap_.size() ? data.size() : channelMap_.size();
            for (size_t i = 0; i < count; ++i)
                channelMap_[i] = data[5] == 0 ? uint8_t(channelMap_[i] | kSilent)
                                              : uint8_t(channelMap_[i] & ~kSilent);
            break;
        }
        case 6:   // the channels sent to 15 are left out
            skipChannel15_ = true;
            break;
        case 7:
            skipChannel15_ = false;
            break;
        default:
            break;
        }
        return;
    }
    // A channel's message: through the table; a silent channel's notes are
    // left out, and with the flag everything sent to channel 15
    const uint8_t kind = message.status & 0xF0;
    const uint8_t entry = channelMap_[message.status & 0x0F];
    if (kind == 0x90 && (entry & kSilent) != 0)
        return;
    const int channel = entry & 0x0F;
    if (channel == 0x0F && skipChannel15_)
        return;
    switch (kind) {
    case 0x80:
        noteOff(channel, message.data1);
        break;
    case 0x90:
        noteOn(channel, message.data1, message.data2);
        break;
    case 0xB0:
        control(channel, message.data1, message.data2);
        break;
    case 0xC0:
        // 04f2: an instrument the driver has
        if (message.data1 < presets_.size() / kPresetSize)
            program_[size_t(channel)] = message.data1;
        break;
    case 0xE0:
        pitchBend(channel, message.data1, message.data2);
        break;
    default:   // aftertouch: nothing
        break;
    }
}

void FmMusic::reset()
{
    // 040e: every voice quiet (051c: frequency and key 0), each channel's
    // instrument its own number (0501), the voices free, no bend
    for (int voice = 0; voice < kVoices; ++voice) {
        write(0xA0 + voice, 0);
        write(0xB0 + voice, 0);
    }
    transpose_ = 0;
    const size_t count = presets_.size() / kPresetSize;
    for (size_t channel = 0; channel < program_.size(); ++channel)
        program_[channel] = uint8_t(channel < count ? channel : 0);
    voiceNote_.fill(0);
    voiceChannel_.fill(0);
    parameter_ = 0xFF;
    bend_.fill(0);
    bendWay_.fill(0);
}

void FmMusic::noteOn(int channel, int note, int velocity)
{
    // 054a
    if (velocity == 0) {
        noteOff(channel, note);
        return;
    }
    const size_t program = program_[size_t(channel)];
    if (program >= presets_.size() / kPresetSize)
        return;
    const uint8_t* preset = presets_.data() + program * kPresetSize;
    if (preset[0x0D] != 0) {
        percussion(preset[0x0D], preset, velocity);
        return;
    }
    // A free voice, or the note is not played
    const int voice = freeVoice();
    if (voice < 0)
        return;
    loadVoice(voice, preset, velocity);
    voiceChannel_[size_t(voice)] = uint8_t(channel);
    voiceNote_[size_t(voice)] = uint8_t(note);
    setFrequency(voice, channel, note);
}

void FmMusic::noteOff(int channel, int note)
{
    // 05ae: the voice playing it lets it go (0759)
    for (int voice = 0; voice < kVoices; ++voice)
        if (voiceNote_[size_t(voice)] == note && voiceChannel_[size_t(voice)] == channel) {
            voiceNote_[size_t(voice)] = 0;
            write(0xB0 + voice, voiceKey_[size_t(voice)] & ~kKeyOn);
            return;
        }
    // None: a percussion instrument's rhythm bit off
    const uint8_t* preset = presets_.data() + size_t(program_[size_t(channel)]) * kPresetSize;
    const uint8_t kind = preset[0x0D];
    if (kind != 0 && kind < percussionBit_.size())
        write(0xBD, registers_[0xBD] & uint8_t(~percussionBit_[kind]));
}

void FmMusic::control(int /*channel*/, int number, int value)
{
    // 060c: only the bend's range (registered parameter 0, its data entry;
    // the driver also keeps the low byte of the data, 0x26, but never uses
    // it)
    if (number == 0x64) {
        if (value == 0)
            parameter_ = 0;
        return;
    }
    if (parameter_ != 0xFF && number == 0x06)
        bendRange_ = uint8_t(value);
}

void FmMusic::pitchBend(int channel, int low, int high)
{
    // 0637: the bend in semitones (high byte) and 256ths (low byte), and
    // which way
    uint16_t amount = uint16_t(((high & 0x7F) << 7) | (low & 0x7F));
    int way = 1;
    amount = uint16_t(amount - 0x2000);
    uint16_t bend = 0;
    if (amount == 0) {
        way = 0;
    } else {
        bool full = false;
        if (int16_t(amount) < 0) {
            way = -1;
            amount = uint16_t(-int16_t(amount));
            full = amount == 0x2000;
        }
        if (full)
            bend = uint16_t(bendRange_ << 8);
        else
            bend = uint16_t((uint32_t(bendRange_ << 8) * uint16_t(amount << 3)) >> 16);
        if (way < 0)
            bend = uint16_t((bend & 0x00FF) | (uint8_t(-int8_t(bend >> 8)) << 8));
    }
    bend_[size_t(channel)] = bend;
    bendWay_[size_t(channel)] = int16_t(way);
    for (int voice = 0; voice < kVoices; ++voice)
        if (voiceNote_[size_t(voice)] != 0 && voiceChannel_[size_t(voice)] == channel)
            setFrequency(voice, channel, voiceNote_[size_t(voice)]);
}

void FmMusic::systemExclusive(const std::vector<uint8_t>& data)
{
    // 03de: 00 00 34, card 0 or 1, command 0: all the notes moved by
    // semitones (a signed 7-bit number)
    if (data.size() < 6 || data[0] != 0 || data[1] != 0 || data[2] != kMaker || data[3] > 1 || data[4] != 0)
        return;
    transpose_ = int8_t(uint8_t(data[5] << 1)) >> 1;
}

void FmMusic::loadVoice(int voice, const uint8_t* preset, int velocity)
{
    // 06ac: feedback and connection, then the two operators; the first one
    // follows the velocity only if both are heard (additive)
    write(0xC0 + voice, preset[2]);
    const bool additive = (preset[2] & 1) != 0;
    loadOperator(slots_[size_t(voice) * 2], preset + 3, additive, velocity);
    loadOperator(slots_[size_t(voice) * 2 + 1], preset + 8, true, velocity);
}

void FmMusic::loadOperator(int op, const uint8_t* bytes, bool scaled, int velocity)
{
    // 06db: its five registers; the level follows the velocity:
    // (level + 64) * 225 / (velocity + 161), from 64 to 127, less 64
    write(0x20 + op, bytes[0]);
    uint8_t level = bytes[1];
    if (scaled) {
        int value = ((level & 0x3F) + 0x40) * 0xE1 / (velocity + 0xA1);
        if (value < 0x40)
            value = 0x40;
        if (value > 0x7F)
            value = 0x7F;
        level = uint8_t((level & 0xC0) | (value - 0x40));
    }
    write(0x40 + op, level);
    write(0x60 + op, bytes[2]);
    write(0x80 + op, bytes[3]);
    write(0xE0 + op, bytes[4]);
}

void FmMusic::percussion(int kind, const uint8_t* preset, int velocity)
{
    // 0773: an instrument of the rhythm section, on its own voice and with
    // its own frequency (the instruments of PRESETS.DEF have none)
    if (kind >= int(percussionBit_.size()))
        return;
    if (kind == 1) {
        loadVoice(6, preset, velocity);
        write(0xA6, preset[0]);
        write(0xB6, preset[1] & ~kKeyOn);
        write(0xBD, registers_[0xBD] | 0x10);
        return;
    }
    loadOperator(percussionSlot_[size_t(kind)], preset + 8, false, velocity);
    const int voice = percussionVoice_[size_t(kind)];
    write(0xA0 + voice, preset[0]);
    write(0xB0 + voice, preset[1] & ~kKeyOn);
    write(0xC0 + voice, preset[2]);
    write(0xBD, registers_[0xBD] | percussionBit_[size_t(kind)]);
}

void FmMusic::setFrequency(int voice, int channel, int note)
{
    // 07e6: the note (its first octave from note 31), moved by the
    // transposition and the bend's semitones; the bend's 256ths go part of
    // the way to the next semitone up or down
    const uint16_t bend = bend_[size_t(channel)];
    const int way = bendWay_[size_t(channel)];
    const uint8_t fraction = uint8_t(bend & 0xFF);
    int8_t semitone = int8_t(uint8_t(note - 0x1F + transpose_ + uint8_t(bend >> 8)));
    while (semitone < 0)
        semitone = int8_t(semitone + 12);
    uint8_t octave = 0;
    uint8_t step = uint8_t(semitone);
    while (step >= 12) {
        step = uint8_t(step - 12);
        ++octave;
    }
    uint16_t fnumber = fnumbers_[size_t(step) + 1];
    if (way > 0) {
        const uint8_t gap = uint8_t(fnumbers_[size_t(step) + 2] - fnumber);
        fnumber = uint16_t(fnumber + ((gap * fraction) >> 8));
    } else if (way < 0) {
        const uint8_t gap = uint8_t(fnumber - fnumbers_[size_t(step)]);
        fnumber = uint16_t(fnumber - ((gap * fraction) >> 8));
    }
    const uint8_t key = uint8_t(uint8_t(octave << 2) | (fnumber >> 8) | kKeyOn);
    write(0xA0 + voice, fnumber & 0xFF);
    voiceKey_[size_t(voice)] = key;
    write(0xB0 + voice, key);
}

int FmMusic::freeVoice()
{
    // 0879: the first free voice from the one after the last chosen; the
    // next search starts one further on, whichever was found
    int found = -1;
    int voice = nextVoice_;
    for (int i = 0; i < kVoices; ++i) {
        if (voiceNote_[size_t(voice)] == 0) {
            found = voice;
            break;
        }
        voice = (voice + 1) % kVoices;
    }
    nextVoice_ = (nextVoice_ + 1) % kVoices;
    return found;
}

void FmMusic::write(int reg, int value)
{
    // 08af: kept, and sent to the chip
    registers_[size_t(reg & 0xFF)] = uint8_t(value);
    OPL3_WriteReg(chip_.get(), uint16_t(reg & 0xFF), uint8_t(value));
}

} // namespace pop2dos
