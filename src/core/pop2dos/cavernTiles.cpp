// The caverns' tiles (levels 3-5): the functions of overlay 4 (segment
// 2c9e, the table at DS:16b8), each for a kind of tile and a layer: 0 and 5
// behind, 1 in front, 2 in front of the people (see room.h)

#include "core/pop2dos/room.h"

#include <algorithm>

namespace pop2dos {

namespace {
// The program's tables (DS): which of two pictures by the column (1688 odd
// columns, 16a0 even), kind 36's pictures (167a), where the thing on a
// tile goes (1628), the torch's flame (07c2)
constexpr int kOddColumn = 0x1688;
constexpr int kEvenColumn = 0x16a0;
constexpr int kKind36 = 0x167a;
constexpr int kThingX = 0x1628;
constexpr int kFlame = 0x07c2;
} // namespace

void RoomDrawer::cavernKind(const Tile& tile)
{
    switch (tile.type) {
    case 0: cavernEmpty(tile); break;
    case 1: cavernFloor(tile); break;
    case 2: cavernKind2(tile); break;
    case 3: cavernKind3(tile); break;
    case 4: cavernKind4(tile); break;
    case 8: cavernKind8(tile); break;
    case 9: cavernKind9(tile); break;
    case 10: drawLooseFloor(tile); break;
    case 11: cavernKind11(tile); break;
    case 14: cavernKind14(tile); break;
    case 16: cavernKind16(tile, 0x10); break;
    case 17: cavernKind16(tile, 0x11); break;
    case 19: cavernKind19(tile); break;
    case 20: cavernWall(tile); break;
    case 23: cavernKind23(tile, 0); break;
    case 24: cavernKind23(tile, 1); break;
    case 33: cavernKind33(tile, 1, 0x21); break;
    case 34: cavernKind34(tile); break;
    case 35: cavernKind33(tile, 2, 0x23); break;
    case 36: cavernKind36(tile); break;
    case 18: cavernKind18(tile); break;
    case 27: cavernKind27(tile); break;
    case 44: cavernKind44(tile); break;
    default: break;   // 18: a thing that moves (2fcd:012a), not yet
    }
}

void RoomDrawer::cavernEmpty(Tile tile)
{
    // 2c9e:105e: the rock behind an empty place, if the place above is open
    // too; numbers 3 to 7 are a wall's piece instead
    unsigned shape = tile.mod.low;
    bool wall = false;
    bool open = false;
    if (tile.layer == 0 || tile.layer == 5) {
        shape &= 7;
        open = true;
        if (tile.row != row_) {
            const int below = tile.row - row_ - 1;
            bool checkCell = below != 0;
            if (below == 0 && !isOpen(typeUp(tile.row, tile.col)) && !isOpen(typeUpRight(tile.row, tile.col)))
                checkCell = true;
            if (checkCell && (row_ != -1 || !isOpen(cell_.type)))
                open = false;
        }
    }
    bool front = false;
    if (tile.layer == 0) {
        if (open) {
            if (shape > 2)
                wall = true;
            else {
                addBack(0, 0, tile.row, tile.col, int(shape) + 1, 0);
                front = true;
            }
        }
    } else if (tile.layer == 1) {
        cavernTopThing(tile);
    } else if (tile.layer == 5 && open) {
        if (shape > 2)
            wall = true;
        else
            front = true;
    }
    if (front && (!isOpen(leftCell_.type) || leftCell_.mod.low > 2) && tile.col == col_)
        addBack(0, 10, tile.row, tile.col, int(shape) + 4, 0x35);
    if (wall) {
        Tile piece = tile;
        piece.mod.low = uint16_t((shape == 4 ? 0x80 : 0) | 0xd);
        cavernKind11(piece);
    }
}

void RoomDrawer::cavernFloor(const Tile& tile)
{
    // 2c9e:04c6: four kinds of floor (the modifier's bits 0-1)
    const int shape = tile.mod.low & 3;
    switch (tile.layer) {
    case 0:
        addBack(0, 0, tile.row, tile.col, shape + 0x10, 1);
        break;
    case 1:
        addFront3(0, 0, tile.row, tile.col, shape + 0x19, 1);
        cavernMarks(tile);
        cavernTopThing(tile);
        break;
    case 2:
        addFront(0, 10, tile.row, tile.col, shape + 0x16, 1);
        break;
    case 5:
        if (isWallLike(typeLeft(tile.row, tile.col)))
            addBack(0, 10, tile.row, tile.col, shape + 0x13, 0x36);
        addBack2(0, 10, tile.row, tile.col, shape + 0x16, 1);
        break;
    default:
        break;
    }
}

void RoomDrawer::cavernKind2(const Tile& tile)
{
    // 2c9e:11a4: a wall's piece with its top (bit 7)
    Tile wall = tile;
    wall.mod.low = uint16_t((tile.mod.low & 0xfff0) | 0x80);
    if (tile.layer == 0 || tile.layer == 1) {
        cavernWall(wall);
    } else if (tile.layer == 5 && tile.col != 9) {
        cavernWall(wall);
        addBack(0, 10, tile.row, tile.col, -2, 2);
    }
}

void RoomDrawer::cavernKind3(const Tile& tile)
{
    // 2c9e:0e18
    switch (tile.layer) {
    case 0:
        addBack(0, 10, tile.row, tile.col, -2, 3);
        break;
    case 1:
        addFront3(0, 10, tile.row, tile.col, -2, 3);
        cavernMarks(tile);
        cavernTopThing(tile);
        break;
    case 2:
        addFront(0, 10, tile.row, tile.col, -2, 3);
        break;
    case 5:
        addBack2(0, 10, tile.row, tile.col, -2, 3);
        break;
    default:
        break;
    }
}

void RoomDrawer::cavernKind4(const Tile& tile)
{
    // 2c9e:05b4: the gate's frame, then its bars
    switch (tile.layer) {
    case 0:
        addBack(0, 0, tile.row, tile.col, -2, 4);
        if (isWallLike(typeLeft(tile.row, tile.col)))
            addBack(0, 10, tile.row, tile.col, 0x23, 0x36);
        break;
    case 1:
        addFront3(0, 0, tile.row, tile.col, -2, 4);
        cavernMarks(tile);
        cavernTopThing(tile);
        break;
    case 2:
        addFront(0, 10, tile.row, tile.col, -2, 4);
        break;
    case 5:
        addBack2(0, 10, tile.row, tile.col, -2, 4);
        break;
    default:
        break;
    }
    cavernBars(tile);
}

void RoomDrawer::cavernBars(const Tile& tile)
{
    // 2c9e:0686: the gate's bars, as far down as it is shut (the
    // modifier's low byte / 4, up to 50), not over the row above
    const Rect saved = clip_;
    if (clipTo({tile.row * 63 - (tile.layer != 1 ? 0x10 : 0), roomRect_.left, roomRect_.bottom, roomRect_.right})) {
        const int down = -3 - std::min(tile.byte4() >> 2, 0x32);
        if (tile.layer == 1) {
            setPieceWord(0x37, 17, down);
            addFront3(0, 10, tile.row, tile.col, -2, 0x37);
        } else if (tile.layer == 2) {
            setPieceWord(0x37, 11, down);
            addFront(0, 10, tile.row, tile.col, -2, 0x37);
        } else if (tile.layer == 5) {
            setPieceWord(0x37, 11, down);
            addBack2(0, 10, tile.row, tile.col, -2, 0x37);
        }
    }
    clip_ = saved;
}

void RoomDrawer::cavernKind8(const Tile& tile)
{
    // 2c9e:0da0: a floor with something in front
    cavernFloor(tile);
    if (tile.layer == 1)
        addFront3(0, 10, tile.row, tile.col, -2, 8);
}

void RoomDrawer::cavernKind9(Tile tile)
{
    // 2c9e:0dd2: an empty place (without a wall's piece) with something in
    // front
    if (tile.layer == 0) {
        tile.mod.low &= 0xfff8;
        cavernEmpty(tile);
    } else if (tile.layer == 1) {
        addFront3(0, 10, tile.row, tile.col, -2, 9);
        cavernTopThing(tile);
    }
}

void RoomDrawer::cavernKind11(const Tile& tile)
{
    // 2c9e:0c10: a wall's piece of rock (bit 7: mirrored); 13 is the
    // plain one, the others one of two by the column
    const uint8_t mirrored = (tile.byte4() & 0x80) ? 1 : 0;
    int shape = tile.mod.low & 0xf;
    if (shape != 0xd)
        shape = program_.word((tile.col % 2 == 0 ? kEvenColumn : kOddColumn) + shape * 2);
    switch (tile.layer) {
    case 0:
        addBack(0, 10, tile.row, tile.col, mirrored + 0x40, 0xb);
        break;
    case 1:
        if (shape != 0xd) {
            setPieceWord(0xb, 17, shape + 5);
            addFront3(0, 10, tile.row, tile.col, mirrored + 0x46, 0xb);
        }
        break;
    case 2:
    case 5: {
        auto adder = tile.layer == 2 ? &RoomDrawer::addFront : &RoomDrawer::addBack2;
        setPieceWord(0xb, 9, 0x10);
        setPieceWord(0xb, 11, -7);
        (this->*adder)(0, 10, tile.row, tile.col, mirrored + 0x44, 0xb);
        if (shape != 0xd) {
            setPieceWord(0xb, 9, 1);
            setPieceWord(0xb, 11, shape + 1);
            (this->*adder)(0, 10, tile.row, tile.col, mirrored + 0x42, 0xb);
        }
        break;
    }
    default:
        break;
    }
}

void RoomDrawer::cavernKind14(const Tile& tile)
{
    // 2c9e:0fbc: a floor (or kind 34's, with bit 11) and piece 14 in front
    if (!(tile.byte5() & 8))
        cavernFloor(tile);
    else
        cavernKind34(tile);
    cavernLayerPiece(tile, 0xe);
}

void RoomDrawer::cavernLayerPiece(const Tile& tile, int piece)
{
    // 2c9e:0fe2: the piece in the layer's list (not in layer 0)
    if (tile.layer == 1)
        addFront3(0, 10, tile.row, tile.col, -2, piece);
    else if (tile.layer == 2)
        addFront(0, 10, tile.row, tile.col, -2, piece);
    else if (tile.layer == 5)
        addBack2(0, 10, tile.row, tile.col, -2, piece);
}

void RoomDrawer::cavernKind16(const Tile& tile, int piece)
{
    // 2c9e:01e2 (16) and 023c (17: with what hangs below it)
    if (tile.layer == 0) {
        addBack(0, 10, tile.row, tile.col, -2, piece);
        if (piece == 0x11)
            cavernHanging(tile);
    } else if (tile.layer == 1) {
        addFront3(0, 0, tile.row, tile.col, -2, piece);
        cavernMarks(tile);
        cavernTopThing(tile);
    }
}

void RoomDrawer::cavernHanging(const Tile& tile)
{
    // 2c9e:03e0: what hangs from kind 17, as long as its modifier says (up
    // to 0x2a), only below the row's top
    const Rect saved = clip_;
    if (clipTo({tile.row * 63 + 1, roomRect_.left, roomRect_.bottom, roomRect_.right})) {
        const int b = tile.byte4();
        setPieceWord(0x39, 5, -((b < 0x2a ? b - 0x2a : 0) + 0x39));
        addBack(0, 10, tile.row, tile.col, -2, 0x39);
        // Behind the prince, unless he is in some frames (0xd9-0xe2 at
        // DS:5b3d); no prince yet
        addBack2(0, 10, tile.row, tile.col, -2, 0x39);
    }
    clip_ = saved;
}

void RoomDrawer::cavernKind19(const Tile& tile)
{
    // 2c9e:12a8: a floor with the torch (piece 0x3a); the floor and its
    // piece 0x13 unless the clipping rectangle is wholly inside the flame's
    // (2e76:011c: when the flame alone is drawn again)
    Tile floor = tile;
    floor.mod.low &= 0xfffc;
    const bool inside = insideFlame(tile, kFlame);
    if (tile.layer == 0) {
        if (!inside) {
            cavernFloor(floor);
            addBack(0, 10, tile.row, tile.col, -2, 0x13);
        }
        addBack(0, 10, tile.row, tile.col, tile.byte4() + 0x35, 0x3a);
    } else if (tile.layer == 1 || tile.layer == 2 || (tile.layer == 5 && !inside)) {
        cavernFloor(floor);
    }
}

void RoomDrawer::cavernWall(const Tile& tile)
{
    // 2c9e:0002: a wall (the modifier's low 4 bits: its picture; bit 7:
    // its top)
    const unsigned mod = tile.mod.low;
    int image = int(mod & 0xf) + 0x4a;
    const int top = int(mod & 0xf) / 5;
    if (tile.layer == 1) {
        if ((image != 0x4e && image != 0x53) || tile.col - col_ + 1 != 0)
            addFront3(0, 10, tile.row, tile.col, image, 0x14);
        cavernMarks(tile);
        if (mod & 0x80)
            addFront3(0, 0, tile.row, tile.col, top + 0x58, 0x33);
    } else if (tile.layer == 5) {
        if (image == 0x4e || image == 0x53) {
            image = image == 0x4e ? 0x20 : 0x21;
            addBack2(0, 10, tile.row, tile.col, image, 0x14);
        } else if (!isWallLike(typeRight(tile.row, tile.col))) {
            addBack(0, 10, tile.row, tile.col, top + 0x55, 0x14);
        }
        if (mod & 0x80)
            addBack(0, 10, tile.row, tile.col, top + 0x5a, 0x33);
    }
}

void RoomDrawer::cavernKind23(const Tile& tile, int side)
{
    // 2c9e:080e (23) and 090c (24): the two halves of a pit, a floor with
    // its picture 0x91 in front (in the second pass behind too: only the
    // right half here, the game's first pass draws the whole room) and its
    // bubbles (the left half's are drawn by the right one), unless someone
    // has just fallen in
    const uint8_t* pool = cavernPool(tile.row, tile.col - side);
    if (tile.layer == 0xb) {
        if (side == 1)
            cavernPoolParts(tile, side, pool);
        return;
    }
    Tile floor = tile;
    floor.mod.low = uint16_t((tile.mod.low & 0xff00) + side);
    if (tile.layer == 0 || tile.layer == 1 || tile.layer == 2 || tile.layer == 5)
        cavernFloor(floor);
    const bool shown = pool && ((pool[0] & 0x80) == 0 || (pool[0] & 0x3f) > 2);
    if (tile.layer == 2 && shown)
        addFront(0, 0, tile.row, tile.col, 0x91, 0x17 + side);
    else if (tile.layer == 5 && side == 1 && shown)
        addBack2(0, 0, tile.row, tile.col, 0x91, 0x18);
}

const uint8_t* RoomDrawer::cavernPool(int row, int col) const
{
    // 2bda:0844: the pit whose left half is there, in the room drawn
    if (!pools_)
        return nullptr;
    for (const CavernPool& pool : *pools_)
        if (pool.tilepos == row * 10 + col && pool.room == room_)
            return pool.bytes.data();
    return nullptr;
}

void RoomDrawer::cavernPoolParts(const Tile& tile, int side, const uint8_t* pool)
{
    // 2c9e:0a04: the splash of someone falling in (0x92 + its step); the
    // prince's other way of sinking (0x97 and the pictures of DS:15ea);
    // its bubbles (DS:15f0: the pictures of each kind, + 0x7f) behind its
    // picture 0x90 and in front of it
    if (!pool)
        return;
    const List list = tile.layer == 2 ? List::Front : List::Back;
    auto addPiece = [&](int image) {
        if (list == List::Front)
            addFront(0, 10, tile.row, tile.col, image, 0x17 + side);
        else
            addBack2(0, 10, tile.row, tile.col, image, 0x17 + side);
    };
    const int step = pool[0] & 0x3f;
    const bool other = (pool[0] & 0x40) != 0;
    if ((pool[0] & 0x80) != 0) {
        addPiece(step + 0x92);
        if (step < 3)
            return;
    }
    if (other && step > 5 && step < 0xf)
        addPlaced(list, 10, tile.row, tile.col, 0x97, step + 0x14 - side * 0x20, -8);
    auto word = [&](int at) { return int16_t(pool[at] | pool[at + 1] << 8); };
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < 10; ++i) {
            const int at = 1 + i * 10;
            if (word(at) == 0 || word(at + 8) == pass)
                continue;
            const int pictures = program_.word(0x15f0 + int8_t(pool[at + 3]) * 2);
            const int image = program_.signedByte(pictures + int8_t(pool[at + 2])) + 0x7f;
            addPlaced(list, 10, tile.row, tile.col, image, word(at + 6) - side * 0x20, word(at + 4));
        }
        if (pass == 0) {
            addPiece(0x90);
        } else if (other && step > 0xc && step < 0x18) {
            const int at = 0x15ea + step * 6;
            addPlaced(list, 10, tile.row, tile.col, program_.word(at), program_.word(at + 2) - side * 0x20,
                      program_.word(at + 4));
        }
    }
}

