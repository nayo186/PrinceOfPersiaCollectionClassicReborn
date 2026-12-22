// A frame of the FM Towns game (see playDraw.h)

#include "core/pop1towns/playDraw.h"

#include <algorithm>
#include <cmath>

#include "core/pop1towns/level.h"
#include "core/pop1towns/ownFonts.h"

namespace pop1towns {

namespace {
// MAIN.COM's tables
constexpr uint16_t kFlameImages = 0xb660;    // a flame's frame: its picture + 1
constexpr uint16_t kKindOrder = 0x5aaf;      // a kind's place among the objects
constexpr uint16_t kSwords = 0xc9a2;         // 3 bytes a sword's frame: picture, dx, dy
constexpr uint16_t kSpikeImages = 0x5f41;
constexpr uint16_t kChomperImages = 0x5fd9;  // a slicer's picture by how far it is shut
constexpr uint16_t kTableOf = 0x5bd2;        // the table of a character's frame, by 3 of its bits
constexpr uint16_t kSpikeFronts = 0x62b1;
constexpr uint16_t kChomperFronts = 0x62f1;
constexpr uint16_t kFullLife = 0xb27a;       // the lives: 3 bytes x 24 rows, 3 planes and a mask
constexpr uint16_t kEmptyLife = 0xb39a;
constexpr uint16_t kGuardLife = 0xb4ba;
constexpr int kLifeRow = 0x7580 / kRowBytes;
constexpr int kLifeRows = 24;
constexpr int kLifeBytes = 3;
constexpr int kTileBytes = 0x80;
constexpr int kTileMaskBytes = 0x20;
constexpr int kCellRows = 16;
constexpr int kPlayWidth = 0xa0;             // in steps of 4 pixels
constexpr int kPlayHeight = 0x190;           // rows
constexpr uint16_t kNoKind = 0xffff;
} // namespace

Page& PlayDraw::page()
{
    if (target_ != nullptr)
        return *target_;
    return screen_.pages[ram_.b(ram::kWritePage) & 1];
}

void PlayDraw::stos(uint16_t& di, uint16_t value)
{
    ram_.setW(di, value);
    di = uint16_t(di + 2);
}

void PlayDraw::move(int dx, int dy)
{
    ram_.setW(ram::kLeft, uint16_t(ram_.w(ram::kLeft) + dx));
    ram_.setW(ram::kRight, uint16_t(ram_.w(ram::kRight) + dx));
    ram_.setW(ram::kTop, uint16_t(ram_.w(ram::kTop) + dy));
    ram_.setW(ram::kBottom, uint16_t(ram_.w(ram::kBottom) + dy));
}

void PlayDraw::frame(DrawnFrame* kept)
{
    kept_ = kept;
    owners_.clear();
    drawTiles();
    drawFlames();
    if (kept_ != nullptr) {
        kept_->room = ram_.b(ram::kRoom);
        kept_->background = page();
        kept_->entries.clear();
    }
    ram_.setW(ram::kDrawCount, 0);
    ram_.setW(ram::kDrawFirst, ram::kDrawList);
    ram_.setW(ram::kDrawEnd, ram::kDrawList);
    addObjects();
    // Who is drawn first when they stand at the same place (1000:56bc)
    if (ram_.b(0xe6e8) == 0) {
        addCharacter(ram::kKid);
        addCharacter(ram::kGuard);
    } else {
        addCharacter(ram::kGuard);
        addCharacter(ram::kKid);
    }
    drawList();
    Page before;
    if (kept_ != nullptr)
        before = page();
    drawSpikeFronts();
    drawLives();
    drawText();
    if (kept_ != nullptr) {
        // What was drawn after the list: the bits it changed
        kept_->after = page();
        kept_->afterMask.assign(kPageMemory, 0);
        for (size_t p = 0; p < 3; ++p)
            for (size_t k = 0; k < size_t(kPageMemory); ++k)
                kept_->afterMask[k] |= uint8_t(before.planes[p][k] ^ kept_->after.planes[p][k]);
    }
    kept_ = nullptr;
    // 1000:56e9: in a new room the timers start again
    if (ram_.b(0xf260) != 0)
        for (uint16_t at : {uint16_t(0xcdac), uint16_t(0xcdaa), uint16_t(0xcdae), uint16_t(0xcdb0)})
            ram_.setW(at, 0);
}

void PlayDraw::drawTiles()
{
    // 1000:5087: each tile of 16 x 16 behind (1000:808b), then the one in
    // front through its mask (1000:8146)
    Page& to = page();
    for (int row = 0; row < ram::kGridRows; ++row)
        for (int column = 0; column < ram::kGridColumns; ++column) {
            const int cell = row * ram::kGridColumns + column;
            const size_t at = size_t(row) * kCellRows * kRowBytes + size_t(column) * 2;
            const size_t back = size_t(ram_.b(uint16_t(ram::kBackTiles + cell))) * kTileBytes;
            for (size_t p = 0; p < 3; ++p)
                for (size_t y = 0; y < kCellRows; ++y)
                    for (size_t k = 0; k < 2; ++k)
                        to.planes[p][at + y * kRowBytes + k] = ram_.tiles[back + p * 0x20 + y * 2 + k];
            const uint8_t frontTile = ram_.b(uint16_t(ram::kFrontTiles + cell));
            if (frontTile == 0)
                continue;
            const size_t front = size_t(frontTile) * kTileBytes;
            for (size_t p = 0; p < 3; ++p)
                for (size_t y = 0; y < kCellRows; ++y)
                    for (size_t k = 0; k < 2; ++k) {
                        uint8_t& b = to.planes[p][at + y * kRowBytes + k];
                        b = uint8_t((b & ~ram_.tiles[front + 0x60 + y * 2 + k]) | ram_.tiles[front + p * 0x20 + y * 2 + k]);
                    }
        }
}

void PlayDraw::drawFlames()
{
    // 1000:50ee: each torch's flame, its frame changed (1000:5250) when the
    // flames' time has come
    const int count = ram_.w(ram::kFlameCount);
    const int table = ram_.w(ram::kFlameTable);
    const SpriteTable* flames = ram_.table(table);
    for (int k = 0; k < count && k < 30; ++k) {
        const uint16_t si = uint16_t(ram::kFlames + 2 * k);
        if (ram_.b(ram::kFlameTick) != 0) {
            const uint8_t old = ram_.b(uint16_t(si + 1));
            uint8_t next = uint8_t(ram_.random());
            if (next == old || next >= 0x12)
                next = old + 1 < 0x12 ? uint8_t(old + 1) : 0;
            ram_.setB(0xf263, old);
            ram_.setB(uint16_t(si + 1), next);
        }
        // 1000:5114: the tile's place (a row and column of the room); the
        // flame's bottom at the cell row 8 x row + 3, its byte 8 x column + 2
        const int place = ram_.b(si);
        const int row = place / 10;
        const int column = place % 10;
        const int byte = column * 8 + 2;
        const int image = ram_.b(uint16_t(kFlameImages + ram_.b(uint16_t(si + 1)))) - 1;
        const int height = ram_.pictureSize(table, image) >> 8;
        const int top = (row * 8 + 3) * kCellRows - height;
        // 1000:51b8: nothing in front of it, 4 bytes x 32 rows
        for (int y = 0; y < 32; ++y)
            for (int x = 0; x < 4; ++x) {
                const int at = (top + y) * kRowBytes + byte + x;
                if (at >= 0 && at < int(ram_.frontMask.size()))
                    ram_.frontMask[size_t(at)] = 0xff;
            }
        if (flames != nullptr)
            flames->drawAt(page(), ram_.frontMask, image, byte * 2, top, false);
    }
}

void PlayDraw::addObjects()
{
    // 1000:5cb9: each object in use
    const int count = ram_.w(ram::kObjectCount);
    uint16_t si = ram::kObjects;
    for (int k = 0; k < count; ++k) {
        while (ram_.b(si) == 0 && si < 0xefdc)
            si = uint16_t(si + ram::kObjectSize);
        if (si >= 0xefdc)
            return;
        addObject(si);
        si = uint16_t(si + ram::kObjectSize);
    }
}

void PlayDraw::addObject(uint16_t si)
{
    // 1000:5cd9: by kind (the jump table 1000:5d07)
    ram_.setW(ram::kCut, 0);
    const uint8_t type = ram_.b(si);
    ram_.setW(ram::kKind, uint16_t(0xff00 | type));
    if (type == 0 || type > 0x11) {
        ram_.setW(ram::kKind, 0xff01);
        if (type == 0x80)
            addFloor(si, -1);
        return;
    }
    switch (type) {
    case 1: { // 1000:5d53: a floor that shakes, falls and breaks
        const uint8_t state = ram_.b(uint16_t(si + 4));
        int image = 0;
        if (state == 0) {
            if (ram_.b(uint16_t(si + 6)) != 0)
                image = ((ram_.b(uint16_t(si + 7)) >> 1) & 1) + 1;
            image *= 2;
        } else if (state == 1) {
            const uint8_t shake = ram_.b(uint16_t(si + 5));
            image = shake >= 10 ? 0 : 2 * (((shake >> 1) & 1) + 1);
        } else if (state == 0xff) {
            image = 8;
        } else {
            ram_.setW(ram::kKind, 0xff11);
        }
        addFloor(si, image);
        break;
    }
    case 2: // 1000:5dc4: a plate
        addFloor(si, 0);
        break;
    case 3: // 1000:5dc8: the plate that closes
        addFloor(si, 6);
        break;
    case 4:
        addGate(si);
        break;
    case 5:
        addSpikes(si);
        break;
    case 6: // 1000:5f4b, 1000:5f50: the flasks, their picture by the
    case 7: { // tile's modifier (3 as 0)
        lookTile(si);
        int step = (look_ >> 8) & 3;
        if (step == 3)
            step = 0;
        addFlask(si, (type == 6 ? 0x11 : 0xe) + step);
        break;
    }
    case 8: // 1000:5f55: the other flasks
    case 9:
    case 0xa:
        addFlask(si, 0xd);
        break;
    case 0xb:
        addSlicer(si);
        break;
    case 0xc: { // 1000:5fe5: the sword on the floor (a glint when the
                // modifier is under 2)
        lookTile(si);
        const int image = (look_ >> 8) >= 2 ? 0x14 : 0x15;
        if (placeTrap(si, image)) {
            move(0, image == 0x15 ? -0xd : -0x10);
            addEntry(si);
        }
        break;
    }
    case 0xd:
        addMirror(si);
        break;
    case 0xe:
        addExit(si);
        break;
    case 0xf: // 1000:6171: picture 0xc
        if (placeTrap(si, 0xc)) {
            move(2, -8);
            addEntry(si);
        }
        break;
    case 0x11: // 1000:5d29: a flask's bubble, its frame in si+5
        if (placeTrap(si, 0x35 + (ram_.b(uint16_t(si + 5)) & 7))) {
            move(8, 0);
            addEntry(si);
        }
        break;
    default: // 0x10 (1000:5d00): nothing
        break;
    }
}

bool PlayDraw::placeTrap(uint16_t si, int image)
{
    // A picture of the traps' table, placed by the object
    ram_.setW(ram::kImage, uint16_t(image));
    ram_.setW(ram::kSize, ram_.pictureSize(ram_.w(ram::kTrapTable), image));
    return placeObject(si);
}

void PlayDraw::addFlask(uint16_t si, int image)
{
    // 1000:5f6d: not when it was taken (si+6 = 0xff)
    if (ram_.b(uint16_t(si + 6)) == 0xff)
        return;
    if (!placeTrap(si, image))
        return;
    move(0xa, -0x1a);
    addEntry(si);
}

void PlayDraw::addSlicer(uint16_t si)
{
    // 1000:5f96: its picture by how far it is shut (the modifier's low 7
    // bits, at most 5; 6 more with its bit 7: bloody), kept in si+5
    lookTile(si);
    const uint8_t mod = uint8_t(look_ >> 8);
    int step = std::min(mod & 0x7f, 5);
    if (mod & 0x80)
        step += 6;
    ram_.setB(uint16_t(si + 5), uint8_t(step));
    if (!placeTrap(si, int8_t(ram_.b(uint16_t(kChomperImages + step)))))
        return;
    move(1, -8);
    addEntry(si);
}

void PlayDraw::addExit(uint16_t si)
{
    // 1000:60ac: the exit's door (another picture from level 4), cut from
    // below by how far it is up (its tile's modifier); none when all up
    const int traps = ram_.w(ram::kTrapTable);
    const int image = ram_.b(ram::kLevel) >= 4 ? 0x17 : 0x16;
    ram_.setW(ram::kImage, uint16_t(image));
    ram_.setW(ram::kSize, ram_.pictureSize(traps, image));
    lookTile(si);
    uint8_t up = uint8_t((look_ >> 8) >> 1 & 0xfe);
    if (up >= 0x56)
        up = 0x56;
    if (up >= ram_.b(ram::kSize + 1))
        return;
    ram_.setW(ram::kCut, up);
    ram_.setW(ram::kPlaceX, ram_.w(uint16_t(si + 8)));
    ram_.setW(ram::kPlaceY, ram_.w(uint16_t(si + 0xa)));
    const int left = ram_.sw(ram::kLookColumn) * 16 + 0x18;
    ram_.setW(ram::kLeft, uint16_t(left));
    ram_.setW(ram::kRight, uint16_t(left + 2 * ram_.b(ram::kSize)));
    const int top = (ram_.w(ram::kLookRow) & 0xff) * 128;
    ram_.setW(ram::kTop, uint16_t(top));
    ram_.setW(ram::kBottom, uint16_t(top + ram_.b(ram::kSize + 1) - up));
    // 1000:6120: in a neighbour room
    const uint8_t room = ram_.b(uint16_t(si + 1));
    if (room == ram_.b(ram::kRoomLeft)) {
        ram_.setW(ram::kPlaceX, uint16_t(ram_.w(ram::kPlaceX) - 0xa0));
        move(-0xa0, 0);
    }
    if (room == ram_.b(ram::kRoomAbove)) {
        ram_.setW(ram::kPlaceY, uint16_t(ram_.w(ram::kPlaceY) - 0xc0));
        move(0, -0x180);
    }
    if (room == ram_.b(ram::kRoomBelow)) {
        ram_.setW(ram::kPlaceY, uint16_t(ram_.w(ram::kPlaceY) + 0xc0));
        move(0, 0x180);
    }
    if (objectSeen(si, room))
        addEntry(si);
}

void PlayDraw::addMirror(uint16_t si)
{
    // 1000:6018: the mirror, then the kid in it unless it is broken (cda1)
    if (placeTrap(si, 0x34)) {
        move(0, -8);
        addEntry(si);
    }
    if (ram_.b(0xcda1) != 0)
        return;
    const uint16_t kid = ram::kKid;
    ram_.loadFrame(kid);
    // 1000:5b94: the table's number as it leaves ax (with bit 15 from the
    // frame), kept as the entry's table
    const uint8_t b15 = ram_.b(uint16_t(kid + 0x15));
    const int bits = (b15 & 0x80) >> 5 | (ram_.b(uint16_t(kid + 0x16)) & 0xc0) >> 6;
    ram_.setW(ram::kTable, uint16_t((b15 & 0x80) << 8 | ram_.b(uint16_t(kTableOf + bits))));
    // turned the other way
    const int image = (b15 & 0x7f) - 1;
    const uint8_t flip = uint8_t(~ram_.b(uint16_t(kid + 3)) & 0x80);
    ram_.setW(ram::kImage, uint16_t((image & 0xff) | flip << 8));
    ram_.setW(uint16_t(kid + 0x12), ram_.pictureSize(ram_.frameTable(kid), image));
    if (!placeCharacter(kid))
        return;
    setCorners(kid);
    ram_.setW(ram::kKind, kNoKind);
    // 1000:6077: its left and right reflected about the mirror
    const int left = ram_.sw(ram::kLeft);
    const uint16_t right = uint16_t(0x93 - left);
    if (right >= 0x50)
        return;
    const int oldRight = ram_.sw(ram::kRight);
    ram_.setW(ram::kRight, right);
    ram_.setW(ram::kLeft, uint16_t(int16_t(right) - (oldRight - left)));
    if (int16_t(right) <= 0x40)
        return;
    if (uint16_t(ram_.w(ram::kBottom) - 8) >= 0x80)
        return;
    addEntry(si);
}

void PlayDraw::addFloor(uint16_t si, int image)
{
    // 1000:5d99 (a floor) and 1000:5dcb (a plate; image -1: kind 0x80's 0):
    // the plate's table, two pictures (the second in front, kind | 0x80)
    const uint8_t type = ram_.b(si);
    const uint8_t state = ram_.b(uint16_t(si + 4));
    const int plates = ram_.w(ram::kPlateTable);
    if (image < 0)
        image = 0;
    ram_.setW(ram::kImage, uint16_t(image));
    ram_.setW(ram::kSize, ram_.pictureSize(plates, image));
    if (placeObject(si)) {
        if (type == 1) {
            if (image == 8)
                move(0xc, -0x13);
        } else if ((type == 3 && (state & 0x20)) || (state & 0x5f) == 0) {
            move(0, -2);
        }
        addEntry(si);
    }
    // 1000:5df8: the front part
    ram_.setW(ram::kImage, uint16_t(ram_.w(ram::kImage) + 1));
    ram_.setW(ram::kKind, uint16_t(ram_.w(ram::kKind) | 0x80));
    ram_.setW(ram::kSize, ram_.pictureSize(plates, ram_.w(ram::kImage)));
    if (!placeObject(si))
        return;
    if (type == 1) {
        if (state == 0xff)
            move(0, -8);
    } else if ((type == 3 && (state & 0x20)) || (state & 0xdf) == 0) {
        move(0, -2);
    }
    addEntry(si);
}

void PlayDraw::addGate(uint16_t si)
{
    // 1000:5e49: the gate's picture cut by how far it is up (its tile's
    // modifier), placed by its tile
    const int traps = ram_.w(ram::kTrapTable);
    ram_.setW(ram::kImage, 0x18);
    ram_.setW(ram::kSize, ram_.pictureSize(traps, 0x18));
    lookTile(si);
    uint8_t up = uint8_t((look_ >> 8) >> 1 & 0xfe);
    if (up >= 0x5e)
        up = 0x5e;
    if (up >= ram_.b(ram::kSize + 1))
        return;
    ram_.setW(ram::kCut, up);
    ram_.setW(ram::kPlaceX, ram_.w(uint16_t(si + 8)));
    ram_.setW(ram::kPlaceY, ram_.w(uint16_t(si + 0xa)));
    const int left = (ram_.sw(ram::kLookColumn) + 1) * 16;
    ram_.setW(ram::kLeft, uint16_t(left));
    ram_.setW(ram::kRight, uint16_t(left + 2 * ram_.b(ram::kSize)));
    const int top = (ram_.w(ram::kLookRow) & 0xff) * 128 + 0x10;
    ram_.setW(ram::kTop, uint16_t(top));
    ram_.setW(ram::kBottom, uint16_t(top + ram_.b(ram::kSize + 1)));
    // 1000:6120: in a neighbour room
    const uint8_t room = ram_.b(uint16_t(si + 1));
    if (room == ram_.b(ram::kRoomLeft)) {
        ram_.setW(ram::kPlaceX, uint16_t(ram_.w(ram::kPlaceX) - 0xa0));
        move(-0xa0, 0);
    }
    if (room == ram_.b(ram::kRoomAbove)) {
        ram_.setW(ram::kPlaceY, uint16_t(ram_.w(ram::kPlaceY) - 0xc0));
        move(0, -0x180);
    }
    if (room == ram_.b(ram::kRoomBelow)) {
        ram_.setW(ram::kPlaceY, uint16_t(ram_.w(ram::kPlaceY) + 0xc0));
        move(0, 0x180);
    }
    if (objectSeen(si, room))
        addEntry(si);
    // 1000:5eb5: its top over the tile up and to the right, if that one is
    // open (kind & 3 == 0)
    ram_.setW(ram::kLookColumn, uint16_t(ram_.w(ram::kLookColumn) + 1));
    ram_.setW(ram::kLookRow, uint16_t(ram_.w(ram::kLookRow) - 1));
    if (tileAt(ram_) & 3)
        return;
    ram_.setW(ram::kKind, 0xff00);
    ram_.setW(ram::kBottom, ram_.w(ram::kTop));
    int cut = ram_.w(ram::kCut) >> 1;
    ram_.setW(ram::kCut, 0);
    cut = cut >= 0x2e ? cut - 0x23 : int(int8_t(uint8_t(cut % 10))) + 1;
    ram_.setW(ram::kImage, uint16_t(ram_.w(ram::kImage) + cut));
    ram_.setW(ram::kSize, ram_.pictureSize(traps, ram_.w(ram::kImage)));
    ram_.setW(ram::kTop, uint16_t(ram_.w(ram::kBottom) - ram_.b(ram::kSize + 1)));
    if (objectSeen(si, room))
        addEntry(si);
}

void PlayDraw::addSpikes(uint16_t si)
{
    // 1000:5f11: the picture by how far they are out (their modifier)
    if (ram_.b(uint16_t(si + 6)) == 0xff)
        return;
    lookTile(si);
    uint8_t out = uint8_t(look_ >> 8);
    if (out & 0x80)
        out = 5;
    ram_.setB(uint16_t(si + 5), out);
    const int traps = ram_.w(ram::kTrapTable);
    const int image = ram_.b(uint16_t(kSpikeImages + out));
    ram_.setW(ram::kImage, uint16_t(image));
    ram_.setW(ram::kSize, ram_.pictureSize(traps, image));
    if (placeObject(si))
        addEntry(si);
}

void PlayDraw::lookTile(uint16_t si)
{
    ram_.setW(ram::kLookRoom, uint16_t(int16_t(ram_.sb(uint16_t(si + 1)))));
    ram_.setW(ram::kLookColumn, uint16_t(int16_t(ram_.sb(uint16_t(si + 2)))));
    ram_.setW(ram::kLookRow, uint16_t(int16_t(ram_.sb(uint16_t(si + 3)))));
    look_ = tileAt(ram_);
}

bool PlayDraw::placeObject(uint16_t si)
{
    // 1000:6690: the object's place (its x and y in the room it is in, moved
    // into this room's) and corners
    const uint8_t room = ram_.b(uint16_t(si + 1));
    int x = ram_.sw(uint16_t(si + 8));
    if (room == ram_.b(ram::kRoomLeft))
        x -= 0xa0;
    ram_.setW(ram::kPlaceX, uint16_t(x));
    ram_.setW(ram::kLeft, uint16_t(x - 8));
    ram_.setW(ram::kRight, uint16_t(x - 8 + 2 * ram_.b(ram::kSize)));
    int y = ram_.sw(uint16_t(si + 0xa));
    if (room == ram_.b(ram::kRoomAbove))
        y -= 0xc0;
    if (room == ram_.b(ram::kRoomBelow))
        y += 0xc0;
    ram_.setW(ram::kPlaceY, uint16_t(y));
    ram_.setW(ram::kBottom, uint16_t((y + 0xc) * 2));
    ram_.setW(ram::kTop, uint16_t((y + 0xc) * 2 - ram_.b(ram::kSize + 1)));
    return objectSeen(si, room);
}

bool PlayDraw::objectSeen(uint16_t si, uint8_t room)
{
    // 1000:66e0: in this room, or the column or row of a neighbour next to it
    if (room == ram_.b(ram::kRoom))
        return true;
    if (room == ram_.b(ram::kRoomLeft))
        return ram_.b(uint16_t(si + 2)) >= 9;
    if (room == ram_.b(ram::kRoomAbove))
        return ram_.b(uint16_t(si + 3)) >= 2;
    if (room == ram_.b(ram::kRoomBelow))
        return ram_.b(uint16_t(si + 3)) < 1;
    return false;
}

void PlayDraw::addEntry(uint16_t si)
{
    // 1000:6196: an entry of 0x1c bytes, if it is on the screen
    if (ram_.sw(ram::kTop) >= kPlayHeight || ram_.sw(ram::kBottom) <= 0 || ram_.sw(ram::kLeft) >= kPlayWidth ||
        ram_.sw(ram::kRight) <= 0)
        return;
    const uint16_t bx = insertPlace(si);
    uint16_t di = ram_.w(ram::kDrawEnd);
    const uint16_t entry = di;
    stos(di, ram_.w(bx));
    ram_.setW(bx, entry);
    uint16_t table;
    if (ram_.w(ram::kKind) == kNoKind)
        table = ram_.w(ram::kTable);
    else if (ram_.b(si) < 4 || ram_.b(si) == 0x80)
        table = ram_.w(ram::kPlateTable);
    else
        table = ram_.w(ram::kTrapTable);
    stos(di, table);
    stos(di, ram_.w(ram::kImage));
    stos(di, ram_.w(ram::kLeft));
    stos(di, ram_.w(ram::kTop));
    stos(di, ram_.w(ram::kSize));
    stos(di, 0);
    stos(di, ram_.w(ram::kPlaceX));
    stos(di, ram_.w(ram::kPlaceY));
    stos(di, ram_.w(ram::kRight));
    stos(di, ram_.w(ram::kBottom));
    stos(di, ram_.w(ram::kKind));
    stos(di, ram_.w(ram::kCut));
    stos(di, 0);
    ram_.setW(ram::kDrawEnd, di);
    ram_.setW(ram::kDrawCount, uint16_t(ram_.w(ram::kDrawCount) + 1));
}

uint16_t PlayDraw::insertPlace(uint16_t si)
{
    // 1000:59d2: the link after which the new entry goes
    uint16_t bx = ram::kDrawFirst;
    int count = ram_.w(ram::kDrawCount);
    if (count == 0 || ram_.w(ram::kKind) == kNoKind)
        return bx;
    for (; count > 0; --count) {
        const uint16_t di = ram_.w(bx);
        const uint16_t kind = ram_.w(uint16_t(di + 0x16));
        bool after;
        if ((kind >> 8) == ram_.b(ram::kKind + 1))
            after = int16_t(kind) >= 0 || sameKindAfter(di);
        else
            after = otherKindAfter(si, di);
        if (!after)
            return bx;
        bx = di;
    }
    return bx;
}

bool PlayDraw::sameKindAfter(uint16_t di)
{
    // 1000:5a02: two objects: true when the new one goes after `di`
    const uint8_t mine = ram_.b(ram::kKind);
    const uint8_t its = ram_.b(uint16_t(di + 0x16));
    if ((mine ^ its) & 0x80)
        return (mine & 0x80) != 0;
    const auto byPlace = [&]() {
        // 1000:5a8f: by the place's y, then x, then the top
        if (ram_.sw(ram::kPlaceY) < ram_.sw(uint16_t(di + 0x10)))
            return true;
        if (ram_.sw(ram::kPlaceY) != ram_.sw(uint16_t(di + 0x10)))
            return false;
        if (ram_.sw(ram::kPlaceX) < ram_.sw(uint16_t(di + 0xe)))
            return false;
        if (ram_.sw(ram::kPlaceX) != ram_.sw(uint16_t(di + 0xe)))
            return true;
        return ram_.sw(ram::kTop) < ram_.sw(uint16_t(di + 8));
    };
    if (mine & 0x80)
        return byPlace();
    const uint8_t myOrder = ram_.b(uint16_t(kKindOrder + mine));
    const uint8_t itsOrder = ram_.b(uint16_t(kKindOrder + its));
    if (myOrder != itsOrder)
        return itsOrder > myOrder;
    if (mine == 0x11) {
        if (ram_.sw(ram::kLeft) >= ram_.sw(uint16_t(di + 0x12)) || ram_.sw(ram::kRight) <= ram_.sw(uint16_t(di + 6)) ||
            ram_.sw(ram::kTop) >= ram_.sw(uint16_t(di + 0x14)) || ram_.sw(ram::kBottom) <= ram_.sw(uint16_t(di + 8)))
            return true;
    }
    if (mine == 4) {
        if (its >= 4)
            return byPlace();
        if (its != 1)
            return true;
        if (ram_.w(ram::kPlaceY) == ram_.w(uint16_t(di + 0x10)))
            return true;
        return byPlace();
    }
    if (its != 4)
        return byPlace();
    if (mine >= 4)
        return byPlace();
    if (mine != 1)
        return false;
    if (ram_.w(ram::kPlaceY) == ram_.w(uint16_t(di + 0x10)))
        return false;
    return byPlace();
}

bool PlayDraw::otherKindAfter(uint16_t si, uint16_t di)
{
    // 1000:5ac1: a character and an object (or the other way round): true
    // when the new one goes after `di`
    if (ram_.sw(ram::kLeft) >= ram_.sw(uint16_t(di + 0x12)) || ram_.sw(ram::kRight) <= ram_.sw(uint16_t(di + 6)) ||
        ram_.sw(ram::kTop) >= ram_.sw(uint16_t(di + 0x14)) || ram_.sw(ram::kBottom) <= ram_.sw(uint16_t(di + 8)))
        return true;
    if (ram_.w(uint16_t(di + 4)) == 8)
        return true;
    const uint8_t its = ram_.b(uint16_t(di + 0x16));
    const auto overlap = [&]() {
        // 1000:5b41
        if (ram_.sw(ram::kBottom) >= ram_.sw(uint16_t(di + 0x14)))
            return true;
        if (ram_.sw(ram::kLeft) <= ram_.sw(uint16_t(di + 6)))
            return false;
        const int right = ram_.sw(ram::kRight);
        if (right >= ram_.sw(uint16_t(di + 0x12)))
            return true;
        const int middle = (ram_.sw(uint16_t(di + 6)) + ram_.sw(uint16_t(di + 0x12))) >> 1;
        const int past = right - middle;
        if (past < 0)
            return false;
        const int before = middle - ram_.sw(ram::kLeft);
        if (before < 0)
            return true;
        return before < past;
    };
    if (its == 0)
        return overlap();
    if (its & 0x80) {
        if (its == 0xff)
            return true;
        ram_.setW(uint16_t(di + 0x16), uint16_t(ram_.w(uint16_t(di + 0x16)) | 0x40));
        if (ram_.b(uint16_t(si + 0x22)) == 0)
            return false;
        return ram_.w(uint16_t(di + 4)) != 9;
    }
    if (its == 4 || its == 0xd)
        return overlap();
    if (its == 0xe) {
        const uint8_t f = ram_.b(uint16_t(si + 2));
        return !(f >= 0xd9 && f < 0xe5);
    }
    if (its == 0xb) {
        if (ram_.b(uint16_t(si + 0x22)) != 0)
            return !(ram_.sw(ram::kRight) < ram_.sw(uint16_t(di + 0x12)));
        if (ram_.sw(uint16_t(di + 6)) + 0xa < ram_.sw(ram::kRight))
            return true;
        return overlap();
    }
    // 1000:5b72
    if (ram_.sw(ram::kPlaceY) <= ram_.sw(uint16_t(di + 0x10)))
        return true;
    if (ram_.sw(ram::kLeft) - ram_.sw(uint16_t(di + 6)) > 8)
        return true;
    const uint8_t f = ram_.b(uint16_t(si + 2));
    return f >= 0x89 && f < 0x8d;
}

bool PlayDraw::placeCharacter(uint16_t si)
{
    // 1000:5c13: the picture's left and top from the character's place and
    // the frame's dx and dy (si+0x17, si+0x18)
    const int width = ram_.b(uint16_t(si + 0x12));
    const int height = ram_.b(uint16_t(si + 0x13));
    const int dx = ram_.sb(uint16_t(si + 0x17));
    int x = ram_.sw(uint16_t(si + 4));
    if (ram_.b(uint16_t(si + 3)) & 0x80)
        x = x - uint8_t(2 * width - 1) + dx;
    else
        x -= dx;
    ram_.setW(uint16_t(si + 0xe), uint16_t(x));
    const int y = 2 * ram_.sw(uint16_t(si + 6)) - height + 2 * ram_.sb(uint16_t(si + 0x18));
    ram_.setW(uint16_t(si + 0x10), uint16_t(y));
    const int16_t left = int16_t(x);
    const int16_t top = int16_t(y);
    if (left >= kPlayWidth || top >= kPlayHeight)
        return false;
    if (left < 0 && int16_t(left + uint8_t(2 * width - 1)) < 0)
        return false;
    if (top < 0 && int16_t(top + uint8_t(height - 1)) < 0)
        return false;
    return true;
}

void PlayDraw::setCorners(uint16_t si)
{
    // 1000:5bda
    const int left = ram_.sw(uint16_t(si + 0xe));
    ram_.setW(ram::kLeft, uint16_t(left));
    ram_.setW(ram::kRight, uint16_t(left + 2 * ram_.b(uint16_t(si + 0x12))));
    const uint16_t top = ram_.w(uint16_t(si + 0x10));
    ram_.setW(ram::kTop, top);
    ram_.setW(ram::kBottom, uint16_t(top + ram_.b(uint16_t(si + 0x13))));
    ram_.setW(ram::kPlaceX, ram_.w(uint16_t(si + 4)));
    ram_.setW(ram::kPlaceY, ram_.w(uint16_t(si + 6)));
    ram_.setW(ram::kKind, ram_.b(si));
}

void PlayDraw::addCharacter(uint16_t si)
{
    // 1000:5753
    if ((ram_.w(uint16_t(si + 0x1c)) & 0xff) != ram_.b(ram::kRoom))
        return;
    const int frame = ram_.loadFrame(si);
    const uint8_t type = ram_.b(si);
    if (type == 0) {
        if (ram_.b(ram::kHideKid) != 0)
            return;
    } else if ((ram_.b(uint16_t(si + 3)) & 0x7f) == 0x56) {
        return;
    }
    const int table = ram_.frameTable(si);
    ram_.setW(uint16_t(si + 0xa), uint16_t(table));
    if (frame == 0)
        return;
    uint8_t flags = ram_.b(uint16_t(si + 3)) & 0x80;
    if (frame >= 0x8d && frame <= 0x91)
        flags |= 0x20;
    if (frame >= 0xac && frame <= 0xae)
        flags |= 0x40;
    const int image = (ram_.b(uint16_t(si + 0x15)) & 0x7f) - 1;
    if (image < 0)
        return;
    ram_.setW(uint16_t(si + 0xc), uint16_t(image | flags << 8));
    ram_.setW(uint16_t(si + 0x12), ram_.pictureSize(table, image));
    if (!placeCharacter(si)) {
        // 1000:5803: only its sword, as an entry of its own
        setCorners(si);
        const uint16_t bx = insertPlace(si);
        const uint16_t entry = ram_.w(ram::kDrawEnd);
        uint16_t di = entry;
        addSword(si, di);
        if (ram_.w(entry) == 0)
            return;
        stos(di, 0);
        ram_.setW(entry, ram_.w(bx));
        ram_.setW(bx, entry);
        owners_[entry] = {si, true};
        ram_.setW(ram::kDrawEnd, di);
        ram_.setW(ram::kDrawCount, uint16_t(ram_.w(ram::kDrawCount) + 1));
        return;
    }
    setCorners(si);
    const uint16_t bx = insertPlace(si);
    uint16_t di = ram_.w(ram::kDrawEnd);
    const uint16_t entry = di;
    stos(di, ram_.w(bx));
    ram_.setW(bx, entry);
    for (int k = 0; k < 6; ++k)
        stos(di, ram_.w(uint16_t(si + 0xa + 2 * k)));
    stos(di, ram_.w(uint16_t(si + 4)));
    stos(di, ram_.w(uint16_t(si + 6)));
    stos(di, ram_.w(ram::kRight));
    stos(di, ram_.w(ram::kBottom));
    uint16_t kind = type;
    if (type == 2 && ram_.b(uint16_t(si + 0x29)) != 0)
        kind |= 0x80;
    stos(di, kind);
    stos(di, 0);
    owners_[entry] = {si, false};
    addSword(si, di);
    ram_.setW(ram::kDrawEnd, di);
    ram_.setW(ram::kDrawCount, uint16_t(ram_.w(ram::kDrawCount) + 1));
    addGlint(si);
}

void PlayDraw::addSword(uint16_t si, uint16_t& di)
{
    // 1000:582c: the sword of the frame (si+0x16's low 6 bits), as an entry
    // right after: the word at `di` points to it, or is 0
    const int sword = ram_.b(uint16_t(si + 0x16)) & 0x3f;
    const uint16_t from = uint16_t(kSwords + 3 * (sword - 1));
    if (sword == 0 || ram_.b(from) == 0) {
        stos(di, 0);
        return;
    }
    stos(di, di);
    const int table = ram_.w(ram::kKidTables) + 2;
    const int image = ram_.b(from) - 1;
    const uint16_t size = ram_.pictureSize(table, image);
    int x = ram_.sw(uint16_t(si + 0xe));
    const int dx = int8_t(ram_.b(uint16_t(from + 1)));
    if (!(ram_.b(uint16_t(si + 3)) & 0x80))
        x -= dx;
    else
        x = x + dx + 2 * ram_.b(uint16_t(si + 0x12)) - 2 * int8_t(uint8_t(size));
    const int y = 2 * (ram_.sw(uint16_t(si + 6)) + ram_.sb(uint16_t(si + 0x18))) + int8_t(ram_.b(uint16_t(from + 2))) - (size >> 8);
    // kept where the original keeps them (0xf122 to 0xf12b)
    ram_.setW(0xf122, uint16_t(table));
    ram_.setW(0xf124, uint16_t(image));
    ram_.setW(0xf126, size);
    ram_.setW(0xf128, uint16_t(x));
    ram_.setW(0xf12a, uint16_t(y));
    if (int16_t(y) >= kPlayHeight || int16_t(y + (size >> 8)) <= 0 || int16_t(x) >= kPlayWidth ||
        int16_t(x + (size & 0xff)) <= 0) {
        di = uint16_t(di - 2);
        stos(di, 0);
        return;
    }
    stos(di, uint16_t(table));
    stos(di, uint16_t(image | (ram_.b(uint16_t(si + 3)) & 0x80) << 8));
    stos(di, uint16_t(x));
    stos(di, uint16_t(y));
    stos(di, size);
    stos(di, 0);
    stos(di, ram_.w(uint16_t(si + 4)));
    stos(di, ram_.w(uint16_t(si + 6)));
    for (int k = 0; k < 4; ++k)
        stos(di, 0);
}

void PlayDraw::addGlint(uint16_t si)
{
    // 1000:590c: when si+0x2b is set, picture 0x40 of the kid's first table
    // over the middle of the character, once
    if (ram_.b(uint16_t(si + 0x2b)) == 0)
        return;
    ram_.setB(uint16_t(si + 0x2b), 0);
    if (!placeCharacter(si))
        return;
    setCorners(si);
    ram_.setW(ram::kLeft, uint16_t((ram_.sw(ram::kLeft) + ram_.sw(ram::kRight)) >> 1));
    ram_.setW(ram::kTop, uint16_t((ram_.sw(ram::kTop) + ram_.sw(ram::kBottom)) >> 1));
    const int table = ram_.w(ram::kKidTables);
    ram_.setW(ram::kTable, uint16_t(table));
    const uint16_t size = ram_.pictureSize(table, 0x40);
    ram_.setW(ram::kSize, size);
    const int width = size & 0xff;
    const int half = ((size >> 8) + 1) >> 1;
    ram_.setW(ram::kLeft, uint16_t(ram_.w(ram::kLeft) - width));
    ram_.setW(ram::kRight, uint16_t(ram_.w(ram::kLeft) + 2 * width));
    ram_.setW(ram::kTop, uint16_t(ram_.w(ram::kTop) - half));
    ram_.setW(ram::kBottom, uint16_t(ram_.w(ram::kTop) + 2 * half));
    if (ram_.sw(ram::kLeft) >= kPlayWidth || ram_.sw(ram::kRight) <= 0 || ram_.sw(ram::kTop) >= kPlayHeight ||
        ram_.sw(ram::kBottom) <= 0)
        return;
    const uint16_t bx = insertPlace(si);
    uint16_t di = ram_.w(ram::kDrawEnd);
    const uint16_t entry = di;
    stos(di, ram_.w(bx));
    ram_.setW(bx, entry);
    stos(di, ram_.w(ram::kTable));
    stos(di, 0x40);
    stos(di, ram_.w(ram::kLeft));
    stos(di, ram_.w(ram::kTop));
    stos(di, size);
    stos(di, 0);
    stos(di, ram_.w(uint16_t(si + 4)));
    stos(di, ram_.w(uint16_t(si + 6)));
    stos(di, ram_.w(ram::kRight));
    stos(di, ram_.w(ram::kBottom));
    stos(di, 0);
    stos(di, 0);
    stos(di, 0);
    ram_.setW(ram::kDrawEnd, di);
    ram_.setW(ram::kDrawCount, uint16_t(ram_.w(ram::kDrawCount) + 1));
}

void PlayDraw::drawList()
{
    // 1000:670a: each entry, and the sword after its character
    int count = ram_.w(ram::kDrawCount);
    uint16_t si = ram_.w(ram::kDrawFirst);
    const auto keep = [&](uint16_t at, uint16_t owner, bool sword) {
        if (kept_ == nullptr)
            return;
        DrawnFrame::Entry entry;
        for (size_t k = 0; k < entry.bytes.size(); ++k)
            entry.bytes[k] = ram_.b(uint16_t(at + k));
        entry.owner = owner;
        entry.sword = sword;
        kept_->entries.push_back(entry);
    };
    for (; count > 0; --count) {
        const auto owner = owners_.find(si);
        // (an entry that is only a sword: its person's)
        const bool onlySword = owner != owners_.end() && owner->second.second;
        const uint16_t whose = owner != owners_.end() ? owner->second.first : 0;
        keep(si, whose, onlySword);
        drawEntry(si);
        const uint16_t sword = ram_.w(uint16_t(si + 0x1a));
        if (sword != 0) {
            ram_.setW(uint16_t(sword + 0xc), 0xffff);
            keep(sword, whose, true);
            drawEntry(sword);
        }
        si = ram_.w(si);
    }
}

void PlayDraw::drawEntry(uint16_t si)
{
    // 1000:6735: some objects' parts are left out
    const uint16_t kind = ram_.w(uint16_t(si + 0x16));
    const bool shown = int16_t(kind) >= 0 || !(kind & 0x80) || (kind & 0xff) == 0xff || ram_.w(uint16_t(si + 4)) == 9 ||
                       (kind & 0x40);
    if (!shown)
        return;
    maskEntry(si);
    drawPicture(si);
}

void PlayDraw::maskEntry(uint16_t si)
{
    // 1000:68af: which tiles behind stand in front of the picture (3 tile
    // columns x 2 rows around it, into ram::kTileFront), then the mask of
    // each 16 x 16 cell it covers
    if (ram_.w(uint16_t(si + 0x16)) == kNoKind) {
        // 1000:6b62: a fixed window
        for (int y = 0; y < 16; ++y)
            for (int x = 16; x < 40; ++x)
                ram_.frontMask[size_t(y * kRowBytes + x)] = 0;
        for (int y = 16; y < 16 + 0x80; ++y)
            for (int x = 16; x < 40; ++x)
                ram_.frontMask[size_t(y * kRowBytes + x)] = x < 32 ? 0 : 0xff;
        return;
    }
    int depth = ram_.b(uint16_t(si + 0xc));
    // 1000:6758: one room of level 4 when the mirror is passed
    if (depth != 0 && ram_.b(0xf212) != 0 && ram_.b(ram::kLevel) == 4 && ram_.b(ram::kRoom) == 3)
        depth = 0;
    if (depth != 0)
        depth += ram_.w(uint16_t(si + 8)) & 0xf;
    ram_.setW(0xcda8, uint16_t(depth));
    const int y = ram_.sw(uint16_t(si + 8));
    const int band = int16_t(uint16_t(y - 0x10) & 0xff80);
    const int ax = (-(band + 0x10) + 2 * ram_.sw(uint16_t(si + 0x10))) & 0xff;
    const int cx = int16_t(uint16_t(band + 0x80)) >> 3;
    const int bx = (ram_.sw(uint16_t(si + 6)) >> 4) + 3;
    const uint16_t kind = ram_.w(uint16_t(si + 0x16));
    const auto kindAt = [&](int at) { return ram_.b(uint16_t(ram::kTileKinds + at)); };
    const auto set = [&](int at, uint8_t v) { ram_.setB(uint16_t(ram::kTileFront + at), v); };
    const auto inside = [](int column, int row) { return unsigned(column) < 0x10 && unsigned(row) < 0x50; };
    const auto half = [](uint8_t k) { return uint8_t((k >> 1) + (k & 1)); };
    const auto behindAhead = [&](int at) {
        // 1000:6774: a character before a tile that may stand in front
        uint8_t k = kindAt(at);
        const bool low = k & 1;
        k >>= 1;
        if (low) {
            const uint8_t flags = ram_.b(uint16_t(si + 5));
            if (!(flags & 0x40)) {
                if (flags & 0x20)
                    ++k;
                else if (ax >= 0x69)
                    ++k;
            }
        }
        set(at, k);
    };
    const auto wallLeft = [&](int column, int at) {
        return column != 0 && (kindAt(at - 1) & 0xf8) == 0x80;
    };
    // 1000:6795: the tile of the picture's left
    if (inside(bx, cx)) {
        const int at = bx + cx;
        if (int16_t(kind) >= 0)
            behindAhead(at);
        else if ((kind & 0xff) == 0)
            set(at, half(kindAt(at)));
        else
            set(at, 0);
    }
    // 1000:6860: below it
    if (inside(bx, cx + 16))
        set(bx + cx + 16, kindAt(bx + cx + 16) >> 1);
    // 1000:67c2: the next tile
    if (inside(bx + 1, cx)) {
        const int at = bx + 1 + cx;
        if (wallLeft(bx + 1, at)) {
            set(at, 1);
        } else if (int16_t(kind) >= 0) {
            behindAhead(at);
        } else {
            const uint8_t low = kind & 0xff;
            if (low == 0)
                set(at, half(kindAt(at)));
            else if (low == 1 || low == 0x11)
                set(at, ram_.w(uint16_t(si + 4)) == 8 ? kindAt(at) >> 1 : half(kindAt(at)));
            else if (low < 5)
                set(at, half(kindAt(at)));
            else
                set(at, kindAt(at) >> 1);
        }
    }
    // 1000:6879: below the next ones
    const auto lowerNext = [&](int column, int row) {
        if (!inside(column, row))
            return;
        const int at = column + row;
        if (wallLeft(column, at) && ram_.w(0xcda8) == 0)
            set(at, 1);
        else
            set(at, kindAt(at) >> 1);
    };
    lowerNext(bx + 1, cx + 16);
    // 1000:6823: the third tile
    if (inside(bx + 2, cx)) {
        const int at = bx + 2 + cx;
        if (wallLeft(bx + 2, at))
            set(at, 1);
        else if (int16_t(kind) >= 0)
            behindAhead(at);
        else if ((kind & 0xff) == 0)
            set(at, kindAt(at) >> 1);
    }
    lowerNext(bx + 2, cx + 16);
    // The cells
    const int x = ram_.sw(uint16_t(si + 6));
    const int firstColumn = x >> 2;
    const int columns = ((x + 2 * ram_.b(uint16_t(si + 0xa)) + 3) >> 2) - firstColumn;
    const int firstRow = y >> 4;
    const int rows = ((y + ram_.b(uint16_t(si + 0xb)) + 0xf) >> 4) - firstRow;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < columns; ++c)
            maskCell(firstColumn + c, firstRow + r);
        const int next = ram_.w(0xcda8) - 0x10;
        ram_.setW(0xcda8, uint16_t(next < 0 ? 0 : next));
    }
}

