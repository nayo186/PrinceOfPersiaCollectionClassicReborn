// The ruins' tiles (area 4, levels 6-9): the functions of overlay 6
// (segment 2c80, the table at DS:1880), each for a kind of tile and a
// layer: 0 and 5 behind, 1 and 2 in front (see room.h). The gates (kinds 12
// and 13) are in overlay 5, shared with the temple.

#include "core/pop2dos/room.h"

namespace pop2dos {

namespace {
// The program's tables (DS): kind 7's floors (17e2), kind 11's pictures by
// the column (1802 even columns, 17ea odd), the marks on the wall in front
// (1820) and behind (17d8, 185c), what hangs from kind 17 (187a), the
// gates' bars (1784) and where they go, in front (1584) and behind (1566)
constexpr int kKind7Floor = 0x17e2;
constexpr int kKind11Even = 0x1802;
constexpr int kKind11Odd = 0x17ea;
constexpr int kMarkFront = 0x1820;
constexpr int kMarkBehind = 0x17d8;
constexpr int kMarkBehind2 = 0x185c;
constexpr int kHanging2 = 0x187a;
constexpr int kGateBars = 0x1784;
constexpr int kGateFront = 0x1584;
constexpr int kGateBehind = 0x1566;
} // namespace

void RoomDrawer::ruinKind(const Tile& tile)
{
    switch (tile.type) {
    case 0: ruinEmpty(tile); break;
    case 1: case 15: ruinFloor(tile); break;
    case 3: ruinPiece(tile, 3, 0x27, 0x24); break;
    case 4: ruinKind4(tile); break;
    case 5: ruinKind5(tile, 0x32, 0x31); break;
    case 6: ruinKind5(tile, 0x34, 0x33); break;
    case 7: ruinKind7(tile); break;
    case 8: ruinBehind(tile, 8); break;
    case 9: ruinBehind(tile, 9); break;
    case 10: drawLooseFloor(tile); break;
    case 11: ruinKind11(tile); break;
    case 12: gateKind(tile, 0x0c); break;
    case 13: gateKind(tile, 0x0d); break;
    case 14: ruinKind14(tile); break;
    case 16: ruinKind16(tile); break;
    case 17: ruinKind17(tile); break;
    case 20: ruinWall(tile); break;
    case 21: ruinPiece(tile, 0x15, -2, -2); break;
    case 22: drawKind22(tile); break;
    default: break;
    }
}

void RoomDrawer::ruinBackground(const Tile& tile)
{
    // 2c80:0002: the wall behind, of the modifier's high word: bits 0-4 a
    // picture (with a stone, pictures 1 to 5), bits 8-11 which (piece 0x24
    // on); when the whole room is drawn, only from its own tile (0), the
    // column before the room (below 4) or the row below the room
    const int picture = tile.mod.high & 0x1f;
    const int which = (tile.mod.high >> 8) & 0xf;
    if (picture == 0)
        return;
    if (!(which == 0 || (tile.col == -1 && which < 4) || tile.row == 3))
        return;
    uint8_t op = 0;
    if (picture <= 5) {
        int stone = which;
        if (picture == 5 && (which == 2 || which == 3 || which == 6 || which == 7))
            stone = which - 2;
        addBack(0, 0, tile.row, tile.col, 7, stone + 0x24);
        if (picture == 5)
            addBack(0, 0, tile.row, tile.col + 2, 7, stone + 0x24);
        op = 10;
    }
    addBack(0, op, tile.row, tile.col, picture, which + 0x24);
}

void RoomDrawer::ruinMarks(const Tile& tile)
{
    // 2c80:06e4: the marks on the wall (the modifier's byte 5): behind
    // (numbers 11 and 12, or bits 4-5) and in front (numbers 1 to 10), piece
    // 0x12 changed for each
    const int mark = tile.byte5() & 0xf;
    if (tile.layer == 5) {
        if (mark == 0xb || mark == 0xc) {
            for (int i = 0; i < 3; ++i)
                setPieceWord(0x12, 1 + i * 2, program_.word(kMarkBehind + mark * 6 + i * 2));
            pieces_[0x12 * 19] = mark == 0xc ? 1 : 0;
            addBack(0, 10, tile.row, tile.col, -2, 0x12);
        } else if (tile.byte5() & 0x30) {
            const int other = (tile.byte5() & 0x30) >> 4;
            for (int i = 0; i < 3; ++i)
                setPieceWord(0x12, 7 + i * 2, program_.word(kMarkBehind2 + other * 6 + i * 2));
            addBack2(0, 10, tile.row, tile.col, -2, 0x12);
        }
    } else if (tile.layer == 1 && mark != 0 && mark < 0xb && mark != 2) {
        // (Number 2 only in the second pass; number 4 marks its place to be
        // drawn again)
        for (int i = 0; i < 3; ++i)
            setPieceWord(0x12, 7 + i * 2, program_.word(kMarkFront + mark * 6 + i * 2));
        addFront(0, 10, tile.row, tile.col, -2, 0x12);
    }
}

bool RoomDrawer::ruinOpenAbove(int row, int col) const
{
    // 1790:2cbc: whether above the tile, or above and to the right, there is
    // an open place (or kinds 5 and 6; in level 13 also kind 3 above)
    const uint8_t up = typeUp(row, col);
    if (isOpen(up) || up == 5 || up == 6 || (up == 3 && level_.number() == 13))
        return true;
    const uint8_t upRight = typeUpRight(row, col);
    return isOpen(upRight) || upRight == 5 || upRight == 6;
}

void RoomDrawer::ruinEmpty(const Tile& tile)
{
    // 2c80:0f42: the wall behind an empty place when its row is the one
    // drawn, the row below it with an opening above, or above the room
    // over an open tile
    if (tile.layer == 0) {
        bool wall = tile.row == row_;
        if (!wall && tile.row - row_ == 1)
            wall = ruinOpenAbove(tile.row, tile.col);
        if (!wall && row_ == -1 && isOpen(cell_.type))
            wall = true;
        if (wall)
            ruinBackground(tile);
    }
    ruinMarks(tile);
}

void RoomDrawer::ruinFloor(const Tile& tile)
{
    // 2c80:086e: four kinds of floor (the modifier's bits 0-1)
    const int kind = tile.byte4() & 3;
    switch (tile.layer) {
    case 0:
        ruinBackground(tile);
        return;
    case 1:
        addFront3(0, 0, tile.row, tile.col, kind + 0x1a, 1);
        break;
    case 2:
        addFront(0, 10, tile.row, tile.col, kind + 0x16, 1);
        return;
    case 5:
        addBack2(0, 10, tile.row, tile.col, kind + 0x16, 1);
        break;
    default:
        return;
    }
    ruinMarks(tile);
}

void RoomDrawer::ruinPiece(const Tile& tile, int piece, int frontImage, int image)
{
    // 2c80:0db2 (kind 3: pictures by the modifier's bits 0-1) and 2c80:0266
    // (kind 21: the piece's own): the wall behind, then the piece
    const int kind = frontImage == -2 ? 0 : tile.byte4() & 3;
    switch (tile.layer) {
    case 0:
        ruinBackground(tile);
        return;
    case 1:
        addFront3(0, 10, tile.row, tile.col, frontImage == -2 ? -2 : kind + frontImage, piece);
        break;
    case 2:
        addFront(0, 10, tile.row, tile.col, image == -2 ? -2 : kind + image, piece);
        break;
    case 5:
        addBack2(0, 10, tile.row, tile.col, image == -2 ? -2 : kind + image, piece);
        break;
    default:
        return;
    }
    ruinMarks(tile);
}

void RoomDrawer::ruinKind4(const Tile& tile)
{
    // 2c80:0900: piece 4, what hangs below it and the marks
    if (tile.layer == 0) {
        ruinBackground(tile);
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
    ruinHanging(tile);
    ruinMarks(tile);
}

void RoomDrawer::ruinHanging(const Tile& tile)
{
    // 2c80:0986: below the tile's top, piece 0x37's second part as long as
    // the modifier says (bits 2-7, up to 0x32) in layers 2 and 5 (in room 9
    // of level 8, another thing: not yet)
    const Rect saved = clip_;
    Rect below = roomRect_;
    below.top = tile.row * 63 - 10;
    if (clipTo(below)) {
        const int length = tile.byte4() >> 2;
        setPieceWord(0x37, 11, -((length < 0x32 ? length : 0x32) + 0x36));
        const bool other = room_ == 9 && level_.number() == 8;
        if (!other && tile.layer == 2)
            addFront(0, 10, tile.row, tile.col, -2, 0x37);
        else if (!other && tile.layer == 5)
            addBack2(0, 10, tile.row, tile.col, -2, 0x37);
    }
    clip_ = saved;
}

void RoomDrawer::ruinKind5(const Tile& tile, int frontImage, int image)
{
    // 2c80:0d06 (kind 5) and 0c5a (kind 6): piece 5, or 6 with the
    // modifier's bit 11
    const int piece = tile.byte5() & 8 ? 6 : 5;
    switch (tile.layer) {
    case 0:
        ruinBackground(tile);
        break;
    case 1:
        addFront3(0, 0, tile.row, tile.col, frontImage, piece);
        break;
    case 2:
        addFront(0, 10, tile.row, tile.col, image, piece);
        break;
    case 5:
        addBack2(0, 10, tile.row, tile.col, image, piece);
        break;
    default:
        break;
    }
}

void RoomDrawer::ruinKind7(const Tile& tile)
{
    // 2c80:02e6: with bit 7, piece 7 (by bits 0-1); without, kind 20's
    // floor and wall
    const int kind = tile.byte4() & 3;
    const bool own = tile.byte4() & 0x80;
    Tile wall = tile;
    switch (tile.layer) {
    case 0:
        ruinBackground(tile);
        break;
    case 1:
        if (!own) {
            wall.mod.low = uint16_t((tile.mod.low & 0xfffc) | program_.word(kKind7Floor + kind * 2));
            ruinWall(wall);
        } else {
            addFront3(0, 10, tile.row, tile.col, kind + 0x3a, 7);
        }
        ruinMarks(tile);
        break;
    case 2:
        if (own)
            addFront(0, 10, tile.row, tile.col, kind + 0x36, 7);
        break;
    case 5:
        if (!own) {
            wall.mod.low = uint16_t(tile.mod.low | (kind == 0 ? 0xc : 8));
            ruinWall(wall);
        } else {
            addBack2(0, 10, tile.row, tile.col, kind + 0x36, 7);
        }
        break;
    default:
        break;
    }
}

void RoomDrawer::ruinBehind(const Tile& tile, int piece)
{
    // 2c80:0b8c (kind 8) and 0bf4 (kind 9): the wall behind and the piece
    // behind it; the piece in front
    if (tile.layer == 0) {
        ruinBackground(tile);
        addBack(0, 10, tile.row, tile.col, -2, piece);
    } else if (tile.layer == 1) {
        addFront3(0, 10, tile.row, tile.col, -2, piece);
    } else {
        return;
    }
    ruinMarks(tile);
}

void RoomDrawer::ruinKind11(const Tile& tile)
{
    // 2c80:0a72: a picture by the column (the modifier's bits 0-3: 13 is
    // none); 0 is a floor
    int shape = tile.byte4() & 0xf;
    if (shape != 0xd)
        shape = program_.word((tile.col % 2 == 0 ? kKind11Even : kKind11Odd) + shape * 2);
    Tile floor = tile;
    floor.mod.low &= 0xfffc;
    if (tile.layer == 0) {
        if (shape != 0)
            ruinBackground(tile);
        else
            ruinFloor(floor);
        return;
    }
    if (shape == 0) {
        if (tile.layer == 1 || tile.layer == 2 || tile.layer == 5)
            ruinFloor(floor);
        return;
    }
    switch (tile.layer) {
    case 1:
        if (shape != 0xd)
            addFront3(0, 10, tile.row, tile.col, shape + 0x2b, 0xb);
        break;
    case 2:
        if (shape != 0xd)
            addFront(0, 10, tile.row, tile.col, shape + 0x29, 0xb);
        return;
    case 5:
        if (shape != 0xd)
            addBack2(0, 10, tile.row, tile.col, shape + 0x29, 0xb);
        break;
    default:
        return;
    }
    ruinMarks(tile);
}

void RoomDrawer::ruinKind14(const Tile& tile)
{
    // 2c80:0e44: with bit 6, kind 5's (bit 2), 6's (bit 3) or a floor; and
    // piece 0xe by bits 4-5
    Tile shown = tile;
    if (!(tile.byte4() & 0x40)) {
        if (tile.layer == 0)
            ruinBackground(tile);
    } else {
        Tile inner = tile;
        inner.mod.low &= 0xffbf;
        if (tile.mod.low & 4)
            ruinKind5(inner, 0x32, 0x31);
        else if (tile.mod.low & 8)
            ruinKind5(inner, 0x34, 0x33);
        else
            ruinFloor(inner);
        if (tile.mod.low & 0xc)
            shown.mod.low &= 0xf7ff;
    }
    ruinPieceE(shown);
}

void RoomDrawer::ruinPieceE(const Tile& tile)
{
    // 2c80:0ec0: piece 0xe (pictures by the modifier's bits 4-5), then the
    // marks
    const int kind = (tile.mod.low & 0x30) >> 4;
    if (tile.layer == 1)
        addFront3(0, 10, tile.row, tile.col, kind + 0x21, 0xe);
    else if (tile.layer == 2)
        addFront(0, 10, tile.row, tile.col, kind + 0x1e, 0xe);
    else if (tile.layer == 5)
        addBack2(0, 10, tile.row, tile.col, kind + 0x1e, 0xe);
    else
        return;
    ruinMarks(tile);
}

void RoomDrawer::ruinKind16(const Tile& tile)
{
    // 2c80:03f4: piece 0x10
    switch (tile.layer) {
    case 0:
        ruinBackground(tile);
        addBack(0, 10, tile.row, tile.col, -2, 0x10);
        break;
    case 1:
        addFront3(0, 0, tile.row, tile.col, -2, 0x10);
        break;
    case 2:
        addFront(0, 10, tile.row, tile.col, -2, 0x10);
        return;
    case 5:
        addBack2(0, 10, tile.row, tile.col, -2, 0x10);
        break;
    default:
        return;
    }
    ruinMarks(tile);
}

void RoomDrawer::ruinKind17(const Tile& tile)
{
    // 2c80:04a6: piece 0x11 (behind only in the second pass), and in layer 0
    // what hangs from it
    switch (tile.layer) {
    case 0:
        ruinBackground(tile);
        ruinKind17Hanging(tile);
        return;
    case 1:
        addFront3(0, 0, tile.row, tile.col, -2, 0x11);
        break;
    case 2:
        addFront(0, 10, tile.row, tile.col, -2, 0x11);
        return;
    case 5:
        break;
    default:
        return;
    }
    ruinMarks(tile);
}

void RoomDrawer::ruinKind17Hanging(const Tile& tile)
{
    // 2c80:05a0: below the tile's top, piece 0x39 as long as the modifier
    // says (up to 0x2a); its other part behind (in front while the prince
    // climbs: frames 0xd9-0xe2). (Piece 0x11 behind it, when a moving thing
    // is below: not yet.)
    const Rect saved = clip_;
    Rect below = roomRect_;
    below.top = tile.row * 63 - 5;
    if (clipTo(below)) {
        const int length = tile.byte4();
        setPieceWord(0x39, 5, -((length < 0x2a ? length : 0x2a) + 0x3d));
        addBack(0, 10, tile.row, tile.col, -2, 0x39);
        for (int i = 0; i < 3; ++i)
            setPieceWord(0x39, 7 + i * 2, program_.word(kHanging2 + i * 2));
        addBack2(0, 10, tile.row, tile.col, -2, 0x39);
    }
    clip_ = saved;
}

void RoomDrawer::ruinWall(const Tile& tile)
{
    // 2c80:01cc: a wall: behind, its side (bits 2-3: 3 is picture 0x35)
    // unless the tile to the right is a wall too; in front, its face
    if (tile.layer == 0) {
        ruinBackground(tile);
        return;
    }
    if (tile.layer != 1 && tile.layer != 5)
        return;
    if (tile.layer == 5) {
        const int side = (tile.mod.low & 0xc) >> 2;
        if (side != 2 && typeRight(tile.row, tile.col) != 0x14)
            addBack(0, 10, tile.row, tile.col, side == 3 ? 0x35 : side + 0xc, 0x14);
    }
    addFront3(0, 0, tile.row, tile.col, (tile.byte4() & 3) + 0xe, 0x14);
    ruinMarks(tile);
}

void RoomDrawer::gateKind(const Tile& tile, int piece)
{
    // 2c20:0050 (kind 12) and 01d6 (kind 13), for the ruins and the temple:
    // the area's floor (kind 1, with the modifier's byte 4 as 0; kind 13 in
    // the ruins as 1), then the gate's bars (DS:1784 by bits 0-4: 0x61-0x63
    // for kind 12, 100 for kind 13; 101 behind too), 9 pictures on with
    // bit 6
    const bool ruins = level_.area() == Area::Ruins;
    Tile floor = tile;
    floor.mod.low = uint16_t(tile.mod.low & 0xff00);
    if (piece == 0x0d && ruins)
        floor.mod.low += 1;
    if (tile.layer == 0 || tile.layer == 1 || tile.layer == 2 || tile.layer == 5) {
        Tile kind1 = floor;
        kind1.type = 1;
        drawKind(kind1);
    }
    const int bars = program_.word(kGateBars + (tile.byte4() & 0x1f) * 2);
    const bool shown = piece == 0x0c ? bars >= 0x61 && bars <= 0x63 : bars == 100 || bars == 101;
    switch (tile.layer) {
    case 0:
        // (kind 13's bars behind only in the second pass)
        if (piece == 0x0c) {
            setPieceWord(piece, 1, tile.byte4() & 0x80 ? 0x60 : 0x5f);
            addBack(0, 10, tile.row, tile.col, -2, piece);
        }
        break;
    case 1:
        if (shown && bars != 101) {
            for (int i = 0; i < 3; ++i)
                setPieceWord(piece, 7 + i * 2, program_.word(kGateFront + bars * 6 + i * 2));
            if (tile.byte4() & 0x40)
                setPieceWord(piece, 7, pieceWord(piece, 7) + 9);
            addFront(0, 10, tile.row, tile.col, -2, piece);
        }
        break;
    case 5:
        if (shown) {
            for (int i = 0; i < 3; ++i)
                setPieceWord(piece, 7 + i * 2, program_.word(kGateBehind + bars * 6 + i * 2));
            if (tile.byte4() & 0x40)
                setPieceWord(piece, 7, pieceWord(piece, 7) + 9);
            addBack2(0, 10, tile.row, tile.col, -2, piece);
        }
        break;
    default:
        break;
    }
    // 2c20:000c: with bit 5, piece 0xe on it (2c80:0ec0, 2d56:0cc0)
    if (tile.byte4() & 0x20) {
        if (ruins)
            ruinPieceE(tile);
        else
            templePieceE(tile);
    }
}

void RoomDrawer::drawKind22(const Tile& tile)
{
    // 1790:2788 (kind 22 in every area): the area's floor (bits 0-1 as 0;
    // not in level 8 while the prince is in room 9: not here), then in front
    // the prince's picture 0xb or 0x2e: 0xb if the modifier's bits 0-1 are
    // the level's state at DS:5cba (0xff when a level starts: then 1)
    Tile floor = tile;
    floor.type = 1;
    floor.mod.low &= 0xfffc;
    drawKind(floor);
    if (tile.layer == 1) {
        const int which = tile.byte4() & 3;
        const int state = -1;
        const int image = which == state || (state == -1 && which == 1) ? 0xb : 0x2e;
        addFront3(0, 10, tile.row, tile.col, image, 0x16);
    }
}

} // namespace pop2dos
