#pragma once

// A room of the level on the screen, drawn as 00:b63c draws it: the room
// and the edges of its neighbours in a window of 16x5 places (7f:e030),
// the background's map (BG3, 7e:e000), the front's (BG1, 7e:f000) and the
// middle layer's (BG2, 7e:e800), whose tiles are built for each place from
// its piece drawn over what the piece on its left lets fall on it. See
// docs/POP1_SNES.md, "El juego".

#include "core/pop1snes/console.h"

namespace pop1snes {

// The window of places (00:bb13): 16 columns by 5 rows; row 0 is the room
// above's bottom row, rows 1-3 the room, row 4 the room below's top row;
// columns 0-2 and 13-15 the neighbours' edges
namespace roomWindow {
constexpr uint32_t kRooms = 0x7fe020;      // the room, left, right, up, down, up-left, down-left, up-right, down-right
constexpr uint32_t kTiles = 0x7fe030;      // the kind of each place (0xff: none)
constexpr uint32_t kModifiers = 0x7fe080;  // its modifier
constexpr uint32_t kPieces = 0x7fe0d0;     // its piece of the middle layer
constexpr uint32_t kObjects = 0x7fe120;    // its object
}

// 00:ba51: room r and its neighbours, with those that touch its corners,
// into $024f-$0257 and 7f:e020-e028 (where its places are in the window)
void findRoomNeighbours(Console& console, int room);

// 00:b874, 00:b885, 00:bc8e, 00:b940: room r (0-23) of the loaded level
// into the maps and the middle layer's tiles, all sent to video memory
void drawRoom(Console& console, int room);

// 00:bce2 / 00:bd41: the middle layer's tiles of place `place` (0-29 the
// room's, 30-39 the row above's) built again, with the objects and the
// falling floors on it now, and sent to video memory
void redrawPlace(Console& console, int place);

} // namespace pop1snes
