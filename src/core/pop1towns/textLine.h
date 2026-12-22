#pragma once

// A line of the FM Towns version's Japanese texts as SUBPROG.COM draws it
// in its work memory before putting it on the screen (2810:4326 and the
// outline of 2810:435a or 2810:43e7): 20 rows of 64 bytes (512 pixels),
// the letters bold from the second row, and apart their black outline.
// The story in the crystal ball and the words over the princess's room
// use it.

#include <cstdint>
#include <vector>

#include "core/pop1towns/kanjiFont.h"

namespace pop1towns {

constexpr int kTextLineRows = 20;
constexpr int kTextLineBytes = 0x40;                              // a row of the line
constexpr int kTextLineSize = kTextLineRows * kTextLineBytes;     // 0x500

// Draws the next line of the text at `text` in SUBPROG.COM (Shift-JIS
// words): up to 32 characters, to a CR LF (passed over) or the text's end
// (a word 0, left). The line goes to `line` of `work` (64 KB, addresses
// wrapping), its outline to `outline`. Returns where the text goes on.
uint16_t drawTextLine(std::vector<uint8_t>& work, size_t line, size_t outline, const std::vector<uint8_t>& subprogram,
                      uint16_t text, const KanjiFont& font);

} // namespace pop1towns
