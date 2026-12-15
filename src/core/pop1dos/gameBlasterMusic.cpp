#include "core/pop1dos/gameBlasterMusic.h"

#include <algorithm>

namespace pop1dos {

namespace {
// The driver's data segment, in the program's image (1cc8:b657 loads it)
constexpr uint16_t kDriverData = 0x1B6E;
// The 1.0's driver (1c79:7a28) is the 1.3's with its functions numbered
// one lower; its data, at 1a92:0000, are the same
constexpr uint16_t kDriverData10 = 0x1A92;
constexpr uint16_t kDefaultInstrument = 0x3B;   // the init's own (1cc8:b6ac)
constexpr uint16_t kInitPairs = 0x54;           // 13 pairs (1cc8:b6a3)
constexpr uint16_t kResetPairs = 0x56;          // 9 pairs (1cc8:b79e)
constexpr uint16_t kShadow = 0x6E;
constexpr uint16_t kVoices = 0x8C;
constexpr uint16_t kVoiceSize = 0x1E;
constexpr uint16_t kFrequencies = 0x1F4;
constexpr uint16_t kRiseTable = 0x224;
constexpr uint16_t kFallTable = 0x234;
constexpr uint16_t kHoldTable = 0x244;
constexpr uint16_t kReleaseTable = 0x254;
constexpr int kInstrumentSize = 16;
constexpr int kTickRate = 60;                   // the init's answer (1cc8:b6be)
constexpr int kRegistersPerChip = 15;           // in the shadow: 6 amplitudes, 6 frequencies, 3 octaves

enum Stage { kRise, kFall, kHold };

int signExtend7(int value)
{
    return int(int8_t(uint8_t(value << 1))) >> 1;
}

// A volume (0-255) as the amplitude register takes it: its high 4 bits on
// both sides, kept on the voice's own side
int amplitude(int volume, int sides)
{
    return ((volume >> 4) | (volume & 0xF0)) & sides;
}
} // namespace

GameBlasterMusic::GameBlasterMusic()
    : MusicDriver(kTickRate), chips_{ util::Saa1099(kRate), util::Saa1099(kRate) }
{
}

void GameBlasterMusic::load(const PrinceExe& exe, const std::vector<uint8_t>& instruments)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const uint16_t segment = exe.isV10() ? kDriverData10 : kDriverData;
    auto byte = [&](uint16_t at) { return exe.farByte(segment, at); };
    auto bytes = [&](uint16_t at, int count) {
        std::vector<uint8_t> out;
        for (int i = 0; i < count; ++i)
            out.push_back(byte(uint16_t(at + i)));
        return out;
    };
    for (size_t i = 0; i < frequencies_.size(); ++i)
        frequencies_[i] = byte(uint16_t(kFrequencies + i * 4));
    for (size_t i = 0; i < 16; ++i) {
        riseTable_[i] = byte(uint16_t(kRiseTable + i));
        fallTable_[i] = byte(uint16_t(kFallTable + i));
        holdTable_[i] = byte(uint16_t(kHoldTable + i));
        releaseTable_[i] = byte(uint16_t(kReleaseTable + i));
    }
    for (size_t i = 0; i < voices_.size(); ++i) {
        const uint16_t at = uint16_t(kVoices + i * kVoiceSize);
        voices_[i].amplitudeAt = (byte(at) | (byte(uint16_t(at + 1)) << 8)) - kShadow;
        voices_[i].octaveAt = (byte(uint16_t(at + 2)) | (byte(uint16_t(at + 3)) << 8)) - kShadow;
        voices_[i].amplitudeAt = std::clamp(voices_[i].amplitudeAt, 0, int(shadow_.size()) - 7);
        voices_[i].octaveAt = std::clamp(voices_[i].octaveAt, 0, int(shadow_.size()) - 1);
    }
    resetPairs_ = bytes(kResetPairs, 9 * 2);
    chips_ = { util::Saa1099(kRate), util::Saa1099(kRate) };
    // init (1cc8:b698): the chips reset and on, one instrument of its own
    writePairs(bytes(kInitPairs, 13 * 2));
    bank_ = bytes(kDefaultInstrument, kInstrumentSize);
    instrumentCount_ = 1;
    reset();
    // The game's instruments (function 6, 1cc8:b752), then the volume
    // (1cc8:65e8: 15, function 5)
    if (!instruments.empty()) {
        instrumentCount_ = instruments[0];
        bank_.assign(instruments.begin() + 1, instruments.end());
        if (bank_.size() < size_t(instrumentCount_) * kInstrumentSize)
            instrumentCount_ = int(bank_.size() / kInstrumentSize);
        resetChannels();
    }
    soundOn_ = 15;
    loaded_ = true;
}

void GameBlasterMusic::writePairs(const std::vector<uint8_t>& pairs)
{
    for (util::Saa1099& chip : chips_) {
        for (size_t i = 0; i + 1 < pairs.size(); i += 2)
            chip.write(pairs[i], pairs[i + 1]);
    }
}

