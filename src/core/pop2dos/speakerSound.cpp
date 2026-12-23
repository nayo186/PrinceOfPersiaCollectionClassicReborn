#include "core/pop2dos/speakerSound.h"

#include <cmath>

#include "util/squareWave.h"

namespace pop2dos {

namespace {
constexpr int kTimerClock = 0x1234dc;   // the PC's timer, a second (1193180)
constexpr int kHeader = 3;              // the kind and the rate
constexpr int kAmplitude = 7000;        // of the wave at full volume

int wordAt(const std::vector<uint8_t>& data, size_t at)
{
    return data[at] | data[at + 1] << 8;
}
} // namespace

bool readSpeakerTune(const std::vector<uint8_t>& data, SpeakerTune& tune)
{
    if (data.size() < kHeader + 3 || (data[0] & 0x7f) != 0)
        return false;
    tune.data = data;
    tune.loops = (data[0] & 0x80) != 0;
    tune.rate = wordAt(data, 1);
    if (tune.rate <= 0)
        return false;
    // Its time: the calls of its silences and tones, to its end
    tune.timeline = util::MidiSong();
    long calls = 0;
    for (size_t at = kHeader; at + 3 <= data.size(); at += 3) {
        const int value = wordAt(data, at);
        const int count = data[at + 2] == 0 ? 256 : data[at + 2];
        if (value == 0 || value > 0x12) {
            calls += count;
        } else if (value == 2) {
            util::MidiCuePoint mark;
            mark.timeMs = double(calls) * 1000.0 / tune.rate;
            mark.text = {data[at + 2]};
            tune.timeline.cuePoints.push_back(mark);
        } else if (value != 1) {
            break;
        }
    }
    tune.timeline.lengthMs = double(calls) * 1000.0 / tune.rate;
    return true;
}

void SpeakerSound::play(const SpeakerTune* tune, float volume, double fromMs)
{
    std::lock_guard<std::mutex> lock(mutex_);
    // 2129:370a: the first entry at the first call
    tune_ = tune;
    volume_ = volume;
    next_ = kHeader;
    count_ = 1;
    depth_ = 0;
    on_ = false;
    calls_ = 0;
    if (tune_ == nullptr)
        return;
    for (long skip = long(fromMs * tune_->rate / 1000.0); skip > 0 && tune_ != nullptr; --skip)
        step();
}

void SpeakerSound::stop()
{
    std::lock_guard<std::mutex> lock(mutex_);
    tune_ = nullptr;
    on_ = false;
}

bool SpeakerSound::playing(const SpeakerTune* tune)
{
    std::lock_guard<std::mutex> lock(mutex_);
    return tune != nullptr && tune_ == tune;
}

void SpeakerSound::setVolume(float volume)
{
    std::lock_guard<std::mutex> lock(mutex_);
    volume_ = volume;
}

void SpeakerSound::step()
{
    const std::vector<uint8_t>& data = tune_->data;
    if (--count_ > 0) {
        // 2129:3807: the vibrato: the divisor goes up and down by its 128th
        if (depth_ != 0) {
            if (--half_ == 0) {
                half_ = depth_ * 2;
                slope_ = -slope_;
            }
            fraction_ += slope_ & 0xff;
            const int carry = fraction_ >> 8;
            fraction_ &= 0xff;
            const int high = int(int8_t(uint8_t(slope_ >> 8))) + carry;
            divisor_ += high;
        }
        return;
    }
    for (;;) {
        if (next_ + 3 > data.size()) {
            tune_ = nullptr;
            on_ = false;
            return;
        }
        const int value = wordAt(data, next_);
        count_ = data[next_ + 2] == 0 ? 256 : data[next_ + 2];
        next_ += 3;
        if (value == 0) {
            on_ = false;
            return;
        }
        if (value > 0x12) {
            on_ = true;
            divisor_ = kTimerClock / value;
            if (depth_ != 0) {
                const int base = (divisor_ >> 7) & 0xffff;
                const int high = (base / depth_) & 0xff;
                const int low = (((base % depth_) << 8) / depth_) & 0xff;
                slope_ = int16_t(uint16_t(high << 8 | low));
                fraction_ = 0;
                half_ = depth_;
            }
            return;
        }
        if (value == 1) {
            depth_ = count_ == 256 ? 0 : count_;
        } else if (value == 2) {
            // (the mark: the scenes count it with their own ticks)
        } else if (tune_->loops) {
            next_ = kHeader;
        } else {
            tune_ = nullptr;
            on_ = false;
            return;
        }
    }
}

void SpeakerSound::render(int16_t* stereo, int frames)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (int i = 0; i < frames; ++i) {
        int16_t sample = 0;
        if (tune_ != nullptr) {
            calls_ += double(tune_->rate) / kRate;
            while (calls_ >= 1 && tune_ != nullptr) {
                calls_ -= 1;
                step();
            }
        }
        if (tune_ != nullptr && on_ && divisor_ > 0) {
            const double hz = double(kTimerClock) / divisor_;
            sample = int16_t(util::squareWaveMean(phase_, hz / kRate) * kAmplitude * volume_);
        }
        stereo[i * 2] = sample;
        stereo[i * 2 + 1] = sample;
    }
}

} // namespace pop2dos
