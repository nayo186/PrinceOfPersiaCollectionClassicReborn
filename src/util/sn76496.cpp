#include "util/sn76496.h"

#include <cmath>

#include "util/squareWave.h"

namespace util {

namespace {
// A tone at full volume: the songs about as loud as on the Sound Blaster
constexpr double kLoudness = 5000.0;
} // namespace

Sn76496::Sn76496(int rate)
{
    // A tone's frequency is the clock / (32 * divider)
    cyclesPerDivider_ = kClock / 32.0 / rate;
    for (size_t i = 0; i < volumes_.size(); ++i)
        volumes_[i] = i < 15 ? std::pow(10.0, -2.0 * double(i) / 20.0) : 0.0;
}

void Sn76496::write(uint8_t value)
{
    if ((value & 0x80) != 0) {
        latched_ = (value >> 4) & 7;
        const int channel = latched_ >> 1;
        if (channel > 2)
            return;     // the noise channel
        Tone& tone = tones_[size_t(channel)];
        if ((latched_ & 1) != 0)
            tone.attenuation = value & 0x0F;
        else
            tone.divider = (tone.divider & 0x3F0) | (value & 0x0F);
        return;
    }
    const int channel = latched_ >> 1;
    if (channel > 2 || (latched_ & 1) != 0)
        return;
    Tone& tone = tones_[size_t(channel)];
    tone.divider = (tone.divider & 0x0F) | ((value & 0x3F) << 4);
}

int16_t Sn76496::sample()
{
    double sum = 0;
    for (Tone& tone : tones_) {
        const int divider = tone.divider == 0 ? 1024 : tone.divider;
        const double wave = squareWaveMean(tone.phase, cyclesPerDivider_ / divider);
        sum += wave * volumes_[size_t(tone.attenuation)];
    }
    return int16_t(std::lround(sum * kLoudness));
}

} // namespace util
