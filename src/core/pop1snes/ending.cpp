#include "core/pop1snes/ending.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>

#include "core/pop1snes/level.h"
#include "core/pop1snes/picture.h"
#include "core/pop1snes/text.h"

namespace pop1snes {

namespace {

constexpr int kPreset = 5;                 // the screen's preset of the ending
constexpr uint32_t kTextMap = 0x7ee000;    // BG3's map in RAM
// The story's last lines, each ending in 0 (the Japanese ROM's in its own
// letters, 2 bytes each, ending in a 0 word)
constexpr RomPlace kLines{0x03bd36, 0x03bf8b};
constexpr RomPlace kFirstColours{0x03ab4e, 0x03acda};   // the palette's first row (03:aaa9)
// The frames the console takes to send song 0x12 to the sound chip (Mesen)
constexpr int kSongSendFrames = 5;
constexpr uint32_t kSine = 0x00982a;       // 00:97f1: a quarter turn of sines, 64 words (256 = 1)
constexpr int kScreenLines = 224;

// 03:af64: the journey's levels (from 1), the shape that closes each and
// its middle
struct Clip {
    int level;
    int shape;   // 0 circle (03:b027), 1 square (03:b0a2), 2 kite (03:b166), 3 hexagon (03:b23f)
    int x, y;
};
constexpr Clip kClips[] = {
    {1, 0, 0x80, 0xa0}, {3, 1, 0x70, 0x70}, {5, 0, 0x8c, 0x40}, {6, 2, 0x70, 0xa0}, {9, 3, 0x98, 0x70},
    {11, 0, 0xb0, 0xa0}, {13, 1, 0x88, 0x20}, {15, 0, 0x80, 0x70}, {18, 2, 0x80, 0xa0}, {20, 3, 0x90, 0x60},
};

// 03:b3d5: the names
constexpr uint16_t kNamesFont = 0x4000;       // BG3's tiles in the names (resource 0x4a: big letters, logos, small letters from 0x100)
constexpr RomPlace kNames{0x03b862, 0x03b9d7};      // 03:b55f: the names' text (codes 1-3 the letters' size, 0x0d a line's end, 0 the end)
constexpr RomPlace kBigTiles{0x03bc25, 0x03be7a};   // a big letter's first tile
constexpr RomPlace kBigWidths{0x03bcaa, 0x03beff};  // and its width in tiles
constexpr RomPlace kElephantX{0x03b852, 0x03b9c7};  // the elephant's 8 frames: x and y moves
constexpr RomPlace kElephantY{0x03b85a, 0x03b9cf};
constexpr int kElephantFrame = 0x479;      // its first drawing
constexpr uint32_t kWaveStart = 0x008073;  // 03:b71a: BG1's scroll a line (bank 00)
constexpr uint32_t kWave = 0x008175;       // 03:b74e: the same, moving with the frames
// The frames the console takes for each step of 03:b3d5 (Mesen: 03:b3d5
// at 11746, the pictures at 11748 and 11758, the letters at 11762, the
// palettes at 11781, the song at 11783, the first pass at 11787)
constexpr int kNamesSetUpFrames[] = {2, 10, 4, 19, 1, 4};
constexpr int kNamesStepFrames = 2;

// 03:c58a: two signed words multiplied (00:93e6 on their sizes)
int32_t multiply(int16_t a, int16_t b)
{
    return int32_t(a) * int32_t(b);
}

} // namespace

// 03:aba8: 03:abc1 (the screen off, $0456 = ff: no buttons, no sounds of
// the levels), then the three parts
void Ending::start()
{
    palaceScene();
    journey();
    credits();
}

void Ending::startCredits()
{
    at(0x0456) = 0xff;   // 03:abc9
    credits();
}

// --- 03:abcf: the palace's pictures ----------------------------------------

void Ending::palaceScene()
{
    // The frames the console takes to unpack each picture (Mesen: 03:abcf
    // at 2850, the pictures at 2853, 2870 and 2887, the song at 2897; the
    // Japanese ROM, with its font first: 2850, 2872, 2888, 2906 and 2915)
    static constexpr int kUsa[] = {3, 17, 17, 10};
    static constexpr int kJapan[] = {22, 16, 18, 9};
    const int* frames = console_.rom().japan() ? kJapan : kUsa;
    add([this] {
        palaceSetUp();
        translateText();
    }, frames[0]);
    add([this] {
        loadPicture(console_, 0x0a);   // 00:b519
        sendPicture(true);
    }, frames[1]);
    add([this] {
        loadPicture(console_, 0x0b);
        sendPicture(false);
    }, frames[2]);
    add([this] { loadPicture(console_, 0x0c); }, frames[3]);
    add([this] {
        // 03:ac08: the text's and the pictures' counters
        setWord(0x0b8f, 0);
        setWord(0x0b8c, 0);
        setWord(0x0c60, 0);
        at(0x0c5d) = 0;
        at(0x0c5e) = 0x1e;
        at(0x0c5f) = 0;
        // BG1, BG3 and the sprites on the main screen, BG2 below; BG1 added
        // to it (the two pictures melted)
        console_.ppu.writeRegister(0x212c, 0x15);
        console_.ppu.writeRegister(0x212d, 0x02);
        console_.ppu.writeRegister(0x2130, 0x02);
        console_.ppu.writeRegister(0x2131, 0x01);
        console_.fadeIn();                       // 03:a2d3
        console_.paletteRow(4, 0x10);            // 03:a8fa
        console_.paletteRowScaled(5, 0x10, 0);   // 03:ab17
        sendText(console_, kPreset);             // 03:c276
        console_.screenOn();                     // 00:b60f
        console_.sound.playSong(console_.rom().song(0x12));           // 00:f993
    }, kSongSendFrames + 0x10 * 2 + 0x3c);       // 03:ac60 (03:aa65)
    // 03:ac7f: both pictures a point down every 3 frames, from ffff to 0x1f
    for (int v = 0; v < 0x20; ++v)
        add([this, v] { scrollIn(v); }, 3);
    add([this] { textTurn(); });
    // 03:ac74 (03:a2f4): to black, a step every 2 frames, then 32 frames
    add([this] { console_.fadeOut(2); }, 0x10 * 2);
}

void Ending::palaceSetUp()
{
    console_.screenOff();            // 00:b60b
    at(0x0456) = 0xff;               // 03:abc9
    console_.clearVideo();           // 00:9b4e
    console_.screenPreset(kPreset);  // 00:9b40
    if (console_.rom().japan()) {
        // 03:ad69: its own letters (03:c10a), the page blank (03:c49f)
        loadJapaneseFont(console_, kPreset);
        clearPage(console_);
    } else {
        loadFont(console_, kPreset);     // 00:9b6c
        clearText(console_);             // 03:c23e
    }
    // 03:aaa9: the palette's first 16 colours
    for (int c = 0; c < 16; ++c)
        console_.ppu.cgram[size_t(c)] = console_.rom().word(console_.rom().place(kFirstColours) + uint32_t(c) * 2);
    // 03:af4d: the windows' copy of the map without its priority
    for (uint32_t k = 2; k < 0x800; k += 2)
        console_.setRamWord(0x7ef800 + k, uint16_t(console_.ramWord(0x7ef800 + k) & 0xdfff));
}

// 03:b78a: the picture to video memory: the first one as it is (its map
// at 5800, its tiles at 0); the second with its map's tiles 0x200 on and
// one palette up (03:b7b9), at 5c00 and 2000. Its last 4 rows blank first
// (03:b7d3)
void Ending::sendPicture(bool first)
{
    for (uint32_t k = 0; k < 0x100; k += 2)
        console_.setRamWord(0x7e2700 + k, 0);
    if (first) {
        console_.copyListed(console_.rom().place({0x03b840, 0x03b9b5}));
        console_.copyListed(console_.rom().place({0x03b849, 0x03b9be}));
        return;
    }
    for (uint32_t k = 0; k < 0x700; k += 2)
        console_.setRamWord(0x7e2000 + k, uint16_t(console_.ramWord(0x7e2000 + k) + 0x600));
    console_.copyListed(console_.rom().place({0x03b82e, 0x03b9a3}));
    console_.copyListed(console_.rom().place({0x03b837, 0x03b9ac}));
}

void Ending::scrollIn(int value)
{
    setWord(0x022b, uint16_t(value));
    setWord(0x022f, uint16_t(value));
    console_.requestScreen(0);
}

// 03:acaa: while the lines last, a frame: the text, the pictures
void Ending::textTurn()
{
    // (a word: the Japanese lines end in a 0 word)
    if (lines_.empty() ? console_.rom().word(console_.rom().place(kLines) + word(0x0b8f)) == 0
                       : word(0x0b8f) >= lines_.size())
        return;
    textScroll();
    pictureFade();
    console_.requestScreen(0);
    addFirst([this] { textTurn(); });
    addFirst([] {}, 1);   // 03:aa63
}

// 03:accf: every 8 frames the text a point up ($0233); every 8 points,
// the two rows below the screen to video memory (03:aee2), the next one
// blanked and its line written (without the front priority)
void Ending::textScroll()
{
    if (at(0x0b8e)++ < 7)
        return;
    at(0x0b8e) = 0;
    setWord(0x0233, uint16_t(word(0x0233) + 1));
    if (at(0x0c5d)) {
        --at(0x0c5d);
        return;
    }
    // (03:aee2 queues the two rows' copy, done by the frame's interrupt:
    // after the line below is written)
    const int queued = at(0x0c5e);
    const uint32_t row = at(0x0c5e) & 0x1f;
    if (console_.rom().japan()) {
        japaneseLine(queued);
        return;
    }
    const uint32_t lines = console_.rom().place(kLines);
    for (uint32_t k = 0; k < 0x40; k += 2)
        console_.setRamWord(kTextMap + row * 0x40 + k, 0x0200);
    uint32_t line = word(0x0b8f);
    const bool translated = !lines_.empty();
    if (translated ? line < lines_.size() : console_.rom().byte(lines + line) != 0) {
        if (translated) {
            // Ours: the translation's line, from the third column as the ROM's
            setWord(0x0b8f, uint16_t(line + 1));
            writeLine(int(row), console_.translation.encode(console_.ppu, U"  " + lines_[line]));
        } else {
            const uint32_t from = lines + line;
            while (console_.rom().byte(lines + line) != 0)
                ++line;
            setWord(0x0b8f, uint16_t(line + 1));
            writeLine(int(row), from);
        }
        for (uint32_t k = 0; k < 0x40; k += 2)
            console_.setRamWord(kTextMap + row * 0x40 + k,
                                uint16_t(console_.ramWord(kTextMap + row * 0x40 + k) & 0x03ff));
        at(0x0c5e) = uint8_t((at(0x0c5e) + 1) & 0x1f);
    }
    for (int k = 0; k < 2; ++k) {
        const uint32_t copied = uint32_t(queued + k) & 0x1f;
        console_.copyToVram(kTextMap + copied * 0x40, uint16_t(0x7c00 + copied * 0x20), 0x40);
    }
    at(0x0c5d) = 7;
}

// 03:ae87 (the Japanese ROM): its letters are two rows tall: both rows
// blanked (tile 0), the line written from column 2 (03:c277), two rows on;
// a line every 16 points (the American, every 8)
void Ending::japaneseLine(int queued)
{
    const uint32_t row = uint32_t(queued) & 0x1f;
    for (uint32_t k = 0; k < 0x40; k += 2) {
        console_.setRamWord(kTextMap + row * 0x40 + k, 0);
        console_.setRamWord(kTextMap + ((row * 0x40 + 0x40 + k) & 0x7ff), 0);
    }
    const uint32_t lines = console_.rom().place(kLines);
    uint32_t line = word(0x0b8f);
    if (console_.rom().word(lines + line) != 0) {
        const uint32_t from = lines + line;
        // 03:aeb5: the next line after the 0 word, 2 bytes at a time
        while (console_.rom().word(lines + line) != 0)
            line += 2;
        setWord(0x0b8f, uint16_t(line + 2));
        writeJapaneseText(console_, from, int(row), 2);
        at(0x0c5e) = uint8_t((at(0x0c5e) + 2) & 0x1f);
    }
    for (int k = 0; k < 2; ++k) {
        const uint32_t copied = uint32_t(queued + k) & 0x1f;
        console_.copyToVram(kTextMap + copied * 0x40, uint16_t(0x7c00 + copied * 0x20), 0x40);
    }
    at(0x0c5d) = 0x0f;
}

// 03:c045: the letters of a line, from the row's first column (round the
// row's 32 columns)
void Ending::writeLine(int row, uint32_t from)
{
    uint32_t place = uint32_t(row) * 0x40;
    for (uint8_t c = console_.rom().byte(from); c != 0; c = console_.rom().byte(++from)) {
        // (letters below 0x20 are not in the ending's lines)
        console_.setRamWord(kTextMap + place, uint16_t(0x2200 | c));
        place = (place & ~0x3fu) + ((place + 2) & 0x3f);
    }
}

void Ending::writeLine(int row, const std::vector<uint8_t>& letters)
{
    uint32_t place = uint32_t(row) * 0x40;
    for (const uint8_t c : letters) {
        console_.setRamWord(kTextMap + place, uint16_t(0x2200 | c));
        place = (place & ~0x3fu) + ((place + 2) & 0x3f);
    }
}

void Ending::translateText()
{
    lines_.clear();
    const std::vector<std::u32string> text = console_.translation.lines("ending.text", kPageWidth);
    if (text.empty() || console_.rom().japan())
        return;
    // The ROM's lines: how many in all (the text's and the blank ones
    // that take it off the screen)
    const uint32_t from = console_.rom().place(kLines);
    size_t romLines = 0;
    for (uint32_t at = from; console_.rom().byte(at) != 0; ++romLines)
        while (console_.rom().byte(at++) != 0) {}
    for (const std::u32string& line : text) {
        lines_.push_back(line);
        lines_.push_back(U"");
    }
    while (lines_.size() < romLines)
        lines_.push_back(U"");
}

// 03:ad6d: the steps ($0c5f; bit 7, a wait of 0xc0 frames, $0c60 the
// frames): the first picture shown; melted into the second; the third's
// tiles and map sent where the first's were, a part a frame; the second
// melted into it
void Ending::pictureFade()
{
    const int step = at(0x0c5f);
    const int count = word(0x0c60) + 1;
    if (step & 0x80) {
        setWord(0x0c60, uint16_t(count));
        if (count >= 0xc0) {
            setWord(0x0c60, 0);
            at(0x0c5f) = uint8_t((step + 1) & 0x7f);
        }
        return;
    }
    switch (step) {
    case 0:
        at(0x0c5f) |= 0x80;
        setWord(0x0c60, 0);
        return;
    case 1:
    case 2:
    case 4:
    case 5:
        if (count < 0x81) {
            setWord(0x0c60, uint16_t(count));
            const int level = step <= 2 ? ((0x80 - count) & 0xff) >> 2 : (count & 0xff) >> 2;
            pictureLevels(step == 1 || step == 5 ? level + 0x20 : level);
        } else if (step == 2) {
            setWord(0x0c60, uint16_t(count));
            at(0x0c5f) |= 0x80;
        } else {
            setWord(0x0c60, 0);
            ++at(0x0c5f);
        }
        return;
    case 3: {
        const int part = at(0x0c60)++;
        if (part < 0x10) {
            // 03:ae72: 0x400 bytes of the tiles
            console_.copyToVram(0x7e2800 + uint32_t(part) * 0x400, uint16_t(part * 0x200), 0x400);
        } else if (part == 0x10) {
            console_.copyToVram(0x7e2000, 0x5800, 0x800);   // 03:aea0: the map
        } else if (part == 0xff) {
            ++at(0x0c5f);
            at(0x0c60) = 0;
        }
        return;
    }
    default:
        return;
    }
}

// 03:aec5: the first picture's palette (4) at `level`/64 of its colours,
// the second's (5) at the rest
void Ending::pictureLevels(int level)
{
    console_.paletteRowScaled(4, 0x10, level);
    console_.paletteRowScaled(5, 0x10, 0x40 - level);
}

// --- 03:af64: the journey -------------------------------------------------

void Ending::journey()
{
    for (const Clip& clip : kClips) {
        // 03:b00d: the level ($0579, its moves' place cleared) played by
        // itself until its moves end (01:ed23), then 30 frames
        add([this, clip] {
            for (uint32_t k = 0; k < 0x100; ++k)
                at(uint16_t(0x0a75 + k)) = 0;
            at(0x0579) = uint8_t(clip.level - 1);
            playLevel_(clip.level - 1);
        }, 1);
        add([] {}, 0x1e);
        const bool last = &clip == &kClips[std::size(kClips) - 1];
        closeIn(Shape(clip.shape), clip.x, clip.y, !last);
    }
    // 03:afdc: to black slowly (a step every 6 frames), the song faded out
    add([this] {
        console_.fadeOut(6);
        console_.setBrightness(0);
    }, 4 * 0x10);
    add([this] { console_.sound.fadeSong(); }, 2 * 0x10);   // 00:f8df
}

void Ending::closeIn(Shape shape, int x, int y, bool fade)
{
    // 03:b3c2: the window the whole line; a frame; then the HDMA (03:b357)
    add([this] {
        table_.fill(0xff00);
        sendTable(false);
    }, 1);
    add([this] { windowOn(); });
    // Smaller by (size + 31) / 32 each step, from 0xe0 while 0x40 or more.
    // A step takes the console more than a frame when the shape is big
    // (Mesen): the circle 2 frames from 0x8b up, else 1; the polygons 2,
    // and 3 for some of the first
    for (int size = 0xe0; size >= 0x40; size -= (size + 0x1f) >> 5) {
        int frames = 2;
        if (shape == Shape::Circle)
            frames = size >= 0x8b ? 2 : 1;
        else if ((shape == Shape::Square && (size == 0xe0 || size == 0xd9)) ||
                 (shape == Shape::Hexagon && (size == 0xe0 || size == 0xb7)))
            frames = 3;
        add([this, shape, size, x, y] { drawShape(shape, size, x, y); }, frames);
    }
    // The polygons once more at 0x40 (not the circle), then two seconds
    if (shape != Shape::Circle)
        add([this, shape, x, y] { drawShape(shape, 0x40, x, y); });
    add([] {}, 2 * 0x3c);
    if (fade)
        add([this] { console_.fadeOut(2); }, 2 * 0x10);   // 03:a2f4
}

void Ending::windowOn()
{
    // 03:b3b5: the layers' windows by lines: BG1-BG3 both windows (the
    // sides and the shape) above, only the shape on the last 16 lines
    console_.hdmaLines(console_.rom().place({0x03b3b5, 0x03b52a}), console_.lineWindowSelects);
    console_.lineWindow2 = window2_;
    // (window 1 still the level's: 00:cf3c's)
    console_.ppu.setLineWindows(&console_.lineWindow1, &console_.lineWindow2, &console_.lineWindowSelects);
    console_.ppu.writeRegister(0x2125, 0xff);   // the sprites and the colour too
}

void Ending::drawShape(Shape shape, int size, int x, int y)
{
    if (shape == Shape::Circle) {
        fillCircle(size, x, y);     // 02:c67a
        sendTable(true);            // 03:b073
        return;
    }
    const int left = x - size, right = x + size, top = y - size, bottom = y + size;
    auto point = [](int px, int py) { return std::array<int16_t, 2>{int16_t(px), int16_t(py)}; };
    int angle = 0;
    if (shape == Shape::Square) {
        // 03:b0f9: the square, turned by its size
        points_ = {point(left, top), point(left, bottom), point(right, bottom), point(right, top)};
        angle = size;
    } else if (shape == Shape::Kite) {
        // 03:b1b9: two corners a quarter further out; turned 0x20 - size
        const int q = size >> 2;
        points_ = {point(left - q, top - q), point(left, bottom), point(right + q, bottom + q), point(right, top)};
        angle = 0x20 - size;
    } else {
        // 03:b296: six corners, the top and bottom half further out;
        // turned by -size
        const int q = size >> 1;
        const int middle = int16_t(left + right) >> 1;
        points_ = {point(middle, top - q), point(left, top), point(left, bottom),
                   point(middle, bottom + q), point(right, bottom), point(right, top)};
        angle = -size;
    }
    turnPoints(angle & 0xff, x, y);
    fillPolygon();
    sendTable(false);   // 03:b343
}

void Ending::turnPoints(int angle, int x, int y)
{
    // 00:97f1: the sine from a quarter's table (256 = 1); 00:97ed the cosine
    auto sine = [this](int a) {
        a &= 0xff;
        int k = (a & 0x40) ? (a ^ 0x3f) & 0x3f : a & 0x3f;
        const int v = console_.rom().word(kSine + uint32_t(k) * 2);
        return int16_t((a & 0x80) ? -v : v);
    };
    const int16_t s = sine(angle), c = sine(angle + 0x40);
    for (size_t i = points_.size(); i-- > 0;) {
        const int16_t dx = int16_t(points_[i][0] - x), dy = int16_t(points_[i][1] - y);
        // The products' middle words (8 bits of fraction dropped)
        const int32_t nx = multiply(dx, c) - multiply(dy, s);
        const int32_t ny = multiply(dx, s) + multiply(dy, c);
        points_[i][0] = int16_t(int16_t(uint32_t(nx) >> 8) + x);
        points_[i][1] = int16_t(int16_t(uint32_t(ny) >> 8) + y);
    }
}

void Ending::fillPolygon()
{
    table_.fill(0x00ff);   // 03:c2fa: every line empty (left ff, right 0)
    const int n = int(points_.size());
    if (n < 3)
        return;
    // 03:c309: the top point (the last of the highest), the bottom's line
    int top = 0, topY = points_[0][1], bottomY = points_[0][1];
    for (int i = 0; i < n; ++i)
        if (points_[size_t(i)][1] <= topY) {
            topY = points_[size_t(i)][1];
            top = i;
        }
    for (int i = 0; i < n; ++i)
        bottomY = std::max(bottomY, int(points_[size_t(i)][1]));
    polygonSide(top, bottomY, true);
    polygonSide(top, bottomY, false);
}

void Ending::polygonSide(int from, int bottom, bool left)
{
    const int n = int(points_.size());
    int at = from;
    for (;;) {
        // 03:c36a: from this point, x with 16 bits of fraction
        int32_t x = int32_t(points_[size_t(at)][0]) * 65536;
        int16_t y = points_[size_t(at)][1];
        const int next = left ? (at + 1) % n : (at == 0 ? n - 1 : at - 1);
        // 03:c46d: not when both ends are above the screen, or level
        const int16_t nextY = points_[size_t(next)][1];
        const bool skip = (nextY < 0 && y < 0) || nextY == y;
        if (!skip) {
            int count = uint16_t(nextY - y);
            // 03:c4b4: the step across a line, its size divided (00:9459,
            // 00:9548), the sign put back
            const int dx = int16_t(points_[size_t(next)][0] - points_[size_t(at)][0]);
            const uint32_t size = uint32_t(std::abs(dx));
            const uint32_t whole = size / uint32_t(count), rest = size % uint32_t(count);
            const uint32_t fraction = ((rest << 16) / uint32_t(count)) & 0xffff;
            int32_t step = int32_t((whole << 16) | fraction);
            if (dx < 0)
                step = -step;
            for (; count > 0; --count) {
                if (y >= 0) {
                    if (y >= kScreenLines)
                        return;
                    const int16_t px = int16_t(x >> 16);
                    const int end = px < 0 ? 0 : (px >= 0x100 ? 0xff : px);
                    uint16_t& line = table_[size_t(y)];
                    line = left ? uint16_t((line & 0xff00) | end) : uint16_t((line & 0x00ff) | (end << 8));
                }
                x += step;
                ++y;
            }
        }
        if (y == bottom)
            return;
        at = next;
    }
}

void Ending::fillCircle(int radius, int cx, int cy)
{
    table_.fill(0);
    if (radius == 0)
        return;
    // 02:c6aa: the circle by eighths, each line's half width
    auto line = [&](int at, int half) {
        if (uint16_t(at) >= kScreenLines)
            return;
        const int l = cx - half, r = cx + half;
        const int left = l < 0 ? 0 : (l >= 0x100 ? 0xff : l);
        const int right = r < 0 ? 0 : (r >= 0x100 ? 0xff : r);
        table_[size_t(at)] = uint16_t(left | (right << 8));
    };
    int x = 0, y = radius, last = -1;
    uint16_t error = uint16_t(radius);
    while (y >= x) {
        line(cy - x, y);
        line(cy + x, y);
        if (y != last) {
            last = y;
            line(cy - y, x);
            line(cy + y, x);
        }
        ++x;
        const uint16_t take = uint16_t(2 * x - 1);
        const bool borrow = take > error;
        error = uint16_t(error - take);
        if (error == 0 || borrow) {
            --y;
            error = uint16_t(error + 2 * y);
        }
    }
}

void Ending::sendTable(bool emptyWhereEqual)
{
    window2_ = table_;
    if (emptyWhereEqual)
        for (uint16_t& line : window2_)
            if ((line & 0xff) == (line >> 8))
                line = 0x00ff;
    console_.lineWindow2 = window2_;
}

// --- 03:b3d5: the names over the sunset -----------------------------------

void Ending::credits()
{
    add([this] {
        console_.screenOff();          // 00:b60b
        // 03:b766: BG3's map blank (tile 0 in front)
        for (uint32_t k = 0; k < 0x800; k += 2)
            console_.setRamWord(kTextMap + k, 0x2000);
        console_.clearVideo();         // 00:9b4e
        console_.screenPreset(1);      // 00:9b40
    }, kNamesSetUpFrames[0]);
    // 02:d131: the pictures' last 4 rows empty; the sunset behind (BG2: map
    // 5c00, tiles 2000), its light in front (BG1: map 5800, tiles 0)
    add([this] {
        loadPicture(console_, 0x0d);   // 00:b519
        for (uint32_t k = 0; k < 0x100; k += 2)
            console_.setRamWord(0x7e2700 + k, 0x0380);
        console_.copyListed(0x02d1d2);
        console_.copyListed(0x02d1db);
    }, kNamesSetUpFrames[1]);
    add([this] {
        loadPicture(console_, 0x0e);
        for (uint32_t k = 0; k < 0x100; k += 2)
            console_.setRamWord(0x7e2700 + k, 0x0380);
        for (uint32_t k = 0; k < 0x800; k += 2)
            console_.setRamWord(0x7e2000 + k, uint16_t(console_.ramWord(0x7e2000 + k) | 0x2000));
        console_.copyListed(0x02d1e4);
        console_.copyListed(0x02d1ed);
    }, kNamesSetUpFrames[2]);
    add([this] {
        loadBackGraphics(console_, 0x4a);   // 00:aa35: the big letters
        // Ours: a black edge around the letters (not the logos, tiles
        // 0x180-0x1ff); our letters in the small ones' codes no name uses
        // (tiles 0x101-0x11f, and blank tiles among the logos' that none
        // of them shows: 0x190, 0x1f0-0x1f5, 0x1f8-0x1ff)
        console_.ppu.addOutlined(kNamesFont, 0x180);
        std::vector<uint8_t> free;
        for (int c = 0x01; c < 0x20; ++c)
            free.push_back(uint8_t(c));
        free.push_back(0x90);
        for (int c = 0xf0; c <= 0xff; ++c)
            if (c != 0xf6 && c != 0xf7)
                free.push_back(uint8_t(c));
        console_.translation.fontLoaded(console_.ppu, uint16_t(kNamesFont + 0x100 * 8), free);
        translateNames();
    }, kNamesSetUpFrames[3]);
    add([this] {
        // 03:a8fa: the pictures' rows and the elephant's
        console_.paletteRow(4, 0x11);
        console_.paletteRow(8, 0x11);
        console_.paletteRow(0, 0x12);
        at(0x0b8a) = at(0x0b8b) = at(0x0c5c) = at(0x0b8e) = 0;
        setWord(0x0b8f, 0);
        setWord(0x0b8c, 0);
    }, kNamesSetUpFrames[4]);
    add([this] {
        console_.fadeIn();               // 03:a2d3
        creditsDraw();                   // 03:b663
        // BG2, BG3 and the sprites on the main screen, BG1 below, added to BG2
        console_.ppu.writeRegister(0x212c, 0x16);
        console_.ppu.writeRegister(0x212d, 0x01);
        console_.ppu.writeRegister(0x2130, 0x02);
        console_.ppu.writeRegister(0x2131, 0x02);
        setWave(kWaveStart);             // 03:b71a
        console_.screenOn();             // 00:b60f
        console_.sound.playSong(console_.rom().song(0x14));   // 00:f993
    }, kNamesSetUpFrames[5]);
    add([this] { creditsPass(); });
}

// 03:b461: the new presses forgotten (00:a92d); 6 steps of a frame each; a
// frame; while names are left, again; after them, again until a button
// (00:a990, $0280), then to black, the song faded out (00:f8df), 32 frames
void Ending::creditsPass()
{
    pressed_ = false;
    addFirst([this] { creditsStep(0); });
    addFirst([] {}, 1);
}

void Ending::creditsStep(int k)
{
    creditsScroll();
    creditsDraw();
    // (03:a286: a frame; the console takes one more each step: Mesen, a
    // pass of 03:b461 every 13 frames from the first to the last)
    const int frames = kNamesStepFrames;
    if (k < 5) {
        addFirst([this, k] { creditsStep(k + 1); });
    } else {
        addFirst([this] {
            if (!(at(0x0b8e) & 0x80) || !pressed_) {
                creditsPass();
                return;
            }
            addFirst([this] { console_.sound.fadeSong(); }, 2 * 0x10);   // 00:f8df, 03:aa65
            addFirst([this] { console_.fadeOut(2); }, 2 * 0x10);          // 03:a2f4
        });
    }
    addFirst([] {}, frames);
}

void Ending::creditsScroll()
{
    // The elephant's next frame every 6 steps
    if (++at(0x0b8b) >= 6) {
        at(0x0b8a) = uint8_t(at(0x0b8a) + 1 < 8 ? at(0x0b8a) + 1 : 0);
        at(0x0b8b) = 0;
    }
    if (at(0x0b8e) != 0)
        return;
    // The names a point up; every 8, the row coming in below the screen:
    // the next line written there (not while a big line's rows go by), the
    // row 3 below blanked (03:b644)
    setWord(0x0b8c, uint16_t(word(0x0b8c) + 1));
    if (word(0x0b8c) & 7)
        return;
    setWord(0x0b91, uint16_t(((word(0x0b8c) + 0xe8) << 3) & 0x07c0));
    if (at(0x0c5c))
        --at(0x0c5c);
    if (at(0x0c5c) == 0)
        creditsLine();
    const uint32_t blank = (word(0x0b91) + 0xc0u) & 0x07c0;
    for (uint32_t k = 0; k < 0x40; k += 2)
        console_.setRamWord(kTextMap + blank + k, 0x2000);
}

void Ending::creditsLine()
{
    at(0x0c5c) = 1;
    int rows = 1;
    uint32_t place = word(0x0b91);
    uint32_t from = word(0x0b8f);
    for (;;) {
        int c = nameByte(from++);
        if (c == 0) {
            // The names' end: the scroll stops ($0b8e ff), the text stays there
            at(0x0b8e) = 0xff;
            --from;
            break;
        }
        if (c == 0x20) {
            place += 2;
            continue;
        }
        if (c == 0x10) {
            // Ours: a letter of ours, in the code after it
            c = nameByte(from++);
            console_.setRamWord(kTextMap + place, uint16_t(0x2100 + c));
            place += 2;
            continue;
        }
        if (c < 0x12) {
            if (c == 0x01) {
                rows = 1;
            } else if (c == 0x02 || c == 0x03) {
                rows = c;
                at(0x0c5c) = uint8_t(c);
            } else if (c == 0x0d) {
                break;
            }
            continue;
        }
        if (rows == 1) {
            console_.setRamWord(kTextMap + place, uint16_t(0x2100 + c));   // 03:b57a
            place += 2;
        } else {
            bigLetter(c, rows, place);
        }
    }
    setWord(0x0b8f, uint16_t(from));
}

uint8_t Ending::nameByte(uint32_t at) const
{
    if (!names_.empty())
        return at < names_.size() ? names_[at] : 0;
    return console_.rom().byte(console_.rom().place(kNames) + at);
}

void Ending::translateNames()
{
    names_.clear();
    if (!console_.translation.active() || console_.rom().japan())
        return;
    // The ROM's text, line by line
    std::vector<std::vector<uint8_t>> lines(1);
    for (uint32_t at = console_.rom().place(kNames);; ++at) {
        const uint8_t c = console_.rom().byte(at);
        if (c == 0)
            break;
        lines.back().push_back(c);
        if (c == 0x0d)
            lines.emplace_back();
    }
    // The headings (small letters) and the line before the company's
    // name (big letters), by their English
    static const struct {
        const char* english;
        const char* key;
    } kHeadings[] = {
        {"Producer", "ending.producer"},       {"Director", "ending.director"},
        {"Programming", "ending.programming"}, {"Art and Animations", "ending.art"},
        {"Music", "ending.music"},             {"Thanks to ....", "ending.thanks"},
        {"and all staffs of", "ending.staff"}, {"Marketing", "ending.marketing"},
        {"Exective Producer", "ending.executive"}, {"Original Game", "ending.original"},
    };
    bool changed = false;
    const std::string* theEnd = console_.translation.find("ending.theEnd");
    for (std::vector<uint8_t>& line : lines) {
        // "THE END" (its drawing, codes 0x84, 0x1e and 0x1f): the
        // translation's word in the big letters if they have it (ASCII), else
        // in the small ones; in the middle
        if (theEnd && std::find(line.begin(), line.end(), uint8_t(0x84)) != line.end()) {
            const bool big = std::all_of(theEnd->begin(), theEnd->end(), [](char c) {
                return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' ';
            });
            std::vector<uint8_t> letters;
            int width = 0;
            if (big) {
                for (const char c : *theEnd) {
                    letters.push_back(uint8_t(c));
                    width += c == ' ' ? 1 : console_.rom().byte(console_.rom().place(kBigWidths) + uint8_t(c));
                }
            } else {
                for (const uint8_t c : console_.translation.encode(console_.ppu, *theEnd)) {
                    if (c < 0x20)
                        letters.push_back(0x10);
                    letters.push_back(c);
                    ++width;
                }
            }
            std::vector<uint8_t> made = {uint8_t(big ? 0x02 : 0x01)};
            made.insert(made.end(), size_t(std::max(0, (32 - width) / 2)), uint8_t(' '));
            made.insert(made.end(), letters.begin(), letters.end());
            made.push_back(0x0d);
            line = made;
            changed = true;
            continue;
        }
        std::string letters;
        std::vector<uint8_t> after;   // the big letters' logo after the words (and the line's end)
        for (size_t k = 1; k < line.size(); ++k) {
            if (line[k] >= 0x80 || line[k] == 0x0d) {
                after.assign(line.begin() + long(k), line.end());
                break;
            }
            letters += char(line[k]);
        }
        letters.erase(0, letters.find_first_not_of(' '));
        letters.erase(letters.find_last_not_of(' ') + 1);
        for (const auto& heading : kHeadings) {
            const std::string* translated = console_.translation.find(heading.key);
            if (letters != heading.english || !translated)
                continue;
            // In the small letters, in the middle of the 32 columns; a logo
            // after the words keeps its own line, in its big letters
            const std::vector<uint8_t> codes = console_.translation.encode(console_.ppu, *translated);
            std::vector<uint8_t> made = {0x01};
            made.insert(made.end(), size_t(std::max(0, (32 - int(codes.size())) / 2)), uint8_t(' '));
            for (const uint8_t c : codes) {
                if (c < 0x20)
                    made.push_back(0x10);
                made.push_back(c);
            }
            made.push_back(0x0d);
            if (after.size() > 1) {
                made.push_back(line[0]);
                made.insert(made.end(), size_t(std::max(0, (32 - int(after.size()) * 4) / 2)), uint8_t(' '));
                made.insert(made.end(), after.begin(), after.end());
            }
            line = made;
            changed = true;
        }
    }
    if (!changed)
        return;
    for (const std::vector<uint8_t>& line : lines)
        names_.insert(names_.end(), line.begin(), line.end());
}

void Ending::bigLetter(int c, int rows, uint32_t& place)
{
    int tile = 0x2000 + console_.rom().byte(console_.rom().place(kBigTiles) + uint32_t(c));
    if (c >= 0x80 && (rows == 3 || c != 0x81))
        tile += 0x100;
    for (int width = console_.rom().byte(console_.rom().place(kBigWidths) + uint32_t(c)); width > 0; --width) {
        // A column of the letter, its tiles 16 apart, down its rows
        uint32_t at = place;
        for (int r = 0; r < rows; ++r) {
            console_.setRamWord(kTextMap + at, uint16_t(tile));
            if (r + 1 < rows) {
                tile += 0x10;
                at = (at + 0x40) & 0x07ff;
            }
        }
        tile -= rows == 3 ? 0x1f : 0x0f;
        place += 2;
    }
}

void Ending::creditsDraw()
{
    // 03:b6a8: the elephant (in front of everything, sprite palette 0)
    sprites_.startFrame();   // 01:c7d8
    const int frame = at(0x0b8a);
    const int x = console_.rom().byte(console_.rom().place(kElephantX) + uint32_t(frame)) + 0x64;
    const int y = 0xa3 - console_.rom().byte(console_.rom().place(kElephantY) + uint32_t(frame));
    sprites_.draw(kElephantFrame + (frame & 7), x, y, 0, 3, 0);
    sprites_.endFrame();     // 01:c5ee
    // BG3 4 points left and at the names' height
    setWord(0x0231, 0xfffc);
    setWord(0x0233, word(0x0b8c));
    // Every third step the names move; when they have, every 8 points the
    // row written goes to video memory (03:b6ec)
    int step = at(0x0b8e);
    if (!(step & 0x80)) {
        if (step == 0) {
            if ((word(0x0b8c) & 7) == 0)
                console_.copyToVram(kTextMap + word(0x0b91), uint16_t(0x7c00 + (word(0x0b91) >> 1)), 0x40);
            step = 3;
        }
        at(0x0b8e) = uint8_t(step - 1);
    }
    setWave(kWave + ((console_.ramWord(0x7e0002) >> 1) & 0x1e));   // 03:b74e
    console_.requestScreen(0);
}

void Ending::setWave(uint32_t table)
{
    // (two HDMA entries of 112 lines, the same table each)
    for (size_t line = 0; line < wave_.size(); ++line)
        wave_[line] = console_.rom().word(table + uint32_t(line % 112) * 2);
    console_.ppu.setLineScroll(0, &wave_);
}

} // namespace pop1snes
