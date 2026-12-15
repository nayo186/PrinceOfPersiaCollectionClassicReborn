#include "core/pop1dos/tandyMusic.h"

namespace pop1dos {

namespace {
// In the program's image
constexpr uint16_t kCodeSegment = 0x0CC8;       // 1cc8 as the docs give it
constexpr uint16_t kDividers = 0xC72E;          // 128 words
constexpr uint16_t kDefaultInstrument = 0x1BA1; // segment of the init's instrument (1cc8:c3bf)
// The 1.0's driver (1c79:890e, its data in 1ac9:0000): the same voices and
// envelopes, with no pitch bend, controllers or system exclusive. Its table
// of notes keeps each divider as the two bytes the chip is sent
// (0x80 | low 4 bits, then the high 6)
constexpr uint16_t kCodeSegment10 = 0x0C79;
constexpr uint16_t kDividers10 = 0x8A59;
constexpr uint16_t kDefaultInstrument10 = 0x1AC9;  // at offset 0x2c (1c79:89c3)
constexpr uint16_t kDefaultInstrumentAt10 = 0x2C;
constexpr int kInstrumentSize = 5;
constexpr int kTickRate = 60;                   // the init's answer (1cc8:c3c8)

int signExtend7(int value)
{
    return int(int8_t(uint8_t(value << 1))) >> 1;
}
} // namespace

TandyMusic::TandyMusic() : MusicDriver(kTickRate), chip_(kRate) {}

void TandyMusic::load(const PrinceExe& exe, const std::vector<uint8_t>& instruments)
{
    std::lock_guard<std::mutex> lock(mutex_);
    v10_ = exe.isV10();
    for (size_t i = 0; i < dividers_.size(); ++i) {
        if (v10_) {
            const uint16_t at = uint16_t(kDividers10 + i * 2);
            const int low = exe.farByte(kCodeSegment10, at);
            const int high = exe.farByte(kCodeSegment10, uint16_t(at + 1));
            dividers_[i] = low == 0 && high == 0 ? 0 : uint16_t((high << 4) | (low & 0x0F));
            continue;
        }
        const uint16_t at = uint16_t(kDividers + i * 2);
        dividers_[i] = uint16_t(exe.farByte(kCodeSegment, at) | (exe.farByte(kCodeSegment, uint16_t(at + 1)) << 8));
    }
    chip_ = util::Sn76496(kRate);
    // init (1cc8:c3a3): one instrument of its own, the loudest volume
    bank_.clear();
    for (int i = 0; i < kInstrumentSize; ++i) {
        bank_.push_back(v10_ ? exe.farByte(kDefaultInstrument10, uint16_t(kDefaultInstrumentAt10 + i))
                             : exe.farByte(kDefaultInstrument, uint16_t(i)));
    }
    instrumentCount_ = 1;
    volume_ = 15;
    reset();
    // The game's instruments (function 6, 1cc8:c3cd): what the voices use
    // from the next reset on
    if (!instruments.empty()) {
        instrumentCount_ = instruments[0];
        bank_.assign(instruments.begin() + 1, instruments.end());
        if (bank_.size() < size_t(instrumentCount_) * kInstrumentSize)
            instrumentCount_ = int(bank_.size() / kInstrumentSize);
    }
    loaded_ = true;
}

void TandyMusic::reset()
{
    // The channels' mask (DS:3543) is set here too, but only a note off
    // reads it and nothing changes it (the sysex that would is never
    // reached, 1cc8:c6bd)
    bendRange_ = 0x0C00;
    rpn_ = 0xFFFF;
    transpose_ = 0;
    for (int i = 0; i < int(voices_.size()); ++i) {
        Voice& voice = voices_[size_t(i)];
        voice.stage = 0;
        voice.instrument = i < instrumentCount_ ? i * kInstrumentSize : 0;
        writeVolume(i);
    }
}

void TandyMusic::dispatch(const util::MidiMessage& message)
{
    const int channel = message.status & 0x0F;
    switch (message.status & 0xF0) {
    case 0x80:
        noteOff(channel, message.data1);
        break;
    case 0x90:
        if (message.data2 != 0)
            noteOn(channel, message.data1, message.data2);
        else
            noteOff(channel, message.data1);
        break;
    case 0xB0:
        if (!v10_)  // the 1.0's driver has none of these three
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
        if (!v10_)
            sysex(message.sysex);
        break;
    default:
        break;
    }
}

void TandyMusic::generate(int16_t* stereo)
{
    stereo[0] = stereo[1] = chip_.sample();
}

uint8_t TandyMusic::instrumentByte(const Voice& voice, int at) const
{
    const size_t index = size_t(voice.instrument + at);
    return index < bank_.size() ? bank_[index] : 0;
}

int TandyMusic::divider(int note) const
{
    return note >= 0 && note < int(dividers_.size()) ? dividers_[size_t(note)] : 0;
}

void TandyMusic::tick()
{
    for (int i = int(voices_.size()) - 1; i >= 0; --i) {
        Voice& voice = voices_[size_t(i)];
        if (voice.stage == 0 || voice.stage == 3 || voice.steps == 0)
            continue;
        if (--voice.steps == 0) {
            startStage(i, voice.stage + 1);
            continue;
        }
        int level = int16_t(voice.level + voice.step);
        if (level < 0)
            level = 0;
        const bool changed = (level >> 8) != (voice.level >> 8);
        voice.level = level;
        if (changed)
            writeVolume(i);
    }
}

// 1cc8:c509: a stage of the envelope, from its instrument: rise (ticks in
// byte 0, to the level in byte 1), fall (ticks in byte 2, to the level in
// byte 3), hold, release (ticks in byte 4, to silence)
void TandyMusic::startStage(int index, int stage)
{
    Voice& voice = voices_[size_t(index)];
    voice.stage = stage;
    int steps = 0;
    int start = 0;
    int target = 0;
    bool ramp = true;
    switch (stage) {
    case 1:
        steps = instrumentByte(voice, 0);
        if (steps != 0) {
            target = instrumentByte(voice, 1) & 0x0F;
            break;
        }
        [[fallthrough]];    // no rise: the fall at once (the stage still says 1)
    case 2:
        steps = instrumentByte(voice, 2);
        if (steps != 0) {
            target = instrumentByte(voice, 3) & 0x0F;
            start = instrumentByte(voice, 1) & 0x0F;
            break;
        }
        [[fallthrough]];
    case 3:
        // Held at the fall's level
        steps = 0;
        voice.step = 0;
        voice.level = (instrumentByte(voice, 3) & 0x0F) << 8;
        ramp = false;
        break;
    case 4:
        steps = instrumentByte(voice, 4);
        if (steps != 0) {
            start = (voice.level >> 8) & 0x0F;
            break;
        }
        [[fallthrough]];
    default:
        voice.stage = 0;
        writeVolume(index);
        return;
    }
    if (ramp) {
        // 1cc8:c52a: the step, in 256ths, that goes from start to target in
        // `steps` ticks; the first one is taken at once
        const int delta = (target - start) & 0xFF;
        const bool down = (delta & 0x80) != 0;
        const int size = down ? (-int8_t(delta)) & 0xFF : delta;
        int step = ((size / steps) << 8) | (((size % steps) << 8) / steps & 0xFF);
        if (down)
            step = -step;
        voice.step = int16_t(step);
        voice.level = int16_t((start << 8) + step) & 0xFFFF;
    }
    voice.steps = steps;
    writeVolume(index);
}

void TandyMusic::noteOn(int channel, int note, int velocity)
{
    if (channel >= int(voices_.size()))
        return;
    note = int8_t(uint8_t(note + transpose_));
    if (note < 0)
        return;
    const int value = divider(note);
    if (value == 0)
        return;
    Voice& voice = voices_[size_t(channel)];
    voice.note = note;
    voice.loudness = (velocity >> 4) - 4;
    writeDivider(channel, value);
    startStage(channel, 1);
}

void TandyMusic::noteOff(int channel, int note)
{
    if (channel >= int(voices_.size()))
        return;
    note = int8_t(uint8_t(note + transpose_));
    if (note < 0)
        return;
    if (note == voices_[size_t(channel)].note)
        startStage(channel, 4);
}

// 1cc8:c438: only the pitch bend's range (registered parameter 0)
void TandyMusic::controller(int number, int value)
{
    if (number == 0x64) {
        rpn_ = (rpn_ & 0xFF00) | value;
        return;
    }
    if (number == 0x65) {
        rpn_ = (rpn_ & 0x00FF) | (value << 8);
        return;
    }
    if ((number != 0x06 && number != 0x26) || rpn_ != 0)
        return;
    if (number == 0x06) {
        bendRange_ = (bendRange_ & 0x00FF) | (value << 8);   // semitones
        return;
    }
    // Cents: the driver divides 25600 by them, which the processor stops
    // on below 101; there it is left as it was
    if (value > 100)
        bendRange_ = (bendRange_ & 0xFF00) | (0x6400 / value);
}

void TandyMusic::programChange(int channel, int program)
{
    if (channel >= int(voices_.size()) || program >= instrumentCount_)
        return;
    voices_[size_t(channel)].instrument = program * kInstrumentSize;
}

// 1cc8:c596: the divider between the note's and the next one's
void TandyMusic::pitchBend(int channel, int lsb, int msb)
{
    if (channel >= int(voices_.size()) || voices_[size_t(channel)].stage == 0)
        return;
    const Voice& voice = voices_[size_t(channel)];
    const int bend = ((msb << 7) | lsb) - 0x2000;
    const int32_t product = int32_t(bend) * int16_t(bendRange_);
    // Semitones and 65536ths: the 32 bits shifted right by 5. The carry of
    // the last shift chooses the direction, as the driver does
    const bool carry = ((product >> 4) & 1) != 0;
    const int32_t shifted = product >> 5;
    int semitones = int8_t(uint8_t(shifted >> 16));
    int fraction = shifted & 0xFFFF;
    int direction = 1;
    if (carry) {
        direction = -1;
        fraction = (-fraction) & 0xFFFF;
        if (fraction != 0)
            ++semitones;
    }
    const int note = int8_t(uint8_t(semitones)) + int8_t(uint8_t(voice.note));
    int base = 0;
    if (note > 127 || note < -128) {
        base = dividers_[127];
    } else if (note < 0 || (note == 0 && carry)) {
        base = dividers_[0];
    } else if (note == 127 && !carry) {
        base = dividers_[127];
    } else {
        base = divider(note);
        if (base == 0)
            return;
        const int next = divider(note + direction);
        if (next != 0) {
            const int32_t towards = int32_t(fraction >> 1) * int16_t(next - base);
            const int32_t doubled = int32_t(uint32_t(towards) << 1);
            const int round = (doubled >> 15) & 1;
            base = (base + (doubled >> 16) + round) & 0xFFFF;
        }
    }
    writeDivider(channel, base);
}

// 1cc8:c68c: 00 00 34, for every device (0) or the Tandy (7); only the
// transposition (0) is done
void TandyMusic::sysex(const std::vector<uint8_t>& data)
{
    if (data.size() < 6 || data[0] != 0 || data[1] != 0 || data[2] != 0x34)
        return;
    if (data[3] != 0 && data[3] != 7)
        return;
    if (data[4] == 0)
        transpose_ = signExtend7(data[5]);
}

void TandyMusic::writeDivider(int voice, int divider)
{
    chip_.write(uint8_t(0x80 | (voice << 5) | (divider & 0x0F)));
    chip_.write(uint8_t(divider >> 4));
}

void TandyMusic::writeVolume(int index)
{
    const Voice& voice = voices_[size_t(index)];
    int level = 0;
    if (voice.stage != 0) {
        level = int8_t(uint8_t(((voice.level >> 8) & 0xFF) + voice.loudness));
        if (level < 0)
            level = 0;
    }
    if (level > volume_)
        level = volume_;
    chip_.write(uint8_t(0x90 | ((index << 5) & 0x60) | (~level & 0x0F)));
}

} // namespace pop1dos
