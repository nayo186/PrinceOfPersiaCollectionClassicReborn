#include "core/pop1dos/musicDriver.h"

namespace pop1dos {

void MusicDriver::play(const util::MidiSong* song, double fromMs)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (!loaded_)
        return;
    // The sequencer starts with the driver's reset (1cc8:6fe2)
    reset();
    song_ = song;
    nextMessage_ = 0;
    timeMs_ = 0;
    if (song_ && fromMs > 0) {
        while (nextMessage_ < song_->messages.size() && song_->messages[nextMessage_].timeMs < fromMs) {
            const int kind = song_->messages[nextMessage_].status & 0xF0;
            if (kind != 0x80 && kind != 0x90)
                dispatch(song_->messages[nextMessage_]);
            ++nextMessage_;
        }
        timeMs_ = fromMs;
    }
}

void MusicDriver::stop()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (!loaded_ || !song_)
        return;
    song_ = nullptr;
    reset();    // 1cc8:70c4: function 4
}

void MusicDriver::render(int16_t* stereo, int frames)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const double msPerSample = 1000.0 / kRate;
    for (int i = 0; i < frames; ++i) {
        if (!loaded_) {
            stereo[i * 2] = stereo[i * 2 + 1] = 0;
            continue;
        }
        if (song_) {
            while (nextMessage_ < song_->messages.size() && song_->messages[nextMessage_].timeMs <= timeMs_)
                dispatch(song_->messages[nextMessage_++]);
            if (nextMessage_ >= song_->messages.size() && timeMs_ >= song_->lengthMs) {
                // End of the first track: the sequencer stops (1cc8:712f)
                song_ = nullptr;
                reset();
            }
            timeMs_ += msPerSample;
        }
        if (tickRate_ > 0) {
            tickPhase_ += tickRate_;
            if (tickPhase_ >= kRate) {
                tickPhase_ -= kRate;
                tick();
            }
        }
        generate(stereo + i * 2);
    }
}

} // namespace pop1dos