void PlayDraw::maskCell(int column, int row)
{
    // 1000:698b: the cell's mask: the tile behind's if it stands in front
    // (its top rows left open by the depth 0xcda8), and the one in front's
    if (unsigned(column) >= ram::kGridColumns || unsigned(row) >= ram::kGridRows)
        return;
    const size_t at = size_t(row) * kCellRows * kRowBytes + size_t(column) * 2;
    const int cell = row * ram::kGridColumns + column;
    const int tile = ((row + 7) & ~7) * 2 + (column >> 2) + 3;
    const size_t back = size_t(ram_.b(uint16_t(ram::kBackTiles + cell))) * kTileMaskBytes;
    int open = kCellRows;
    if (ram_.b(uint16_t(ram::kTileFront + tile)) & 1) {
        const int depth = ram_.w(0xcda8);
        open = depth >= kCellRows ? kCellRows : depth;
    }
    for (int y = 0; y < kCellRows; ++y)
        for (int k = 0; k < 2; ++k)
            ram_.frontMask[at + size_t(y) * kRowBytes + size_t(k)] =
                y < open ? 0xff : ram_.tileMasks[back + size_t(y) * 2 + size_t(k)];
    const uint8_t front = ram_.b(uint16_t(ram::kFrontTiles + cell));
    if (front == 0)
        return;
    for (int y = 0; y < kCellRows; ++y)
        for (int k = 0; k < 2; ++k)
            ram_.frontMask[at + size_t(y) * kRowBytes + size_t(k)] &=
                ram_.tileMasks[size_t(front) * kTileMaskBytes + size_t(y) * 2 + size_t(k)];
}

