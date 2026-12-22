// The FM Towns game's FM music and sound effects (see fmMusic.h). Each
// function says the address of TPLAY_R.COM's routine it is.

#include "core/pop1towns/fmMusic.h"

#include <algorithm>
#include <vector>

extern "C" {
#include "ym3438.h"
}

namespace pop1towns {

struct FmChip {
    ym3438_t chip;
};

namespace {
// Where MAIN.COM puts the files in the driver's segment (1000:027f)
constexpr uint16_t kVoices = 0x2200;    // PRI.TON: 32 bytes a voice
constexpr uint16_t kSongs = 0x4200;     // TMD.DAT
// The driver's memory: a word (or a byte) a track, 12 tracks
constexpr uint16_t kStarted = 0x12c9;   // word: the driver started
constexpr uint16_t kTimerA = 0x12cb;    // word: timer A's value
constexpr uint16_t kTimerB = 0x12cd;    // byte: timer B's (the tempo)
constexpr uint16_t kFadeSpeed = 0x12d1;
constexpr uint16_t kFadeCount = 0x12d3;
constexpr uint16_t kFadeLevel = 0x12d5;
constexpr uint16_t kPlace = 0x12d9;     // where each track reads
constexpr uint16_t kSilenced = 0x12f1;  // an effect plays on its channel
constexpr uint16_t kEnded = 0x1309;
constexpr uint16_t kVoice = 0x1321;
constexpr uint16_t kNote = 0x1339;      // its block and number
constexpr uint16_t kDetune = 0x1351;
constexpr uint16_t kSlide = 0x1369;
constexpr uint16_t kFrequency = 0x1381;
constexpr uint16_t kSlideWait = 0x1399;
constexpr uint16_t kVibratoKind = 0x13b1;
constexpr uint16_t kVibratoTable = 0x13c9;
constexpr uint16_t kVibratoOn = 0x13e1;
constexpr uint16_t kVibratoDelay = 0x13f9;
constexpr uint16_t kVibratoFade = 0x1411;
constexpr uint16_t kVibratoRate = 0x1429;
constexpr uint16_t kVibratoDepth = 0x1441;
constexpr uint16_t kVibratoStep = 0x1459;
constexpr uint16_t kDelayCount = 0x1471;
constexpr uint16_t kFadeCopy = 0x1489;
constexpr uint16_t kRateCount = 0x14a1;
constexpr uint16_t kOutput = 0x14b9;
constexpr uint16_t kMove = 0x14d1;
constexpr uint16_t kMoveFraction = 0x14e9;
constexpr uint16_t kMoveSum = 0x1501;
constexpr uint16_t kMoveSign = 0x1519;
constexpr uint16_t kAlgorithm = 0x1579;
constexpr uint16_t kLevels = 0x15f1;    // 0x7f less each operator's level (4 rows of 0x18)
constexpr uint16_t kVolume = 0x1669;
constexpr uint16_t kFaded = 0x1681;
constexpr uint16_t kLength = 0x1699;    // a note's length when not given
constexpr uint16_t kGate = 0x16b1;      // the part of it the key is held, in 128ths
constexpr uint16_t kWait = 0x16c9;
constexpr uint16_t kHeld = 0x16e1;
constexpr uint16_t kTie = 0x16f9;
constexpr uint16_t kLoopDepth = 0x1711;
constexpr uint16_t kLoopPlace = 0x1729;  // rows of 0x18 by depth
constexpr uint16_t kLoopCount = 0x17e9;
constexpr uint16_t kLoopTimes = 0x18a9;
constexpr uint16_t kSongHeader = 0x1969;
constexpr uint16_t kNothing = 0x1977;   // a track that ends at once
constexpr uint16_t kEffects = 0x1978;   // a word each
constexpr uint16_t kSongTable = 0x209a;
constexpr uint16_t kNotes = 0x1119;     // a note's block and number
constexpr uint16_t kVibratos = 0x1089;  // 32 bytes a kind
constexpr uint16_t kRandomSeed = 0x089d;
// The chip: 8 MHz, a sample every 144 of its clocks, 24 steps of Nuked
// OPN2's each
constexpr double kChipRate = 8000000.0 / 144.0;
constexpr int kStepsPerSample = 24;
// The chip's sum of its six channels, to 16 bits: its songs about as loud
// as the CD's
constexpr int kGain = 16;
// The chip's channel (0-5) whose sound it sends in each group of 4 of its
// 24 steps (Nuked OPN2's order, measured)
constexpr int kStepChannel[6] = {1, 5, 3, 0, 4, 2};
} // namespace

FmMusic::FmMusic() : chip_(new FmChip{}) {}

FmMusic::~FmMusic()
{
    delete chip_;
}

bool FmMusic::load(const GameCd& cd, std::string& error)
{
    std::vector<uint8_t> driver, voices, songs;
    if (!cd.cdFile("TPLAY_R.COM", driver) || !cd.cdFile("PRI.TON", voices) || !cd.cdFile("TMD.DAT", songs)) {
        error = "A file of the CD's sound is missing (TPLAY_R.COM, PRI.TON or TMD.DAT)";
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    mem_.fill(0);
    // In MAIN.COM's order (1000:027f): PRI.TON's end under TMD.DAT
    const auto put = [this](const std::vector<uint8_t>& file, size_t at) {
        for (size_t k = 0; k < file.size() && at + k < mem_.size(); ++k)
            mem_[at + k] = file[k];
    };
    put(driver, 0);
    put(voices, kVoices);
    put(songs, kSongs);
    OPN2_SetChipType(0);  // the YM3438 (its own output, not the YM2612's)
    OPN2_Reset(&chip_->chip);
    writes_.clear();
    start();
    loaded_ = true;
    return true;
}

// ---------------------------------------------------------------- the chip

void FmMusic::write(int bp, int reg, uint8_t value)
{
    // 0x0c1b: the channels' registers of the second part through its ports
    const uint8_t port = (reg >= 0x30 && bp >= 0x100) ? 2 : 0;
    // The timers are counted here (mix): their values kept, their control
    // and flags not sent
    if (port == 0 && reg == 0x24)
        timerAValue_ = uint16_t((timerAValue_ & 3) | value << 2);
    else if (port == 0 && reg == 0x25)
        timerAValue_ = uint16_t((timerAValue_ & ~3) | (value & 3));
    else if (port == 0 && reg == 0x26)
        timerBValue_ = value;
    if (port == 0 && reg >= 0x24 && reg <= 0x27)
        return;
    writes_.push_back({port, uint8_t(reg), value});
}

void FmMusic::trackWrite(int di, int bp, int reg, uint8_t value)
{
    // 0x0c13
    if (b(uint16_t(kSilenced + di)) != 0)
        return;
    write(bp, reg, value);
}

void FmMusic::chipSample(int& left, int& right)
{
    // A register a sample at most: Nuked OPN2 takes an operator's write
    // when its turn comes in the 24 steps of a sample
    bool data = false;
    Write next{};
    if (!writes_.empty()) {
        next = writes_.front();
        writes_.pop_front();
        OPN2_Write(&chip_->chip, next.port, next.reg);
        data = true;
    }
    left = 0;
    right = 0;
    // Not the original's: each channel's sound with its volume. The chip
    // sends its channels' sounds in turn, each for 4 of its 24 steps (the
    // channel of each group of 4: kStepChannel); an effect plays on chip
    // channels 4 and 5 (0x101, 0x102) while their song tracks are silenced
    const bool effectOn[2] = {b(uint16_t(kSilenced + 8)) != 0, b(uint16_t(kSilenced + 10)) != 0};
    for (int k = 0; k < kStepsPerSample; ++k) {
        const int channel = kStepChannel[(chip_->chip.cycles >> 2) % 6];
        const bool isEffect = channel >= 4 && effectOn[channel - 4];
        const float volume = isEffect ? effectsVolume_ : musicVolume_;
        Bit16s out[2];
        OPN2_Clock(&chip_->chip, out);
        left += int(out[0] * volume);
        right += int(out[1] * volume);
        if (data) {
            OPN2_Write(&chip_->chip, uint32_t(next.port + 1), next.value);
            data = false;
        }
    }
    // The driver's interrupt (0x04ac): timer B, then timer A
    if (!loaded_ || w(kStarted) == 0)
        return;
    bool b = false;
    if (++timerB_ >= (256 - timerBValue_) * 16) {
        timerB_ = 0;
        b = true;
    }
    bool a = false;
    if (++timerA_ >= 1024 - timerAValue_) {
        timerA_ = 0;
        a = true;
    }
    if (b)
        timerB();
    if (a)
        timerA();
}

void FmMusic::setVolumes(float music, float effects)
{
    std::lock_guard<std::mutex> lock(mutex_);
    musicVolume_ = music;
    effectsVolume_ = effects;
}

void FmMusic::mix(int16_t* stereo, int frames, int rate)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (!loaded_ || rate <= 0)
        return;
    const double step = kChipRate / rate;
    for (int f = 0; f < frames; ++f) {
        position_ += step;
        while (position_ >= 1.0) {
            position_ -= 1.0;
            last_ = next_;
            chipSample(next_[0], next_[1]);
        }
        for (int c = 0; c < 2; ++c) {
            const double value = last_[size_t(c)] + (next_[size_t(c)] - last_[size_t(c)]) * position_;
            const int mixed = stereo[f * 2 + c] + int(value * kGain);
            stereo[f * 2 + c] = int16_t(std::clamp(mixed, -32768, 32767));
        }
    }
}

// ---------------------------------------------------------------- the functions

void FmMusic::start()
{
    // 0x0059 (function 1, AH not 0): the tracks to nothing, the effects'
    // silenced; the chip's LFO, DAC and timers; the song's tracks reset
    setW(kStarted, 1);
    for (int k = 0; k < 12; ++k)
        setW(uint16_t(kPlace + 2 * k), kNothing);
    for (int k = 6; k < 12; ++k)
        setW(uint16_t(kSilenced + 2 * k), 0xffff);
    write(0, 0x21, 0);
    write(0, 0x2c, 0x80);
    write(0, 0x2b, 0);
    write(0, 0x27, 0x30);
    songStart();
    // (the machine's volumes, ports 0x4e0-0x4ec, not made: all full)
    write(0, 0x25, uint8_t(w(kTimerA) & 3));
    write(0, 0x24, uint8_t(w(kTimerA) >> 2));
    write(0, 0x26, b(kTimerB));
    write(0, 0x27, 0x3f);
    write(0, 0x22, 0);
}

void FmMusic::play(int song)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (!loaded_ || song < 0 || song > 0x7f)
        return;
    // 0x01bc: its header
    setW(kSongHeader, uint16_t(kSongs + w(uint16_t(kSongTable + 2 * song))));
    if (w(kStarted) == 0)
        return;
    // (0x01df waits for a fade to end: here it ends at once)
    if (w(kFadeSpeed) != 0) {
        stopSong();
        setW(kFadeSpeed, 0);
    }
    songStart();
}

