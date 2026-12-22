// The kid's turn in the FM Towns game (see play.h): his keys (recorded in
// the demo), what he does from each pose (stand, turn, run, crouch, climb,
// jump, hang, pick up, fight), where he stands. The keys' bits: 1 up,
// 2 down, 4 right, 8 left, 0x30 the buttons; ram 0xe6be the keys held,
// 0xe6bf the last pass's, 0xe6c0 those just pressed, 0xe6c1 just released.

#include "core/pop1towns/play.h"

#include "core/pop1towns/level.h"

namespace pop1towns {

namespace {
constexpr uint16_t kHeld = 0xe6be;
constexpr uint16_t kPressed = 0xe6c0;
constexpr uint16_t kKeysNow = 0xe6c2;     // what the keys' interrupt gathered
constexpr uint16_t kLatches = 0xf229;     // 5 keys kept while fighting
constexpr uint16_t kColumn = 0xf118;      // the character's column (from 3)
constexpr uint16_t kRow = 0xf11a;         // and row (from 1)
constexpr uint16_t kGapNear = 0x4be6;     // how far a gap's edge is, by its kind
constexpr uint16_t kGapFar = 0x4beb;
} // namespace

// ---------------------------------------------------------------- keys

uint8_t Play::keyBits(uint16_t at) const
{
    // 1000:8c5d: up and down together are neither
    uint8_t al = b(at);
    if ((al & 3) == 3)
        al &= 0xfc;
    return al;
}

void Play::readKeys()
{
    // 1000:8a54: SUBPROG 1c2b: in the demo (or a replay) the recorded
    // keys, in the game the keys recorded; then the keys gathered since the
    // last pass
    if (sw(0xcd24) > 0)
        replayKeys();
    else if (w(0xcd24) == 0)
        recordKeys();
    uint8_t now = b(kKeysNow);
    if (sw(0xcd24) <= 0)
        setB(kKeysNow, 0);
    const uint8_t last = b(kHeld);
    setB(kHeld, now);
    setB(uint16_t(kHeld + 1), last);
    setB(kPressed, uint8_t((last ^ now) & now));
    setB(uint16_t(kPressed + 1), uint8_t((last ^ now) & ~now));
}

void Play::replayKeys()
{
    // SUBPROG 1c2b: pairs of (keys, passes - 1), ended by 0xffff
    uint16_t bx = w(0xcd22);
    const auto key = [&](uint16_t at) -> uint8_t& { return ram_.keys[at % ram_.keys.size()]; };
    if (ram_.keys.empty())
        return;
    setB(kKeysNow, key(bx));
    uint8_t& count = key(uint16_t(bx + 1));
    const bool borrow = count == 0;
    --count;
    if (borrow) {
        bx = uint16_t(bx + 2);
        if (key(bx) == 0xff && key(uint16_t(bx + 1)) == 0xff)
            setB(0xf2cb, 0xff);
    }
    setW(0xcd22, bx);
}

void Play::recordKeys()
{
    // SUBPROG 1c3c: the same keys as the last pair's counted (up to 256
    // passes), else a new pair; full at 0x2000 (no more recorded)
    if (ram_.keys.size() < 0x2002)
        ram_.keys.resize(0x6000);
    uint16_t bx = w(0xcd22);
    const uint8_t al = b(kKeysNow);
    if (w(0xcd20) != 0) {
        if (al == ram_.keys[bx]) {
            if (++ram_.keys[size_t(bx) + 1] != 0)
                return;
            --ram_.keys[size_t(bx) + 1];
        }
        bx = uint16_t(bx + 2);
    }
    ram_.keys[bx] = al;
    ram_.keys[size_t(bx) + 1] = 0;
    setW(0xcd20, 1);
    setW(0xcd22, bx);
    if (bx == 0x2000)
        setW(0xcd24, 0xffff);
}

uint8_t Play::heldKeys(uint16_t si) const
{
    // 1000:1c23
    return b(si) == 0 ? keyBits(kHeld) : b(uint16_t(si + 0x26));
}

uint8_t Play::pressedKeys(uint16_t si) const
{
    return b(si) == 0 ? keyBits(kPressed) : b(uint16_t(si + 0x26));
}

uint8_t Play::forwardBit(uint16_t si) const
{
    // 1000:1c54: right when facing right, else left
    return (b(uint16_t(si + 3)) & 0x80) ? 4 : 8;
}

void Play::clearLatches()
{
    for (int k = 0; k < 5; ++k)
        setB(uint16_t(kLatches + k), 0);
}

void Play::latchKeys(uint16_t si)
{
    // 1000:14e5: while fighting, each key is kept (0xff) from its press
    // until used (bit 7 cleared by its user) or let go
    if (b(uint16_t(si + 0x23)) != 2) {
        clearLatches();
        return;
    }
    const uint8_t keys = keyBits(kHeld);
    const uint8_t forward = forwardBit(si);
    const uint8_t bits[5] = {uint8_t(forward ^ 0xc), forward, 1, 2, 0x30};
    for (int k = 0; k < 5; ++k) {
        const uint16_t at = uint16_t(kLatches + k);
        if (sb(at) < 0)
            continue;
        if (!(keys & bits[k]))
            setB(at, 0);
        else if (b(at) == 0)
            setB(at, 0xff);
    }
}

int8_t Play::backKey(uint16_t si) const
{
    // 1000:1545
    const uint8_t al = b(si) == 0 ? heldKeys(si) : b(uint16_t(si + 0x26));
    return (al & (forwardBit(si) ^ 0xc)) ? -1 : 0;
}

int8_t Play::forwardKey(uint16_t si) const
{
    // 1000:155f
    const uint8_t al = b(si) == 0 ? heldKeys(si) : b(uint16_t(si + 0x26));
    return (al & forwardBit(si)) ? -1 : 0;
}

int8_t Play::upKey(uint16_t si) const
{
    // 1000:1576
    if (b(si) == 0)
        return int8_t(b(uint16_t(kLatches + 2)));
    return (b(uint16_t(si + 0x26)) & 1) ? -1 : 0;
}

int8_t Play::downKey(uint16_t si) const
{
    // 1000:1589
    const uint8_t al = b(si) == 0 ? heldKeys(si) : b(uint16_t(si + 0x26));
    return (al & 2) ? -1 : 0;
}

int8_t Play::buttonKey(uint16_t si) const
{
    // 1000:159d
    if (b(si) == 0)
        return int8_t(b(uint16_t(kLatches + 4)));
    return (b(uint16_t(si + 0x26)) & 0x30) ? -1 : 0;
}

// ---------------------------------------------------------------- the kid's turn

void Play::kidTurn()
{
    // 1000:1406
    const uint8_t music = b(0xf26d);
    if (music == 1 && !musicDone())
        return;
    if (music == 2) {
        setW(kHeld, 0);
        setB(kKeysNow, 0);
    } else {
        readKeys();
    }
    if (b(ram::kHideKid) != 0)
        return;
    if (w(0xf11e) != 0)
        setW(0xf11e, uint16_t(w(0xf11e) - 1));
    const uint16_t si = ram::kKid;
    setB(uint16_t(si + 0x2a), b(uint16_t(si + 2)));
    placeFromFrame(si);
    shadowMerges(si, ram::kGuard);
    latchKeys(si);
    if (b(ram::kUpsideDown) != 0 && b(uint16_t(si + 0x25)) == 0) {
        setB(ram::kUpsideDown, 0);
        redrawRoom();
        return;
    }
    slowFallTimer();
    setW(uint16_t(si + 0x1c), b(ram::kRoom));
    control(si, ram::kGuard);
    runSequence(si);
    fallSpeed(si);
    fallMove(si);
    framePlace(si);
    setColumn(si);
    frameBox(si);
    bumpGuard(si);
    blocksAround(si);
    bumpWalls(si);
    bumpGate(si);
    landOrGrab(si);
    pressFloor(si);
    spikesAhead(si);
    spikesUnderFeet(si);
    slicerCuts(si);
    climbingFix(si);
    landingShakes();
}

bool Play::musicDone() const
{
    // 1000:8a04: no song asked nor playing (from the CD), or else the kid
    // standing still
    if (w(0xcc00) != 0)
        return w(0xf26a) == 0;
    return !poseMoves(b(uint16_t(ram::kKid + 2)));
}

bool Play::musicDone2() const
{
    // 1000:8a1c: the same, except in the demo
    if (w(0xcc00) != 0 && w(0xcd1e) == 0)
        return w(0xf26a) == 0;
    return !poseMoves(b(uint16_t(ram::kKid + 2)));
}

void Play::bumpGuard(uint16_t si)
{
    // 1000:15b0: running or jumping into the guard, who has his sword out
    const uint16_t di = ram::kGuard;
    if (b(0xf265) < 2 || b(uint16_t(si + 0x23)) != 0 || b(uint16_t(di + 0x23)) == 0)
        return;
    if (b(uint16_t(di + 1)) >= 2 || b(uint16_t(si + 1)) == 4)
        return;
    if (!((b(uint16_t(di + 3)) ^ b(uint16_t(si + 3))) & 0x80))
        return;
    const uint16_t ax = uint16_t(distance(si, di));
    if (ax < 0xfff1) {
        const uint8_t dl = b(uint16_t(si + 2));
        if (dl < 0x16 || dl >= 0x19 || ax >= 0x10)
            return;
    }
    setW(uint16_t(si + 6), uint16_t(rowBottom(sw(kRow))));
    setSequence(si, 0x2f);
    runSequence(si);
}

void Play::climbingFix(uint16_t si)
{
    // 1000:14a9: hanging still on frame 0xb9, held to the ledge's x
    if (b(uint16_t(si + 0x2a)) != b(uint16_t(si + 2)) || b(uint16_t(si + 2)) != 0xb9)
        return;
    if (!(lookAhead(si) & 2))
        return;
    if (!(lookAhead2(si) & 2))
        return;
    if (!(lookHere(si) & 1))
        return;
    const int dx = (b(uint16_t(si + 3)) & 0x80) ? 0xc : 3;
    setW(uint16_t(si + 4), uint16_t(w(ram::kLookColumn) * 16 + dx + 8));
}

void Play::slowFallTimer()
{
    // 1000:1004
    uint8_t al = b(0xf214);
    if (al == 0)
        return;
    --al;
    setB(0xf214, al);
    uint8_t ah = 0;
    if (al != 0) {
        ah = 0xff;
        if (al < 0xf)
            ah = uint8_t(~b(0xf21f));
    }
    setB(0xf21f, ah);
}

void Play::shadowMerges(uint16_t si, uint16_t di)
{
    // 1000:1608: level 12, the kid and his shadow (one alive, the other not)
    if (b(ram::kLevel) != 0xc || (b(si) | b(di)) != 1)
        return;
    if (b(uint16_t(si + 0x25)) == 0 || b(uint16_t(di + 0x25)) != 0)
        return;
    setB(0xf21d, 7);
    setB(0xf21e, 5);
    hurtSound(si);
    hurt(si, 0x64);
    kidSound(si, 1);
}

void Play::hurtSound(uint16_t si)
{
    // 1000:8893
    const uint8_t type = b(si);
    sound(type == 2 ? 5 : type == 4 ? 6 : 4);
}

// The room changes (1000:163d to 1000:16af)
void Play::goUp(uint16_t si)
{
    setW(uint16_t(si + 6), uint16_t(w(uint16_t(si + 6)) + 0xc0));
    setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) + 3));
    setW(kRow, uint16_t(w(kRow) + 3));
    enterRoom(si, b(ram::kRoomAbove), 3);
}

