// The FM Towns game's windows (see menuWindow.h)

#include "core/pop1towns/menuWindow.h"

#include <algorithm>

#include "core/pop1towns/latinText.h"

namespace pop1towns {

namespace {
constexpr int kItemRows = 0x14;          // a line of text
constexpr int kRightmost = 78;           // a window's right edge, at most (its shadow inside the screen)
constexpr uint16_t kItemStep = 0x640;    // its bytes on the page
constexpr uint16_t kFramePattern = 0x651a;   // SUBPROG.COM: the frame's pieces
constexpr uint16_t kInnerPattern = 0x655e;   // its golden line
constexpr uint16_t kFont = 0xf800;           // FONT.DAT in MAIN.COM's memory
constexpr uint16_t kRedraw = 0xd5ce;         // the tiles to draw again (page 0; page 1 +0x400)
constexpr uint16_t kLastWindow = 0xf034;     // f034-f03a, f03c set
} // namespace

uint8_t MenuWindow::get(uint16_t di) const
{
    const int plane = planes_ >> 6;
    if (plane > 2)
        return 0;
    return screen_.pages[size_t(page_)].planes[size_t(plane)][di & (kPageMemory - 1)];
}

void MenuWindow::put(uint16_t di, uint8_t value)
{
    for (int plane = 0; plane < 3; ++plane)
        if (planes_ & (1 << plane))
            screen_.pages[size_t(page_)].planes[size_t(plane)][di & (kPageMemory - 1)] = value;
}

std::vector<uint8_t> MenuWindow::textBytes(uint16_t text) const
{
    const auto variant = variants_.find(text);
    const auto found = translated_.find(uint32_t(variant != variants_.end() ? variant->second : 0) << 16 | text);
    if (found != translated_.end())
        return found->second;
    std::vector<uint8_t> bytes;
    for (size_t at = text; at < cs_.size(); ++at) {
        bytes.push_back(cs_[at]);
        if (cs_[at] == 0)
            break;
    }
    return bytes;
}

int MenuWindow::textPixels(uint16_t text) const
{
    int lines = 1;
    return textWidth(textBytes(text), lines);
}

void MenuWindow::open(int left, int top, int right, int bottom, uint16_t text)
{
    // A translation's text wider or longer than the original's: the window
    // made as big as it needs (wider to the right, or moved left at the
    // screen's edge; longer down)
    const auto variant = variants_.find(text);
    const auto found = translated_.find(uint32_t(variant != variants_.end() ? variant->second : 0) << 16 | text);
    if (found != translated_.end()) {
        int lines = 1;
        const int width = (textWidth(found->second, lines) + 7) / 8 + 1;
        if (right - left < width) {
            right = left + width;
            if (right > kRightmost) {
                left = std::max(1, kRightmost - width);
                right = left + width;
            }
        }
        int originalLines = 1;
        for (uint16_t at = text; at < cs_.size() && cs_[at] != 0; ++at)
            originalLines += cs_[at] == 0x0d ? 1 : 0;
        if (lines > originalLines)
            bottom += (lines - originalLines) * kItemRows;
    }
    ram_.setW(menu::kLeft, uint16_t(left));
    ram_.setW(menu::kTop, uint16_t(top));
    ram_.setW(menu::kRight, uint16_t(right));
    ram_.setW(menu::kBottom, uint16_t(bottom));
    ram_.setW(menu::kText, text);
    open();
}

void MenuWindow::open()
{
    darkenLast();
    // The frame 13 rows above the text's top, its shadow 8 rows and a byte
    // to the right and down
    const int dx = ram_.sw(menu::kTop) - 0xd;
    const uint16_t di = uint16_t(dx * 80 + ram_.w(menu::kLeft) - 1);
    frame(uint16_t(di + 0x281), 0xaaaa);
    frame(di, 0xffff);
    text();
    // 2810:00a7: the tiles under it to be drawn again by the game
    const int row = dx >> 4;
    int bx = row * 40;
    const bool upsideDown = ram_.b(0xf213) != 0;
    if (upsideDown)
        bx = 0x3c0 - bx;
    bx += (ram_.w(menu::kLeft) - 1) >> 1;
    bx += (ram_.b(ram::kWritePage) & 1) ? kRedraw + 0x400 : kRedraw;
    const int rows = ((ram_.w(menu::kBottom) + 0x2f) >> 4) - row;
    const int columns = ((ram_.w(menu::kRight) + 3) >> 1) - ((ram_.w(menu::kLeft) - 1) >> 1);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < columns; ++c)
            ram_.setB(uint16_t(bx + c), uint8_t(ram_.b(uint16_t(bx + c)) | 0x80));
        bx += upsideDown ? -40 : 40;
    }
}

