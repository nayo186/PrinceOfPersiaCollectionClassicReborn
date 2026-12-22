#pragma once

// The FM Towns version's other compression, that of the files the game
// keeps in memory: the characters (CHTAB*.DAT), the traps, the plates, the
// levels (LEV*.MAP, LEV*.CHR). SUBPROG.COM's function 8 (2810:2d10) unpacks
// them; see docs/POP1_FMTOWNS.md, "Los muñecos".

#include <cstdint>
#include <vector>

namespace pop1towns {

// The bytes of a packed file, unpacked as the game does. False if a
// command is one the game never uses (what was unpacked stays in `out`).
bool unpackFile(const std::vector<uint8_t>& packed, std::vector<uint8_t>& out);

} // namespace pop1towns