void Play::goDown(uint16_t si)
{
    setW(uint16_t(si + 6), uint16_t(w(uint16_t(si + 6)) - 0xc0));
    setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) - 3));
    setW(kRow, uint16_t(w(kRow) - 3));
    enterRoom(si, b(ram::kRoomBelow), 4);
}

void Play::goLeft(uint16_t si)
{
    const uint8_t level = b(ram::kLevel);
    const uint8_t left = b(ram::kRoomLeft);
    if ((level == 0xc && left == 0x16) || (level == 0xe && left == 4)) {
        setW(0xcd98, 0xffff);
        return;
    }
    setW(uint16_t(si + 4), uint16_t(w(uint16_t(si + 4)) + 0xa0));
    setB(uint16_t(si + 0x1a), uint8_t(b(uint16_t(si + 0x1a)) + 0xa));
    setW(kColumn, uint16_t(w(kColumn) + 0xa));
    enterRoom(si, left, 1);
}

void Play::goRight(uint16_t si)
{
    setW(uint16_t(si + 4), uint16_t(w(uint16_t(si + 4)) - 0xa0));
    setB(uint16_t(si + 0x1a), uint8_t(b(uint16_t(si + 0x1a)) - 0xa));
    setW(kColumn, uint16_t(w(kColumn) - 0xa));
    enterRoom(si, b(ram::kRoomRight), 2);
}

