#pragma once

// The sounds and the music, as PRINCE.EXE plays them, on one of the
// devices its setup offers, emulated: a Sound Blaster (the songs of
// MIDISND1-2.DAT on its FM chip with the original's AdLib driver, the
// effects digitized from DIGISND1-3.DAT), General MIDI (the songs on the
// system's MIDI synthesizer, the effects digitized), a Tandy (the songs on
// its three tones with the original's Tandy driver, the effects digitized
// through its DAC), a Game Blaster (the songs on its two chips with the
// original's driver, the effects of IBM_SND1-2.DAT on the PC's speaker) or
// the PC's speaker alone (both from IBM_SND1-2.DAT). The number of a sound
// is its resource 10000 + n in every file. play_sound (1000:1480) asks for
// a sound, play_next_sound (1000:14bf) starts it if the one playing lets it
// (the exe's tables of priorities and interruptible sounds). An effect and
// a song play side by side, each stopping only the one of its kind; the
// speaker is one, as in the original: on it a new sound stops the one
// before. Whether a sound still plays is counted in ticks from its length,
// so the game goes the same with the sound muted.

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "core/pop1dos/adlibMusic.h"
#include "core/pop1dos/gameBlasterMusic.h"
#include "core/pop1dos/pcSpeaker.h"
#include "core/pop1dos/princeExe.h"
#include "core/pop1dos/tandyMusic.h"
#include "util/midiFile.h"

namespace pop1dos {

class Sound {
public:
    // The devices, as the header says
    enum class Device { SoundBlaster, GeneralMidi, Tandy, GameBlaster, Speaker };

    Sound() : speaker_(MusicDriver::kRate) {}

    ~Sound();

    // Reads the sounds from the game folder. A missing sound file only leaves
    // its sounds silent. Returns false if a file is damaged; `error` says why.
    bool load(const std::string& gameFolder, const PrinceExe& exe, std::string& error);

    // play_sound (1000:1480): asks for sound `id`, kept for play_next_sound
    // unless the sound already asked for has a higher priority.
    void play_sound(int id);
    // The sound on or off (Ctrl+S, 1cc8:66d5): off, nothing new is heard.
    void setEnabled(bool enabled);
    // No sound asked for (DS:425e = -1).
    void clear_next_sound() { nextSound_ = -1; }
    // play_next_sound (1000:14bf): starts the sound asked for, if the one
    // playing can be cut and does not have a higher priority.
    void play_next_sound();
    // play_sound_from_buffer (1cc8:6698): starts sound `id` now.
    void play_now(int id);
    // play_sound_from_buffer (1c79:7220 in the 1.0) with a speaker sound the
    // exe keeps (header and notes as in IBM_SND*.DAT): on the speaker with
    // any device, as an effect.
    void play_speaker_data(const std::vector<uint8_t>& data);
    // stop_sounds (1cc8:667f)
    void stop_sounds();
    // check_sound_playing (1cc8:6723)
    bool check_sound_playing() const { return digiTicksLeft_ > 0 || songTicksLeft_ > 0; }
    // Whether sound `id` can be cut by another (DS:25ec, read from the exe at
    // load; the exit door changes its own, 1000:8ff1).
    void setInterruptible(int id, bool interruptible);
    // The sound started last (DS:451e).
    int current() const { return currentSound_; }

    // One tick (1/60 s) of time.
    void tick();

    // The device from now on (the Sound Blaster at first): the song playing
    // goes on there from where it was; the effect playing is cut if it moves.
    void setDevice(Device device);
    // The volumes, 0 to 100 (100 at first).
    void setVolumes(int music, int effects);
    // Everything heard stops where it is, or goes on (the game's menu).
    void pause(bool paused);

    // For tests: song `id` as the device plays it (sound `id`, on the PC's
    // speaker), to its end and a second more, in stereo samples at
    // MusicDriver::kRate. Empty if there is no such sound, or on General MIDI.
    std::vector<int16_t> renderSong(int id) const;

private:
    struct Entry {
        int type = -1;              // 1 digitized, 2 MIDI; -1 none
        int rate = 0;
        std::vector<uint8_t> samples;
        util::MidiSong song;
        int ticks = 0;              // its length
    };
    bool loadFile(const std::string& path, std::string& error);
    void loadSpeakerFile(const std::string& path);
    // Whether sound `id` is a song (else an effect)
    bool isSong(int id) const;
    // The driver that plays the songs of `device` (none: MIDI or speaker)
    MusicDriver* driver(Device device);
    // Whether `device` plays the effects on the speaker (else digitized)
    static bool effectsOnSpeaker(Device device);
    // Starts song `id` on the device, `fromTicks` into it; its ticks left
    // (0 if it is not there or has ended)
    int startSong(int id, int fromTicks);
    // The speaker sound `id`, `fromTicks` into it; its ticks left
    int startSpeaker(int id, int fromTicks, bool song);
    // Fills the music output: the device's driver and the speaker, at their volumes
    void renderMusic(int16_t* stereo, int frames);

    const PrinceExe* exe_ = nullptr;
    std::vector<uint8_t> instruments_;        // PRINCE.DAT resource 1 (AdLib, Game Blaster)
    std::vector<uint8_t> tandyInstruments_;   // resource 2
    std::vector<Entry> sounds_;
    std::vector<uint8_t> interruptible_;  // DS:25ec
    bool enabled_ = true;                 // DS:3188
    int nextSound_ = -1;            // DS:425e
    int currentSound_ = 0;          // DS:451e
    int digiTicksLeft_ = 0;         // the effect playing
    int songTicksLeft_ = 0;         // the song playing
    int songId_ = -1;
    int songTicks_ = 0;             // how long the song has played
    Device device_ = Device::SoundBlaster;
    // Read by the sound output's thread too
    std::atomic<float> musicVolume_{ 1.0f };
    std::atomic<float> effectsVolume_{ 1.0f };
    std::atomic<bool> speakerSong_{ false };    // the speaker plays a song (else an effect)
    std::atomic<MusicDriver*> playing_{ nullptr };  // the driver heard
    std::vector<std::vector<uint8_t>> speakerSounds_;   // IBM_SND1-2.DAT
    AdlibMusic adlib_;
    TandyMusic tandy_;
    GameBlasterMusic gameBlaster_;
    PcSpeaker speaker_;
};

} // namespace pop1dos
