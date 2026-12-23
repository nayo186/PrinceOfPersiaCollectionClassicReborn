// The drawing of a room of Prince of Persia 2 (see room.h)

#include "core/pop2dos/room.h"

#include <algorithm>

namespace pop2dos {

namespace {
// The tile's index in its room from its row (12dc:07d4; row −1 as the game
// counts it, 9 less than a row)
int rowStart(int row)
{
    return row < 0 ? row * 10 + 9 : row * 10;
}
} // namespace

RoomDrawer::RoomDrawer(const Level& level, RoomPictures& pictures, const ProgramData& program)
    : level_(level), pictures_(pictures), program_(program), roomRect_(rectAt(0x097e)), pieces_(pictures.pieces)
{
}

Rect RoomDrawer::rectAt(int offset) const
{
    return {program_.word(offset), program_.word(offset + 2), program_.word(offset + 4), program_.word(offset + 6)};
}

bool RoomDrawer::isWallLike(uint8_t type)
{
    return type == 0x14 || type == 2 || type == 7 || type == 0x19 || type == 0x2b;
}

bool RoomDrawer::isOpen(uint8_t type)
{
    return type == 0 || type == 9 || type == 0x21 || type == 0x23 || type == 0x1b || type == 0x25;
}

void RoomDrawer::draw(int room, Canvas& canvas)
{
    // 1e78:0430 with 1790:0002: the lists emptied, the tiles drawn
    pieces_ = pictures_.pieces;
    back_.clear();
    front_.clear();
    clip_ = roomRect_;
    room_ = uint8_t(room);
    neighbours();
    // 14b3:027a, 02be: its own pictures, if a tile says so
    hasCust_ = false;
    for (int i = 0; i < Level::kTiles && !hasCust_; ++i)
        hasCust_ = (level_.modifier(room, i).low & 0xc000) != 0;
    if (hasCust_)
        hasCust_ = pictures_.area && loadCustRoom(*pictures_.area, room, cust_);
    // 2bda:0380: the desert's room 1 (CUST 6), the carving of its door and
    // its mark as the game chose them
    if (hasCust_ && cust_.id == 6 && level_.area() == Area::Desert && sand_.variant != 2 &&
        cust_.pictures.size() > 16) {
        cust_.pictures[15].picture = 0xf + sand_.variant;
        cust_.pictures[16].picture = 0x12 + sand_.variant;
    }
    // 14b3:0398: each picture's part shown, moved to its corner and inside
    // it (all of it if none); nothing if outside
    for (CustPicture& picture : cust_.pictures) {
        if (!hasCust_ || picture.picture < 0)
            break;
        const Rect part = picture.rect;
        custWhole(picture);
        if (part.left < part.right && part.top < part.bottom) {
            const Rect moved = {part.top + picture.y, part.left + picture.x, part.bottom + picture.y,
                                part.right + picture.x};
            if (!intersect(picture.rect, moved, picture.rect))
                picture.rect = {};
        }
    }

    // 1790:0122: rows 2, 1 and 0, each column from the left
    sideColumns();
    for (row_ = 2; row_ >= 0; --row_) {
        rowAbove();
        rowBelow();
        for (col_ = 0; col_ < 10; ++col_) {
            cells();
            drawTile();
        }
    }
    // Then the bottom row of the room above, over the top of the screen
    const uint8_t drawn = room_;
    room_ = up_;
    neighbours();
    down_ = drawn;
    sideColumns();
    row_ = 2;
    rowAbove();
    rowBelow();
    row_ = -1;
    for (col_ = 0; col_ < 10; ++col_) {
        cells();
        drawTile();
    }
    room_ = drawn;
    neighbours();

    // 1790:13c2: the list behind, then the list in front (the people's,
    // between them, has none when the whole room is drawn); in the ruins,
    // the temple and on the rooftops those behind of order 0 first
    // (1790:1ece)
    const Area area = level_.area();
    if (area == Area::Ruins || area == Area::Temple || area == Area::Rooftops)
        std::stable_partition(back_.begin(), back_.end(), [](const Item& item) { return item.order == 0; });
    paint(back_, canvas);
    paint(front_, canvas);
}

void RoomDrawer::drawFrontAgain(int row, int col, const Rect& rect, Canvas& canvas)
{
    // 1790:01e4: the tile's neighbours read as when the room was drawn,
    // then 1790:0858 inside the rectangle marked
    if (row < -1 || row > 2 || col < 0 || col > 9)
        return;
    back_.clear();
    front_.clear();
    row_ = int8_t(row);
    sideColumns();
    rowAbove();
    rowBelow();
    col_ = int8_t(col);
    cells();
    if (level_.area() == Area::Caverns && kidHoldsGate_.bottom > kidHoldsGate_.top) {
        // 3c9e:0774 (OVL4 03d154): the bars of the gate of his tile, or of
        // the one on its left, inside his rectangle below the row's top
        // less 16, 50 higher than when it is drawn
        const int gateCol = typeAt(room_, rowStart(row) + col) == 4 ? col
                            : col > 0 && typeAt(room_, rowStart(row) + col - 1) == 4 ? col - 1
                                                                                     : -1;
        if (gateCol < 0)
            return;
        const Rect below = {row * 63 - 0x10, roomRect_.left, roomRect_.bottom, roomRect_.right};
        if (!intersect(below, kidHoldsGate_, clip_))
            return;
        const int byte4 = level_.modifier(room_, rowStart(row) + gateCol).low & 0xff;
        setPieceWord(0x37, 11, -(std::min(byte4 >> 2, 0x32) + 0x35));
        addFront(0, 10, int8_t(row), int8_t(gateCol), -2, 0x37);
        paint(front_, canvas);
        return;
    }
    if (!intersect(rect, roomRect_, clip_))
        return;
    whole_ = false;
    drawFront();
    whole_ = true;
    paint(front_, canvas);
}

void RoomDrawer::paint(const std::vector<Item>& list, Canvas& canvas)
{
    const Rect canvasClip = canvas.clip;
    for (const Item& item : list) {
        const Shape* shape = item.resource != 0 ? pictures_.sets[4].resource(item.resource, false, item.rows)
                                                : pictures_.sets[item.set].picture(item.image, item.mirrored);
        if (!shape)
            continue;
        canvas.clip = item.rect;
        drawShape(canvas, *shape, item.y, item.x, item.op != 0);
    }
    canvas.clip = canvasClip;
}

void RoomDrawer::neighbours()
{
    upLeft_ = upRight_ = downLeft_ = downRight_ = 0;
    if (room_ == 0) {
        left_ = right_ = up_ = down_ = 0;
        return;
    }
    pointed_ = room_;
    left_ = uint8_t(level_.link(room_, 0));
    right_ = uint8_t(level_.link(room_, 1));
    up_ = uint8_t(level_.link(room_, 2));
    down_ = uint8_t(level_.link(room_, 3));
    if (up_ != 0) {
        upLeft_ = uint8_t(level_.link(up_, 0));
        upRight_ = uint8_t(level_.link(up_, 1));
    } else {
        if (left_ != 0)
            upLeft_ = uint8_t(level_.link(left_, 2));
        if (right_ != 0)
            upRight_ = uint8_t(level_.link(right_, 2));
    }
    if (down_ != 0) {
        downLeft_ = uint8_t(level_.link(down_, 0));
        downRight_ = uint8_t(level_.link(down_, 1));
    } else {
        if (left_ != 0)
            downLeft_ = uint8_t(level_.link(left_, 3));
        if (right_ != 0)
            downRight_ = uint8_t(level_.link(right_, 3));
    }
}

uint8_t RoomDrawer::typeAt(int room, int index) const
{
    const int at = (room - 1) * Level::kTiles + index;
    return at >= 0 ? level_.bytes[size_t(at)] : 0;
}

RoomDrawer::Cell RoomDrawer::cellAt(uint8_t missing, int row, int col, int room)
{
    if (row == -1)
        row = 2;
    if (col == -1)
        return leftColumn_[row];
    if (col == 10)
        return rightColumn_[row];
    Cell cell;
    if (room == 0) {
        // No room: the kind given, with a modifier of the area's
        cell.type = missing;
        const Area area = level_.area();
        if (area == Area::Caverns && (missing == 1 || missing == 0x14) && down_ != 0) {
            if (!isWallLike(typeAt(down_, col))) {
                int k = col & 7;
                if (k == 0)
                    k = 1;
                cell.mod = {uint16_t(k << 8), 0};
            }
        } else if (area == Area::Temple) {
            cell.mod = {0, 9};
        } else if (area == Area::Ruins) {
            cell.mod = {0, 0};
        } else {
            cell.mod = {0, uint16_t((col % 2) << 8 | 9)};
        }
        return cell;
    }
    // The room pointed at (1f9e:0008), not `room`: the game reads there
    const int index = rowStart(row) + col;
    const int at = (pointed_ - 1) * Level::kTiles + index;
    if (at < 0)
        return cell;
    cell.type = level_.bytes[size_t(at)];
    const size_t mod = 0x2f78 - 0x2bb8 + size_t(at) * 4;
    cell.mod = {uint16_t(level_.bytes[mod] | level_.bytes[mod + 1] << 8),
                uint16_t(level_.bytes[mod + 2] | level_.bytes[mod + 3] << 8)};
    return cell;
}

void RoomDrawer::sideColumns()
{
    // 1f9e:08b6: column 9 of the room on the left, column 0 of the one on
    // the right
    const uint8_t missing = room_ != 0 ? 0x14 : 0;
    if (left_ != 0)
        pointed_ = left_;
    for (int row = 0; row < 3; ++row) {
        leftColumn_[row] = cellAt(missing, row, 9, left_);
        leftColumn_[row].mod.low &= 0x3fff;   // no room picture (DS:01ac = 0)
    }
    if (right_ != 0)
        pointed_ = right_;
    for (int row = 0; row < 3; ++row)
        rightColumn_[row] = cellAt(missing, row, 0, right_);
    if (room_ != 0)
        pointed_ = room_;
}

void RoomDrawer::rowAbove()
{
    // 1f9e:01ba: the row above the one drawn (that of the room above for
    // row 0), and the tile before it from the room on the left
    if (row_ == -1)
        return;
    const uint8_t savedDown = down_;
    uint8_t room, before;
    if (row_ == 0) {
        room = up_;
        before = upLeft_;
        down_ = room_;
    } else {
        room = room_;
        before = left_;
    }
    const Area area = level_.area();
    const uint8_t missing = area != Area::Ruins && area != Area::Rooftops ? 1 : 0;
    if (room != 0)
        pointed_ = room;
    for (int k = 1; k < 11; ++k)
        above_[k] = cellAt(missing, row_ - 1, k - 1, room);
    if (before != 0)
        pointed_ = before;
    above_[0] = cellAt(missing, row_ - 1, 9, before);
    if (room_ != 0)
        pointed_ = room_;
    down_ = savedDown;
}

void RoomDrawer::rowBelow()
{
    // 1f9e:02fe: the row below (that of the room below for row 2)
    uint8_t room, before;
    int row;
    if (row_ == 2) {
        room = down_;
        before = downLeft_;
        row = 0;
    } else {
        room = room_;
        before = left_;
        row = row_ + 1;
    }
    if (room != 0)
        pointed_ = room;
    for (int k = 1; k < 11; ++k)
        below_[k] = cellAt(0, row, k - 1, room);
    if (before != 0)
        pointed_ = before;
    below_[0] = cellAt(room != 0 ? 0x14 : 0, row, 9, before);
    if (room_ != 0)
        pointed_ = room_;
}

void RoomDrawer::cells()
{
    // 1f9e:07d4: the tile drawn and those on its sides; the whole room
    // drawn: the clipping rectangle is the room's
    const Area area = level_.area();
    uint8_t missing = 0x14;
    if (row_ == -1)
        missing = area == Area::Ruins || area == Area::Rooftops ? 0 : 1;
    clip_ = roomRect_;
    cell_ = cellAt(missing, row_, col_, room_);
    leftCell_ = cellAt(missing, row_, col_ - 1, room_);
    rightCell_ = cellAt(missing, row_, col_ + 1, room_);
}

void RoomDrawer::drawTile()
{
    // 1790:01ca: layers 0, 5 and 11, then the one in front
    drawLayer(0);
    drawLayer(5);
    drawLayer(11);
    drawFront();
}

void RoomDrawer::drawLayer(int8_t layer)
{
    // 1790:03dc: the tiles below on the left and below, the one on the
    // left and the tile itself; 1790:0594 says where to begin
    int step;
    const bool sides = (cell_.type != 7 && isWallLike(cell_.type) && leftCell_.type != 7 &&
                        isWallLike(leftCell_.type)) ||
                       (col_ != 0 && row_ != 2);
    if (sides)
        step = 3;
    else if ((col_ != 0 || row_ == 2) && !(hasCust_ && row_ == 2 && cust_.id != 0x1f))
        step = 0;
    else
        step = 2;
    clip_ = roomRect_;
    for (; step < 4; ++step) {
        Tile tile;
        tile.layer = layer;
        Cell cell;
        if (step == 0) {
            tile.col = int8_t(col_ - 1);
            tile.row = int8_t(row_ + 1);
            cell = below_[col_];
            const Area area = level_.area();
            if (col_ != 0 && col_ != 9 && area != Area::Caverns && cell.type != 4 && level_.number() != 13 &&
                (area != Area::Temple || (cell.type != 0x13 && cell.type != 9)))
                step = 2;
        } else if (step == 1) {
            tile.row = int8_t(row_ + 1);
            tile.col = col_;
            cell = below_[col_ + 1];
            if (isWallLike(cell.type)) {
                ++step;
                tile.col = int8_t(col_ - 1);
                tile.row = row_;
                cell = leftCell_;
            }
        } else if (step == 2) {
            tile.col = int8_t(col_ - 1);
            tile.row = row_;
            cell = leftCell_;
        } else {
            // 1790:0624: the room's own pictures behind, before the first
            // tile (the level's own pieces: not yet)
            if ((layer == 0 || layer == 5) && col_ == 0 && row_ == 2 && hasCust_)
                addCust(layer);
            tile.col = col_;
            tile.row = row_;
            cell = cell_;
        }
        tile.type = cell.type;
        tile.mod = cell.mod;
        if (custLayer(cell.mod, layer))
            drawKind(tile);
    }
}

void RoomDrawer::drawFront()
{
    // 1790:0858: in front, the tile on the left, the tile itself and the
    // one above; when the whole room is drawn (DS:610e), the left one only
    // in column 0 and the one above only in the caverns
    const bool whole = whole_ && col_ != 0;
    int step = whole ? 1 : 0;
    const bool skipAbove = whole && level_.area() != Area::Caverns;
    do {
        Tile tile;
        tile.layer = 1;
        Cell cell;
        if (step == 0) {
            tile.col = int8_t(col_ - 1);
            tile.row = row_;
            cell = leftCell_;
        } else if (step == 1) {
            tile.col = col_;
            tile.row = row_;
            cell = cell_;
            if (skipAbove)
                step = 2;
        } else {
            tile.row = int8_t(row_ - 1);
            tile.col = col_;
            cell = above_[col_ + 1];
        }
        tile.type = cell.type;
        tile.mod = cell.mod;
        if (custLayer(cell.mod, 1))
            drawKind(tile);
        ++step;
    } while (step < 3 && (step < 2 || row_ != -1));
    // 1790:0624: the room's own pictures in front: after the last tile, or
    // each time when only part of the room is drawn again (inside it)
    if (hasCust_ && (!whole_ || (col_ == 9 && row_ == 0)))
        addCust(1);
}

bool RoomDrawer::custLayer(const Modifier& mod, int layer) const
{
    const int own = mod.low >> 14;
    if (!hasCust_ || own == 0)
        return true;
    if (layer == 1)
        return own != 3;
    return own == layer || (own == 2 && layer == 5);
}

void RoomDrawer::addCust(int layer)
{
    for (const CustPicture& picture : cust_.pictures)
        addCustPicture(picture, layer);
}

void RoomDrawer::addCustPicture(const CustPicture& picture, int layer)
{
    // 1790:0712; on the rooftops (but in the harbour, where only the
    // splash would) pictures 0x16, 0x17, 0x23 and 0x48 in front go behind
    // the prince in the air near them (3bda:0000)
    if (picture.picture < 0 || picture.layer != layer)
        return;
    bool behind = layer == 0 || layer == 5 || layer == 11;
    if (!behind && level_.area() == Area::Rooftops && room_ != 0x13 && room_ != 0x10 && room_ != 0xf &&
        (picture.picture == 0x23 || picture.picture == 0x16 || picture.picture == 0x48 || picture.picture == 0x17)) {
        Rect common;
        behind = intersect(picture.rect, kidInAir_, common);
    }
    std::vector<Item>& items = behind ? back_ : front_;
    if (items.size() >= (&items == &back_ ? 130u : 100u))
        return;
    Item item;
    item.set = 4;
    item.resource = cust_.first + picture.picture;
    item.rows = custRows(picture.picture);
    item.y = picture.y;
    item.x = picture.x;
    item.op = picture.op;
    item.order = picture.kind;
    if (!intersect(clip_, picture.rect, item.rect))
        return;
    items.push_back(item);
}

const Shape* RoomDrawer::custShape(int index) const
{
    if (!hasCust_ || index < 0 || index >= int(cust_.pictures.size()) || cust_.pictures[size_t(index)].picture < 0)
        return nullptr;
    return pictures_.sets[4].resource(cust_.first + cust_.pictures[size_t(index)].picture, false,
                                      custRows(cust_.pictures[size_t(index)].picture));
}

uint16_t RoomDrawer::custRows(int picture) const
{
    // 2fcd:0510: level 13's flame room (CUST 0x20) loads the pictures of
    // its entries 0xb-0x26 in palette row 14 (the room's own colours there)
    if (!hasCust_ || cust_.id != 0x20)
        return 0;
    for (size_t i = 0; i < cust_.pictures.size(); ++i)
        if (cust_.pictures[i].picture == picture)
            return i >= 0xb && i <= 0x26 ? 0x4000 : 0;
    return 0;
}

CustPicture* RoomDrawer::custPicture(int index)
{
    if (!hasCust_ || index < 0 || index >= int(cust_.pictures.size()))
        return nullptr;
    return &cust_.pictures[size_t(index)];
}

void RoomDrawer::addCustAtTile(const Tile& tile, CustPicture picture)
{
    // 14b3:0108: three rows of 63 lines, columns of 32 pixels
    moveCust(picture, (tile.row + 1) * 63, tile.col * 32);
    picture.layer = uint8_t(tile.layer);
    addCustPicture(picture, tile.layer);
}

void RoomDrawer::moveCust(CustPicture& picture, int dy, int dx)
{
    picture.y += dy;
    picture.x += dx;
    picture.rect = {picture.rect.top + dy, picture.rect.left + dx, picture.rect.bottom + dy,
                    picture.rect.right + dx};
}

void RoomDrawer::custWhole(CustPicture& picture)
{
    const Shape* shape = pictures_.sets[4].resource(cust_.first + picture.picture, false);
    picture.rect = shape ? Rect{picture.y, picture.x, picture.y + shape->height, picture.x + shape->width} : Rect{};
}

void RoomDrawer::drawKind(const Tile& tile)
{
    switch (level_.area()) {
    case Area::Caverns:
        cavernKind(tile);
        break;
    case Area::Ruins:
        ruinKind(tile);
        break;
    case Area::Temple:
        templeKind(tile);
        break;
    case Area::Desert:
        desertKind(tile);
        break;
    case Area::Rooftops:
        rooftopKind(tile);
        break;
    case Area::Final:
        finalKind(tile);
        break;
    default:
        break;
    }
}

uint8_t RoomDrawer::typeUp(int row, int col) const
{
    // 1f9e:04f6: the tile above (row − 1, col)
    uint8_t room;
    if (row < 1) {
        room = up_;
        row = 2;
    } else {
        room = room_;
        row = row - 1;
    }
    if (col < 0) {
        room = room != 0 ? uint8_t(level_.link(room, 0)) : 0;
        col += 10;
    } else if (col > 9) {
        room = room != 0 ? uint8_t(level_.link(room, 1)) : 0;
        col -= 10;
    }
    return room == 0 ? 1 : typeAt(room, rowStart(row) + col);
}

uint8_t RoomDrawer::typeUpRight(int row, int col) const
{
    // 1f9e:0584: the tile above on the right (row − 1, col + 1)
    uint8_t room;
    if (row < 1) {
        room = up_;
        row = 2;
    } else {
        room = room_;
        row = row - 1;
    }
    if (col < -1) {
        room = room != 0 ? uint8_t(level_.link(room, 0)) : 0;
        col += 9;
    } else if (col < 9) {
        col += 1;
    } else {
        room = room != 0 ? uint8_t(level_.link(room, 1)) : 0;
        col -= 9;
    }
    return room == 0 ? 1 : typeAt(room, rowStart(row) + col);
}

uint8_t RoomDrawer::typeLeft(int row, int col) const
{
    // 1f9e:06ba: the tile on the left (row, col − 1)
    uint8_t room;
    if (col == 0) {
        room = row == -1 && row_ == -1 ? upLeft_ : left_;
        col = 9;
    } else {
        room = row == 0 && row_ == -1 ? down_ : room_;
        col -= 1;
    }
    return room == 0 ? 0x14 : typeAt(room, rowStart(row) + col);
}

uint8_t RoomDrawer::typeRight(int row, int col) const
{
    // 1f9e:0738: the tile on the right (row, col + 1)
    uint8_t room;
    if (col == 9) {
        room = row == -1 && row_ == -1 ? upRight_ : right_;
        col = 0;
    } else {
        room = row == 0 && row_ == -1 ? down_ : room_;
        col += 1;
    }
    if (row == 3) {
        room = room == right_ ? downRight_ : down_;
        row = 0;
    }
    return room == 0 ? 0x14 : typeAt(room, rowStart(row) + col);
}

uint8_t RoomDrawer::typeDown(int row, int col) const
{
    // 1f9e:0618: the tile below (row + 1, col)
    uint8_t room;
    if (row < 2) {
        room = row == 0 && row_ == -1 ? down_ : room_;
        row += 1;
    } else {
        room = down_;
        row = 0;
    }
    if (col < 0) {
        room = room != 0 ? uint8_t(level_.link(room, 0)) : 0;
        col += 10;
    } else if (col > 9) {
        room = room != 0 ? uint8_t(level_.link(room, 1)) : 0;
        col -= 10;
    }
    return room == 0 ? 0x14 : typeAt(room, rowStart(row) + col);
}

bool RoomDrawer::insideFlame(const Tile& tile, int flame) const
{
    // 1f9e:016e: the rectangle moved to the tile, on the screen; 2e76:011c:
    // the clipping rectangle wholly inside it
    Rect moved = rectAt(flame);
    moved.top += tile.row * 63;
    moved.bottom += tile.row * 63;
    moved.left += tile.col * 32;
    moved.right += tile.col * 32;
    Rect shown;
    return intersect(moved, roomRect_, shown) && clip_.top >= shown.top && clip_.left >= shown.left &&
           clip_.bottom <= shown.bottom && clip_.right <= shown.right;
}

int RoomDrawer::pieceWord(int piece, int offset) const
{
    const size_t at = size_t(piece) * 19 + offset;
    if (at + 1 >= pieces_.size())
        return 0;
    return int16_t(pieces_[at] | pieces_[at + 1] << 8);
}

void RoomDrawer::setPieceWord(int piece, int offset, int value)
{
    const size_t at = size_t(piece) * 19 + offset;
    if (at + 1 >= pieces_.size())
        return;
    pieces_[at] = uint8_t(value);
    pieces_[at + 1] = uint8_t(value >> 8);
}

int RoomDrawer::pictureHeight(int image)
{
    const Shape* shape = pictures_.sets[4].picture(image, false);
    return shape ? shape->height : 0;
}

bool RoomDrawer::add(List list, uint8_t set, int part, uint8_t mirrored, uint8_t op, int row, int col, int image,
                     int piece)
{
    std::vector<Item>& items = list == List::Back ? back_ : front_;
    if (items.size() >= (list == List::Back ? 130u : 100u))
        return false;
    // 1170:0008: the piece's picture and where (its part: picture, x, y),
    // unless another picture is given; at the column and above the row's
    // floor
    const int at = 1 + part * 6;
    Item item;
    item.image = pieceWord(piece, at);
    item.x = pieceWord(piece, at + 2);
    item.y = pieceWord(piece, at + 4);
    if (image != -2)
        item.image = image;
    const Shape* shape = pictures_.sets[set].picture(item.image, false);
    if (!shape)
        return false;
    item.y += rowFloor(int8_t(row)) - shape->height;
    item.x += columnX(int8_t(col));
    if (!intersect({item.y, item.x, item.y + shape->height, item.x + shape->width}, clip_, item.rect))
        return false;
    item.set = set;
    item.op = op;
    item.mirrored = mirrored != 0;
    if (size_t(piece) * 19 < pieces_.size())
        item.order = pieces_[size_t(piece) * 19];
    items.push_back(item);
    return true;
}

bool RoomDrawer::addPlaced(List list, uint8_t op, int row, int col, int image, int dx, int dy)
{
    std::vector<Item>& items = list == List::Back ? back_ : front_;
    if (items.size() >= (list == List::Back ? 130u : 100u))
        return false;
    const Shape* shape = pictures_.sets[4].picture(image, false);
    if (!shape)
        return false;
    Item item;
    item.image = image;
    item.x = dx + columnX(int8_t(col));
    item.y = dy + rowFloor(int8_t(row)) - shape->height;
    if (!intersect({item.y, item.x, item.y + shape->height, item.x + shape->width}, clip_, item.rect))
        return false;
    item.set = 4;
    item.op = op;
    items.push_back(item);
    return true;
}

bool RoomDrawer::addBack(uint8_t mirrored, uint8_t op, int row, int col, int image, int piece)
{
    return add(List::Back, 4, 0, mirrored, op, row, col, image, piece);
}

bool RoomDrawer::addBack2(uint8_t mirrored, uint8_t op, int row, int col, int image, int piece)
{
    if (image == 0)
        return false;
    return add(List::Back, 4, 1, mirrored, op, row, col, image, piece);
}

bool RoomDrawer::addFront(uint8_t mirrored, uint8_t op, int row, int col, int image, int piece)
{
    return add(List::Front, 4, 1, mirrored, op, row, col, image, piece);
}

bool RoomDrawer::addFront3(uint8_t mirrored, uint8_t op, int row, int col, int image, int piece)
{
    const uint8_t set = piece == 10 || piece == 0x3c ? 1 : piece == 0x16 ? 0 : 4;
    return add(List::Front, set, 2, mirrored, op, row, col, image, piece);
}

void RoomDrawer::drawLooseFloor(const Tile& tile)
{
    // 1790:2394 (kind 10 in every area): the area's floor, then in front
    // the thing on it (the things' set) and what it holds
    Tile floor = tile;
    floor.type = 1;
    floor.mod.low &= 0xff00;
    drawKind(floor);
    if (tile.layer != 1)
        return;
    const unsigned kind = tile.mod.low & 0xe0;
    const int lying = kind < 0xa0 && kind > 0x3f ? 1 : 0;
    addFront3(0, 10, tile.row, tile.col, lying + 1, 10);
    unsigned held = tile.mod.low & 0x1f;
    if (kind != 0 && held != 0x1c && (held < 10 || held > 13) && int(held) - 14 < 10) {
        // 1790:24b4: how it is drawn
        const uint8_t op = kind == 0xa0 ? 0xee : kind == 0x20 || kind == 0x40 ? 0xea : 0xec;
        const uint8_t mirrored = held > 13 ? 1 : 0;
        if (mirrored)
            held -= 14;
        setPieceWord(0x3c, 17, (lying == 0 ? 3 : 0) - 0x11);
        addFront3(mirrored, op, tile.row, tile.col, int(held) + 3, 0x3c);
        addFront3(mirrored, uint8_t(op + 1), tile.row, tile.col, int(held) + 0xd, 0x3c);
    }
}

} // namespace pop2dos
