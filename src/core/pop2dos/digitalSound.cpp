// A digital sound (see digitalSound.h)

#include "core/pop2dos/digitalSound.h"

#include <cstddef>

namespace pop2dos {

namespace {
// SND: its kind (bit 0: digital), its rate, then (byte 3) how its samples
// are kept: packed, or as they are (with their number at byte 4); the
// samples from byte 10
constexpr uint8_t kDigital = 1;
constexpr uint8_t kPacked = 0xFF;
constexpr uint8_t kPlain = 8;
constexpr size_t kSamplesAt = 10;
// The packed samples: in command mode, 3 bits; 7 moves the sample by half
// its range, the others choose the width of the changes that follow (code
// + 2 bits)
constexpr int kCommandBits = 3;
constexpr int kHalfRange = 7;

uint16_t word(const std::vector<uint8_t>& data, size_t at)
{
    return uint16_t(data[at] | data[at + 1] << 8);
}
} // namespace

bool decodeDigitalSound(const std::vector<uint8_t>& data, DigitalSound& sound)
{
    if (data.size() < kSamplesAt + 3 || !(data[0] & kDigital))
        return false;
    sound.rate = word(data, 1);
    sound.samples.clear();
    if (data[3] == kPlain) {
        const size_t count = word(data, 4);
        if (data.size() < kSamplesAt + count)
            return false;
        sound.samples.assign(data.begin() + kSamplesAt, data.begin() + std::ptrdiff_t(kSamplesAt + count));
        return sound.rate > 0;
    }
    if (data[3] != kPacked)
        return false;
    // 2129:8466: how many samples, the first one, then the changes from one
    // to the next in bits (high bit first). A change of the width's escape
    // value goes back to command mode; those above it are negative
    const size_t count = word(data, kSamplesAt);
    uint8_t value = data[kSamplesAt + 2];
    size_t at = kSamplesAt + 3;
    uint8_t mask = 0x80;
    int width = 0;
    uint8_t escape = 0, sign = 0;
    sound.samples.reserve(count);
    sound.samples.push_back(value);
    while (sound.samples.size() < count) {
        if (at >= data.size())
            return false;
        uint8_t code = 0;
        for (int bit = width != 0 ? width : kCommandBits; bit > 0; --bit) {
            code = uint8_t(code << 1);
            if (at < data.size() && (data[at] & mask))
                code |= 1;
            mask = uint8_t(mask >> 1 | mask << 7);
            if (mask == 0x80)
                ++at;
        }
        if (width != 0) {
            if (code == escape) {
                width = 0;
                continue;
            }
            if (code >= escape)
                code |= sign;
            value = uint8_t(value + code);
            sound.samples.push_back(value);
        } else if (code == kHalfRange) {
            value = uint8_t(value + 0x80);
            sound.samples.push_back(value);
        } else {
            width = code + 2;
            const uint16_t limits = uint16_t(0xFC02 << code);
            escape = uint8_t(limits);
            sign = uint8_t(limits >> 8);
        }
    }
    return sound.rate > 0;
}

} // namespace pop2dos
