#include "core/pop1dos/pcSpeaker.h"

#include <algorithm>
#include <cmath>

namespace pop1dos {

namespace {
constexpr int kTimerClock = 0x1234DC;   // the timer's input, Hz (1193180)
constexpr int kFirstFrequency = 0x13;   // below it, the notes are commands
constexpr float kLoudness = 9000.0f;    // the square wave's height at full volume

int word(const std::vector<uint8_t>& data, size_t at)
{
    return data[at] | (data[at + 1] << 8);
}

int interruptsPerSecond(const std::vector<uint8_t>& sound)
{
    const int rate = sound.size() >= 3 ? word(sound, 1) : 0;
    return rate > 0 ? rate : 18;
}
} // namespace

void PcSpeaker::play(const std::vector<uint8_t>* sound, double fromMs)
{
    std::lock_guard<std::mutex> lock(mutex_);
    sound_ = sound && sound->size() >= 3 ? sound : nullptr;
    on_ = false;
    if (!sound_)
        return;
    // 1cc8:6a6c: the timer at the sound's rate, the first note at the
    // first interrupt, no vibrato
    interruptsPerSecond_ = interruptsPerSecond(*sound_);
    next_ = 3;
    ticksLeft_ = 1;
    vibrato_ = 0;
    divisor_ = 0;
    vibratoCount_ = vibratoStep_ = vibratoFraction_ = 0;
    untilInterrupt_ = double(rate_) / interruptsPerSecond_;
    const int skipped = int(fromMs * interruptsPerSecond_ / 1000.0);
    for (int i = 0; i < skipped && sound_; ++i)
        interrupt();
}

void PcSpeaker::stop()
{
    std::lock_guard<std::mutex> lock(mutex_);
    sound_ = nullptr;
    on_ = false;
}

void PcSpeaker::interrupt()
{
    if (!sound_)
        return;
    // The note's time (a byte: 0 lasts 256)
    ticksLeft_ = (ticksLeft_ - 1) & 0xFF;
    if (ticksLeft_ == 0) {
        nextNote();
        return;
    }
    if (vibrato_ == 0)
        return;
    // The vibrato (1cc8:6b19): the divisor goes up and down by a step,
    // turning every 2 * vibrato interrupts (the first time after vibrato)
    if (--vibratoCount_ == 0) {
        vibratoCount_ = (vibrato_ * 2) & 0xFFFF;
        vibratoStep_ = (-vibratoStep_) & 0xFFFF;
    }
    const int sum = vibratoFraction_ + (vibratoStep_ & 0xFF);
    vibratoFraction_ = sum & 0xFF;
    const int delta = ((vibratoStep_ >> 8) + (sum >> 8)) & 0xFF;
    if (delta == 0)
        return;
    divisor_ = (divisor_ + int8_t(uint8_t(delta))) & 0xFFFF;
}

void PcSpeaker::nextNote()
{
    // A sound that starts again with no notes would never end
    for (int guard = 0; guard < 4096 && sound_; ++guard) {
        // The end mark is a word alone, without a length
        if (next_ + 2 > sound_->size()) {
            sound_ = nullptr;
            on_ = false;
            return;
        }
        const int frequency = word(*sound_, next_);
        const int length = next_ + 2 < sound_->size() ? (*sound_)[next_ + 2] : 0;
        next_ += 3;
        ticksLeft_ = length;
        if (frequency == 0) {
            on_ = false;    // a rest
            return;
        }
        if (frequency >= kFirstFrequency) {
            on_ = true;
            const int divisor = (kTimerClock / frequency) & 0xFFFF;
            if (vibrato_ != 0) {
                // The step: (divisor / 128) / vibrato, in 8.8 fixed point
                vibratoCount_ = vibrato_;
                const int part = divisor >> 7;
                const int whole = (part / vibrato_) & 0xFF;
                const int fraction = (((part % vibrato_) << 8) / vibrato_) & 0xFF;
                vibratoStep_ = (whole << 8) | fraction;
                vibratoFraction_ = 0;
            }
            divisor_ = divisor;
            return;
        }
        if (frequency == 1) {
            vibrato_ = length;
            continue;
        }
        if (frequency == 2)
            continue;       // the marker (DS:3189): nothing heard
        // The end: again from the first note if the sound loops
        if (loops(*sound_)) {
            next_ = 3;
            continue;
        }
        sound_ = nullptr;
        on_ = false;
        return;
    }
    sound_ = nullptr;
    on_ = false;
}

void PcSpeaker::render(int16_t* stereo, int frames, float volume)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (int i = 0; i < frames; ++i) {
        if (sound_) {
            untilInterrupt_ -= 1.0;
            while (untilInterrupt_ <= 0 && sound_) {
                interrupt();
                untilInterrupt_ += double(rate_) / interruptsPerSecond_;
            }
        }
        float target = 0;
        if (on_ && sound_ && divisor_ > 0) {
            phase_ += double(kTimerClock) / divisor_ / rate_;
            phase_ -= std::floor(phase_);
            target = phase_ < 0.5 ? 1.0f : -1.0f;
        }
        // The cone does not move at once: a little smoothing
        level_ += (target - level_) * 0.35f;
        const int value = int(level_ * kLoudness * volume);
        for (int side = 0; side < 2; ++side) {
            const int mixed = stereo[i * 2 + side] + value;
            stereo[i * 2 + side] = int16_t(std::clamp(mixed, -32768, 32767));
        }
    }
}

int PcSpeaker::lengthTicks(const std::vector<uint8_t>& sound)
{
    if (sound.size() < 3)
        return -1;
    // The first note comes at the first interrupt; each lasts its length
    long interrupts = 1;
    bool notes = false;
    for (size_t at = 3; at + 3 <= sound.size(); at += 3) {
        const int frequency = word(sound, at);
        const int length = sound[at + 2] == 0 ? 256 : sound[at + 2];
        if (frequency == 0 || frequency >= kFirstFrequency) {
            interrupts += length;
            notes = true;
        } else if (frequency > 2) {
            break;
        }
    }
    if (!notes)
        return -1;
    return int(std::ceil(double(interrupts) * 60.0 / interruptsPerSecond(sound)));
}

} // namespace pop1dos