void Play::enterRoom(uint16_t si, uint8_t room, uint8_t side)
{
    // 1000:16af
    if (b(0xf26d) == 2 && b(0xf26a) != 0) {
        setB(0xf26d, 0);
        setB(0xf26e, 0);
        setB(0xf26a, 0);
    }
    if (room < 0x18) {
        setB(0xf260, side);
        setB(ram::kRoom, room);
        makeRoom(ram_);
        return;
    }
    if (si == ram::kKid) {
        setB(uint16_t(si + 0x25), 0);
        setB(uint16_t(si + 0x22), 0xff);
        setB(ram::kHideKid, 0xff);
    }
}

// ---------------------------------------------------------------- control

void Play::control(uint16_t si, uint16_t di)
{
    // 1000:16f1
    if (b(uint16_t(si + 0x25)) == 0) {
        const uint8_t frame = b(uint16_t(si + 2));
        if (frame == 0xb1) {
            // dead on the spikes: kept there if they stay out
            tileAt(w(uint16_t(si + 0x1c)), int8_t(b(uint16_t(si + 0x1a))) - 3, int8_t(b(uint16_t(si + 0x1b))) - 1);
            uint16_t bx;
            int cx;
            if (findObject(5, bx, cx) && b(uint16_t(bx + 4)) == 0xff && b(uint16_t(bx + 6)) == 0xff) {
                setW(uint16_t(si + 4), uint16_t(xFacing(si, -8)));
                setSequence(si, 0x16);
            }
            return;
        }
        if (frame == 0xf || frame == 0x9e || frame == 0xa6 || frame == 0xab)
            setSequence(si, 0x47);
        return;
    }
    const uint8_t action = b(uint16_t(si + 1));
    if (action == 4 || action == 5) {
        clearLatches();
        return;
    }
    if (b(uint16_t(si + 0x23)) == 2) {
        swordControl(si, di);
        return;
    }
    if (b(si) >= 2) {
        guardReady(si);
        return;
    }
    switch (poseClass(si)) {
    case 0: standing(si, di); break;
    case 1: {
        // 1000:1909: starting to run: back turns
        const uint8_t al = heldKeys(si);
        if ((al & (forwardBit(si) ^ 0xc)) && !(al & 0x31))
            setSequence(si, 0x2b);
        break;
    }
    case 2: {
        // 1000:1921
        const uint8_t al = heldKeys(si);
        if ((al & (forwardBit(si) ^ 0xc)) && (al & 1))
            setSequence(si, 3);
        break;
    }
    case 3:
        // 1000:1936
        if (heldKeys(si) & (forwardBit(si) ^ 0xc))
            setSequence(si, 3);
        break;
    case 4: running(si); break;
    case 5: hanging(si); break;
    case 6: crouching(si); break;
    default: break;
    }
}

int Play::poseClass(uint16_t si) const
{
    // 1000:1c5f
    const uint8_t al = b(uint16_t(si + 2));
    if (al == 0xf)
        return 0;
    if (al == 0x30)
        return 1;
    if (al >= 0x32 && al < 0x35)
        return 0;
    if (al < 4)
        return 2;
    if (al >= 0x43 && al < 0x46)
        return 3;
    if (al < 0xf)
        return 4;
    if (al >= 0x57 && al < 0x64)
        return 5;
    if (al == 0x6d)
        return 6;
    return -1;
}

bool Play::poseMoves(uint8_t al)
{
    // 1000:1cad: false for the poses that stand still
    switch (al) {
    case 0: case 0xf: case 0xe5: case 0x6d: case 0xab: case 0xa6: case 0xb9: case 0xb1: case 0xb2:
        return false;
    default:
        return true;
    }
}

