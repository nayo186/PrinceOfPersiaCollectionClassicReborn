#pragma once

// The PC's speaker, as the game plays it (2129:370a and its timer's handler
// 2129:377b): the SND resources of kind 0 (the scenes' songs of NISIBM.DAT,
// the game's sounds and songs of IBMSND.DAT). After the kind (bit 7: it
// plays again when it ends) a word, the handler's rate (a second), then
// entries of 3 bytes, a word and a count of the handler's calls:
//   0              silence that long
//   above 0x12     a tone of that many Hz that long (with the vibrato set)
//   1              the vibrato: its half period in calls (0 none), the next
//                  entry at once
//   2              the mark the scenes wait for (DS:2087), the next at once
//   3 to 0x12      the end (or its start again, if it loops)
// One voice: each sound takes the place of the one playing.

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "util/midiFile.h"

namespace pop2dos {

// A sound for the speaker, read from its SND resource
struct SpeakerTune {
    std::vector<uint8_t> data;   // the resource, its kind first
    bool loops = false;
    int rate = 0;                // the handler's calls a second
    // Its marks and its length (to its first end), as a song's (no
    // messages), for those that follow them
    util::MidiSong timeline;
};

// Reads an SND resource of kind 0; false if it is not one
bool readSpeakerTune(const std::vector<uint8_t>& data, SpeakerTune& tune);

class SpeakerSound {
public:
    static constexpr int kRate = 44100;   // the samples made a second

    // Starts a tune (kept by the caller while it plays) in place of the one
    // playing, from `fromMs` milliseconds on, at `volume` (0 to 1)
    void play(const SpeakerTune* tune, float volume, double fromMs = 0);
    // Stops it (2129:35a8: the speaker off)
    void stop();
    // True while `tune` plays (DS:20b0, cleared at its end)
    bool playing(const SpeakerTune* tune);
    // The volume of the one playing
    void setVolume(float volume);

    // Makes `frames` stereo samples (left, right) at kRate. Called by the
    // sound output, from its own thread.
    void render(int16_t* stereo, int frames);

private:
    // One call of the handler (2129:377b)
    void step();

    std::mutex mutex_;
    const SpeakerTune* tune_ = nullptr;
    float volume_ = 1;
    size_t next_ = 0;        // the next entry (DS:20c8)
    int count_ = 0;          // calls left of this one (DS:20e2)
    int depth_ = 0;          // the vibrato's half period (DS:20e3)
    int half_ = 0;           // calls left of this half (DS:20de)
    int slope_ = 0;          // its change a call, 8.8 (DS:20e0)
    int fraction_ = 0;       // its fraction (DS:20e4)
    int divisor_ = 0;        // the timer's (DS:20dc): 1193180 / Hz
    bool on_ = false;        // the speaker sounds
    double calls_ = 0;       // the handler's calls due, in part
    double phase_ = 0;       // the wave's
};

} // namespace pop2dos
