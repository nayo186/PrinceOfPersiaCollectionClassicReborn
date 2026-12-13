#pragma once

// The music as PRINCE.EXE plays it on a Game Blaster (Creative Music
// System): its own driver (1cc8:b650, data at 1b6e:0000 of the program's
// image) gives the notes of MIDISND*.DAT to the twelve tones of the card's
// two sound chips, the first free one each time, with a volume envelope
// (rise, fall, hold with tremolo) and vibrato. The envelope comes from the
// first instrument of PRINCE.DAT resource 1 for every channel: the driver
// adds the program to a register it does not read (1cc8:b889). The even
// channels sound on the right, the odd ones on the left. The chips are
// emulated (util/saa1099.h).

#include <array>
#include <cstdint>
#include <vector>

#include "core/pop1dos/musicDriver.h"
#include "core/pop1dos/princeExe.h"
#include "util/saa1099.h"

namespace pop1dos {

class GameBlasterMusic : public MusicDriver {
public:
    GameBlasterMusic();

    // Reads the driver's tables from the exe and the instruments (PRINCE.DAT
    // resource 1: their number, then 16 bytes each); starts the driver as
    // the game does when it starts (init, instruments, sound on).
    void load(const PrinceExe& exe, const std::vector<uint8_t>& instruments);

private:
    // How a channel plays its notes (0x264 + 12 a channel)
    struct ChannelSound {
        int rise = 0;           // +0: added to the volume each tick
        int fall = 0;           // +1: taken from it each tick
        int hold = 0;           // +2: the volume it falls to
        int release = 0;        // +3: taken from it each tick after the note
        int octaveUp = 0;       // +4
        int vibrato = 0;        // +5: 1 on
        int vibratoTicks = 0;   // +6
        int tremolo = 0;        // +7: its size, 0 off
        int tremoloTicks = 0;   // +8
    };
    // One of the twelve tones (0x8c + 0x1e a voice)
    struct Voice {
        int amplitudeAt = 0;    // +0: its amplitude in shadow_ (the frequency 6 after)
        int octaveAt = 0;       // +2: its octave in shadow_
        int sides = 0;          // +4: 0x0F left, 0xF0 right
        int hold = 0;           // +5
        int rise = 0;           // +6
        int peak = 0xFF;        // +7
        int fall = 0;           // +8
        int release = 0;        // +0a
        int vibrato = 0;        // +0c
        int vibratoTicks = 0;   // +0d
        int vibratoStep = 0;    // +0e
        int vibratoLeft = 0;    // +0f
        int tremolo = 0;        // +10
        int tremoloTicks = 0;   // +11
        int tremoloStep = 0;    // +12
        int tremoloLeft = 0;    // +13
        int stage = 0;          // +14: 0 rise, 1 fall, 2 hold
        int volume = 0;         // +16: 0-255
        int octave = 0;         // +17
        int frequency = 0;      // +18
        int octaveUp = 0;       // +19
        int note = 0;           // +1a
        int channel = 0xFF;     // +1d: 0xFF free
    };

    // The driver's functions, by the number the game calls them with
    void reset() override;                          // 2 and 4 (1cc8:b743)
    void tick() override;                           // 3 (1cc8:b9ea)
    void noteOff(int channel, int note);            // 0x80 (1cc8:b815)
    void noteOn(int channel, int note, int velocity); // 0x90 (1cc8:b7d2)
    void programChange(int channel, int program);   // 0xC0 (1cc8:b764)
    void sysex(const std::vector<uint8_t>& data);   // 0xF0 (1cc8:b6c6)
    void dispatch(const util::MidiMessage& message) override;
    void generate(int16_t* stereo) override;

    void writePairs(const std::vector<uint8_t>& pairs); // 1cc8:b7b5, to both chips
    void resetChannels();                           // 1cc8:b778
    void setChannelSound(int channel);              // 1cc8:b86c
    void startVoice(Voice& voice, int channel, int note); // 1cc8:b906
    void writeShadow();                             // 1cc8:bb3c
    uint8_t instrumentByte(int at) const;

    std::array<util::Saa1099, 2> chips_;

    // From the exe (1b6e:xxxx)
    std::vector<uint8_t> resetPairs_;       // 0x56: register, value; 9 of them
    std::array<uint8_t, 12> frequencies_{}; // 0x1f4, every 4th byte: a note of the octave
    std::array<uint8_t, 16> riseTable_{};   // 0x224
    std::array<uint8_t, 16> fallTable_{};   // 0x234
    std::array<uint8_t, 16> holdTable_{};   // 0x244
    std::array<uint8_t, 16> releaseTable_{}; // 0x254

    std::vector<uint8_t> bank_;             // 0x37: 16 bytes an instrument
    int instrumentCount_ = 0;               // 0x36

    // The driver's state
    std::array<ChannelSound, 16> channels_{};
    std::array<Voice, 12> voices_{};
    std::array<uint8_t, 30> shadow_{};      // 0x6e: the chips' registers, to write
    bool dirty_ = false;                    // 0x51
    int channelMask_ = 0xFFFF;              // 0x24
    int soundOn_ = 0;                       // 0x4e: the volume, only 0 or not
    int transpose_ = 0;                     // 0x4f
};

} // namespace pop1dos