void FmMusic::songStart()
{
    // 0x01ea: the song's 6 tracks cleared and pointed at their places
    for (uint16_t at = kEnded; at < 0x1969; at = uint16_t(at + 0x18))
        for (int k = 0; k < 6; ++k)
            setW(uint16_t(at + 2 * k), 0);
    const uint16_t header = w(kSongHeader);
    for (int k = 0; k < 6; ++k)
        setW(uint16_t(kPlace + 2 * k), uint16_t(w(uint16_t(header + 2 * k)) + header));
    for (int k = 0; k < 6; ++k) {
        const int di = 2 * k;
        const int bp = channelOf(di);
        voice(di, bp, 0);
        // 0x021a: meant for the pan (0xb4), but the register left by the
        // voice's last write (its fourth operator's level) is the one
        // written, as the original does
        trackWrite(di, bp, 0x4c + (bp & 0xff), 0xc0);
    }
    setW(0x12cf, 0);
    setW(kFadeSpeed, 0);
    for (int k = 0; k < 6; ++k) {
        setW(uint16_t(kLength + 2 * k), 0x30);
        setW(uint16_t(kGate + 2 * k), 0x80);
        setW(uint16_t(kWait + 2 * k), 1);
        setW(uint16_t(0x1549 + 2 * k), 5);
        setW(uint16_t(kVolume + 2 * k), 0x7f);
        setW(uint16_t(kFaded + 2 * k), 0);
    }
}

