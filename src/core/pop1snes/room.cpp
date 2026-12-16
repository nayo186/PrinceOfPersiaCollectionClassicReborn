#include "core/pop1snes/room.h"

#include "core/pop1snes/level.h"

#include <vector>

namespace pop1snes {

namespace {
constexpr int kRooms = 0x18;               // a room number from 0x18 up: none
constexpr uint32_t kRoom = 0x7e024f;       // $024f: the room on the screen
constexpr uint32_t kBackMap = 0x7ee000;
constexpr uint32_t kMiddleMap = 0x7ee800;
constexpr uint32_t kFrontMap = 0x7ef000;
constexpr uint16_t kBackMapVram = 0x7c00;  // preset 0: BG3's map
constexpr uint16_t kMiddleMapVram = 0x5c00;
constexpr uint16_t kFrontMapVram = 0x5800;
// 00:85ab: the first map word of each set of built tiles (30 of 24 tiles
// for the room's places, 10 of 3 for the row above); 00:85fb: where each
// place's tiles go in the map; 00:864b/8687: where they are built (bank 7f)
constexpr uint32_t kSetMapWords = 0x0085ab;
constexpr uint32_t kPlaceMapAddress = 0x0085fb;
constexpr uint32_t kSetBuffers = 0x00864b;
constexpr uint32_t kTopSetBuffers = 0x008687;

constexpr uint32_t kObjectParts = 0x00e822;   // 00:e7d8/e7fd: 1 in its own place, 2 over the next
constexpr uint32_t kObjectFirstImage = 0x00e6f0;
constexpr uint32_t kObjectImages = 0x0f8ea3;   // 00:9949: 3-byte addresses
constexpr uint32_t kRowOffsets = 0x00ee47;     // 00:ee47: a tile row's offset in a built set
constexpr uint32_t kTrans = 0x7ff2a4;          // the buttons' states
constexpr int kGateImage = 0x45;
// The falling floors (see Play): their count, height, landed, place code
// (00:c052) and window place (00:bfa3)
constexpr uint32_t kMobCount = 0x7e0535;
constexpr uint32_t kMobY = 0x7e0707;
constexpr uint32_t kMobLife = 0x7e0737;
constexpr uint32_t kMobCode = 0x7e0757;
constexpr uint32_t kMobWindow = 0x7e0767;

uint8_t& at(Console& console, uint32_t address) { return *console.ram(address); }

// 00:e7d8 / 00:e7fd: which parts of the object at window place `w` are drawn
int objectParts(Console& console, int w)
{
    const int object = at(console, roomWindow::kObjects + uint32_t(w)) & 0x7f;
    if (object == 0x1b && ((at(console, roomWindow::kModifiers + uint32_t(w)) - 1) & 0xff) >= 4)
        return 0;
    return console.rom().byte(kObjectParts + uint32_t(object));
}

// 00:e4c1: the image of the object at window place `w`, by its state
// (0x80 and up: drawn apart, as the gates)
int objectImage(Console& console, int w)
{
    const int object = at(console, roomWindow::kObjects + uint32_t(w));
    const int m = at(console, roomWindow::kModifiers + uint32_t(w));
    auto table = [&](uint32_t address, int index) { return console.rom().byte(address + uint32_t(index)); };
    auto pressed = [&]() { return (at(console, kTrans + uint32_t(m)) & 0x1f) >= 2; };
    int image = 0, kind = object;
    switch (object) {
    case 0x02:
        image = m ? ((m >> 1) & 1) + 3 : 0;
        break;
    case 0x06:
        image = m ? 0x80 : 0;
        break;
    case 0x0c:
        image = ((m & 0x80) ? 5 : 0) + table(0x00e73e, (m & 0x7f) < 6 ? (m & 0x7f) : 6);
        break;
    case 0x0d:
        image = (m & 0x80) ? table(0x00e74c, m & 0x7f) : table(0x00e745, (m & 0x7f) < 6 ? (m & 0x7f) : 6);
        break;
    case 0x1e:
        image = table(0x00e75c, (m & 0x0f) < 5 ? (m & 0x0f) : 5);
        break;
    case 0x04:
        if (pressed())
            kind = 2;
        break;
    case 0x05:
        image = pressed() ? 0x80 : 0;
        break;
    case 0x0e:
        image = m ? table(0x00e734, m < 0x0a ? m : 5) : 0;
        break;
    case 0x20:
        image = table(0x00e7a8, m);
        break;
    case 0x10:
        image = table(0x00e762, (m & 0x7f) < 0x0d ? (m & 0x7f) : 0x0d);
        break;
    case 0x1b:
        image = m - 1;
        break;
    case 0x19:
        image = table(0x00e77a, m & 0x1f);
        break;
    case 0x2a:
        image = table(0x00e79a, m < 7 ? m : 0);
        break;
    case 0x2b:
        image = table(0x00e7a1, m < 7 ? m : 0);
        break;
    default:
        break;
    }
    return (image + console.rom().byte(kObjectFirstImage + uint32_t(kind & 0xff))) & 0xff;
}

// 00:ed2c / 00:ed3f: one column of an object's picture (packed by rows:
// a run of rows each with its mask and two words, or a run of empty rows)
// over the built tiles at `to`, from row `row` (0-63) of the set, the
// picture's first `skip` rows left out
void drawColumn(Console& console, uint32_t from, uint32_t to, int row, int skip, int rows)
{
    auto src = [&](uint32_t k) { return console.rom().byte(from + k); };
    uint32_t y = 0;
    uint32_t x = to;
    int left = rows;   // $20: rows still to draw
    auto moveDown = [&](int n) {
        const int first = row & 7;
        const uint32_t tileRows = console.rom().word(kRowOffsets + uint32_t(((first + n) & 0x38) >> 2));
        x = x + tileRows + uint32_t((((n + row) & 7) - first) * 2);
        row += n;
    };
    auto drawRows = [&](int n) {
        n = n < left ? n : left;
        left -= n;
        for (; n > 0; --n) {
            const uint8_t mask = src(y++);
            for (uint32_t plane = 0; plane < 0x20; plane += 0x10)
                for (uint32_t b = 0; b < 2; ++b) {
                    uint8_t& d = at(console, x + plane + b);
                    d = uint8_t((mask & d) | src(y++));
                }
            x += 2;
            ++row;
            if ((row & 7) == 0)
                x += 0x50;
        }
    };
    // The rows left out
    while (skip > 0) {
        const int b = src(y);
        if (b & 0x80) {
            const int n = b & 0x7f;
            if (n >= skip) {
                ++y;
                const int blank = n - skip;
                skip = 0;
                if (left - blank <= 0)
                    return;
                left -= blank;
                moveDown(blank);
                break;
            }
            skip -= n;
            ++y;
        } else {
            ++y;
            const uint32_t start = y;
            if (b >= skip) {
                y = start + uint32_t(skip * 5);
                const int rest = b - skip;
                skip = 0;
                if (rest)
                    drawRows(rest);
                break;
            }
            skip -= b;
            y = start + uint32_t(b * 5);
        }
    }
    while (left > 0) {
        const int b = src(y++);
        if (b & 0x80) {
            const int n = b & 0x7f;
            if (left - n <= 0)
                return;
            left -= n;
            moveDown(n);
        } else
            drawRows(b);
    }
}

// 00:ea77 / 00:ec2f / 00:eaf4: an object's picture `image` (from 1) over a
// set of built tiles: its 3 columns in its own place (`part` 0) or the 3
// over the next place (`part` 3); from row `row`, its first `skip` rows left
// out; `top`: the set of the row above (only its last tile row)
void drawObject(Console& console, uint32_t to, int image, int part, int row, int skip, bool top)
{
    int index = (image - 1) & 0xff;
    if (index < 0x92)
        index = index < 6 ? (index + at(console, 0x7e057e)) & 0xff : index + 0x2a;
    const uint32_t entry = kObjectImages + uint32_t(index) * 3;
    const uint32_t picture = console.rom().word(entry) | (uint32_t(console.rom().byte(entry + 2)) << 16);
    if (top) {
        // 00:ed09: only rows 0x38 on, into the one tile row
        row += 0x38;
        skip += 0x38;
        if (row >= 0x40 || skip >= 0x40)
            return;
    } else if (row >= 0x40 || skip >= 0x40)
        return;
    const int rows = 0x40 - (row > skip ? row : skip);
    const int firstRow = top ? row - 0x38 : row;
    uint32_t x = to + (top ? 0 : uint32_t((firstRow & 0x38) * 12)) + uint32_t((firstRow & 7) * 2);
    for (int k = 0; k < 3; ++k, x += 0x20) {
        const uint16_t offset = console.rom().word(picture + uint32_t((part + k) * 2));
        if (offset)
            drawColumn(console, (picture & 0xff0000) | uint32_t((picture + offset) & 0xffff), x, firstRow, skip, rows);
    }
}

} // namespace

void findRoomNeighbours(Console& console, int room)
{
    uint8_t n[8];
    auto link = [&](int r, int k) { return at(console, levelData::kLinks + uint32_t(r) * 4 + uint32_t(k)); };
    for (int k = 0; k < 4; ++k) {
        n[k] = link(room, k);
        n[4 + k] = 0xff;
    }
    if (n[0] < kRooms) {   // the left room's up and down
        n[4] = link(n[0], 2);
        n[5] = link(n[0], 3);
    }
    if (n[1] < kRooms) {
        n[6] = link(n[1], 2);
        n[7] = link(n[1], 3);
    }
    if (n[2] < kRooms) {   // the room above's left and right
        n[4] = link(n[2], 0);
        n[6] = link(n[2], 1);
    }
    if (n[3] < kRooms) {
        n[5] = link(n[3], 0);
        n[7] = link(n[3], 1);
    }
    at(console, kRoom) = uint8_t(room);
    at(console, roomWindow::kRooms) = uint8_t(room);
    for (int k = 0; k < 8; ++k) {
        at(console, 0x7e0250 + uint32_t(k)) = n[k];
        at(console, roomWindow::kRooms + 1 + uint32_t(k)) = n[k];
    }
}

namespace {

// 00:bbdb / 00:bc0d: `count` places of room r from place `from`, `rows`
// rows of them, into the window from place `to`
void copyPlaces(Console& console, int room, int from, int to, int count, int rows)
{
    if (room >= kRooms)
        return;
    for (int row = 0; row < rows; ++row)
        for (int k = 0; k < count; ++k) {
            const uint32_t place = uint32_t(room * 30 + from + row * 10 + k);
            const uint32_t window = uint32_t(to + row * 16 + k);
            at(console, roomWindow::kTiles + window) = at(console, levelData::kTiles + place);
            at(console, roomWindow::kModifiers + window) = at(console, levelData::kModifiers + place);
            at(console, roomWindow::kObjects + window) = at(console, levelData::kObjects + place);
        }
}

// 00:bb13 and 00:bc6f: the window of places
void fillWindow(Console& console)
{
    for (uint32_t k = 0; k < 0x50; ++k) {
        at(console, roomWindow::kTiles + k) = 0xff;
        at(console, roomWindow::kObjects + k) = 0;
    }
    auto room = [&](int k) { return at(console, roomWindow::kRooms + uint32_t(k)); };
    copyPlaces(console, room(5), 0x1b, 0x00, 3, 1);   // up-left
    copyPlaces(console, room(3), 0x14, 0x03, 10, 1);  // up
    copyPlaces(console, room(7), 0x14, 0x0d, 3, 1);   // up-right
    copyPlaces(console, room(6), 0x07, 0x40, 3, 1);   // down-left
    copyPlaces(console, room(4), 0x00, 0x43, 10, 1);  // down
    copyPlaces(console, room(8), 0x00, 0x4d, 3, 1);   // down-right
    copyPlaces(console, room(1), 0x07, 0x10, 3, 3);   // left
    copyPlaces(console, room(2), 0x00, 0x1d, 3, 3);   // right
    copyPlaces(console, room(0), 0x00, 0x13, 10, 3);  // the room
    for (uint32_t k = 0; k < 0x50; ++k)
        at(console, roomWindow::kPieces + k) = at(console, levelData::kPieceOf + at(console, roomWindow::kTiles + k));
}

// 00:ba1a: a block of 3x8 map words into a map, from map word `to`
void putBlock(Console& console, uint32_t block, uint32_t to, int firstRow = 0)
{
    for (int row = firstRow; row < 8; ++row)
        for (int k = 0; k < 3; ++k)
            console.setRamWord(to + uint32_t((row - firstRow) * 0x40 + k * 2),
                               console.ramWord(block + uint32_t(row * 6 + k * 2)));
}

// 00:b885: the background: the room's places from the map's row 2, column
// 1; on row 1 the last row of the room above's bottom places (place 0's
// block if there is none)
void drawBack(Console& console, int room)
{
    for (int row = 0; row < 3; ++row)
        for (int k = 0; k < 10; ++k) {
            const int block = at(console, levelData::kBack + uint32_t(room * 30 + row * 10 + k));
            putBlock(console, levelGraphics::kBackBlocks + uint32_t(block) * 48,
                     kBackMap + 0x82 + uint32_t(row) * 0x200 + uint32_t(k) * 6);
        }
    const int up = at(console, 0x7e0252);
    for (int k = 0; k < 10; ++k) {
        const int block = up < kRooms ? at(console, levelData::kBack + uint32_t(up * 30 + 20 + k)) : 0;
        putBlock(console, levelGraphics::kBackBlocks + uint32_t(block) * 48, kBackMap + 0x42 + uint32_t(k) * 6, 7);
    }
}

// 00:b940: the front, the same way, from the window's kinds
void drawFront(Console& console)
{
    auto block = [&](uint32_t window) {
        const int b = at(console, levelData::kFrontOf + at(console, roomWindow::kTiles + window));
        return levelGraphics::kFrontBlocks + uint32_t(b) * 48;
    };
    for (int row = 0; row < 3; ++row)
        for (int k = 0; k < 10; ++k)
            putBlock(console, block(uint32_t(0x13 + row * 16 + k)), kFrontMap + 0x82 + uint32_t(row) * 0x200 + uint32_t(k) * 6);
    for (int k = 0; k < 10; ++k)
        putBlock(console, block(uint32_t(0x03 + k)), kFrontMap + 0x42 + uint32_t(k) * 6, 7);
}

// 00:c547 and 00:cac4: one built tile: the place's own tile number `own`
// over its left neighbour's `left`, where the own tile has colour 0
void buildTile(Console& console, uint32_t to, uint16_t own, uint16_t left)
{
    auto tile = [](int number) { return levelGraphics::kPieceTiles + uint32_t(number & 0xff) * 64; };
    if (own == 0) {
        if (left == 0) {
            for (uint32_t k = 0; k < 32; ++k)
                at(console, to + k) = 0;
        } else {
            for (uint32_t k = 0; k < 32; ++k)
                at(console, to + k) = at(console, tile(left) + k);
        }
        return;
    }
    if ((left & 0xff) == 0) {
        for (uint32_t k = 0; k < 32; ++k)
            at(console, to + k) = at(console, tile(own) + k);
        return;
    }
    const uint32_t o = tile(own), l = tile(left);
    for (uint32_t k = 0; k < 32; ++k) {
        const uint8_t mask = at(console, o + 0x30 + ((k & 15) & ~1u) + (k & 1));
        at(console, to + k) = uint8_t((mask & at(console, l + k)) | at(console, o + k));
    }
}

// 00:c38f: the falling floors seen from window place `window` (the left
// neighbour of the place built): those over it (part 3 of their picture,
// $079b) and those in the place itself ($07ab)
void listMobs(Console& console, int window, std::vector<int>& left, std::vector<int>& own)
{
    for (int x = 1; x <= at(console, kMobCount) && x < 0x10; ++x) {
        const int code = at(console, kMobCode + uint32_t(x));
        const int relation = (at(console, kMobWindow + uint32_t(x)) - window) & 0xff;
        if ((relation == 0 && (code & 0x40)) || (relation == 0x10 && (code & 0xc0) == 0xc0))
            left.push_back(x);
        else if (relation == 1 || (relation == 0x11 && (code & 0x80)))
            own.push_back(x);
    }
}

// 00:ebcc: falling floor `x` over the set at `buffer` whose own window place
// is `window`, its picture's `part`; drawn by its height in the place, or
// shifted down in the place above it
void drawMob(Console& console, uint32_t buffer, int x, int window, int part, bool top)
{
    if (at(console, kMobLife + uint32_t(x)))
        return;
    const int d = (at(console, kMobY + uint32_t(x)) - 0x47) & 0x3f;
    if ((at(console, kMobWindow + uint32_t(x)) ^ window) & 0xf0)
        drawObject(console, buffer, 1, part, d, 0, top);
    else
        drawObject(console, buffer, 1, part, 0, (0 - d) & 0x3f, top);
}

// 00:c09d / 00:c405: the places a door or a gate reaches out of its own:
// a door (0x07, 0x24) its own (2), the next (0x42) and the two above
// (0x82, 0xc2); a gate (6) the one above on the right (0xc1). The flag of
// the place whose left neighbour is window place `window` (0: none; the
// list's last one when several)
int doorFlag(Console& console, int window)
{
    int flag = 0;
    auto add = [&](int value, int x) {
        if (x - 1 == window)
            flag = value;
    };
    for (int rowStart : {0x12, 0x22, 0x32, 0x42})
        for (int x = rowStart; x < rowStart + 0x0b; ++x) {
            const int object = at(console, roomWindow::kObjects + uint32_t(x));
            if (object == 0x07 || object == 0x24) {
                add(0x02, x);
                add(0x42, x + 1);
                add(0x82, x - 0x10);
                add(0xc2, x - 0x0f);
            } else if (object == 0x06) {
                add(0xc1, x - 0x0f);
            }
        }
    return flag;
}

// 00:e928 / 00:e98a: a door's picture over a place it reaches (image 7 +
// $0580, lowered by its state: the first 0x10 rows in the place above),
// or a gate's top over the place above on its right (00:ea47: by its height)
void drawDoorPart(Console& console, uint32_t buffer, int window, int flag, bool top)
{
    int x = window;
    if (flag & 0x80)
        x += 0x10;
    if (!(flag & 0x40))
        ++x;
    const int part = (flag & 0x40) ? 3 : 0;
    const int m = at(console, roomWindow::kModifiers + uint32_t(x));
    if ((flag & 0x3f) == 2) {
        int skip = m >> 2;
        if (skip > 0x38)
            skip = 0x38;
        const int image = 7 + at(console, 0x7e0580);
        if (flag & 0x80)
            drawObject(console, buffer, image, part, 0x30, skip, top);
        else
            drawObject(console, buffer, image, part, 0, skip + 0x10, top);
    } else if ((flag & 0x3f) == 1) {
        int lift = m >> 2;
        if (lift > 0x2f)
            lift = 0x2f;
        drawObject(console, buffer, console.rom().byte(0x00ea47 + uint32_t(lift)), part, 0, 0, top);
    }
}

// 00:c14c / 00:c269: the built tiles of place `place` (0-29 the room's,
// 30-39 the row above's, only their last row), from the window's places
// `window` (its left neighbour) and `window` + 1; set `set` of tiles. With
// objects (00:c57e): the left piece's part over this place, the left
// object's, this place's piece over them and this place's object.
void buildPlace(Console& console, int place, int window, int set)
{
    const bool top = place >= 30;
    const int left = at(console, roomWindow::kPieces + uint32_t(window));
    const int own = at(console, roomWindow::kPieces + uint32_t(window + 1));
    const uint32_t buffer = 0x7f0000 | (top ? console.rom().word(kTopSetBuffers + uint32_t(set - 30) * 2)
                                            : console.rom().word(kSetBuffers + uint32_t(set) * 2));
    const uint32_t ownPiece = levelGraphics::kPieces + uint32_t(own) * 96;
    const uint32_t leftPiece = levelGraphics::kPieces + uint32_t(left) * 96 + 6;
    const int firstRow = top ? 7 : 0;
    const bool leftObject = objectParts(console, window) & 2;
    const bool ownObject = objectParts(console, window + 1) & 1;
    std::vector<int> leftMobs, ownMobs;
    listMobs(console, window, leftMobs, ownMobs);
    const int door = doorFlag(console, window);
    uint32_t to = buffer;
    if (!leftObject && !ownObject && leftMobs.empty() && ownMobs.empty() && !door) {
        for (int row = firstRow; row < 8; ++row)
            for (int k = 0; k < 3; ++k) {
                const uint32_t offset = uint32_t(row * 12 + k * 2);
                buildTile(console, to, console.ramWord(ownPiece + offset), console.ramWord(leftPiece + offset));
                to += 32;
            }
    } else {
        // The left piece's part alone, then its object
        for (int row = firstRow; row < 8; ++row)
            for (int k = 0; k < 3; ++k) {
                const uint32_t offset = uint32_t(row * 12 + k * 2);
                buildTile(console, to, 0, left ? console.ramWord(leftPiece + offset) : 0);
                to += 32;
            }
        if (door)   // 00:c5b3 / 00:c66c
            drawDoorPart(console, buffer, window, door, top);
        if (leftObject) {
            const int image = objectImage(console, window);
            const int object = at(console, roomWindow::kObjects + uint32_t(window));
            if (image < 0x80)
                drawObject(console, buffer, image, 3, 0, 0, top);
            else if (top)
                drawObject(console, buffer, image & 0x7f, 3, 0, 0, true);
            else if (object == 6) {   // 00:e8bf: a gate, as high as it is
                int lift = at(console, roomWindow::kModifiers + uint32_t(window)) >> 2;
                if (lift > 0x2f)
                    lift = 0x2f;
                drawObject(console, buffer, kGateImage, 3, 0, lift, false);
            } else if (object == 5)
                drawObject(console, buffer, 3, 3, 1, 0, false);
        }
        for (int x : leftMobs)   // 00:eb8e
            drawMob(console, buffer, x, window + 1, 3, top);
        // This place's piece over them (00:cbd4), then its object
        if (own) {
            to = buffer;
            for (int row = firstRow; row < 8; ++row)
                for (int k = 0; k < 3; ++k) {
                    const uint32_t offset = uint32_t(row * 12 + k * 2);
                    const uint16_t tile = console.ramWord(ownPiece + offset);
                    if (tile) {
                        const uint32_t o = levelGraphics::kPieceTiles + uint32_t(tile & 0xff) * 64;
                        for (uint32_t b = 0; b < 32; ++b) {
                            const uint8_t mask = at(console, o + 0x30 + ((b & 15) & ~1u) + (b & 1));
                            at(console, to + b) = uint8_t((mask & at(console, to + b)) | at(console, o + b));
                        }
                    }
                    to += 32;
                }
        }
        if (ownObject) {
            const int image = objectImage(console, window + 1);
            if (image < 0x80)
                drawObject(console, buffer, image, 0, 0, 0, top);
            else if (!top && at(console, roomWindow::kObjects + uint32_t(window + 1)) == 5)
                drawObject(console, buffer, 3, 0, 1, 0, false);   // 00:e880
        }
        for (int x : ownMobs)   // 00:eb53
            drawMob(console, buffer, x, window + 1, 0, top);
    }
    // 00:c85a / 00:c8db: the tiles' numbers into the map
    uint16_t word = console.rom().word(kSetMapWords + uint32_t(set) * 2);
    const uint32_t map = 0x7e0000 | console.rom().word(kPlaceMapAddress + uint32_t(place) * 2);
    for (int row = 0; row < (top ? 1 : 8); ++row)
        for (int k = 0; k < 3; ++k)
            console.setRamWord(map + uint32_t(row * 0x40 + k * 2), word++);
    // The tiles to video memory
    const uint32_t tiles = top ? 3 : 24;
    console.copyToVram(buffer, uint16_t((word - tiles) & 0x3ff) * 16, tiles * 32);
}

// 00:bc8e: the middle layer
void drawMiddle(Console& console)
{
    for (uint32_t k = 0; k < 0x400; ++k)   // 00:c113
        console.setRamWord(kMiddleMap + k * 2, 0x3eff);
    for (int row = 0; row < 3; ++row)
        for (int k = 0; k < 10; ++k) {
            const int place = row * 10 + k;
            buildPlace(console, place, 0x12 + row * 16 + k, place);
        }
    for (int k = 0; k < 10; ++k)
        buildPlace(console, 30 + k, 0x02 + k, 30 + k);
}
} // namespace

namespace {
// 00:9397: the next number of a sequence kept at $04 (16 bits)
int nextNumber(Console& console)
{
    const uint16_t p1 = uint16_t(console.ramWord(0x7e0004) + 1);
    uint16_t p2 = uint16_t(p1 * 3);
    p2 = uint16_t(((p2 & 0xff) << 8) + p2);
    const uint16_t swapped1 = uint16_t((p1 << 8) | (p1 >> 8));
    const uint16_t q1 = uint16_t(((swapped1 >> 1) & 0xff80) + p2 + p1);
    const uint16_t swappedQ = uint16_t((q1 << 8) | (q1 >> 8));
    const uint16_t r = uint16_t((swappedQ ^ q1) + q1);
    console.setRamWord(0x7e0004, r);
    return r & 0xff;
}

// 00:cf7d: the torches of the room and of the left neighbour's right
// column (up to 8), for their flames: $0825 how many, $0826 each one's
// frame (bits 5-7) and place, $082e its kind (bit 7: the neighbour's)
void listTorches(Console& console)
{
    at(console, 0x7e0825) = 0;
    auto add = [&](int object, int place, bool left) {
        const int x = at(console, 0x7e0825);
        if (x >= 8)
            return;
        at(console, 0x7e0826 + uint32_t(x)) = uint8_t((nextNumber(console) & 0xe0) | place);
        const int kind = object == 0x0b ? 0 : object == 0x1d ? 1 : object == 0x21 ? 2 : 3;
        at(console, 0x7e082e + uint32_t(x)) = uint8_t(kind | (left ? 0x80 : 0));
        at(console, 0x7e0825) = uint8_t(x + 1);
    };
    auto isTorch = [](int o) { return o == 0x0b || o == 0x1d || o == 0x21 || o == 0x22; };
    for (int row = 0; row < 3; ++row)
        for (int k = 0; k < 10; ++k) {
            const int object = at(console, levelData::kObjectOf + at(console, roomWindow::kTiles + uint32_t(0x13 + row * 16 + k)));
            if (isTorch(object))
                add(object, row * 10 + k, false);
        }
    for (int row = 0; row < 3; ++row) {
        const int object = at(console, levelData::kObjectOf + at(console, roomWindow::kTiles + uint32_t(0x12 + row * 16)));
        if (isTorch(object))
            add(object, row * 10, true);
    }
}
} // namespace

void redrawPlace(Console& console, int place)
{
    if (place < 30)
        buildPlace(console, place, 0x12 + (place / 10) * 16 + place % 10, place);   // 00:bce2
    else if (place < 40)
        buildPlace(console, place, 0x02 + place - 30, place);   // 00:bd41
}

void drawRoom(Console& console, int room)
{
    findRoomNeighbours(console, room);
    fillWindow(console);
    listTorches(console);
    // The maps' edges, as the level's start leaves them
    for (uint32_t k = 0; k < 0x400; ++k) {
        console.setRamWord(kBackMap + k * 2, 0x2200);
        console.setRamWord(kFrontMap + k * 2, 0);
    }
    drawBack(console, room);
    drawMiddle(console);
    drawFront(console);
    console.copyToVram(kBackMap, kBackMapVram, 0x800);
    console.copyToVram(kMiddleMap, kMiddleMapVram, 0x800);
    console.copyToVram(kFrontMap, kFrontMapVram, 0x800);
    console.levelWindows();   // 00:b655 (00:cf3c)
}

} // namespace pop1snes
