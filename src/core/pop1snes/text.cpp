#include "core/pop1snes/text.h"

#include "core/pop1snes/picture.h"

#include <algorithm>
#include <vector>

namespace pop1snes {

namespace {
constexpr uint32_t kTextMap = 0x7ee000;
constexpr RomPlace kTextColours{0x03ab4e, 0x03acda};
constexpr uint32_t kColoursRam = 0x7e0b99;
constexpr uint32_t kPaletteCopy = 0x7e0e6d;
constexpr uint32_t kJapaneseLetters = 0x03c33c;   // the Japanese ROM's letters (2 bytes each, 0 ends)
constexpr uint32_t kJapaneseMap = 0x7ef800;       // its font's map, kept for the letters
constexpr int kJapaneseFontPicture = 15;

// Ours: the codes of the ROM's font (resource 0) our letters take: c0-ff
// are blank, 80-af the words drawn as tiles ("MINUTES LEFT"...) that a
// translation writes with letters instead
std::vector<uint8_t> freeCodes()
{
    std::vector<uint8_t> codes;
    for (int c = 0xc0; c < 0x100; ++c)
        codes.push_back(uint8_t(c));
    for (int c = 0x80; c < 0xb0; ++c)
        codes.push_back(uint8_t(c));
    return codes;
}
} // namespace

void loadFont(Console& console, int preset)
{
    // Both planes the same: colour 3 where a point is set
    const uint32_t font = console.rom().resource(0);
    const uint32_t at = preset == 4 ? 0x3000 : 0x5000;
    for (uint32_t k = 0; k < 0x800; ++k) {
        const uint8_t bits = uint8_t(console.rom().byte(font + 2 * k) & console.rom().byte(font + 2 * k + 1));
        console.ppu.vram[(at * 2 + 2 * k) & 0xffff] = bits;
        console.ppu.vram[(at * 2 + 2 * k + 1) & 0xffff] = bits;
    }
    console.translation.fontLoaded(console.ppu, uint16_t(at), freeCodes());
    console.ppu.addOutlined(uint16_t(at), 0x100);   // ours: a black edge over the scenes
}

void loadBoxFont(Console& console)
{
    // The resource as it is: plane 1 full, so the letters' background is
    // colour 2 (the boxes' dark blue)
    const uint32_t font = console.rom().resource(0);
    for (uint32_t k = 0; k < 0x1000; ++k)
        console.ppu.vram[(0x5000 * 2 + k) & 0xffff] = console.rom().byte(font + k);
    console.translation.fontLoaded(console.ppu, 0x5000, freeCodes());
}

void clearText(Console& console)
{
    for (uint32_t k = 0; k < 0x800; k += 2)
        console.setRamWord(kTextMap + k, 0x2200);
}

void clearPage(Console& console)
{
    const uint16_t blank = console.rom().japan() ? 0x2000 : 0x2200;
    for (uint32_t k = 0; k < 0x800; k += 2)
        console.setRamWord(kTextMap + k, blank);
}

namespace {
// 03:c313: where a letter's 2x2 tiles start in the font's map (0 if the
// letter is not in the list)
uint32_t japaneseLetter(const Rom& rom, uint16_t code)
{
    for (uint32_t k = 0;; ++k) {
        const uint16_t listed = rom.word(kJapaneseLetters + k * 2);
        if (listed == 0)
            return 0;
        if (listed == code)
            return (k % 16) * 4 + (k / 16) * 0x80;
    }
}

void writeJapanesePage(Console& console, uint32_t page)
{
    // 03:869c: the lines doubled before centring; from column 2
    const int row = uint8_t(uint8_t(~uint8_t(console.rom().byte(page) << 1)) + 0x1c) >> 1;
    writeJapaneseText(console, page + 1, row, 2);
}
} // namespace

uint32_t writeJapaneseText(Console& console, uint32_t from, int row, int column)
{
    const Rom& rom = console.rom();
    const uint32_t first = uint32_t(column) * 2;
    uint32_t at = uint32_t(row) * 0x40 + first;
    for (uint32_t p = from;;) {
        const uint16_t code = rom.word(p);
        const uint8_t c = uint8_t(code);
        if (c == 0)
            return p;
        if (c < 0x20) {
            ++p;
            if (c == '\r')
                at = (at & ~0x3fu) + 0x80 + first;   // two rows down
            continue;
        }
        p += 2;
        const uint32_t from = kJapaneseMap + japaneseLetter(rom, code);
        for (uint32_t y : {0u, 0x40u})
            for (uint32_t x : {0u, 2u})
                console.setRamWord(kTextMap + ((at + y + x) & 0x7ff), console.ramWord(from + y + x));
        at = (at & ~0x3fu) + ((at + 4) & 0x3f);
    }
}

namespace {
// 03:c045: a page's bytes (its rows first, then its letters) centred in
// the 28 rows
void writePageBytes(Console& console, const std::vector<uint8_t>& page)
{
    if (page.empty())
        return;
    const int row = uint8_t(uint8_t(~page[0]) + 0x1c) >> 1;
    uint32_t at = uint32_t(row) * 0x40;
    for (size_t p = 1; p < page.size(); ++p) {
        const uint8_t c = page[p];
        if (c == 0)
            break;
        if (c == '\r') {
            // The next row, from the first column
            at = (at & ~0x3fu) + 0x40;
        } else if (c >= 0x20) {
            // Tile 0x200 + the letter, in front; the row wraps
            console.setRamWord(kTextMap + at, uint16_t(0x2200 | c));
            at = (at & ~0x3fu) + ((at + 2) & 0x3f);
        }
    }
}
} // namespace

void writePage(Console& console, uint32_t page)
{
    const Rom& rom = console.rom();
    if (rom.japan()) {
        writeJapanesePage(console, page);
        return;
    }
    std::vector<uint8_t> bytes{rom.byte(page)};
    for (uint32_t p = page + 1;; ++p) {
        bytes.push_back(rom.byte(p));
        if (bytes.back() == 0)
            break;
    }
    writePageBytes(console, bytes);
}

void writePage(Console& console, uint32_t page, const std::string& key)
{
    // Ours: the translation's lines, as wide as the ROM's (30 letters from
    // the second column), two rows apart
    const std::vector<std::u32string> lines = console.translation.lines(key, kPageWidth);
    if (lines.empty() || console.rom().japan()) {
        writePage(console, page);
        return;
    }
    std::vector<uint8_t> bytes{uint8_t(lines.size() * 2 - 1)};
    for (const std::u32string& line : lines) {
        bytes.push_back(' ');
        for (const uint8_t c : console.translation.encode(console.ppu, line))
            bytes.push_back(c);
        bytes.push_back('\r');
        bytes.push_back('\r');
    }
    bytes.push_back(0);
    writePageBytes(console, bytes);
}

void loadJapaneseFont(Console& console, int preset)
{
    // 00:b519: the picture unpacked (map at 7e:2000, tiles at 7e:2800)
    loadPicture(console, kJapaneseFontPicture);
    // 03:c0b9: 0x380 tiles of 32 bytes to 16 (their first two planes)
    for (uint32_t t = 0; t < 0x380; ++t)
        for (uint32_t k = 0; k < 16; ++k)
            *console.ram(0x7e2800 + t * 16 + k) = *console.ram(0x7e2800 + t * 32 + k);
    // 03:c262, c24b, c48a: the map's last 4 rows blank, in front, kept
    for (uint32_t k = 0; k < 0x100; k += 2)
        console.setRamWord(0x7e2700 + k, 0);
    for (uint32_t k = 0; k < 0x800; k += 2)
        console.setRamWord(0x7e2000 + k, uint16_t(console.ramWord(0x7e2000 + k) | 0x2000));
    for (uint32_t k = 0; k < 0x800; ++k)
        *console.ram(kJapaneseMap + k) = *console.ram(0x7e2000 + k);
    // 03:c239/c242 (preset 4) or 03:c1c7/c1cd: the page and the tiles
    const bool garden = preset == 4;
    console.copyToVram(kTextMap, garden ? 0x5800 : 0x7c00, 0x800);
    console.copyToVram(0x7e2800, garden ? 0x2000 : 0x4000, 0x3000);
    console.ppu.addOutlined(garden ? 0x2000 : 0x4000, 0x300);   // ours: a black edge
}

void sendText(Console& console, int preset)
{
    // 03:c27d: preset 4 keeps it at 5800, the others at 7c00
    console.copyToVram(kTextMap, preset == 4 ? 0x5800 : 0x7c00, 0x800);
}

void loadTextColours(Console& console)
{
    for (uint32_t k = 0; k < 0x20; ++k)
        *console.ram(kColoursRam + k) = console.rom().byte(console.rom().place(kTextColours) + k);
}

void textColours(Console& console, int darker)
{
    // 03:a914: each part less `darker`, not below 0; 03:aaee: to colours 0-15
    for (int c = 0; c < 16; ++c) {
        const uint16_t colour = console.ramWord(kColoursRam + uint32_t(c) * 2);
        uint16_t result = 0;
        for (int shift = 0; shift < 15; shift += 5) {
            const int part = (colour >> shift) & 0x1f;
            result = uint16_t(result | (std::max(part - darker, 0) << shift));
        }
        console.setPaletteCopy(c, result);
    }
    console.copyToCgram(kPaletteCopy, 0, 0x20);
}

} // namespace pop1snes
