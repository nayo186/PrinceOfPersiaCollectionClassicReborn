// A character's moves in the FM Towns game (see play.h): the sequences
// (Apple II's instructions), falling, bumping into walls and gates, landing,
// grabbing a ledge, what the feet press (plates, loose floors), spikes and
// slicers.

#include "core/pop1towns/play.h"

#include "core/pop1towns/level.h"

namespace pop1towns {

namespace {
constexpr uint16_t kColumn = 0xf118;
constexpr uint16_t kRow = 0xf11a;
constexpr uint16_t kGapNear = 0x4be6;
constexpr uint16_t kGapFar = 0x4beb;
// The blocks around (1000:20ad): for each of 10 columns of three rows, the
// room (+1) and which sides block (0x0f the left, 0xf0 the right)
constexpr uint16_t kRoomsBelow = 0xf098;
constexpr uint16_t kRooms = 0xf0a8;
constexpr uint16_t kRoomsAbove = 0xf0b8;
constexpr uint16_t kRoomsBefore = 0xf0c8;
constexpr uint16_t kSidesBelow = 0xf0d8;
constexpr uint16_t kSides = 0xf0e8;
constexpr uint16_t kSidesAbove = 0xf0f8;
constexpr uint16_t kSidesBefore = 0xf108;
} // namespace

// ---------------------------------------------------------------- sequences

void Play::runSequence(uint16_t si)
{
    // 1000:4f58: the instructions up to the next frame
    setB(0xf273, 0);
    uint16_t bx = w(uint16_t(si + 8));
    for (int guard = 0; guard < 256; ++guard) {
        const uint8_t al = b(bx);
        bx = uint16_t(bx + 1);
        if (al < 0xf1) {
            setB(uint16_t(si + 2), al);
            setW(uint16_t(si + 8), bx);
            ram_.loadFrame(si);
            placeFromFrame(si);
            return;
        }
        switch (uint8_t(~al)) {
        case 0: // goto
            bx = w(bx);
            break;
        case 1: // aboutface
            setB(uint16_t(si + 3), b(uint16_t(si + 3)) ^ 0x80);
            break;
        case 2: // up
            setB(0xf273, 0xff);
            setW(kRow, uint16_t(w(kRow) - 1));
            setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) - 1));
            startSlicers(si);
            break;
        case 3: // down
            setB(0xf273, 1);
            setW(kRow, uint16_t(w(kRow) + 1));
            setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) + 1));
            startSlicers(si);
            break;
        case 4: { // chx
            int ax = int8_t(b(bx));
            bx = uint16_t(bx + 1);
            if (!(b(uint16_t(si + 3)) & 0x80))
                ax = -ax;
            setW(uint16_t(si + 4), uint16_t(w(uint16_t(si + 4)) + ax));
            break;
        }
        case 5: // chy
            setW(uint16_t(si + 6), uint16_t(w(uint16_t(si + 6)) + int8_t(b(bx))));
            bx = uint16_t(bx + 1);
            break;
        case 6: // act
            setB(uint16_t(si + 1), b(bx));
            bx = uint16_t(bx + 1);
            break;
        case 7: // setfall
            setW(uint16_t(si + 0x1e), w(bx));
            bx = uint16_t(bx + 2);
            break;
        case 8: { // ifwtless (here: if falling slowly)
            const uint16_t to = w(bx);
            bx = uint16_t(bx + 2);
            if (b(0xf214) != 0)
                bx = to;
            break;
        }
        case 9: // die
            if (b(uint16_t(si + 0x22)) == 0)
                setB(uint16_t(si + 0x22), 0xff);
            break;
        case 0xa: // jaru
            setB(0xf271, 0xff);
            break;
        case 0xb: // jard
            setB(0xf272, 0xff);
            break;
        case 0xc: { // effect
            const uint8_t n = b(bx);
            bx = uint16_t(bx + 1);
            if (n == 1)
                drinkEffect(si);
            else if (n >= 0xfc)
                sound(uint8_t(~n + 0x11));
            break;
        }
        case 0xd: { // tap
            const uint8_t n = b(bx);
            bx = uint16_t(bx + 1);
            if (n == 2)
                break;
            if (n != 0)
                sound(n == 1 ? 8 : 0xc);
            setB(0xf218, 1);
            break;
        }
        case 0xe: // nextlevel
            setW(0xcd98, 0xffff);
            break;
        default:
            break;
        }
    }
}

