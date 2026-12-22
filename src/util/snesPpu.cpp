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

void SnesPpu::lineWindows(int layer, int y, bool* inside) const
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
    if (!on1 && !on2) {
        std::fill(inside, inside + kWidth, false);
        return;
    }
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
    const int logic = layer < 4 ? (windowLogicBg_ >> (layer * 2)) & 3 : (windowLogicObj_ >> ((layer - 4) * 2)) & 3;
    for (int x = 0; x < kWidth; ++x) {
        // (left beyond right: an empty window)
        const bool in1 = (x >= left1 && x <= right1) != ((select & 1) != 0);
        const bool in2 = (x >= left2 && x <= right2) != ((select & 4) != 0);
        bool in;
        if (!on2)
            in = in1;
        else if (!on1)
            in = in2;
        else if (logic == 0)
            in = in1 || in2;
        else if (logic == 1)
            in = in1 && in2;
        else if (logic == 2)
            in = in1 != in2;
        else
            in = in1 == in2;
        inside[x] = in;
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

void SnesPpu::drawBackground(int index, int bitsPerPoint, std::vector<int16_t>& colour, std::vector<uint8_t>& priority) const
{
    const Background& b = bg_[size_t(index)];
    // $2106: the mosaic, blocks of n+1 points showing their first point
    const int block = (mosaic_ & (1 << index)) ? (mosaic_ >> 4) + 1 : 1;
    const int planePairs = bitsPerPoint / 2;
    // (raw pointers in the loops: the checked accesses of a debug build
    // made a picture too slow)
    const uint8_t* const memory = vram.data();
    int16_t* const colours = colour.data();
    uint8_t* const priorities = priority.data();
    for (int sy = 0; sy < kHeight; ++sy) {
        // The console shows the map's line `scroll + 1` on the screen's first line
        const int my = sy - sy % block;
        const int y = (my + b.vScroll + 1) & 0x3ff;
        const int hScroll = b.lineScroll ? (*b.lineScroll)[size_t(my)] : b.hScroll;
        const int ty = (y >> 3) & (b.tall ? 63 : 31);
        // The tile under the point, read once for its 8 points: its map
        // entry and its row's planes
        int cachedColumn = -1;
        int entry = 0;
        uint8_t planes[4] = {};
        for (int sx = 0; sx < kWidth; ++sx) {
            const int x = (sx - sx % block + hScroll) & 0x3ff;
            const int column = x >> 3;
            if (column != cachedColumn) {
                cachedColumn = column;
                const int tx = column & (b.wide ? 63 : 31);
                const int screen = (tx >> 5) + (ty >> 5) * (b.wide ? 2 : 1);
                const size_t entryAt =
                    ((size_t(b.mapAddress) + size_t(screen) * 0x400 + size_t(ty & 31) * 32 + size_t(tx & 31)) * 2) & 0xffff;
                entry = memory[entryAt] | (memory[(entryAt + 1) & 0xffff] << 8);
                const int py = (entry & 0x8000) ? 7 - (y & 7) : (y & 7);
                // Two planes a row word; 4 bits a point: planes 2-3 16 bytes later
                const size_t base = (size_t(b.charAddress) * 2 + size_t(entry & 0x3ff) * 8 * size_t(bitsPerPoint)) & 0xffff;
                for (int pair = 0; pair < planePairs; ++pair) {
                    const size_t row = (base + size_t(pair) * 16 + size_t(py) * 2) & 0xffff;
                    planes[pair * 2] = memory[row];
                    planes[pair * 2 + 1] = memory[(row + 1) & 0xffff];
                }
                // Ours: a mark over the tile under it (its rows 6-7)
                uint8_t marked[16];
                if (index == 2 && bitsPerPoint == 2 && py >= 6 && !marks_.empty() && markedTile(tx, ty, entry, marked)) {
                    planes[0] = marked[py * 2];
                    planes[1] = marked[py * 2 + 1];
                }
            }
            const int px = (entry & 0x4000) ? 7 - (x & 7) : (x & 7);
            int c = 0;
            for (int plane = 0; plane < bitsPerPoint; ++plane)
                c |= ((planes[plane] >> (7 - px)) & 1) << plane;
            if (c == 0)
                continue;
            const int palette = (entry >> 10) & 7;
            colours[sy * kWidth + sx] = int16_t(palette * (1 << bitsPerPoint) + c);
            priorities[sy * kWidth + sx] = uint8_t((entry >> 13) & 1);
        }
    }
}

void SnesPpu::setMarkAbove(uint16_t tileWord, uint8_t points, uint8_t ink, uint8_t paper)
{
    marks_[tileWord] = MarkAbove{points, ink, paper};
}

int SnesPpu::entryOf(int tx, int ty) const
{
    const Background& b = bg_[2];
    tx &= b.wide ? 63 : 31;
    ty &= b.tall ? 63 : 31;
    const int screen = (tx >> 5) + (ty >> 5) * (b.wide ? 2 : 1);
    const size_t at = ((size_t(b.mapAddress) + size_t(screen) * 0x400 + size_t(ty & 31) * 32 + size_t(tx & 31)) * 2) & 0xffff;
    return vram[at] | (vram[(at + 1) & 0xffff] << 8);
}

bool SnesPpu::markedTile(int tx, int ty, int entry, uint8_t bytes[16]) const
{
    if (marks_.empty() || (entry & 0xc000))
        return false;
    const Background& b = bg_[2];
    const int below = entryOf(tx, ty + 1);
    if (below & 0xc000)
        return false;
    const auto found = marks_.find(uint16_t(b.charAddress + (below & 0x3ff) * 8));
    if (found == marks_.end())
        return false;
    const MarkAbove& mark = found->second;
    const size_t base = (size_t(b.charAddress) * 2 + size_t(entry & 0x3ff) * 16) & 0xffff;
    for (size_t k = 0; k < 16; ++k)
        bytes[k] = vram[(base + k) & 0xffff];
    auto point = [&](int y, int x) { return ((bytes[y * 2] >> (7 - x)) & 1) | (((bytes[y * 2 + 1] >> (7 - x)) & 1) << 1); };
    // Row 6 if it and row 7 are paper under the mark (and a point to each side)
    bool free = true;
    for (int x = 0; x < 8; ++x)
        if ((mark.points | (mark.points << 1) | (mark.points >> 1)) & (0x80 >> x))
            free = free && point(6, x) == mark.paper && point(7, x) == mark.paper;
    const int y = free ? 6 : 7;
    for (int x = 0; x < 8; ++x) {
        if (!(mark.points & (0x80 >> x)))
            continue;
        const uint8_t bit = uint8_t(0x80 >> x);
        bytes[y * 2] = uint8_t((mark.ink & 1) ? bytes[y * 2] | bit : bytes[y * 2] & ~bit);
        bytes[y * 2 + 1] = uint8_t((mark.ink & 2) ? bytes[y * 2 + 1] | bit : bytes[y * 2 + 1] & ~bit);
    }
    return true;
}

void SnesPpu::addOutlined(uint16_t wordAddress, int count)
{
    for (const auto& tiles : outlined_)
        if (tiles.first == wordAddress && tiles.second == count)
            return;
    outlined_.emplace_back(wordAddress, count);
}

void SnesPpu::outline(std::vector<int16_t>& colour, std::vector<uint8_t>& priority) const
{
    const Background& b = bg_[2];
    if (!outlineOn_ || outlined_.empty() || (mosaic_ & 4) || !(((mainScreen_ | subScreen_) >> 2) & 1))
        return;
    // The points of those tiles' letters (1, or 2 with priority)
    const size_t count = size_t(kWidth) * kHeight;
    letterPoints_.assign(count, 0);
    bool any = false;
    for (int sy = 0; sy < kHeight; ++sy) {
        // As drawBackground does (no mosaic)
        const int y = (sy + b.vScroll + 1) & 0x3ff;
        const int hScroll = b.lineScroll ? (*b.lineScroll)[size_t(sy)] : b.hScroll;
        int lastColumn = -1;
        bool letters = false;
        for (int sx = 0; sx < kWidth; ++sx) {
            const size_t p = size_t(sy) * kWidth + size_t(sx);
            if (colour[p] < 0)
                continue;
            const int x = (sx + hScroll) & 0x3ff;
            if ((x >> 3) != lastColumn) {
                lastColumn = x >> 3;
                const uint16_t tile = uint16_t(b.charAddress + (entryOf(x >> 3, y >> 3) & 0x3ff) * 8);
                letters = false;
                for (const auto& tiles : outlined_)
                    letters = letters || (tile >= tiles.first && tile < tiles.first + tiles.second * 8);
            }
            if (letters) {
                letterPoints_[p] = uint8_t(1 + priority[p]);
                any = true;
            }
        }
    }
    if (!any)
        return;
    // The see-through points next to one (the 8 around it): black
    for (int sy = 0; sy < kHeight; ++sy)
        for (int sx = 0; sx < kWidth; ++sx) {
            const size_t p = size_t(sy) * kWidth + size_t(sx);
            if (colour[p] >= 0)
                continue;
            int next = 0;
            for (int dy = -1; dy <= 1 && !next; ++dy)
                for (int dx = -1; dx <= 1 && !next; ++dx) {
                    const int ny = sy + dy, nx = sx + dx;
                    if (ny >= 0 && ny < kHeight && nx >= 0 && nx < kWidth)
                        next = letterPoints_[size_t(ny) * kWidth + size_t(nx)];
                }
            if (next) {
                colour[p] = kOutline;
                priority[p] = uint8_t(next - 1);
            }
        }
}

void SnesPpu::drawSprites(std::vector<int16_t>& colour, std::vector<uint8_t>& priority) const
{
    const uint8_t* const memory = vram.data();
    int16_t* const colours = colour.data();
    uint8_t* const priorities = priority.data();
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
        if (x + size <= 0 || x >= kWidth)
            continue;   // (none of its points on the screen)
        // A sprite at y starts on scanline y + 1, the picture's row y (row
        // r shows scanline r + 1)
        for (int yy = 0; yy < size; ++yy) {
            const int sy = (y + yy) & 0xff;
            if (sy >= kHeight)
                continue;
            const int py = (attributes & 0x80) ? size - 1 - yy : yy;
            const int row = ((tile & 0xf0) + ((py >> 3) << 4)) & 0xf0;
            const uint16_t base = uint16_t(objBase_ + ((tile & 0x100) ? objGap_ : 0));
            // Each tile's row read once for its 8 points (raw pointers: see
            // drawBackground)
            int cachedNumber = -1;
            uint8_t planes[4] = {};
            for (int xx = 0; xx < size; ++xx) {
                const int sx = x + xx;
                if (sx < 0 || sx >= kWidth)
                    continue;
                const int px = (attributes & 0x40) ? size - 1 - xx : xx;
                const int number = row | ((tile + (px >> 3)) & 0x0f);
                if (number != cachedNumber) {
                    cachedNumber = number;
                    const size_t at = (size_t(base) * 2 + size_t(number) * 32 + size_t(py & 7) * 2) & 0xffff;
                    planes[0] = memory[at];
                    planes[1] = memory[(at + 1) & 0xffff];
                    planes[2] = memory[(at + 16) & 0xffff];
                    planes[3] = memory[(at + 17) & 0xffff];
                }
                const int shift = 7 - (px & 7);
                const int c = ((planes[0] >> shift) & 1) | (((planes[1] >> shift) & 1) << 1) |
                              (((planes[2] >> shift) & 1) << 2) | (((planes[3] >> shift) & 1) << 3);
                if (c == 0)
                    continue;
                colours[sy * kWidth + sx] = int16_t(128 + palette * 16 + c);
                priorities[sy * kWidth + sx] = uint8_t((attributes >> 4) & 3);
            }
        }
    }
}