MenuWindow::Kept MenuWindow::keep() const
{
    Kept kept;
    kept.page = screen_.pages[size_t(page_)];
    for (int k = 0; k < 5; ++k)
        kept.last[size_t(k)] = ram_.w(uint16_t(kLastWindow + 2 * k));
    return kept;
}

void MenuWindow::putBack(const Kept& kept)
{
    screen_.pages[size_t(page_)] = kept.page;
    for (int k = 0; k < 5; ++k)
        ram_.setW(uint16_t(kLastWindow + 2 * k), kept.last[size_t(k)]);
}

void MenuWindow::darkenLast()
{
    if (ram_.w(0xf03c) != 0) {
        uint16_t bp = uint16_t(ram_.w(kLastWindow + 2) * 80 + ram_.w(kLastWindow));
        const int width = ram_.w(kLastWindow + 4) - ram_.w(kLastWindow);
        const int rows = ram_.w(kLastWindow + 6) - ram_.w(kLastWindow + 2);
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < width; ++c) {
                const uint16_t di = uint16_t(bp + c);
                for (const uint8_t plane : {uint8_t(0x01), uint8_t(0x42), uint8_t(0x84)}) {
                    planes(plane);
                    put(di, uint8_t(get(di) & 0xaa));
                }
            }
            bp = uint16_t(bp + 0x50);
        }
    }
    ram_.setW(0xf03c, 0xffff);
    for (int k = 0; k < 4; ++k)
        ram_.setW(uint16_t(kLastWindow + 2 * k), ram_.w(uint16_t(menu::kLeft + 2 * k)));
}

void MenuWindow::frame(uint16_t bp, uint16_t pattern)
{
    // The blue frame (or the black shadow), its pieces cut by `pattern`
    colours_[0] = pattern == 0xffff ? 0xaa : 0;
    colours_[1] = colours_[2] = colours_[3] = 0;
    const int width = ram_.w(menu::kRight) - ram_.w(menu::kLeft);
    const int height = ram_.w(menu::kBottom) - ram_.w(menu::kTop);
    uint16_t si = kFramePattern;
    corners(si, bp, pattern, width);
    across(si, uint16_t(bp + 1), pattern, width);
    inside(bp, width);
    across(si, uint16_t(bp + 0x281 + (height + 0xa) * 0x50), pattern, width);
    down(si, uint16_t(bp + 0x280), pattern);
    down(si, uint16_t(width + bp + 0x281), pattern);
    if (pattern != 0xffff)
        return;
    // 2810:0209: its golden line (planes 1 and 2)
    colours_[0] = 0;
    colours_[1] = colours_[2] = 0xff;
    colours_[3] = 0;
    si = kInnerPattern;
    corners(si, bp, pattern, width);
    across(si, uint16_t(bp + 1), pattern, width);
    across(si, uint16_t((height + 0x12) * 0x50 + bp + 1), pattern, width);
    down(si, uint16_t(bp + 0x280), pattern);
    down(si, uint16_t(width + bp + 0x281), pattern);
}

void MenuWindow::corners(uint16_t& si, uint16_t bp, uint16_t pattern, int width)
{
    const int height = ram_.w(menu::kBottom) - ram_.w(menu::kTop);
    uint16_t di = bp;
    piece(si, di, pattern);
    di = uint16_t(bp + width + 1);
    piece(si, di, pattern);
    const uint16_t bottom = uint16_t((height + 0x12) * 0x50 + bp);
    di = bottom;
    piece(si, di, pattern);
    di = uint16_t(bottom + width + 1);
    piece(si, di, pattern);
}

void MenuWindow::piece(uint16_t& si, uint16_t& di, uint16_t pattern)
{
    // 8 rows of a byte
    for (int k = 0; k < 4; ++k) {
        const uint16_t bits = uint16_t(word(si) & pattern);
        si = uint16_t(si + 2);
        patternByte(di, uint8_t(bits));
        di = uint16_t(di + 0x4f);
        patternByte(di, uint8_t(bits >> 8));
        if (k < 3)
            di = uint16_t(di + 0x4f);
    }
}

