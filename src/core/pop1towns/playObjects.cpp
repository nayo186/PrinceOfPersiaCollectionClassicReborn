// What moves on its own in the FM Towns game (see play.h): the floors that
// shake and fall, the plates and what they open or close, the gates, the
// spikes, the flasks' bubbles, the slicers, the swords' glint, the exit
// door. An object is 14 bytes from ram::kObjects: its type, room, column,
// row, state (+4), two more (+5 to +7), x (+8), y (+0xa) and its speed
// (+0xc). Its tile's modifier in the map (0xdd0) is its position.

#include "core/pop1towns/play.h"

#include "core/pop1towns/level.h"

namespace pop1towns {

namespace {
constexpr uint16_t kModifier = 0xf263;   // the tile's modifier being worked on
constexpr uint16_t kGateStep = 0x4629;   // a gate's step by its state (1 to 3)
constexpr uint16_t kCloseStep = 0x462c;  // and closing (from state 4)
constexpr uint16_t kLinkPlace = 0x10a0;  // the map's links: each a place,
constexpr uint16_t kLinkMore = 0x11a0;   // its room's high bits and a timer
constexpr uint16_t kSequences = 0xb6c6;  // the sequences' addresses
} // namespace

uint16_t Play::tileAt()
{
    return pop1towns::tileAt(ram_);
}

uint8_t Play::random()
{
    return ram_.random();
}

uint8_t Play::random2()
{
    // 1000:4e0a: the same with its own seed
    const uint16_t seed = w(0xf277);
    uint16_t ax = uint16_t(seed << 1 | seed >> 15);
    if (seed & 0x80)
        ax ^= 1;
    ax = uint16_t((ax + 1) ^ seed);
    setW(0xf277, ax);
    return uint8_t(ax ^ ax >> 8);
}

uint8_t Play::roomBelow(int room)
{
    return uint8_t(ram_.map[levelMap::kLinks + size_t(room & 0xffff) * 4 + 3] - 1);
}

void Play::hurt(uint16_t si, uint8_t al)
{
    if (b(si) != 4 && b(uint16_t(si + 0x25)) != 0)
        setB(uint16_t(si + 0x2b), 0xff);
    const uint8_t life = b(uint16_t(si + 0x25));
    setB(uint16_t(si + 0x25), life > al ? uint8_t(life - al) : 0);
}

void Play::setSequence(uint16_t si, int n)
{
    const int k = n - 1;
    if (k < 0 || k >= 0x75)
        return;
    setW(uint16_t(si + 8), w(uint16_t(kSequences + 2 * k)));
}

int Play::xFacing(uint16_t si, int ax) const
{
    if (!(b(uint16_t(si + 3)) & 0x80))
        ax = -ax;
    return int16_t(uint16_t(ax + w(uint16_t(si + 4))));
}

void Play::kidSound(uint16_t si, uint8_t al)
{
    if (si == ram::kKid)
        setB(0xf276, al);
}

void Play::sound(uint8_t n)
{
    // 1000:8866: queued (up to 8) for 1000:88a9
    if (w(0xcd1e) != 0 || b(0xf26e) != 0 || b(ram::kLevel) == 0xf)
        return;
    const uint8_t count = b(0xf180);
    if (count >= 8)
        return;
    setB(uint16_t(0xf180 + count + 1), n);
    setB(0xf180, uint8_t(count + 1));
}

void Play::soundIfSeen(uint16_t si, uint8_t al)
{
    // 1000:881e: a gate's sound when it is in this room (or the left one's
    // last column)
    if (!(al & 1))
        return;
    const uint8_t room = b(uint16_t(si + 1));
    if (b(ram::kLevel) == 3 && room == 1) {
        sound(0xb);
        return;
    }
    if (room == b(ram::kRoomLeft)) {
        if (b(uint16_t(si + 2)) == 9)
            sound(0xb);
        return;
    }
    if (room == b(ram::kRoom) && b(uint16_t(si + 2)) != 9)
        sound(0xb);
}

void Play::song(uint8_t n, uint8_t ah)
{
    setB(0xf26a, n);
    setB(0xf26b, 0);
    setB(0xf270, ah);
}

void Play::animateObjects()
{
    // 1000:4189: each object in use, then whether a falling floor hits the kid
    const int count = w(ram::kObjectCount);
    uint16_t si = ram::kObjects;
    for (int k = 0; k < count; ++k) {
        while (b(si) == 0)
            si = uint16_t(si + ram::kObjectSize);
        animateObject(si);
        floorHits(si);
        si = uint16_t(si + ram::kObjectSize);
    }
}

void Play::animateObject(uint16_t si)
{
    // 1000:41b0, the table 1000:41c6
    switch (b(si)) {
    case 1: looseFloor(si); break;
    case 2:
    case 3: plate(si); break;
    case 4: gate(si); break;
    case 5: spikes(si); break;
    case 6:
    case 7: flaskBubbles(si); break;
    case 0xb: slicer(si); break;
    case 0xc: sword(si); break;
    case 0xe: exitDoor(si); break;
    case 0x11: bubble(si); break;
    default: break;
    }
}

void Play::bubble(uint16_t si)
{
    setB(uint16_t(si + 5), b(uint16_t(si + 5)) & 4);
    uint8_t al = uint8_t((random() & 7) + b(uint16_t(si + 7)));
    if (al >= 0x10) {
        setB(uint16_t(si + 5), b(uint16_t(si + 5)) | (random() & 3));
        al &= 0xf;
    }
    setB(uint16_t(si + 7), al);
}

void Play::looseFloor(uint16_t si)
{
    const uint8_t state = b(uint16_t(si + 4));
    if (state == 0xff)
        return;
    if (state == 0) {
        // 1000:42c7: shaking
        if (b(uint16_t(si + 6)) != 0) {
            setB(uint16_t(si + 7), uint8_t(b(uint16_t(si + 7)) - 1));
            if (b(uint16_t(si + 7)) == 0)
                setB(uint16_t(si + 6), 0);
        }
        return;
    }
    if (state == 1) {
        // about to fall
        setB(uint16_t(si + 5), uint8_t(b(uint16_t(si + 5)) - 1));
        if (b(uint16_t(si + 5)) != 0)
            return;
        setB(uint16_t(si + 4), 2);
        setW(uint16_t(si + 0xc), 0);
        markTile(si);
        floorDown(si);
        return;
    }
    // 1000:422a: falling
    uint16_t speed = w(uint16_t(si + 0xc));
    if (speed < 0x1d) {
        speed = uint16_t(speed + 3);
        setW(uint16_t(si + 0xc), speed);
    }
    setW(uint16_t(si + 0xa), uint16_t(w(uint16_t(si + 0xa)) + speed));
    if (b(uint16_t(si + 1)) >= 0x18) {
        setB(si, 0);
        setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) - 1));
        return;
    }
    if (rowBottom(b(uint16_t(si + 3)) + 1) - 4 > sw(uint16_t(si + 0xa)))
        return;
    const uint16_t look = lookObject(si);
    const uint8_t kind = uint8_t(look) >> 3;
    if (kind == 1) {
        floorBreaks(si);
        floorDown(si);
        return;
    }
    if ((look & 3) == 0) {
        floorDown(si);
        return;
    }
    sound(7);
    int row = b(uint16_t(si + 3));
    const uint8_t room = b(uint16_t(si + 1));
    bool shake = true;
    if (room != b(ram::kRoom) && room != b(ram::kRoomLeft)) {
        if (room == b(ram::kRoomAbove))
            row -= 3;
        else
            shake = false;
    }
    if (shake) {
        setW(ram::kLookRow, uint16_t(row));
        shakeFloors();
    }
    setW(uint16_t(si + 0xa), uint16_t(rowBottom(b(uint16_t(si + 3)) + 1)));
    setB(uint16_t(si + 4), 0xff);
    floorLands(si);
}