// ---------------------------------------------------------------- ours

bool PlayDraw::anchor(const DrawnFrame::Entry& entry, double& x, double& y)
{
    const auto w = [&](int at) { return uint16_t(entry.bytes[size_t(at)] | entry.bytes[size_t(at + 1)] << 8); };
    const SpriteTable* table = ram_.table(w(2) & 0x7fff);
    if (table == nullptr)
        return false;
    const uint16_t image = w(4);
    const int cut = int16_t(w(0x18));
    const double middle = table->middle(image & 0xff, (image & 0x8000) != 0, cut);
    if (middle < 0)
        return false;
    x = 4.0 * int16_t(w(6)) + middle;
    y = double(int16_t(w(8)) + entry.bytes[0xb] - cut);
    return true;
}

void PlayDraw::between(const DrawnFrame& from, const DrawnFrame& to, double fraction, Page& target)
{
    // How far each person moves: from where its body is seen on `from` to
    // where it is on `to`, the fraction of the way (not when it turns
    // round, or jumps further than any run or fall: there the original
    // jumps too)
    constexpr double kFarthestAcross = 48;  // pixels
    constexpr double kFarthestDown = 96;    // rows
    std::map<uint16_t, std::pair<int, int>> moves;
    for (const DrawnFrame::Entry& a : from.entries) {
        if (a.owner == 0 || a.sword)
            continue;
        for (const DrawnFrame::Entry& b : to.entries) {
            if (b.owner != a.owner || b.sword)
                continue;
            if (((a.bytes[5] ^ b.bytes[5]) & 0x80) != 0)
                break;
            double ax, ay, bx, by;
            if (!anchor(a, ax, ay) || !anchor(b, bx, by))
                break;
            if (std::abs(bx - ax) > kFarthestAcross || std::abs(by - ay) > kFarthestDown)
                break;
            moves[a.owner] = {int(std::lround((bx - ax) * fraction)), int(std::lround((by - ay) * fraction))};
            break;
        }
    }
    target = from.background;
    target_ = &target;
    // Each entry written over the list's first place and drawn from there
    const uint16_t si = ram::kDrawList;
    for (const DrawnFrame::Entry& entry : from.entries) {
        for (size_t k = 0; k < entry.bytes.size(); ++k)
            ram_.setB(uint16_t(si + k), entry.bytes[k]);
        int pixels = 0;
        const auto move = moves.find(entry.owner);
        if (entry.owner != 0 && move != moves.end()) {
            const int left = 4 * ram_.sw(uint16_t(si + 6)) + move->second.first;
            const int x = left >= 0 ? left / 4 : -((3 - left) / 4);
            pixels = left - 4 * x;
            ram_.setW(uint16_t(si + 6), uint16_t(x));
            ram_.setW(uint16_t(si + 8), uint16_t(ram_.sw(uint16_t(si + 8)) + move->second.second));
        }
        drawEntryMoved(si, pixels);
    }
    // What was drawn after the list
    for (size_t p = 0; p < 3; ++p)
        for (size_t k = 0; k < size_t(kPageMemory) && k < from.afterMask.size(); ++k) {
            const uint8_t m = from.afterMask[k];
            if (m != 0)
                target.planes[p][k] = uint8_t((target.planes[p][k] & ~m) | (from.after.planes[p][k] & m));
        }
    target_ = nullptr;
}