void MenuWindow::across(uint16_t& si, uint16_t di, uint16_t pattern, int width)
{
    for (int k = 0; k < width; ++k) {
        uint16_t from = si;
        piece(from, di, pattern);
        di = uint16_t(di - 0x230);
    }
    si = uint16_t(si + 8);
}

void MenuWindow::down(uint16_t& si, uint16_t di, uint16_t pattern)
{
    // A piece of 10 rows every 10 rows of the window
    const int height = ram_.w(menu::kBottom) - ram_.w(menu::kTop);
    const int count = (height & 0xffff) / 10 + 1;
    for (int k = 0; k < count; ++k) {
        uint16_t from = si;
        const uint16_t bits = uint16_t(word(from) & pattern);
        from = uint16_t(from + 2);
        patternByte(di, uint8_t(bits));
        di = uint16_t(di + 0x4f);
        patternByte(di, uint8_t(bits >> 8));
        di = uint16_t(di + 0x4f);
        piece(from, di, pattern);
        di = uint16_t(di + 0x4f);
    }
    si = uint16_t(si + 0xa);
}

void MenuWindow::inside(uint16_t bp, int width)
{
    // The window's blue: plane 0 every other pixel, planes 1 and 2 clear
    uint16_t di = uint16_t(bp + 0x281);
    const int rows = ram_.w(menu::kBottom) - ram_.w(menu::kTop) + 0xa;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < width; ++c) {
            planes(0x01);
            put(uint16_t(di + c), 0xaa);
            planes(0x06);
            put(uint16_t(di + c), 0);
        }
        di = uint16_t(di + 0x50);
    }
}

void MenuWindow::patternByte(uint16_t& di, uint8_t bits)
{
    // The pattern's bits take the frame's colour, on each plane
    const uint8_t chosen[4] = {0x01, 0x42, 0x84, 0xc8};
    for (int plane = 0; plane < 4; ++plane) {
        planes(chosen[plane]);
        put(di, uint8_t((get(di) & ~bits) | (colours_[plane] & bits)));
    }
    di = uint16_t(di + 1);
}

void MenuWindow::text()
{
    drawText(false);
}

void MenuWindow::textFromRam(uint16_t text)
{
    ram_.setW(menu::kText, text);
    drawText(true);
}

void MenuWindow::drawText(bool fromRam)
{
    const uint16_t line = uint16_t((ram_.w(menu::kTop) + 2) * 80 + ram_.w(menu::kLeft));
    uint16_t start = line;
    uint16_t di = line;
    uint16_t bx = ram_.w(menu::kText);
    // A translation's text in place of SUBPROG.COM's
    const std::vector<uint8_t>* own = nullptr;
    if (!fromRam) {
        const auto variant = variants_.find(bx);
        const uint32_t key = uint32_t(variant != variants_.end() ? variant->second : 0) << 16 | bx;
        const auto found = translated_.find(key);
        if (found != translated_.end()) {
            own = &found->second;
            bx = 0;
        }
    }
    const auto at = [&](uint16_t a) -> uint8_t {
        if (own != nullptr)
            return a < own->size() ? (*own)[a] : 0;
        return fromRam ? ram_.b(a) : cs_[a];
    };
    int shift = 0;   // a translation's letters: pixels past di
    const auto toByte = [&] {
        if (shift != 0)
            di = uint16_t(di + 1);
        shift = 0;
    };
    for (;;) {
        const uint8_t al = at(bx);
        const uint8_t ah = at(uint16_t(bx + 1));
        bx = uint16_t(bx + 1);
        if (al == 0)
            return;
        if (al == 0x0d) {
            start = uint16_t(start + kItemStep);
            di = start;
            shift = 0;
            continue;
        }
        if (isOwnLetter(al) && own != nullptr) {
            shift += latin(di, shift, ownLetter(al, ah));
            di = uint16_t(di + (shift >> 3));
            shift &= 7;
            bx = uint16_t(bx + 1);
            continue;
        }
        if (al == kColumn && own != nullptr) {
            di = uint16_t(start + ah);
            shift = 0;
            bx = uint16_t(bx + 1);
            continue;
        }
        toByte();
        if (al == 0x1e || al == 0x1f) {
            di = uint16_t(di + 1);
            continue;
        }
        // 2810:221c: a Shift-JIS character's first byte
        if ((al >= 0x81 && al < 0xa0) || (al >= 0xe0 && al < 0xfc)) {
            kanji(di, uint16_t(al << 8 | ah));
            di = uint16_t(di + 2);
            bx = uint16_t(bx + 1);
            continue;
        }
        fontLetter(di, al);
        di = uint16_t(di + 2);
    }
}

