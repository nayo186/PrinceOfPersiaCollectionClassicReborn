#include "core/pop1dos/adlibMusic.h"

extern "C" {
#include "opl3.h"
}

namespace pop1dos {

namespace {
// The AdLib driver's data segment, in the program's image (1cc8:b04a loads it)
constexpr uint16_t kDriverData = 0x1B4C;
constexpr uint16_t kFnumbers = 0x30;
constexpr uint16_t kSlots = 0x197;
constexpr uint16_t kNextVoice = 0x2E;
constexpr uint16_t kBendRange = 0x215;
// The 1.0's driver (1c79:68fe, data at 1a73:0000 of the image): the same,
// with no pitch bend and no controllers; its table of notes has the 12 of
// the octave only
constexpr uint16_t kDriverData10 = 0x1A73;
constexpr uint16_t kSlots10 = 0x192;
constexpr int kInstrumentSize = 16;
} // namespace

AdlibMusic::AdlibMusic() : MusicDriver(0), chip_(new opl3_chip()) {}

AdlibMusic::~AdlibMusic() = default;

void AdlibMusic::load(const PrinceExe& exe, const std::vector<uint8_t>& instruments)
{
    std::lock_guard<std::mutex> lock(mutex_);
    v10_ = exe.isV10();
    const uint16_t segment = v10_ ? kDriverData10 : kDriverData;
    auto byte = [&](uint16_t at) { return exe.farByte(segment, at); };
    auto word = [&](uint16_t at) { return byte(at) | (byte(uint16_t(at + 1)) << 8); };
    if (v10_) {
        // fnumbers_ starts one note below the octave: the 1.0 has no such
        // notes (they serve only the bend), so the octave's ends stand in
        for (size_t i = 0; i < 12; ++i)
            fnumbers_[i + 1] = word(uint16_t(kFnumbers + i * 2));
        fnumbers_[0] = fnumbers_[1];
        fnumbers_[13] = fnumbers_[12];
    } else {
        for (size_t i = 0; i < fnumbers_.size(); ++i)
            fnumbers_[i] = word(uint16_t(kFnumbers + i * 2));
    }
    for (size_t i = 0; i < slots_.size(); ++i)
        slots_[i] = byte(uint16_t((v10_ ? kSlots10 : kSlots) + i));
    nextVoice_ = byte(kNextVoice);
    bendRange_ = v10_ ? 0 : byte(kBendRange);
    OPL3_Reset(chip_.get(), kRate);
    shadow_.fill(0);
    // init (1cc8:b075): the chip's test register, rhythm off, waveforms on
    write(0x01, 0x00);
    write(0xBD, 0x00);
    write(0x01, 0x20);
    reset();
    // The game's instruments (function 6, 1cc8:b246), then full volume
    // (1cc8:65e8: volume 15, function 5)
    if (!instruments.empty()) {
        instrumentCount_ = instruments[0];
        bank_.assign(instruments.begin() + 1, instruments.end());
        if (bank_.size() < size_t(instrumentCount_) * kInstrumentSize)
            instrumentCount_ = int(bank_.size() / kInstrumentSize);
    }
    setDefaultPrograms();
    setVolume(15);
    loaded_ = true;
}

void AdlibMusic::generate(int16_t* stereo)
{
    OPL3_Generate(chip_.get(), stereo);
}

void AdlibMusic::dispatch(const util::MidiMessage& message)
{
    // The sequencer (1cc8:71bf) calls the driver with the status's high
    // nibble as the function and its low nibble as the channel
    const int channel = message.status & 0x0F;
    switch (message.status & 0xF0) {
    case 0x80:
        noteOff(channel, message.data1);
        break;
    case 0x90:
        noteOn(channel, message.data1, message.data2);
        break;
    case 0xB0:
        if (!v10_)  // the 1.0's driver does nothing with them
            controller(message.data1, message.data2);
        break;
    case 0xC0:
        programChange(channel, message.data1);
        break;
    case 0xE0:
        if (!v10_)
            pitchBend(channel, message.data1, message.data2);
        break;
    case 0xF0:
        sysex(message.sysex);
        break;
    default:
        break;
    }
}

// 1cc8:b626: a register of the chip, its value kept
void AdlibMusic::write(int reg, int value)
{
    shadow_[size_t(reg & 0xFF)] = uint8_t(value);
    OPL3_WriteReg(chip_.get(), uint16_t(reg & 0xFF), uint8_t(value));
}

// 1cc8:b172
void AdlibMusic::reset()
{
    keyOffAll();
    setDefaultPrograms();
    voiceNote_.fill(0);
    voiceChannel_.fill(0);
    voices_ = 9;
    rpn_ = 0xFF;
    rpnFine_ = 0x0C;
    bendAmount_.fill(0);
    bendSign_.fill(0);
}

// 1cc8:b265: every channel heard, transposition 0, channel n plays instrument n
void AdlibMusic::setDefaultPrograms()
{
    channelMask_ = 0xFFFF;
    transpose_ = 0;
    for (int channel = 0; channel < 16; ++channel)
        programs_[size_t(channel)] = channel < instrumentCount_ ? channel : 0;
}

// 1cc8:b286: frequency and key of every voice to 0
void AdlibMusic::keyOffAll()
{
    for (int voice = 0; voice < 9; ++voice) {
        write(0xA0 + voice, 0);
        write(0xB0 + voice, 0);
    }
    if (voices_ != 9)
        write(0xBD, 0x20);
}

// 1cc8:b1ad: 0 (silent) to 15 (loudest); the voices sounding get no louder
// than it
void AdlibMusic::setVolume(int volume)
{
    attenuation_ = volume >= 15 ? 0 : 0x3F - volume * 4;
    // The carriers of the 9 voices, and the modulators of those whose two
    // operators sound (connection bit of register C0)
    auto limit = [&](int slot) {
        const int reg = 0x40 + slot;
        const int value = shadow_[size_t(reg)];
        if ((value & 0x3F) < attenuation_)
            write(reg, attenuation_ | (value & 0xC0));
    };
    for (int voice = 0; voice < voices_; ++voice) {
        limit(slots_[size_t(voice * 2 + 1)]);
        if (shadow_[size_t(0xC0 + voice)] & 1)
            limit(slots_[size_t(voice * 2)]);
    }
}

// 1cc8:b5f0: the next free voice from the last one tried, or -1
int AdlibMusic::allocVoice()
{
    int found = -1;
    int voice = nextVoice_;
    for (int i = 0; i < voices_; ++i) {
        if (voiceNote_[size_t(voice)] == 0) {
            found = voice;
            break;
        }
        if (++voice >= voices_)
            voice = 0;
    }
    if (++nextVoice_ >= voices_)
        nextVoice_ = 0;
    return found;
}

// 1cc8:b2b4
void AdlibMusic::noteOn(int channel, int note, int velocity)
{
    if (velocity == 0) {
        noteOff(channel, note);
        return;
    }
    velocity_ = velocity;
    if (attenuation_ == 0x3F || !(channelMask_ & (1 << channel)))
        return;
    const int program = programs_[size_t(channel)];
    if (program >= instrumentCount_)
        return;
    const size_t instrument = size_t(program) * kInstrumentSize;
    if (bank_[instrument + 13] != 0)
        return;     // a percussion instrument (1cc8:b4ea): the game has none
    const int voice = allocVoice();
    if (voice < 0)
        return;
    loadInstrument(voice, instrument, channel);
    voiceChannel_[size_t(voice)] = channel;
    voiceNote_[size_t(voice)] = note;
    setFrequency(voice, channel, note);
}

// 1cc8:b325: the voice playing this note of this channel is let go
void AdlibMusic::noteOff(int channel, int note)
{
    for (int voice = 0; voice < voices_; ++voice) {
        if (voiceNote_[size_t(voice)] == note && voiceChannel_[size_t(voice)] == channel) {
            releaseVoice(voice);
            return;
        }
    }
}

// 1cc8:b4d0
void AdlibMusic::releaseVoice(int voice)
{
    voiceNote_[size_t(voice)] = 0;
    write(0xB0 + voice, voiceB0_[size_t(voice)] & 0xDF);
}

// 1cc8:b423: an instrument into a voice: feedback and connection, then its
// two operators (the carrier's level, and the modulator's when both sound,
// follow the note's velocity)
void AdlibMusic::loadInstrument(int voice, size_t instrument, int /*channel*/)
{
    size_t at = instrument + 2;
    const int feedback = bank_[at++];
    write(0xC0 + voice, feedback);
    loadOperator(slots_[size_t(voice * 2)], at, (feedback & 1) != 0);
    loadOperator(slots_[size_t(voice * 2 + 1)], at, true);
}

// 1cc8:b452: registers 20, 40, 60, 80 and E0 of an operator
void AdlibMusic::loadOperator(int slot, size_t& at, bool scaled)
{
    write(0x20 + slot, bank_[at++]);
    int level = bank_[at++];
    if (scaled) {
        int value = ((level & 0x3F) + 0x40) * 0xE1 / (velocity_ + 0xA1);
        if (value < 0x40)
            value = 0x40;
        if (value > 0x7F)
            value = 0x7F;
        value -= 0x40;
        if (value < attenuation_)
            value = attenuation_;
        level = (level & 0xC0) | value;
    }
    write(0x40 + slot, level);
    write(0x60 + slot, bank_[at++]);
    write(0x80 + slot, bank_[at++]);
    write(0xE0 + slot, bank_[at++]);
}

// 1cc8:b55d: the note (31 is the lowest of octave 0), with the channel's
// bend between two notes of the exe's table, and the key on
void AdlibMusic::setFrequency(int voice, int channel, int note)
{
    const int sign = bendSign_[size_t(channel)];
    const int fraction = bendAmount_[size_t(channel)] & 0xFF;
    const int8_t semitones = int8_t(bendAmount_[size_t(channel)] >> 8);
    int8_t index = int8_t(note - 0x1F + transpose_ + semitones);
    while (index < 0)
        index = int8_t(index + 12);
    int block = 0;
    while (uint8_t(index) >= 12) {
        index = int8_t(index - 12);
        ++block;
    }
    const int n = index + 1;   // fnumbers_ starts one note below
    int fnumber = fnumbers_[size_t(n)];
    if (sign > 0) {
        const int step = (fnumbers_[size_t(n + 1)] - fnumber) & 0xFF;
        fnumber += (fraction * step) >> 8;
    } else if (sign < 0) {
        const int step = (fnumber - fnumbers_[size_t(n - 1)]) & 0xFF;
        fnumber -= (step * fraction) >> 8;
    }
    const uint8_t b0 = uint8_t(((block << 2) & 0xFF) | ((fnumber >> 8) & 0xFF) | 0x20);
    write(0xA0 + voice, fnumber & 0xFF);
    voiceB0_[size_t(voice)] = b0;
    write(0xB0 + voice, b0);
}

// 1cc8:b383: only the bend range (registered parameter 0) is used
void AdlibMusic::controller(int number, int value)
{
    if (number == 0x64) {
        if (value == 0)
            rpn_ = 0;
        return;
    }
    if (rpn_ == 0xFF)
        return;
    if (number == 6)
        bendRange_ = value;
    else if (number == 0x26)
        rpnFine_ = value;
}

// 1cc8:b256
void AdlibMusic::programChange(int channel, int program)
{
    if (program < instrumentCount_)
        programs_[size_t(channel)] = program;
}

// 1cc8:b3ae: the bend as semitones and 1/256 of the next one, then the
// voices of the channel sounding get their new frequency
void AdlibMusic::pitchBend(int channel, int lsb, int msb)
{
    int value = ((msb & 0xFF) << 7) | (lsb & 0x7F);
    int sign = 1;
    int amount = 0;
    value -= 0x2000;
    if (value == 0) {
        sign = 0;
    } else if (value > 0) {
        amount = int((uint32_t(bendRange_ << 8) * uint32_t((value << 3) & 0xFFFF)) >> 16);
    } else {
        sign = -1;
        value = -value;
        if (value == 0x2000)
            amount = bendRange_ << 8;
        else
            amount = int((uint32_t(bendRange_ << 8) * uint32_t((value << 3) & 0xFFFF)) >> 16);
        // only the semitones are turned negative
        amount = ((uint8_t(-(amount >> 8)) & 0xFF) << 8) | (amount & 0xFF);
    }
    bendAmount_[size_t(channel)] = amount & 0xFFFF;
    bendSign_[size_t(channel)] = sign;
    for (int voice = 0; voice < 9; ++voice) {
        if (voiceNote_[size_t(voice)] != 0 && voiceChannel_[size_t(voice)] == channel)
            setFrequency(voice, channel, voiceNote_[size_t(voice)]);
    }
}

// 1cc8:b11c: the game's own messages (maker 00 00 34, for AdLib or all):
// transpose, a channel off, a channel on
void AdlibMusic::sysex(const std::vector<uint8_t>& data)
{
    if (data.size() < 6 || data[0] != 0 || data[1] != 0 || data[2] != 0x34)
        return;
    if (data[3] != 0 && data[3] != 1)
        return;
    switch (data[4]) {
    case 0:
        transpose_ = int8_t(uint8_t(data[5] << 1)) >> 1;
        break;
    case 1:
        channelMask_ &= ~(1 << (data[5] & 0x0F));
        break;
    case 2:
        channelMask_ |= 1 << (data[5] & 0x0F);
        break;
    default:
        break;
    }
}

} // namespace pop1dos