void Play::standing(uint16_t si, uint16_t di)
{
    // 1000:17a6
    if ((pressedKeys(si) & 0x30) && pickUp(si))
        return;
    if (b(0xcda0) != 0) {
        bool engage = true;
        if (b(0xf217) != 0 && !(heldKeys(si) & 0x30))
            engage = false;
        if (engage && b(0xf265) >= 2) {
            di = ram::kGuard;
            const uint16_t ax = uint16_t(distance(si, di));
            if (ax >= 0xfff6 || ax < 0x5a) {
                setB(0xf228, 1);
                if (ax >= 0xfffa) {
                    runStart(si);
                    return;
                }
                bool draw = true;
                if (b(di) == 1) {
                    const uint8_t f = b(uint16_t(di + 2));
                    if (b(uint16_t(di + 1)) == 3 || (f >= 0x6b && f < 0x76))
                        draw = false;
                }
                if (draw) {
                    drawSword(si);
                    return;
                }
            }
        }
    }
    // 1000:180f
    setB(uint16_t(si + 0x28), 0);
    const uint8_t al = heldKeys(si);
    const uint8_t forward = forwardBit(si);
    if (al & forward) {
        runStart(si);
        return;
    }
    const uint8_t back = forward ^ 0xc;
    if (al & 1) {
        if (al & back) {
            setSequence(si, 3);
            return;
        }
        standUp(si);
        return;
    }
    if (al & 2) {
        standDown(si);
        return;
    }
    if (al & back) {
        if (al & 0x30)
            stepCareful(si);
        else
            standBack(si);
    }
}

void Play::standUp(uint16_t si)
{
    // 1000:183f: up: into the exit, or a jump up
    const auto exitThere = [&](uint16_t look) { return (uint8_t(look) >> 3) == 0xe; };
    if (!exitThere(lookHere(si)) && !exitThere(lookAhead2(si)) && !exitThere(lookAhead(si))) {
        jumpUp(si);
        return;
    }
    if (b(0xf212) == 0 || mapByte(levelMap::kMods + w(ram::kLookIndex)) < 0x1e) {
        jumpUp(si);
        return;
    }
    setW(uint16_t(si + 4), uint16_t(w(ram::kLookColumn) * 16 + 0xe));
    setB(uint16_t(si + 3), b(uint16_t(si + 3)) & 0x7f);
    setSequence(si, 0x46);
}

void Play::standDown(uint16_t si)
{
    // 1000:189a: down: a step back to the edge, climb down, or crouch
    if (!standable(uint8_t(lookAhead(si)))) {
        const int d = edgeDistance(si);
        if (d < 3) {
            setW(uint16_t(si + 4), uint16_t(xFacing(si, 5)));
            setColumn(si);
            return;
        }
    }
    const uint16_t behind = lookAhead2(si);
    setW(0xf050, behind);
    if (standable(uint8_t(behind)) || edgeDistance(si) < 9) {
        setSequence(si, 0x32);
        return;
    }
    const uint16_t here = lookHere(si);
    if (!edgeAhead(si, here)) {
        setSequence(si, 0x32);
        return;
    }
    const uint8_t kind = uint8_t(here) >> 3;
    if (kind == 0xd || (kind == 4 && !(b(uint16_t(si + 3)) & 0x80) && ((here >> 8) >> 2) < 6)) {
        setSequence(si, 0x32);
        return;
    }
    setW(uint16_t(si + 4), uint16_t(xFacing(si, edgeDistance(si) - 0xa)));
    setSequence(si, 0x44);
}

void Play::running(uint16_t si)
{
    // 1000:1947
    const uint8_t al = heldKeys(si);
    if (!(al & 0xc)) {
        const uint8_t frame = b(uint16_t(si + 2));
        if (frame == 7 || frame == 0xb)
            setSequence(si, 0xd);
        return;
    }
    if (al & forwardBit(si)) {
        setSequence(si, 6);
        return;
    }
    if (al & 1) {
        if (pressedKeys(si) & 1)
            return;
        runJump(si);
    } else if (al & 2) {
        setSequence(si, 0x1a);
    }
}

void Play::hanging(uint16_t si)
{
    // 1000:1992
    const uint8_t al = heldKeys(si);
    if (w(0xf11e) == 0 && (al & 1)) {
        // up: climb
        const uint16_t look = lookAbove(si);
        const uint8_t kind = uint8_t(look) >> 3;
        bool facingRight = b(uint16_t(si + 3)) & 0x80;
        if (kind == 0xb || kind == 0xd) {
            setSequence(si, facingRight ? 0x49 : 0xa);
            return;
        }
        if (kind == 4 && !facingRight && ((look >> 8) >> 2) < 6) {
            setSequence(si, 0x49);
            return;
        }
        setSequence(si, 0xa);
        return;
    }
    if (al & 0x30) {
        bool keep = false;
        if (b(uint16_t(si + 1)) == 6) {
            keep = true;
        } else {
            const uint16_t look = lookHere(si);
            const uint8_t kind = uint8_t(look) >> 3;
            if (look & 2) {
                setSequence(si, 0x19);
                return;
            }
            if (b(uint16_t(si + 3)) & 0x80) {
                keep = true;
            } else if (kind == 0x10) {
                setSequence(si, 0x19);
                return;
            } else if (look & 1) {
                keep = true;
            } else if (kind == 1) {
                setSequence(si, 0x19);
                return;
            } else {
                keep = true;
            }
        }
        if (keep && standable(uint8_t(lookAbove(si))))
            return;
    }
    // 1000:1a1c: let go
    bool fall = false;
    if (!standable(uint8_t(lookAhead2(si))) && !standable(uint8_t(lookHere(si))))
        fall = true;
    if (fall) {
        setSequence(si, 0x17);
        return;
    }
    const uint16_t look = lookHere(si);
    bool back = false;
    if (look & 2) {
        back = true;
    } else if (!(b(uint16_t(si + 3)) & 0x80)) {
        const uint8_t kind = uint8_t(look) >> 3;
        back = kind == 1 || kind == 0x10;
    }
    if (back)
        setW(uint16_t(si + 4), uint16_t(xFacing(si, -7)));
    setSequence(si, 0xb);
}