void Play::floorBreaks(uint16_t si)
{
    // 1000:42d7: through an open tile (or another loose floor): the tile
    // left open, and an object falling on from the place below
    markTile(si);
    setW(uint16_t(si + 0xc), uint16_t(w(uint16_t(si + 0xc)) >> 1));
    uint16_t bx;
    int cx;
    bool found = findObject(1, bx, cx);
    if (found && b(uint16_t(bx + 4)) == 2)
        found = findNextObject(1, bx, cx);
    if (!found) {
        bx = freeObject();
        setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) + 1));
        setB(bx, 1);
        setB(uint16_t(bx + 1), uint8_t(w(ram::kLookRoom)));
        setB(uint16_t(bx + 2), uint8_t(w(ram::kLookColumn)));
        const uint16_t row = w(ram::kLookRow);
        setB(uint16_t(bx + 3), uint8_t(row));
        setW(uint16_t(bx + 0xa), uint16_t(rowBottom(row + 1)));
        setW(uint16_t(bx + 8), uint16_t(w(ram::kLookColumn) * 16 + 8));
    }
    setW(uint16_t(bx + 0xc), uint16_t(w(uint16_t(si + 0xc)) + 6));
    setB(uint16_t(bx + 4), 2);
    setW(uint16_t(si + 0xa), uint16_t(rowBottom(b(uint16_t(si + 3)) + 1) - 6));
}

