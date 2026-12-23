// Prince of Persia 2's pictures (see shape.h)

#include "core/pop2dos/shape.h"

#include <algorithm>

namespace pop2dos {

namespace {

uint16_t word(const std::vector<uint8_t>& b, size_t at)
{
    return uint16_t(b[at] | b[at + 1] << 8);
}

// RLE (2129:7620): a signed count; negative, the next byte that many times;
// else the next count+1 bytes. At `size` bytes it stops, even inside a run
// (the next band then starts there). Returns where the source ends, or 0
// if it runs out.
size_t unpackRle(const std::vector<uint8_t>& src, size_t i, size_t size, std::vector<uint8_t>& out)
{
    size_t done = 0;
    while (done < size) {
        if (i >= src.size())
            return 0;
        const int count = int8_t(src[i++]);
        if (count < 0) {
            if (i >= src.size())
                return 0;
            const uint8_t value = src[i++];
            for (int n = -count; n > 0 && done < size; --n, ++done)
                out.push_back(value);
        } else {
            for (int n = count + 1; n > 0 && done < size; --n, ++done) {
                if (i >= src.size())
                    return 0;
                out.push_back(src[i++]);
            }
        }
    }
    return i;
}

// LZG (2129:77ce): a window of 1 KB, empty, written from 0x3BE; a mask
// byte gives 8 choices, lowest bit first: 1, a byte as it is; 0, two bytes
// that copy 3 to 66 bytes from the window. A new window for each band.
size_t unpackLzg(const std::vector<uint8_t>& src, size_t i, size_t size, std::vector<uint8_t>& out)
{
    uint8_t window[0x400] = {};
    int pos = 0x400 - 0x42;
    size_t done = 0;
    while (done < size) {
        if (i >= src.size())
            return 0;
        const uint8_t mask = src[i++];
        for (int bit = 0; bit < 8 && done < size; ++bit) {
            if (mask & (1 << bit)) {
                if (i >= src.size())
                    return 0;
                const uint8_t value = src[i++];
                out.push_back(value);
                ++done;
                window[pos] = value;
                pos = (pos + 1) & 0x3FF;
            } else {
                if (i + 1 >= src.size())
                    return 0;
                const uint8_t b0 = src[i++];
                const uint8_t b1 = src[i++];
                int from = ((b0 << 8) | b1) & 0x3FF;
                for (int n = (b0 >> 2) + 3; n > 0 && done < size; --n, ++done) {
                    const uint8_t value = window[from];
                    from = (from + 1) & 0x3FF;
                    out.push_back(value);
                    window[pos] = value;
                    pos = (pos + 1) & 0x3FF;
                }
            }
        }
    }
    return i;
}

// A band of `rows` rows of `stride` bytes with that method (2129:0886): 0 as
// they are, 1 and 3 across, 2 and 4 down (column by column)
size_t unpackBand(int method, const std::vector<uint8_t>& src, size_t i, size_t rows, size_t stride,
                  std::vector<uint8_t>& out)
{
    const size_t size = rows * stride;
    std::vector<uint8_t> band;
    band.reserve(size);
    size_t end = 0;
    switch (method) {
    case 0:
        if (i + size <= src.size()) {
            band.assign(src.begin() + std::ptrdiff_t(i), src.begin() + std::ptrdiff_t(i + size));
            end = i + size;
        }
        break;
    case 1:
    case 2:
        end = unpackRle(src, i, size, band);
        break;
    case 3:
    case 4:
        end = unpackLzg(src, i, size, band);
        break;
    default:
        break;
    }
    if (end == 0)
        return 0;
    if (method == 2 || method == 4) {
        std::vector<uint8_t> across(size);
        for (size_t k = 0; k < size; ++k)
            across[(k % rows) * stride + k / rows] = band[k];
        band.swap(across);
    }
    out.insert(out.end(), band.begin(), band.end());
    return end;
}

} // namespace

bool decodeShape(const std::vector<uint8_t>& data, Shape& shape)
{
    if (data.size() < 6)
        return false;
    const int height = word(data, 0);
    const int width = word(data, 2);
    const int flags = word(data, 4);
    // Bit 15: the depth is in bits 12-14 (minus one); without it, 1 bit
    const int depth = (flags & 0x8000) ? ((flags >> 12) & 7) + 1 : 1;
    const int method = (flags >> 8) & 0xF;
    if (width <= 0 || height <= 0)
        return false;
    shape.width = width;
    shape.height = height;
    shape.depth = depth;
    shape.pixels.assign(size_t(width) * height, 0);

    if ((flags & 0x7F) == 0) {
        // Bands as many rows as fit in 0xFA64 bytes (0xE380 for the big
        // pictures), unpacked one after the other (2129:0b28)
        const size_t stride = (size_t(depth) * width + 7) / 8;
        const int limit = long(width) * height < 0xFA65 ? 0xFA64 : 0xE380;
        const int perBand = std::max(1, std::min(height, limit / width));
        std::vector<uint8_t> raw;
        raw.reserve(stride * height);
        size_t i = 6;
        for (int left = height; left > 0; left -= perBand) {
            i = unpackBand(method, data, i, size_t(std::min(perBand, left)), stride, raw);
            if (i == 0)
                return false;
        }
        // The leftmost pixel in the highest bits
        const int mask = (1 << depth) - 1;
        for (int y = 0; y < height; ++y) {
            const uint8_t* row = raw.data() + size_t(y) * stride;
            for (int x = 0; x < width; ++x) {
                const int bit = x * depth;
                shape.pixels[size_t(y) * width + x] = uint8_t((row[bit / 8] >> (8 - depth - bit % 8)) & mask);
            }
        }
        return true;
    }

    // 256 colours (2129:0ed4): bands of as many rows as fit in 0xE37E bytes
    // at two bytes a pixel, each a u16 of its unpacked size and its bytes
    if (depth != 8)
        return false;
    const int perBand = std::max(1, std::min(height, 0xE37E / ((width + 1) * 2)));
    std::vector<uint8_t> runs;
    size_t i = 6;
    for (int left = height; left > 0; left -= perBand) {
        if (i + 2 > data.size())
            return false;
        const size_t size = word(data, i);
        i = unpackBand(method, data, i + 2, 1, size, runs);
        if (i == 0)
            return false;
    }
    // Each row (2129:122c): a u16, then runs: a byte, its low 7 bits plus 1
    // the count; with bit 7, the next byte that many times, else that many
    // bytes as they are. The game puts the palette rows the picture was
    // given in the high 4 bits; ours always has its own colours there.
    size_t at = 0;
    for (int y = 0; y < height; ++y) {
        at += 2;
        int x = 0;
        while (x < width) {
            if (at >= runs.size())
                return false;
            const uint8_t code = runs[at++];
            const int count = (code & 0x7F) + 1;
            for (int n = 0; n < count; ++n) {
                if (at >= runs.size())
                    return false;
                const uint8_t value = (code & 0x80) ? runs[at] : runs[at++];
                if (x < width)
                    shape.pixels[size_t(y) * width + x] = value;
                ++x;
            }
            if (code & 0x80)
                ++at;
        }
    }
    return true;
}

} // namespace pop2dos