void PlayDraw::drawEntryMoved(uint16_t si, int pixels)
{
    // As drawEntry (1000:6735), the mask a byte wider when the picture
    // reaches into the next one
    const uint16_t kind = ram_.w(uint16_t(si + 0x16));
    const bool shown = int16_t(kind) >= 0 || !(kind & 0x80) || (kind & 0xff) == 0xff || ram_.w(uint16_t(si + 4)) == 9 ||
                       (kind & 0x40);
    if (!shown)
        return;
    const uint8_t width = ram_.b(uint16_t(si + 0xa));
    if (pixels != 0)
        ram_.setB(uint16_t(si + 0xa), uint8_t(width + 1));
    maskEntry(si);
    ram_.setB(uint16_t(si + 0xa), width);
    drawPicture(si, pixels);
}

void PlayDraw::drawPicture(uint16_t si, int pixels)
{
    // 1000:6b9b: the colours (the kid hurt, some guards) and the 9 ways of
    // clipping; the cut only when it is not clipped at a side or the bottom
    const uint16_t kind = ram_.w(uint16_t(si + 0x16));
    SpriteEffect effect = SpriteEffect::None;
    if (kind == 0) {
        const int8_t flash = ram_.sb(ram::kKidFlash);
        if (flash >= 0 && (flash & 1))
            effect = SpriteEffect::Flash;
    } else if (kind == 1) {
        effect = SpriteEffect::Flash;
    } else if (kind == 0x82) {
        effect = SpriteEffect::Guard;
    }
    const int x = ram_.sw(uint16_t(si + 6));
    const int y = ram_.sw(uint16_t(si + 8));
    const int width = ram_.b(uint16_t(si + 0xa));
    const int height = ram_.b(uint16_t(si + 0xb));
    bool clipped = x < 0 || x + 2 * width > kPlayWidth || y + height > kPlayHeight;
    const int cut = clipped ? 0 : ram_.sw(uint16_t(si + 0x18));
    const uint16_t image = ram_.w(uint16_t(si + 4));
    // (1000:7836 doubles the table's number: its bit 15, which the
    // mirror's reflection carries, drops out)
    const SpriteTable* table = ram_.table(ram_.w(uint16_t(si + 2)) & 0x7fff);
    if (table != nullptr)
        table->drawAt(page(), ram_.frontMask, image & 0xff, x, y, (image & 0x8000) != 0, cut, effect, pixels);
}

