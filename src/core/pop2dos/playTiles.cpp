// The tiles around the people (see play.h)

#include "core/pop2dos/play.h"

namespace pop2dos {

uint8_t Play::findRoomOfTile()
{
    // 12dc:000c: the room of the tile (tileRoom_, tileCol_, tileRow_) when
    // its column or row is outside the room: the neighbours', or 0
    const Level& level = view_.level();
    int wrap = 0;
    uint8_t next = tileRoom_;
    if (tileCol_ < 0) {
        wrap = 10;
        if (next != 0 && (next = uint8_t(level.link(tileRoom_, 0))) != 0) {
            tileCol_ = int8_t(tileCol_ + 10);
            tileRoom_ = next;
            return findRoomOfTile();
        }
    } else if (tileCol_ > 9) {
        wrap = -10;
        if (tileRoom_ != 0 && (next = uint8_t(level.link(tileRoom_, 1))) != 0) {
            tileCol_ = int8_t(tileCol_ - 10);
            tileRoom_ = next;
            return findRoomOfTile();
        }
        if (tileRoom_ == 0)
            next = 0;
    }
    if (tileRoom_ != 0) {
        if (tileRow_ < 0) {
            tileRow_ = int8_t(tileRow_ + 3);
            next = uint8_t(level.link(tileRoom_, 2));
            tileRoom_ = next;
            findRoomOfTile();
        } else if (tileRow_ >= 3) {
            tileRow_ = int8_t(tileRow_ - 3);
            next = uint8_t(level.link(tileRoom_, 3));
            tileRoom_ = next;
            findRoomOfTile();
        }
    }
    if (next == 0 && tileRoom_ != 0)
        tileRoom_ = 0;
    if (tileCol_ < 0 || tileCol_ > 9)
        tileCol_ = int8_t(tileCol_ + wrap);
    return tileRoom_;
}

uint8_t Play::getTile(int room, int col, int row)
{
    // 12dc:00fa: the tile, its modifier's first word and its place
    tileRoom_ = uint8_t(room);
    tileCol_ = int8_t(col);
    tileRow_ = int8_t(row);
    tileRoom_ = findRoomOfTile();
    currTilepos_ = int8_t(rowLine(tileRow_) + tileCol_);
    if (tileRoom_ == 0) {
        currModifier_ = 0;
        currTile_ = tileOutsideRooms(row, col);
    } else {
        const Level& level = view_.level();
        currTile_ = level.tile(tileRoom_, currTilepos_);
        currModifier_ = level.modifier(tileRoom_, currTilepos_).low;
    }
    return currTile_;
}

uint8_t Play::tileOutsideRooms(int row, int col) const
{
    // 12dc:0174: outside the rooms a wall (20) or nothing (0), by the area
    const Level& level = view_.level();
    const int number = level.number();
    const int drawn = drawnRoom_;
    bool empty = false;
    switch (level.area()) {
    case Area::Temple:
        empty = number == 13 && (drawn == 4 || drawn == 13);
        break;
    case Area::Ruins:
        empty = (roomA_ == 0 && row == -1) || (drawn == 0x1b && number == 6) || (drawn == 0x10 && number == 9);
        break;
    case Area::Rooftops:
        empty = true;
        break;
    case Area::Final:
        empty = !(drawn == 7 || drawn == 8 || (drawn == 3 && (col < 0 || col == 9) && row == 2));
        break;
    default:
        break;
    }
    return empty ? 0 : 0x14;
}

int Play::getTilepos(int col, int row)
{
    // 12dc:0220: the tile's index (row -1: -1 - col; outside: 30)
    if (row < 3 && row > -2 && col < 10 && col >= 0)
        return row == -1 ? -1 - col : rowLine(row) + col;
    return 30;
}

uint8_t Play::getTileAtChar()
{
    // 12dc:09e6
    return getTile(char_.room, char_.currCol, char_.currRow);
}

uint8_t Play::getTileInfrontofChar(int n)
{
    // 12dc:0f6c
    return getTile(char_.room, char_.currCol + frontDir() * n, char_.currRow);
}

uint8_t Play::getTileBehindChar()
{
    // 12dc:0f94
    return getTile(char_.room, char_.currCol + behindDir(), char_.currRow);
}

uint8_t Play::getTileAboveChar()
{
    // 12dc:14e2
    return getTile(char_.room, char_.currCol, char_.currRow - 1);
}

uint8_t Play::getTileBehindAboveChar()
{
    // 12dc:14f6
    return getTile(char_.room, char_.currCol + behindDir(), char_.currRow - 1);
}

uint8_t Play::getTileFrontAboveChar()
{
    // 12dc:1514
    return getTile(char_.room, char_.currCol + frontDir(), char_.currRow - 1);
}

bool Play::tileIsOpen(uint8_t type)
{
    // 1790:28d4: nothing to stand on
    return type == 0 || type == 9 || type == 0x21 || type == 0x23 || type == 0x1b || type == 0x25;
}

bool Play::tileIsWallLike(uint8_t type)
{
    // 1790:290a
    return type == 0x14 || type == 2 || type == 7 || type == 0x19 || type == 0x2b;
}

bool Play::tileIsLoose(uint8_t type)
{
    // 1790:283c
    return type == 0xb || type == 0xf || type == 0x1a || type == 0xc || type == 0xd || type == 0x17 ||
           type == 0x18;
}

bool Play::tileIsFloor(uint8_t type)
{
    // 1790:2810: neither a wall nor nothing
    return !tileIsWallLike(type) && !tileIsOpen(type);
}

} // namespace pop2dos