void MenuWindow::dropLine(uint16_t text, int line)
{
    if (translated_.count(text) != 0)
        return;
    std::vector<uint8_t> bytes;
    for (uint16_t at = text; at < cs_.size() && cs_[at] != 0; ++at)
        bytes.push_back(cs_[at]);
    std::vector<uint8_t> kept;
    int current = 0;
    for (size_t k = 0; k < bytes.size() && bytes[k] != 0; ++k) {
        const uint8_t c = bytes[k];
        if (c == 0x0d) {
            if (current++ != line)
                kept.push_back(c);
            continue;
        }
        // A two-byte letter (or move) kept or left out whole
        const bool pair = isOwnLetter(c) || c == kColumn || (c >= 0x81 && c < 0xa0) || (c >= 0xe0 && c < 0xfc);
        const size_t count = pair && k + 1 < bytes.size() ? 2 : 1;
        if (current != line)
            kept.insert(kept.end(), bytes.begin() + std::ptrdiff_t(k), bytes.begin() + std::ptrdiff_t(k + count));
        k += count - 1;
    }
    kept.push_back(0);
    translated_[text] = std::move(kept);
}

int MenuWindow::latin(uint16_t di, int shift, char32_t code)
{
    LatinGlyph glyph;
    if (!latinGlyph(code, glyph))
        return 0;
    di = uint16_t(di - kLatinAbove * 0x50);   // (from the row above the cell)
    for (int r = 0; r < int(glyph.rows.size()); ++r) {
        const uint32_t bits = uint32_t(glyph.rows[size_t(r)] | glyph.rows[size_t(r)] >> 1) << 16 >> shift;
        for (const uint8_t plane : {uint8_t(0x01), uint8_t(0x42), uint8_t(0x84)}) {
            planes(plane);
            for (uint16_t b = 0; b < 3; ++b)
                put(uint16_t(di + b), uint8_t(get(uint16_t(di + b)) | bits >> (24 - 8 * b)));
        }
        di = uint16_t(di + 0x50);
    }
    return glyph.advance;
}

void MenuWindow::kanji(uint16_t di, uint16_t shiftJis)
{
    // White, bold (each row with itself a pixel to the right)
    const std::array<uint16_t, 16> rows = font_.glyph(shiftJis);
    for (int r = 0; r < 16; ++r) {
        const uint16_t bits = uint16_t(rows[size_t(r)] | rows[size_t(r)] >> 1);
        for (const uint8_t plane : {uint8_t(0x01), uint8_t(0x42), uint8_t(0x84)}) {
            planes(plane);
            put(di, uint8_t(get(di) | bits >> 8));
            put(uint16_t(di + 1), uint8_t(get(uint16_t(di + 1)) | (bits & 0xff)));
        }
        di = uint16_t(di + 0x50);
    }
}

void MenuWindow::fontLetter(uint16_t di, uint8_t letter)
{
    // FONT.DAT: 0-9, A-Z, then . , / #; a space and what is past 'Z' are
    // not drawn, nor what is between '9' and 'A'; the others below '0'
    // take a letter from before the font (as the original does)
    int n;
    if (letter == '.') {
        n = 0x24;
    } else if (letter == ',') {
        n = 0x25;
    } else if (letter == '/') {
        n = 0x26;
    } else if (letter == '#') {
        n = 0x27;
    } else {
        if (letter <= 0x20 || letter > 'Z')
            return;
        uint8_t al = uint8_t(letter - 0x30);
        if (al >= 0xa) {
            al = uint8_t(al - 7);
            if (al < 0xa)
                return;
        }
        n = int8_t(al);
    }
    uint16_t si = uint16_t(kFont + n * 32);
    for (int r = 0; r < 16; ++r) {
        const uint8_t low = ram_.b(si);
        const uint8_t high = ram_.b(uint16_t(si + 1));
        for (const uint8_t plane : {uint8_t(0x01), uint8_t(0x42), uint8_t(0x84)}) {
            planes(plane);
            put(di, uint8_t(get(di) | low));
            put(uint16_t(di + 1), uint8_t(get(uint16_t(di + 1)) | high));
        }
        si = uint16_t(si + 2);
        di = uint16_t(di + 0x50);
    }
}