void Play::drinkEffect(uint16_t si)
{
    // 1000:4e5f: the flask broken or drunk (0xf215) acts on the kid
    if (b(si) != 0)
        return;
    const uint8_t al = b(0xf215);
    if (al == 0)
        return;
    setB(0xf215, 0);
    switch (al) {
    case 6: { // heals
        const uint8_t life = uint8_t(b(uint16_t(si + 0x25)) + 1);
        if (life > b(uint16_t(si + 0x24)))
            return;
        setB(uint16_t(si + 0x25), life);
        setB(0xf21d, 6);
        setB(0xf21e, 2);
        song(0xd, 0);
        return;
    }
    case 7: // hurts
        hurtSound(si);
        hurt(si, 1);
        if (dead(si))
            kidSound(si, 0);
        return;
    case 8: // a life more
        setB(0xf21d, 6);
        setB(0xf21e, 5);
        lifeUp(si);
        return;
    case 9: // the screen upside down
        setB(ram::kUpsideDown, uint8_t(~b(ram::kUpsideDown)));
        redrawRoom();
        return;
    case 0xa: // falls slowly
        if (w(0xcce0) & 0x7fff) {
            setB(0xf21d, 0);
            setB(0xf21e, 5);
        }
        setB(0xf214, 0xc8);
        setB(0xf21f, 3);
        return;
    case 0xc: // the sword
        song(0xb, 0);
        setB(0xf26d, 1);
        setB(0xcda0, 1);
        setB(0xf21d, 7);
        setB(0xf21e, 3);
        return;
    default:
        return;
    }
}

void Play::redrawRoom()
{
    // 1000:5054: every tile to draw again on both pages; the rows' step by
    // the screen's way up
    for (int k = 0; k < 0x800; ++k)
        setB(uint16_t(0xd5ce + k), 0x80);
    const bool upsideDown = b(ram::kUpsideDown) != 0;
    setW(0xf188, upsideDown ? 0xffae : 0x4e);
    setW(0xf18a, upsideDown ? 0xffaf : 0x4f);
}

void Play::startSlicers(uint16_t si)
{
    // 1000:2d04: the slicers of the row he is now in start, one after the
    // other (each 3 frames behind the last)
    setB(0xf266, 0xf);
    setW(ram::kLookRoom, b(ram::kRoom));
    const uint16_t row = uint16_t((int16_t(uint16_t(w(uint16_t(si + 6)) + 0x37)) >> 6) - 1);
    if (row >= 3)
        return;
    setW(ram::kLookRow, row);
    for (int column = 0; column < 10; ++column) {
        setW(ram::kLookColumn, uint16_t(column));
        const uint16_t look = tileAt();
        if ((uint8_t(look) >> 3) != 0xb)
            continue;
        const uint8_t ah = uint8_t(look >> 8);
        const uint8_t al = ah & 0x7f;
        if (al != 0 && al < 6)
            continue;
        startSlicer(uint8_t((ah & 0x80) | b(0xf266)));
        uint8_t next = uint8_t(b(0xf266) - 3);
        if (next < 6)
            next = uint8_t(next + 0xa);
        setB(0xf266, next);
    }
}

void Play::startSlicer(uint8_t al)
{
    // 1000:2f73
    mapByte(levelMap::kMods + w(ram::kLookIndex)) = al;
    uint16_t bx;
    int cx;
    if (findObject(0xb, bx, cx))
        setB(uint16_t(bx + 4), 1);
}

// ---------------------------------------------------------------- falling

void Play::fallSpeed(uint16_t si)
{
    // 1000:2068
    if (b(uint16_t(si + 1)) != 4)
        return;
    uint8_t al;
    if (b(0xf214) != 0) {
        al = uint8_t(b(uint16_t(si + 0x1f)) + 1);
        if (al >= 4)
            al = 4;
    } else {
        al = uint8_t(b(uint16_t(si + 0x1f)) + 3);
        if (al >= 0x21)
            al = 0x21;
    }
    setB(uint16_t(si + 0x1f), al);
}

void Play::fallMove(uint16_t si)
{
    // 1000:2092
    setW(uint16_t(si + 6), uint16_t(w(uint16_t(si + 6)) + int8_t(b(uint16_t(si + 0x1f)))));
    if (b(uint16_t(si + 1)) != 4)
        return;
    setW(uint16_t(si + 4), uint16_t(xFacing(si, int8_t(b(uint16_t(si + 0x1e))))));
    setColumn(si);
}

// ---------------------------------------------------------------- walls

