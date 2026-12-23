#pragma once

// A digital sound of Prince of Persia 2 (an SND resource of kind 1: the
// voices of the scenes, NISDIGI.DAT, and the game's sounds, DIGISND.DAT),
// unpacked as the game does it (2129:8118, 2129:8466; docs/FORMATOS.md,
// "SND"): unsigned 8-bit samples at their rate.

#include <cstdint>
#include <vector>

namespace pop2dos {

struct DigitalSound {
    int rate = 0;                   // samples a second
    std::vector<uint8_t> samples;   // 0x80: silence
};

// Unpacks the sound. False if it is not a digital one or its data is damaged.
bool decodeDigitalSound(const std::vector<uint8_t>& data, DigitalSound& sound);

} // namespace pop2dos
