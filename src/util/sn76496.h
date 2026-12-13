#pragma once

// The sound chip of the Tandy 1000 and the PCjr (Texas Instruments SN76496):
// three square-wave tones, each with its 10-bit divider and its attenuation
// in 2 dB steps, written a byte at a time as the chip takes them. Its noise
// channel is not made (it starts silent and is left so).

#include <array>
#include <cstdint>

namespace util {

class Sn76496 {
public:
    // The chip's clock on the Tandy and the PCjr, in Hz
    static constexpr double kClock = 3579545.0;

    // A chip at power-up, silent; `rate` is the samples a second it gives.
    explicit Sn76496(int rate);

    // A byte to the chip: with its top bit, a register (channel, divider or
    // volume) and its low 4 bits; without it, the divider's high 6 bits of
    // the register written last.
    void write(uint8_t value);

    // The next sample (mono).
    int16_t sample();

private:
    struct Tone {
        int divider = 0;            // 0 counts as 1024
        int attenuation = 15;       // 0 loudest, 15 silent
        double phase = 0;           // in cycles
    };
    std::array<Tone, 3> tones_{};
    int latched_ = 0;               // the register written last: channel * 2 + volume
    double cyclesPerDivider_ = 0;   // a tone's cycles a sample, times its divider
    std::array<double, 16> volumes_{};  // by attenuation: 2 dB a step, 15 silent
};

} // namespace util
