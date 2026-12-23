#pragma once

// The music with a Sound Blaster Pro, as the game plays it: its MIDI player
// (2129:2ffa: each channel through its table at DS:2073, with the game's own
// system exclusive commands for this card, 0x21) gives the messages to the
// card's driver, MSB_PRO.DRV (copied as MIDI.DRV by the setup), here
// translated: 9 melodic voices of the FM chip at port 388h (an OPL2, emulated
// with Nuked OPL3), each with one of the 128 instruments of PRESETS.DEF
// (docs/POP2_EXE.md, "La música con el Sound Blaster"). Its tables (the
// notes' frequencies, each voice's operators) are read from the player's
// driver. The songs are those of NISMIDI.DAT, timed by the sample.

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "util/midiFile.h"

struct _opl3_chip;

namespace pop2dos {

class FmMusic {
public:
    // The samples a second render() gives (the chip's own rate)
    static constexpr int kRate = 49716;

    FmMusic();
    ~FmMusic();

    // The driver (MSB_PRO.DRV) started as the game does (2129:3250): its
    // init (function 1), the instruments of PRESETS.DEF (function 6: their
    // number, then 16 bytes each) and the full volume (function 5 with 15).
    // False if `driver` or `presets` is not such a file.
    bool load(const std::vector<uint8_t>& driver, const std::vector<uint8_t>& presets);

    // Starts a song (kept by the caller while it plays), in place of the one
    // playing (2129:2df0: the channels' silences undone, the driver reset);
    // one that loops plays again from its start when it ends. From `fromMs`
    // milliseconds on: what the song sets before that point is sent, but
    // its notes (ours: to go on with a song on another device)
    void play(const util::MidiSong* song, bool loops = false, double fromMs = 0);
    // True while `song` plays (the game's DS:209e, cleared at its end)
    bool playing(const util::MidiSong* song);
    // Stops the song (2129:2efd: the driver reset)
    void stop();

    // Makes `frames` stereo samples (left, right) at kRate. Called by the
    // sound output, from its own thread.
    void render(int16_t* stereo, int frames);

private:
    // The game's player (2129:2ffa): a message through the channels' table
    void send(const util::MidiMessage& message);

    // MSB_PRO.DRV
    void reset();
    void noteOn(int channel, int note, int velocity);
    void noteOff(int channel, int note);
    void control(int channel, int number, int value);
    void pitchBend(int channel, int low, int high);
    void systemExclusive(const std::vector<uint8_t>& data);
    void loadVoice(int voice, const uint8_t* preset, int velocity);
    void loadOperator(int op, const uint8_t* bytes, bool scaled, int velocity);
    void percussion(int kind, const uint8_t* preset, int velocity);
    void setFrequency(int voice, int channel, int note);
    int freeVoice();
    void write(int reg, int value);

    std::unique_ptr<_opl3_chip> chip_;
    std::mutex mutex_;
    bool loaded_ = false;

    // The game's player: each channel's table entry (DS:2073: bit 7 silent,
    // the low bits the driver's channel) and its flag DS:2071
    std::array<uint8_t, 16> channelMap_{};
    bool skipChannel15_ = false;

    // The driver's tables: the notes' F-numbers from a semitone below the
    // octave (+0x14f), the two operators of each voice (+0x2b6), and for each
    // kind of percussion its operator, voice and rhythm bit (+0x2de, +0x2e4,
    // +0x2ea)
    std::array<uint16_t, 14> fnumbers_{};
    std::array<uint8_t, 18> slots_{};
    std::array<uint8_t, 6> percussionSlot_{}, percussionVoice_{}, percussionBit_{};

    // The driver's memory
    std::array<uint8_t, 256> registers_{};   // what was written (+0x16b)
    std::vector<uint8_t> presets_;           // 16 bytes each (+0x29b)
    std::array<uint8_t, 16> program_{};      // each channel's instrument (+0x26d)
    std::array<uint8_t, 9> voiceNote_{};     // 0: free (+0x27f)
    std::array<uint8_t, 9> voiceChannel_{};  // (+0x288)
    std::array<uint8_t, 9> voiceKey_{};      // its B0 register (+0x291)
    std::array<uint16_t, 16> bend_{};        // semitones and 1/256 (+0x2f2)
    std::array<int16_t, 16> bendWay_{};      // 1 up, -1 down, 0 none (+0x312)
    int nextVoice_ = 0;                      // (+0x14d)
    int8_t transpose_ = 0;                   // (+0x2b4)
    uint8_t parameter_ = 0xFF;               // the registered parameter chosen (+0x332)
    uint8_t bendRange_ = 12;                 // semitones (+0x334)

    // The song playing
    const util::MidiSong* song_ = nullptr;
    bool loops_ = false;                     // it plays again from its start
    size_t nextMessage_ = 0;
    double timeMs_ = 0;
};

} // namespace pop2dos