uint8_t GameBlasterMusic::instrumentByte(int at) const
{
    return size_t(at) < bank_.size() ? bank_[size_t(at)] : 0;
}

void GameBlasterMusic::reset()
{
    // 1cc8:b720: every voice free and silent
    for (Voice& voice : voices_) {
        voice.channel = 0xFF;
        voice.volume = 0;
    }
    shadow_.fill(0);
    writePairs(resetPairs_);
    resetChannels();
}

void GameBlasterMusic::resetChannels()
{
    channelMask_ = 0xFFFF;
    transpose_ = 0;
    // The programs it sets too only ever pass the check of a note on
    for (int channel = 0; channel < int(channels_.size()); ++channel)
        setChannelSound(channel);
}

// 1cc8:b86c: always from the bank's first instrument (see the header)
void GameBlasterMusic::setChannelSound(int channel)
{
    ChannelSound& sound = channels_[size_t(channel)];
    const int envelope = instrumentByte(0x0A);
    const int levels = instrumentByte(0x0B);
    sound.rise = riseTable_[size_t(envelope >> 4)];
    sound.fall = fallTable_[size_t(envelope & 0x0F)];
    sound.hold = holdTable_[size_t(levels >> 4)];
    sound.release = releaseTable_[size_t(levels & 0x0F)];
    sound.vibrato = 0;
    sound.vibratoTicks = 0;
    if ((instrumentByte(0x03) & 0x40) != 0) {
        sound.vibrato = 1;
        sound.vibratoTicks = (instrumentByte(0x0D) & 0x40) != 0 ? 6 : 3;
    }
    sound.tremolo = 0;
    sound.tremoloTicks = 0;
    if ((instrumentByte(0x08) & 0x80) != 0) {
        sound.tremolo = (instrumentByte(0x0D) & 0x80) != 0 ? 12 : 6;
        sound.tremoloTicks = 5;
    }
    sound.octaveUp = (instrumentByte(0x08) & 0x0F) > 1 ? 1 : 0;
}

void GameBlasterMusic::dispatch(const util::MidiMessage& message)
{
    const int channel = message.status & 0x0F;
    switch (message.status & 0xF0) {
    case 0x80:
        noteOff(channel, message.data1);
        break;
    case 0x90:
        noteOn(channel, message.data1, message.data2);
        break;
    case 0xC0:
        programChange(channel, message.data1);
        break;
    case 0xF0:
        sysex(message.sysex);
        break;
    default:
        break;      // the controllers and the pitch bend do nothing here
    }
}

void GameBlasterMusic::generate(int16_t* stereo)
{
    int left = 0;
    int right = 0;
    for (util::Saa1099& chip : chips_)
        chip.addSample(left, right);
    stereo[0] = int16_t(std::clamp(left, -32768, 32767));
    stereo[1] = int16_t(std::clamp(right, -32768, 32767));
}

void GameBlasterMusic::noteOn(int channel, int note, int velocity)
{
    if (velocity == 0) {
        noteOff(channel, note);
        return;
    }
    if (soundOn_ == 0 || (channelMask_ & (1 << channel)) == 0)
        return;
    // 1cc8:b837: a free voice that has fallen silent, else any free one
    Voice* found = nullptr;
    for (Voice& voice : voices_) {
        if (voice.channel == 0xFF && voice.volume == 0) {
            found = &voice;
            break;
        }
    }
    if (!found) {
        for (Voice& voice : voices_) {
            if (voice.channel == 0xFF) {
                found = &voice;
                break;
            }
        }
    }
    if (!found)
        return;
    found->channel = channel;
    startVoice(*found, channel, note);
}

void GameBlasterMusic::startVoice(Voice& voice, int channel, int note)
{
    const ChannelSound& sound = channels_[size_t(channel)];
    voice.rise = sound.rise;
    voice.fall = sound.fall;
    voice.hold = sound.hold;
    voice.release = sound.release;
    voice.octaveUp = sound.octaveUp;
    voice.vibrato = voice.vibratoStep = sound.vibrato;
    voice.vibratoTicks = voice.vibratoLeft = sound.vibratoTicks;
    voice.tremolo = voice.tremoloStep = sound.tremolo;
    voice.tremoloTicks = voice.tremoloLeft = sound.tremoloTicks;
    voice.peak = 0xFF;
    voice.note = note;
    // The note and the transposition are added as bytes, the carry kept:
    // a transposition down goes up nearly two hundred notes instead
    const int shifted = note + (transpose_ & 0xFF) + 3;
    // Two octaves down, kept between 1 and 7
    int octave = shifted / 12 + voice.octaveUp;
    octave = octave < 2 ? 0 : std::min(octave - 2, 7);
    if (octave == 0)
        octave = 1;
    voice.octave = octave;
    voice.frequency = frequencies_[size_t(shifted % 12)];
    voice.volume = 0;
    voice.stage = kRise;
    voice.sides = (channel & 1) != 0 ? 0x0F : 0xF0;
}