void FmMusic::fade(int speed)
{
    std::lock_guard<std::mutex> lock(mutex_);
    // 0x029f
    if (!loaded_ || w(kStarted) == 0)
        return;
    if (speed != 0) {
        setB(kFadeSpeed, uint8_t(speed));
        setB(kFadeCount, uint8_t(speed));
        setW(kFadeLevel, 0);
    } else {
        stopSong();
    }
}

void FmMusic::stopSong()
{
    // 0x02b6
    for (int k = 0; k < 6; ++k)
        endTrack(2 * k, channelOf(2 * k));
}

bool FmMusic::playing()
{
    std::lock_guard<std::mutex> lock(mutex_);
    // 0x02e3: not all the song's tracks ended
    if (!loaded_ || w(kStarted) == 0)
        return false;
    uint16_t all = 0xffff;
    for (int k = 0; k < 6; ++k)
        all &= w(uint16_t(kEnded + 2 * k));
    return all != 0xffff;
}

void FmMusic::effect(int effect)
{
    std::lock_guard<std::mutex> lock(mutex_);
    // 0x02ff: tracks 10 and 11 (on channels 0x101 and 0x102), silencing
    // the song's 4 and 5 there
    if (!loaded_ || b(kStarted) == 0 || effect < 0 || effect > 0x7f)
        return;
    for (uint16_t at = 0x131d; at < 0x1969; at = uint16_t(at + 0x18)) {
        setW(at, 0);
        setW(uint16_t(at + 2), 0);
    }
    const uint16_t header = w(uint16_t(kEffects + 2 * effect));
    for (int k = 0; k < 2; ++k)
        setW(uint16_t(kPlace + 0x14 + 2 * k), uint16_t(w(uint16_t(header + 2 + 2 * k)) + header));
    for (int k = 0; k < 2; ++k) {
        const uint16_t di = uint16_t(0x14 + 2 * k);
        setW(uint16_t(kLength + di), 0x30);
        setW(uint16_t(kGate + di), 0x80);
        setW(uint16_t(kWait + di), 1);
        setW(uint16_t(0x1549 + di), 5);
        setW(uint16_t(kVolume + di), 0x7f);
        setW(uint16_t(kFaded + di), 0);
    }
    for (int k = 0; k < 2; ++k) {
        const uint16_t di = uint16_t(0x14 + 2 * k);
        setW(uint16_t(kSilenced - 0xc + di), 0xffff);
        setW(uint16_t(kEnded + di), 0);
        setW(uint16_t(kSilenced + di), 0);
    }
}