void Play::blocksAround(uint16_t si)
{
    // 1000:20ad: the walls and gates in the rows about him, and which of
    // them he has just come into (0xf078 from the left, 0xf07a the right)
    setW(0xf078, 0xffff);
    setW(0xf07a, 0xffff);
    setW(0xf080, uint16_t(w(kRow) - 1));
    keepBlocks();
    setW(0xf082, w(0xf080));
    int end = columnOf(sw(0xf062)) - 4;
    if (uint16_t(end) >= 0xb)
        end = 0xb;
    setW(0xf086, uint16_t(end));
    setW(0xf084, uint16_t(columnOf(sw(0xf060)) - 7));
    setW(0xf072, w(0xf080));
    blockRow(si, kRooms, kSides);
    setW(0xf072, uint16_t(w(0xf080) + 1));
    blockRow(si, kRoomsAbove, kSidesAbove);
    setW(0xf072, uint16_t(w(0xf080) - 1));
    blockRow(si, kRoomsBelow, kSidesBelow);
    for (int bx = 9; bx >= 0; --bx) {
        const uint8_t room = b(uint16_t(kRooms + bx));
        if ((room & 0x80) || room != b(uint16_t(kRoomsBefore + bx)))
            continue;
        const uint8_t before = b(uint16_t(kSidesBefore + bx));
        const uint8_t now = b(uint16_t(kSides + bx));
        if (!(before & 0xf) && (now & 0xf))
            setW(0xf078, uint16_t(bx));
        if (!(before & 0xf0) && (now & 0xf0))
            setW(0xf07a, uint16_t(bx));
    }
}

void Play::keepBlocks()
{
    // 1000:21c1: the last pass's row (as seen from this one's) kept
    const int ax = sw(0xf080);
    const int dx = sw(0xf082);
    uint16_t rooms;
    uint16_t sides;
    if (ax == dx || ax + 3 == dx || ax - 3 == dx) {
        rooms = kRooms;
        sides = kSides;
    } else if (ax + 1 == dx || ax - 2 == dx) {
        rooms = kRoomsBelow;
        sides = kSidesBelow;
    } else {
        rooms = kRoomsAbove;
        sides = kSidesAbove;
    }
    for (int bx = 9; bx >= 0; --bx) {
        setB(uint16_t(kRoomsBefore + bx), b(uint16_t(rooms + bx)));
        setB(uint16_t(kSidesBefore + bx), b(uint16_t(sides + bx)));
        setB(uint16_t(kRooms + bx), 0xff);
        setB(uint16_t(kRoomsBelow + bx), 0xff);
        setB(uint16_t(kRoomsAbove + bx), 0xff);
    }
}

void Play::blockRow(uint16_t si, uint16_t rooms, uint16_t sides)
{
    // 1000:2153: the columns from 0xf084 to 0xf086 in row 0xf072
    const int room = w(uint16_t(si + 0x1c));
    int column = sw(0xf084);
    setW(0xf064, uint16_t(column * 16 + 0x38));
    do {
        uint16_t ax = blockLeft(room, column, sw(0xf072));
        ax = uint16_t((ax & 0xff00) | (ax < w(0xf062) ? 0xf : 0));
        setW(0xf06c, ax);
        uint16_t dx = blockRight(room, column, sw(0xf072));
        dx = uint16_t((dx & 0xff00) | (dx > w(0xf060) ? 0xf0 : 0));
        const uint8_t al = uint8_t(dx | w(0xf06c));
        const uint16_t at = w(ram::kLookColumn);
        setB(uint16_t(sides + at), al);
        setB(uint16_t(rooms + at), uint8_t(w(ram::kLookRoom) + 1));
        setW(0xf064, uint16_t(w(0xf064) + 0x10));
        ++column;
    } while (column != sw(0xf086));
}

uint16_t Play::blockLeft(int room, int column, int row)
{
    // 1000:2227: the block's near side (0xff: none)
    const int bx = blockKind(tileAt(room, column, row));
    if (bx == 0)
        return 0xff;
    return uint16_t(w(0xf064) + b(uint16_t(kGapNear + bx)));
}

uint16_t Play::blockRight(int room, int column, int row)
{
    // 1000:2243: the block's far side (0: none)
    const int bx = blockKind(tileAt(room, column, row));
    if (bx == 0)
        return 0;
    return uint16_t(w(0xf064) + 0xf - b(uint16_t(kGapFar + bx)));
}

void Play::bumpWalls(uint16_t si)
{
    // 1000:2261
    const uint8_t action = b(uint16_t(si + 1));
    if (action == 2 || action == 6)
        return;
    const uint8_t frame = b(uint16_t(si + 2));
    if (frame >= 0x87 && frame < 0x95)
        return;
    const bool sword = b(uint16_t(si + 0x23)) == 2;
    if (sw(0xf078) >= 0) {
        setW(0xf07c, w(0xf078));
        if (!sword && !(b(uint16_t(si + 3)) & 0x80))
            return;
        if (!blockAt(si, sw(0xf07c)))
            return;
        const uint16_t ax = blockLeft(w(ram::kLookRoom), sw(ram::kLookColumn), sw(ram::kLookRow));
        bump(si, int16_t(uint16_t(ax - w(0xf062))), 0xffff);
        return;
    }
    if (sw(0xf07a) < 0)
        return;
    setW(0xf07c, w(0xf07a));
    if (!sword && (b(uint16_t(si + 3)) & 0x80))
        return;
    if (!blockAt(si, sw(0xf07c)))
        return;
    const uint16_t ax = blockRight(w(ram::kLookRoom), sw(ram::kLookColumn), sw(ram::kLookRow));
    bump(si, int16_t(uint16_t(ax - w(0xf060))), 0);
}

