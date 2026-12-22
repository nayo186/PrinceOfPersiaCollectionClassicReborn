// The guards of the FM Towns game (see play.h): the skeleton that wakes on
// level 3, whether the guard sees the kid, its turn, what stops it, and its
// coming into and going out of a room (each room keeps its guard).

#include "core/pop1towns/play.h"

#include "core/pop1towns/level.h"

namespace pop1towns {

namespace {
constexpr uint16_t kSeesKid = 0xf265;   // 0 no, 1 with something between, 2 yes
constexpr uint16_t kSeeFrom = 0xf12c;   // the x looked at, and to
constexpr uint16_t kSeeTo = 0xf12e;
// Each room's guard (24 rooms): its tile (0x1e and up: none), facing, x,
// sequence (low and high byte; high 0: a new one) and skill
constexpr uint16_t kRoomGuardTile = 0xe74a;
constexpr uint16_t kRoomGuardFacing = 0xe762;
constexpr uint16_t kRoomGuardX = 0xe77a;
constexpr uint16_t kRoomGuardSeqLow = 0xe792;
constexpr uint16_t kRoomGuardSkill = 0xe7aa;
constexpr uint16_t kRoomGuardSeqHigh = 0xe7c2;
// The guards' lives and colours, in MAIN.COM
constexpr uint16_t kExtraLife = 0xb622;   // by skill
constexpr uint16_t kLevelLife = 0xb63a;   // by level
constexpr uint16_t kSkillColour = 0xb62e;
constexpr uint16_t kLevelColour = 0xb648;
} // namespace

uint16_t Play::tileAt(int room, int column, int row)
{
    // 1000:4d57
    setW(ram::kLookRoom, uint16_t(room & 0xff));
    setW(ram::kLookColumn, uint16_t(column));
    setW(ram::kLookRow, uint16_t(row));
    return tileAt();
}

int Play::columnOf(int x)
{
    // 1000:4a5f: the column of x (from 3: the room's first is 3), what is
    // left in 0xf052
    x = int16_t(uint16_t(x - 8));
    setW(0xf052, uint16_t(x & 0xf));
    return (x >> 4) + 3;
}

void Play::skeletonWakes()
{
    // 1000:3057: level 3's skeleton, when the kid comes back by column 5 or
    // 6 of its room after the exit opened
    if (b(ram::kLevel) != 3)
        return;
    const uint16_t si = ram::kGuard;
    if ((b(uint16_t(si + 3)) & 0x7f) != 0x56 || b(ram::kRoom) != 0 || b(0xf212) == 0)
        return;
    const uint8_t column = b(0xe6e0);
    if (column != 5 && column != 6)
        return;
    const uint8_t kind = uint8_t(tileAt(b(ram::kRoom), 5, 1)) >> 3;
    if (kind != 0xf)
        return;
    // 1000:3100: the skeleton's tile becomes the floor
    removeObject(kind);
    ++mapByte(levelMap::kTiles + w(ram::kLookIndex));
    setW(uint16_t(si + 0x1c), b(ram::kRoom));
    setB(uint16_t(si + 0x1b), 2);
    setW(0xf11a, 2);
    setW(uint16_t(si + 6), uint16_t(rowBottom(2)));
    setB(uint16_t(si + 0x1a), 8);
    setW(0xf118, 8);
    setW(uint16_t(si + 4), uint16_t(8 * 16 - 0x21));
    setB(uint16_t(si + 3), 0);
    setSequence(si, 0x58);
    runSequence(si);
    setB(uint16_t(si + 0x24), 0xff);
    setB(uint16_t(si + 0x25), 0xff);
    setB(uint16_t(si + 0x27), 2);
    setB(0xf218, 0);
    setB(0xf219, 0);
    setW(uint16_t(si + 0x1e), 0);
    setB(uint16_t(si + 0x23), 2);
    setB(si, 4);
}

uint16_t Play::lookSee(int x)
{
    // 1000:3222: the tile at x in the kid's row
    const uint16_t di = ram::kKid;
    return tileAt(w(uint16_t(di + 0x1c)), columnOf(x) - 3, b(uint16_t(di + 0x1b)) - 1);
}

void Play::guardSees()
{
    // 1000:3113
    const uint16_t si = ram::kGuard;
    const uint16_t di = ram::kKid;
    const uint8_t type = b(si);
    if (type == 0x18)
        return;
    setB(kSeesKid, 0);
    if (type == 1 && b(ram::kLevel) != 0xc)
        return;
    const uint8_t frame = b(uint16_t(di + 2));
    if (frame == 0 || (frame >= 0xdb && frame < 0xe5))
        return;
    if ((b(uint16_t(si + 3)) & 0x7f) == 0x56 || b(uint16_t(si + 0x25)) == 0 || b(uint16_t(di + 0x25)) == 0)
        return;
    if (w(uint16_t(di + 0x1c)) != w(uint16_t(si + 0x1c)))
        return;
    if (uint8_t((int16_t(uint16_t(w(uint16_t(di + 6)) + 0x37))) >> 6) != b(uint16_t(si + 0x1b)))
        return;
    setB(kSeesKid, 2);
    setW(kSeeFrom, uint16_t(b(uint16_t(di + 0x1a)) * 16 - 0x28));
    setW(kSeeTo, uint16_t(b(uint16_t(si + 0x1a)) * 16 - 0x28));
    if (sw(kSeeFrom) >= sw(kSeeTo)) {
        const uint16_t t = w(kSeeTo);
        setW(kSeeTo, w(kSeeFrom));
        setW(kSeeFrom, t);
    }
    if ((uint8_t(lookSee(sw(kSeeFrom))) >> 3) == 0xb)
        setW(kSeeFrom, uint16_t(w(kSeeFrom) + 0x10));
    if ((uint8_t(lookSee(sw(kSeeTo))) >> 3) == 4)
        setW(kSeeTo, uint16_t(w(kSeeTo) - 0x10));
    if (sw(kSeeTo) >= sw(kSeeFrom)) {
        while (sw(kSeeFrom) <= sw(kSeeTo)) {
            const uint16_t look = lookSee(sw(kSeeFrom));
            const uint8_t al = uint8_t(look);
            const uint8_t kind = al >> 3;
            if ((al & 2) || kind == 0x10) {
                setB(kSeesKid, 0);
                return;
            }
            bool between;
            if (kind == 1 || kind == 0xb)
                between = true;
            else if (kind == 4)
                between = (look >> 8) < 0x70;
            else
                between = !standable(al);
            if (between)
                setB(kSeesKid, 1);
            setW(kSeeFrom, uint16_t(w(kSeeFrom) + 0x10));
        }
    }
    if (b(ram::kLevel) == 0xe && b(0xf212) == 0)
        setB(kSeesKid, 0);
}

// ---------------------------------------------------------------- the guard's turn

void Play::guardTurn()
{
    // 1000:3544
    const uint16_t si = ram::kGuard;
    const uint16_t di = ram::kKid;
    setB(uint16_t(si + 0x2a), b(uint16_t(si + 2)));
    placeFromFrame(si);
    if ((b(uint16_t(si + 3)) & 0x7f) == 0x56)
        return;
    setColumn(si);
    shadowMerges(si, di);
    guardControl(si, di);
    if (uint8_t(w(uint16_t(si + 0x1c))) != b(ram::kRoom))
        return;
    runSequence(si);
    const int16_t x = sw(uint16_t(si + 4));
    if (x <= -0x10 || x > 0xae)
        return;
    fallSpeed(si);
    fallMove(si);
    framePlace(si);
    setColumn(si);
    frameBox(si);
    guardBumps(si);
    landOrGrab(si);
    pressFloor(si);
    spikesAhead(si);
    spikesUnderFeet(si);
    guardSlicer(si);
}

void Play::guardControl(uint16_t si, uint16_t di)
{
    // 1000:35a0
    if (b(si) == 0x18) {
        guardMind(si, di);
        return;
    }
    uint8_t al = b(uint16_t(si + 0x22));
    const bool alive = al == 0 && b(uint16_t(si + 0x25)) != 0;
    if (!alive) {
        if (al == 0) {
            al = 0xff;
            setB(uint16_t(si + 0x22), al);
        }
        if (al == 0xff) {
            setB(uint16_t(si + 0x22), 0xfe);
            setB(uint16_t(si + 0x25), 0);
            guardDies(si);
        }
        if (b(si) == 1) {
            removeGuard(si);
            return;
        }
    }
    guardMind(si, di);
    control(si, di);
}

void Play::lifeUp(uint16_t si)
{
    // 1000:4f04: one life more (up to 10), all of them filled
    uint8_t max = b(uint16_t(si + 0x24));
    if (max < 0xa) {
        ++max;
        setB(uint16_t(si + 0x24), max);
        song(0xc, 0);
    }
    setB(uint16_t(si + 0x25), max);
}

void Play::guardDies(uint16_t si)
{
    // 1000:3b3f
    const uint8_t level = b(ram::kLevel);
    if (level == 0xe) {
        setB(0xf212, 2);
    } else if (level == 0xd) {
        tileAt(0x17, 0, 0);
        raisePlate(0);
        setB(0xf212, 1);
    } else {
        if (b(si) != 1)
            song(8, 0);
        return;
    }
    setB(0xf21d, 7);
    setB(0xf21e, 0xa);
    song(8, 0);
}

void Play::removeGuard(uint16_t si)
{
    // 1000:3b81
    if (b(ram::kLevel) != 0xc)
        setB(si, 2);
    setB(uint16_t(si + 3), 0x56);
    setB(uint16_t(si + 1), 0);
    setB(uint16_t(si + 0x25), 0);
}

// ---------------------------------------------------------------- what stops the guard

void Play::guardBumps(uint16_t si)
{
    // 1000:3c55: fighting, pushed back out of a wall or a gate
    if (b(uint16_t(si + 1)) != 1 || b(uint16_t(si + 0x25)) == 0 || b(uint16_t(si + 0x23)) < 2)
        return;
    uint16_t look = lookHere(si);
    uint8_t kind = uint8_t(look) >> 3;
    bool blocked = false;
    if (look & 2) {
        blocked = true;
    } else if (kind == 0x10 && (look & 1) && !gateBehind(si)) {
        blocked = true;
    } else if (kind == 4 && !gateOpen(uint8_t(look >> 8)) && !gateBehind(si)) {
        blocked = true;
    } else if (b(uint16_t(si + 3)) & 0x80) {
        setW(ram::kLookColumn, uint16_t(w(ram::kLookColumn) - 1));
        look = tileAt();
        kind = uint8_t(look) >> 3;
        blocked = (kind == 0x10 && (look & 1)) || (kind == 4 && !gateOpen(uint8_t(look >> 8)));
    }
    if (!blocked)
        return;
    framePlace(si);
    frameBox(si);
    look = tileAt();
    setW(0xf04c, look);
    if (!blockStops(si, look))
        return;
    const int ax = pushOut(si);
    if (ax >= 0)
        return;
    setW(uint16_t(si + 4), uint16_t(xFacing(si, -ax)));
    setSequence(si, 0x41);
    runSequence(si);
    setColumn(si);
}

bool Play::gateBehind(uint16_t si)
{
    // 1000:3d34 (carry): facing right, already past the block's near side
    if (!(b(uint16_t(si + 3)) & 0x80))
        return false;
    const int bx = blockKind(w(0xf04c));
    return int16_t(uint16_t(w(0xf064) + b(uint16_t(0x4be6 + bx)) - w(0xf062))) >= 0;
}

int Play::pushOut(uint16_t si)
{
    // 1000:3ce7: how far from the block (negative: into it)
    const int bx = blockKind(w(0xf04c));
    if (bx == 0)
        return -1;
    if (!(b(uint16_t(si + 3)) & 0x80))
        return int16_t(uint16_t(w(0xf064) + b(uint16_t(0x4be6 + bx)) - w(0xf062)));
    const uint16_t ax = uint16_t(w(0xf064) + 0xf - b(uint16_t(0x4beb + bx)));
    return int16_t(uint16_t(w(0xf060) - ax));
}

void Play::guardSlicer(uint16_t si)
{
    // 1000:3d56: a slicer closing on the guard
    if (slicerOn(si, lookHere(si)))
        return;
    setW(ram::kLookColumn, uint16_t(w(ram::kLookColumn) + 1));
    slicerOn(si, tileAt());
}

bool Play::slicerOn(uint16_t si, uint16_t look)
{
    // 1000:3d65
    if ((uint8_t(look) >> 3) != 0xb || ((look >> 8) & 0x7f) != 2)
        return false;
    setW(0xf064, uint16_t(w(ram::kLookColumn) * 16 + 0x38));
    const int room = w(ram::kLookRoom);
    const int column = sw(ram::kLookColumn);
    const int row = sw(ram::kLookRow);
    if (int16_t(blockLeft(room, column, row)) >= sw(0xf062))
        return false;
    if (int16_t(blockRight(room, column, row)) <= sw(0xf060))
        return false;
    if (b(uint16_t(si + 2)) != 0xb2 && b(uint16_t(si + 0x22)) != 0)
        setB(uint16_t(si + 3), b(uint16_t(si + 3)) ^ 0x80);
    tileAt();
    slicerCut(si);
    return true;
}

// ---------------------------------------------------------------- rooms

void Play::guardLeaves()
{
    // 1000:3b98: the guard fallen out of the room
    const uint16_t si = ram::kGuard;
    if ((b(uint16_t(si + 3)) & 0x7f) == 0x56 || w(uint16_t(si + 6)) < 0xe0)
        return;
    const uint8_t type = b(si);
    if (type == 1) {
        if (b(uint16_t(si + 1)) == 4)
            removeGuard(si);
        return;
    }
    if (type == 4) {
        const uint16_t room = uint16_t(int16_t(int8_t(roomBelow(w(uint16_t(si + 0x1c))))));
        setW(uint16_t(si + 0x1c), room);
        if (room == 2) {
            // level 3's skeleton falls to the room below
            hurtSound(si);
            setW(uint16_t(si + 4), 0x55);
            setB(uint16_t(si + 3), b(uint16_t(si + 3)) | 0x80);
            setB(uint16_t(si + 0x1b), 2);
            storeGuard(si);
            return;
        }
    }
    guardDies(si);
    setB(uint16_t(kRoomGuardTile + b(ram::kRoom)), 0xff);
    setB(uint16_t(si + 3), 0x56);
    setB(uint16_t(si + 0x25), 0);
}

void Play::storeGuard(uint16_t si)
{
    // 1000:3bf2: the guard kept in its room's places
    if ((b(uint16_t(si + 3)) & 0x7f) == 0x56)
        return;
    const uint8_t type = b(si);
    if (type == 1 || type == 0x18)
        return;
    setW(ram::kLookColumn, 0);
    setW(ram::kLookRow, uint16_t(int8_t(b(uint16_t(si + 0x1b))) - 1));
    const uint8_t index = tileIndex();
    const uint16_t bx = w(uint16_t(si + 0x1c));
    setB(uint16_t(kRoomGuardTile + bx), index);
    setB(uint16_t(kRoomGuardX + bx), uint8_t(w(uint16_t(si + 4))));
    setB(uint16_t(kRoomGuardFacing + bx), b(uint16_t(si + 3)) ^ 0x80);
    setB(uint16_t(kRoomGuardSkill + bx), b(uint16_t(si + 0x27)));
    if (b(uint16_t(si + 0x25)) != 0) {
        setB(uint16_t(kRoomGuardSeqHigh + bx), 0);
    } else {
        setB(uint16_t(kRoomGuardSeqLow + bx), uint8_t(w(uint16_t(si + 8))));
        setB(uint16_t(kRoomGuardSeqHigh + bx), uint8_t(w(uint16_t(si + 8)) >> 8));
    }
    setB(uint16_t(si + 3), 0x56);
    setB(uint16_t(si + 0x25), 0);
}

uint8_t Play::tileIndex() const
{
    // 1000:4ccd: row * 10 + column in the room (0x1e outside it)
    const int16_t row = sw(ram::kLookRow);
    if (row < 0)
        return uint8_t(w(ram::kLookColumn));
    const uint16_t column = w(ram::kLookColumn);
    if (row >= 3 || column >= 0xa)
        return 0x1e;
    return uint8_t(row * 10 + column);
}

void Play::guardEnters()
{
    // 1000:3234: the room's guard, when the kid comes in
    const uint16_t si = ram::kGuard;
    const uint8_t level = b(ram::kLevel);
    const uint8_t room = b(ram::kRoom);
    setB(0xf217, 0);
    if (level == 5 && room == 0x17) {
        const uint8_t kind = uint8_t(tileAt(0x17, 3, 0)) >> 3;
        if (kind >= 6 && kind < 0xb)
            copyKid(0xb672);
        return;
    }
    if (level == 6 && room == 0) {
        setB(0xf212, 0x4d);
        copyKid(0xb67b);
        return;
    }
    if (level == 0xc) {
        if (b(0xf212) != 0 || b(ram::kKidFlash) != 0 || room != 0xe)
            return;
        if ((uint8_t(tileAt(0xe, 1, 0)) >> 3) == 0xc)
            return;
        setB(0xf223, 0);
        setB(0xf212, 1);
        copyKid(0xb684);
        return;
    }
    if (level == 0xe) {
        if (b(0xf212) != 0 || room != 0)
            return;
        copyKid(0xb68d);
        setB(si, 2);
        setB(uint16_t(si + 3), 0x80);
        setB(uint16_t(si + 0x24), 9);
        setB(uint16_t(si + 0x25), 9);
        setB(uint16_t(si + 0x27), 0xa);
        return;
    }
    if (level == 3 && room == 0x12) {
        skeletonStands(si);
        return;
    }
    const uint8_t index = b(uint16_t(kRoomGuardTile + room));
    if (index >= 0x1e) {
        const uint8_t type = b(si);
        if (type != 1 && type != 0x18)
            return;
        if (type == 0x18 && b(0xf212) != 0xff)
            setB(0xf212, 1);
        setB(si, 2);
        setB(uint16_t(si + 3), 0x56);
        setB(uint16_t(si + 0x25), 0);
        return;
    }
    setW(uint16_t(si + 0x1c), room);
    const int column = index % 10;
    const int row = index / 10 + 1;
    setB(uint16_t(si + 0x1a), uint8_t(column));
    setB(uint16_t(si + 0x1b), uint8_t(row));
    setW(0xf118, uint16_t(column));
    setW(0xf11a, uint16_t(row));
    setW(uint16_t(si + 6), uint16_t(rowBottom(row)));
    const uint8_t x = b(uint16_t(kRoomGuardX + room));
    setW(uint16_t(si + 4), uint16_t(x >= 0xf0 ? 0xff00 | x : x));
    setB(uint16_t(si + 3), b(uint16_t(kRoomGuardFacing + room)) ^ 0x80);
    setB(uint16_t(si + 0x2b), 0);
    setB(si, level == 3 ? 4 : 2);
    const uint8_t high = b(uint16_t(kRoomGuardSeqHigh + room));
    if (high == 0) {
        if (b(si) == 4) {
            setB(uint16_t(si + 0x23), 2);
            setSequence(si, 0x3f);
        } else {
            setB(uint16_t(si + 0x23), 0);
            setSequence(si, 0x4d);
        }
    } else {
        setB(uint16_t(si + 9), high);
        setB(uint16_t(si + 8), b(uint16_t(kRoomGuardSeqLow + room)));
    }
    if (w(0xcd1e) == 6) {
        setSequence(si, 0x16);
        runSequence(si);
    }
    runSequence(si);
    const uint8_t frame = b(uint16_t(si + 2));
    if (frame == 0xb1 || frame == 0xb2 || frame == 0xb9) {
        setB(uint16_t(si + 0x25), 0);
        setB(uint16_t(si + 0x22), 0xfe);
    } else {
        setB(0xf218, 0);
        setB(0xf219, 0);
        setB(0xf21a, 0);
        const uint8_t life = uint8_t(b(uint16_t(kLevelLife + level)) + b(uint16_t(kExtraLife + b(uint16_t(si + 0x27)))));
        setB(uint16_t(si + 0x24), life);
        setB(uint16_t(si + 0x25), life);
        setB(uint16_t(si + 0x22), 0);
    }
    setW(uint16_t(si + 0x1e), 0);
    setB(uint16_t(si + 1), 1);
    uint8_t skill = b(uint16_t(kRoomGuardSkill + room));
    if (skill >= 0xc)
        skill = 3;
    setB(uint16_t(si + 0x27), skill);
    setB(uint16_t(si + 0x29), uint8_t((b(uint16_t(kSkillColour + skill)) ^ b(uint16_t(kLevelColour + level))) & 1));
}

void Play::skeletonStands(uint16_t si)
{
    // 1000:3414: level 3's skeleton, already up
    setW(uint16_t(si + 0x1c), b(ram::kRoom));
    setB(uint16_t(si + 0x1b), 2);
    setW(0xf11a, 2);
    setW(uint16_t(si + 6), uint16_t(rowBottom(2)));
    setB(uint16_t(si + 0x1a), 5);
    setW(0xf118, 5);
    setW(uint16_t(si + 4), uint16_t(5 * 16 - 0x28));
    setB(uint16_t(si + 3), 0x80);
    setSequence(si, 0x5a);
    runSequence(si);
    setB(uint16_t(si + 0x24), 0xff);
    setB(uint16_t(si + 0x25), 0xff);
    setB(uint16_t(si + 0x27), 5);
    setB(0xf218, 0);
    setB(0xf219, 0);
    setW(uint16_t(si + 0x1e), 0);
    setB(uint16_t(si + 0x23), 2);
    setB(si, 4);
}

void Play::copyKid(uint16_t bx)
{
    // 1000:34d2: a copy of the kid (the shadow, the princess...) placed as
    // the table at bx says
    for (int k = 0; k < 0x40; ++k)
        setB(uint16_t(ram::kGuard + k), b(uint16_t(ram::kKid + k)));
    const uint16_t si = ram::kGuard;
    setB(uint16_t(si + 2), b(bx));
    uint8_t al = b(uint16_t(bx + 1));
    setW(uint16_t(si + 4), uint16_t(al >= 0xf0 ? 0xff00 | al : al));
    al = b(uint16_t(bx + 2));
    setW(uint16_t(si + 6), uint16_t(al >= 0xf0 ? 0xff00 | al : al));
    setB(uint16_t(si + 3), b(uint16_t(bx + 3)) ^ 0x80);
    setB(uint16_t(si + 0x1a), uint8_t(b(uint16_t(bx + 4)) + 3));
    setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(bx + 5)) + 1));
    setB(uint16_t(si + 1), b(uint16_t(bx + 6)));
    setSequence(si, w(uint16_t(bx + 7)));
    setB(si, 1);
    setB(uint16_t(si + 0x27), 3);
    setB(uint16_t(si + 0x24), 4);
    setB(uint16_t(si + 0x25), 4);
    setB(0xe748, 0);
}

bool Play::standable(uint8_t al) const
{
    // 1000:4bf0 (false: carry): not a wall, and a floor or kind 1
    if (al & 2)
        return false;
    return (al & 1) || (al >> 3) == 1;
}

} // namespace pop1towns
