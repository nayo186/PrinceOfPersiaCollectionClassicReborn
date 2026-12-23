// The tiles that place the room's own pictures (custRoom.h) instead of
// drawing pieces: all of the desert's (overlay 3, the table at DS:14a2), the
// rooftops' (overlay 2, DS:13f8) and the final level's (overlay 8, DS:1ad8),
// and a few of the caverns' and the temple's (overlays 11-13). Most do it
// in layer 11, with the tile's modifier saying which picture or where.

#include "core/pop2dos/room.h"

namespace pop2dos {

namespace {
// The program's tables (DS): the final level's pictures by the modifier
// (1a64), the pieces of rooms 6 (1a69: which; 1a72: where, y and x; 1a96:
// layer) and 7-8 (1a9f, 1aaa, 1ace), the temple's (1cc2), the caverns'
// heights by column (1c87)
constexpr int kFinal31 = 0x1a64;
constexpr int kTemple43 = 0x1cc2;
constexpr int kCavern44 = 0x1c87;
} // namespace

void RoomDrawer::desertKind(const Tile& tile)
{
    switch (tile.type) {
    case 4: desertKind4(tile); break;
    case 28:
    case 29:
        // 2bda:071a, 068e: picture 1-8 (modifier bits 1-3) over the whole room
        if (tile.layer == 11) {
            const Rect clip = clip_;
            clip_ = roomRect_;
            if (CustPicture* picture = custPicture(((tile.mod.low >> 1) & 7) + 1))
                addCustPicture(*picture, 11);
            clip_ = clip;
        }
        break;
    case 30:
        // 2bda:0872: picture 4 + (bits 0-3) at the tile; up past 7, the
        // spot with the mark (two columns right of DS:2b6a) shows picture
        // 16 too
        if (tile.layer == 11 || tile.layer == 2) {
            const int which = tile.mod.low & 0xf;
            if (which != 0) {
                if (const CustPicture* picture = custPicture(which + 4))
                    addCustAtTile(tile, *picture);
                if (which > 7 && tile.col - sand_.target == 2)
                    if (const CustPicture* picture = custPicture(0x10))
                        addCustAtTile(tile, *picture);
            }
        }
        break;
    default: break;
    }
}

void RoomDrawer::desertKind4(const Tile& tile)
{
    // 2bda:05c2: pictures 2 and 15 slide left as bits 0-4 grow, behind
    // their part shown
    if (tile.layer != 11)
        return;
    const int shift = tile.byte4() & 0x1f;
    CustPicture* first = custPicture(2);
    CustPicture* second = custPicture(15);
    if (!first || !second)
        return;
    first->x = (4 - shift) * 2;
    second->x = 0x1b - shift * 2;
    second->rect.left = 0;
    addCustPicture(*first, 11);
    addCustPicture(*second, 11);
}

void RoomDrawer::rooftopKind(const Tile& tile)
{
    switch (tile.type) {
    case 37: rooftopKind37(tile); break;
    case 38: rooftopKind38(tile); break;
    case 39:
        // 2bda:05ce: picture 31 + the modifier over the whole room (then a
        // sound of the boat: not here)
        if (tile.layer == 11 && tile.mod.low < 0xb) {
            const Rect clip = clip_;
            clip_ = roomRect_;
            if (CustPicture* picture = custPicture((tile.byte4() + 0x1f) & 0xff))
                addCustPicture(*picture, 11);
            clip_ = clip;
        }
        break;
    default: break;
    }
}

void RoomDrawer::rooftopKind37(Tile tile)
{
    // 2bda:073c: picture 25 + (bits 1-3) at the tile behind, then again
    // lower and to the left in front (behind while the prince is there: not
    // here)
    if (tile.layer != 11 && tile.layer != 0)
        return;
    const CustPicture* picture = custPicture(((tile.mod.low >> 1) & 7) + 0x19);
    if (!picture)
        return;
    tile.layer = 0;
    addCustAtTile(tile, *picture);
    CustPicture moved = *picture;
    moveCust(moved, (tile.row + 1) * 63, tile.col * 32);
    moveCust(moved, 12, -30);
    tile.layer = 1;
    addCustAtTile(tile, moved);
}

void RoomDrawer::rooftopKind38(const Tile& tile)
{
    // 2bda:0976: pictures 19 and 20 and one of 21-24 move left as the
    // modifier grows (up to 176), all of them shown
    if (tile.layer != 11 || tile.mod.low > 0xb0)
        return;
    const int shift = tile.mod.low;
    const Rect clip = clip_;
    clip_ = roomRect_;
    if (CustPicture* picture = custPicture(0x13)) {
        picture->x = -shift;
        custWhole(*picture);
        addCustPicture(*picture, 11);
    }
    if (CustPicture* picture = custPicture(0x14)) {
        picture->x = 0x2d - shift;
        custWhole(*picture);
        picture->layer = 1;
        addCustPicture(*picture, 1);
        picture->layer = 11;
    }
    if (CustPicture* picture = custPicture((shift & 3) + 0x15)) {
        picture->x = -shift;
        custWhole(*picture);
        addCustPicture(*picture, 11);
    }
    clip_ = clip;
}

void RoomDrawer::finalKind(const Tile& tile)
{
    switch (tile.type) {
    case 0:
    case 1:
    case 20:
        // 2bda:0000: in rooms 6-8, a piece where bit 12 says
        if ((tile.byte5() & 0x10) != 0) {
            if (room_ == 6)
                finalPiece(tile, 0x1a69, 4, 0x1a72, 0x1a96);
            else if (room_ == 7 || room_ == 8)
                finalPiece(tile, 0x1a9f, 2, 0x1aaa, 0x1ace);
        }
        break;
    case 31: finalKind31(tile); break;
    case 40:
        // 2bda:16d8: the spider's eye, the picture 6 + bits 0-2 of the
        // modifier, 6 more columns to the left
        if (tile.layer == 11) {
            const Rect clip = clip_;
            clip_.left -= 6;
            if (CustPicture* picture = custPicture((tile.byte4() & 7) + 6))
                addCustPicture(*picture, 11);
            clip_ = clip;
        }
        break;
    case 41: finalPiece(tile, 0x1a69, 4, 0x1a72, 0x1a96); break;   // 2bda:1898
    case 42: finalPiece(tile, 0x1a9f, 2, 0x1aaa, 0x1ace); break;   // 2bda:1aca
    default: break;
    }
}

void RoomDrawer::finalKind31(const Tile& tile)
{
    // 2bda:15e8: one of six pictures by bits 0-3 (in the second pass, 5-10)
    const int which = tile.mod.low & 0xf;
    if (tile.layer == 11 && which < 6)
        if (CustPicture* picture = custPicture(program_.byte(kFinal31 + which)))
            addCustPicture(*picture, 11);
}

void RoomDrawer::finalPiece(const Tile& tile, int pictures, int add, int places, int layers)
{
    // In front, with bit 11: the picture of bits 4-10 (from table
    // `pictures`, plus `add`) at the place and in the layer of bits 0-3
    if (tile.layer != 1 || (tile.byte5() & 8) == 0)
        return;
    const int which = (tile.mod.low & 0x7f0) >> 4;
    if (which < 1)
        return;
    const CustPicture* found = custPicture((program_.byte(pictures + which) + add) & 0xff);
    if (!found)
        return;
    const int place = tile.byte4() & 0xf;
    CustPicture picture = *found;
    picture.y = program_.word(places + place * 4);
    picture.x = program_.word(places + place * 4 + 2);
    // (its part shown is kept from where it was, at 0, 0)
    picture.rect = {picture.rect.top + picture.y, picture.rect.left + picture.x, picture.rect.bottom + picture.y,
                    picture.rect.right + picture.x};
    picture.layer = program_.byte(layers + place);
    addCustPicture(picture, picture.layer);
}

void RoomDrawer::cavernKind18(const Tile& tile)
{
    // 2fcd:012a (level 5's room 3): the flying carpet lying on the floor,
    // behind (SHAP 25303 of the area, in palette row 2, at 176, 85), until
    // the prince sits on it (the tile goes then)
    if (tile.layer != 0 || level_.number() != 5 || room_ != 3)
        return;
    // (2fcd:002a: loaded with the prince's set's rows (DS:60ea) and row 2:
    // his colours and its own)
    const uint16_t rows = uint16_t(pictures_.sets[2].rows() | 0x0004);
    const Shape* shape = pictures_.sets[4].resource(25303, false, rows);
    if (!shape || back_.size() >= 130)
        return;
    Item item;
    item.set = 4;
    item.resource = 25303;
    item.rows = rows;
    item.y = 176;
    item.x = 85;
    item.op = 0xa;
    if (intersect(clip_, Rect{item.y, item.x, item.y + shape->height, item.x + shape->width}, item.rect))
        back_.push_back(item);
}

void RoomDrawer::cavernKind27(const Tile& tile)
{
    // 2fcd:06ee (level 5's room 3): the hatch in the ceiling, its picture
    // 2 + its state (bits 0-2 of the modifier: 0 shut, 3 open)
    if (tile.layer == 11 && tile.col == col_)
        if (CustPicture* picture = custPicture((tile.byte4() & 7) + 2))
            addCustPicture(*picture, 11);
}

void RoomDrawer::cavernKind44(const Tile& tile)
{
    // 2fcd:0610: picture 3 + (bits 0-3) at the tile, raised or lowered by
    // its column
    if (tile.layer != 5 && tile.layer != 2)
        return;
    const CustPicture* found = custPicture((tile.byte4() & 0xf) + 3);
    if (!found)
        return;
    CustPicture picture = *found;
    moveCust(picture, program_.signedByte(kCavern44 + tile.col), 0);
    addCustAtTile(tile, picture);
}

void RoomDrawer::templeKind43(const Tile& tile)
{
    // 2fcd:0486: with bit 7, the picture of the table in front; without,
    // picture 0xb + the modifier behind; over the whole room
    if (tile.layer != 11)
        return;
    const Rect clip = clip_;
    clip_ = roomRect_;
    const int value = tile.mod.low;
    if ((value & 0x80) != 0) {
        if (CustPicture* picture = custPicture(program_.byte(kTemple43 + (value & 0xff7f)))) {
            picture->layer = 1;
            addCustPicture(*picture, 1);
            picture->layer = 11;
        }
    } else if (CustPicture* picture = custPicture((value + 0xb) & 0xff)) {
        addCustPicture(*picture, 11);
    }
    clip_ = clip;
}

} // namespace pop2dos