bool Play::blockAt(uint16_t si, int column)
{
    // 1000:22e3: the block in that column of his row (in the room it came
    // from), and whether it stops him
    setW(ram::kLookColumn, uint16_t(column));
    int row = sw(kRow) - 1;
    if (row < 0)
        row += 3;
    if (row >= 3)
        row -= 3;
    setW(ram::kLookRow, uint16_t(row));
    setW(ram::kLookRoom, uint16_t(int16_t(int8_t(uint8_t(b(uint16_t(kRooms + column)) - 1)))));
    return blockStops(si, tileAt());
}

bool Play::blockStops(uint16_t si, uint16_t look)
{
    // 1000:2309 (carry): a gate down enough, a slicer closed, a wall...;
    // 0xf064 the block's x
    const uint8_t kind = uint8_t(look) >> 3;
    const uint8_t ah = uint8_t(look >> 8);
    if (kind >= 6 && kind <= 0xa)
        return false;
    if (kind == 4) {
        if (gateOpen(ah))
            return false;
    } else if (kind == 0xb) {
        if (ah != 2)
            return false;
    } else if (kind == 0xd) {
        const uint8_t frame = b(uint16_t(si + 2));
        if (b(si) == 0 && frame >= 0x27 && frame < 0x2c && !(b(uint16_t(si + 3)) & 0x80)) {
            // the mirror breaks as he jumps through
            mapByte(levelMap::kMods + w(ram::kLookIndex)) = 0x56;
            setB(0xcda1, 0xff);
            return false;
        }
    }
    setW(0xf064, uint16_t(roomX(w(ram::kLookColumn) * 16) + 0x38));
    return true;
}

bool Play::gateOpen(uint8_t mod) const
{
    // 1000:4c68 (carry): open above his head
    return uint8_t((mod >> 2) + 6) >= b(0xf059);
}

int Play::roomX(int ax)
{
    // 1000:236f: an x of room 0xf046 as this room's
    const uint8_t dl = uint8_t(w(ram::kLookRoom));
    if (dl == b(ram::kRoom) || dl == b(ram::kRoomAbove) || dl == b(ram::kRoomBelow))
        return ax;
    if (dl == b(ram::kRoomLeft))
        return ax - 0xa0;
    if (dl == b(ram::kRoomRight))
        return ax + 0xa0;
    if (dl < 0x18)
        return ax - 0xa0;
    return ax;
}

void Play::bump(uint16_t si, int ax, uint16_t dx)
{
    // 1000:239e: pushed back out of the block
    setW(0xf07e, dx);
    if (b(uint16_t(si + 2)) == 0xb1)
        return;
    setW(uint16_t(si + 4), uint16_t(w(uint16_t(si + 4)) + ax));
    uint16_t look = tileAt();
    const uint8_t kind = uint8_t(look) >> 3;
    bool again = false;
    if (sw(0xf07e) < 0) {
        if (look & 2) {
            setW(ram::kLookColumn, uint16_t(w(ram::kLookColumn) - 1));
            again = true;
        }
    } else if (kind == 1 || kind == 0x10 || (look & 2)) {
        setW(ram::kLookColumn, uint16_t(w(ram::kLookColumn) + 1));
        if (w(ram::kLookRoom) >= 0x18 && w(ram::kLookColumn) == 0xa) {
            setW(ram::kLookRoom, b(ram::kRoom));
            setW(ram::kLookColumn, 0);
        }
        again = true;
    }
    if (again)
        look = tileAt();
    if (!standable(uint8_t(look))) {
        bumpBack(si);
        return;
    }
    const uint16_t floor = uint16_t(rowBottom(sw(kRow)));
    if (b(uint16_t(si + 0x23)) != 2 && int16_t(uint16_t(floor - w(uint16_t(si + 6)))) >= 0xf) {
        bumpBack(si);
        return;
    }
    setW(uint16_t(si + 6), floor);
    if (b(uint16_t(si + 0x1f)) >= 0x16) {
        setW(uint16_t(si + 4), uint16_t(xFacing(si, -5)));
        return;
    }
    setB(uint16_t(si + 0x1f), 0);
    if (b(uint16_t(si + 0x25)) == 0)
        return;
    if (b(uint16_t(si + 0x23)) != 2) {
        const uint8_t frame = b(uint16_t(si + 2));
        if (frame == 0x18 || frame == 0x19 || (frame >= 0x28 && frame < 0x2b) || (frame >= 0x66 && frame < 0x6b)) {
            setSequence(si, 0x2e);
            runSequence(si);
            bumpSound();
        } else {
            setSequence(si, 0x2f);
            bumpSound();
            runSequence(si);
        }
        return;
    }
    if ((uint8_t(w(0xf07e)) ^ b(uint16_t(si + 3))) & 0x80) {
        setSequence(si, 0x41);
        runSequence(si);
        setW(uint16_t(si + 4), uint16_t(xFacing(si, 1)));
        return;
    }
    setSequence(si, 0x40);
    runSequence(si);
    bumpSound();
}