void Play::floorDown(uint16_t si)
{
    // 1000:433a: a row down (into the room below past the last)
    uint8_t row = uint8_t(b(uint16_t(si + 3)) + 1);
    if (row >= 3) {
        setW(uint16_t(si + 0xa), uint16_t(w(uint16_t(si + 0xa)) - 0xc0));
        setB(uint16_t(si + 1), roomBelow(int8_t(b(uint16_t(si + 1)))));
        row = 0;
    }
    setB(uint16_t(si + 3), row);
}

void Play::markTile(uint16_t si)
{
    // 1000:4358: the tile becomes the next kind (the open floor left), its
    // modifier 1
    lookObject(si);
    const uint16_t index = w(ram::kLookIndex);
    ++mapByte(levelMap::kTiles + index);
    mapByte(levelMap::kMods + index) = 1;
}

void Play::floorLands(uint16_t si)
{
    // 1000:4371: what the floor fell on
    const uint16_t look = lookObject(si);
    const uint8_t kind = uint8_t(look) >> 3;
    if (kind == 1) {
        // on another loose floor: this one goes if that one lies there
        uint16_t bx;
        int cx;
        if (findObject(1, bx, cx) && si != bx && b(uint16_t(bx + 4)) == 0xff) {
            setB(si, 0);
            setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) - 1));
        }
        return;
    }
    if (kind == 2) {
        pressPlate(0xff);
        return;
    }
    if (kind == 3) {
        setW(0xf06c, 0x21);
        plateLinks(3);
        return;
    }
    if (kind == 5) {
        // 1000:43da: the spikes, out and kept out
        uint16_t bx;
        int cx;
        if (!findObject(5, bx, cx)) {
            bx = freeObject();
            setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) + 1));
            setB(bx, 5);
            setB(uint16_t(bx + 1), uint8_t(w(ram::kLookRoom)));
            setB(uint16_t(bx + 2), uint8_t(w(ram::kLookColumn)));
            setB(uint16_t(bx + 3), uint8_t(w(ram::kLookRow)));
        }
        setB(uint16_t(bx + 4), 0xff);
        setB(uint16_t(bx + 6), 0xff);
        return;
    }
    if (kind >= 6 && kind < 0xb)
        potionEffect(kind);
}

void Play::plate(uint16_t si)
{
    // 1000:4409: pressed (state 0x80 and a count), it counts its link's time
    setB(uint16_t(si + 4), b(uint16_t(si + 4)) & 0x7f);
    if (b(uint16_t(si + 4)) == 0 || (b(uint16_t(si + 4)) & 0x1f) == 0)
        return;
    const uint8_t at = b(uint16_t(si + 5));
    const uint8_t timer = uint8_t(linkTimer(at) - 1);
    setLinkTimer(at, timer);
    if (timer >= 2)
        return;
    setB(uint16_t(si + 4), b(uint16_t(si + 4)) & 0x60);
    if (!(b(uint16_t(si + 4)) & 0x20))
        sound(2);
}

