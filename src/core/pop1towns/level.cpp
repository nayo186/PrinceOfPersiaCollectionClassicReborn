// A level of the FM Towns game (see level.h)

#include "core/pop1towns/level.h"

#include <cstdio>

#include "core/pop1towns/unpack.h"

namespace pop1towns {

namespace {
// MAIN.COM's tables (addresses in its segment)
constexpr uint16_t kTilesFileOf = 0x9311;  // a level's LEV??.CHR number
constexpr uint16_t kMapFileOf = 0x9321;    // its LEV??.MAP number
constexpr uint16_t kPlateFileOf = 0x8f5c;  // its PLATE?.DAT digit
constexpr uint16_t kGuardFileOf = 0x8f8b;  // a word each: its guard's file name, or 0
constexpr uint16_t kPlateDigit = 0x8f56;   // the PLATE?.DAT loaded last
constexpr uint16_t kNextTable = 0xcc9c;    // word: the next table's slot
constexpr int kTileCount = 0x100;
constexpr size_t kTileBytes = 0x80;        // 3 planes of 16 rows of 2 bytes, then the mask
constexpr size_t kTileMask = 0x60;
constexpr size_t kTileMaskBytes = 0x20;

// A file of the game disk, unpacked
bool readPacked(const GameCd& cd, const std::string& name, std::vector<uint8_t>& out, std::string& error)
{
    std::vector<uint8_t> packed;
    if (!cd.diskFile(name, packed) || !unpackFile(packed, out)) {
        error = "A file of the game cannot be read (" + name + ")";
        return false;
    }
    return true;
}

// A picture table into slot `slot`: unpacked (1000:8ff1) or, if not
// `packed`, as it is (1000:9076, FIRE.DAT)
bool loadTable(const GameCd& cd, PlayRam& ram, int slot, const std::string& name, std::string& error, bool packed = true)
{
    std::vector<uint8_t> data;
    if (!packed) {
        if (!cd.diskFile(name, data)) {
            error = "A file of the game cannot be read (" + name + ")";
            return false;
        }
    } else if (!readPacked(cd, name, data, error)) {
        return false;
    }
    if (!ram.tables[size_t(slot)].load(std::move(data))) {
        error = "A picture table of the game is bad (" + name + ")";
        return false;
    }
    return true;
}

// A zero-ended name in MAIN.COM's segment
std::string nameAt(const PlayRam& ram, uint16_t at)
{
    std::string name;
    while (ram.b(at) != 0 && name.size() < 16)
        name += char(ram.b(at++));
    return name;
}

std::string levelFile(const char* kind, int number)
{
    char name[16];
    std::snprintf(name, sizeof name, "LEV%02d.%s", number, kind);
    return name;
}

// Writes a piece's 4 x 4 tiles into a grid at `at` (1000:946d)
void putPiece(PlayRam& ram, uint16_t at, uint8_t piece)
{
    const size_t from = levelMap::kPieces + size_t(piece & 0x7f) * 16;
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            ram.setB(uint16_t(at + row * ram::kGridColumns + column), ram.map[from + size_t(row) * 4 + size_t(column)]);
}

// The kinds of a room's tiles into the 16-wide table around the room
// (1000:95cb): `rows` x `columns` from the room's place `from`, to `to`
void putKinds(PlayRam& ram, uint8_t room, int rows, int columns, int from, int to)
{
    for (int row = 0; row < rows; ++row)
        for (int column = 0; column < columns; ++column) {
            const uint16_t at = uint16_t(ram::kTileKinds + to + row * 16 + column);
            const uint16_t modAt = uint16_t(ram::kTileMods + to + row * 16 + column);
            if (room >= 0x18) {
                ram.setB(at, 2);
                ram.setB(modAt, 0);
                continue;
            }
            const size_t index = size_t(room) * 30 + size_t(from + row * 10 + column);
            ram.setB(modAt, ram.map[levelMap::kMods + index]);
            const size_t kind = (ram.map[levelMap::kTiles + index] & 0x7f) * 2u;
            ram.setB(at, ram.map[levelMap::kKinds + kind]);
        }
}
} // namespace

bool loadCommonTables(const GameCd& cd, PlayRam& ram, std::string& error)
{
    const char* const names[4] = {"CHTAB1.DAT", "CHTAB2.DAT", "CHTAB3.DAT", "CHTAB5.DAT"};
    for (int k = 0; k < 4; ++k)
        if (!loadTable(cd, ram, k, names[k], error))
            return false;
    if (!loadTable(cd, ram, 4, "FIRE.DAT", error, false))
        return false;
    ram.setW(ram::kKidTables, 0);
    ram.setW(ram::kFlameTable, 4);
    // 1000:8e85: the letters of the texts over the room, at 0xf800
    std::vector<uint8_t> font;
    if (!cd.diskFile("FONT.DAT", font)) {
        error = "A file of the game cannot be read (FONT.DAT)";
        return false;
    }
    for (size_t k = 0; k < font.size() && 0xf800 + k < ram.seg.size(); ++k)
        ram.seg[0xf800 + k] = font[k];
    return true;
}

bool loadLevel(const GameCd& cd, PlayRam& ram, int level, std::string& error)
{
    // 1000:92cf: the tiles and the map; then the tiles' masks turned over
    // (1000:9363)
    if (!readPacked(cd, levelFile("CHR", ram.b(uint16_t(kTilesFileOf + level))), ram.tiles, error) ||
        !readPacked(cd, levelFile("MAP", ram.b(uint16_t(kMapFileOf + level))), ram.map, error))
        return false;
    if (ram.tiles.size() < kTileCount * kTileBytes || ram.map.size() < levelMap::kSize) {
        error = "A level of the game is too short";
        return false;
    }
    ram.tileMasks.assign(kTileCount * kTileMaskBytes, 0);
    for (size_t t = 0; t < kTileCount; ++t)
        for (size_t k = 0; k < kTileMaskBytes; ++k)
            ram.tileMasks[t * kTileMaskBytes + k] = uint8_t(~ram.tiles[t * kTileBytes + kTileMask + k]);
    // 1000:8f05: the traps, the plates, then 1000:8f6b the guard
    std::string plate = "PLATE?.DAT";
    plate[5] = char('0' + ram.b(uint16_t(kPlateFileOf + level)));
    // (the next free table in 0xcc9c; the plate's digit kept in 1000:8f56)
    ram.setW(ram::kTrapTable, 5);
    ram.setW(ram::kPlateTable, 6);
    ram.setB(kPlateDigit, uint8_t(plate[5]));
    if (!loadTable(cd, ram, 5, "TRAP.DAT", error) || !loadTable(cd, ram, 6, plate, error))
        return false;
    ram.setW(kNextTable, 7);
    const uint16_t guard = ram.w(uint16_t(kGuardFileOf + 2 * level));
    if (guard == 0) {
        ram.setW(ram::kGuardTable, uint16_t(ram.w(ram::kKidTables) + 3));
        return true;
    }
    ram.setW(ram::kGuardTable, 7);
    ram.setW(kNextTable, 8);
    return loadTable(cd, ram, 7, nameAt(ram, guard), error);
}

void makeRoom(PlayRam& ram)
{
    const uint8_t room = ram.b(ram::kRoom);
    // 1000:93b9: the neighbours (the map counts from 1, 0 none)
    for (int k = 0; k < 4; ++k)
        ram.setB(uint16_t(ram::kRoomLeft + k), uint8_t(ram.map[levelMap::kLinks + size_t(room) * 4 + size_t(k)] - 1));
    // 1000:93e2: 3 rows of 10 tiles, each 2 pieces behind and 2 in front
    // (4 x 8 tiles of 16 x 16), from the grid's second row
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 10; ++column) {
            const size_t kind = (ram.map[levelMap::kTiles + size_t(room) * 30 + size_t(row) * 10 + size_t(column)] & 0x7f) * 2u;
            const uint16_t back = uint16_t(ram::kBackTiles + ram::kGridColumns + row * 8 * ram::kGridColumns + column * 4);
            const uint16_t front = uint16_t(back + (ram::kFrontTiles - ram::kBackTiles));
            putPiece(ram, back, ram.map[levelMap::kBackPieces + kind]);
            putPiece(ram, uint16_t(back + 4 * ram::kGridColumns), ram.map[levelMap::kBackPieces + kind + 1]);
            putPiece(ram, front, ram.map[levelMap::kFrontPieces + kind]);
            putPiece(ram, uint16_t(front + 4 * ram::kGridColumns), ram.map[levelMap::kFrontPieces + kind + 1]);
        }
    // 1000:94cd: the top row from the bottom of the room above (its last
    // row of tiles), or kind 0's
    const uint8_t above = ram.b(ram::kRoomAbove);
    for (int column = 0; column < 10; ++column) {
        size_t kind = 0;
        if (above < 0x18)
            kind = (ram.map[levelMap::kTiles + size_t(above) * 30 + 20 + size_t(column)] & 0x7f) * 2u;
        const size_t back = levelMap::kPieces + (ram.map[levelMap::kBackPieces + kind + 1] & 0x7f) * 16u + 12;
        const size_t front = levelMap::kPieces + (ram.map[levelMap::kFrontPieces + kind + 1] & 0x7f) * 16u + 12;
        for (int k = 0; k < 4; ++k) {
            ram.setB(uint16_t(ram::kBackTiles + column * 4 + k), ram.map[back + size_t(k)]);
            ram.setB(uint16_t(ram::kFrontTiles + column * 4 + k), ram.map[front + size_t(k)]);
        }
    }
    // 1000:9552: the kinds around (2 and 0 where there is no room)
    for (int k = 0; k < 0x50; ++k) {
        ram.setB(uint16_t(ram::kTileKinds + k), 2);
        ram.setB(uint16_t(ram::kTileMods + k), 0);
    }
    putKinds(ram, room, 3, 10, 0, 0x13);
    putKinds(ram, ram.b(ram::kRoomAbove), 1, 10, 0x14, 3);
    putKinds(ram, ram.b(ram::kRoomLeft), 3, 3, 7, 0x10);
    putKinds(ram, ram.b(ram::kRoomRight), 3, 3, 0, 0x1d);
    putKinds(ram, ram.b(ram::kRoomBelow), 1, 10, 0, 0x43);
}