void Play::bumpBack(uint16_t si)
{
    // 1000:23fd
    setW(uint16_t(si + 4), uint16_t(xFacing(si, -4)));
    if (b(uint16_t(si + 1)) == 4) {
        setB(uint16_t(si + 0x1e), 0);
    } else {
        setSequence(si, 0x2d);
        runSequence(si);
    }
    bumpSound();
}

void Play::bumpSound()
{
    // 1000:241b
    setB(0xf218, 1);
    sound(0xc);
}

void Play::bumpGate(uint16_t si)
{
    // 1000:24b2: standing or turning into a gate coming down
    const uint8_t frame = b(uint16_t(si + 2));
    if (b(uint16_t(si + 1)) != 7 && frame != 0xf && !(frame >= 0x6c && frame < 0x6f))
        return;
    uint16_t look = lookHere(si);
    if ((uint8_t(look) >> 3) != 4) {
        setW(ram::kLookColumn, uint16_t(w(ram::kLookColumn) - 1));
        look = tileAt();
        if ((uint8_t(look) >> 3) != 4)
            return;
    }
    const uint16_t bx = w(ram::kLookColumn);
    if ((b(uint16_t(kSides + bx)) & b(uint16_t(kSidesBefore + bx))) != 0xff)
        return;
    if (gateOpen(uint8_t(look >> 8)))
        return;
    bumpSound();
    int ax = int8_t(b(uint16_t(si + 0x1a))) - 3;
    const uint8_t dl = uint8_t(w(ram::kLookRoom));
    if (dl != b(ram::kRoom)) {
        if (dl == b(ram::kRoomLeft))
            ax += 0xa;
        else if (dl == b(ram::kRoomRight))
            ax -= 0xa;
    }
    setW(uint16_t(si + 4), uint16_t(w(uint16_t(si + 4)) + (ax > sw(ram::kLookColumn) ? 5 : -5)));
}

// ---------------------------------------------------------------- landing, grabbing

void Play::landOrGrab(uint16_t si)
{
    // 1000:253c
    const uint8_t action = b(uint16_t(si + 1));
    const uint8_t frame = b(uint16_t(si + 2));
    if (action == 6)
        return;
    if (action == 5) {
        if (frame == 0x6d || frame == 0xb9)
            startFall(si);
        return;
    }
    if (action == 4) {
        falling(si);
        return;
    }
    if (action == 3) {
        if (frame >= 0x66 && frame < 0x6a)
            grabLedge(si);
        return;
    }
    if (action == 2)
        return;
    startFall(si);
}

void Play::falling(uint16_t si)
{
    // 1000:2574
    if (b(uint16_t(si + 0x2a)) == 0x51 && b(uint16_t(si + 2)) == 0x6a) {
        setW(kRow, uint16_t(w(kRow) - 1));
        setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) - 1));
    } else if (w(uint16_t(si + 6)) < uint16_t(rowBottom(sw(kRow)))) {
        grabLedge(si);
        return;
    }
    // 1000:259a: on a floor?
    uint16_t look = lookHere(si);
    if (look & 2)
        look = outOfWall(si);
    if (!standable(uint8_t(look))) {
        setW(kRow, uint16_t(w(kRow) + 1));
        setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) + 1));
        return;
    }
    setW(uint16_t(si + 6), uint16_t(rowBottom(sw(kRow))));
    bool spikes = (uint8_t(lookHere(si)) >> 3) == 5;
    if (!spikes) {
        if (!standable(uint8_t(lookAhead(si))) && edgeDistance(si) < 4)
            setW(uint16_t(si + 4), uint16_t(xFacing(si, -3)));
        startSlicers(si);
        if (b(uint16_t(si + 0x25)) == 0) {
            landHard(si);
            return;
        }
        if (edgeDistance(si) >= 0xc && (uint8_t(lookAhead2(si)) >> 3) == 5)
            spikes = true;
        else if ((uint8_t(lookHere(si)) >> 3) == 5)
            spikes = true;
    }
    if (spikes && spikeState(uint8_t(tileAtLast() >> 8)) != 0) {
        impaled(si);
        return;
    }
    // 1000:261a
    const uint8_t speed = b(uint16_t(si + 0x1f));
    if (speed >= 0x16) {
        if (speed >= 0x21) {
            landHard(si);
            return;
        }
        const uint8_t type = b(si);
        if (type != 1) {
            if (type >= 2) {
                landHard(si);
                return;
            }
            hurt(si, 1);
            if (dead(si)) {
                landHard(si);
                return;
            }
            hurtSound(si);
            land(si, 0x14);
            return;
        }
    }
    // 1000:2652
    if (b(si) >= 2 || b(uint16_t(si + 0x23)) == 2) {
        setB(uint16_t(si + 0x23), 2);
        land(si, 0x3f);
        return;
    }
    land(si, 0x11);
}