void GameBlasterMusic::noteOff(int channel, int note)
{
    for (Voice& voice : voices_) {
        if (voice.channel == channel && voice.note == note) {
            // Free: the tick lets its volume fall by its release
            voice.channel = 0xFF;
            return;
        }
    }
}

void GameBlasterMusic::programChange(int channel, int program)
{
    if (program < instrumentCount_)
        setChannelSound(channel);
}

// 1cc8:b6c6: 00 00 34, for every device (0) or the Game Blaster (2):
// transposition (0), a channel off (1) or on (2)
void GameBlasterMusic::sysex(const std::vector<uint8_t>& data)
{
    if (data.size() < 6 || data[0] != 0 || data[1] != 0 || data[2] != 0x34)
        return;
    if (data[3] != 0 && data[3] != 2)
        return;
    const int shift = data[5] & 0x0F;
    switch (data[4]) {
    case 0:
        transpose_ = signExtend7(data[5]);
        break;
    case 1:
        channelMask_ &= ~(1 << shift) & 0xFFFF;
        break;
    case 2:
        channelMask_ |= data[5] < 16 ? 1 << data[5] : 0;
        break;
    default:
        break;
    }
}

void GameBlasterMusic::tick()
{
    // What the last tick left is written now
    if (dirty_) {
        writeShadow();
        dirty_ = false;
    }
    int octaveSide = 0xF0;
    for (Voice& voice : voices_) {
        octaveSide ^= 0xFF;     // the even voices in the low 4 bits
        dirty_ = true;
        if (voice.channel == 0xFF) {
            // Free: its volume falls by its release (0x11 if it has none)
            const int release = voice.release != 0 ? voice.release : 0x11;
            voice.volume = std::max(voice.volume - release, 0);
            shadow_[size_t(voice.amplitudeAt)] = uint8_t(amplitude(voice.volume, voice.sides));
            continue;
        }
        switch (voice.stage) {
        case kRise: {
            const int volume = voice.volume + voice.rise;
            if (volume > 0xFF || volume > voice.peak) {
                voice.volume = voice.peak;
                voice.stage = kFall;
            } else {
                voice.volume = volume;
            }
            break;
        }
        case kFall: {
            const int volume = voice.volume - voice.fall;
            if (volume < 0 || volume <= voice.hold) {
                voice.volume = voice.hold;
                voice.stage = kHold;
            } else {
                voice.volume = volume;
            }
            break;
        }
        case kHold:
            if (voice.tremolo != 0) {
                // Up and down by its size; out of the byte it stays at an end
                const int volume = voice.volume + int8_t(uint8_t(voice.tremoloStep));
                voice.volume = volume > 0xFF ? 0xFF : volume < 0 ? 1 : volume;
                if (--voice.tremoloLeft == 0) {
                    voice.tremoloStep = -voice.tremoloStep;
                    voice.tremoloLeft = (voice.tremoloTicks & 0x0F) * 2;
                }
            }
            break;
        default:
            break;
        }
        if (voice.vibrato != 0) {
            // The frequency up and down a step; past its byte, the octave
            const int frequency = voice.frequency + int8_t(uint8_t(voice.vibratoStep));
            voice.octave = (voice.octave + (frequency >> 8)) & 0xFF;
            voice.frequency = frequency & 0xFF;
            if (--voice.vibratoLeft == 0) {
                voice.vibratoStep = -voice.vibratoStep;
                voice.vibratoLeft = (voice.vibratoTicks & 0x0F) * 2;
            }
        }
        shadow_[size_t(voice.amplitudeAt)] = uint8_t(amplitude(voice.volume, voice.sides));
        shadow_[size_t(voice.amplitudeAt + 6)] = uint8_t(voice.frequency);
        const int octave = ((voice.octave << 4) | (voice.octave & 0x0F)) & octaveSide;
        uint8_t& octaves = shadow_[size_t(voice.octaveAt)];
        octaves = uint8_t((octaves & ~octaveSide) | octave);
    }
}

// 1cc8:bb3c: each chip's amplitudes, frequencies and octaves; its tones on,
// its noise off
void GameBlasterMusic::writeShadow()
{
    for (size_t c = 0; c < chips_.size(); ++c) {
        util::Saa1099& chip = chips_[c];
        const size_t first = c * kRegistersPerChip;
        for (int i = 0; i < 6; ++i)
            chip.write(i, shadow_[first + size_t(i)]);
        for (int i = 0; i < 6; ++i)
            chip.write(0x08 + i, shadow_[first + 6 + size_t(i)]);
        for (int i = 0; i < 3; ++i)
            chip.write(0x10 + i, shadow_[first + 12 + size_t(i)]);
        chip.write(0x14, 0x3F);
        chip.write(0x15, 0x00);
    }
}

} // namespace pop1dos