// ---------------------------------------------------------------- the interrupt

void FmMusic::timerB()
{
    // 0x04c4: the fade, then each track's step (0x0588)
    fadeStep();
    for (int k = 0; k < 12; ++k)
        track(2 * k, channelOf(2 * k));
}

void FmMusic::timerA()
{
    // 0x051d: the slides and vibratos of the tracks that play
    for (int k = 0; k < 12; ++k) {
        const int di = 2 * k;
        if (w(uint16_t(kEnded + di)) != 0)
            continue;
        slide(di);
        vibrato(di, channelOf(di));
    }
}

void FmMusic::fadeStep()
{
    // 0x05c7: every `speed` ticks the song's tracks 4 steps softer, until
    // it is stopped
    if (w(kFadeSpeed) == 0)
        return;
    const uint16_t count = uint16_t(w(kFadeCount) - 1);
    if (count != 0) {
        setW(kFadeCount, count);
        return;
    }
    setW(kFadeCount, w(kFadeSpeed));
    for (int k = 0; k < 6; ++k) {
        setW(uint16_t(kFaded + 2 * k), w(kFadeLevel));
        volume(2 * k, channelOf(2 * k));
    }
    uint16_t level = uint16_t(w(kFadeLevel) + 4);
    if (level >= 0x80) {
        stopSong();
        level = 0;
        setW(kFadeSpeed, 0);
    }
    setW(kFadeLevel, level);
}