void MenuWindow::clearCell(uint16_t di)
{
    for (int r = 0; r < 16; ++r) {
        for (int k = 0; k < 2; ++k) {
            planes(0x01);
            put(uint16_t(di + k), 0xaa);
            planes(0x42);
            put(uint16_t(di + k), 0);
            planes(0x84);
            put(uint16_t(di + k), 0);
        }
        di = uint16_t(di + 0x50);
    }
}

void MenuWindow::invertCell(uint16_t di)
{
    for (int r = 0; r < 16; ++r) {
        for (const uint8_t plane : {uint8_t(0x01), uint8_t(0x42), uint8_t(0x84)}) {
            planes(plane);
            put(di, uint8_t(~get(di)));
        }
        di = uint16_t(di + 0x50);
    }
}

uint16_t MenuWindow::itemPlace(int item, int& width) const
{
    width = ram_.w(menu::kRight) - ram_.w(menu::kLeft);
    return uint16_t(ram_.w(menu::kTop) * 80 + item * kItemStep + ram_.w(menu::kLeft));
}

void MenuWindow::lookChosen(int item)
{
    // The letters' colour out of planes 0 and 2: red on black
    int width;
    const uint16_t bp = itemPlace(item, width);
    for (int r = 0; r < kItemRows; ++r) {
        for (int c = 0; c < width; ++c) {
            const uint16_t di = uint16_t(bp + r * 0x50 + c);
            planes(0x84);
            const uint8_t keep = uint8_t(~get(di));
            planes(0x01);
            put(di, uint8_t(get(di) & keep));
            planes(0x84);
            put(di, uint8_t(get(di) & keep));
        }
    }
}

void MenuWindow::lookNormal(int item)
{
    // White letters (plane 2's) on the window's blue
    int width;
    const uint16_t bp = itemPlace(item, width);
    for (int r = 0; r < kItemRows; ++r) {
        for (int c = 0; c < width; ++c) {
            const uint16_t di = uint16_t(bp + r * 0x50 + c);
            planes(0x84);
            const uint8_t letters = get(di);
            planes(0x42);
            put(di, letters);
            planes(0x01);
            put(di, uint8_t(letters | 0xaa));
        }
    }
}

void MenuWindow::invertItem(int item)
{
    int width;
    const uint16_t bp = itemPlace(item, width);
    for (int r = 0; r < kItemRows; ++r) {
        for (int c = 0; c < width; ++c) {
            const uint16_t di = uint16_t(bp + r * 0x50 + c);
            for (const uint8_t plane : {uint8_t(0x01), uint8_t(0x42), uint8_t(0x84)}) {
                planes(plane);
                put(di, uint8_t(~get(di)));
            }
        }
    }
}

void MenuWindow::greyItem(int item)
{
    // Plane 1's letters into plane 2, and into plane 0 with the blue
    int width;
    const uint16_t bp = itemPlace(item, width);
    for (int r = 0; r < kItemRows; ++r) {
        for (int c = 0; c < width; ++c) {
            const uint16_t di = uint16_t(bp + r * 0x50 + c);
            planes(0x42);
            const uint8_t letters = get(di);
            planes(0x84);
            put(di, letters);
            planes(0x01);
            put(di, uint8_t(letters | 0xaa));
        }
    }
}

int MenuWindow::keyboard()
{
    if (typed_.empty())
        return -1;
    const int code = typed_.front();
    typed_.pop_front();
    return code - 1;
}

void MenuWindow::keyboardKeys()
{
    for (int code = keyboard(); code >= 0; code = keyboard()) {
        if (code == 0) {
            ram_.setB(0xe6c2, uint8_t(ram_.b(0xe6c2) | 0x20));
            ram_.setB(0xe6c3, uint8_t(ram_.b(0xe6c3) | 0x20));
        } else if (code == 0x0d) {
            ram_.setB(0xe6c2, uint8_t(ram_.b(0xe6c2) | 0x10));
            ram_.setB(0xe6c3, uint8_t(ram_.b(0xe6c3) | 0x10));
        }
    }
}

