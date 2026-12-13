#pragma once

// The sound chip of the Creative Music System and the Game Blaster (Philips
// SAA1099; the card has two): six square-wave tones, each with its octave,
// its 8-bit frequency and a 4-bit amplitude for the left and the right.
// Written by register, as the card's address and data ports take them. Its
// noise generators and envelopes are not made (writes to them are let go).

#include <array>
#include <cstdint>

namespace util {

class Saa1099 {
public:
    // The chip's clock on the Game Blaster, in Hz
    static constexpr double kClock = 7159090.0;

    // A chip at power-up, silent; `rate` is the samples a second it gives.
    explicit Saa1099(int rate);

    // A register: 0-5 amplitudes (low 4 bits left, high 4 right), 8-13
    // frequencies, 0x10-0x12 octaves (two tones each, low and high 4 bits),
    // 0x14 the tones on, 0x1C sound on (bit 0) and reset (bit 1).
    void write(int reg, uint8_t value);

    // Adds the next sample to `left` and `right`.
    void addSample(int& left, int& right);

private:
    struct Tone {
        int amplitudeLeft = 0;
        int amplitudeRight = 0;
        int frequency = 0;
        int octave = 0;
        double phase = 0;           // in cycles
    };
    std::array<Tone, 6> tones_{};
    int tonesOn_ = 0;               // a bit a tone
    bool soundOn_ = false;
    double cyclesPerSample_ = 0;    // the clock / 512, a sample
};

} // namespace util