void Play::crouching(uint16_t si)
{
    // 1000:1a60
    if (b(uint16_t(si + 0x28)) != 0 && pickUp(si))
        return;
    uint8_t al = heldKeys(si);
    setB(uint16_t(si + 0x28), 0);
    if ((al & 0xd) || !(al & 2)) {
        setSequence(si, 0x31);
        return;
    }
    if (b(si) == 0)
        al = keyBits(uint16_t(kHeld + 1));
    if (al & (forwardBit(si) ^ 0xc))
        setSequence(si, 0x4f);
}

bool Play::potionKind(uint16_t look, uint8_t& kind)
{
    // 1000:1b20: kinds 6 to 0xa are flasks
    kind = uint8_t(look) >> 3;
    return kind >= 6 && kind < 0xb;
}

bool Play::pickUp(uint16_t si)
{
    // 1000:1a9c: a flask or the sword here or ahead
    uint8_t kind;
    if (potionKind(lookHere(si), kind) || kind == 0xc) {
        if (!standable(uint8_t(lookAhead2(si))))
            return false;
        if (b(uint16_t(si + 2)) != 0x6d) {
            setW(uint16_t(si + 4), uint16_t(xFacing(si, -16)));
            setColumn(si);
        }
    }
    if (!potionKind(lookAhead(si), kind) && kind != 0xc)
        return false;
    setB(uint16_t(si + 0x28), 0xff);
    // 1000:1ae0
    if (b(uint16_t(si + 2)) == 0x6d) {
        setB(uint16_t(si + 0x28), 0);
        potionEffect(kind);
        setSequence(si, kind == 0xc ? 0x5b : 0x4e);
        return true;
    }
    int dx;
    const int ax = edgeDistance(si, dx);
    if (dx != 2)
        setW(uint16_t(si + 4), uint16_t(xFacing(si, ax)));
    if (b(uint16_t(si + 3)) & 0x80)
        setW(uint16_t(si + 4), uint16_t(xFacing(si, -2)));
    setSequence(si, 0x32);
    return true;
}

void Play::swordControl(uint16_t si, uint16_t di)
{
    // 1000:1b33: with the sword out
    if (b(uint16_t(si + 1)) >= 2)
        return;
    const uint8_t kind = uint8_t(lookHere(si)) >> 3;
    bool facing = kind == 1;
    if (!facing) {
        const uint8_t sees = b(0xf265);
        facing = sees >= 2 || (sees != 0 && kind == 0xb);
    }
    if (facing) {
        const uint16_t ax = uint16_t(distance(si, di));
        if (ax >= 0x5a) {
            if (ax < 0x80) {
                if (b(ram::kLevel) != 0xe)
                    facing = false;
            } else if (ax < 0xfffc) {
                swordAdvance(si);
                return;
            }
        }
    }
    if (!facing) {
        // 1000:1b78
        const uint8_t type = b(si);
        if (type == 0)
            setB(0xf228, 0);
        if (type < 2) {
            if (b(uint16_t(si + 2)) == 0xab) {
                setB(uint16_t(si + 0x23), 0);
                setSequence(si, 0x5c);
            }
            return;
        }
    }
    // 1000:1b96
    bool parry = false;
    if (b(uint16_t(si + 2)) == 0xa1) {
        if (buttonKey(si) >= 0) {
            setSequence(si, 0x39);
            return;
        }
        parry = true;
    } else {
        parry = buttonKey(si) < 0;
    }
    if (parry) {
        if (b(si) == 0)
            setB(0xf21b, 0xf);
        if (parryCheck(si))
            return;
    }
    if (downKey(si) < 0) {
        const uint8_t frame = b(uint16_t(si + 2));
        if (frame != 0x9e && frame != 0xaa && frame != 0xab)
            return;
        setB(uint16_t(si + 0x23), 0);
        const uint8_t type = b(si);
        if (type == 0) {
            setB(0xf217, 1);
            setB(0xf219, 9);
            setB(0xf228, 0);
            setSequence(si, 0x5d);
        } else {
            setSequence(si, type == 1 ? 0x5c : 0x57);
        }
        return;
    }
    if (upKey(si) < 0)
        swordStrikeKey(si, di);
    else if (backKey(si) < 0)
        swordBack(si);
    else if (forwardKey(si) < 0)
        swordForward(si);
}

void Play::guardReady(uint16_t si)
{
    // 1000:1c32
    if (b(uint16_t(si + 2)) != 0xa6 || !(b(uint16_t(si + 0x26)) & 2))
        return;
    if (b(uint16_t(si + 0x26)) & (forwardBit(si) ^ 0xc))
        drawSword(si);
    else
        setSequence(si, 0x50);
}

void Play::jumpUp(uint16_t si)
{
    // 1000:1d0b: up to a ledge to grab, or a jump in place
    setW(0xf050, lookAbove(si));
    if (!edgeAhead(si, lookAboveBehind(si))) {
        setW(0xf050, lookAboveAhead(si));
        if (!edgeAhead(si, lookAbove(si)) || edgeDistance(si) < 6) {
            // 1000:1d8c
            int dx;
            const int ax = edgeDistance(si, dx);
            if (ax < 4 && dx == 1)
                setW(uint16_t(si + 4), uint16_t(xFacing(si, ax - 3)));
            const int column = columnOf(int16_t(uint16_t(frameX(si) - 6 + 8)));
            const uint16_t look = tileAt(w(uint16_t(si + 0x1c)), column - 3, sw(kRow) - 2);
            if (!standable(uint8_t(look)) && !(look & 2))
                setSequence(si, 0x1c);
            else
                setSequence(si, 0xe);
            return;
        }
        if (!standable(uint8_t(lookAhead2(si)))) {
            setW(uint16_t(si + 4), uint16_t(xFacing(si, edgeDistance(si) - 0xc)));
            setSequence(si, 0x10);
            return;
        }
        setW(uint16_t(si + 4), uint16_t(xFacing(si, edgeDistance(si) - 0x10)));
        setColumn(si);
    }
    // 1000:1d5a
    int ax = edgeDistance(si);
    if (ax < 4) {
        int dx;
        const int far = edgeDistance(si, dx);
        if (!(far < 4 && dx == 1)) {
            setW(uint16_t(si + 4), uint16_t(xFacing(si, ax)));
            setSequence(si, 8);
            return;
        }
    }
    setW(uint16_t(si + 4), uint16_t(xFacing(si, ax - 4)));
    setSequence(si, 0x18);
}