uint8_t MenuWindow::pressed()
{
    // Two frames (0xcdaa counts them), then what was pressed since: the
    // keys gathered (0xe6c2) and the pad held (0xe6c4) against the last
    // ones (0xe6c5)
    frame();
    frame();
    keyboardKeys();
    const uint8_t now = uint8_t(ram_.b(0xe6c2) | ram_.b(0xe6c4));
    ram_.setB(0xe6c2, 0);
    const uint8_t last = ram_.b(0xe6c5);
    ram_.setB(0xe6c5, now);
    return uint8_t((last ^ now) & now);
}

uint8_t MenuWindow::waitKey()
{
    for (;;) {
        const uint8_t keys = pressed();
        if (keys != 0)
            return keys;
    }
}

int MenuWindow::choose(int count)
{
    const auto choice = [this] { return int(ram_.w(menu::kChoice)); };
    blink_ = 0x1f;
    ram_.setB(0xe6c5, 0xff);
    const auto steady = [&] {
        // 2810:1f62: the item back to its colours
        if ((blink_ & 0x10) == 0)
            invertItem(choice());
    };
    for (;;) {
        uint8_t keys = pressed();
        ++blink_;
        if ((blink_ & 0xf) == 0)
            invertItem(choice());
        // Up and down (or left and right) together: neither
        if ((keys & 3) == 3)
            keys &= 0xfc;
        if ((keys & 0xc) == 0xc)
            keys &= 0xf3;
        if (keys == 0)
            continue;
        if (keys & 1) {
            steady();
            lookNormal(choice());
            blink_ = 0x1f;
            int at = choice();
            if (at == 0)
                at = count;
            ram_.setW(menu::kChoice, uint16_t(at - 1));
        } else if (keys & 2) {
            steady();
            lookNormal(choice());
            blink_ = 0x1f;
            int at = choice() + 1;
            if (at == count)
                at = 0;
            ram_.setW(menu::kChoice, uint16_t(at));
        } else if (keys & 0x10) {
            steady();
            lookChosen(choice());
            return choice();
        } else if (keys & 0x20) {
            steady();
            lookNormal(choice());
            return -1;
        }
    }
}

uint8_t MenuWindow::typedKey()
{
    // The table of 2810:2058: the letters by their keys' rows
    static const char kTop[] = "QWERTYUIOP";
    static const char kMiddle[] = "ASDFGHJKL";
    static const char kBottom[] = "ZXCVBNM";
    static const uint8_t kArrows[] = {0x1e, 0x1d, 0x1c, 0x1f};
    for (;;) {
        // 2810:2076: the pad held: A Return, B none
        const uint8_t pad = ram_.b(0xe6c4);
        if (pad & 0x10)
            return 0x0d;
        if (pad & 0x20)
            return 0;
        const int al = keyboard();
        if (al < 0) {
            frame();
            continue;
        }
        if (al == 0x30)
            return '-';
        if (al == 0x31)
            return '.';
        if (al == 0x32)
            return '/';
        if (al == 0x34)
            return ' ';
        if (al == 0x39)
            return 0x7f;
        if (al >= 1 && al <= 0xa)
            return uint8_t(al == 0xa ? '0' : '0' + al);
        if (al >= 0x10 && al <= 0x19)
            return uint8_t(kTop[al - 0x10]);
        if (al >= 0x1d && al <= 0x25)
            return uint8_t(kMiddle[al - 0x1d]);
        if (al >= 0x29 && al <= 0x2f)
            return uint8_t(kBottom[al - 0x29]);
        if (al >= 0x3a && al <= 0x3d)
            return kArrows[al - 0x3a];
        if (al == 0xe)
            return 8;
        if (al == 0x1c)
            return 0x0d;
    }
}

void MenuWindow::clearPages()
{
    for (Page& page : screen_.pages)
        page.clear();
    ram_.setB(ram::kShownPage, 0);
    ram_.setB(ram::kWritePage, 0);
    screen_.shown = 0;
    page_ = 0;
}

} // namespace pop1towns