void FmMusic::track(int di, int bp)
{
    // 0x0622: the key let go when the note's held part ends (unless tied
    // to the next); when the note ends, the next commands and note
    uint16_t held = w(uint16_t(kHeld + di));
    if (held != 0) {
        --held;
        setW(uint16_t(kHeld + di), held);
        if (held == 0 && w(uint16_t(kTie + di)) == 0)
            keyOff(di, bp);
    }
    const uint16_t wait = uint16_t(w(uint16_t(kWait + di)) - 1);
    if (wait != 0) {
        setW(uint16_t(kWait + di), wait);
        return;
    }
    si_ = w(uint16_t(kPlace + di));
    for (int guard = 0; guard < 4096; ++guard) {
        const uint8_t al = b(si_++);
        if (al >= 0x18) {
            note(di, bp, al);
            return;
        }
        if (!command(di, bp, al))
            return;
    }
}

void FmMusic::note(int di, int bp, uint8_t al)
{
    // 0x0656: with bit 7 its length follows, else the track's own; the key
    // held for its gate's part of it
    uint8_t number;
    uint8_t length;
    if (al & 0x80) {
        number = al & 0x7f;
        length = b(si_++);
        setB(uint16_t(kWait + di), length);
    } else {
        number = al;
        setW(uint16_t(kWait + di), w(uint16_t(kLength + di)));
        length = b(uint16_t(kLength + di));
    }
    setB(uint16_t(kHeld + di), uint8_t((b(uint16_t(kGate + di)) * length * 2) >> 8));
    const uint16_t block = w(uint16_t(kNotes + 2 * number));
    setW(uint16_t(kNote + di), block);
    setW(uint16_t(kFrequency + di), uint16_t(block + w(uint16_t(kDetune + di))));
    bool restart = false;
    if (w(uint16_t(kTie + di)) == 0) {
        setW(uint16_t(kSlideWait + di), 0);
        if (w(uint16_t(kVibratoOn + di)) != 0) {
            // The vibrato from its start
            setW(uint16_t(kVibratoStep + di), 0);
            setW(uint16_t(kRateCount + di), w(uint16_t(kVibratoRate + di)));
            setW(uint16_t(kDelayCount + di), w(uint16_t(kVibratoDelay + di)));
            setW(uint16_t(kFadeCopy + di), w(uint16_t(kVibratoFade + di)));
            frequency(di, bp, w(uint16_t(kFrequency + di)));
            restart = true;
        }
    }
    if (!restart) {
        // 0x06e4
        if (w(uint16_t(kVibratoKind + di)) == 0)
            frequency(di, bp, w(uint16_t(kFrequency + di)));
        else
            vibratoStep(di, bp);
    }
    keyOn(di, bp);
    // Tied to the next note when a command 5 follows
    setW(uint16_t(kTie + di), b(si_) == 5 ? 5 : 0);
    setW(uint16_t(kPlace + di), si_);
}