void Play::gate(uint16_t si)
{
    loadMod(si);
    // 1000:443f: 0 still, 1 closing slowly, 2 and 3 opening, 4 on closing
    // fast
    const int bl = b(uint16_t(si + 4)) - 1;
    if (bl >= 0) {
        if (bl < 3) {
            uint8_t al = b(kModifier);
            if (al == 0xff) {
                setB(uint16_t(si + 4), 0);
                sound(0x16);
            } else {
                al = uint8_t(al + b(uint16_t(kGateStep + bl)));
                setB(kModifier, al);
                if (bl != 0) {
                    if (al >= 0xbc) {
                        if (bl >= 2) {
                            setB(kModifier, 0xff);
                            setB(uint16_t(si + 4), 0);
                            sound(0x16);
                        } else {
                            setB(kModifier, 0xee);
                            setB(uint16_t(si + 4), 1);
                        }
                    } else {
                        sound(0xa);
                    }
                } else if (al == 0) {
                    setB(uint16_t(si + 4), 0);
                    sound(0x16);
                } else if (al < 0xbc) {
                    soundIfSeen(si, al);
                }
            }
        } else {
            int step = bl;
            if (step < 8) {
                setB(uint16_t(si + 4), uint8_t(b(uint16_t(si + 4)) + 1));
                ++step;
            }
            closeDown(si, step);
        }
    }
    storeMod(si);
}

void Play::closeDown(uint16_t si, int step)
{
    // 1000:449d, 1000:460d: down by a step that grows
    const int al = b(kModifier) - b(uint16_t(kCloseStep + step));
    if (al >= 0) {
        setB(kModifier, uint8_t(al));
        return;
    }
    setB(kModifier, 0);
    setB(uint16_t(si + 4), 0);
    sound(3);
}

void Play::spikes(uint16_t si)
{
    loadMod(si);
    // 1000:44c2
    if (b(uint16_t(si + 6)) == 0xff) {
        setB(kModifier, 0);
    } else if (sb(uint16_t(si + 4)) > 0) {
        const uint8_t al = b(kModifier);
        if (al & 0x80) {
            setB(kModifier, uint8_t(al - 1));
            if ((b(kModifier) & 0x7f) == 0)
                setB(kModifier, 6);
        } else {
            if (al == 0)
                sound(0x12);
            setB(kModifier, uint8_t(al + 1));
            if (al == 5) {
                setB(kModifier, 0x8f);
            } else if (al == 9) {
                setB(kModifier, 0);
                setB(uint16_t(si + 4), 0);
            }
        }
    }
    storeMod(si);
}

void Play::flaskBubbles(uint16_t si)
{
    loadMod(si);
    // 1000:451a: every 10 blanks, the next of 3 frames now and then
    if (b(0xf275) != 0 && b(uint16_t(si + 6)) != 0xff) {
        uint8_t al = random() & 3;
        if (al == 3 || al == b(kModifier)) {
            al = uint8_t((b(kModifier) & 0x1f) + 1);
            if (al >= 3)
                al = 0;
        }
        setB(kModifier, uint8_t((b(kModifier) & 0xe0) | al));
    }
    storeMod(si);
}

void Play::slicer(uint16_t si)
{
    loadMod(si);
    // 1000:4556: 15 frames a cut; it stops when the kid is not in its row
    if (b(uint16_t(si + 4)) != 0) {
        uint8_t al = uint8_t((b(kModifier) & 0x7f) + 1);
        setB(kModifier, b(kModifier) & 0x80);
        if (al >= 0x10)
            al = 1;
        setB(kModifier, b(kModifier) | al);
        if (al == 2)
            sound(0x10);
        const uint8_t row = uint8_t((int16_t(uint16_t(w(0xe6cc) + 0x37)) >> 6) - 1);
        bool keep = false;
        if (b(uint16_t(si + 1)) == b(ram::kRoom) && row == b(uint16_t(si + 3)))
            keep = b(0xe6eb) != 0 || (b(kModifier) & 0x80);
        if (!keep && (b(kModifier) & 0x7f) >= 6)
            setB(uint16_t(si + 4), 0);
    }
    storeMod(si);
}