void PlayDraw::drawSpikeFronts()
{
    // 1000:6246: the spikes' front parts (and the chompers'), sorted by x,
    // drawn after everything else
    const int count = ram_.w(ram::kObjectCount);
    if (count == 0)
        return;
    ram_.setW(ram::kDrawCount, 0);
    ram_.setW(ram::kDrawFirst, ram::kDrawList);
    ram_.setW(ram::kDrawEnd, ram::kDrawList);
    const int traps = ram_.w(ram::kTrapTable);
    uint16_t si = ram::kObjects;
    for (int k = 0; k < count; ++k) {
        while (ram_.b(si) == 0 && si < 0xefdc)
            si = uint16_t(si + ram::kObjectSize);
        if (si >= 0xefdc)
            break;
        const uint8_t type = ram_.b(si);
        int image = -1;
        if (type == 5 && ram_.b(uint16_t(si + 6)) != 0xff)
            image = ram_.b(uint16_t(kSpikeFronts + ram_.b(uint16_t(si + 5))));
        else if (type == 0xb && ram_.b(uint16_t(si + 5)) >= 6)
            image = ram_.b(uint16_t(kChomperFronts + ram_.b(uint16_t(si + 5)) - 6));
        if (image >= 0) {
            ram_.setW(ram::kImage, uint16_t(image));
            ram_.setW(ram::kSize, ram_.pictureSize(traps, image));
            if (placeObject(si)) {
                if (type == 0xb)
                    move(1, -8);
                // 1000:62f7, 1000:6316: kept in order of x, then bottom
                if (ram_.sw(ram::kTop) < kPlayHeight && ram_.sw(ram::kBottom) > 0 && ram_.sw(ram::kLeft) < kPlayWidth &&
                    ram_.sw(ram::kRight) > 0) {
                    uint16_t bx = ram::kDrawFirst;
                    for (int n = ram_.w(ram::kDrawCount); n > 0; --n) {
                        const uint16_t di = ram_.w(bx);
                        const uint16_t left = ram_.w(ram::kLeft);
                        if (left < ram_.w(uint16_t(di + 2)) ||
                            (left == ram_.w(uint16_t(di + 2)) && ram_.w(ram::kBottom) >= ram_.w(uint16_t(di + 8))))
                            break;
                        bx = di;
                    }
                    uint16_t di = ram_.w(ram::kDrawEnd);
                    const uint16_t entry = di;
                    stos(di, ram_.w(bx));
                    ram_.setW(bx, entry);
                    for (uint16_t from = ram::kLeft; from <= ram::kBottom; from = uint16_t(from + 2))
                        stos(di, ram_.w(from));
                    stos(di, ram_.w(ram::kSize));
                    stos(di, ram_.w(ram::kImage));
                    ram_.setW(ram::kDrawEnd, di);
                    ram_.setW(ram::kDrawCount, uint16_t(ram_.w(ram::kDrawCount) + 1));
                }
            }
        }
        si = uint16_t(si + ram::kObjectSize);
    }
    // 1000:6357, 1000:636d: each drawn through the mask of its 2 x 2 tiles
    // (1000:65fc)
    uint16_t e = ram_.w(ram::kDrawFirst);
    for (int n = ram_.w(ram::kDrawCount); n > 0; --n, e = ram_.w(e)) {
        const int left = ram_.sw(uint16_t(e + 2));
        const int right = ram_.sw(uint16_t(e + 4));
        const int top = ram_.sw(uint16_t(e + 6));
        const int bottom = ram_.sw(uint16_t(e + 8));
        const uint16_t image = ram_.w(uint16_t(e + 0xc));
        ram_.setW(0xcda8, 0);
        const int cx = (uint16_t(uint16_t(top - 0x10) & 0xff80) + 0x80 & 0xffff) >> 3;
        const int bx = (left >> 4) + 3 + cx;
        ram_.setB(uint16_t(ram::kTileFront + bx), 0);
        ram_.setB(uint16_t(ram::kTileFront + bx + 1), ram_.b(uint16_t(ram::kTileKinds + bx + 1)) >> 1);
        ram_.setB(uint16_t(ram::kTileFront + bx + 16), 0);
        ram_.setB(uint16_t(ram::kTileFront + bx + 17), ram_.b(uint16_t(ram::kTileKinds + bx + 17)) >> 1);
        const int firstColumn = left >> 2;
        const int columns = ((right + 3) >> 2) - firstColumn;
        const int firstRow = top >> 4;
        const int rows = ((bottom + 0xf) >> 4) - firstRow;
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < columns; ++c)
                maskCell(firstColumn + c, firstRow + r);
        const int table = (image >> 8) != 0 ? ram_.w(ram::kPlateTable) : traps;
        const SpriteTable* t = ram_.table(table);
        if (t != nullptr)
            t->drawAt(page(), ram_.frontMask, image & 0xff, left, top, false);
    }
}

