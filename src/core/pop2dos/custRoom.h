#pragma once

// A room drawn with its own pictures (a CUST resource of the area's .DAT,
// number (room + 159) * 25; 14b3:02be, 14b3:0398): the rooftops', the
// desert's, the final level's and some of the caverns'. Each picture has
// its place on the screen and the layer it is drawn in; the room's tiles
// say in their modifier (bits 14-15) in which layer they are drawn
// themselves, if at all.

#include <cstdint>
#include <vector>

#include "core/pop2dos/canvas.h"
#include "core/pop2dos/datFile.h"

namespace pop2dos {

struct CustPicture {
    int picture = -1;     // SHAP first + this (−1: none)
    int y = 0, x = 0;     // its top left corner
    uint8_t layer = 0;    // 0, 5 or 11 behind, 1 or 2 in front
    uint8_t op = 0;       // 0 all its pixels, 10 not those of 0
    Rect rect;            // the part shown, from the corner (empty: all);
                          // on the screen once the room is drawn (room.cpp)
    uint8_t kind = 0;     // 0 still; others moved by the game (not yet)
};

struct CustRoom {
    int id = 0;           // which (header byte 1; 0x1f begins its rows otherwise)
    int first = 0;        // its pictures' first SHAP (header word 2)
    std::vector<CustPicture> pictures;   // 25 bytes each, from byte 0x1c
};

// Room `room`'s pictures from `area`. False if the file has none.
bool loadCustRoom(const DatFile& area, int room, CustRoom& cust);

} // namespace pop2dos