void Play::sword(uint16_t si)
{
    loadMod(si);
    // 1000:45b6: a glint now and then
    setB(kModifier, uint8_t(b(kModifier) - 1));
    if (b(kModifier) == 0)
        setB(kModifier, uint8_t((random() & 0x3f) + 0x28));
    storeMod(si);
}

void Play::exitDoor(uint16_t si)
{
    loadMod(si);
    // 1000:45cf: opening (states 1 to 3) to its top, then closing
    const int bl = b(uint16_t(si + 4)) - 1;
    if (bl >= 0) {
        if (bl < 3) {
            sound(0x13);
            const uint8_t al = uint8_t(b(kModifier) + 4);
            setB(kModifier, al);
            if (al >= 0xac) {
                sound(0x16);
                setB(uint16_t(si + 4), 0);
                setB(0xf212, 1);
                song(0xf, 0);
                levelFourGate();
            }
        } else {
            if (bl < 8)
                setB(uint16_t(si + 4), uint8_t(b(uint16_t(si + 4)) + 1));
            closeDown(si, bl);
        }
    }
    storeMod(si);
}

void Play::loadMod(uint16_t si)
{
    lookObject(si);
    setB(kModifier, mapByte(levelMap::kMods + w(ram::kLookIndex)));
}

void Play::storeMod(uint16_t si)
{
    lookObject(si);
    mapByte(levelMap::kMods + w(ram::kLookIndex)) = b(kModifier);
}

uint16_t Play::lookObject(uint16_t si)
{
    setW(ram::kLookRoom, uint16_t(int16_t(sb(uint16_t(si + 1)))));
    setW(ram::kLookColumn, uint16_t(int16_t(sb(uint16_t(si + 2)))));
    setW(ram::kLookRow, uint16_t(int16_t(sb(uint16_t(si + 3)))));
    return tileAt();
}

void Play::floorHits(uint16_t si)
{
    // 1000:46eb, 1000:46f4: a falling floor at the kid's head
    const uint16_t di = ram::kKid;
    if (b(si) != 1 || int16_t(sb(uint16_t(si + 1))) != sw(uint16_t(di + 0x1c)))
        return;
    if (uint8_t(b(uint16_t(si + 2)) + 3) != b(uint16_t(di + 0x1a)))
        return;
    const uint16_t y = w(uint16_t(di + 6));
    if (y <= w(uint16_t(si + 0xa)) || uint16_t(y - 0x1e) >= w(uint16_t(si + 0xa)))
        return;
    // 1000:471d
    si = di;
    if (b(ram::kLevel) != 0xd) {
        const uint8_t frame = b(uint16_t(si + 2));
        if (frame >= 5 && frame < 0xf)
            return;
    }
    const uint8_t action = b(uint16_t(si + 1));
    if (action >= 2 && action != 7)
        return;
    setW(uint16_t(si + 6), uint16_t(rowBottom(b(uint16_t(si + 0x1b)))));
    hurt(si, 1);
    if (!dead(si)) {
        if (b(uint16_t(si + 2)) != 0x6d)
            setSequence(si, 0x34);
        return;
    }
    kidSound(si, 0);
    if (b(uint16_t(si + 2)) == 0xb1)
        setW(uint16_t(si + 4), uint16_t(xFacing(si, -8)));
    setSequence(si, 0x16);
}

bool Play::findObject(uint8_t type, uint16_t& bx, int& cx)
{
    cx = w(ram::kObjectCount);
    bx = ram::kObjects;
    return scanObjects(type, bx, cx);
}

bool Play::findNextObject(uint8_t type, uint16_t& bx, int& cx)
{
    bx = uint16_t(bx + ram::kObjectSize);
    --cx;
    return scanObjects(type, bx, cx);
}