void Play::standBack(uint16_t si)
{
    // 1000:1dce: back: a careful step to the edge, or a turn
    int dx;
    uint16_t cx;
    const int ax = edgeDistance(si, dx, cx);
    if (ax < 8 && dx == 1 && (uint8_t(cx) >> 3) != 0xb) {
        if (ax == 0)
            return;
        stepCareful(si);
        return;
    }
    setSequence(si, 1);
}

void Play::stepCareful(uint16_t si)
{
    // 1000:1df1
    int dx;
    int ax = edgeDistance(si, dx);
    if (ax == 0) {
        if (dx == 1 || w(0xf11c) == 0) {
            ax = 0xb;
        } else {
            setW(0xf11c, 0);
            setSequence(si, 0x2c);
            return;
        }
    }
    setW(0xf11c, uint16_t(ax));
    setSequence(si, ax + 0x1c);
}

void Play::runStart(uint16_t si)
{
    // 1000:1e18: a run, or the sword out when the guard is close behind
    if (b(0xcda0) != 0 && b(0xf265) >= 2 && distance(si, ram::kGuard) < 0 && edgeDistance(si) >= 2) {
        setB(uint16_t(si + 0x23), 2);
        setB(0xf217, 0);
        setSequence(si, 0x59);
        return;
    }
    setSequence(si, 5);
}

void Play::runJump(uint16_t si)
{
    // 1000:1e50: a running jump from where the floor ends
    if (b(uint16_t(si + 2)) < 7)
        return;
    setW(0xf06c, uint16_t(xFacing(si, 6)));
    setW(0xf070, uint16_t(columnOf(sw(0xf06c))));
    setW(0xf06e, 0);
    bool found = false;
    do {
        int column = sw(0xf070) - 1;
        if (b(uint16_t(si + 3)) & 0x80)
            column += 2;
        setW(0xf070, uint16_t(column));
        const uint16_t look = tileAt(w(uint16_t(si + 0x1c)), column - 3, sw(kRow) - 1);
        if ((uint8_t(look) >> 3) == 5 || !standable(uint8_t(look))) {
            found = true;
            break;
        }
        setW(0xf06e, uint16_t(w(0xf06e) + 1));
    } while (w(0xf06e) < 2);
    if (found) {
        uint16_t ax = uint16_t(distanceInColumn(si, sw(0xf06c)) + w(0xf06e) * 16 - 0x10);
        if (!(ax >= 0xfff8 || ax < 2)) {
            if (ax < 0x80)
                return;
            ax = 0xfffd;
        }
        setW(uint16_t(si + 4), uint16_t(xFacing(si, int16_t(uint16_t(ax + 4)))));
    }
    setSequence(si, 4);
}

void Play::drawSword(uint16_t si)
{
    // 1000:1f1e
    if (b(si) == 0)
        setB(uint16_t(si + 0x26), 0);
    setB(uint16_t(si + 0x23), 2);
    const uint8_t type = b(si);
    if (type == 0)
        setB(0xf217, 0);
    setSequence(si, type < 2 ? 0x37 : 0x5a);
}

void Play::swordAdvance(uint16_t si)
{
    // 1000:1f46
    const uint16_t look = lookAhead(si);
    if ((look & 2) || ((uint8_t(look) >> 3) == 0x10 && !(b(uint16_t(si + 3)) & 0x80)))
        setW(uint16_t(si + 4), uint16_t(xFacing(si, -16)));
    setSequence(si, 0x3c);
}

bool Play::parryCheck(uint16_t si)
{
    // 1000:1f6f
    const uint8_t frame = b(uint16_t(si + 2));
    int n;
    if (frame == 0x9d || frame == 0x9e || frame == 0xaa || frame == 0xab || frame == 0xa5)
        n = b(si) == 0 ? 0x4b : 0x3a;
    else if (frame == 0x96 || frame == 0xa1)
        n = 0x42;
    else
        return false;
    setSequence(si, n);
    if (b(si) == 0)
        setB(uint16_t(kLatches + 4), 1);
    return true;
}

void Play::swordStrikeKey(uint16_t si, uint16_t di)
{
    // 1000:1fb1
    const uint8_t frame = b(uint16_t(si + 2));
    const auto strike = [&](int n) {
        if (b(si) == 0)
            setB(uint16_t(kLatches + 2), 1);
        setSequence(si, n);
    };
    if (frame == 0xa7) {
        strike(0x3d);
        return;
    }
    if (frame != 0x9e && frame != 0xaa && frame != 0xab && frame != 0xa8 && frame != 0xa5)
        return;
    if (uint16_t(distance(si, di)) < 0x20) {
        if (b(si) != 0) {
            if (b(uint16_t(di + 2)) == 0x98)
                strike(0x3e);
            return;
        }
        const uint8_t dl = b(uint16_t(di + 2));
        if (dl == 0xa8)
            return;
        if (dl == 0x97 || dl == 0x98 || dl == 0xa2) {
            strike(0x3e);
            return;
        }
        if (dl == 0x99) {
            strike(0x3e);
            runSequence(si);
            return;
        }
    }
    if (b(si) == 0)
        strike(0x3e);
    else
        pressForward(si);
}

