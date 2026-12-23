#pragma once

// A level of Prince of Persia 2 as the game keeps it in memory (1a63:02ee):
// the resource 1999 + n (kind "\0\0\0\0", 12,025 bytes) of PRINCE.DAT,
// copied to DS:2bb8. Its rooms (up to 32) have 3 rows of 10 tiles: a kind of
// tile (a byte) and its modifier (4 bytes); each room knows its neighbours
// (docs/FORMATOS.md, "Nivel").

#include <cstdint>
#include <vector>

#include "core/pop2dos/datFile.h"

namespace pop2dos {

// The game's areas (DS:43fd): each with its .DAT of pictures and its way of
// drawing the tiles
enum class Area : uint8_t {
    None = 0,
    Desert = 1,     // DESERT.DAT, level 2
    Temple = 2,     // TEMPLE.DAT, levels 10-13
    Caverns = 3,    // CAVERNS.DAT, levels 3-5
    Ruins = 4,      // RUINS.DAT, levels 6-9
    Rooftops = 5,   // ROOFTOPS.DAT, level 1
    Final = 6,      // FINAL.DAT, level 14
};

// A tile's modifier: two words (DS:2f78 + 4 a tile). Bits 14-15 of the
// first: drawn by a room's own picture (CUST) in that layer
struct Modifier {
    uint16_t low = 0;
    uint16_t high = 0;
};

struct Level {
    static constexpr int kSize = 12025;
    static constexpr int kTiles = 30;   // in a room: 3 rows of 10

    std::vector<uint8_t> bytes;   // as at DS:2bb8

    // How many rooms (DS:43f8)
    int roomCount() const { return bytes[0x43f8 - 0x2bb8]; }
    // Its area (DS:43fd)
    Area area() const { return Area(bytes[0x43fd - 0x2bb8]); }
    // Its number (DS:43ff)
    int number() const { return bytes[0x43ff - 0x2bb8]; }
    // Whether the level uses group `group` (0-7) of its area's other
    // pictures (DS:4400 + group * 2; 1a63:0122)
    bool usesPictures(int group) const { return (bytes[0x4400 - 0x2bb8 + group * 2] | bytes[0x4401 - 0x2bb8 + group * 2]) != 0; }
    // The room where the prince starts (DS:4418)
    int startRoom() const { return bytes[0x4418 - 0x2bb8]; }
    // The kind of the tile `index` (0-29, row by row) of the room (1-32;
    // DS:2b9a + room * 30)
    uint8_t tile(int room, int index) const { return bytes[size_t(room - 1) * kTiles + index]; }
    // Its modifier (DS:2f00 + room * 120)
    Modifier modifier(int room, int index) const;
    // The room's neighbour (0: none) on the left (0), right (1), up (2) or
    // down (3) (DS:4374 + room * 4)
    int link(int room, int side) const { return bytes[0x4374 - 0x2bb8 + room * 4 + side]; }
    // A byte of the level as the game keeps it, by its address (DS:2bb8 to
    // DS:2bb8 + kSize): the game changes tiles, modifiers and the buttons'
    // links while it is played
    uint8_t& at(int address) { return bytes[size_t(address - 0x2bb8)]; }
    uint8_t at(int address) const { return bytes[size_t(address - 0x2bb8)]; }
    // The kind of a tile, to change it
    uint8_t& tileAt(int room, int index) { return bytes[size_t(room - 1) * kTiles + index]; }
    // Changes the first word of a tile's modifier
    void setModifier(int room, int index, uint16_t low);
};

// Level `number` (1-14) from PRINCE.DAT. False if it lacks it or it is not
// one ("JEFF" at DS:43f9).
bool loadLevel(const DatFile& prince, int number, Level& level);

} // namespace pop2dos