void PlayDraw::drawLives()
{
    // 1000:52c5: the kid's lives from the left (the last one blinks), the
    // guard's from the right when he is in the room
    int max = ram_.b(0xe6ea);
    int lives = ram_.b(0xe6eb);
    if (lives == 1 && (ram_.b(ram::kWritePage) & 1))
        lives = 0;
    drawIcons(lives, 0, 3, kFullLife);
    drawIcons(int8_t(uint8_t(max - lives)), uint8_t(3 * lives), 3, kEmptyLife);
    const uint8_t guard = ram_.b(ram::kGuard);
    if (guard == 4 || guard == 0x18)
        return;
    if (guard == 1 && ram_.b(ram::kLevel) != 0xc)
        return;
    if ((ram_.b(uint16_t(ram::kGuard + 3)) & 0x7f) == 0x56)
        return;
    if ((ram_.w(uint16_t(ram::kGuard + 0x1c)) & 0xff) != ram_.b(ram::kRoom))
        return;
    const int count = int8_t(ram_.b(uint16_t(ram::kGuard + 0x25)));
    uint16_t icon = kGuardLife;
    if (count == 1 && (ram_.b(ram::kWritePage) & 1))
        icon = kEmptyLife;
    drawIcons(count, 0x4d, -3, icon);
}

