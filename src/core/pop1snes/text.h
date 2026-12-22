#pragma once

// The story's text, as the ROM writes it: its letters (resource 0) as
// tiles of BG3, a map of letters at 7e:e000, and the letters' colours (the
// palette's first 16), faded from black to white and back.

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/pop1snes/console.h"

namespace pop1snes {

// 00:9b6c (00:9f6b): the letters (resource 0, 1 bit a point) as tiles
// 0x200-0x2ff of BG3 (colour 3): at video memory 3000 for screen preset 4,
// 5000 for the others
void loadFont(Console& console, int preset);

// The font copied as the resource keeps it (both planes), at 0x5000, as the
// menu leaves it for the levels: the boxes' letters on dark blue
void loadBoxFont(Console& console);

// 03:c23e (or 03:9c4b): the letters' map blank (tile 0x200, in front)
void clearText(Console& console);

// Before a page: the same, but the Japanese ROM's (03:c49f) blanks it with
// its own font's first tile (tile 0)
void clearPage(Console& console);

// 03:c045 as 03:80c2 calls it: a page of the ROM (its first byte: its
// lines; then its text, \r a new row, 0 the end), centred in the 28 rows.
// The Japanese ROM's (03:c277): from column 2, each letter 2 bytes looked
// up in 03:c33c and drawn as 2x2 tiles of its font's map (7e:f800), its
// lines two rows each
void writePage(Console& console, uint32_t page);

// Ours: the page in the translation (`key`: its text cut in lines of
// kPageWidth letters, from the second column, two rows apart, centred as
// the ROM's); without it, the ROM's page
constexpr size_t kPageWidth = 30;
void writePage(Console& console, uint32_t page, const std::string& key);

// The Japanese ROM only: its font (picture 15) over the letters, after the
// usual font. 03:c0b9: the picture's first two planes (2 bits a point) as
// tiles; 03:c1d3 for screen preset 4 (tiles at 2000, map 5800) or 03:c182
// for the others (4000, 7c00): the map's last rows blank, in front, kept
// at 7e:f800 for the letters, and the tiles and the blank page sent
void loadJapaneseFont(Console& console, int preset);

// 03:c277 (the Japanese ROM): the letters from `from` (2 bytes each, codes
// below 0x20 one byte: 0x0d two rows down, 0 the end) into the letters'
// map, each 2x2 tiles, from `row` and `column`; returns where its 0 is
uint32_t writeJapaneseText(Console& console, uint32_t from, int row, int column);

// 03:c276: the letters' map to video memory, where the screen preset
// keeps BG3's map (5800 for preset 4, 7c00 for the others)
void sendText(Console& console, int preset);

// 03:aa9b: the letters' 16 colours (03:ab4e) to $0b99
void loadTextColours(Console& console);

// 03:aa78: $0b99's colours, `darker` less in red, green and blue (0 the
// colours, 0x20 black), to the palette's copy and the palette's first 16
void textColours(Console& console, int darker);

} // namespace pop1snes