bool FmMusic::command(int di, int bp, uint8_t al)
{
    // 0x0712: the table at 0x1069
    switch (al) {
    case 0:
        // 0x0c56: the track's end
        endTrack(di, bp);
        return false;
    case 1: {
        // 0x0d13: the tempo (timer B), from a song's track
        const uint8_t value = b(si_++);
        if (di < 0xc) {
            setB(kTimerB, value);
            trackWrite(di, bp, 0x26, value);
        }
        return true;
    }
    case 2: {
        // 0x0d24: a voice
        const uint8_t number = b(si_++);
        setB(uint16_t(kVoice + di), number);
        voice(di, bp, number);
        return true;
    }
    case 3:
    case 4: {
        // 0x0e35, 0x0e80: a rest of the track's length or of the one given
        keyOff(di, bp);
        setW(uint16_t(kTie + di), 0);
        const uint16_t length = al == 3 ? w(uint16_t(kLength + di)) : b(si_++);
        setW(uint16_t(kWait + di), length);
        setW(uint16_t(kHeld + di), uint16_t(length + 1));
        setW(uint16_t(kPlace + di), si_);
        return false;
    }
    case 6:
        // 0x0ec6: the volume
        setB(uint16_t(kVolume + di), b(si_++));
        volume(di, bp);
        return true;
    case 7:
        // 0x0fa5: the notes' length
        setB(uint16_t(kLength + di), b(si_++));
        return true;
    case 8:
        // 0x0fab: the gate
        setB(uint16_t(kGate + di), b(si_++));
        return true;
    case 0xa: {
        // 0x0fb2: a loop's start and how many times
        const uint8_t depth = uint8_t(b(uint16_t(kLoopDepth + di)) + 1);
        setB(uint16_t(kLoopDepth + di), depth);
        const uint16_t bx = uint16_t(uint8_t(depth - 1) * 0x18 + di);
        setB(uint16_t(kLoopCount + bx), b(si_++));
        setW(uint16_t(kLoopTimes + bx), 1);
        setW(uint16_t(kLoopPlace + bx), si_);
        return true;
    }
    case 0xb: {
        // 0x0fd9: a loop's end (its loop, 0 the last), back to its start
        // until its times are done (0: for ever); then two bytes skipped
        uint8_t loop = b(si_++);
        if (loop == 0)
            loop = b(uint16_t(kLoopDepth + di));
        uint16_t bx = uint16_t(uint8_t(loop - 1) * 0x18 + di);
        uint16_t count = w(uint16_t(kLoopCount + bx));
        if (count != 0) {
            --count;
            setW(uint16_t(kLoopCount + bx), count);
            if (count == 0) {
                setB(uint16_t(kLoopDepth + di), uint8_t(b(uint16_t(kLoopDepth + di)) - 1));
                si_ = uint16_t(si_ + 2);
                return true;
            }
        }
        const uint8_t given = b(uint16_t(si_ - 1));
        if (given != 0) {
            setB(uint16_t(kLoopDepth + di), given);
            bx = uint16_t(uint8_t(given - 1) * 0x18 + di);
        }
        setW(uint16_t(kLoopTimes + bx), uint16_t(w(uint16_t(kLoopTimes + bx)) + 1));
        si_ = w(uint16_t(kLoopPlace + bx));
        return true;
    }
    case 0xc: {
        // 0x102e: on only in that time of the loop; else on from its end
        // (the loop's end command, before its 0xff 0xff)
        const uint16_t bx = uint16_t(uint8_t(b(uint16_t(kLoopDepth + di)) - 1) * 0x18 + di);
        if (b(si_++) == b(uint16_t(kLoopTimes + bx)))
            return true;
        for (int guard = 0; guard < 0x10000; ++guard) {
            if (b(si_++) != 0xff)
                continue;
            if (b(si_++) == 0xff)
                break;
        }
        si_ = uint16_t(si_ - 4);
        return true;
    }
    case 0xd:
        // 0x1051: the detune
        setW(uint16_t(kDetune + di), uint16_t(int16_t(sb(si_++))));
        return true;
    case 0xf:
        // 0x1059: the slide
        setW(uint16_t(kSlide + di), uint16_t(int16_t(sb(si_++))));
        return true;
    case 5:
    case 9:
    case 0xe:
        // 0x0ec5, 0x0fb1, 0x1058: nothing (5 marks a tie)
        return true;
    default:
        // 0x10-0x17: the SSG's commands, not in the game's songs
        endTrack(di, bp);
        return false;
    }
}

void FmMusic::keyOff(int di, int bp)
{
    // 0x0720
    trackWrite(di, bp, 0x28, uint8_t((bp & 0xff) + (bp >= 0x100 ? 4 : 0)));
}

void FmMusic::keyOn(int di, int bp)
{
    // 0x072f
    trackWrite(di, bp, 0x28, uint8_t(((bp & 0xff) + (bp >= 0x100 ? 4 : 0)) | 0xf0));
}

uint16_t FmMusic::random(uint16_t range)
{
    // 0x0858: the seed moved a bit (bit 0 and bit 14 mixed in), then
    // (seed + 0x089f's word) * range / 65536
    const uint16_t seed = w(kRandomSeed);
    const unsigned bit = (seed & 1) ^ ((seed >> 14) & 1);
    const uint16_t next = uint16_t(seed << 1 | bit);
    setW(kRandomSeed, next);
    const uint16_t ax = uint16_t(w(0x089f) + next);
    return uint16_t((uint32_t(ax) * range) >> 16);
}

void FmMusic::slide(int di)
{
    // 0x08a3: every 8 ticks the frequency moved by the slide
    const uint16_t wait = w(uint16_t(kSlideWait + di));
    if (wait != 0) {
        setW(uint16_t(kSlideWait + di), uint16_t(wait - 1));
        return;
    }
    setW(uint16_t(kSlideWait + di), 7);
    setW(uint16_t(kFrequency + di), uint16_t(w(uint16_t(kFrequency + di)) + w(uint16_t(kSlide + di))));
}

