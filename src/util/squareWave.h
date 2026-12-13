#pragma once

// A square wave's mean over one sample, so tones close to the sample rate
// do not whistle (shared by the emulated sound chips).

#include <cmath>

namespace util {

// The mean, between -1 and 1, of a square wave (1 in the first half of each
// cycle, -1 in the second) from `phase` (in cycles) over `cycles` more; the
// phase moves on by `cycles`, kept below 1.
inline double squareWaveMean(double& phase, double cycles)
{
    // Its integral from the start of a cycle: whole cycles add nothing
    auto integral = [](double at) {
        const double part = at - std::floor(at);
        return part < 0.5 ? part : 1.0 - part;
    };
    if (cycles <= 0)
        return phase - std::floor(phase) < 0.5 ? 1.0 : -1.0;
    const double mean = (integral(phase + cycles) - integral(phase)) / cycles;
    phase += cycles;
    phase -= std::floor(phase);
    return mean;
}

} // namespace util
