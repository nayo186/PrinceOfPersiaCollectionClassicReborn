// The FM Towns screen: pages, palette, dissolves (see screen.h)

#include "core/pop1towns/screen.h"

namespace pop1towns {

namespace {
// The dissolve's order (1000:afd5, 1000:afe5): the first of every 8 rows of
// each step, and its mask; a row's second mask is the first's complement
constexpr int kDissolveRow[8] = {0, 4, 2, 6, 1, 5, 3, 7};
constexpr uint8_t kDissolveMask[16] = {0xF0, 0x0F, 0x3C, 0xC3, 0x87, 0x78, 0xE1, 0x1E,
                                       0x0F, 0xF0, 0xC3, 0x3C, 0x78, 0x87, 0x1E, 0xE1};
// The end's finer dissolves (1000:aff5, SUBPROG.COM 2810:616c): 64 steps of
// 2 bits each
constexpr uint8_t kFineMask[64] = {
    0x10, 0x01, 0x04, 0x40, 0x80, 0x08, 0x20, 0x02, 0x01, 0x10, 0x40, 0x04, 0x08, 0x80, 0x02, 0x20,
    0x40, 0x04, 0x10, 0x01, 0x02, 0x20, 0x80, 0x08, 0x04, 0x40, 0x01, 0x10, 0x20, 0x02, 0x08, 0x80,
    0x20, 0x02, 0x08, 0x80, 0x01, 0x10, 0x40, 0x04, 0x02, 0x20, 0x80, 0x08, 0x10, 0x01, 0x04, 0x40,
    0x80, 0x08, 0x20, 0x02, 0x04, 0x40, 0x01, 0x10, 0x08, 0x80, 0x02, 0x20, 0x40, 0x04, 0x10, 0x01};
} // namespace

Page::Page()
{
    clear();
}

void Page::clear()
{
    for (auto& plane : planes)
        plane.assign(kPageMemory, 0);
}

void Screen::setPalette(const std::vector<uint8_t>& bytes, size_t at, int first, int count)
{
    for (int k = 0; k < count && first + k < 8; ++k) {
        const size_t from = at + 2 * size_t(k);
        palette[size_t(first + k)] = from + 1 < bytes.size() ? uint16_t(bytes[from] | bytes[from + 1] << 8) : 0;
    }
}

void Screen::dissolveIn(int step)
{
    const uint8_t mask = kDissolveMask[step & 15];
    for (int row = kDissolveRow[step & 7]; row < kScreenHeight; row += 8)
        for (int p = 0; p < 3; ++p) {
            uint8_t* to = pages[0].planes[size_t(p)].data() + row * kRowBytes;
            const uint8_t* from = pages[1].planes[size_t(p)].data() + row * kRowBytes;
            for (int x = 0; x < kRowBytes; ++x)
                to[x] = uint8_t((from[x] & mask) | (to[x] & ~mask));
        }
}

void Screen::dissolveOut(int step)
{
    const uint8_t mask = kDissolveMask[step & 15];
    for (int row = kDissolveRow[step & 7]; row < kScreenHeight; row += 8)
        for (int p = 0; p < 3; ++p) {
            uint8_t* to = pages[0].planes[size_t(p)].data() + row * kRowBytes;
            for (int x = 0; x < kRowBytes; ++x)
                to[x] = uint8_t(to[x] & ~mask);
        }
}

void Screen::fineDissolveIn(int step)
{
    const uint8_t mask = kFineMask[step & 63];
    for (int row = kDissolveRow[step & 7]; row < kScreenHeight; row += 8)
        for (int p = 0; p < 3; ++p) {
            uint8_t* to = pages[0].planes[size_t(p)].data() + row * kRowBytes;
            const uint8_t* from = pages[1].planes[size_t(p)].data() + row * kRowBytes;
            for (int x = 0; x < kRowBytes; ++x)
                to[x] = uint8_t((from[x] & mask) | (to[x] & ~mask));
        }
}

void Screen::fineDissolveOut(int step)
{
    const uint8_t mask = kFineMask[step & 63];
    for (int row = kDissolveRow[step & 7]; row < kScreenHeight; row += 8)
        for (int p = 0; p < 3; ++p) {
            uint8_t* to = pages[0].planes[size_t(p)].data() + row * kRowBytes;
            for (int x = 0; x < kRowBytes; ++x)
                to[x] = uint8_t(to[x] & ~mask);
        }
}

void Screen::toFrame(platform::RgbFrame& frame) const
{
    frame.width = kScreenWidth;
    frame.height = kScreenHeight;
    frame.pixels.resize(size_t(kScreenWidth) * kScreenHeight);
    uint32_t colours[8];
    for (int c = 0; c < 8; ++c) {
        const uint16_t w = palette[size_t(c)];
        const uint32_t green = (w >> 8) & 15, red = (w >> 4) & 15, blue = w & 15;
        colours[c] = (red * 17) << 16 | (green * 17) << 8 | blue * 17;
    }
    const Page& page = pages[size_t(shown & 1)];
    uint32_t* out = frame.pixels.data();
    for (int at = 0; at < kPageBytes; ++at) {
        const uint8_t b = page.planes[0][size_t(at)], r = page.planes[1][size_t(at)], g = page.planes[2][size_t(at)];
        for (int bit = 7; bit >= 0; --bit)
            *out++ = colours[(b >> bit & 1) | (r >> bit & 1) << 1 | (g >> bit & 1) << 2];
    }
}

} // namespace pop1towns
