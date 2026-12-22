#pragma once

// The FM Towns game's own letters for the translations where the game
// writes with letters of its own (FONT.DAT's capitals and EFONT.DAT's), in
// their style and with what other languages need (accents, the Cyrillic
// letters): made by tools/fmtownsOwnFonts.py from free fonts.

#include <array>
#include <cstdint>

namespace pop1towns {

// The signs over the room: a 16-pixel cell, its rows from kSignAbove above
// the original letters' top (the leftmost pixel in the highest bit).
// False for a character there is not
constexpr int kSignRows = 20;
constexpr int kSignAbove = 4;
bool signGlyph(char32_t c, std::array<uint16_t, kSignRows>& rows);

// The end's headings: 24 rows of up to 24 pixels (the leftmost 0x800000)
// and how far the next letter goes; nullptr for a character there is not
struct HeadingGlyph {
    char32_t code;
    int advance;
    std::array<uint32_t, 24> rows;
};
const HeadingGlyph* headingGlyph(char32_t c);

} // namespace pop1towns
