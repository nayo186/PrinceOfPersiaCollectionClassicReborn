#pragma once

// Not the original's: the letters the translations need that the ROM's
// fonts have not (the accented ones, ñ, ¿ ¡, ç, ß, « », the Cyrillic ones).
// Each is made when a text needs it, in a code the font does not use: the
// font's own letter (read from video memory, so in that font's style and
// colours) with its mark drawn over it (util::splitLetter: a row over the
// small letters; over the capitals, in the tile above, see
// util::SnesPpu::setMarkAbove, so that they keep their size), or a drawing of
// ours in the ROM's style (7 points wide, 2 points a stroke). The ROM's
// letters are never copied into the program: they are read from the
// player's ROM, already in video memory.

#include <cstdint>
#include <string>
#include <vector>

#include "util/snesPpu.h"

namespace pop1snes {

class Letters {
public:
    // The font now in video memory: code 0's tile at `vramWord` (2 bits a
    // point, 8 words a tile) and the codes it leaves free for ours. The
    // letters made before are drawn again there (the texts written already
    // keep their codes)
    void fontLoaded(util::SnesPpu& ppu, uint16_t vramWord, const std::vector<uint8_t>& freeCodes);

    // The font's code of a letter: ASCII as it is; ours in a free code,
    // drawn now; one there is no way to write, '?'
    uint8_t code(util::SnesPpu& ppu, char32_t letter);

    // Whether the letter is one the font has (ASCII), so it takes no free code
    static bool fontHas(char32_t letter) { return letter >= 0x20 && letter < 0x7f; }

private:
    void draw(util::SnesPpu& ppu, uint8_t code, char32_t letter) const;
    uint16_t tileWord(uint8_t code) const { return uint16_t(font_ + code * 8); }

    uint16_t font_ = 0;
    std::vector<uint8_t> free_;     // the codes for ours
    std::vector<char32_t> held_;    // the letter in each (0: none yet)
    size_t next_ = 0;               // the next one to take (the oldest, when all are taken)
};

} // namespace pop1snes
