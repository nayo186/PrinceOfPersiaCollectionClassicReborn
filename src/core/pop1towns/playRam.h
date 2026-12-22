#pragma once

// The FM Towns game's memory as MAIN.COM keeps it: its own segment (the
// program at 0x100, its tables and its variables, at the same addresses),
// and the segments it loads apart (the level's tiles and map, the recorded
// keys, the picture tables, the mask of what stands in front). The play's
// code works on these bytes as the original does, so that a state can be
// compared byte for byte with the machine's memory in an emulator. See
// docs/POP1_FMTOWNS.md, "El juego".

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/pop1towns/sprites.h"

namespace pop1towns {

// Addresses in MAIN.COM's segment (the original's names are not known: ours)
namespace ram {
// The level and the room
constexpr uint16_t kLevel = 0xcd90;         // byte: the level (0 the demo's)
constexpr uint16_t kRoom = 0xcd91;          // byte: the room shown, from 0
constexpr uint16_t kRoomLeft = 0xcd92;      // bytes: its neighbours (0xff none):
constexpr uint16_t kRoomRight = 0xcd93;     //   left, right, above, below
constexpr uint16_t kRoomAbove = 0xcd94;
constexpr uint16_t kRoomBelow = 0xcd95;
constexpr uint16_t kShownPage = 0xcda2;     // byte: the page on the screen
constexpr uint16_t kWritePage = 0xcda3;     // byte: the page drawn
// The picture tables: their numbers (a table's segment is at 0xcc1c + 2n)
constexpr uint16_t kKidTables = 0xccfa;     // word: the first of the kid's 4
constexpr uint16_t kFlameTable = 0xccfc;    // word: FIRE.DAT
constexpr uint16_t kTrapTable = 0xcd00;     // word: TRAP.DAT
constexpr uint16_t kPlateTable = 0xcd02;    // word: PLATE?.DAT
constexpr uint16_t kGuardTable = 0xcd04;    // word: the level's guard
constexpr uint16_t kSceneTable = 0xcd06;    // word: the princess's scenes
// The characters: 0x40 bytes each
constexpr uint16_t kKid = 0xe6c6;
constexpr uint16_t kGuard = 0xe706;
// The objects (falling floors, plates, gates, spikes...): 14 bytes each
constexpr uint16_t kObjectCount = 0xe7da;   // word
constexpr uint16_t kObjects = 0xe7dc;
constexpr int kObjectSize = 0xe;
// The torches' flames: a count and 2 bytes each (place, frame)
constexpr uint16_t kFlameCount = 0xefdc;    // word
constexpr uint16_t kFlames = 0xefde;
// The room as tiles of 16 x 16 (40 x 25, the top row from the room above)
constexpr uint16_t kBackTiles = 0xddce;     // the tile behind
constexpr uint16_t kFrontTiles = 0xe1ce;    // the tile in front (0: none)
constexpr int kGridColumns = 0x28;
constexpr int kGridRows = 0x19;
// The tiles' kinds around the room (16 x 5: 3 columns of the rooms to the
// sides, the bottom row of the one above and the top one of the one below)
constexpr uint16_t kTileKinds = 0xe5ce;
constexpr uint16_t kTileMods = 0xe61e;
constexpr uint16_t kTileFront = 0xe66e;     // what stands in front of the picture drawn
// The list of what is drawn (1000:56a1)
constexpr uint16_t kDrawCount = 0xcdb2;     // word
constexpr uint16_t kDrawFirst = 0xcdb4;     // word: the first entry
constexpr uint16_t kDrawEnd = 0xcdb6;       // word: where the next one goes
constexpr uint16_t kDrawList = 0xcdb8;
// The entry being made (1000:5bda): its corners, place and kind
constexpr uint16_t kLeft = 0xd5b8;
constexpr uint16_t kRight = 0xd5ba;
constexpr uint16_t kTop = 0xd5bc;
constexpr uint16_t kBottom = 0xd5be;
constexpr uint16_t kPlaceX = 0xd5c0;
constexpr uint16_t kPlaceY = 0xd5c2;
constexpr uint16_t kSize = 0xd5c4;          // word: width in bytes, height in rows
constexpr uint16_t kImage = 0xd5c6;
constexpr uint16_t kKind = 0xd5c8;
constexpr uint16_t kCut = 0xd5ca;
constexpr uint16_t kTable = 0xd5cc;
// A tile looked up (1000:4d64): room, column, row, and the map's index
constexpr uint16_t kLookRoom = 0xf046;
constexpr uint16_t kLookColumn = 0xf048;
constexpr uint16_t kLookRow = 0xf04a;
constexpr uint16_t kLookIndex = 0xf03e;
// Others
constexpr uint16_t kFlameTick = 0xf274;     // byte: the flames change this frame
constexpr uint16_t kRandom = 0xf279;        // word: the seed of 1000:4e28
constexpr uint16_t kKidFlash = 0xf220;      // byte: the kid's flash when hurt
constexpr uint16_t kHideKid = 0xf225;
constexpr uint16_t kUpsideDown = 0xf213;    // byte: the screen turned (not done)
} // namespace ram

// The level's map (segment 0xcc0c): its parts
namespace levelMap {
constexpr size_t kPieces = 0x000;     // 128 pieces of 4 x 4 tiles
constexpr size_t kBackPieces = 0x800; // a kind's two pieces behind (top, bottom)
constexpr size_t kFrontPieces = 0x900; // and in front
constexpr size_t kKinds = 0xa00;      // a kind's flags (word)
constexpr size_t kTiles = 0xb00;      // 24 rooms of 3 x 10
constexpr size_t kMods = 0xdd0;       // and a byte each
constexpr size_t kLinks = 0x12a0;     // 4 bytes a room: left, right, up, down (from 1)
constexpr size_t kStart = 0x1340;     // the kid's room (from 1), place, direction
constexpr size_t kSize = 0x1400;
} // namespace levelMap

class PlayRam {
public:
    // MAIN.COM's segment: the program at 0x100, the rest 0
    void loadProgram(const std::vector<uint8_t>& mainProgram);

