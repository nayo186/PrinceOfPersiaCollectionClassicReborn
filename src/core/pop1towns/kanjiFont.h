#pragma once

// The 16 x 16 Japanese letters of the FM Towns version. The game takes them
// from the machine's font ROM (ports 0xFF94-0xFF97, SUBPROG.COM 2810:48e3),
// which is not the game's: we use our own (townsFont.inc, from the free
// Shinonome font, only the characters the game's texts use). For
// development, the ROM itself can be read instead (to compare); nothing of
// it is in the code.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace pop1towns {

class KanjiFont {
public:
    // For development: the machine's ROM (FMT_FNT.ROM, 256 KB) read from
    // that file, used in place of our letters. False if it cannot be read.
    bool loadRom(const std::string& path);

    // The 16 rows of a Shift-JIS character (its first byte in the high
    // byte), each a word with the leftmost pixel in its highest bit: all
    // blank if there is no such character
    std::array<uint16_t, 16> glyph(uint16_t shiftJis) const;

private:
    std::vector<uint8_t> rom_;
};

} // namespace pop1towns
