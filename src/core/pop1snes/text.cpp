#include "core/pop1snes/text.h"

#include <algorithm>

namespace pop1snes {

namespace {
constexpr uint32_t kTextMap = 0x7ee000;
constexpr uint32_t kTextColours = 0x03ab4e;
constexpr uint32_t kColoursRam = 0x7e0b99;
constexpr uint32_t kPaletteCopy = 0x7e0e6d;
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
}

void loadBoxFont(Console& console)
{
    // The resource as it is: plane 1 full, so the letters' background is
    // colour 2 (the boxes' dark blue)
    const uint32_t font = console.rom().resource(0);
    for (uint32_t k = 0; k < 0x1000; ++k)
        console.ppu.vram[(0x5000 * 2 + k) & 0xffff] = console.rom().byte(font + k);
}

void clearText(Console& console)
{
    for (uint32_t k = 0; k < 0x800; k += 2)
        console.setRamWord(kTextMap + k, 0x2200);
}

void writePage(Console& console, uint32_t page)
{
    const Rom& rom = console.rom();
    const int row = uint8_t(uint8_t(~rom.byte(page)) + 0x1c) >> 1;
    uint32_t at = uint32_t(row) * 0x40;
    for (uint32_t p = page + 1;; ++p) {
        const uint8_t c = rom.byte(p);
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

void sendText(Console& console, int preset)
{
    // 03:c27d: preset 4 keeps it at 5800, the others at 7c00
    console.copyToVram(kTextMap, preset == 4 ? 0x5800 : 0x7c00, 0x800);
}

void loadTextColours(Console& console)
{
    for (uint32_t k = 0; k < 0x20; ++k)
        *console.ram(kColoursRam + k) = console.rom().byte(kTextColours + k);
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
