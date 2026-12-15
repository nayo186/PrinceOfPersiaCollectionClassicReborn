#pragma once

// The music as PRINCE.EXE plays it on a Tandy 1000 (or a PCjr): its own
// Tandy driver (1cc8:c34c, its data in DS:351c-3551) plays MIDI channels 0
// to 2 of MIDISND*.DAT on the three tones of the Tandy's sound chip, one a
// channel, each note with a volume envelope (rise, fall, hold, release)
// from PRINCE.DAT resource 2. The chip is emulated (util/sn76496.h).

#include <array>
#include <cstdint>
#include <vector>

#include "core/pop1dos/musicDriver.h"
#include "core/pop1dos/princeExe.h"
#include "util/sn76496.h"

namespace pop1dos {

class TandyMusic : public MusicDriver {
public:
    TandyMusic();

    // Reads the driver's table of notes from the exe and the instruments
    // (PRINCE.DAT resource 2: their number, then 5 bytes each); starts the
    // driver as the game does when it starts (init, instruments). The 1.0's
    // driver (1c79:890e) is the same but for the pitch bend, the controllers
    // and the system exclusive, which it leaves out.
    void load(const PrinceExe& exe, const std::vector<uint8_t>& instruments);

private:
    // A voice (DS:351c + 13 a voice), one a MIDI channel
    struct Voice {
        int note = 0;           // 351c, transposed
        int loudness = 0;       // 351d: the velocity / 16 - 4
        int instrument = 0;     // 351f: its first byte in bank_
        int stage = 0;          // 3523: 0 off, 1 rise, 2 fall, 3 hold, 4 release
        int steps = 0;          // 3524: ticks left in the stage
        int level = 0;          // 3525: 0-15, times 256
        int step = 0;           // 3527: added to the level each tick
    };

    // The driver's functions, by the number the game calls them with
    void reset() override;                          // 2 and 4 (1cc8:c63e)
    void tick() override;                           // 3 (1cc8:c3f4)
    void noteOff(int channel, int note);            // 0x80 (1cc8:c4ac)
    void noteOn(int channel, int note, int velocity); // 0x90 (1cc8:c4a8)
    void controller(int number, int value);         // 0xB0 (1cc8:c438)
    void programChange(int channel, int program);   // 0xC0 (1cc8:c61b)
    void pitchBend(int channel, int lsb, int msb);  // 0xE0 (1cc8:c596)
    void sysex(const std::vector<uint8_t>& data);   // 0xF0 (1cc8:c68c)
    void dispatch(const util::MidiMessage& message) override;
    void generate(int16_t* stereo) override;

    void startStage(int voice, int stage);          // 1cc8:c509
    void writeDivider(int voice, int divider);      // 1cc8:c6d7
    void writeVolume(int voice);                    // 1cc8:c6f8
    uint8_t instrumentByte(const Voice& voice, int at) const;
    int divider(int note) const;

    util::Sn76496 chip_;
    bool v10_ = false;                      // the 1.0's driver

    // From the exe
    std::array<uint16_t, 128> dividers_{};  // 1cc8:c72e: the chip's divider of each note (0: none)

    std::vector<uint8_t> bank_;             // 3546: 5 bytes an instrument
    int instrumentCount_ = 0;               // 3545

    // The driver's state
    std::array<Voice, 3> voices_{};
    int bendRange_ = 0x0C00;                // 354a: semitones * 256
    int rpn_ = 0xFFFF;                      // 354c
    int transpose_ = 0;                     // 3550
    int volume_ = 15;                       // 3551: the loudest a voice goes
};

} // namespace pop1dos