uint16_t tileAt(PlayRam& ram)
{
    // 1000:4dad: while the place is outside its room, into the neighbour
    // (left, right, up, down); a missing room (0xffff) stays as it is
    int16_t column = ram.sw(ram::kLookColumn);
    int16_t row = ram.sw(ram::kLookRow);
    for (int guard = 0; guard < 16; ++guard) {
        int side;
        if (column < 0) {
            column = int16_t(column + 10);
            side = 0;
        } else if (column >= 10) {
            column = int16_t(column - 10);
            side = 1;
        } else if (row < 0) {
            row = int16_t(row + 3);
            side = 2;
        } else if (row >= 3) {
            row = int16_t(row - 3);
            side = 3;
        } else {
            break;
        }
        const uint16_t room = ram.w(ram::kLookRoom);
        if (room < 0x18)
            ram.setW(ram::kLookRoom, uint16_t(ram.map[levelMap::kLinks + size_t(room) * 4 + size_t(side)] - 1));
    }
    ram.setW(ram::kLookColumn, uint16_t(column));
    ram.setW(ram::kLookRow, uint16_t(row));
    const uint16_t room = ram.w(ram::kLookRoom);
    if (room >= 0x18)
        return 2;
    const uint16_t index = uint16_t(room * 30 + row * 10 + column);
    ram.setW(ram::kLookIndex, index);
    const uint8_t mod = ram.map[levelMap::kMods + index];
    const uint8_t kind = ram.map[levelMap::kKinds + (ram.map[levelMap::kTiles + index] & 0x7f) * 2u];
    return uint16_t(kind | mod << 8);
}

} // namespace pop1towns
