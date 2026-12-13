#include "core/pop1dos/image.h"

namespace pop1dos {

namespace {

// RLE, left to right (decompr_rle_lr, 1cc8:75ac): a signed count; negative,
// the next byte repeated that many times; else the next count+1 bytes as they are.
bool decompr_rle(const uint8_t* src, size_t srcSize, std::vector<uint8_t>& out, size_t size)
{
    size_t i = 0;
    while (out.size() < size) {
        if (i >= srcSize)
            return false;
        const int count = int8_t(src[i++]);
        if (count < 0) {
            if (i >= srcSize)
                return false;
            const uint8_t value = src[i++];
            for (int n = -count; n > 0 && out.size() < size; --n)
                out.push_back(value);
        } else {
            for (int n = count + 1; n > 0 && out.size() < size; --n) {
                if (i >= srcSize)
                    return false;
                out.push_back(src[i++]);
            }
        }
    }
    return true;
}

// LZG, left to right (decompr_lzg_lr, 1cc8:79c0): a window of 1 KB, empty,
// written from 0x3BE. A mask byte gives 8 choices, lowest bit first: 1, a
// byte as it is; 0, two bytes that copy 3 to 66 bytes from the window.
bool decompr_lzg(const uint8_t* src, size_t srcSize, std::vector<uint8_t>& out, size_t size)
{
    uint8_t window[0x400] = {};
    int pos = 0x400 - 0x42;
    size_t i = 0;
    while (out.size() < size) {
        if (i >= srcSize)
            return false;
        const uint8_t mask = src[i++];
        for (int bit = 0; bit < 8 && out.size() < size; ++bit) {
            if (mask & (1 << bit)) {
                if (i >= srcSize)
                    return false;
                const uint8_t value = src[i++];
                out.push_back(value);
                window[pos] = value;
                pos = (pos + 1) & 0x3FF;
            } else {
                if (i + 1 >= srcSize)
                    return false;
                const uint8_t b0 = src[i++];
                const uint8_t b1 = src[i++];
                int from = ((b0 << 8) | b1) & 0x3FF;
                for (int n = (b0 >> 2) + 3; n > 0 && out.size() < size; --n) {
                    const uint8_t value = window[from];
                    from = (from + 1) & 0x3FF;
                    out.push_back(value);
                    window[pos] = value;
                    pos = (pos + 1) & 0x3FF;
                }
            }
        }
    }
    return true;
}

} // namespace

bool decodeImage(const std::vector<uint8_t>& data, Image& image)
{
    if (data.size() < 6)
        return false;
    const int height = data[0] | (data[1] << 8);
    const int width = data[2] | (data[3] << 8);
    const int flags = data[4] | (data[5] << 8);
    // Bit 15: the depth is in bits 12-14 (minus one); without it, 1 bit
    const int depth = (flags & 0x8000) ? ((flags >> 12) & 7) + 1 : 1;
    const int method = (flags >> 8) & 0xF;
    // Bytes a row (calc_stride, 1cc8:83f6)
    const size_t stride = (size_t(depth) * width + 7) / 8;
    const size_t size = stride * height;
    const uint8_t* src = data.data() + 6;
    const size_t srcSize = data.size() - 6;

    std::vector<uint8_t> raw;
    raw.reserve(size);
    bool ok = false;
    switch (method) {
    case 0:     // as it is
        ok = srcSize >= size;
        if (ok)
            raw.assign(src, src + size);
        break;
    case 1:     // RLE, left to right
    case 2:     // RLE, up to down (decompr_rle_ud, 1cc8:75e2)
        ok = decompr_rle(src, srcSize, raw, size);
        break;
    case 3:     // LZG, left to right
    case 4:     // LZG, up to down (decompr_lzg_ud, 1cc8:7a73)
        ok = decompr_lzg(src, srcSize, raw, size);
        break;
    default:
        break;
    }
    if (!ok)
        return false;
    // Up to down: the bytes come column by column (each column one byte wide)
    if (method == 2 || method == 4) {
        std::vector<uint8_t> rows(size);
        for (size_t k = 0; k < size; ++k)
            rows[(k % height) * stride + k / height] = raw[k];
        raw.swap(rows);
    }
    // One value a pixel; the leftmost pixel in the highest bits (conv_to_8bpp, 1cc8:77fc)
    image.width = width;
    image.height = height;
    image.depth = depth;
    image.pixels.resize(size_t(width) * height);
    const int valueMask = (1 << depth) - 1;
    for (int y = 0; y < height; ++y) {
        const uint8_t* row = raw.data() + y * stride;
        for (int x = 0; x < width; ++x) {
            const int bit = x * depth;
            image.pixels[size_t(y) * width + x] = uint8_t((row[bit / 8] >> (8 - depth - bit % 8)) & valueMask);
        }
    }
    return true;
}

} // namespace pop1dos