void RoomDrawer::cavernKind33(const Tile& tile, int image, int piece)
{
    // 2c9e:029c (33) and 033e (35): a picture behind (not in the row above),
    // and the piece cut at the row's floor
    if (tile.layer == 0) {
        if (tile.row - row_ + 1 != 0)
            addBack(0, 0, tile.row, tile.col, image, 0);
        const Rect saved = clip_;
        clip_.bottom = tile.row * 63 + 0x42;
        if (clip_.left < clip_.right && clip_.top < clip_.bottom)
            addBack(0, 10, tile.row, tile.col, -2, piece);
        clip_ = saved;
    } else if (tile.layer == 1) {
        cavernTopThing(tile);
    }
}

void RoomDrawer::cavernKind34(const Tile& tile)
{
    // 2c9e:0eb4: piece 0x22, and 0x38 (behind it with a wall on the left;
    // in front with bit 11)
    switch (tile.layer) {
    case 0:
        addBack(0, 0, tile.row, tile.col, -2, 0x22);
        if (isWallLike(typeLeft(tile.row, tile.col)))
            addBack(0, 10, tile.row, tile.col, -2, 0x38);
        break;
    case 1:
        addFront3(0, 0, tile.row, tile.col, -2, 0x22);
        cavernMarks(tile);
        break;
    case 2:
        addFront(0, 10, tile.row, tile.col, -2, 0x22);
        if (tile.byte5() & 8)
            addFront(0, 10, tile.row, tile.col, -2, 0x38);
        break;
    case 5:
        addBack2(0, 10, tile.row, tile.col, -2, 0x22);
        if (tile.byte5() & 8)
            addBack2(0, 10, tile.row, tile.col, -2, 0x38);
        break;
    default:
        break;
    }
}

