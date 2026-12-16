#include "util/snesPpu.h"

#include <algorithm>

namespace util {

namespace {
// Sprite sizes of $2101 (small, large), in points
constexpr int kSpriteSizes[8][2] = {{8, 16}, {8, 32}, {8, 64}, {16, 32}, {16, 64}, {32, 64}, {16, 32}, {16, 32}};
} // namespace

void SnesPpu::writeRegister(uint16_t address, uint8_t value)
{
    switch (address) {
    case 0x2100:
        forcedBlank_ = (value & 0x80) != 0;
        brightness_ = value & 0x0f;
        break;
    case 0x2101:
        objSize_ = value >> 5;
        objBase_ = uint16_t((value & 7) << 13);
        objGap_ = uint16_t((((value >> 3) & 3) + 1) << 12);
        break;
    case 0x2106:
        mosaic_ = value;
        break;
    case 0x2105:
        // Only mode 1 is drawn (bits 0-2)
        bg3Priority_ = (value & 8) != 0;
        break;
    case 0x2107:
    case 0x2108:
    case 0x2109:
    case 0x210a: {
        Background& b = bg_[address - 0x2107];
        b.mapAddress = uint16_t((value & 0xfc) << 8);
        b.wide = (value & 1) != 0;
        b.tall = (value & 2) != 0;
        break;
    }
    case 0x210b:
        bg_[0].charAddress = uint16_t((value & 0x0f) << 12);
        bg_[1].charAddress = uint16_t((value >> 4) << 12);
        break;
    case 0x210c:
        bg_[2].charAddress = uint16_t((value & 0x0f) << 12);
        bg_[3].charAddress = uint16_t((value >> 4) << 12);
        break;
    case 0x210d:
    case 0x210f:
    case 0x2111:
    case 0x2113: {
        // Horizontal: the new byte, the latch and the last horizontal's bits
        Background& b = bg_[(address - 0x210d) / 2];
        b.hScroll = uint16_t(((value << 8) | (scrollLatch_ & ~7) | (hScrollLatch_ & 7)) & 0x3ff);
        scrollLatch_ = value;
        hScrollLatch_ = value;
        break;
    }
    case 0x210e:
    case 0x2110:
    case 0x2112:
    case 0x2114: {
        Background& b = bg_[(address - 0x210e) / 2];
        b.vScroll = uint16_t(((value << 8) | scrollLatch_) & 0x3ff);
        scrollLatch_ = value;
        break;
    }
    case 0x2123:
    case 0x2124:
    case 0x2125:
        windowSelect_[size_t(address - 0x2123)] = value;
        break;
    case 0x2126:
    case 0x2127:
    case 0x2128:
    case 0x2129:
        windowEnds_[size_t(address - 0x2126)] = value;
        break;
    case 0x212a:
        windowLogicBg_ = value;
        break;
    case 0x212b:
        windowLogicObj_ = value;
        break;
    case 0x212e:
        mainWindows_ = value;
        break;
    case 0x212f:
        subWindows_ = value;
        break;
    case 0x212c:
        mainScreen_ = value;
        break;
    case 0x212d:
        subScreen_ = value;
        break;
    case 0x2130:
        mathControl_ = value;
        break;
    case 0x2131:
        mathSelect_ = value;
        break;
    case 0x2132: {
        // Bits 5-7 say which of red, green and blue take the value
        const uint16_t level = value & 0x1f;
        if (value & 0x20)
            fixedColour_ = uint16_t((fixedColour_ & ~0x001f) | level);
        if (value & 0x40)
            fixedColour_ = uint16_t((fixedColour_ & ~0x03e0) | (level << 5));
        if (value & 0x80)
            fixedColour_ = uint16_t((fixedColour_ & ~0x7c00) | (level << 10));
        break;
    }
    default:
        break;
    }
}

void SnesPpu::setLineScroll(int background, const std::array<uint16_t, kHeight>* scroll)
{
    bg_[size_t(background)].lineScroll = scroll;
}

void SnesPpu::setLineWindows(const std::array<uint16_t, kHeight>* window1, const std::array<uint16_t, kHeight>* window2,
                             const std::array<uint16_t, kHeight>* selects)
{
    lineWindow1_ = window1;
    lineWindow2_ = window2;
    lineWindowSelects_ = selects;
}

bool SnesPpu::inWindows(int layer, int x, int y) const
{
    int select = 0;
    if (layer < 4) {
        const int r = layer >> 1;
        int value = windowSelect_[size_t(r)];
        if (lineWindowSelects_)
            value = r == 0 ? (*lineWindowSelects_)[size_t(y)] & 0xff : (*lineWindowSelects_)[size_t(y)] >> 8;
        select = (value >> ((layer & 1) * 4)) & 0x0f;
    } else {
        select = (windowSelect_[2] >> ((layer - 4) * 4)) & 0x0f;
    }
    const bool on1 = (select & 2) != 0, on2 = (select & 8) != 0;
    if (!on1 && !on2)
        return false;
    int left1 = windowEnds_[0], right1 = windowEnds_[1];
    if (lineWindow1_) {
        left1 = (*lineWindow1_)[size_t(y)] & 0xff;
        right1 = (*lineWindow1_)[size_t(y)] >> 8;
    }
    int left2 = windowEnds_[2], right2 = windowEnds_[3];
    if (lineWindow2_) {
        left2 = (*lineWindow2_)[size_t(y)] & 0xff;
        right2 = (*lineWindow2_)[size_t(y)] >> 8;
    }
    // (left beyond right: an empty window)
    const bool in1 = (x >= left1 && x <= right1) != ((select & 1) != 0);
    const bool in2 = (x >= left2 && x <= right2) != ((select & 4) != 0);
    if (!on2)
        return in1;
    if (!on1)
        return in2;
    const int logic = layer < 4 ? (windowLogicBg_ >> (layer * 2)) & 3 : (windowLogicObj_ >> ((layer - 4) * 2)) & 3;
    switch (logic) {
    case 0: return in1 || in2;
    case 1: return in1 && in2;
    case 2: return in1 != in2;
    default: return in1 == in2;
    }
}

void SnesPpu::writeVram(uint16_t wordAddress, const uint8_t* data, size_t size)
{
    size_t at = size_t(wordAddress & 0x7fff) * 2;
    for (size_t k = 0; k < size; ++k)
        vram[(at + k) & 0xffff] = data[k];
}

int SnesPpu::tilePoint(uint16_t charAddress, int tile, int bitsPerPoint, int x, int y) const
{
    // Two planes a row word; 4 bits a point: planes 2-3 16 bytes later
    const size_t base = (size_t(charAddress) * 2 + size_t(tile) * 8 * size_t(bitsPerPoint)) & 0xffff;
    int colour = 0;
    for (int pair = 0; pair < bitsPerPoint / 2; ++pair) {
        const size_t row = (base + size_t(pair) * 16 + size_t(y) * 2) & 0xffff;
        colour |= ((vram[row] >> (7 - x)) & 1) << (2 * pair);
        colour |= ((vram[(row + 1) & 0xffff] >> (7 - x)) & 1) << (2 * pair + 1);
    }
    return colour;
}

void SnesPpu::drawBackground(int index, int bitsPerPoint, std::vector<int>& colour, std::vector<int>& priority) const
{
    const Background& b = bg_[size_t(index)];
    // $2106: the mosaic, blocks of n+1 points showing their first point
    const int block = (mosaic_ & (1 << index)) ? (mosaic_ >> 4) + 1 : 1;
    for (int sy = 0; sy < kHeight; ++sy) {
        // The console shows the map's line `scroll + 1` on the screen's first line
        const int my = sy - sy % block;
        const int y = (my + b.vScroll + 1) & 0x3ff;
        const int hScroll = b.lineScroll ? (*b.lineScroll)[size_t(my)] : b.hScroll;
        for (int sx = 0; sx < kWidth; ++sx) {
            const int x = (sx - sx % block + hScroll) & 0x3ff;
            const int tx = (x >> 3) & (b.wide ? 63 : 31);
            const int ty = (y >> 3) & (b.tall ? 63 : 31);
            const int screen = (tx >> 5) + (ty >> 5) * (b.wide ? 2 : 1);
            const size_t entryAt = ((size_t(b.mapAddress) + size_t(screen) * 0x400 + size_t(ty & 31) * 32 + size_t(tx & 31)) * 2) & 0xffff;
            const int entry = vram[entryAt] | (vram[(entryAt + 1) & 0xffff] << 8);
            const int px = (entry & 0x4000) ? 7 - (x & 7) : (x & 7);
            const int py = (entry & 0x8000) ? 7 - (y & 7) : (y & 7);
            const int c = tilePoint(b.charAddress, entry & 0x3ff, bitsPerPoint, px, py);
            if (c == 0)
                continue;
            const int palette = (entry >> 10) & 7;
            colour[size_t(sy * kWidth + sx)] = palette * (1 << bitsPerPoint) + c;
            priority[size_t(sy * kWidth + sx)] = (entry >> 13) & 1;
        }
    }
}

void SnesPpu::drawSprites(std::vector<int>& colour, std::vector<int>& priority) const
{
    // The lower numbers in front: drawn last
    for (int n = 127; n >= 0; --n) {
        const uint8_t high = uint8_t(oam[size_t(512 + n / 4)] >> (2 * (n % 4)));
        int x = oam[size_t(4 * n)] | ((high & 1) << 8);
        if (x >= 256)
            x -= 512;
        const int y = oam[size_t(4 * n + 1)];
        const int tile = oam[size_t(4 * n + 2)] | ((oam[size_t(4 * n + 3)] & 1) << 8);
        const uint8_t attributes = oam[size_t(4 * n + 3)];
        const int size = kSpriteSizes[objSize_][(high >> 1) & 1];
        const int palette = (attributes >> 1) & 7;
        // A sprite at y starts on scanline y + 1, the picture's row y (row
        // r shows scanline r + 1)
        for (int yy = 0; yy < size; ++yy) {
            const int sy = (y + yy) & 0xff;
            if (sy >= kHeight)
                continue;
            for (int xx = 0; xx < size; ++xx) {
                const int sx = x + xx;
                if (sx < 0 || sx >= kWidth)
                    continue;
                const int px = (attributes & 0x40) ? size - 1 - xx : xx;
                const int py = (attributes & 0x80) ? size - 1 - yy : yy;
                const int row = ((tile & 0xf0) + ((py >> 3) << 4)) & 0xf0;
                const int number = row | ((tile + (px >> 3)) & 0x0f);
                const uint16_t base = uint16_t(objBase_ + ((tile & 0x100) ? objGap_ : 0));
                const int c = tilePoint(base, number, 4, px & 7, py & 7);
                if (c == 0)
                    continue;
                colour[size_t(sy * kWidth + sx)] = 128 + palette * 16 + c;
                priority[size_t(sy * kWidth + sx)] = (attributes >> 4) & 3;
            }
        }
    }
}

void SnesPpu::render(std::vector<uint32_t>& pixels) const
{
    const size_t count = size_t(kWidth) * kHeight;
    pixels.assign(count, 0);
    if (forcedBlank_)
        return;

    // Each layer's colour and priority a point (mode 1: BG3 with 4 colours)
    std::vector<int> colour[5], priority[5];
    for (int l = 0; l < 5; ++l) {
        colour[l].assign(count, -1);
        priority[l].assign(count, 0);
    }
    drawBackground(0, 4, colour[0], priority[0]);
    drawBackground(1, 4, colour[1], priority[1]);
    drawBackground(2, 2, colour[2], priority[2]);
    drawSprites(colour[4], priority[4]);

    // Mode 1, front to back: (layer, priority)
    static const int kOrderHigh[][2] = {{2, 1}, {4, 3}, {0, 1}, {1, 1}, {4, 2}, {0, 0}, {1, 0}, {4, 1}, {4, 0}, {2, 0}};
    static const int kOrderLow[][2] = {{4, 3}, {0, 1}, {1, 1}, {4, 2}, {0, 0}, {1, 0}, {4, 1}, {2, 1}, {4, 0}, {2, 0}};
    const auto& order = bg3Priority_ ? kOrderHigh : kOrderLow;
    // The layers' windows on the main or sub screen ($212e, $212f)
    auto pointOf = [&](size_t p, uint8_t layers, uint8_t windows) {
        Point point;
        const int x = int(p % kWidth), y = int(p / kWidth);
        for (const auto& step : order) {
            const int l = step[0];
            if (!((layers >> l) & 1))
                continue;
            if (((windows >> l) & 1) && inWindows(l, x, y))
                continue;
            if (colour[l][p] >= 0 && priority[l][p] == step[1]) {
                point.colour = colour[l][p];
                point.layer = l;
                break;
            }
        }
        return point;
    };

    const bool addSubScreen = (mathControl_ & 0x02) != 0;
    const bool halve = (mathSelect_ & 0x40) != 0;
    const bool subtract = (mathSelect_ & 0x80) != 0;
    for (size_t p = 0; p < count; ++p) {
        const Point main = pointOf(p, mainScreen_, mainWindows_);
        int c = main.colour >= 0 ? cgram[size_t(main.colour)] : cgram[0];
        // The colour window ($2130 bits 6-7: to black; bits 4-5: no
        // maths; 1 outside it, 2 inside, 3 always)
        const bool inColourWindow = inWindows(5, int(p % kWidth), int(p / kWidth));
        auto applies = [&](int setting) {
            return setting == 3 || (setting == 1 && !inColourWindow) || (setting == 2 && inColourWindow);
        };
        if (applies(mathControl_ >> 6))
            c = 0;
        // Colour maths on this layer (bits 0-3 backgrounds, 4 the sprites
        // of palettes 4-7, 5 the backdrop)
        bool math = ((mathSelect_ >> main.layer) & 1) && !applies((mathControl_ >> 4) & 3);
        if (main.layer == 4 && main.colour < 192)
            math = false;
        if (math) {
            int other = fixedColour_;
            bool half = halve;
            if (addSubScreen) {
                const Point sub = pointOf(p, subScreen_, subWindows_);
                if (sub.colour >= 0)
                    other = cgram[size_t(sub.colour)];
                else
                    half = false;
            }
            int result = 0;
            for (int shift = 0; shift < 15; shift += 5) {
                const int a = (c >> shift) & 31, b = (other >> shift) & 31;
                int v = subtract ? a - b : a + b;
                if (half)
                    v >>= 1;
                result |= std::clamp(v, 0, 31) << shift;
            }
            c = result;
        }
        uint32_t rgb = 0;
        for (int shift = 0; shift < 15; shift += 5) {
            int v = (c >> shift) & 31;
            if (brightness_ < 15)
                v = brightness_ == 0 ? 0 : v * (brightness_ + 1) / 16;
            const uint32_t level = uint32_t((v << 3) | (v >> 2));
            rgb |= level << (16 - shift / 5 * 8);
        }
        pixels[p] = rgb;
    }
}

} // namespace util
