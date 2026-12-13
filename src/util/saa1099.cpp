#include "util/saa1099.h"

#include <cmath>

#include "util/squareWave.h"

namespace util {

namespace {
// A tone at full amplitude on one side: the songs about as loud as on the
// Sound Blaster
constexpr double kLoudness = 1800.0;
} // namespace

Saa1099::Saa1099(int rate)
{
    cyclesPerSample_ = kClock / 512.0 / rate;
}

void Saa1099::write(int reg, uint8_t value)
{
    if (reg >= 0x00 && reg <= 0x05) {
        tones_[size_t(reg)].amplitudeLeft = value & 0x0F;
        tones_[size_t(reg)].amplitudeRight = value >> 4;
    } else if (reg >= 0x08 && reg <= 0x0D) {
        tones_[size_t(reg - 0x08)].frequency = value;
    } else if (reg >= 0x10 && reg <= 0x12) {
        const size_t first = size_t(reg - 0x10) * 2;
        tones_[first].octave = value & 0x07;
        tones_[first + 1].octave = (value >> 4) & 0x07;
    } else if (reg == 0x14) {
        tonesOn_ = value & 0x3F;
    } else if (reg == 0x1C) {
        soundOn_ = (value & 1) != 0;
        if ((value & 2) != 0) {
            // Every generator starts its cycle again
            for (Tone& tone : tones_)
                tone.phase = 0;
        }
    }
}

void Saa1099::addSample(int& left, int& right)
{
    double sumLeft = 0;
    double sumRight = 0;
    for (size_t i = 0; i < tones_.size(); ++i) {
        Tone& tone = tones_[i];
        // The frequency: the clock / 512 * 2^octave / (511 - frequency)
        const double cycles = cyclesPerSample_ * double(1 << tone.octave) / (511.0 - tone.frequency);
        const double wave = squareWaveMean(tone.phase, cycles);
        if (!soundOn_ || (tonesOn_ & (1 << i)) == 0)
            continue;
        sumLeft += wave * tone.amplitudeLeft / 15.0;
        sumRight += wave * tone.amplitudeRight / 15.0;
    }
    left += int(std::lround(sumLeft * kLoudness));
    right += int(std::lround(sumRight * kLoudness));
}

} // namespace util