void Play::swordBack(uint16_t si)
{
    // 1000:2023
    const uint8_t frame = b(uint16_t(si + 2));
    if (frame != 0x9e && frame != 0xaa && frame != 0xab)
        return;
    if (b(si) == 0) {
        setB(kLatches, 1);
        setSequence(si, 0x56);
    } else {
        setSequence(si, 0x38);
    }
}

void Play::swordForward(uint16_t si)
{
    // 1000:2048
    const uint8_t frame = b(uint16_t(si + 2));
    if (frame != 0x9e && frame != 0xaa && frame != 0xab)
        return;
    if (b(si) == 0)
        setB(uint16_t(kLatches + 1), 1);
    setSequence(si, 0x39);
}

// ---------------------------------------------------------------- where he stands

int Play::frameX(uint16_t si) const
{
    // 1000:4a48: x of the frame's foot
    const int ax = int8_t(uint8_t(b(uint16_t(si + 0x17)) - (b(uint16_t(si + 0x19)) & 0x1f)));
    return xFacing(si, ax);
}

void Play::setColumn(uint16_t si)
{
    // 1000:4963
    ram_.loadFrame(si);
    const int column = columnOf(frameX(si));
    setB(uint16_t(si + 0x1a), uint8_t(column));
    setW(kColumn, uint16_t(column));
}

void Play::placeFromFrame(uint16_t si)
{
    // 1000:4973
    const int x = frameX(si) - 8;
    const int column = (int16_t(uint16_t(x)) >> 4) + 3;
    const int row = int16_t(uint16_t(w(uint16_t(si + 6)) + 0x37)) >> 6;
    setB(uint16_t(si + 0x1a), uint8_t(column));
    setW(kColumn, uint16_t(column));
    setB(uint16_t(si + 0x1b), uint8_t(row));
    setW(kRow, uint16_t(row));
}

void Play::framePlace(uint16_t si)
{
    // 1000:499a
    setW(0xf054, uint16_t(xFacing(si, int8_t(b(uint16_t(si + 0x17))))));
    setW(0xf056, uint16_t(int8_t(b(uint16_t(si + 0x18))) + w(uint16_t(si + 6))));
}

uint16_t Play::lookAt(uint16_t si, int column, int row)
{
    // 1000:49af
    return tileAt(w(uint16_t(si + 0x1c)), column - 3, row - 1);
}

uint16_t Play::lookHere(uint16_t si)
{
    return lookAt(si, sw(kColumn), sw(kRow));  // 1000:49b9
}

uint16_t Play::lookAhead(uint16_t si)
{
    // 1000:49c2: the column before him
    int column = sw(kColumn) - 1;
    if (b(uint16_t(si + 3)) & 0x80)
        column += 2;
    setW(0xf040, uint16_t(column));
    return lookAt(si, column, sw(kRow));
}

uint16_t Play::lookAhead2(uint16_t si)
{
    // 1000:49ed: the column behind him
    int column = sw(kColumn) + 1;
    if (b(uint16_t(si + 3)) & 0x80)
        column -= 2;
    setW(0xf042, uint16_t(column));
    return lookAt(si, column, sw(kRow));
}

uint16_t Play::lookAheadFar(uint16_t si)
{
    // 1000:49d8: two columns before him
    int column = sw(kColumn) - 2;
    if (b(uint16_t(si + 3)) & 0x80)
        column += 4;
    return lookAt(si, column, sw(kRow));
}

uint16_t Play::lookAbove(uint16_t si)
{
    // 1000:4a03
    const int row = sw(kRow) - 1;
    setW(0xf044, uint16_t(row));
    return lookAt(si, sw(kColumn), row);
}

uint16_t Play::lookAboveBehind(uint16_t si)
{
    // 1000:4a11
    const int row = sw(kRow) - 1;
    int column = sw(kColumn) - 1;
    if (b(uint16_t(si + 3)) & 0x80)
        column += 2;
    setW(0xf040, uint16_t(column));
    setW(0xf044, uint16_t(row));
    return lookAt(si, column, row);
}

uint16_t Play::lookAboveAhead(uint16_t si)
{
    // 1000:4a2c
    const int row = sw(kRow) - 1;
    int column = sw(kColumn) + 1;
    if (b(uint16_t(si + 3)) & 0x80)
        column -= 2;
    setW(0xf042, uint16_t(column));
    setW(0xf044, uint16_t(row));
    return lookAt(si, column, row);
}

void Play::frameBox(uint16_t si)
{
    // 1000:4a77: the frame's left and right (0xf05c, 0xf05e) and inside
    // them (0xf060, 0xf062)
    const uint16_t size = characterSize(si);
    const uint8_t width2 = uint8_t(size << 1);
    setW(0xf058, uint16_t((size & 0xff00) | width2));
    uint16_t ax = uint16_t(w(0xf054) + 0x30);
    if (b(uint16_t(si + 3)) & 0x80)
        ax = uint16_t(ax - width2);
    setW(0xf05c, ax);
    setW(0xf05e, uint16_t(ax + width2));
    const int dx = (b(uint16_t(si + 0x19)) & 0x20) ? 3 : 0;
    setW(0xf060, uint16_t(w(0xf05c) + dx));
    setW(0xf062, uint16_t(w(0xf05e) - dx));
}

uint16_t Play::characterSize(uint16_t si)
{
    // 1000:4ac4: the frame's picture's width and half its height
    uint16_t size = 0;
    if (b(uint16_t(si + 2)) != 0)
        size = ram_.pictureSize(ram_.frameTable(si), (b(uint16_t(si + 0x15)) & 0x7f) - 1);
    const uint8_t half = uint8_t((uint8_t(size >> 8) + 1) >> 1);
    return uint16_t((size & 0xff) | half << 8);
}

