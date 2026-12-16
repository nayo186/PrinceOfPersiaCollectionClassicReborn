#pragma once

// The Super Nintendo's sound unit, written here from its documented
// behaviour: the SPC700 processor with its 64 KB of RAM, three timers and
// four ports to the main processor, and the S-DSP that mixes 8 voices of
// BRR samples (envelopes, noise, pitch modulation, echo) at 32 kHz. It
// runs the game's own sound program, uploaded by the game into its RAM.
// The boot ROM (IPL) is not emulated: uploads are written straight into RAM.

#include <array>
#include <cstdint>
#include <vector>

namespace util {

class SnesApu {
public:
    SnesApu() { reset(); }

    void reset();

    // The sound RAM (for uploads), and the mixer's 128 registers (for the tests)
    uint8_t* ram() { return ram_.data(); }
    const uint8_t* ram() const { return ram_.data(); }
    const uint8_t* dspRegisters() const { return dsp_.data(); }

    // Start the processor at `pc` (after an upload)
    void start(uint16_t pc);

    // Not the chip's: the voices playing samples numbered below `split`
    // mixed at `lowPercent` of their volume, the others at `highPercent`
    // (a game whose program keeps its music and its effects apart that way
    // gives each its own volume); 100 and 100, the chip as it is
    void setGroupVolumes(int split, int lowPercent, int highPercent)
    {
        groupSplit_ = split;
        groupPercent_[0] = lowPercent;
        groupPercent_[1] = highPercent;
    }

    // The main processor's side of the four ports ($2140-$2143)
    uint8_t readPort(int i) const { return out_[size_t(i & 3)]; }
    void writePort(int i, uint8_t value) { in_[size_t(i & 3)] = value; }
    // The sound unit's side of a port, as the boot code leaves it
    void setOutPort(int i, uint8_t value) { out_[size_t(i & 3)] = value; }

    // Runs the sound unit for `cycles` of its clock (1.024 MHz); every 32
    // cycles a stereo sample (32 kHz) is added to the output
    void run(int cycles);

    // The samples made so far (left, right, left...), taken
    std::vector<int16_t> takeSamples();

    // The samples made so far, without taking them
    size_t pendingSamples() const { return samples_.size() / 2; }

private:
    // Processor
    uint8_t read(uint16_t address);
    void write(uint16_t address, uint8_t value);
    uint8_t readDp(uint8_t address) { return read(uint16_t(dpBase() | address)); }
    void writeDp(uint8_t address, uint8_t value) { write(uint16_t(dpBase() | address), value); }
    uint16_t readDpWord(uint8_t address);
    uint16_t dpBase() const { return (psw_ & 0x20) ? 0x100 : 0; }
    uint8_t fetch() { return read(pc_++); }
    uint16_t fetchWord();
    void push(uint8_t v) { ram_[0x100 | sp_] = v; --sp_; }
    uint8_t pop() { ++sp_; return ram_[0x100 | sp_]; }
    void setNZ(uint8_t v);
    int step();   // one instruction: its cycles
    void tickTimers(int cycles);

    // Sound mixer
    void dspWrite(uint8_t address, uint8_t value);
    uint8_t dspRead(uint8_t address);
    void dspSample();
    struct Voice {
        uint16_t blockAddress = 0;   // the BRR block being played
        int blockSample = 16;        // the next sample of the block (16: the next block)
        int16_t decoded[16] = {};
        int16_t history[4] = {};     // the last 4 samples played (newest last)
        int16_t brrPrev1 = 0, brrPrev2 = 0;
        uint32_t pitchCounter = 0;
        int envelope = 0;
        int envelopeMode = 3;        // 0 attack, 1 decay, 2 sustain, 3 release
        int keyOnDelay = 0;
        int output = 0;
        bool endReached = false;
    };
    void decodeBlock(Voice& v);
    void keyOn(int n);
    void updateEnvelope(int n);
    bool rateTick(int rate) const;

    std::array<uint8_t, 0x10000> ram_ = {};
    uint8_t a_ = 0, x_ = 0, y_ = 0, sp_ = 0xef, psw_ = 0x02;
    uint16_t pc_ = 0;
    bool stopped_ = true;
    std::array<uint8_t, 4> in_ = {}, out_ = {};
    uint8_t control_ = 0, dspAddress_ = 0;
    std::array<uint8_t, 3> timerTarget_ = {}, timerCounter_ = {}, timerStage_ = {};
    std::array<int, 3> timerDivider_ = {};
    int cycleRemainder_ = 0;
    int sampleClock_ = 0;

    std::array<uint8_t, 128> dsp_ = {};
    std::array<Voice, 8> voices_ = {};
    int counter_ = 0;              // the envelope rates' common counter
    int groupSplit_ = 0x100;       // setGroupVolumes
    int groupPercent_[2] = {100, 100};
    int noise_ = 0x4000;
    int echoOffset_ = 0, echoLength_ = 0;
    std::array<std::array<int, 8>, 2> echoHistory_ = {};
    int echoHistoryPos_ = 0;
    uint8_t konPending_ = 0;
    bool everyOther_ = false;
    std::vector<int16_t> samples_;
};

} // namespace util
