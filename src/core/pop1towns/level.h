#pragma once

// A level of the FM Towns game as MAIN.COM loads it: its tiles (LEV??.CHR,
// with their masks turned over), its map (LEV??.MAP) and its picture tables
// (the kid's, the flames', the traps', the plates' and its guard's), each
// file unpacked (core/pop1towns/unpack); and the room shown made as tiles
// (1000:93b0). See docs/POP1_FMTOWNS.md, "El juego".

#include <string>

#include "core/pop1towns/gameCd.h"
#include "core/pop1towns/playRam.h"

namespace pop1towns {

// The picture tables that do not change (1000:8ea9): the kid's CHTAB1, 2, 3
// and 5 as tables 0-3 and FIRE.DAT (the only one not packed) as 4; and
// FONT.DAT (1000:8e85, the letters of the texts over the room) at 0xf800.
// False, with a reason, if a file is missing or bad.
bool loadCommonTables(const GameCd& cd, PlayRam& ram, std::string& error);

// Level `level`'s tiles and map (1000:92cf) and its tables (1000:8f05,
// 1000:8f6b): TRAP.DAT as 5, its PLATE?.DAT as 6, its guard (if any) as 7
bool loadLevel(const GameCd& cd, PlayRam& ram, int level, std::string& error);

// The room `ram::kRoom` as tiles (1000:93b0): its neighbours, the tiles
// behind and in front (with the bottom row of the room above) and the kinds
// of the tiles around it
void makeRoom(PlayRam& ram);

// The tile at ram::kLookRoom, kLookColumn, kLookRow (1000:4d64), which may
// be outside the room (they are moved into the neighbour, 1000:4dad): its
// kind's flags (low byte) and its modifier (high byte); its place in the
// map goes to ram::kLookIndex. Outside the level: 2.
uint16_t tileAt(PlayRam& ram);

} // namespace pop1towns