bool Play::scanObjects(uint8_t type, uint16_t& bx, int& cx)
{
    // 1000:4784: an object of that type at the tile looked up
    for (; cx > 0; --cx, bx = uint16_t(bx + ram::kObjectSize)) {
        while (b(bx) == 0)
            bx = uint16_t(bx + ram::kObjectSize);
        if (b(bx) == type && b(uint16_t(bx + 1)) == uint8_t(w(ram::kLookRoom)) &&
            b(uint16_t(bx + 2)) == uint8_t(w(ram::kLookColumn)) && b(uint16_t(bx + 3)) == uint8_t(w(ram::kLookRow)))
            return true;
    }
    return false;
}

uint16_t Play::freeObject()
{
    uint16_t bx = ram::kObjects;
    for (int cx = w(ram::kObjectCount); cx > 0 && b(bx) != 0; --cx)
        bx = uint16_t(bx + ram::kObjectSize);
    return bx;
}

void Play::shakeFloors()
{
    // 1000:413a: the loose floors still in that row (the room's, the left
    // one's, the one above's last) shake
    const int count = w(ram::kObjectCount);
    uint16_t si = ram::kObjects;
    for (int k = 0; k < count; ++k, si = uint16_t(si + ram::kObjectSize)) {
        while (b(si) == 0)
            si = uint16_t(si + ram::kObjectSize);
        if (b(si) != 1 || b(uint16_t(si + 4)) != 0)
            continue;
        const uint8_t room = b(uint16_t(si + 1));
        int row;
        if (room == b(ram::kRoom) || room == b(ram::kRoomLeft))
            row = int8_t(b(uint16_t(si + 3)));
        else if (room == b(ram::kRoomAbove))
            row = int8_t(uint8_t(b(uint16_t(si + 3)) - 3));
        else
            continue;
        if (row == sw(ram::kLookRow))
            setW(uint16_t(si + 6), 0x401);
    }
}

void Play::removeObject(uint8_t type)
{
    uint16_t bx;
    int cx;
    if (!findObject(type, bx, cx))
        return;
    setB(bx, 0);
    setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) - 1));
}

void Play::levelFourGate()
{
    // 1000:4679: level 4's exit opens the tile of room 4, place 3
    if (b(ram::kLevel) != 4)
        return;
    setW(ram::kLookRoom, 4);
    setW(ram::kLookColumn, 3);
    setW(ram::kLookRow, 0);
    tileAt();
    --mapByte(levelMap::kTiles + w(ram::kLookIndex));
}

void Play::pressPlate(uint8_t dl)
{
    setW(0xf06c, 0x41);
    plateLinks(dl);
}

void Play::raisePlate(uint8_t dl)
{
    setW(0xf06c, 1);
    plateLinks(dl);
}

void Play::plateLinks(uint8_t dl)
{
    // 1000:2d8a: the plate's first link is its tile's modifier
    setB(0xf261, dl);
    setB(0xf262, mapByte(levelMap::kMods + w(ram::kLookIndex)));
    const uint8_t timer = linkTimer(b(0xf262));
    if (timer == 0x1f) {
        plateOnce();
        return;
    }
    setLinkTimer(b(0xf262), 5);
    if (timer < 2) {
        setPlateObject();
        setB(0xf218, 1);
        sound(1);
    } else {
        plateOnce();
    }
    triggerLinks();
}

void Play::plateOnce()
{
    if (w(0xf06c) != 1)
        setPlateObject();
}

void Play::triggerLinks()
{
    // 1000:2ddd: each linked tile (the last has bit 7 of its place)
    for (;;) {
        const uint8_t at = b(0xf262);
        if (mapByte(kLinkPlace + at) == 0xff)
            return;
        const uint8_t place = linkPlace(at);
        setW(ram::kLookColumn, uint16_t(place % 10));
        setW(ram::kLookRow, uint16_t(place / 10));
        setW(ram::kLookRoom, uint16_t(int16_t(int8_t(linkRoom(at)))));
        trigger(tileAt());
        setB(0xf262, uint8_t(at + 1));
        if (linkLast(at))
            return;
    }
}