    uint8_t b(uint16_t at) const { return seg[at]; }
    int8_t sb(uint16_t at) const { return int8_t(seg[at]); }
    uint16_t w(uint16_t at) const { return uint16_t(seg[at] | seg[uint16_t(at + 1)] << 8); }
    int16_t sw(uint16_t at) const { return int16_t(w(at)); }
    void setB(uint16_t at, uint8_t v) { seg[at] = v; }
    void setW(uint16_t at, uint16_t v)
    {
        seg[at] = uint8_t(v);
        seg[uint16_t(at + 1)] = uint8_t(v >> 8);
    }

    // A random byte (1000:4e28), from the seed at ram::kRandom
    uint8_t random();

    // The picture table `n` (as MAIN.COM numbers them), or null
    const SpriteTable* table(int n) const;
    // A picture's size: its width in bytes | its height << 8 (1000:6dd7);
    // 0 if there is none
    uint16_t pictureSize(int table, int image) const;
    // 1000:48e6: the 6 bytes of the character at `si`'s frame (+2) into
    // si+0x14; the frame
    int loadFrame(uint16_t si);
    // 1000:5b94: the picture table of the character at `si`'s frame
    int frameTable(uint16_t si) const;

    std::array<uint8_t, 0x10000> seg{};
    std::vector<uint8_t> tiles;      // 0xcc08: 256 tiles of 128 bytes (3 planes and a mask)
    std::vector<uint8_t> tileMasks;  // 0xcc0a: their masks turned over, 32 bytes each
    std::vector<uint8_t> map;        // 0xcc0c: the level's map (levelMap)
    std::vector<uint8_t> mapCopy;    // 0xcc0e: the map as the level started (1000:9270)
    std::vector<uint8_t> keys;       // 0xcc10: the recorded keys of the demo
    std::vector<uint8_t> frontMask;  // the stack's segment: what stands in front, a page's size
    std::array<SpriteTable, 16> tables;
    // Not the original's: the signs (1000:53c1) in another language, by
    // their text's address in MAIN.COM: capitals of ownFonts, '%' its number
    std::map<uint16_t, std::u32string> signs;
    std::u32string signText;   // the sign shown, translated (empty: the original's)
};

} // namespace pop1towns
