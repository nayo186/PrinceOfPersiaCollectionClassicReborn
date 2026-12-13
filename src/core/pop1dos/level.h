#pragma once

// A level of LEVELS.DAT: 24 rooms of 3 rows of 10 tiles, how the rooms link,
// where the prince starts and the guards. Layout in docs/FORMATOS.md
// (PRINCE.EXE keeps it at DS:5174).

#include <array>
#include <cstdint>
#include <string>

#include "core/pop1dos/datFile.h"

namespace pop1dos {

// Tile types (fg & 0x1F), with the names SDLPoP gives them
enum Tile : uint8_t {
    kEmpty = 0, kFloor = 1, kSpike = 2, kPillar = 3, kGate = 4, kStuck = 5, kCloser = 6,
    kDoortopWithFloor = 7, kBigpillarBottom = 8, kBigpillarTop = 9, kPotion = 10, kLoose = 11,
    kDoortop = 12, kMirror = 13, kDebris = 14, kOpener = 15, kLeveldoorLeft = 16,
    kPillarBottom = 17, kChomper = 18, kTorch = 19, kWall = 20, kSkeleton = 21, kSword = 22,
    kBalconyLeft = 23, kBalconyRight = 24, kLatticePillar = 25, kLatticeDown = 26,
    kLatticeSmall = 27, kLatticeLeft = 28, kLatticeRight = 29, kTorchWithDebris = 30,
};

struct Level {
    static constexpr int kRooms = 24;
    std::array<uint8_t, kRooms * 30> fg{};          // tile type (low 5 bits) of each tile
    std::array<uint8_t, kRooms * 30> bg{};          // modifier of each tile
    std::array<uint8_t, 256> doorlinks1{};
    std::array<uint8_t, 256> doorlinks2{};
    std::array<std::array<uint8_t, 4>, kRooms> roomlinks{};    // left, right, up, down (0 = none)
    uint8_t usedRooms = 0;
    uint8_t startRoom = 0;
    uint8_t startPos = 0;
    int8_t startDir = 0;
    // The guard of each room (DS:59bb on): tile (30 or more: none),
    // direction, x, sequence (DS offset: low and high byte; high 0: none,
    // he starts standing), skill and colour
    std::array<uint8_t, kRooms> guardsTile{};
    std::array<uint8_t, kRooms> guardsDir{};
    std::array<uint8_t, kRooms> guardsX{};
    std::array<uint8_t, kRooms> guardsSeqLo{};
    std::array<uint8_t, kRooms> guardsSkill{};
    std::array<uint8_t, kRooms> guardsSeqHi{};
    std::array<uint8_t, kRooms> guardsColor{};
};

// Reads level `number` (0-15) of LEVELS.DAT, as load_level (1000:1027) does,
// then prepares its modifiers as alter_mods_allrm (1000:ba03) does for VGA.
// Returns false if it cannot be read; `error` says why.
bool loadLevel(const DatFile& levels, int number, Level& level, std::string& error);

} // namespace pop1dos