void FmMusic::vibrato(int di, int bp)
{
    // 0x08c5
    if (w(uint16_t(kVibratoKind + di)) == 0) {
        frequency(di, bp, w(uint16_t(kFrequency + di)));
        return;
    }
    const uint16_t delay = w(uint16_t(kDelayCount + di));
    if (delay != 0) {
        setW(uint16_t(kDelayCount + di), uint16_t(delay - 1));
        return;
    }
    const uint16_t rate = w(uint16_t(kRateCount + di));
    if (rate != 0) {
        setW(uint16_t(kRateCount + di), uint16_t(rate - 1));
        vibratoMove(di, bp);
        return;
    }
    setW(uint16_t(kRateCount + di), w(uint16_t(kVibratoRate + di)));
    vibratoStep(di, bp);
}

void FmMusic::vibratoStep(int di, int bp)
{
    // 0x08f5: the next point of its table (16 bytes: where to, then 16:
    // how far to move towards the next), or kind 5's random one
    uint16_t bx;
    if (b(uint16_t(kVibratoKind + di)) == 5) {
        const uint8_t value = uint8_t(random(7) - 3);
        const uint8_t before = b(0x1129);
        setB(0x1129, value);
        setB(0x1139, uint8_t(value - before));
        bx = w(uint16_t(kVibratoTable + di));
    } else {
        const uint16_t step = w(uint16_t(kVibratoStep + di)) & 0xf;
        setW(uint16_t(kVibratoStep + di), uint16_t(step + 1));
        bx = uint16_t(w(uint16_t(kVibratoTable + di)) + step);
    }
    if (w(uint16_t(kNote + di)) == 0)
        return;
    const int depth = sb(uint16_t(kVibratoDepth + di));
    // Deeper at first, by the fade's count (0x0943)
    uint16_t fade = w(uint16_t(kVibratoFade + di));
    if (fade != 0) {
        --fade;
        setW(uint16_t(kVibratoFade + di), fade);
    }
    const int16_t at = int16_t(int16_t(sb(bx) * depth) / int16_t(fade + 1));
    setW(uint16_t(kOutput + di), uint16_t(at + w(uint16_t(kFrequency + di))));
    const int moveBy = int16_t(sb(uint16_t(bx + 0x10)) * depth) / int16_t(w(uint16_t(kVibratoFade + di)) + 1);
    const int divisor = w(uint16_t(kVibratoRate + di)) + 1;
    const int16_t move = int16_t(moveBy / divisor);
    int remainder = moveBy % divisor;
    setW(uint16_t(kMove + di), uint16_t(move));
    uint16_t sign = 1;
    if (remainder < 0) {
        remainder = -remainder;
        sign = 0xffff;
    }
    setW(uint16_t(kMoveSum + di), 0);
    setW(uint16_t(kMoveSign + di), sign);
    setW(uint16_t(kMoveFraction + di), uint16_t((uint32_t(remainder) << 16) / uint32_t(divisor)));
    vibratoMove(di, bp);
}

void FmMusic::vibratoMove(int di, int bp)
{
    // 0x099d: the frequency moved towards the next point, its fraction
    // carried
    uint16_t value = uint16_t(w(uint16_t(kOutput + di)) + w(uint16_t(kMove + di)));
    const uint32_t sum = uint32_t(w(uint16_t(kMoveSum + di))) + w(uint16_t(kMoveFraction + di));
    setW(uint16_t(kMoveSum + di), uint16_t(sum));
    if (sum > 0xffff)
        value = uint16_t(value + w(uint16_t(kMoveSign + di)));
    frequency(di, bp, value);
}

void FmMusic::frequency(int di, int bp, uint16_t value)
{
    // 0x09b7: the block and number, high byte first
    setW(uint16_t(kOutput + di), value);
    trackWrite(di, bp, 0xa4 + (bp & 0xff), uint8_t(value >> 8));
    trackWrite(di, bp, 0xa0 + (bp & 0xff), uint8_t(value));
}

