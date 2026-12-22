#include "core/pop1snes/letters.h"

#include <array>
#include <cstring>

#include "util/translation.h"

namespace pop1snes {

namespace {

using Tile = std::array<uint8_t, 64>;   // a colour number (0-3) a point, row by row

// Our drawings, in the ROM's font's measures: capitals on rows 0-6, small
// letters on rows 2-6 (tall ones from row 0, the tails on row 7), 7 points
// wide, strokes 2 points wide
struct Drawing {
    char32_t letter;
    const char* rows[8];
};
const Drawing kDrawings[] = {
    // Cyrillic capitals with no Latin twin
    {U'\u0411', {"#######", "##.....", "##.....", "######.", "##...##", "##...##", "######.", "......."}},  // Б
    {U'\u0413', {"#######", "##.....", "##.....", "##.....", "##.....", "##.....", "##.....", "......."}},  // Г
    {U'\u0414', {"..####.", ".##.##.", ".##.##.", ".##.##.", ".##.##.", "#######", "##...##", "......."}},  // Д
    {U'\u0416', {"##.#.##", "##.#.##", ".#####.", "..###..", ".#####.", "##.#.##", "##.#.##", "......."}},  // Ж
    {U'\u0417', {".#####.", "##...##", ".....##", "..####.", ".....##", "##...##", ".#####.", "......."}},  // З
    {U'\u0418', {"##...##", "##..###", "##.####", "#######", "####.##", "###..##", "##...##", "......."}},  // И
    {U'\u041B', {"..#####", ".##..##", ".##..##", ".##..##", ".##..##", ".##..##", "##...##", "......."}},  // Л
    {U'\u041F', {"#######", "##...##", "##...##", "##...##", "##...##", "##...##", "##...##", "......."}},  // П
    {U'\u0423', {"##...##", "##...##", "##...##", ".######", ".....##", "##...##", ".#####.", "......."}},  // У
    {U'\u0424', {"..###..", ".#####.", "##.#.##", "##.#.##", "##.#.##", ".#####.", "..###..", "......."}},  // Ф
    {U'\u0426', {"##..##.", "##..##.", "##..##.", "##..##.", "##..##.", "##..##.", "#######", ".....##"}},  // Ц
    {U'\u0427', {"##...##", "##...##", "##...##", ".######", ".....##", ".....##", ".....##", "......."}},  // Ч
    {U'\u0428', {"##.#.##", "##.#.##", "##.#.##", "##.#.##", "##.#.##", "##.#.##", "#######", "......."}},  // Ш
    {U'\u0429', {"##.#.##", "##.#.##", "##.#.##", "##.#.##", "##.#.##", "##.#.##", "#######", "......#"}},  // Щ
    {U'\u042A', {"###....", ".##....", ".##....", ".#####.", ".##..##", ".##..##", ".#####.", "......."}},  // Ъ
    {U'\u042B', {"##...##", "##...##", "##...##", "####.##", "##.#.##", "##.#.##", "####.##", "......."}},  // Ы
    {U'\u042C', {"##.....", "##.....", "##.....", "######.", "##...##", "##...##", "######.", "......."}},  // Ь
    {U'\u042D', {".#####.", "##...##", ".....##", "..#####", ".....##", "##...##", ".#####.", "......."}},  // Э
    {U'\u042E', {"#..###.", "#.##.##", "#.##.##", "####.##", "#.##.##", "#.##.##", "#..###.", "......."}},  // Ю
    {U'\u042F', {".######", "##...##", "##...##", ".######", "..##.##", ".##..##", "##...##", "......."}},  // Я
    // Cyrillic small letters with no Latin twin
    {U'\u0431', {"..####.", ".##....", "######.", "##...##", "##...##", "##...##", ".#####.", "......."}},  // б
    {U'\u0432', {".......", ".......", "######.", "##...##", "######.", "##...##", "######.", "......."}},  // в
    {U'\u0433', {".......", ".......", "#######", "##.....", "##.....", "##.....", "##.....", "......."}},  // г
    {U'\u0434', {".......", ".......", "..####.", ".##.##.", ".##.##.", ".##.##.", "#######", "##...##"}},  // д
    {U'\u0436', {".......", ".......", "##.#.##", ".#####.", "..###..", ".#####.", "##.#.##", "......."}},  // ж
    {U'\u0437', {".......", ".......", ".#####.", ".....##", "..####.", ".....##", ".#####.", "......."}},  // з
    {U'\u0438', {".......", ".......", "##...##", "##..###", "##.####", "####.##", "###..##", "......."}},  // и
    {U'\u043A', {".......", ".......", "##..##.", "##.##..", "####...", "##.##..", "##..##.", "......."}},  // к
    {U'\u043B', {".......", ".......", "..#####", ".##..##", ".##..##", ".##..##", "##...##", "......."}},  // л
    {U'\u043C', {".......", ".......", "##...##", "###.###", "##.#.##", "##.#.##", "##...##", "......."}},  // м
    {U'\u043D', {".......", ".......", "##...##", "##...##", "#######", "##...##", "##...##", "......."}},  // н
    {U'\u043F', {".......", ".......", "#######", "##...##", "##...##", "##...##", "##...##", "......."}},  // п
    {U'\u0442', {".......", ".......", "#######", "...##..", "...##..", "...##..", "...##..", "......."}},  // т
    {U'\u0444', {".......", "...#...", ".#####.", "##.#.##", "##.#.##", "##.#.##", ".#####.", "...#..."}},  // ф
    {U'\u0446', {".......", ".......", "##..##.", "##..##.", "##..##.", "##..##.", "#######", ".....##"}},  // ц
    {U'\u0447', {".......", ".......", "##...##", "##...##", ".######", ".....##", ".....##", "......."}},  // ч
    {U'\u0448', {".......", ".......", "##.#.##", "##.#.##", "##.#.##", "##.#.##", "#######", "......."}},  // ш
    {U'\u0449', {".......", ".......", "##.#.##", "##.#.##", "##.#.##", "##.#.##", "#######", "......#"}},  // щ
    {U'\u044A', {".......", ".......", "###....", ".##....", ".#####.", ".##..##", ".#####.", "......."}},  // ъ
    {U'\u044B', {".......", ".......", "##...##", "##...##", "####.##", "##.#.##", "####.##", "......."}},  // ы
    {U'\u044C', {".......", ".......", "##.....", "##.....", "######.", "##...##", "######.", "......."}},  // ь
    {U'\u044D', {".......", ".......", ".#####.", ".....##", "..#####", ".....##", ".#####.", "......."}},  // э
    {U'\u044E', {".......", ".......", "#..###.", "#.##.##", "####.##", "#.##.##", "#..###.", "......."}},  // ю
    {U'\u044F', {".......", ".......", ".######", "##...##", ".######", ".##..##", "##...##", "......."}},  // я
    // German and French
    {U'\u00DF', {".####..", "##..##.", "##..##.", "##.##..", "##..##.", "##...##", "##.###.", "......."}},  // ß
    {U'\u00AB', {".......", ".......", "...#..#", "..#..#.", ".#..#..", "..#..#.", "...#..#", "......."}},  // «
    {U'\u00BB', {".......", ".......", "#..#...", ".#..#..", "..#..#.", ".#..#..", "#..#...", "......."}},  // »
};

// A mark: one row of points (over a small letter, its row 0; over a
// capital, in the tile above it; the cedilla, row 7)
const char* markRow(util::Mark mark)
{
    switch (mark) {
    case util::Mark::Acute: return "....##.";
    case util::Mark::Grave: return ".##....";
    case util::Mark::Circumflex: return "..###..";
    case util::Mark::Tilde: return ".#####.";
    case util::Mark::Diaeresis: return ".##.##.";
    case util::Mark::Breve: return ".#...#.";
    case util::Mark::Cedilla: return "...##..";
    default: return ".......";
    }
}

const Drawing* drawingOf(char32_t letter)
{
    for (const Drawing& d : kDrawings)
        if (d.letter == letter)
            return &d;
    return nullptr;
}

Tile readTile(const util::SnesPpu& ppu, uint16_t font, uint8_t code)
{
    Tile tile{};
    const size_t base = (size_t(font) * 2 + size_t(code) * 16) & 0xffff;
    for (int y = 0; y < 8; ++y) {
        const uint8_t low = ppu.vram[(base + size_t(y) * 2) & 0xffff];
        const uint8_t high = ppu.vram[(base + size_t(y) * 2 + 1) & 0xffff];
        for (int x = 0; x < 8; ++x)
            tile[size_t(y * 8 + x)] = uint8_t(((low >> (7 - x)) & 1) | (((high >> (7 - x)) & 1) << 1));
    }
    return tile;
}

void writeTile(util::SnesPpu& ppu, uint16_t font, uint8_t code, const Tile& tile)
{
    const size_t base = (size_t(font) * 2 + size_t(code) * 16) & 0xffff;
    for (int y = 0; y < 8; ++y) {
        uint8_t low = 0, high = 0;
        for (int x = 0; x < 8; ++x) {
            const uint8_t c = tile[size_t(y * 8 + x)];
            low = uint8_t(low | ((c & 1) << (7 - x)));
            high = uint8_t(high | (((c >> 1) & 1) << (7 - x)));
        }
        ppu.vram[(base + size_t(y) * 2) & 0xffff] = low;
        ppu.vram[(base + size_t(y) * 2 + 1) & 0xffff] = high;
    }
}

bool isCapital(char32_t c)
{
    return util::lowerCase(c) != c;
}

} // namespace

void Letters::fontLoaded(util::SnesPpu& ppu, uint16_t vramWord, const std::vector<uint8_t>& freeCodes)
{
    // The marks of the font before (its codes may be other tiles now)
    for (const uint8_t c : free_)
        ppu.clearMarkAbove(tileWord(c));
    font_ = vramWord;
    if (freeCodes != free_) {
        free_ = freeCodes;
        held_.assign(free_.size(), 0);
        next_ = 0;
        return;
    }
    for (size_t k = 0; k < free_.size(); ++k)
        if (held_[k])
            draw(ppu, free_[k], held_[k]);
}

uint8_t Letters::code(util::SnesPpu& ppu, char32_t letter)
{
    // Quotes and dashes as the font's own
    switch (letter) {
    case U'\u2018': case U'\u2019': letter = U'\''; break;
    case U'\u201C': case U'\u201D': letter = U'"'; break;
    case U'\u2013': case U'\u2014': letter = U'-'; break;
    case U'\u00A0': letter = U' '; break;
    default: break;
    }
    if (fontHas(letter))
        return uint8_t(letter);
    if (const char32_t twin = util::latinTwin(letter))
        return uint8_t(twin);
    const util::Letter split = util::splitLetter(letter);
    if ((split.mark == util::Mark::None && !drawingOf(letter)) || free_.empty())
        return '?';
    for (size_t k = 0; k < held_.size(); ++k)
        if (held_[k] == letter)
            return free_[k];
    // The next free code (when all are taken, the one taken longest ago)
    const size_t k = next_;
    next_ = (next_ + 1) % free_.size();
    held_[k] = letter;
    draw(ppu, free_[k], letter);
    return free_[k];
}

void Letters::draw(util::SnesPpu& ppu, uint8_t code, char32_t letter) const
{
    ppu.clearMarkAbove(tileWord(code));
    // The font's background: the space's points
    const Tile blank = readTile(ppu, font_, ' ');
    // Each row's colour: the one most used by the font's letters on that row
    std::array<uint8_t, 8> ink{};
    for (int y = 0; y < 8; ++y) {
        int count[4] = {};
        for (const char c : {'H', 'N', 'h', 'n', 'p', 'q'}) {
            const Tile t = readTile(ppu, font_, uint8_t(c));
            for (int x = 0; x < 8; ++x)
                if (t[size_t(y * 8 + x)] != blank[size_t(y * 8 + x)])
                    ++count[t[size_t(y * 8 + x)]];
        }
        int best = 3;
        for (int c = 0; c < 4; ++c)
            if (count[c] > count[best])
                best = c;
        ink[size_t(y)] = uint8_t(best);
    }
    auto drawn = [&](const char* const* rows) {
        Tile t = blank;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 7; ++x)
                if (rows[y][x] == '#')
                    t[size_t(y * 8 + x)] = ink[size_t(y)];
        return t;
    };
    // A letter's tile: the font's (or its Cyrillic twin's), or our drawing
    auto baseTile = [&](char32_t c) {
        if (fontHas(c))
            return readTile(ppu, font_, uint8_t(c));
        if (const char32_t twin = util::latinTwin(c))
            return readTile(ppu, font_, uint8_t(twin));
        if (const Drawing* d = drawingOf(c))
            return drawn(d->rows);
        return blank;
    };