void RoomDrawer::cavernKind36(const Tile& tile)
{
    // 2c9e:018a: a floor with one of three pictures in front. The original
    // keeps bit 1 (& 0x3f02), but that bit is also the hole's step while it
    // shoots (0-6): the original draws the floor only with the room, at
    // step 0; we draw the room every frame, so the floor is drawn as at
    // rest, not changing while it shoots
    Tile floor = tile;
    floor.mod.low &= 0x3f00;
    cavernFloor(floor);
    if (tile.layer == 1)
        addFront3(0, 10, tile.row, tile.col, program_.word(kKind36 + (tile.byte4() & 0xf) * 2), 0x24);
}

void RoomDrawer::cavernMarks(const Tile& tile)
{
    // 2c9e:0136: marks on the tile below the one drawn (bits 8-10)
    if (tile.row != 2 && tile.row - row_ == -1 && tile.col == col_ && (tile.byte5() & 7) != 0)
        addFront3(0, 10, tile.row, tile.col, (tile.byte5() & 7) + 7, 0x34);
}

void RoomDrawer::cavernTopThing(const Tile& tile)
{
    // 2c9e:1216: a thing on the tile drawn (bits 11-13), standing on its
    // floor
    const int thing = (tile.byte5() & 0x38) >> 3;
    if (tile.col != col_ || tile.row != row_ || thing == 0)
        return;
    setPieceWord(0x3d, 15, program_.word(kThingX + thing * 2));
    const int image = thing + 0x5b;
    setPieceWord(0x3d, 17, pictureHeight(image) - 0x3f);
    addFront3(0, 10, tile.row, tile.col, image, 0x3d);
}

} // namespace pop2dos