void PlayDraw::drawIcons(int count, int byte, int step, uint16_t icon)
{
    // 1000:5342, 1000:8406: up to 10 icons of 3 bytes x 24 rows at row 376,
    // through their mask (blue, red, green, then the mask: 72 bytes each)
    if (count == 0)
        return;
    if (unsigned(count) >= 10)
        count = 10;
    Page& to = page();
    constexpr int kPlane = kLifeBytes * kLifeRows;
    for (int n = 0; n < count; ++n, byte += step)
        for (int y = 0; y < kLifeRows; ++y)
            for (int x = 0; x < kLifeBytes; ++x) {
                const int column = byte + x;
                if (column < 0 || column >= kRowBytes)
                    continue;
                const size_t at = size_t(kLifeRow + y) * kRowBytes + size_t(column);
                const int k = y * kLifeBytes + x;
                const uint8_t mask = ram_.b(uint16_t(icon + 3 * kPlane + k));
                for (int p = 0; p < 3; ++p) {
                    uint8_t& b = to.planes[size_t(p)][at];
                    b = uint8_t((b & ~mask) | ram_.b(uint16_t(icon + p * kPlane + k)));
                }
            }
}

// ---------------------------------------------------------------- the texts

void PlayDraw::drawText()
{
    // 1000:540d: a text (Play::setText) for its frames
    if (ram_.w(0xf026) == 0 || ram_.w(0xf028) == 0)
        return;
    ram_.setW(0xf028, uint16_t(ram_.w(0xf028) - 1));
    textBox();
    textLetters();
}

