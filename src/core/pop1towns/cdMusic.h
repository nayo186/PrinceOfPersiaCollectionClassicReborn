#pragma once

// The CD's music, as the game's own INT 51h plays it (MAIN.COM 1000:114e):
// a track from its start to the next one's, once or again and again
// (function 0: AL the track, AH not 0 to repeat), stopped (function 1).
// The sound is read from the player's image while it plays, from the
// sound's thread (fill), at the CD's 44,100 stereo frames a second.

#include <cstdint>
#include <fstream>
#include <mutex>
#include <vector>

#include "util/cdImage.h"

namespace pop1towns {

class CdMusic {
public:
    // The image whose tracks are played (kept by the caller)
    void setImage(const util::CdImage* image);

    // Plays that track of the disc from its start; again and again if
    // `repeat`. Nothing if the disc has no such audio track.
    void play(int track, bool repeat);
    // Stops the track playing.
    void stop();
    // A track is playing.
    bool playing() const;

    // The next `frames` stereo frames (silence when none plays), from the
    // sound's thread
    void fill(int16_t* stereo, int frames);

private:
    const util::CdImage* image_ = nullptr;
    mutable std::mutex mutex_;
    std::ifstream file_;
    util::CdTrack track_;
    bool playing_ = false;
    bool repeat_ = false;
    uint32_t sector_ = 0;          // the next sector to read, from the track's start
    std::vector<uint8_t> buffer_;  // the sector read, and how much of it is used
    size_t used_ = 0;
};

} // namespace pop1towns