void Play::trigger(uint16_t look)
{
    // 1000:2e28: a gate (kind 4) or the exit door (kind 0xe)
    const uint8_t kind = uint8_t(look) >> 3;
    const uint8_t ah = uint8_t(look >> 8);
    uint8_t type;
    if (kind == 4) {
        const uint8_t dl = b(0xf261);
        if (dl == 2) {
            setB(0xf264, 2);
            if (ah == 0xff) {
                setB(0xf264, 0);
            } else if (ah >= 0xbc) {
                mapByte(levelMap::kMods + w(ram::kLookIndex)) = 0xee;
                setB(0xf264, 0);
            }
        } else if (dl == 3) {
            setB(0xf264, ah != 0 ? 4 : 0);
        } else {
            setB(0xf264, 3);
            if (ah >= 0xbc) {
                mapByte(levelMap::kMods + w(ram::kLookIndex)) = 0xff;
                setB(0xf264, 0);
            }
        }
        type = 4;
    } else if (kind == 0xe) {
        if (ah != 0)
            return;
        setB(0xf264, 1);
        if (b(0xf22f) == 0)
            setB(0xf22f, 1);
        type = 0xe;
    } else {
        return;
    }
    // 1000:2ea0: its object, made if it is not there
    if (b(0xf264) == 0)
        return;
    uint16_t bx;
    int cx;
    if (!findObject(type, bx, cx)) {
        bx = freeObject();
        setB(bx, type);
        setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) + 1));
        setB(uint16_t(bx + 1), uint8_t(w(ram::kLookRoom)));
        setB(uint16_t(bx + 2), uint8_t(w(ram::kLookColumn)));
        setB(uint16_t(bx + 3), uint8_t(w(ram::kLookRow)));
    }
    setB(uint16_t(bx + 4), b(0xf264));
}

void Play::setPlateObject()
{
    // 1000:2ece: the plate's own object (type 2, or 3 for the closing one)
    uint8_t type = b(0xf261);
    if (type != 2 && type != 3)
        type = 2;
    uint16_t bx;
    int cx;
    if (findObject(type, bx, cx)) {
        setB(uint16_t(bx + 4), uint8_t(w(0xf06c)));
        setB(uint16_t(bx + 5), b(0xf262));
        return;
    }
    bx = freeObject();
    setB(bx, type);
    setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) + 1));
    setB(uint16_t(bx + 1), uint8_t(w(ram::kLookRoom)));
    setB(uint16_t(bx + 2), uint8_t(w(ram::kLookColumn)));
    setW(uint16_t(bx + 8), uint16_t(w(ram::kLookColumn) * 16 + 8));
    const uint16_t row = w(ram::kLookRow);
    setB(uint16_t(bx + 3), uint8_t(row));
    setW(uint16_t(bx + 0xa), uint16_t(rowBottom(row + 1)));
    setB(uint16_t(bx + 4), uint8_t(w(0xf06c)));
    setB(uint16_t(bx + 5), b(0xf262));
    setB(uint16_t(bx + 6), 0);
}

uint8_t Play::linkTimer(uint8_t at)
{
    return mapByte(kLinkMore + at) & 0x1f;
}

void Play::setLinkTimer(uint8_t at, uint8_t v)
{
    mapByte(kLinkMore + at) = uint8_t((mapByte(kLinkMore + at) & 0xe0) | (v & 0x1f));
}

uint8_t Play::linkPlace(uint8_t at)
{
    return mapByte(kLinkPlace + at) & 0x1f;
}

bool Play::linkLast(uint8_t at)
{
    return (mapByte(kLinkPlace + at) & 0x80) != 0;
}

uint8_t Play::linkRoom(uint8_t at)
{
    const uint8_t ah = uint8_t((mapByte(kLinkPlace + at) & 0x60) >> 2);
    const uint8_t al = mapByte(kLinkMore + at) & 0xe0;
    return uint8_t(((al | ah) >> 3) - 1);
}

void Play::potionEffect(uint8_t kind)
{
    // 1000:4e46: the flask broken (its tile the next kind), its effect kept
    // for the kid (1000:4e5f)
    setB(0xf215, kind);
    removeObject(kind);
    ++mapByte(levelMap::kTiles + w(ram::kLookIndex));
}

} // namespace pop1towns
