// The temple's tiles (area 2, levels 10-13): the functions of overlay 7
// (segment 2d56, the table at DS:197e), each for a kind of tile and a
// layer: 0 and 5 behind, 1 and 2 in front (see room.h). The gates (kinds 12
// and 13) are in ruinTiles.cpp, shared with the ruins.

#include "core/pop2dos/room.h"

#include <algorithm>

namespace pop2dos {

namespace {
// The program's tables (DS): kind 11's pictures by the column (1966 even
// columns, 194e odd), the torch's flame (07ca)
constexpr int kKind11Even = 0x1966;
constexpr int kKind11Odd = 0x194e;
constexpr int kFlame = 0x07ca;
} // namespace

void RoomDrawer::templeKind(const Tile& tile)
{
    switch (tile.type) {
    case 0: templeEmpty(tile); break;
    case 1: templeFloor(tile); break;
    case 2: templeKind2(tile); break;
    case 3: templeKind3(tile); break;
    case 4: templeKind4(tile); break;
    case 5: templeKind5(tile); break;
    case 6: templeKind6(tile); break;
    case 8: templeBehind(tile, 8); break;
    case 9: templeBehind(tile, 9); break;
    case 10: drawLooseFloor(tile); break;
    case 11: templeKind11(tile); break;
    case 12: gateKind(tile, 0x0c); break;
    case 13: gateKind(tile, 0x0d); break;
    case 14: templeKind14(tile); break;
    case 16: templeKind16(tile, 0x10); break;
    case 17: templeKind16(tile, 0x11); break;
    case 19: templeTorch(tile); break;
    case 20: case 25: templeWall(tile); break;
    case 22: drawKind22(tile); break;
    case 26: templeKind26(tile); break;
    case 32: templeTorch(tile); templePieceE(tile); break;
    case 43: templeKind43(tile); break;
    default: break;
    }
}

void RoomDrawer::templeBackground(const Tile& tile)
{
    // 2d56:000a: the wall behind, of the modifier's high word: bits 0-4 a
    // picture (20 is 19 with its piece's other part too), bits 8-11 which
    // (piece 0x24 on); when the whole room is drawn, only from its own tile
    // (0), the column before the room (below 4) or the row below the room;
    // cut at the floor of the row above unless that is open
    int picture = tile.mod.high & 0x1f;
    const int which = (tile.mod.high >> 8) & 0xf;
    if (picture == 0)
        return;
    const bool both = picture == 0x14;
    if (both)
        picture = 0x13;
    if (!(which == 0 || (tile.col == -1 && which < 4) || tile.row == 3))
        return;
    const Rect saved = clip_;
    bool shown = true;
    if (tile.row >= 0 && !ruinOpenAbove(tile.row, tile.col) && clip_.left < rowFloor(tile.row - 1)) {
        clip_.top = std::max(rowFloor(tile.row - 1), clip_.top);
        // 2129:4d50: nothing left
        if (!(clip_.left < clip_.right && clip_.top < clip_.bottom))
            shown = false;
    }
    if (shown) {
        addBack(0, 0, tile.row, tile.col, picture, which + 0x24);
        if (both)
            addBack2(0, 0, tile.row, tile.col, -2, which + 0x24);
    }
    clip_ = saved;
}

void RoomDrawer::templeEmpty(const Tile& tile)
{
    // 2d56:0d24: the wall behind an empty place, as in the ruins (1790:2cbc)
    if (tile.layer != 0)
        return;
    bool wall = tile.row == row_;
    if (!wall && tile.row - row_ == 1)
        wall = ruinOpenAbove(tile.row, tile.col);
    if (!wall && row_ == -1 && isOpen(cell_.type))
        wall = true;
    if (wall)
        templeBackground(tile);
}

void RoomDrawer::templeFloor(const Tile& tile)
{
    // 2d56:05b2: the floor (piece 1); behind and in front, with the
    // modifier's bits 0-1, its first part over again
    switch (tile.layer) {
    case 0:
        templeBackground(tile);
        return;
    case 1:
        addFront3(0, 0, tile.row, tile.col, -2, 1);
        return;
    case 2:
        addFront(0, 10, tile.row, tile.col, -2, 1);
        break;
    case 5:
        addBack2(0, 10, tile.row, tile.col, -2, 1);
        break;
    default:
        return;
    }
    if (tile.byte4() & 3)
        templeFloorEdge(tile);
}

void RoomDrawer::templeFloorEdge(const Tile& tile)
{
    // 2d56:0656: piece 1's first part drawn as its second, all its pixels
    if (tile.layer != 2 && tile.layer != 5)
        return;
    int saved[3];
    for (int i = 0; i < 3; ++i) {
        saved[i] = pieceWord(1, 7 + i * 2);
        setPieceWord(1, 7 + i * 2, pieceWord(1, 1 + i * 2));
    }
    if (tile.layer == 5)
        addBack2(0, 0, tile.row, tile.col, -2, 1);
    else
        addFront(0, 0, tile.row, tile.col, -2, 1);
    for (int i = 0; i < 3; ++i)
        setPieceWord(1, 7 + i * 2, saved[i]);
}

void RoomDrawer::templeKind2(const Tile& tile)
{
    // 2d56:0d8a: kind 20's wall (bits 0-2 as 0), and behind it piece 2
    // (not in the last column)
    Tile wall = tile;
    wall.mod.low &= 0xfff8;
    if (tile.layer == 1) {
        templeWall(wall);
    } else if (tile.layer == 5 && tile.col != 9) {
        templeWall(wall);
        addBack(0, 0, tile.row, tile.col, -2, 2);
    }
}

void RoomDrawer::templeKind3(const Tile& tile)
{
    // 2d56:0b6e: piece 3, by the modifier's bits 0-1: 0 its pictures 0x2c
    // and 0x2b; 1 in front picture 0x1a and, unless a kind 3 is on its left,
    // piece 0x14's picture 0x26 raised (2 and 3 only in the second pass)
    const int kind = tile.byte4() & 3;
    switch (tile.layer) {
    case 0:
        templeBackground(tile);
        break;
    case 1:
        if (kind == 0) {
            addFront3(0, 10, tile.row, tile.col, 0x2c, 3);
        } else if (kind == 1) {
            setPieceWord(3, 15, 0);
            addFront3(0, 10, tile.row, tile.col, 0x1a, 3);
            if (pieceWord(3, 15) == 0 && typeLeft(tile.row, tile.col) != 3) {
                const int saved = pieceWord(0x14, 17);
                setPieceWord(0x14, 17, saved - 0x36);
                addFront3(0, 10, tile.row, tile.col, 0x26, 0x14);
                setPieceWord(0x14, 17, saved);
            }
            setPieceWord(3, 15, 0);
        }
        break;
    case 2:
        if (kind == 0)
            addFront(0, 10, tile.row, tile.col, 0x2b, 3);
        break;
    case 5:
        if (kind == 0)
            addBack2(0, 10, tile.row, tile.col, 0x2b, 3);
        break;
    default:
        break;
    }
}

void RoomDrawer::templeKind4(const Tile& tile)
{
    // 2d56:06de: piece 4 and what hangs below it (as in the ruins)
    if (tile.layer == 0) {
        templeBackground(tile);
        return;
    }
    if (tile.layer == 1)
        addFront3(0, 10, tile.row, tile.col, -2, 4);
    else if (tile.layer == 2)
        addFront(0, 10, tile.row, tile.col, -2, 4);
    else if (tile.layer == 5)
        addBack2(0, 10, tile.row, tile.col, -2, 4);
    else
        return;
    // 2d56:075e
    const Rect saved = clip_;
    Rect below = roomRect_;
    below.top = tile.row * 63 - 10;
    if (clipTo(below)) {
        const int length = tile.byte4() >> 2;
        setPieceWord(0x37, 11, -((length < 0x32 ? length : 0x32) + 0x36));
        if (tile.layer == 2)
            addFront(0, 10, tile.row, tile.col, -2, 0x37);
        else if (tile.layer == 5)
            addBack2(0, 10, tile.row, tile.col, -2, 0x37);
    }
    clip_ = saved;
}

void RoomDrawer::templeKind5(const Tile& tile)
{
    // 2d56:0ace: piece 5, or 6 with the modifier's bit 11
    const int piece = tile.byte5() & 8 ? 6 : 5;
    if (tile.layer == 0)
        templeBackground(tile);
    else if (tile.layer == 1)
        addFront3(0, 10, tile.row, tile.col, 0x20, piece);
    else if (tile.layer == 2)
        addFront(0, 10, tile.row, tile.col, 0x1e, piece);
    else if (tile.layer == 5)
        addBack2(0, 10, tile.row, tile.col, 0x1e, piece);
}

void RoomDrawer::templeKind6(const Tile& tile)
{
    // 2d56:0a16: in front piece 5 (6 with bit 11) with picture 0x21; behind
    // and in front, piece 6's picture 0x1f or the floor's own
    const bool other = tile.byte5() & 8;
    if (tile.layer == 0) {
        templeBackground(tile);
    } else if (tile.layer == 1) {
        addFront3(0, 10, tile.row, tile.col, 0x21, other ? 6 : 5);
    } else if (tile.layer == 2) {
        addFront(0, 10, tile.row, tile.col, other ? 0x1f : -2, other ? 6 : 1);
    } else if (tile.layer == 5) {
        addBack2(0, 10, tile.row, tile.col, other ? 0x1f : -2, other ? 6 : 1);
    }
}

void RoomDrawer::templeBehind(const Tile& tile, int piece)
{
    // 2d56:0932 (kind 8) and 09a4 (kind 9): the piece in front, and behind
    // in layer 5
    if (tile.layer == 0)
        templeBackground(tile);
    else if (tile.layer == 1)
        addFront3(0, 10, tile.row, tile.col, -2, piece);
    else if (tile.layer == 5)
        addBack(0, 10, tile.row, tile.col, -2, piece);
}

void RoomDrawer::templeKind11(const Tile& tile)
{
    // 2d56:082a: a picture by the column (the modifier's bits 0-3: 13 is
    // none); 0 is a floor
    int shape = tile.byte4() & 0xf;
    if (shape != 0xd)
        shape = program_.word((tile.col % 2 == 0 ? kKind11Even : kKind11Odd) + shape * 2);
    if (tile.layer == 0) {
        templeBackground(tile);
        return;
    }
    if (tile.layer != 1 && tile.layer != 2 && tile.layer != 5)
        return;
    if (shape == 0xd)
        return;
    if (shape == 0) {
        Tile floor = tile;
        floor.mod.low &= 0xfffc;
        templeFloor(floor);
    } else if (tile.layer == 1) {
        addFront3(0, 10, tile.row, tile.col, shape + 0x23, 0xb);
    } else if (tile.layer == 2) {
        addFront(0, 10, tile.row, tile.col, shape + 0x21, 0xb);
    } else {
        addBack2(0, 10, tile.row, tile.col, shape + 0x21, 0xb);
    }
}

void RoomDrawer::templeKind14(const Tile& tile)
{
    // 2d56:0c8a: the floor's edge (bits 0-1) and piece 0xe
    if (tile.layer == 0)
        templeBackground(tile);
    else if ((tile.layer == 5 || tile.layer == 2) && (tile.byte4() & 3))
        templeFloorEdge(tile);
    templePieceE(tile);
}

void RoomDrawer::templePieceE(const Tile& tile)
{
    // 2d56:0cc0: piece 0xe
    if (tile.layer == 1)
        addFront3(0, 10, tile.row, tile.col, -2, 0xe);
    else if (tile.layer == 2)
        addFront(0, 10, tile.row, tile.col, -2, 0xe);
    else if (tile.layer == 5)
        addBack2(0, 10, tile.row, tile.col, -2, 0xe);
}

void RoomDrawer::templeKind16(const Tile& tile, int piece)
{
    // 2d56:0350 (kind 16) and 03e0 (kind 17, with what hangs from it behind)
    if (tile.layer == 0) {
        templeBackground(tile);
        return;
    }
    if (tile.layer == 1)
        addFront3(0, 0, tile.row, tile.col, -2, piece);
    else if (tile.layer == 2)
        addFront(0, 10, tile.row, tile.col, -2, piece);
    else if (tile.layer == 5)
        addBack2(0, 10, tile.row, tile.col, -2, piece);
    if (piece == 0x11 && tile.layer == 5)
        templeHanging(tile);
}

void RoomDrawer::templeHanging(const Tile& tile)
{
    // 2d56:047e: below the tile's top, piece 0x39 as long as the modifier
    // says (up to 0x2a), both its parts behind (its second in front while
    // the prince climbs: frames 0xd9-0xe2). (Piece 0x11 behind it, when a
    // moving thing is below: not yet.)
    const Rect saved = clip_;
    Rect below = roomRect_;
    below.top = tile.row * 63 - 5;
    if (clipTo(below)) {
        const int length = tile.byte4();
        setPieceWord(0x39, 5, -((length < 0x2a ? length : 0x2a) + 0x3d));
        addBack(0, 10, tile.row, tile.col, -2, 0x39);
        addBack2(0, 10, tile.row, tile.col, -2, 0x39);
    }
    clip_ = saved;
}

void RoomDrawer::templeTorch(const Tile& tile)
{
    // 2d56:0e1a: a floor without modifier, and behind the torch (piece
    // 0x13) unless the clipping rectangle is all inside its flame (DS:07ca
    // moved to the tile; 2e76:011c), drawn apart; in layer 5 its picture by
    // the modifier's byte 4
    Tile floor = tile;
    floor.mod = {};
    if (tile.layer == 0) {
        const bool within = insideFlame(tile, kFlame);
        if (!within) {
            templeFloor(floor);
            addBack(0, 0, tile.row, tile.col, -2, 0x13);
        }
    } else if (tile.layer == 1 || tile.layer == 2) {
        templeFloor(floor);
    } else if (tile.layer == 5) {
        templeFloor(floor);
        addBack2(0, 0, tile.row, tile.col, tile.byte4() + 0x33, 0x13);
    }
}

void RoomDrawer::templeWall(const Tile& tile)
{
    // 2d56:01dc (kinds 20 and 25): a wall. In front, by bits 0-2: 0 and 1
    // pictures 0x18-0x19 (others only in the second pass), with a joint
    // when the tile on the left is a wall too (0x3d), and a base when the
    // one below is (0x3e, or 0x3f with a wall on the left); behind and in
    // front, its side unless the tile on the right is a wall
    const int kind = tile.byte4() & 7;
    if (tile.layer == 0) {
        templeBackground(tile);
    } else if (tile.layer == 1) {
        if (kind < 2) {
            setPieceWord(0x14, 15, 0);
            addFront3(0, 10, tile.row, tile.col, kind + 0x18, 0x14);
        }
        const uint8_t left = typeLeft(tile.row, tile.col);
        if (kind < 2 && isWallLike(left))
            addFront3(0, 0, tile.row, tile.col, 0x3d, 0x14);
        if (isWallLike(typeDown(tile.row, tile.col)))
            addFront3(0, 0, tile.row, tile.col, isWallLike(left) ? 0x3f : 0x3e, 0x14);
    } else if ((tile.layer == 2 || tile.layer == 5) && kind != 1) {
        if (!isWallLike(typeRight(tile.row, tile.col))) {
            if (tile.layer == 5)
                addBack2(0, 10, tile.row, tile.col, -2, 0x14);
            else
                addFront(0, 10, tile.row, tile.col, -2, 0x14);
        }
    }
}

void RoomDrawer::templeKind26(const Tile& tile)
{
    // 2d56:0ee6: with the modifier's bits 0-4 only the wall behind;
    // without, a floor
    const bool marked = tile.byte4() & 0x1f;
    if (tile.layer == 0) {
        if (marked)
            templeBackground(tile);
        else
            templeFloor(tile);
    } else if ((tile.layer == 1 || tile.layer == 2 || tile.layer == 5) && !marked) {
        templeFloor(tile);
    }
}

} // namespace pop2dos
