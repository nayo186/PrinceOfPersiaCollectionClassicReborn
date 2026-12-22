#pragma once

// The FM Towns version's compressed pictures (the screens and scenes:
// TITLE.DAT, OPEN1.DAT, RHLOGO.DAT...), drawn as SUBPROG.COM's function 0xC
// does (2810:24a9; see docs/POP1_FMTOWNS.md, "Las imagenes").

#include <cstdint>
#include <vector>

#include "core/pop1towns/screen.h"

namespace pop1towns {

// Draws the picture into the page from the byte `at` of its memory (80
// bytes a row: row * 80 + column). False if its bytes end too soon or hold
// a command the game never uses (what was drawn stays).
bool drawPicture(const std::vector<uint8_t>& data, Page& page, int at);

} // namespace pop1towns