void SnesPpu::spritePoints(int n, int& count, long& sumX, int& bottom) const
{
    // As drawSprites does for one sprite
    const uint8_t high = uint8_t(oam[size_t(512 + n / 4)] >> (2 * (n % 4)));
    int x = oam[size_t(4 * n)] | ((high & 1) << 8);
    if (x >= 256)
        x -= 512;
    const int y = oam[size_t(4 * n + 1)];
    const int tile = oam[size_t(4 * n + 2)] | ((oam[size_t(4 * n + 3)] & 1) << 8);
    const uint8_t attributes = oam[size_t(4 * n + 3)];
    const int size = kSpriteSizes[objSize_][(high >> 1) & 1];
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
            if (tilePoint(base, number, 4, px & 7, py & 7) == 0)
                continue;
            ++count;
            sumX += sx;
            bottom = sy > bottom ? sy : bottom;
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
    std::vector<int16_t>* colour = layerColour_;
    std::vector<uint8_t>* priority = layerPriority_;
    for (int l = 0; l < 5; ++l) {
        colour[l].assign(count, -1);
        priority[l].assign(count, 0);
    }
    drawBackground(0, 4, colour[0], priority[0]);
    drawBackground(1, 4, colour[1], priority[1]);
    drawBackground(2, 2, colour[2], priority[2]);
    outline(colour[2], priority[2]);
    drawSprites(colour[4], priority[4]);

    // Mode 1, front to back: (layer, priority)
    static const int kOrderHigh[][2] = {{2, 1}, {4, 3}, {0, 1}, {1, 1}, {4, 2}, {0, 0}, {1, 0}, {4, 1}, {4, 0}, {2, 0}};
    static const int kOrderLow[][2] = {{4, 3}, {0, 1}, {1, 1}, {4, 2}, {0, 0}, {1, 0}, {4, 1}, {2, 1}, {4, 0}, {2, 0}};
    const auto& order = bg3Priority_ ? kOrderHigh : kOrderLow;
    // Each line's windows, worked out once a line for the layers that use
    // them: the main and sub screens' layers ($212e, $212f), the colour window
    const uint8_t windowed = uint8_t(mainWindows_ | subWindows_);
    bool inside[6][kWidth] = {};
    // The layers' windows on the main or sub screen (raw pointers: see
    // drawBackground)
    const int16_t* const colours[5] = {colour[0].data(), colour[1].data(), colour[2].data(), colour[3].data(),
                                       colour[4].data()};
    const uint8_t* const priorities[5] = {priority[0].data(), priority[1].data(), priority[2].data(),
                                          priority[3].data(), priority[4].data()};
    // The palette and, after it, the letters' edge's black
    std::array<uint16_t, 257> palette{};
    std::copy(cgram.begin(), cgram.begin() + 256, palette.begin());
    auto pointOf = [&](size_t p, int x, uint8_t layers, uint8_t windows) {
        Point point;
        for (const auto& step : order) {
            const int l = step[0];
            if (!((layers >> l) & 1))
                continue;
            if (((windows >> l) & 1) && inside[l][x])
                continue;
            const int c = colours[l][p];
            if (c >= 0 && priorities[l][p] == step[1]) {
                point.colour = c;
                point.layer = l;
                break;
            }
        }
        return point;
    };

    // The 32 levels of a colour at this brightness, as 8 bits
    uint32_t levels[32];
    for (int v = 0; v < 32; ++v) {
        int w = v;
        if (brightness_ < 15)
            w = brightness_ == 0 ? 0 : w * (brightness_ + 1) / 16;
        levels[v] = uint32_t((w << 3) | (w >> 2));
    }

    const bool addSubScreen = (mathControl_ & 0x02) != 0;
    const bool halve = (mathSelect_ & 0x40) != 0;
    const bool subtract = (mathSelect_ & 0x80) != 0;
    uint32_t* const out = pixels.data();
    for (int y = 0; y < kHeight; ++y) {
        for (int l = 0; l < 6; ++l) {
            if (l == 3 || (l < 5 && !((windowed >> l) & 1)))
                continue;
            lineWindows(l, y, inside[l]);
        }
        for (int x = 0; x < kWidth; ++x) {
            const size_t p = size_t(y) * kWidth + size_t(x);
            const Point main = pointOf(p, x, mainScreen_, mainWindows_);
            int c = main.colour >= 0 ? palette[main.colour] : palette[0];
            // The colour window ($2130 bits 6-7: to black; bits 4-5: no
            // maths; 1 outside it, 2 inside, 3 always)
            const bool inColourWindow = inside[5][x];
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
            // (ours: the letters' black edge always black, not added to
            // what is under it)
            if (main.colour == kOutline)
                math = false;
            if (math) {
                int other = fixedColour_;
                bool half = halve;
                if (addSubScreen) {
                    const Point sub = pointOf(p, x, subScreen_, subWindows_);
                    if (sub.colour >= 0)
                        other = palette[sub.colour];
                    else
                        half = false;
                }
                int result = 0;
                for (int shift = 0; shift < 15; shift += 5) {
                    const int a = (c >> shift) & 31, b = (other >> shift) & 31;
                    int v = subtract ? a - b : a + b;
                    if (half)
                        v >>= 1;
                    v = v < 0 ? 0 : v > 31 ? 31 : v;
                    result |= v << shift;
                }
                c = result;
            }
            out[p] = (levels[c & 31] << 16) | (levels[(c >> 5) & 31] << 8) | levels[(c >> 10) & 31];
        }
    }
}

} // namespace util