void FmMusic::endTrack(int di, int bp)
{
    // 0x0c57: the track's end: its key let go and its sound cut (the
    // release at its fastest); an effect's lets the song's track on its
    // channel be heard again, with its voice
    if (w(uint16_t(kEnded + di)) != 0)
        return;
    setW(uint16_t(kEnded + di), 0xffff);
    setW(uint16_t(kPlace + di), kNothing);
    setW(uint16_t(kFaded + di), 0x7f);
    if (w(uint16_t(kSilenced + di)) == 0) {
        keyOff(di, bp);
        for (int op = 0; op < 4; ++op)
            trackWrite(di, bp, 0x80 + (bp & 0xff) + 4 * op, 0xff);
        volume(di, bp);
    }
    if (di < 0xc)
        return;
    setW(uint16_t(kSilenced + di), 0xffff);
    const int song = di - 0xc;
    setW(uint16_t(kSilenced + song), 0);
    voice(song, bp, b(uint16_t(kVoice + song)));
    frequency(song, bp, 0);
}

void FmMusic::voice(int di, int bp, uint8_t number)
{
    // 0x0d29: a voice of PRI.TON: the operators' detune and multiple, their
    // levels (kept, written with the volume), attack, decays, sustain and
    // release; feedback and algorithm; both speakers; its vibrato
    uint16_t at = uint16_t(kVoices + number * 0x20);
    const int ch = bp & 0xff;
    for (int op = 0; op < 4; ++op)
        trackWrite(di, bp, 0x30 + ch + 4 * op, b(at++));
    for (int op = 0; op < 4; ++op)
        setB(uint16_t(kLevels + di + 0x18 * op), uint8_t(0x7f - b(at++)));
    for (int k = 0; k < 12; ++k)
        trackWrite(di, bp, 0x50 + ch + 4 * k, b(at++));
    for (int op = 0; op < 4; ++op) {
        setB(uint16_t(0x1591 + di + 0x18 * op), b(at));
        trackWrite(di, bp, 0x80 + ch + 4 * op, b(at++));
    }
    const uint8_t algorithm = b(at++);
    setB(uint16_t(kAlgorithm + di), algorithm & 7);
    trackWrite(di, bp, 0xb0 + ch, algorithm);
    trackWrite(di, bp, 0xb4 + ch, 0xc0);
    const uint8_t kind = b(at++);
    setB(uint16_t(kVibratoKind + di), kind);
    setW(uint16_t(kVibratoTable + di), uint16_t(kind * 0x20 + kVibratos));
    setB(uint16_t(kVibratoOn + di), b(at++));
    setB(uint16_t(kVibratoRate + di), b(at++));
    setB(uint16_t(kVibratoDepth + di), b(at++));
    setW(uint16_t(kVibratoDelay + di), w(at));
    at = uint16_t(at + 2);
    setB(uint16_t(kVibratoFade + di), b(at));
    volume(di, bp);
}

void FmMusic::volume(int di, int bp)
{
    // 0x0ecb: the operators that sound (by the algorithm) at the volume
    // less the fade; the others at their own level
    const uint8_t algorithm = b(uint16_t(kAlgorithm + di));
    const int ch = bp & 0xff;
    if (algorithm >= 7)
        carrier(di, bp, 0x40, 0);
    else
        trackWrite(di, bp, 0x40 + ch, uint8_t(b(uint16_t(kLevels + di)) ^ 0x7f));
    if (algorithm >= 5)
        carrier(di, bp, 0x44, 0x18);
    else
        trackWrite(di, bp, 0x44 + ch, uint8_t(b(uint16_t(kLevels + 0x18 + di)) ^ 0x7f));
    if (algorithm >= 4)
        carrier(di, bp, 0x48, 0x30);
    else
        trackWrite(di, bp, 0x48 + ch, uint8_t(b(uint16_t(kLevels + 0x30 + di)) ^ 0x7f));
    carrier(di, bp, 0x4c, 0x48);
}

void FmMusic::carrier(int di, int bp, int reg, int op)
{
    // 0x0f3e
    int level = b(uint16_t(kVolume + di)) - b(uint16_t(kFaded + di));
    if (level < 0)
        level = 0;
    const unsigned product = unsigned(b(uint16_t(kLevels + op + di))) * uint8_t(level + 1) * 2;
    trackWrite(di, bp, reg + (bp & 0xff), uint8_t(0x7f - uint8_t(product >> 8)));
}

} // namespace pop1towns
