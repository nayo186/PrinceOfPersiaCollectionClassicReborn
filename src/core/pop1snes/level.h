#pragma once

// A level of the game, loaded as 00:b677 loads it: its map unpacked into
// work RAM (7f:e440 and on), its three sets of graphics (the background's
// 2-colour-bit tiles and blocks, the front's blocks, the pieces the rooms'
// middle layer is built from) and its palette. See docs/POP1_SNES.md,
// "El juego".

#include "core/pop1snes/console.h"

namespace pop1snes {

// The level's data in work RAM (bank 7f), each a table of the level
namespace levelData {
constexpr uint32_t kBack = 0x7fe440;       // the background's block of each place (24 rooms x 30)
constexpr uint32_t kTiles = 0x7fe710;      // the kind of each place
constexpr uint32_t kModifiers = 0x7fe9e0;  // the modifier of each place
constexpr uint32_t kFrontOf = 0x7fecb0;    // kind -> the front's block
constexpr uint32_t kPieceOf = 0x7fedb0;    // kind -> the middle layer's piece
constexpr uint32_t kObjectOf = 0x7feeb0;   // kind -> its object (7f:e170)
constexpr uint32_t kObjects = 0x7fe170;    // the object of each place
constexpr uint32_t kKindClass = 0x7fefb0;  // kind -> its physical kind (bits 0-1)
constexpr uint32_t kLinks = 0x7ff0b0;      // 4 neighbours a room: left, right, up, down
}

// The work RAM where the graphics go
namespace levelGraphics {
constexpr uint32_t kBackBlocks = 0x7e8000;   // 256 blocks of 3x8 map words (BG3)
constexpr uint32_t kFrontBlocks = 0x7eb000;  // 256 blocks of 3x8 map words (BG1)
constexpr uint32_t kPieces = 0x7e2000;       // 256 pieces of 6x8 tile numbers (BG2)
constexpr uint32_t kPieceTiles = 0x7f0000;   // 256 tiles of 64 bytes: picture, extra, mask
}

// 00:b677: level n (from 0: $024c) loaded, with the screen off and the
// play's screen settings (preset 0)
void loadLevel(Console& console, int level);

// 00:aa9d: resource `n`'s background blocks (7e:8000) and their tiles of 4
// colours (video memory 0x4000): a level's back, or the ending's big letters
void loadBackGraphics(Console& console, int n);

} // namespace pop1snes