int Play::edgeDistance(uint16_t si)
{
    // 1000:4ad1: how far into his column he stands, towards where he faces
    return distanceInColumn(si, frameX(si));
}

int Play::distanceInColumn(uint16_t si, int x)
{
    // 1000:4ad4
    columnOf(x);
    int ax = w(0xf052);
    if (b(uint16_t(si + 3)) & 0x80)
        ax = 0xf - ax;
    return ax;
}

int Play::edgeDistance(uint16_t si, int& dx)
{
    uint16_t cx;
    return edgeDistance(si, dx, cx);
}

int Play::edgeDistance(uint16_t si, int& dx, uint16_t& cx)
{
    // 1000:4ae5: how far to where he can go (dx 1: an edge, 2: none)
    framePlace(si);
    frameBox(si);
    int ax;
    setW(0xf04c, lookHere(si));
    if (blockKind(w(0xf04c)) != 0) {
        setW(ram::kLookColumn, w(kColumn));
        ax = gapReach(si);
        if (ax >= 0)
            goto found;
    }
    {
        const uint16_t look = lookAhead(si);
        setW(0xf04c, look);
        const uint8_t kind = uint8_t(look) >> 3;
        if (!(kind == 0x10 && !(look & 1) && (b(uint16_t(si + 3)) & 0x80))) {
            if (blockKind(look) != 0) {
                setW(ram::kLookColumn, w(0xf040));
                ax = gapReach(si);
                if (ax >= 0)
                    goto found;
            }
            const uint8_t dl = uint8_t(w(0xf04c)) >> 3;
            bool open;
            if (dl == 0)
                open = !standable(uint8_t(w(0xf04c)));
            else if (dl == 1)
                open = true;
            else if (dl <= 3)
                goto none;
            else if ((dl >= 6 && dl <= 0xa) || dl == 0xc) {
                ax = edgeDistance(si);
                if (ax == 0)
                    goto none;
                dx = 0;
                cx = w(0xf04c);
                return ax;
            } else {
                open = !standable(uint8_t(w(0xf04c)));
            }
            if (!open)
                goto none;
        }
    }
    // 1000:4b77
    ax = edgeDistance(si);
    if (ax >= 0xe)
        ax = 0xe;
    dx = 0;
    cx = w(0xf04c);
    return ax;
found:
    if (uint16_t(ax) < 0xe) {
        dx = 1;
        cx = w(0xf04c);
        return ax;
    }
none:
    dx = 2;
    cx = w(0xf04c);
    return 0xb;
}

int Play::blockKind(uint16_t look) const
{
    // 1000:4c0b: gates and 0x10 1, slicers and 0xd 3, walls 4
    const uint8_t dl = uint8_t(look) >> 3;
    if (dl == 4 || dl == 0x10)
        return 1;
    if (dl == 0xb || dl == 0xd)
        return 3;
    return (look & 2) ? 4 : 0;
}

int Play::gapReach(uint16_t si)
{
    // 1000:4b93: how far to the block at ram::kLookColumn (-1: none)
    const uint16_t look = w(0xf04c);
    if ((uint8_t(look) & 0xf8) == 0x20) {
        // 1000:4c59: a gate open above his head lets him by
        const uint8_t al = uint8_t((mapByte(levelMap::kMods + w(ram::kLookIndex)) >> 2) + 6);
        if (al >= b(0xf059))
            return -1;
    }
    setW(0xf064, uint16_t(w(ram::kLookColumn) * 16 + 8));
    const int bx = blockKind(look);
    if (bx == 0)
        return -1;
    if (b(uint16_t(si + 3)) & 0x80)
        return int16_t(uint16_t(w(0xf064) + b(uint16_t(kGapNear + bx)) - w(0xf062)));
    const uint16_t dx = uint16_t(w(0xf064) + 0xf - b(uint16_t(kGapFar + bx)));
    return int16_t(uint16_t(w(0xf060) - dx));
}

bool Play::edgeAhead(uint16_t si, uint16_t look)
{
    // 1000:4d05: carry: the tile in 0xf050 open and `look` a floor to hang from
    setW(0xf06c, look);
    const uint16_t other = w(0xf050);
    const uint8_t kind = uint8_t(other) >> 3;
    if (other & 2)
        return false;
    if (!(other & 1) && kind == 0x10 && (b(uint16_t(si + 3)) & 0x80))
        return false;
    if (standable(uint8_t(other)))
        return false;
    const uint8_t dl = uint8_t(look) >> 3;
    if (dl == 1 && (look >> 8) != 0)
        return false;
    if ((look & 1) && dl == 0x10 && !(b(uint16_t(si + 3)) & 0x80))
        return false;
    return standable(uint8_t(look));
}

int Play::distance(uint16_t si, uint16_t di) const
{
    // 1000:4c8e: from si to di, as si faces (0x7f: other room)
    if (w(uint16_t(si + 0x1c)) != w(uint16_t(di + 0x1c)))
        return 0x7f;
    int ax = int16_t(uint16_t(w(uint16_t(di + 4)) - w(uint16_t(si + 4))));
    if (ax < 0) {
        if (ax < -0x7f)
            ax = -0x7f;
    } else if (ax >= 0x80) {
        ax = 0x7f;
    }
    if (!(b(uint16_t(si + 3)) & 0x80))
        ax = -ax;
    if ((b(uint16_t(si + 3)) ^ b(uint16_t(di + 3))) & 0x80) {
        if (uint16_t(ax) < 0x72)
            ax += 0xd;
    }
    return int16_t(uint16_t(ax));
}

} // namespace pop1towns
