#pragma once

// The FM Towns game's FM music and sound effects, as the CD's sound driver
// TPLAY_R.COM plays them (MAIN.COM loads it and calls it by INT 50h): 12
// tracks read from the player's files (its voices PRI.TON, its songs
// TMD.DAT, its effects inside TPLAY_R.COM), 6 for a song and the others
// for the effects, each on one of the 6 channels of the machine's FM chip
// (a YM3438, emulated by Nuked OPN2); an effect's track silences the
// song's on its channel while it plays. The driver works on its own memory
// (the three files where MAIN.COM puts them) at the addresses the original
// uses. Its tracks move at the chip's timer B, its vibratos and slides at
// timer A. Its other path, for an SSG chip the FM Towns has not, is not
// used by the game and not made. See docs/POP1_FMTOWNS.md, "El sonido".

#include <array>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>

#include "core/pop1towns/gameCd.h"

namespace pop1towns {

struct FmChip;

class FmMusic {
public:
    FmMusic();
    ~FmMusic();
    FmMusic(const FmMusic&) = delete;
    FmMusic& operator=(const FmMusic&) = delete;

    // Reads TPLAY_R.COM, PRI.TON and TMD.DAT from the CD and starts the
    // driver (function 1, as 1000:02f9 calls it). False, with a reason in
    // `error`, if a file is missing.
    bool load(const GameCd& cd, std::string& error);

    // Function 2: song `song` of TMD.DAT from its start
    void play(int song);
    // Function 3: the song faded out (a step every `speed` ticks), or
    // stopped at once with 0
    void fade(int speed);
    // Function 4: whether a song plays
    bool playing();
    // Function 5: sound effect `effect`
    void effect(int effect);

    // Adds the chip's sound of the next `frames` stereo frames at `rate`
    // to `stereo`, from the sound's thread
    void mix(int16_t* stereo, int frames, int rate);

    // Not the original's: the songs' volume and the effects' (0 to 1; the
    // two channels of the effects while one plays, the rest the songs')
    void setVolumes(float music, float effects);

private:
    // The driver's memory
    uint8_t b(uint16_t at) const { return mem_[at]; }
    int8_t sb(uint16_t at) const { return int8_t(mem_[at]); }
    uint16_t w(uint16_t at) const { return uint16_t(mem_[at] | mem_[uint16_t(at + 1)] << 8); }
    void setB(uint16_t at, uint8_t v) { mem_[at] = v; }
    void setW(uint16_t at, uint16_t v)
    {
        mem_[at] = uint8_t(v);
        mem_[uint16_t(at + 1)] = uint8_t(v >> 8);
    }
    // A track's channel (bp): 0-2 or 0x100-0x102
    static int channelOf(int di) { return (di / 2) % 6 < 3 ? (di / 2) % 6 : 0x100 + (di / 2) % 6 - 3; }

    // The chip's registers (0x0c1b: the second part for a channel's
    // registers of 0x100-0x102); 0x0c13: not while the track is silenced
    void write(int bp, int reg, uint8_t value);
    void trackWrite(int di, int bp, int reg, uint8_t value);

    void start();                       // 0x0059
    void songStart();                   // 0x01ea
    void stopSong();                    // 0x02b6
    void timerB();                      // 0x05c7, 0x0588
    void timerA();                      // 0x051d
    void fadeStep();                    // 0x05c7
    void track(int di, int bp);         // 0x0622
    void note(int di, int bp, uint8_t al);  // 0x0656
    bool command(int di, int bp, uint8_t al);  // 0x0712: false when the track stops reading
    void keyOff(int di, int bp);        // 0x0720
    void keyOn(int di, int bp);         // 0x072f
    uint16_t random(uint16_t range);    // 0x0858
    void slide(int di);                 // 0x08a3
    void vibrato(int di, int bp);       // 0x08c5
    void vibratoStep(int di, int bp);   // 0x08f5
    void vibratoMove(int di, int bp);   // 0x099d
    void frequency(int di, int bp, uint16_t value);  // 0x09b7
    void endTrack(int di, int bp);      // 0x0c57
    void voice(int di, int bp, uint8_t number);  // 0x0d29
    void volume(int di, int bp);        // 0x0ecb
    void carrier(int di, int bp, int reg, int op);  // 0x0f3e

    // The emulated chip at its own rate, a sample at a time
    void chipSample(int& left, int& right);

    std::array<uint8_t, 0x10000> mem_{};
    bool loaded_ = false;
    uint16_t si_ = 0;                   // the track's reading place
    FmChip* chip_ = nullptr;          // the emulated chip (Nuked OPN2)
    struct Write {
        uint8_t port;                   // 0 the first part, 2 the second
        uint8_t reg;
        uint8_t value;
    };
    std::deque<Write> writes_;          // waiting for the chip
    int timerA_ = 0;                    // samples counted
    int timerB_ = 0;
    uint16_t timerAValue_ = 0;          // registers 0x24-0x25, 0x26
    uint8_t timerBValue_ = 0;
    double position_ = 0;               // between the chip's samples, for `mix`
    std::array<int, 2> last_{};         // the chip's last two samples
    std::array<int, 2> next_{};
    std::mutex mutex_;
    float musicVolume_ = 1.0f;
    float effectsVolume_ = 1.0f;
};

} // namespace pop1towns