uint16_t Play::tileAtLast()
{
    // the modifier of the tile looked at last (0xf03e)
    return uint16_t(mapByte(levelMap::kMods + w(ram::kLookIndex)) << 8);
}

void Play::landHard(uint16_t si)
{
    // 1000:2625
    hurt(si, 0x64);
    kidSound(si, 0);
    hurtSound(si);
    land(si, 0x16);
}

void Play::land(uint16_t si, int n)
{
    // 1000:2670
    setSequence(si, n);
    runSequence(si);
    setB(uint16_t(si + 0x1f), 0);
}

uint8_t Play::spikeState(uint8_t ah)
{
    // 1000:4c74: 1 out still, 2 coming out, 0 in
    if (ah & 0x80)
        return ah == 0xff ? 0 : 1;
    if (ah == 0 || ah >= 5)
        return 0;
    return 2;
}

void Play::grabLedge(uint16_t si)
{
    // 1000:267b
    if (b(uint16_t(si + 0x25)) == 0 || b(si) >= 2)
        return;
    if (!(keyBits(0xe6be) & 0x30))
        return;
    if (b(uint16_t(si + 0x1f)) >= 0x20)
        return;
    if (uint16_t(rowBottom(sw(kRow)) - w(uint16_t(si + 6))) >= 0x26)
        return;
    setW(0xf120, w(uint16_t(si + 4)));
    setW(uint16_t(si + 4), uint16_t(xFacing(si, -8)));
    setColumn(si);
    setW(0xf050, lookAbove(si));
    if (!edgeAhead(si, lookAboveBehind(si))) {
        setW(uint16_t(si + 4), w(0xf120));
        setColumn(si);
        return;
    }
    setW(uint16_t(si + 4), uint16_t(xFacing(si, edgeDistance(si))));
    setW(uint16_t(si + 6), uint16_t(rowBottom(sw(kRow))));
    setB(uint16_t(si + 0x1f), 0);
    setSequence(si, 0xf);
    runSequence(si);
    int x = w(kColumn) * 16 - 0x26;
    if (!(b(uint16_t(si + 3)) & 0x80))
        x += 0xc;
    setW(uint16_t(si + 4), uint16_t(x));
    setW(0xf11e, 0xc);
}

void Play::startFall(uint16_t si)
{
    // 1000:2711: no floor under his feet
    if (!(b(uint16_t(si + 0x19)) & 0x40))
        return;
    uint16_t look = lookHere(si);
    if (look & 2)
        look = outOfWall(si);
    if (standable(uint8_t(look)))
        return;
    if (b(ram::kLevel) == 0xc && sb(ram::kKidFlash) < 0 && b(uint16_t(si + 0x1b)) == 1) {
        const uint16_t room = w(uint16_t(si + 0x1c));
        if (room == 1 || (uint8_t(room) == 0xc && w(ram::kLookColumn) >= 6)) {
            // level 12's hidden floor appears under him
            uint16_t bx;
            int cx;
            if (findObject(0x80, bx, cx))
                return;
            bx = freeObject();
            setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) + 1));
            setB(bx, 0x80);
            setB(uint16_t(bx + 1), uint8_t(w(ram::kLookRoom)));
            const uint16_t row = w(ram::kLookRow);
            setB(uint16_t(bx + 3), uint8_t(row));
            setW(uint16_t(bx + 0xa), uint16_t(rowBottom(row + 1)));
            setB(uint16_t(bx + 2), uint8_t(w(ram::kLookColumn)));
            setW(uint16_t(bx + 8), uint16_t(w(ram::kLookColumn) * 16 + 8));
            setB(uint16_t(bx + 4), 0x7f);
            setB(uint16_t(bx + 6), 0xff);
            ++mapByte(levelMap::kTiles + w(ram::kLookIndex));
            return;
        }
    }
    // 1000:279a
    setB(0xf25e, 0);
    setB(uint16_t(si + 0x23), 0);
    setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) + 1));
    setW(kRow, uint16_t(w(kRow) + 1));
    startSlicers(si);
    const uint8_t frame = b(uint16_t(si + 2));
    setB(0xf25e, frame);
    int n = 7;
    if (frame == 0xd) {
        n = 0x13;
    } else if (frame == 0x1a) {
        n = 0x12;
    } else if (frame == 0x2c) {
        n = 0x15;
    } else if (frame >= 0x51 && frame < 0x56) {
        setW(uint16_t(si + 4), uint16_t(xFacing(si, 7)));
        setColumn(si);
        n = 0x13;
    } else if (frame >= 0x96 && frame < 0xb4) {
        if (b(si) >= 2) {
            if (sb(uint16_t(si + 0x1e)) < 0) {
                n = 0x52;
            } else {
                setB(0xf25f, 0);
                n = 0x53;
            }
        } else {
            setB(0xf25f, 1);
            n = 0x51;
        }
    }
    setSequence(si, n);
    runSequence(si);
    setColumn(si);
    setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) + 1));
    setW(kRow, uint16_t(w(kRow) + 1));
    if (wallSide(si, lookHere(si))) {
        outOfWall(si);
        return;
    }
    if (!wallSide(si, lookAhead(si)))
        return;
    if (b(0xf25e) == 0x2c && edgeDistance(si) < 6) {
        setSequence(si, 0x68);
        runSequence(si);
        setColumn(si);
        return;
    }
    setW(uint16_t(si + 4), uint16_t(xFacing(si, -1)));
    setColumn(si);
}

