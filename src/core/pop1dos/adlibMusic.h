#pragma once

// The music as PRINCE.EXE plays it on an AdLib or Sound Blaster: its own
// AdLib driver (1cc8:b048, data at 1b4c:0000 of the program's image) turns
// the MIDI messages of MIDISND*.DAT into writes to the FM chip, with the
// instruments of PRINCE.DAT resource 1. The chip is emulated by Nuked OPL3.

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/pop1dos/musicDriver.h"
#include "core/pop1dos/princeExe.h"
#include "util/midiFile.h"

struct _opl3_chip;

namespace pop1dos {

class AdlibMusic : public MusicDriver {
public:
    AdlibMusic();
    ~AdlibMusic() override;

    // Reads the driver's tables from the exe and the instruments (PRINCE.DAT
    // resource 1: their number, then 16 bytes each); starts the driver as
    // the game does when it starts (init, instruments, full volume). The
    // 1.0's driver (1c79:68fe) is the same but for the pitch bend and the
    // controllers, which it leaves out.
    void load(const PrinceExe& exe, const std::vector<uint8_t>& instruments);

private:
    // The driver's functions, by the number the game calls them with
    void reset() override;                          // 2 and 4 (1cc8:b172)
    void setVolume(int volume);                     // 5 (1cc8:b1ad)
    void noteOff(int channel, int note);            // 0x80 (1cc8:b325)
    void noteOn(int channel, int note, int velocity); // 0x90 (1cc8:b2b4)
    void controller(int number, int value);         // 0xB0 (1cc8:b383)
    void programChange(int channel, int program);   // 0xC0 (1cc8:b256)
    void pitchBend(int channel, int lsb, int msb);  // 0xE0 (1cc8:b3ae)
    void sysex(const std::vector<uint8_t>& data);   // 0xF0 (1cc8:b11c)
    void dispatch(const util::MidiMessage& message) override;
    void generate(int16_t* stereo) override;

    void write(int reg, int value);                 // 1cc8:b626
    void setDefaultPrograms();                      // 1cc8:b265
    void keyOffAll();                               // 1cc8:b286
    int allocVoice();                               // 1cc8:b5f0
    void loadInstrument(int voice, size_t instrument, int channel); // 1cc8:b423
    void loadOperator(int slot, size_t& at, bool scaled);           // 1cc8:b452
    void releaseVoice(int voice);                   // 1cc8:b4d0
    void setFrequency(int voice, int channel, int note);            // 1cc8:b55d

    std::unique_ptr<_opl3_chip> chip_;
    bool v10_ = false;                  // the 1.0's driver

    // From the exe (1b4c:xxxx)
    std::array<int, 14> fnumbers_{};    // 0x30: note -1 to 12 of an octave
    std::array<uint8_t, 18> slots_{};   // 0x197: the two operators of each voice

    std::vector<uint8_t> bank_;         // 16 bytes an instrument
    int instrumentCount_ = 0;           // 0x17b

    // The driver's state (its data segment)
    std::array<uint8_t, 256> shadow_{}; // 0x4c: last value written to each register
    int nextVoice_ = 0;                 // 0x2e
    int channelMask_ = 0xFFFF;          // 0x14c
    std::array<int, 16> programs_{};    // 0x14e
    std::array<int, 9> voiceNote_{};    // 0x160 (0: free)
    std::array<int, 9> voiceChannel_{}; // 0x169
    std::array<uint8_t, 9> voiceB0_{};  // 0x172
    int voices_ = 9;                    // 0x190
    int velocity_ = 0;                  // 0x193
    int attenuation_ = 0;               // 0x194: the master volume, 0 loudest
    int transpose_ = 0;                 // 0x195
    std::array<int, 16> bendAmount_{};  // 0x1d3: semitones * 256 + fraction
    std::array<int, 16> bendSign_{};    // 0x1f3: 1 up, -1 down, 0 none
    int rpn_ = 0xFF;                    // 0x213
    int rpnFine_ = 0;                   // 0x214
    int bendRange_ = 12;                // 0x215
};

} // namespace pop1dos
