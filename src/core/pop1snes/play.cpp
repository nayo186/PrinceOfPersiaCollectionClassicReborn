#include "core/pop1snes/play.h"

#include <cstdio>

#include <algorithm>

#include "core/pop1snes/level.h"
#include "core/pop1snes/playRam.h"
#include "core/pop1snes/room.h"
#include "core/pop1snes/text.h"

namespace pop1snes {

namespace {
using namespace playRam;
constexpr uint32_t kScreenX = 0x0083ab;     // 01:bff8: x (0-255) -> the screen's x
constexpr int ScrnLeft = 0x3a;              // Apple II: 58
constexpr int kTurnSeq = 5;                 // the start: turning round
constexpr int kFramesPerTurn = 4;           // the game advances every 4 frames
// The frames from 01:ed60 to a level's first turn (Mesen): the console
// unpacking its pictures (01:cf5c, 00:b737) and sending its song, the
// screen dark meanwhile; levels 1-20 (the others as the usual)
constexpr int kLoadFrames[0x14] = {119, 119, 119, 110, 108, 109, 109, 104, 105, 99,
                                   101, 102, 105, 105, 106, 111, 105, 111, 109, 90};
constexpr int kUsualLoadFrames = 105;
constexpr int kRoomChangeFrames = 11;       // drawing the next room takes the console longer

// 01:beff: each set of images' first drawing (0f:8000); set 3 (the
// guards') depends on the level's guard ($062b, table 01:bf84)
int firstDrawing(const Console& console, int set, int guard)
{
    static const int kFirst[] = {0x000, 0x043, 0x086, -1, 0x194, 0x1c1, 0x271, 0x228, 0x3dc, 0x32d, 0x2bc, 0x279, 0x299};
    if (set == 3)
        return console.rom().word(0x01bf84 + uint32_t(guard) * 2);
    return set < int(sizeof(kFirst) / sizeof(kFirst[0])) ? kFirst[set] : 0x435;
}
} // namespace

void Play::loadKid()
{
    for (uint32_t k = 0; k < 16; ++k)
        at(kChar + k) = at(kKid + k);
}

void Play::saveKid()
{
    for (uint32_t k = 0; k < 16; ++k)
        at(kKid + k) = at(kChar + k);
}

void Play::jumpSeq(int sequence)
{
    const uint16_t address = console_.rom().word(kSeqTable + uint32_t((sequence - 1) & 0xffff) * 2);
    at(CharSeq) = uint8_t(address);
    at(CharSeq + 1) = uint8_t(address >> 8);
}

uint8_t Play::getSeq()
{
    uint16_t address = uint16_t(at(CharSeq) | at(CharSeq + 1) << 8);
    const uint8_t value = console_.rom().byte(0x020000 | address);
    ++address;
    at(CharSeq) = uint8_t(address);
    at(CharSeq + 1) = uint8_t(address >> 8);
    return value;
}

int Play::addCharX(int dx)
{
    if (at(CharFace) & 0x80)
        dx = -dx;
    return (dx + at(CharX)) & 0xff;
}

void Play::animChar()
{
    for (;;) {
        const uint8_t op = getSeq();
        switch (op) {
        case 0xfb:   // chx
            at(CharX) = uint8_t(addCharX(int8_t(getSeq())));
            break;
        case 0xfa:   // chy
            at(CharY) = uint8_t(at(CharY) + getSeq());
            break;
        case 0xfe:   // aboutface
            at(CharFace) ^= 0xff;
            break;
        case 0xff: { // goto
            const uint8_t low = getSeq();
            const uint8_t high = getSeq();
            at(CharSeq) = low;
            at(CharSeq + 1) = high;
            break;
        }
        case 0xfd:   // up
            --at(CharBlockY);
            startRowObjects();
            break;
        case 0xfc:   // down
            ++at(CharBlockY);
            startRowObjects();
            break;
        case 0xf9:   // act
            at(CharAction) = getSeq();
            break;
        case 0xf8:   // setfall
            at(CharXVel) = getSeq();
            at(CharYVel) = getSeq();
            break;
        case 0xf7:   // ifwtless: the jump taken only when weightless ($0500)
            if (at(0x7e0500)) {
                const uint8_t low = getSeq();
                const uint8_t high = getSeq();
                at(CharSeq) = low;
                at(CharSeq + 1) = high;
            } else {
                getSeq();
                getSeq();
            }
            break;
        case 0xf6:   // die: nothing here (01:9618)
            break;
        case 0xf5:   // jaru: the floor knocked under the character
            at(0x7e0507) = uint8_t(at(CharBlockX) + 0x10);
            break;
        case 0xf4:   // jard
            at(0x7e0507) = uint8_t(at(CharBlockX) | 0x80);
            break;
        case 0xf2: { // tap (01:966b): steps, landings... as effects; 0
                     // makes none; above 0x0d nothing is marked
            static const uint8_t kTaps[14] = {0,    0x0e, 0x0a, 0x02, 0x0f, 0x10, 0x17,
                                              0x18, 0x1a, 0x0b, 0x2a, 0x28, 0x29, 0x14};
            const int tap = getSeq();
            if (tap < 14) {
                if (tap != 0)
                    sound(kTaps[tap]);
                at(0x7e0520) = 1;
            }
            break;
        }
        case 0xf1:   // nextlevel (01:9efa)
            music(console_.rom().song(0x1c), 5);
            at(0x7e0544) = uint8_t(at(0x7e0579) + 1);
            break;
        case 0xf3: { // effect (01:cfdd / 01:d0ad)
            const int value = getSeq();
            if (value == 1)
                itemEffect();
            else
                otherEffect(value);
            break;
        }
        default:
            at(CharPosn) = op;
            return;
        }
    }
}

void Play::startKid()
{
    at(CharScrn) = at(kStartScrn);
    const int place = at(kStartScrn + 1);
    at(CharBlockX) = uint8_t(place % 10);
    at(CharBlockY) = uint8_t(place / 10);
    at(CharX) = uint8_t(console_.rom().byte(kBlockLeft + at(CharBlockX)) + 0x0e);
    at(CharFace) = uint8_t(at(kStartScrn + 2) ^ 0xff);
    at(0x7e050a) = at(0x7e0508) = at(0x7e051d);   // 01:e04b: his strength
    // 01:e054: the sequence he starts with: from a checkpoint of levels 3,
    // 6, 9 and 16, and in level 17, 0x54; in level 10, 7; else turning
    const int level = at(0x7e0579);
    int sequence = kTurnSeq;
    if (at(0x7e0627) && (level == 0x02 || level == 0x05 || level == 0x08 || level == 0x0f))
        sequence = 0x54;
    else if (level == 0x09)
        sequence = 7;
    else if (level == 0x10)
        sequence = 0x54;
    else if (at(0x7e0456) == 0xff)
        sequence = console_.rom().byte(0x01e157 + uint32_t(level));   // 01:e14f
    jumpSeq(sequence);
    at(CharY) = console_.rom().byte(kFloorY + at(CharBlockY));
    at(CharLife) = 0xff;
    at(CharID) = 0;
    at(CharSword) = 0;
    at(CharXVel) = 0;
    at(CharYVel) = 0;
    animChar();
    saveKid();
}

int Play::rdLink(int room, int direction)
{
    return room < 0x18 ? int(at(levelData::kLinks + uint32_t(room) * 4 + uint32_t(direction))) : room;
}

Play::Block Play::rdBlock(int scrn, int x, int y)
{
    // 01:af4a: a place off the room is in a neighbour (0x18 and up: none)
    auto link = [&](int room, int k) {
        return room < 0x18 ? int(at(levelData::kLinks + uint32_t(room) * 4 + uint32_t(k))) : room;
    };
    x = int8_t(x);
    y = int8_t(y);
    for (;;) {
        int where = 0;
        if (x < 0)
            where |= 1;
        else if (x >= 10)
            where |= 2;
        if (y < 0)
            where |= 4;
        else if (y >= 3)
            where |= 8;
        if (where == 0)
            break;
        if (where == 1) { x += 10; scrn = link(scrn, 0); }
        else if (where == 2) { x -= 10; scrn = link(scrn, 1); }
        else if (where == 4) { y += 3; scrn = link(scrn, 2); }
        else if (where == 8) { y -= 3; scrn = link(scrn, 3); }
        else if (where == 5 || where == 6 || where == 9 || where == 10) {
            // a corner: across, then up or down (or the other way round)
            const int side = (where & 1) ? 0 : 1, upDown = (where & 4) ? 2 : 3;
            int r = link(scrn, upDown);
            r = r < 0x18 ? link(r, side) : link(link(scrn, side), upDown);
            scrn = r;
            x += (where & 1) ? 10 : -10;
            y += (where & 4) ? 3 : -3;
        } else
            break;
    }
    at(0x7e04cf) = uint8_t(scrn);
    at(0x7e04cd) = uint8_t(x);
    at(0x7e04ce) = uint8_t(y);
    Block b;
    if (scrn >= 0x18) {   // 01:af33: no room
        b.kind = at(0x7ff0af) & 3;
        b.object = 0;
    } else {
        const uint32_t place = uint32_t(scrn * 30) + console_.rom().byte(kRowPlace + uint32_t(y)) + uint32_t(x);
        b.kind = at(levelData::kKindClass + at(levelData::kTiles + place)) & 3;
        b.object = at(levelData::kObjects + place);
        b.modifier = at(levelData::kModifiers + place);
    }
    at(0x7e0589) = uint8_t(b.kind);
    at(0x7e058a) = uint8_t(b.object);
    return b;
}

Play::Block Play::getUnderFt()
{
    return rdBlock(at(CharScrn), at(CharBlockX), at(CharBlockY));
}

Play::Block Play::getInFront()
{
    const int x = (at(CharBlockX) + int8_t(console_.rom().byte(kAhead + uint32_t((at(CharFace) + 1) & 0xff)))) & 0xff;
    at(0x7e04ca) = uint8_t(x);
    return rdBlock(at(CharScrn), x, at(CharBlockY));
}

Play::Block Play::getBehind()
{
    const int x = (at(CharBlockX) + int8_t(console_.rom().byte(kAhead + 2 + uint32_t((at(CharFace) + 1) & 0xff)))) & 0xff;
    at(0x7e04cb) = uint8_t(x);
    return rdBlock(at(CharScrn), x, at(CharBlockY));
}

bool Play::cmpSpace(const Block& b)
{
    if (b.object == 2)
        return false;
    if (b.object == 0x1b && (at(0x7e051b) & 0x80))
        return false;
    return b.kind == 0 || b.kind == 2;
}

bool Play::cmpWall(const Block& b)
{
    if (b.kind == 2)
        return true;
    return (at(CharFace) & 0x80) && b.object == 0x18;
}

void Play::getFrameInfo()
{
    // 01:b1cf: the other characters' own tables (bank 02); the guards (and
    // the shadow) theirs for their sword's frames (0x96-0xbd; a guard's
    // 0x66-0x6a are its 0xac-0xb0)
    int posn = at(CharPosn);
    uint32_t table = kFrameTable;
    switch (at(CharID)) {
    case 0: break;
    case 5:
    case 6: table = 0x02870e; break;   // the princess, Jaffar in the scenes
    case 7: table = 0x02890c; break;
    case 8: table = 0x028b22; break;
    case 0x18: table = 0x028ae0; break;   // the mouse
    case 0x64: table = 0x028e0a; break;
    case 0xc8: table = 0x029074; break;
    case 0xc9: table = 0x029134; break;
    case 9:
        posn = (posn - 0x95) & 0xff;
        table = kGuardFrameTable;
        break;
    default:
        if (at(CharID) >= 2) {
            if (posn < 0x66)
                break;
            if (posn < 0x6b)
                posn += 0x46;
        }
        if (posn >= 0x96 && posn < 0xbe) {
            posn -= 0x95;
            table = kGuardFrameTable;
        }
        break;
    }
    const uint32_t entry = table + uint32_t(posn ? posn - 1 : 0) * 6;
    at(FrameImage) = console_.rom().byte(entry);
    at(FrameSword) = console_.rom().byte(entry + 1);
    at(FrameDx) = console_.rom().byte(entry + 2);
    at(FrameDy) = console_.rom().byte(entry + 3);
    at(Fcheck) = console_.rom().byte(entry + 4);
    at(FrameSwordX) = console_.rom().byte(entry + 5);
}

int Play::edgeX()
{
    return addCharX((at(FrameDx) - (at(Fcheck) & 0x1f)) & 0xff);
}

int Play::blockOfX(int x)
{
    const uint32_t y = uint32_t((x - 7) & 0xff);
    at(0x7e0594) = console_.rom().byte(kXInBlock + y);
    return console_.rom().byte(kXBlock + y);
}

void Play::rereadBlocks()
{
    getFrameInfo();
    at(CharBlockX) = uint8_t(blockOfX(edgeX()));
}

int Play::getDist()
{
    blockOfX(edgeX());
    return at(CharFace) == 0 ? 13 - at(0x7e0594) : at(0x7e0594);
}

void Play::gravity()
{
    if (at(CharAction) != 4)
        return;
    int v = at(CharYVel);
    if (at(0x7e0500))   // weightless
        v = v + 1 < 4 ? v + 1 : 4;
    else
        v = v + 3 < DeathVelocity ? v + 3 : DeathVelocity;
    at(CharYVel) = uint8_t(v);
}

void Play::addFall()
{
    at(CharY) = uint8_t(at(CharY) + at(CharYVel));
    if (at(CharAction) != 4)
        return;
    at(CharX) = uint8_t(addCharX(int8_t(at(CharXVel))));
    rereadBlocks();
}

void Play::insideBlock()
{
    int move;
    if (getDist() < 8) {
        if (at(CharAction) == 4 && !(at(CharXVel) & 0x80) && at(CharXVel) != 0) {   // 01:ad2f
            at(CharXVel) = 0;
            move = getDist() - 0x0f;
        } else {
            if (getInFront().kind == 2) {
                move = 8 - (getDist() + 0x0e);
            } else
                move = getDist() + 4;
        }
    } else if (getBehind().kind == 2) {
        move = 8 - (getDist() + 0x0e);
    } else {
        at(CharXVel) = 0;
        move = getDist() - 0x0f;
    }
    at(CharX) = uint8_t(addCharX(move & 0xff));
    rereadBlocks();
}

void Play::checkFloor()
{
    if (at(CharID) == 8)
        return;
    const int action = at(CharAction);
    const int posn = at(CharPosn);
    if (action == 6)
        return;
    if (action == 5) {
        if (posn == 0x6d || posn == 0xb9)
            onGround();
        return;
    }
    if (action == 4) {
        falling();
        return;
    }
    if (action == 3) {
        if (posn >= 0x66 && posn < 0x6a)
            fallOn();
        return;
    }
    if (action == 2)
        return;
    onGround();
}

void Play::falling()
{
    const int floor = console_.rom().byte(kFloorYBelow + uint32_t(at(CharBlockY) + 1));
    if (at(CharY) < floor) {
        fallOn();
        return;
    }
    Block under = getUnderFt();
    if (under.kind == 2)
        insideBlock(), under = getUnderFt();
    if (cmpSpace(under)) {
        ++at(CharBlockY);
        return;
    }
    hitFlr();
}

void Play::hitFlr()
{
    at(CharY) = console_.rom().byte(kFloorYBelow + uint32_t(at(CharBlockY) + 1));
    // 01:a9eb: the place landed on: spikes out kill him (01:aa3f), the
    // trap 0x20 holds him (01:9f98), 0x27 kills; a hard landing hurts
    int sequence = -1;
    bool spikes = false;
    int spikeModifier = 0;
    if (at(CharID) == 0x18) {
        sequence = 0x6a;
    } else {
        Block under = getUnderFt();
        if (under.object == 0x0e) {
            spikes = true;
            spikeModifier = under.modifier;
        } else if (under.object == 0x20) {
            trap20();
            return;
        } else if (under.object == 0x27) {
            sequence = -2;
        } else {
            if (cmpSpace(getInFront()) && getDist() < 4)
                at(CharX) = uint8_t(addCharX(0xfd));
            startRowObjects();
            if (!(at(CharLife) & 0x80)) {
                sequence = -2;
            } else {
                Block b = getBehind();
                if (getDist() >= 0x0c && b.object == 0x0e) {
                    spikes = true;
                    spikeModifier = b.modifier;
                } else if ((b = getUnderFt()).object == 0x0e) {
                    spikes = true;
                    spikeModifier = b.modifier;
                }
            }
        }
        if (spikes && spikeModifier != 0) {
            impale();
            return;
        }
        if (sequence == -1 && !(at(CharLife) & 0x80))
            sequence = -2;
        if (sequence == -1) {
            const int v = at(CharYVel);
            if (v < 0x16) {
                if (at(CharID) >= 2 || at(CharSword) == 2) {
                    at(CharSword) = 2;
                    sequence = landengarde;
                } else
                    sequence = softland;
            } else if (v < 0x21) {
                if (at(CharID) == 1) {
                    sequence = softland;
                } else if (at(CharID) >= 2) {
                    sequence = -2;
                } else if (decStrength(1) == 0) {
                    sound(0x13);
                    sequence = hardland;
                } else {
                    sound(0x13);
                    at(0x7e0520) = 1;
                    sequence = medland;
                }
            } else {
                sequence = -2;
            }
        }
        if (sequence == -2) {   // 01:aa53: the fall kills
            decStrength(0x64);
            sound(0x13);
            sequence = hardland;
        }
    }
    jumpSeq(sequence);
    animChar();
    at(CharYVel) = 0;
}

void Play::onGround()
{
    if (!(at(Fcheck) & 0x40))
        return;
    Block under = getUnderFt();
    if (under.kind == 2) {
        insideBlock();
        under = getUnderFt();
    }
    if (!cmpSpace(under)) {
        if (under.object == 0x2a)
            ++at(CharX);
        else if (under.object == 0x2b)
            --at(CharX);
        return;
    }
    startFall();
}

void Play::startFall()
{
    at(rjumpflag) = 0;
    at(CharSword) = 0;
    ++at(CharBlockY);
    const int posn = at(CharPosn);
    at(rjumpflag) = uint8_t(posn);
    int sequence = stepfall;
    if (posn == 9)
        sequence = stepfall;
    else if (posn == 13)
        sequence = stepfall2;
    else if (posn == 0x1a)
        sequence = jumpfall;
    else if (posn == 0x2c)
        sequence = rjumpfall;
    else if (posn >= 0x51 && posn < 0x56) {   // hdropfall
        at(CharX) = uint8_t(addCharX(5));
        rereadBlocks();
        sequence = stepfall2;
    } else if (posn >= 0x96 && posn < 0xb4 && at(CharID) < 2)
        sequence = fightfall;   // (01:acc0's alignment not done yet)
    jumpSeq(sequence);
    animChar();
    rereadBlocks();
    if (cmpWall(getUnderFt())) {
        insideBlock();
        return;
    }
    if (!cmpWall(getInFront()))
        return;
    // CDpatch
    if (at(rjumpflag) == 0x2c && getDist() < 6) {
        jumpSeq(patchfall);
        animChar();
        rereadBlocks();
        return;
    }
    at(CharX) = uint8_t(addCharX(0xff));
    rereadBlocks();
}

void Play::fallOn()
{
    if (!(at(btn) & at(CharLife) & 0x80) || at(CharYVel) >= 0x20)
        return;
    // Near a floor's height?
    const int floor = console_.rom().byte(kFloorYBelow + uint32_t(at(CharBlockY) + 1));
    const int y = at(CharY) + 0x19;
    if (y > 0xff) {
        if ((((y & 0xff) - floor) & 0xff) >= 0x40)
            return;
    } else if (y < floor)
        return;
    const uint8_t oldX = at(CharX);
    at(CharX) = uint8_t(addCharX(0xf8));
    rereadBlocks();
    const Block blockid = getAbove();
    if (!checkLedge(blockid, getAboveInFront())) {
        at(CharX) = oldX;
        rereadBlocks();
        return;
    }
    at(CharX) = uint8_t(addCharX(getDist()));
    at(CharY) = console_.rom().byte(kFloorYBelow + uint32_t(at(CharBlockY) + 1));
    at(CharYVel) = 0;
    jumpSeq(0x0f);   // fallhang
    animChar();
    at(0x7e0522) = 0x0c;   // stunned a moment
}

Play::Block Play::getAbove()
{
    const int y = (at(CharBlockY) - 1) & 0xff;
    at(0x7e04cc) = uint8_t(y);
    return rdBlock(at(CharScrn), at(CharBlockX), y);
}

Play::Block Play::getAboveInFront()
{
    const int x = (at(CharBlockX) + int8_t(console_.rom().byte(kAhead + uint32_t((at(CharFace) + 1) & 0xff)))) & 0xff;
    const int y = (at(CharBlockY) - 1) & 0xff;
    at(0x7e04ca) = uint8_t(x);
    at(0x7e04cc) = uint8_t(y);
    return rdBlock(at(CharScrn), x, y);
}

Play::Block Play::getAboveBehind()
{
    const int x = (at(CharBlockX) + int8_t(console_.rom().byte(kAhead + 2 + uint32_t((at(CharFace) + 1) & 0xff)))) & 0xff;
    const int y = (at(CharBlockY) - 1) & 0xff;
    at(0x7e04cb) = uint8_t(x);
    at(0x7e04cc) = uint8_t(y);
    return rdBlock(at(CharScrn), x, y);
}

int Play::blockOfXRaw(int x)
{
    at(0x7e0594) = console_.rom().byte(kXInBlock + uint32_t(x & 0xff));
    return console_.rom().byte(kXBlock + uint32_t(x & 0xff));
}

int Play::getDistFrom(int x)
{
    blockOfX(x);
    return at(CharFace) == 0 ? 13 - at(0x7e0594) : at(0x7e0594);
}

bool Play::checkLedge(const Block& blockid, const Block& ledge)
{
    if (blockid.kind == 2 || !cmpSpace(blockid) || blockid.object == 0x18)
        return false;
    if (ledge.object == 2) {
        if (ledge.modifier != 0)
            return false;
    } else if (ledge.object == 0x18 && (at(CharFace) & 0x80))
        return false;
    if (cmpSpace(ledge) || ledge.object == 0x2a || ledge.object == 0x2b)
        return false;
    return true;
}

int Play::drawingOf(int set, int image)
{
    return firstDrawing(console_, set, at(0x7e062b)) + image - 1;
}

void Play::setupChar()
{
    at(0x7e049d) = 0;
    at(0x7e049f) = 0;
    at(0x7e04a0) = 0x28;
    at(0x7e049e) = 0xc0;
    getFrameInfo();
    at(0x7e049b) = at(CharFace);
    // 01:b2fc: the set of images and the image
    at(0x7e04a1) = uint8_t((((at(FrameSword) & 0xc0) >> 1) + (at(FrameImage) & 0x80)) >> 5);
    at(0x7e0497) = uint8_t((at(FrameImage) & 0x7f) | at(0x7e04b7));
    const int id = at(CharID);
    static const struct { int id, add; } kOthers[] = {{7, 8}, {8, 9}, {0x64, 0x0a}, {0xc8, 0x0b}, {0xc9, 0x0c}};
    for (const auto& o : kOthers)
        if (id == o.id)
            at(0x7e04a1) = uint8_t(at(0x7e04a1) + o.add);
    if (id == 0x18)
        at(0x7e04a1) = 0xff;
    // x from the screen's left edge, doubled (9 bits); y
    const int x = (addCharX(at(FrameDx)) - ScrnLeft) & 0xff;
    int twice = (x >= 0xb6 ? (x | 0xff00) : x) << 1;
    at(0x7e049a) = uint8_t(at(FrameDy) + at(CharY));
    if (!((at(Fcheck) ^ at(0x7e049b)) & 0x80))
        ++twice;
    at(0x7e0498) = uint8_t(twice);
    at(0x7e0499) = uint8_t(twice >> 8);
}

void Play::getEdges()
{
    int width = 0, height = 0;
    if (at(0x7e0497)) {
        const uint32_t entry = 0x0f8000 + uint32_t(drawingOf(at(0x7e04a1), at(0x7e0497))) * 3;
        const uint32_t p = console_.rom().word(entry) | (uint32_t(console_.rom().byte(entry + 2)) << 16);
        const uint16_t size = console_.rom().word(p);
        width = size & 0xff;
        height = size >> 8;
    }
    at(0x7e04f0) = uint8_t(height);
    const int half = ((width >> 1) + 1) & 0xff;
    at(0x7e04ef) = uint8_t(half);
    const int twice = at(0x7e0498) | at(0x7e0499) << 8;
    int left = (((twice >> 1) & 0xff) + ScrnLeft) & 0xff;
    if (!(at(CharFace) & 0x80))
        left = (left - half) & 0xff;
    at(0x7e04f2) = uint8_t(left);
    at(0x7e04f3) = uint8_t(left + half);
    int top = (at(0x7e049a) - height + 1) & 0xff;
    if (top >= 0xc8)
        top = 0;
    at(0x7e04f4) = uint8_t(top);
    auto row = [&](int y) {
        for (int r = 3; r >= 0; --r)
            if (y >= console_.rom().byte(0x01ecf5 + uint32_t(r)))
                return r;
        return 0xff;
    };
    const int topRow = row(top);
    at(0x7e04f7) = uint8_t(topRow == 3 ? 0xff : topRow);
    at(0x7e04f8) = uint8_t(row(at(0x7e049a)));
    at(0x7e04f5) = uint8_t(blockOfXRaw(at(0x7e04f2)));
    at(0x7e04f6) = uint8_t(blockOfXRaw(at(0x7e04f3)));
    const int inset = (at(Fcheck) & 0x20) ? 3 : 0;
    at(0x7e04f9) = uint8_t(at(0x7e04f2) + inset);
    at(0x7e04fa) = uint8_t(at(0x7e04f3) - inset);
}

int Play::barrierKind(const Block& b)
{
    if (b.kind == 0)
        return b.object == 0x18 ? 1 : 0;
    if (b.kind == 2)
        return 4;
    switch (b.object) {
    case 0x06: return 1;
    case 0x0c: case 0x0d: case 0x08: case 0x19: return 3;
    case 0x10: return 5;
    case 0x20: return 6;
    default: return 0;
    }
}

int Play::barrierDistance(const Block& b)
{
    // A gate open high enough is no barrier
    if (b.object == 6 && (b.modifier >> 2) + 6 >= at(0x7e04f0))
        return 0xff;
    const int left = console_.rom().byte(kBlockLeft + at(0x7e04cd)) + 7;
    const int kind = barrierKind(b);
    if (!kind)
        return 0xff;
    if (!(at(CharFace) & 0x80))
        return (left + console_.rom().byte(0x019f40 + uint32_t(kind)) - at(0x7e04fa)) & 0xff;
    return (at(0x7e04f9) - (left + 0x0d - console_.rom().byte(0x019f47 + uint32_t(kind)))) & 0xff;
}

Play::Barrier Play::barrierDist()
{
    auto found = [&](int distance) {
        return distance >= 0x0e ? Barrier{0x0b, 2} : Barrier{distance, 1};
    };
    at(CharBlockX) = uint8_t(blockOfX(edgeX()));
    setupChar();
    getEdges();
    Block b = getUnderFt();
    at(0x7e0587) = uint8_t(b.kind);
    at(0x7e0588) = uint8_t(b.object);
    if (barrierKind(b)) {
        at(0x7e04cd) = at(CharBlockX);
        const int d = barrierDistance(b);
        if (d < 0x80)
            return found(d);
    }
    b = getInFront();
    at(0x7e0587) = uint8_t(b.kind);
    at(0x7e0588) = uint8_t(b.object);
    if (!(b.object == 0x18 && !(at(CharFace) & 0x80))) {
        if (barrierKind(b)) {
            at(0x7e04cd) = at(0x7e04ca);
            const int d = barrierDistance(b);
            if (d < 0x80)
                return found(d);
        }
        b = getInFront();
        at(0x7e0587) = uint8_t(b.kind);
        at(0x7e0588) = uint8_t(b.object);
        if (b.object != 2) {
            const int o = b.object;
            const bool item = o == 0x12 || o == 0x16 || o == 0x13 || o == 0x14 || o == 0x15 || o == 0x1c || o == 0x1a;
            if (o == 4 || o == 0x0a || item) {
                const int d = getDist();
                return d == 0 ? Barrier{0x0b, 2} : Barrier{d, 0};
            }
            if (!cmpSpace(b))
                return Barrier{0x0b, 2};
        }
    }
    return Barrier{getDist(), 0};
}

Play::Block Play::rdBlock1()
{
    return rdBlock(at(0x7e04cf), int8_t(at(0x7e04cd)), int8_t(at(0x7e04ce)));
}

void Play::setNeighbours()
{
    const int room = at(VisScrn);
    at(0x7e0566) = uint8_t(rdLink(room, 0));
    at(0x7e0567) = uint8_t(rdLink(room, 1));
    at(0x7e0568) = uint8_t(rdLink(room, 2));
    at(0x7e0569) = uint8_t(rdLink(room, 3));
    at(0x7e056a) = uint8_t(rdLink(at(0x7e0569), 0));
    at(0x7e056d) = uint8_t(rdLink(at(0x7e0569), 1));
    at(0x7e056b) = uint8_t(rdLink(at(0x7e0568), 0));
    at(0x7e056c) = uint8_t(rdLink(at(0x7e0568), 1));
}

int Play::cutCheck()
{
    // 01:81c4 checkcut: off the room's edges?
    const int y = at(CharY), action = at(CharAction);
    int direction = -1;
    auto down = [&]() {
        // 01:8349: some rooms' floors can't be fallen through
        if (!fallAllowed())
            return -1;
        const int below = rdLink(at(VisScrn), 3);
        if (below < 0x18)
            return 3;
        const int column = int8_t(at(CharBlockX));
        return column < 0 ? 4 : column >= 10 ? 5 : 3;
    };
    if (action != 3 && action != 4 && action != 5 && (y < 0x0a || y >= 0xf0)) {
        // 01:82a5: up from the top row, or above it (row -1)
        direction = int8_t(at(CharBlockY) - 1) < 0 ? 2 : down();
    } else if (y >= 0xdf) {
        direction = down();
    } else {
        const int posn = at(CharPosn);
        bool sideways = posn != 0;
        if (sideways) {
            const bool fighting = at(CharSword) == 2 && (posn == 0x9d || posn == 0xa0);
            if (!fighting) {
                if ((posn >= 0x87 && posn < 0x96) || (posn >= 0x6e && posn < 0x78) || (posn >= 0x96 && posn < 0xa3) ||
                    (posn >= 0xa6 && posn < 0xa9))
                    sideways = false;
            }
        }
        if (sideways && action != 7) {
            if (at(CharFace) != 0) {
                // (level 19's room 7: 14 points sooner)
                const int shift = at(0x7e0579) == 0x12 && at(CharScrn) == 6 ? 0xf2 : 0;
                const int left = (at(0x7e04f2) + shift) & 0xff;
                if (left <= 0x36)
                    direction = 0;
                else if (left >= 0xc6)
                    direction = 1;
            } else {
                if (rdBlock(at(CharScrn), 9, at(CharBlockY)).object != 0x18 && at(0x7e04f3) >= 0xc9)
                    direction = 1;
                else if (at(0x7e04f3) <= 0x39)
                    direction = 0;
            }
        }
    }
    // 01:8286 / 01:829b: the events of leaving to the left or right
    if (direction == 0 && !leftExitEvents())
        direction = -1;
    else if (direction == 1)
        rightExitEvents();
    // 01:826b: no way out, but a warp asked for ($04b4: 2 or 3)
    if (direction < 0 && at(0x7e04b4)) {
        const int warp = at(0x7e04b4);
        at(0x7e04b4) = 0;
        if (warp == 2)
            direction = 0x7f;
        else if (warp == 3)
            direction = 0x7e;
    }
    if (direction < 0)
        return -1;
    moveToRoom(direction);   // 01:8472
    return direction;
}

void Play::drawKid()
{
    loadKid();
    // 01:f541: only when he is in the room on the screen
    if (at(CharPosn) == 0 || at(CharScrn) >= 0x18 || at(CharScrn) != at(VisScrn))
        return;
    at(0x7e025b) = at(0x7e0266);
    drawChar();
    if (at(0x7e0509) & 0x80)   // 01:f59c: hurt this turn
        drawHit();
}

void Play::drawHit()
{
    const int w = bodySize_ & 0xff, h = bodySize_ >> 8;
    int cx = (bodyLeft_ + (w >> 1)) & 0xffff;
    if (!(at(CharFace) & 0x80))
        cx = (cx - w) & 0xffff;
    const int cy = (bodyTop_ + (h >> 1)) & 0xffff;
    static const int kParts[4][3] = {{-16, -16, 0x1a8}, {0, -16, 0x1aa}, {-16, 0, 0x1ac}, {0, 0, 0x1ae}};
    for (const auto& p : kParts) {
        const int x = (cx + p[0]) & 0xffff, y = (cy + p[1]) & 0xffff;
        // 01:c457: only when on the screen
        if (x >= 0x100 && x < 0xfff1)
            continue;
        if (y >= 0xe0 && y < 0xfff1)
            continue;
        const uint8_t attributes = uint8_t(0x20 | ((at(0x7e0269) & 7) << 1) | ((p[2] >> 8) & 1));
        sprites_.addTile(x & 0xff, y & 0xff, p[2] & 0xff, attributes, uint8_t(0x80 | ((x >> 2) & 0x40)));
    }
}

// 01:b0f1 and 01:bfac: the character's sprite
void Play::drawChar(bool sword)
{
    setupChar();
    drawCharBody(sword);
}

void Play::drawCharBody(bool sword)
{
    const int face = at(CharFace);
    const int set = at(0x7e04a1);
    const int picture = at(0x7e0497);
    const int twice = at(0x7e0498) | (at(0x7e0499) << 8);
    const int y = at(0x7e049a);
    const int swordX = at(FrameSwordX);
    if (picture == 0)
        return;
    // 01:bfac
    const int drawing = drawingOf(set, picture);
    int base = twice;
    if (swordX != 0) {
        base = (at(CharX) - ScrnLeft) & 0xffff;
        if (base >= 0xb6)
            base |= 0xff00;
        base = (base << 1) & 0xffff;
    }
    const int index = ((base & 0xfffe) + 0x74) & 0x1fe;
    int offset = swordX == 0x80 ? 0 : (swordX >= 0x80 ? swordX - 0x100 : swordX);
    if (!(face & 0x80))
        offset = -offset;
    const int left = (console_.rom().word(kScreenX + uint32_t(index)) + offset) & 0xffff;
    sprites_.setAnchor(at(CharY));   // ours (the smooth motion): his height in the game
    int screenX = left;
    int flip = 0;
    if (!(face & 0x80)) {
        screenX = (screenX - 0x0f) & 0xffff;
        flip = 1;
    }
    sprites_.draw(drawing, screenX, y + 8, at(0x7e0258), at(0x7e025a), at(0x7e025b), flip);
    bodyLeft_ = left;
    bodyTop_ = (y + 8 - (sprites_.lastSize() >> 8)) & 0xffff;
    bodySize_ = sprites_.lastSize();
    if (!sword)
        return;
    // $081a, $081c: where the body went (its top)
    drawSword(left, (y + 8 - (sprites_.lastSize() >> 8)) & 0xffff);
}

// 01:c0b8 and 01:c26d: the sword in the hand, a sprite of its own
void Play::drawSword(int bodyX, int bodyY)
{
    const int face = at(CharFace);
    const int sword = at(FrameSword) & 0x3f;
    if (sword == 0)
        return;
    auto byte = [&](uint32_t a) { return int(console_.rom().byte(0x010000 + a)); };
    auto word = [&](uint32_t a) { return int(console_.rom().word(0x010000 + a)); };
    // 01:c184: the table of hands by the set of images
    const int image = at(0x7e0497), set = at(0x7e04a1);
    int table = 0;
    switch (set) {
    case 1: table = 1; break;
    case 2: table = 2; break;
    case 3: table = byte(0xc1c6 + uint32_t(at(0x7e062b))); break;
    case 4: table = 8; break;
    default: break;
    }
    const uint32_t hand = uint32_t(word(0xb847 + uint32_t(table) * 2) + (image - 1) * 2);
    int x = (face & 0x80) ? bodyX + byte(hand) : bodyX - byte(hand);
    int y = bodyY + byte(hand + 1);
    // 01:b7b1: the sword's image for the frame
    const uint32_t entry = 0xb7b1 + uint32_t(sword - 1) * 3;
    const int kind = byte(entry);
    if (kind == 0)
        return;
    const int shine = std::min<int>(at(0x7e0264), 8);
    const uint32_t grip = kind == 0x40 ? 0xba35 + uint32_t(shine) * 2 : uint32_t(word(0xb84b) + (kind - 1) * 2);
    x = (face & 0x80) ? x - byte(grip) : x + byte(grip);
    y -= byte(grip + 1);
    const int drawing = kind == 0x40 ? 0x324 + shine : 0x85 + kind;
    sprites_.draw(drawing, (face & 0x80) ? x : x - 0x0f, y, at(0x7e0258), 2, at(0x7e0268), (face & 0x80) ? 0 : 1, false);
}

void Play::doKid()
{
    loadKidWithOp();
    rereadBlocks();
    unholy();
    ctrlPlayer();
    weightlessTime();
    if (at(CharScrn) < 0x18) {
        animChar();
        gravity();
        addFall();
        setupChar();
        rereadBlocks();
        getEdges();
        firstGuard();
        checkBarr();
        collisions();
        checkGate();
        checkFloor();
        checkPress();
        checkSpikes();
        checkImpale();
        checkSlice();
        shakeLoose();
        heldBy19();
    }
    saveKid();
}

void Play::startLevel(int level, int room)
{
    loadLevel(console_, level);
    // The banners' letters (BG3 tiles 0x200-0x2ff, on dark blue): the ROM
    // leaves them in video memory from its menu (as Mesen shows at frame 2130)
    loadBoxFont(console_);
    if (room >= 0 && room < 0x18) {
        // (development) the start moved to the room's first floor place
        for (int place = 0; place < 30; ++place) {
            const uint32_t i = uint32_t(room * 30 + place);
            if ((at(levelData::kKindClass + at(levelData::kTiles + i)) & 3) == 1 && at(levelData::kObjects + i) == 0) {
                at(kStartScrn) = uint8_t(room);
                at(kStartScrn + 1) = uint8_t(place);
                break;
            }
        }
    }
    // 00:f3c3: the prince's palette (resource 0x44, row 0) in sprite palette
    // 0 (the palette's row 8)
    // 00:f3c3: the sprite palettes: the prince's (levels 10-12 their own),
    // the sword's, two more, the potions' and the guards'
    const int kidRow = (at(0x7e0579) - 9) & 0xff;
    console_.paletteRow(0x10 | 8, kidRow < 3 ? 1 : 0);
    static const uint8_t kSlots[] = {0x66, 0x68, 0x69, 0x6a, 0x6f};
    static const uint8_t kRows[] = {0xff, 0x16, 0x17, 0x18, 0x02};
    for (int k = 0; k < 5; ++k) {
        at(0x7e0200 + kSlots[k]) = uint8_t(k);
        if (k)
            console_.paletteRow(0x10 | (8 + k), kRows[k]);
    }
    for (uint32_t slot : {0x67u, 0x6bu, 0x6eu, 0x70u})
        at(0x7e0200 + slot) = 0xff;
    torchSettings();
    sprites_.loadFixed(0x43f, 0x7a00);
    at(0x7e0258) = 1;   // his depth and priority against the backgrounds
    at(0x7e025a) = 2;
    at(0x7e025b) = at(0x7e0266);
    // 00:f44b: the guards' palettes free; 01:edc2: no effects
    at(0x7e0267) = at(0x7e026b) = at(0x7e026e) = at(0x7e0270) = 0xff;
    at(0x7e0d9a) = at(0x7e0dbb) = at(0x7e0d79) = 0;
    // 01:ee15: no opponent yet
    at(0x7e0484) = 2;
    at(0x7e047a) = 0x7f;
    at(0x7e04a6) = 0x7f;
    at(0x7e062b) = 0xff;
    // 01:ed44 / 01:ee5a: a new game; 01:e04b: the strength each level starts with
    if (newGame_) {
        newGame_ = false;
        at(0x7e051d) = 3;
        // 01:ee5a: the time from the start, the banners off
        for (uint32_t a : {0x7e0547u, 0x7e052du, 0x7e052eu, 0x7e052fu, 0x7e0528u, 0x7e04b5u, 0x7e054bu,
                           0x7e054cu, 0x7e054du})
            at(a) = 0;
        // 01:ed59: a game from a password: its level, strength and time
        if (fromPassword_) {
            fromPassword_ = false;
            menus_.startFromPassword();
            level = at(0x7e0579);
        }
    }
    at(0x7e0579) = uint8_t(level);
    at(0x7e0544) = uint8_t(level);
    at(0x7e0532) = level ? 1 : 0;
    at(0x7e050a) = at(0x7e0508) = at(0x7e051d);
    for (uint32_t a : {0x7e0540u, 0x7e0502u, 0x7e04c3u, 0x7e051bu, 0x7e050eu, 0x7e0521u, 0x7e0522u, 0x7e050fu,
                       0x7e0509u, 0x7e050bu, 0x7e0518u, 0x7e0500u, 0x7e051cu})
        at(a) = 0;
    // 01:ed6f: also the random numbers' seed (each level's fights the
    // same), and the turn's counters and flags
    for (uint32_t a : {0x7e0524u, 0x7e055au, 0x7e04c1u, 0x7e04d2u, 0x7e0535u, 0x7e0287u, 0x7e09ecu, 0x7e0d79u,
                       0x7e0d9au, 0x7e0dbbu, 0x7e0e1cu, 0x7e0455u, 0x7e0454u})
        at(a) = 0;
    // 01:eda4: the recorded moves, the controls, the song of the strong ones
    for (uint32_t a : {0x7e0531u, 0x7e04dcu, 0x7e04b3u, 0x7e04b4u, 0x7e04a3u, 0x7e0574u, 0x7e0510u, 0x7e02bau})
        at(a) = 0;
    // 01:edd8: no short song asked for (before a room's scene may ask one)
    at(0x7e0541) = at(0x7e0530) = 0;
    for (uint32_t k = 0; k < 0x1e; ++k)   // no place to draw again
        at(0x7e065b + k) = 0;
    at(TransCount) = 0;
    at(MobCount) = 0;
    at(ExitOpen) = 0;
    placeGuards();   // 01:ed6c
    if (!levelStartSpecial())   // 01:df0b
        startKid();
    closeStartGate();
    at(VisScrn) = at(CharScrn);
    setNeighbours();
    findRoomNeighbours(console_, at(VisScrn));
    startRoomObjects();
    roomGuard();       // 01:f695 (01:863b)
    guardPalette();    // 01:f6a4
    // 01:f6c9: the collision rows empty
    for (uint32_t k = 0; k < 10; ++k)
        at(0x7e05f5 + k) = at(0x7e05e5 + k) = at(0x7e0605 + k) = at(0x7e0615 + k) = 0xff;
    at(0x7e0626) = 0xff;
    drawRoom(console_, at(VisScrn));
    at(EdgeWait) = 2;   // 01:eeaf (01:f6b4)
    listBackPlaces();   // 01:f6a0
    animateBack();      // 01:f452's turn of drawing (01:f461)
    drawLifeBar();
    // 01:ee34: the level's number shown (the training's always)
    if (level - 0x16 >= 0 && level - 0x16 < 5 ? true : level < 0x14 && at(0x7e04b5) == 0) {
        at(0x7e0533) = 1;
        at(0x7e0518) = 0x14;
    }
    roomChanged_ = false;
    newRoom_ = false;
    frame_ = 0;
    nextTurn_ = kFramesPerTurn;
    // The screen dark while the console unpacks; then on, and the song
    // (01:eed4)
    loadWait_ = (level < 0x14 ? kLoadFrames[level] : kUsualLoadFrames) - kFramesPerTurn;
    console_.screenOff();
}

// 00:d159 (from 01:c4ad): the sword and the potions of the room on the
// screen, sprites kept in video memory; the sword shines, potions bubble
void Play::drawItems()
{
    const int scrn = at(VisScrn);
    if (scrn >= 0x18)
        return;
    auto rom = [&](uint32_t a) { return int(console_.rom().byte(a)); };
    for (int place = 0x1d; place >= 0; --place) {
        const int object = objectAt(scrn, place), m = modifierAt(scrn, place);
        const int column = place % 10;
        if (object == 0x0a) {
            const int k = ((m - 1) & 0xff) < 2 ? (m - 1) & 0xff : 2;
            sprites_.draw(0x2b9 + rom(0x00d1f8 + uint32_t(k)), rom(0x00889f + uint32_t(column)),
                          rom(0x0088bd + uint32_t(place)) + 0x32, 4, 2, at(0x7e0268), 0, false);
            continue;
        }
        if (object != 0x12 && object != 0x13 && object != 0x14 && object != 0x15 && object != 0x16
            && object != 0x1a && object != 0x1c)
            continue;
        int k = (((m - 1) & 0xff) >> 1) & 3;
        if (object == 0x12)
            ++k;
        else if (object != 0x14)
            k = 0;
        else
            k += 5;
        sprites_.draw(0x440 + k, rom(0x00889f + uint32_t(column)) + 0x10,
                      (rom(0x0088bd + uint32_t(place)) + 0x1a + rom(0x00d278 + uint32_t(k))) & 0xff, 0, 2,
                      at(0x7e026a), 0, false);
    }
}

// 01:cbd0 / 01:cbea / 00:a4c9: while $04c3 counts down (or the prince is
// hurt: red), one frame of each turn is a single colour ($04c4: 02:abac)
void Play::flashTurn()
{
    if (at(0x7e04c3) == 0 && !(at(0x7e0509) & 0x80))
        return;
    if (at(0x7e04c3) == 0)
        at(0x7e04c4) = 0x2f;
    else
        --at(0x7e04c3);
    const int index = ((at(0x7e04c4) | 0x80) >> 3) & 0x0e;
    console_.ppu.writeRegister(0x212c, 0x08);
    console_.ppu.cgram[0] = console_.rom().word(0x02abac + uint32_t(index));
    flashing_ = true;
}

// 02:e4c7: in the pause, with the test mode asked for (the password
// SPCCMD!, $106f 1), the buttons B, Y, up, down, left, right, L, R pressed
// in turn (02:e50b; any other press starts again) turn it on ($106f 2)
void Play::testCode()
{
    if (!at(TestMode))
        return;
    const uint32_t step = at(0x7e004c);
    const uint16_t wanted = console_.rom().word(0x02e50b + step);
    if (wanted == 0) {
        sound(0x14);   // 02:9320
        at(TestMode) = 2;
        at(0x7e004c) = 0;
        return;
    }
    const uint16_t pressed = uint16_t(at(0x7e0280) | at(0x7e0281) << 8);
    if (!pressed)
        return;
    at(0x7e004c) = uint8_t(pressed == wanted ? step + 2 : 0);
}

void Play::endFlash()
{
    if (!flashing_)
        return;
    flashing_ = false;
    console_.ppu.writeRegister(0x212c, 0x1f);
    console_.ppu.cgram[0] = 0;
}

void Play::tick()
{
    if (scene_ >= 0) {
        sceneTick();
        return;
    }
    endFlash();
    if (levelEnd_) {
        levelEndTurn();
        return;
    }
    if (loadWait_ > 0) {
        if (--loadWait_ == 0) {
            levelSong();
            console_.setBrightness(0x0f);
            console_.screenOn();
        }
        return;
    }
    sprites_.startFrame();
    // 01:be95: at a turn's start, Start pauses (not in the demo) with its
    // sound (00:f919), and Select opens its menu (00:8f0a); in the pause,
    // Start or Select goes on (00:f93e), and with both held the sound test
    // opens (02:e840), or with the test mode on the test menu (02:e51d).
    // The buttons are kept from the turn's frames.
    if (paused_) {
        testCode();   // 02:e4c7
        if (menuKeys_ & 0x30) {
            log_.push_back("  pause ended");
            paused_ = false;
            console_.sound.resume();
            nextTurn_ = frame_;
            if ((at(0x7e027f) & 0x30) == 0x30) {
                if (at(TestMode) < 2)
                    menus_.soundTest();
                else
                    menus_.testMenu();
                // (the turn waits for the menu, see Select's below)
                menuKeys_ = 0;
                return;
            }
        } else {
            nextTurn_ = frame_ + 1;
        }
        menuKeys_ = 0;
    } else if (frame_ == nextTurn_) {
        if (at(0x7e0456) != 0xff && (menuKeys_ & 0x30) == 0x10) {
            log_.push_back("  paused");
            paused_ = true;
            at(0x7e004c) = 0;   // 01:beb9: the test code from its start
            console_.sound.pause();
            nextTurn_ = frame_ + 1;
        } else if (at(0x7e0456) != 0xff && (menuKeys_ & 0x30) == 0x20) {
            log_.push_back("  Select's menu");
            menus_.selectMenu();
            // The turn goes on once the menu is closed: in the ROM the menu
            // runs inside it (00:8f0a). Going on at once, the turn's sign
            // (sendBanner) was sent over the menu, which opened unseen, and
            // the sign's map took the menu's in, which then stayed
            menuKeys_ = 0;
            return;
        }
        menuKeys_ = 0;
    }
    if (frame_ == nextTurn_) {
        // 01:be62: the screen at full brightness (after a room's drawing)
        console_.setBrightness(0x0f);
        // 01:be6c: a turn lasts a frame more while the prince fights
        nextTurn_ += at(0x7e0475) == 2 ? kFramesPerTurn + 1 : kFramesPerTurn;
        // 01:eeec: a random number each turn; the strength's changes
        // cleared; the effects of the last turn forgotten (01:ef03)
        random();
        console_.sound.queueEffect(0xff);
        at(0x7e0509) = 0;
        at(0x7e050c) = 0;
        countPlayTime();   // 01:f968
        sceneTurn();       // 01:f8cc
        animMobs();
        animTrans();
        skeletonWake();    // 01:cda6
        enemyAlert();
        doKid();
        // 01:e92a (02:e4a1): with the test mode on, the button for it kills
        // the opponent
        if (at(TestMode) >= 2 && (at(0x7e0554) & 0x08))
            at(0x7e050c) = uint8_t(-at(0x7e050b));
        // 01:e927: the button that shows the time
        if (at(0x7e0554) & 0x80)
            at(0x7e0547) = 3;
        doShad();
        doThird();         // 01:f17f
        waveRoom();        // 02:ad21
        moveEffects();     // 02:c4a8
        checkStrikes();
        takeHits();
        loudFrames();      // 01:f907
        updateStrength();
        drawLifeBar();
        // 01:8122 cutcheck and 01:f664: off the room, the next one shown
        // (01:8122: not the 2 turns after a room is drawn, $055d)
        if (at(EdgeWait) != 0) {
            --at(EdgeWait);
        } else {
            loadKid();
            setupChar();
            getEdges();
            const int direction = cutCheck();
            if (direction >= 0) {
                at(0x7e058b) = uint8_t(direction);
                saveKid();
                guardAfterCut(direction);
            }
        }
        loadKid();
        if (at(CharScrn) < 0x18 && at(CharScrn) != at(VisScrn)) {
            at(VisScrn) = at(CharScrn);
            setNeighbours();
            findRoomNeighbours(console_, at(VisScrn));
            startRowObjects();
            startRoomObjects();
            at(0x7e0d9a) = at(0x7e0dbb) = 0;   // 01:f68d: no effects
            roomGuard();       // 01:f695 (01:863b)
            roomChanged_ = true;
            newRoom_ = true;
            nextTurn_ += kRoomChangeFrames;
        }
        fellOff();             // 01:859b
        // 01:effd: the time (it stops once Jaffar is dead)
        if (at(0x7e0579) < 0x13 || at(0x7e04b5) == 0)
            timeTurn();
        timeBanner();
        if (roomChanged_) {
            roomChanged_ = false;
            drawRoom(console_, at(VisScrn));
            if (newRoom_) {
                // 01:f699: only when another room is shown (not for a
                // place of this one drawn again)
                newRoom_ = false;
                console_.setBrightness(0);   // 01:f6aa: black until the next turn
                at(EdgeWait) = 2;  // 01:f6b4
                listBackPlaces();  // 01:f6a0
            }
            guardPalette();    // 01:f6a4
            drawLifeBar();
        }
        mirrorJump();          // 01:f458 (01:d147)
        animateBack();         // 01:f461
        watchTurn();
        bannerTurn();          // 01:f61a
        sendBanner();          // 01:c5f5
        // 01:f4d0: the turn's effects sent, the fight's song; 01:f6f4: the short songs
        flashTurn();
        console_.sound.sendEffects();
        fightSong();
        shortSongTurn();
        // 01:ef23: dead and a button pressed, the level again ($0579 ff);
        // the exit's stairs climbed, the next level (01:f769)
        // (01:ef9d: not while a short song plays; then 01:ef48: the song fades)
        if (at(0x7e0579) == 0xfe) {
            // (01:ef41: playing by itself, $0456 ff, as in the ending's
            // journey, the picture and the song stay)
            if (at(0x7e0456) != 0xff)
                console_.sound.fadeSong();
            over_ = true;
        }
        const bool waiting = (at(0x7e0541) & 0x80) && at(0x7e0579) != 0x80 && at(0x7e0579) != 0xfe;
        if (!over_ && !waiting && (at(0x7e0579) == 0xff || at(0x7e0544) != at(0x7e0579))) {
            if (at(0x7e0456) != 0xff)
                console_.sound.fadeSong();
            const int next = at(0x7e0544);
            if (at(0x7e0579) == 0xff) {
                startLevel(next);   // 01:ef94: dead, the level again
            } else if (next == 0x1b) {
                over_ = true;       // 01:ef5e: the training's end, back to the menu
            } else {
                // 01:fa04: before the levels 2-20, the level's time and the
                // next one's password in a window (until a button)
                if (next < 0x14 && !(next == 0x13 && at(0x7e0579) == 0x14))
                    menus_.clearWindow();
                levelEnd_ = 1;
            }
        }
    }
    drawMobs();
    // 01:f46d: the one behind first (depth 3), the other in front (depth 1)
    const bool kidInFront = kidDrawnInFront();
    // (ours: whose sprites they are, for the smooth motion: 1 the prince,
    // 2 his opponent, 3 the third, 4 the mirror's image)
    at(0x7e025a) = 2;
    at(0x7e0258) = 3;
    sprites_.setOwner(kidInFront ? 2 : 1);
    if (kidInFront)
        drawShad();
    else
        drawKid();
    at(0x7e0258) = 1;
    sprites_.setOwner(kidInFront ? 1 : 2);
    if (kidInFront)
        drawKid();
    else
        drawShad();
    sprites_.setOwner(3);
    drawThird();
    sprites_.setOwner(0);
    drawWaveRoom();    // 02:af10
    drawRocks();       // 02:be27 (01:f4a5)
    drawEffects();     // 02:c5bb (01:f4a9)
    sprites_.setOwner(4);
    drawReflection();  // 01:f4ad (01:d0db)
    sprites_.setOwner(0);
    drawItems();
    drawTorches();
    sprites_.endFrame();
    ++frame_;
}

// The log's lines: a level started, a room entered, the prince dead (with
// how he stood the turn before, and what took his strength)
void Play::watchTurn()
{
    char line[200];
    const int level = at(0x7e0579);
    if (level != loggedLevel_ && level < 0x20) {
        loggedLevel_ = level;
        loggedRoom_ = -1;
        loggedAlive_ = true;
        std::snprintf(line, sizeof line, "level %d started", level + 1);
        log_.push_back(line);
    }
    const int room = at(0x7e0472);
    if (room != loggedRoom_ && room < 0x18) {
        loggedRoom_ = room;
        std::snprintf(line, sizeof line, "  room %d", room + 1);
        log_.push_back(line);
    }
    const bool alive = (at(KidLife) & 0x80) != 0;
    const int strength = at(0x7e050a);
    if (strength < lastStrength_)
        lastHurt_ = lastStrength_ - strength;
    if (loggedAlive_ && !alive) {
        std::snprintf(line, sizeof line,
                      "  DEAD in level %d room %d: x %d, floor %d, column %d; before: posture %d, move %d; "
                      "strength %d (last hit %d); opponent %s (kind %02x, strength %d)",
                      level + 1, room + 1, at(0x7e0468), int8_t(at(0x7e046c)), int8_t(at(0x7e046b)), lastPosn_,
                      lastAction_, strength, lastHurt_, at(0x7e0484) == 2 || at(0x7e047a) == 0x7f ? "none" : "present",
                      at(0x7e0484), at(0x7e050b));
        log_.push_back(line);
    }
    loggedAlive_ = alive;
    lastStrength_ = strength;
    lastPosn_ = at(kKid);
    lastAction_ = at(0x7e046d);
}

// 01:ef65-01:f79e: after the level's window: the screen faded out (a step
// every 3 frames), the best time kept, then the next level, or the scene
// of the princess before it
void Play::levelEndTurn()
{
    if (levelEnd_ == 1) {
        console_.fadeOutMosaic(3);   // 01:9f09
        levelEnd_ = 2;
        return;
    }
    if (console_.fadeLevel() != 0)
        return;
    levelEnd_ = 0;
    console_.stopFade();
    console_.setBrightness(0);
    menus_.recordBestTime();   // 02:d836
    const int next = at(0x7e0544);
    // 01:f769: the next level's time banner, its strength, no checkpoint,
    // its time counted from 0
    if (next != 0x14 && !(next == 0x13 && at(0x7e0579) == 0x14))
        at(0x7e0547) = 1;
    at(0x7e051d) = at(0x7e050a);
    at(0x7e0627) = 0;
    at(0x7e054b) = at(0x7e054c) = at(0x7e054d) = 0;
    // 01:f79e: before some levels, a scene of the princess
    int scene = -1;
    switch (next) {
    case 0x01:
        timeLeft();
        scene = (at(0x7e0527) | at(0x7e0529)) ? 1 : 9;
        break;
    case 0x03: scene = 2; break;
    case 0x06:
    case 0x08: scene = 3; break;
    case 0x0c: scene = 8; break;
    case 0x0d: scene = 4; break;
    case 0x0f: scene = 5; break;
    case 0x13: scene = at(0x7e04b5) ? -1 : 5; break;
    default: break;
    }
    if (next == 0x14) {
        // 01:ef76: past the last level, Jaffar dead or the time up: the end
        // (01:f3d3: scene 7, or 6 when the time is up); otherwise level
        // 0x14, Jaffar's
        timeLeft();
        const bool timeUp = (at(0x7e0527) | at(0x7e0529)) == 0;
        if (timeUp || at(0x7e04b5))
            startScene(timeUp ? 6 : 7, -1);
        else
            startLevel(next);
    } else if (scene >= 0 && next < 0x14) {
        at(0x7e0579) = uint8_t(next);
        startScene(scene, next);
    } else {
        startLevel(next);
    }
}

} // namespace pop1snes

