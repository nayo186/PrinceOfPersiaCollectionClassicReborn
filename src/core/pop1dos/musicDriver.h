#pragma once

// What the music drivers of PRINCE.EXE share: its sequencer (1cc8:6fd0)
// gives them a song's MIDI messages at their time, calls their function 3
// the number of times a second their init asks for (1cc8:70d7), and resets
// them (function 4) when the song ends or stops. The songs are timed by the
// sample, as the original times them by its timer.

#include <cstdint>
#include <mutex>

#include "util/midiFile.h"

namespace pop1dos {

class MusicDriver {
public:
    // The samples a second render() gives (the AdLib chip's own rate)
    static constexpr int kRate = 49716;

    virtual ~MusicDriver() = default;

    // Starts a song (kept by the caller while it plays), in place of the one
    // playing, from `fromMs` milliseconds on (what the song set before that
    // point is done, without its notes).
    void play(const util::MidiSong* song, double fromMs = 0);
    // Stops the song: every note is let go (the driver's reset).
    void stop();

    // Makes `frames` stereo samples (left, right) at kRate. Called by the
    // sound output, from its own thread.
    void render(int16_t* stereo, int frames);

protected:
    // `tickRate`: the calls a second to tick() (0: none), as the driver's
    // init returns it
    explicit MusicDriver(int tickRate) : tickRate_(tickRate) {}

    // The driver's reset (functions 2 and 4)
    virtual void reset() = 0;
    // A message of the song, as the sequencer passes it (1cc8:71bf)
    virtual void dispatch(const util::MidiMessage& message) = 0;
    // Function 3: the driver's own time (envelopes, vibrato)
    virtual void tick() {}
    // One stereo sample of the chip
    virtual void generate(int16_t* stereo) = 0;

    // Taken by render(), play() and stop(); the drivers' load() takes it too
    std::mutex mutex_;
    bool loaded_ = false;

private:
    const util::MidiSong* song_ = nullptr;
    size_t nextMessage_ = 0;
    double timeMs_ = 0;
    int tickRate_ = 0;
    int tickPhase_ = 0;     // counts up by tickRate_ a sample, to kRate
};

} // namespace pop1dos