bool Play::wallSide(uint16_t si, uint16_t look) const
{
    // 1000:4c39 (carry): a wall, or seen from its side
    if (look & 2)
        return true;
    if (b(uint16_t(si + 3)) & 0x80)
        return false;
    const uint8_t kind = uint8_t(look) >> 3;
    return kind == 1 || kind == 0x10;
}

uint16_t Play::outOfWall(uint16_t si)
{
    // 1000:2860: out of the wall he is in, to the nearer side
    int ax = edgeDistance(si);
    if (ax < 8) {
        if (b(uint16_t(si + 1)) == 4 && sb(uint16_t(si + 0x1e)) > 0) {
            setB(uint16_t(si + 0x1e), 0);
            ax -= 0x10;
        } else if (lookAhead(si) & 2) {
            ax = (lookAhead2(si) & 2) ? -edgeDistance(si) - 8 : -edgeDistance(si) + 8;
        } else {
            ax = edgeDistance(si) + 4;
        }
    } else {
        ax = (lookAhead2(si) & 2) ? -edgeDistance(si) - 8 : -edgeDistance(si) + 8;
    }
    setW(uint16_t(si + 4), uint16_t(xFacing(si, ax)));
    setColumn(si);
    return lookHere(si);
}

// ---------------------------------------------------------------- what the feet press

void Play::pressFloor(uint16_t si)
{
    // 1000:28b1
    const uint8_t frame = b(uint16_t(si + 2));
    uint16_t look;
    if ((frame >= 0x57 && frame < 0x64) || (frame >= 0x87 && frame < 0x8d)) {
        look = lookAbove(si);
    } else {
        const uint8_t action = b(uint16_t(si + 1));
        if (action != 7 && action != 5 && action >= 2)
            return;
        if (frame == 0x4f) {
            if ((uint8_t(lookAbove(si)) >> 3) == 1)
                shakeLoose();
            return;
        }
        if (!(b(uint16_t(si + 0x19)) & 0x40))
            return;
        look = lookHere(si);
    }
    uint8_t kind = uint8_t(look) >> 3;
    if (kind == 2 || kind == 3) {
        uint16_t bx;
        int cx;
        if (findObject(kind, bx, cx) && (b(uint16_t(bx + 4)) & 0x60))
            return;
        if (b(uint16_t(si + 0x25)) != 0) {
            setW(0xf06c, 1);
            plateLinks(kind);
        } else {
            pressPlate(kind == 2 ? 0xff : kind);
        }
        return;
    }
    if (kind == 1) {
        setB(0xf218, 1);
        shakeLoose();
    }
}

void Play::shakeLoose()
{
    // 1000:2d68: the loose floor here starts to fall
    uint16_t bx;
    int cx;
    bool found = findObject(1, bx, cx);
    while (found) {
        if (b(uint16_t(bx + 4)) == 0) {
            setB(uint16_t(bx + 4), 1);
            setB(uint16_t(bx + 5), 0xa);
            return;
        }
        found = findNextObject(1, bx, cx);
    }
}

void Play::spikesAhead(uint16_t si)
{
    // 1000:293c: the spikes in the columns he stands over come out
    const int last = columnOf(sw(0xf05e)) - 6;
    if (last < 0)
        return;
    int column = columnOf(sw(0xf05c)) - 6;
    for (;;) {
        setW(0xf070, uint16_t(column));
        spikesIn(si, column);
        column = sw(0xf070);
        if (column == last)
            return;
        ++column;
    }
}