void PlayDraw::textBox()
{
    // 1000:5491: black, with a white line 2 pixels in from its edges. In
    // 16 pixels and 16 rows: from (x, y), 8 rows down; its text's width
    // and lines, and 30 rows more
    Page& to = page();
    const int x = ram_.w(0xf01e);
    const int y = ram_.w(0xf020);
    const int width = ram_.w(0xf022) - x;
    const int rows = (ram_.w(0xf024) - y) * 16 + 0x1e;
    const int start = y * 16 * kRowBytes + x * 2 + 0x280;
    const auto put = [&](int at, uint8_t value, bool orIt) {
        if (at < 0 || at >= kPageMemory)
            return;
        for (auto& plane : to.planes)
            plane[size_t(at)] = orIt ? uint8_t(plane[size_t(at)] | value) : value;
    };
    for (int row = 0; row < rows; ++row)
        for (int k = 1; k <= 2 * width + 2; ++k)
            put(start + row * kRowBytes + k, 0, false);
    // The top and bottom lines (1000:5538): 2 rows each
    for (int line : {start + 2 * kRowBytes, start + (rows - 4) * kRowBytes})
        for (int row = 0; row < 2; ++row) {
            const int at = line + row * kRowBytes;
            put(at + 1, 0x3f, true);
            for (int k = 0; k < 2 * width; ++k)
                put(at + 2 + k, 0xff, false);
            put(at + 2 + 2 * width, 0xfc, true);
        }
    // The sides (1000:555a): from the 4th row, rows - 8 of them
    for (int row = 4; row < rows - 4; ++row) {
        put(start + row * kRowBytes + 1, 0x30, true);
        put(start + row * kRowBytes + 2 * width + 2, 0x0c, true);
    }
}

void PlayDraw::textLetters()
{
    // 1000:5586: the letters of FONT.DAT (in MAIN.COM's memory at 0xf800,
    // 16 x 16 each: digits, capitals, then . , / #) white over the box;
    // 0xd a new line, 0x1e and 0x1f half a letter's space. (Its Shift-JIS
    // letters, from the machine's ROM, are not used by these texts.)
    Page& to = page();
    int lineAt = (ram_.w(0xf020) + 1) * 16 * kRowBytes + (ram_.w(0xf01e) + 1) * 2;
    int at = lineAt;
    // Not the original's: a translated sign in our letters (from 4 rows
    // above the original's)
    if (!ram_.signText.empty()) {
        for (const char32_t c : ram_.signText) {
            if (c == 0xd) {
                lineAt += 16 * kRowBytes;
                at = lineAt;
                continue;
            }
            if (c == 0x1e || c == 0x1f) {
                ++at;
                continue;
            }
            std::array<uint16_t, kSignRows> rows{};
            if (signGlyph(c, rows))
                for (int row = 0; row < kSignRows; ++row)
                    for (int k = 0; k < 2; ++k) {
                        const int to_at = at + (row - kSignAbove) * kRowBytes + k;
                        if (to_at < 0 || to_at >= kPageMemory)
                            continue;
                        const uint8_t bits = uint8_t(k == 0 ? rows[size_t(row)] >> 8 : rows[size_t(row)]);
                        const uint8_t value = uint8_t(to.planes[0][size_t(to_at)] | bits);
                        for (auto& plane : to.planes)
                            plane[size_t(to_at)] = value;
                    }
            at += 2;
        }
        return;
    }
    for (uint16_t si = ram_.w(0xf026);; ++si) {
        const uint8_t c = ram_.b(si);
        if (c == 0)
            break;
        if (c == 0xd) {
            lineAt += 16 * kRowBytes;
            at = lineAt;
            continue;
        }
        if (c == 0x1e || c == 0x1f) {
            ++at;
            continue;
        }
        if ((c >= 0x81 && c < 0xa0) || (c >= 0xe0 && c < 0xfc)) {
            ++si;
            at += 2;
            continue;
        }
        // 1000:702d: which letter
        int letter = -1;
        if (c == '.')
            letter = 0x24;
        else if (c == ',')
            letter = 0x25;
        else if (c == '/')
            letter = 0x26;
        else if (c == '#')
            letter = 0x27;
        else if (c >= '0' && c <= '9')
            letter = c - '0';
        else if (c >= 'A' && c <= 'Z')
            letter = c - 'A' + 10;
        if (letter >= 0) {
            const uint16_t font = uint16_t(0xf800 + letter * 32);
            for (int row = 0; row < 16; ++row)
                for (int k = 0; k < 2; ++k) {
                    const int to_at = at + row * kRowBytes + k;
                    if (to_at < 0 || to_at >= kPageMemory)
                        continue;
                    // 1000:7133: plane 0 with the letter, into all three
                    const uint8_t value = uint8_t(to.planes[0][size_t(to_at)] | ram_.b(uint16_t(font + row * 2 + k)));
                    for (auto& plane : to.planes)
                        plane[size_t(to_at)] = value;
                }
        }
        at += 2;
    }
}

} // namespace pop1towns