    Tile tile;
    if (const Drawing* d = drawingOf(letter)) {
        tile = drawn(d->rows);
    } else {
        const util::Letter split = util::splitLetter(letter);
        const Tile base = baseTile(split.base);
        auto row = [&](const Tile& from, int fromRow, Tile& to, int toRow) {
            std::memcpy(&to[size_t(toRow * 8)], &from[size_t(fromRow * 8)], 8);
        };
        auto mark = [&](int y) {
            const char* m = markRow(split.mark);
            for (int x = 0; x < 8; ++x)
                tile[size_t(y * 8 + x)] = blank[size_t(y * 8 + x)];
            for (int x = 0; x < 7; ++x)
                if (m[x] == '#')
                    tile[size_t(y * 8 + x)] = ink[size_t(y)];
        };
        if (split.mark == util::Mark::UpsideDown) {
            // ¿ ¡: the font's ? ! upside down
            tile = blank;
            for (int y = 0; y < 8; ++y)
                row(base, 7 - y, tile, y);
        } else if (split.mark == util::Mark::Cedilla) {
            tile = base;
            mark(7);
        } else if (isCapital(split.base)) {
            // The capital as it is, at its full size; its mark in the tile
            // above (there is no room over it in its own)
            tile = base;
            const char* m = markRow(split.mark);
            uint8_t points = 0;
            for (int x = 0; x < 7; ++x)
                if (m[x] == '#')
                    points = uint8_t(points | (0x80 >> x));
            ppu.setMarkAbove(tileWord(code), points, ink[6], blank[size_t(7 * 8 + 3)]);
            writeTile(ppu, font_, code, tile);
            return;
        } else {
            // The small letter as it is, its first two rows the mark and a gap
            tile = base;
            mark(0);
            row(blank, 1, tile, 1);
        }
    }
    writeTile(ppu, font_, code, tile);
}

} // namespace pop1snes
