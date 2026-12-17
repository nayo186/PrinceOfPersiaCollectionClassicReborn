#pragma once

// Sound: one voice of samples (the digitized sounds) and the music the game
// makes (an emulated chip) through SDL's default output, or MIDI music through
// the system's default MIDI synthesizer (Windows: the MIDI mapper).
// Everything at full volume at first; the output is always the system's default.

#include <cstdint>
#include <functional>
#include <vector>

#include "util/midiFile.h"

namespace platform {

// Opens the default output. False if there is none (then nothing sounds;
// the game goes on the same).
bool startAudio();
// Stops every sound and closes the outputs.
void stopAudio();

// Plays unsigned 8-bit mono samples at `rate` a second, in place of the
// samples playing (the voice is one, as the Sound Blaster's).
void playSamples(const std::vector<uint8_t>& samples, int rate);
// Stops the samples playing.
void stopSamples();

// Plays a song on the system's MIDI synthesizer, in place of the one
// playing, from `fromMs` milliseconds on (what the song set before that
// point is sent, without its notes).
void playMidi(const util::MidiSong& song, double fromMs = 0);
// Stops the song of the MIDI synthesizer.
void stopMidi();
// Whether this system has a MIDI synthesizer of its own (Windows'; Linux
// has none to count on)
constexpr bool kHasMidiSynthesizer =
#ifdef _WIN32
    true;
#else
    false;
#endif

// Music made by the game as it plays (an emulated sound chip): `source`
// fills `frames` stereo 16-bit samples (left, right) at `rate` a second. It
// is called from the sound's own thread, from startAudio() on (or now, if
// the output is open) until stopAudio().
using MusicSource = std::function<void(int16_t* stereo, int frames)>;
void setMusicSource(int rate, MusicSource source);

// Everything stops where it is (the samples, the music made by the game and
// the MIDI song, whose notes stop and sound again on resuming), or goes on.
void pauseAudio(bool paused);

// The volume of the samples, 0 to 1.
void setSamplesVolume(float volume);
// The volume of the MIDI music, 0 to 1 (each channel's volume, scaled).
void setMidiVolume(float volume);

// Nothing heard (the tests, not to disturb the player), or heard again.
void muteAudio(bool muted);

} // namespace platform