void Play::spikesIn(uint16_t si, int column)
{
    // 1000:2964: down the column from his row
    setW(ram::kLookColumn, uint16_t(column));
    setW(ram::kLookRow, uint16_t(w(kRow) - 1));
    setW(ram::kLookRoom, w(uint16_t(si + 0x1c)));
    for (int guard = 0; guard < 8; ++guard) {
        const uint16_t look = tileAt();
        if ((uint8_t(look) >> 3) == 5) {
            spikesOut(uint8_t(look >> 8));
            return;
        }
        if (standable(uint8_t(look)))
            return;
        if (w(ram::kLookRoom) >= 0x18 || w(ram::kLookRoom) != w(uint16_t(si + 0x1c)))
            return;
        setW(ram::kLookRow, uint16_t(w(ram::kLookRow) + 1));
    }
}

void Play::spikesOut(uint8_t ah)
{
    // 1000:2f3d
    uint8_t al;
    if (ah == 0) {
        al = 1;
    } else {
        if (!(ah & 0x80) || ah == 0xff)
            return;
        mapByte(levelMap::kMods + w(ram::kLookIndex)) = 0x8f;
        return;
    }
    spikesState(al);
}

void Play::spikesState(uint8_t al)
{
    // 1000:2f5b
    uint16_t bx;
    int cx;
    if (findObject(5, bx, cx)) {
        setB(uint16_t(bx + 4), al);
        if (b(uint16_t(bx + 6)) == 0xff)
            return;
    }
    sound(0x16);
}

void Play::spikesUnderFeet(uint16_t si)
{
    // 1000:29a0
    const uint16_t look = tileAt(w(uint16_t(si + 0x1c)), sw(kColumn) - 3, sw(kRow) - 1);
    if ((uint8_t(look) >> 3) != 5)
        return;
    const uint8_t frame = b(uint16_t(si + 2));
    if (frame < 7)
        return;
    if (frame < 0xf) {
        if (spikeState(uint8_t(look >> 8)) >= 2)
            impaled(si);
        return;
    }
    if ((frame == 0x1a || frame == 0x2b) && spikeState(uint8_t(look >> 8)) != 0)
        impaled(si);
}

void Play::impaled(uint16_t si)
{
    // 1000:1edc
    mapByte(levelMap::kMods + w(ram::kLookIndex)) = 0xff;
    spikesState(0xff);
    setW(uint16_t(si + 6), uint16_t(rowBottom(sw(kRow))));
    setW(uint16_t(si + 4), uint16_t(roomX(w(ram::kLookColumn) * 16) + 0xa));
    setW(uint16_t(si + 4), uint16_t(xFacing(si, 8)));
    setB(uint16_t(si + 0x1f), 0);
    sound(0xd);
    hurt(si, 0x64);
    kidSound(si, 0);
    setSequence(si, 0x33);
    runSequence(si);
}

void Play::slicerCuts(uint16_t si)
{
    // 1000:29e6: a slicer closing on a column he is in
    setW(ram::kLookRow, uint16_t(w(kRow) - 1));
    for (int bx = 9; bx >= 0; --bx) {
        setW(ram::kLookColumn, uint16_t(bx));
        if (b(uint16_t(kSides + bx)) != 0xff)
            continue;
        setW(ram::kLookRoom, uint16_t(int16_t(int8_t(uint8_t(b(uint16_t(kRooms + bx)) - 1)))));
        const uint16_t look = tileAt();
        if ((uint8_t(look) >> 3) == 0xb && ((look >> 8) & 0x7f) == 2) {
            slicerCut(si);
            return;
        }
    }
}

void Play::slicerCut(uint16_t si)
{
    // 1000:2a24: cut in two (the slicer's tile in ram::kLookIndex)
    mapByte(levelMap::kMods + w(ram::kLookIndex)) |= 0x80;
    if (b(uint16_t(si + 2)) == 0xb2)
        return;
    setW(uint16_t(si + 4), uint16_t(w(ram::kLookColumn) * 16 + 7));
    setW(uint16_t(si + 4), uint16_t(xFacing(si, 7)));
    setW(uint16_t(si + 6), uint16_t(rowBottom(w(ram::kLookRow) + 1)));
    hurtSound(si);
    hurt(si, 0x64);
    kidSound(si, 0);
    setSequence(si, 0x36);
    runSequence(si);
}

void Play::landingShakes()
{
    // 1000:410f: a jump's landing (jaru, jard) shakes the loose floors
    if (b(ram::kLevel) == 0xd)
        return;
    int ax;
    if (b(0xf271) != 0)
        ax = sw(kRow) - 1;
    else if (b(0xf272) != 0)
        ax = sw(kRow);
    else
        return;
    setW(0xf271, 0);
    setW(ram::kLookRow, uint16_t(ax - 1));
    shakeFloors();
}

} // namespace pop1towns
