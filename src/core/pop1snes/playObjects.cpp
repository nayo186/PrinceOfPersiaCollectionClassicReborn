#include <cstdio>
// The level's moving objects (Apple II: MOVER), as the ROM moves them:
// gates, the exit door, buttons and their links, loose floors that shake
// and fall, spikes, slicers and the objects that only shine or bubble.

#include "core/pop1snes/play.h"

#include "core/pop1snes/level.h"
#include "core/pop1snes/playRam.h"
#include "core/pop1snes/room.h"

namespace pop1snes {

using namespace playRam;

namespace {
constexpr uint32_t kPlaceInWindow = 0x0088db;   // 00:88db: a place's row and column in the window
constexpr uint32_t kGateDown = 0x01d214;        // 01:d214: how fast a gate drops, by its state
constexpr uint32_t kGateUp = 0x01d21d;          // 01:d21d: how a gate rises, by its state
constexpr uint32_t kMobFloorY = 0x01ed04;       // 01:ed04: the y a falling floor lands at, by row
constexpr uint32_t kMobStartY = 0x01ecfa;       // 01:ecfa: a falling floor's first y, by row
constexpr uint32_t kRowTop = 0x01ecfe;          // 01:ecfe: the y of the floor, by row
}

uint32_t Play::placeIndex(int scrn, int place)
{
    return uint32_t((scrn & 0x1f) * 30 + place);
}

// 01:bd70: where room `scrn` is in the window of places (false: not there)
bool Play::windowOffset(int scrn, int& column, int& row)
{
    const int rooms[9] = {at(0x7e024f), at(0x7e0250), at(0x7e0251), at(0x7e0252), at(0x7e0253),
                          at(0x7e0254), at(0x7e0255), at(0x7e0256), at(0x7e0257)};
    static const int8_t kColumn[9] = {0, -10, 10, 0, 0, -10, -10, 10, 10};
    static const int8_t kRow[9] = {0, 0, 0, -3, 3, -3, 3, -3, 3};
    for (int k = 0; k < 9; ++k)
        if (scrn == rooms[k]) {
            column = kColumn[k];
            row = kRow[k];
            return true;
        }
    return false;
}

// 01:bc60 / 01:bcc2 / 01:bd19: a place's kind, object or modifier changed,
// in the level and in the window of places on the screen
void Play::setPlace(int scrn, int place, int what, int value)
{
    static const uint32_t kLevel[3] = {levelData::kTiles, levelData::kObjects, levelData::kModifiers};
    static const uint32_t kWindow[3] = {roomWindow::kTiles, roomWindow::kObjects, roomWindow::kModifiers};
    at(kLevel[what] + placeIndex(scrn, place)) = uint8_t(value);
    const int inWindow = console_.rom().byte(kPlaceInWindow + uint32_t(place));
    int column = 0, row = 0;
    if ((inWindow & 0x80) || !windowOffset(scrn, column, row))
        return;
    column += inWindow & 0x0f;
    row += inWindow >> 4;
    if (column < 0 || column >= 0x0f || row < 0 || row >= 5)
        return;
    const uint32_t w = uint32_t(row * 16 + column);
    at(kWindow[what] + w) = uint8_t(value);
    if (what == 0)
        at(roomWindow::kPieces + w) = at(levelData::kPieceOf + uint32_t(value & 0xff));
    roomChanged_ = true;
}

int Play::modifierAt(int scrn, int place)
{
    return at(levelData::kModifiers + placeIndex(scrn, place));
}

int Play::objectAt(int scrn, int place)
{
    return at(levelData::kObjects + placeIndex(scrn, place));
}

// 01:be17: the next random number
int Play::random()
{
    const int r = at(Random);
    const int next = (((r * 4) & 0xff) + r) & 0xff;
    at(Random) = uint8_t(next + 0x17);
    randomCarry_ = next + 0x17 > 0xff;
    return at(Random);
}

// 01:dcfa addtrans: the current object (place, room, state) into the list,
// or its state changed if it is there
void Play::addTrans()
{
    const int count = at(TransCount);
    for (int x = count; x > 0; --x)
        if (at(TransPlace + uint32_t(x)) == at(TransPlace) && at(TransScrn + uint32_t(x)) == at(TransScrn)) {
            at(TransState + uint32_t(x)) = at(TransState);
            return;
        }
    if (count == 0x1f)
        return;
    const uint32_t x = uint32_t(count + 1);
    at(TransCount) = uint8_t(x);
    at(TransState + x) = at(TransState);
    at(TransPlace + x) = at(TransPlace);
    at(TransScrn + x) = at(TransScrn);
}

void Play::startObject(int scrn, int place, int state)
{
    at(TransPlace) = uint8_t(place);
    at(TransScrn) = uint8_t(scrn);
    at(TransState) = uint8_t(state);
    addTrans();
}

// 01:dcdb: the current object stops
void Play::stopObject()
{
    at(TransState) = 0xff;
}

// Whether the current object is in the room on the screen, or in its left
// neighbour's right column (seen at the screen's left edge)
bool Play::objectSeen()
{
    const int scrn = at(TransScrn);
    if (scrn == at(VisScrn))
        return true;
    const int place = at(TransPlace);
    return scrn == at(0x7e0566) && (place == 9 || place == 0x13 || place == 0x1d);
}

// 01:d4e4 animtrans: each moving object one step; the stopped ones out
void Play::animTrans()
{
    at(0x7e07fd) = 0;
    int x = at(TransCount);
    if (x == 0)
        return;
    bool stopped = false;
    for (; x > 0; --x) {
        at(TransCurrent) = uint8_t(x);
        animObject(x);
        x = at(TransCurrent);
        if (at(TransState) & 0x80) {
            stopped = true;
            at(TransState) = 0xff;
        }
        at(TransState + uint32_t(x)) = at(TransState);
    }
    if (!stopped)
        return;
    int y = 0;
    const int count = at(TransCount);
    for (int k = 1; k <= count; ++k) {
        if (at(TransState + uint32_t(k)) == 0xff)
            continue;
        ++y;
        at(TransState + uint32_t(y)) = at(TransState + uint32_t(k));
        at(TransPlace + uint32_t(y)) = at(TransPlace + uint32_t(k));
        at(TransScrn + uint32_t(y)) = at(TransScrn + uint32_t(k));
    }
    at(TransCount) = uint8_t(y);
}

// 01:d650: object x of the list one step
void Play::animObject(int x)
{
    at(TransPlace) = at(TransPlace + uint32_t(x));
    at(TransScrn) = at(TransScrn + uint32_t(x));
    at(TransState) = at(TransState + uint32_t(x));
    const int scrn = at(TransScrn), place = at(TransPlace);
    at(ObjModifier) = uint8_t(modifierAt(scrn, place));
    const int object = objectAt(scrn, place);
    switch (object) {
    case 0x02: animFloor(); break;
    case 0x04: case 0x05: animButton(); break;
    case 0x06: animGate(); break;
    case 0x24: case 0x07: animExit(); break;
    case 0x0e: animSpikes(); break;
    case 0x20: anim20(); break;
    case 0x0c: case 0x0d: animTeeth(object); break;
    case 0x1e: anim1e(); break;
    case 0x10: animSlicer(); break;
    case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x1a: case 0x1c: animPotion(); break;
    case 0x0a: animSword(); break;
    case 0x1b: anim1b(); break;
    case 0x19: anim19(); break;
    case 0x2a: case 0x2b: anim2a(); break;
    default: stopObject(); break;
    }
    setPlace(scrn, place, 2, at(ObjModifier));
}

// 01:d70f: a loose floor shakes, and falls
void Play::animFloor()
{
    if (at(TransState) & 0x80)
        return;
    const int m = (at(ObjModifier) + 1) & 0xff;
    at(ObjModifier) = uint8_t(m);
    if (m & 1)
        sound(5);
    if (m & 0x80) {
        if (at(0x7e0579) == 0x0e && at(TransScrn) == 0x12)
            return;
        if (m >= 0x84) {
            at(ObjModifier) = 0;
            stopObject();
        }
        return;
    }
    if (m < 0x0a)
        return;
    // 01:dbb3: the place emptied; a falling floor made
    const int scrn = at(TransScrn), place = at(TransPlace);
    setPlace(scrn, place, 1, at(0x7e0580) == 7 ? 0x1b : 0);
    at(ObjModifier) = 0;
    stopObject();
    at(MobX) = uint8_t(place % 10);
    at(MobRow) = uint8_t(place / 10);
    at(MobY) = console_.rom().byte(kMobStartY + uint32_t(place / 10));
    at(MobScrn) = uint8_t(scrn);
    at(MobVel) = 0;
    at(MobLife) = 0;
    addMob();
}

// 01:d77c: spikes out, held, and back
void Play::animSpikes()
{
    if (at(TransState) & 0x80)
        return;
    int m = at(ObjModifier);
    if (m & 0x80) {
        m = (m - 1) & 0xff;
        at(ObjModifier) = uint8_t((m & 0x7f) ? m : 6);
        return;
    }
    at(ObjModifier) = uint8_t(m + 1);
    if (m == 1)
        sound(0x0c);
    if (m == 5)
        at(ObjModifier) = 0x8f;
    else if (m == 9) {
        at(ObjModifier) = 0;
        stopObject();
    }
}

// 01:d7c0
void Play::anim20()
{
    if (at(TransState) & 0x80)
        return;
    if (at(TransScrn) != at(VisScrn)) {
        stopObject();
        return;
    }
    const int m = at(ObjModifier);
    at(ObjModifier) = uint8_t((m ? m : 6) - 1);
}

// Whether the prince is alive in the current object's row of the room on
// the screen (01:d81c / 01:d8df)
bool Play::kidInObjectRow()
{
    if (at(TransScrn) != at(VisScrn))
        return false;
    if (at(TransPlace) / 10 != at(KidBlockY))
        return false;
    return (at(KidLife) & 0x80) != 0;
}

// 01:d7e0: the teeth (0x0c, 0x0d) close and open
void Play::animTeeth(int object)
{
    if (!(at(TransState) & 0x80)) {
        const int high = at(ObjModifier) & 0x80;
        int n = (at(ObjModifier) & 0x7f) + 1;
        if (n >= 0x10)
            n = 1;
        at(ObjModifier) = uint8_t(high | n);
        if (n == 2)
            sound(object == 0x0c ? 4 : 6);
        else if (n == 6)
            sound(0x25);
        const bool keep = at(TransScrn) == at(VisScrn) && at(TransPlace) / 10 == at(KidBlockY)
                          && ((at(KidLife) & 0x80) || (at(ObjModifier) & 0x80));
        if (!keep && (at(ObjModifier) & 0x7f) >= 6)
            stopObject();
    }
}

// 01:d85f
void Play::anim1e()
{
    if (at(TransState) & 0x80)
        return;
    const int m = at(ObjModifier);
    at(ObjModifier) = uint8_t(m & 0x80);
    if (!(m & 0xc0) && (m & 0x0f) >= 4) {
        at(ObjModifier) = 0;
        stopObject();
        return;
    }
    int n = (m & 0x0f) + 1;
    if (n >= 6)
        n = 0;
    at(ObjModifier) = uint8_t(at(ObjModifier) | n);
    if (n == 2)
        sound(8);
    if (at(TransScrn) == at(VisScrn)) {
        if ((at(ObjModifier) & 0x80) || (at(ObjModifier) & 0x7f))
            return;
    }
    at(ObjModifier) = 0;
    stopObject();
}

// 01:d8b5: a slicer closes and opens, while the prince is in its row
void Play::animSlicer()
{
    if (at(TransState) & 0x80)
        return;
    const int high = at(ObjModifier) & 0x80;
    int n = (at(ObjModifier) & 0x7f) + 1;
    if (n >= 0x18)
        n = 1;
    at(ObjModifier) = uint8_t(high | n);
    if (n == 3)
        sound(0);
    if (at(TransScrn) == at(VisScrn) && at(TransPlace) / 10 == at(KidBlockY)) {
        if ((at(KidLife) & 0x80) || (at(ObjModifier) & 0x80))
            return;
    }
    if ((at(ObjModifier) & 0x7f) >= 0x0d)
        stopObject();
}

// 01:d918: a pressed button's time down
void Play::animButton()
{
    if (at(TransState) & 0x80)
        return;
    const uint32_t link = at(ObjModifier);
    const int t = (at(ButtonTimers + link) & 0x1f) - 1;
    at(ButtonTimers + link) = uint8_t((at(ButtonTimers + link) & 0xe0) | (t & 0x1f));
    if ((t & 0xff) < 2) {
        sound(0x1f);
        stopObject();
    }
}

// 01:d93a: a gate rises, stays and drops (states 0-2 up, 3-8 dropping)
void Play::animGate()
{
    const int x = at(TransState);
    if (x & 0x80)
        return;
    if (x >= 3) {
        gateDrop(9);
        return;
    }
    int m = at(ObjModifier);
    if (m == 0xff) {
        stopObject();
        sound(0x22);
        return;
    }
    m = (m + console_.rom().byte(kGateUp + uint32_t(x))) & 0xff;
    at(ObjModifier) = uint8_t(m);
    if (x != 0) {
        if (m >= 0xbc) {
            if (x >= 2) {
                at(ObjModifier) = 0xff;
                stopObject();
                sound(0x22);
            } else {
                at(ObjModifier) = 0xee;
                at(TransState) = 0;
            }
            return;
        }
        sound(3);
        return;
    }
    if (m == 0) {
        stopObject();
        sound(0x22);
        return;
    }
    if (m < 0xbc)
        gateSound();
}

// 01:d990 / 01:d9f1: a gate or door dropping, faster each step
void Play::gateDrop(int endSound)
{
    int x = at(TransState);
    if (x < 8)
        at(TransState) = uint8_t(++x);
    const int m = at(ObjModifier) - console_.rom().byte(kGateDown + uint32_t(x));
    if (m >= 0) {
        at(ObjModifier) = uint8_t(m);
        return;
    }
    at(ObjModifier) = 0;
    stopObject();
    sound(endSound);
}

// 01:e2c9: the gate's sound every other step, when it is seen
void Play::gateSound()
{
    if (!(at(ObjModifier) & 1))
        return;
    const int scrn = at(TransScrn), place = at(TransPlace);
    const bool edge = place == 9 || place == 0x13 || place == 0x1d;
    if (at(0x7e0579) == 2 && scrn == 0x0a) {
        sound(0x21);
        return;
    }
    if (scrn == at(0x7e0566)) {
        if (edge)
            sound(0x21);
        return;
    }
    if (scrn == at(VisScrn) && !edge)
        sound(0x21);
}

// 01:d9b5: the exit door opens (states 0-2), or drops (3-8)
void Play::animExit()
{
    const int x = at(TransState);
    if (x & 0x80)
        return;
    if (x >= 3) {
        gateDrop(9);
        return;
    }
    sound(0x0d);
    const int m = (at(ObjModifier) + 4) & 0xff;
    at(ObjModifier) = uint8_t(m);
    if (m < 0xe0)
        return;
    stopObject();
    sound(0x22);
    if (!at(ExitOpen))
        music(console_.rom().song(0x1b), 1);   // 01:d9e0: the exit's tune, the first time
    at(ExitOpen) = 1;
}

// 01:da16: the sword shines now and then
void Play::animSword()
{
    if (at(TransScrn) != at(VisScrn)) {
        stopObject();
        return;
    }
    const int m = (at(ObjModifier) - 1) & 0xff;
    at(ObjModifier) = uint8_t(m);
    if (m == 0) {
        const int r = random();
        at(ObjModifier) = uint8_t((r & 0x3f) + 0x28 + (randomCarry_ ? 1 : 0));
    }
}

// 01:da31: a potion bubbles
void Play::animPotion()
{
    if (at(TransState) & 0x80)
        return;
    if (at(TransScrn) != at(VisScrn)) {
        stopObject();
        return;
    }
    int n = (at(ObjModifier) & 0x1f) + 1;
    if (n >= 9)
        n = 1;
    at(ObjModifier) = uint8_t((at(ObjModifier) & 0xe0) | n);
}

// 01:da58
void Play::anim1b()
{
    if (objectSeen()) {
        int m = at(ObjModifier);
        if (!(m & 0x80)) {
            ++m;
            if (m >= 7)
                m = 7;
        }
        at(ObjModifier) = uint8_t(m);
        return;
    }
    at(ObjModifier) = 0;
    stopObject();
}

// 01:da9b
void Play::anim19()
{
    if (!objectSeen()) {
        at(ObjModifier) = 0;
        stopObject();
        return;
    }
    const int n = (at(ObjModifier) + 1) & 0x1f;
    at(ObjModifier) = uint8_t(n);
    if (n < 0x0a && (n & 1))
        sound(0x19);
}

// 01:dadf
void Play::anim2a()
{
    if (!objectSeen()) {
        at(ObjModifier) = 0;
        stopObject();
        return;
    }
    sound(0x2b);
    const int n = at(ObjModifier) + 1;
    at(ObjModifier) = uint8_t(n >= 7 ? 0 : n);
}

// 01:d3c3: the button at (scrn, place) pressed: it goes down for a while
// and moves the objects linked to it (`jam`: held down for good, 01:d408)
void Play::pushButton(int scrn, int place, bool jam)
{
    int object = objectAt(scrn, place);
    at(ButtonObject) = uint8_t(object);
    if (jam) {
        setPlace(scrn, place, 0, 0xfe);
        setPlace(scrn, place, 1, 0);
        if (object == 4)
            at(ButtonObject) = 0x17;
    }
    const int link = modifierAt(scrn, place);
    at(LinkIndex) = uint8_t(link);
    const int timer = at(ButtonTimers + uint32_t(link)) & 0x1f;
    if (timer == 0x1f)
        return;
    at(ButtonTimers + uint32_t(link)) = uint8_t((at(ButtonTimers + uint32_t(link)) & 0xe0) | 5);
    if (timer < 2) {
        startObject(scrn, place, 1);
        at(0x7e0520) = 1;
        sound(7);
        roomChanged_ = true;
    }
    // 01:d2d4: each linked object
    for (;;) {
        const uint32_t x = at(LinkIndex);
        const int entry = at(Links + x);
        if (entry == 0xff)
            return;
        const int linkedPlace = entry & 0x1f;
        const int linkedScrn = (((entry & 0x60) >> 2) | (at(ButtonTimers + x) & 0xe0)) >> 3;
        at(TransPlace) = uint8_t(linkedPlace);
        at(TransScrn) = uint8_t(linkedScrn);
        triggerObject(linkedScrn, linkedPlace);
        if (!(at(TransState) & 0x80))
            addTrans();
        at(LinkIndex) = uint8_t(x + 1);
        if (entry & 0x80)
            return;
    }
}

// 01:d30a: a linked object set moving by its button
void Play::triggerObject(int scrn, int place)
{
    const int object = objectAt(scrn, place);
    const int m = modifierAt(scrn, place);
    if (object == 0x07) {   // 01:d313: the exit door
        if (m == 0) {
            if (at(0x7e0579) == 4) {   // 01:d324: level 5's other door drops
                const int savedScrn = at(TransScrn), savedPlace = at(TransPlace), savedState = at(TransState);
                startObject(0x10, 9, 3);
                at(TransState) = uint8_t(savedState);
                at(TransPlace) = uint8_t(savedPlace);
                at(TransScrn) = uint8_t(savedScrn);
            }
            at(TransState) = 1;
        } else
            at(TransState) = 0xff;
        return;
    }
    if (object != 0x06)
        return;   // (its state as it was)
    // 01:d369: a gate
    const int button = at(ButtonObject);
    if (button == 4) {   // up, for a while
        int state = 1;
        if ((at(0x7e0579) == 0x0c && at(VisScrn) == 0x10 && at(ExitOpen)) || at(0x7e0579) == 0x0e)
            state = 2;
        at(TransState) = uint8_t(state);
        if (m == 0xff) {
            stopObject();
            return;
        }
        if (m >= 0xbc) {
            setPlace(scrn, place, 2, 0xee);
            stopObject();
        }
        return;
    }
    if (button == 0x17) {   // up for good
        at(TransState) = 2;
        if (m >= 0xbc) {
            setPlace(scrn, place, 2, 0xff);
            stopObject();
        }
        return;
    }
    // down
    if (m == 0)
        stopObject();
    else
        at(TransState) = 3;
}

// 01:eeb2: the gate the prince comes in by drops behind him
void Play::closeStartGate()
{
    const int scrn = at(0x7e0472);
    for (int place = 0x1d; place >= 0; --place) {
        const int object = objectAt(scrn, place);
        if (object == 0x24 || (object == 6 && at(0x7e0579) == 0)) {
            setPlace(scrn, place, 2, 0xe0);
            startObject(scrn, place, 3);
            return;
        }
    }
}

// 01:e1d7: the slicers and teeth in the prince's row set going
void Play::startRowObjects()
{
    at(0x7e0586) = 0x0f;
    const int kidScrn = at(CharScrn), row = at(CharBlockY);
    if (row < 3) {
        for (int k = 0; k < 10; ++k) {
            const int place = row * 10 + k;
            const int object = objectAt(kidScrn, place);
            if (object != 0x0c && object != 0x0d && object != 0x10)
                continue;
            const int m = modifierAt(kidScrn, place);
            if ((m & 0x7f) != 0 && (m & 0x7f) < 6)
                continue;
            // 01:d29b
            const int value = (m & 0x80) | at(0x7e0586);
            if (m == 0 || m >= 6) {
                setPlace(kidScrn, place, 2, value);
                startObject(at(VisScrn), place, 1);
            }
            int next = at(0x7e0586) - 3;
            if (next < 6)
                next += 10;
            at(0x7e0586) = uint8_t(next);
        }
    }
}

// 01:e22c: the objects of the room on the screen that shine or bubble set
// going
void Play::startRoomObjects()
{
    const int scrn = at(VisScrn);
    for (int place = 0x1d; place >= 0; --place) {
        const int object = objectAt(scrn, place);
        if (object == 0x12 || object == 0x13 || object == 0x14 || object == 0x15 || object == 0x16
            || object == 0x1a || object == 0x1c) {
            setPlace(scrn, place, 2, (random() & 7) | modifierAt(scrn, place));
            startObject(scrn, place, 1);
        } else if (object == 0x0a || object == 0x19) {
            setPlace(scrn, place, 2, random() & 0x1f);
            startObject(scrn, place, 1);
        } else if (object == 0x20) {
            startObject(scrn, place, 1);
        } else if (object == 0x2a || object == 0x2b) {
            setPlace(scrn, place, 2, 0);
            startObject(scrn, place, 1);
        }
    }
    const int left = rdLink(scrn, 0);
    if (left < 0x18)
        for (int place : {9, 0x13, 0x1d}) {
            const int object = objectAt(left, place);
            if (object == 0x2a || object == 0x2b) {
                setPlace(left, place, 2, 0);
                startObject(left, place, 1);
            }
        }
}

// 01:ad4c checkpress: a button or a loose floor under the prince's feet
// (or above his hands, hanging)
void Play::checkPress()
{
    const int posn = at(CharPosn);
    Block b;
    bool hanging = (posn >= 0x57 && posn < 0x64) || (posn >= 0x87 && posn < 0x8d);
    if (hanging) {
        b = getAbove();
    } else {
        const int action = at(CharAction);
        if (!(action == 7 || action == 5 || action < 2))
            return;
        if (posn == 0x4f) {
            b = getAbove();
            if (b.object == 2)
                shakeFloor();
            return;
        }
        if (!(at(Fcheck) & 0x40))
            return;
        b = getUnderFt();
    }
    if (b.object == 4 || b.object == 5) {
        const int scrn = at(0x7e04cf), place = at(0x7e04ce) * 10 + int8_t(at(0x7e04cd));
        pushButton(scrn, place, !(at(CharLife) & 0x80));
        return;
    }
    if (b.object == 2) {
        at(0x7e0520) = 1;
        shakeFloor();
    }
}

// 01:dd26: the loose floor just read (04cd-04cf) starts shaking
void Play::shakeFloor(int value)
{
    const int scrn = at(0x7e04cf), place = at(0x7e04ce) * 10 + int8_t(at(0x7e04cd));
    at(ObjModifier) = uint8_t(value);   // $058c (01:dd28)
    const int m = modifierAt(scrn, place);
    if ((m & 0x80) || m == 0) {
        setPlace(scrn, place, 2, value);
        startObject(scrn, place, 0);
    }
}

// 01:b6ec checkspikes: the spikes under the prince come out
void Play::checkSpikes()
{
    // 01:b743: the 0x1e objects he is over
    int last = blockOfX(at(0x7e04f3)) & 0xff;
    if (last & 0x80)
        return;
    for (int x = (blockOfX(at(0x7e04f2)) - 1) & 0xff;; x = (x + 1) & 0xff) {
        Block b = rdBlock(at(CharScrn), int8_t(x), at(CharBlockY));
        if (b.object == 0x1e) {
            const int scrn = at(0x7e04cf), place = at(0x7e04ce) * 10 + int8_t(at(0x7e04cd));
            const int m = b.modifier | 0x40;
            setPlace(scrn, place, 2, m);
            if ((m & 0x0f) == 0)
                startObject(scrn, place, 1);
        }
        if (x == last)
            break;
    }
    // 01:b6ef: the spikes, down through empty places
    last = blockOfX(at(0x7e04f3)) & 0xff;
    if (last & 0x80)
        return;
    for (int x = blockOfX(at(0x7e04f2)) & 0xff;; x = (x + 1) & 0xff) {
        int row = at(CharBlockY);
        for (;;) {
            Block b = rdBlock(at(CharScrn), int8_t(x), row);
            if (b.object == 0x0e) {
                // 01:d264
                const int scrn = at(0x7e04cf), place = at(0x7e04ce) * 10 + int8_t(at(0x7e04cd));
                const int m = b.modifier;
                if (m == 0) {
                    startObject(scrn, place, 1);
                    sound(0x22);
                } else if ((m & 0x80) && m != 0xff)
                    setPlace(scrn, place, 2, 0x8f);
                break;
            }
            if (!cmpSpace(b))
                break;
            if (at(0x7e04cf) >= 0x18 || at(0x7e04cf) != at(CharScrn))
                break;
            ++row;
        }
        if (x == last)
            break;
    }
}

// 01:d48c: the current falling floor (slot 0) added to the list
void Play::addMob()
{
    const int x = at(MobCount);
    if (x == 0x0f)
        return;
    at(MobCount) = uint8_t(x + 1);
    for (uint32_t field : {MobX, MobY, MobScrn, MobVel, MobLife, MobRow})
        at(field + uint32_t(x + 1)) = at(field);
}

void Play::loadMob(int x)
{
    for (uint32_t field : {MobX, MobY, MobScrn, MobVel, MobLife, MobRow})
        at(field) = at(field + uint32_t(x));
}

void Play::saveMob(int x)
{
    for (uint32_t field : {MobX, MobY, MobScrn, MobVel, MobLife, MobRow})
        at(field + uint32_t(x)) = at(field);
}

// 00:c052: where falling floor `x` is: its row's first place (00, 0a, 14;
// 34 above the room) plus its column; 0x40 while it falls, 0x80 when its
// top still shows in the place above
static int mobCode(Console& console, int x)
{
    auto at = [&](uint32_t a) { return int(*console.ram(a)); };
    const int y = at(MobY + uint32_t(x));
    int code;
    if (y >= 0x88)
        code = 0x14;
    else if (y >= 0x48)
        code = 0x0a;
    else if (y >= 0x08)
        code = 0;
    else
        code = 0x34;
    code += at(MobX + uint32_t(x));
    if (at(MobLife + uint32_t(x)) == 0) {
        code |= 0x40;
        if (((y - 8) & 0x3f) < 0x0f)
            code |= 0x80;
    }
    return code & 0xff;
}

void Play::drawMobs()
{
    constexpr uint32_t kRedraw = 0x7e065b;   // frames each place is still drawn again
    constexpr uint32_t kPlaceWindow = 0x0088db;
    uint8_t touched[0x1e + 0x16] = {};       // $0679 (the ROM writes up to place + 21)
    auto window = [&](int place) { return int(console_.rom().byte(kPlaceWindow + uint32_t(place & 0x1f))); };
    for (int x = at(MobCount); x > 0 && x < 0x10; --x) {
        const int code = mobCode(console_, x);
        at(0x7e0757 + uint32_t(x)) = uint8_t(code);
        // 00:bfa3: its window place, by its room
        const int scrn = at(MobScrn + uint32_t(x));
        int w = 0xff;
        if (scrn == at(VisScrn))
            w = (code & 0x20) ? window(code) - 0x30 : window(code);
        else if (scrn == at(0x7e0568)) {
            if (at(MobRow + uint32_t(x)) == 2)
                w = window(code) - 0x30;
        } else if (scrn == at(0x7e0566)) {
            if (at(MobX + uint32_t(x)) == 9 && (code & 0x40))
                w = window(code) - 0x0a;
        } else if (scrn == at(0x7e0569)) {
            if (at(MobRow + uint32_t(x)) == 0 && (code & 0x80))
                w = window(code) + 0x30;
        }
        // (the room below on the left, 00:c02a, reads the wrong tables: left out)
        w &= 0xff;
        at(0x7e0767 + uint32_t(x)) = uint8_t(w);
        // 00:be28: the places it touches
        if (w >= 0x50)
            continue;
        const int y = code & 0x1f;
        const bool notLast = (w & 0x0f) != 0x0c && (code & 0x40);
        if (scrn == at(VisScrn)) {
            touched[y] = 1;
            if (notLast)
                touched[y + 1] = 1;
            if ((code & 0x80) && y >= 10) {
                touched[y - 10] = 1;
                if (notLast)
                    touched[y - 9] = 1;
            }
        } else if (scrn == at(0x7e0569)) {
            if (code & 0x80) {
                touched[y + 20] = 1;
                if (notLast)
                    touched[y + 21] = 1;
            }
        } else if (scrn == at(0x7e0566)) {
            if (at(MobX + uint32_t(x)) == 9 && (code & 0x40)) {
                touched[y - 9] = 1;
                if ((code & 0x80) && y >= 10)
                    touched[y - 19] = 1;
            }
        }
    }
    for (int k = 0; k < 0x1e; ++k)
        if (touched[k])
            at(kRedraw + uint32_t(k)) = 2;
    for (int k = 0x1d; k >= 0; --k)
        if (at(kRedraw + uint32_t(k))) {
            --at(kRedraw + uint32_t(k));
            redrawPlace(console_, k);
        }
}

// 01:d538: each falling floor one step; those done, out
void Play::animMobs()
{
    int x = at(MobCount);
    if (x == 0)
        return;
    for (; x > 0; --x) {
        at(TransCurrent) = uint8_t(x);
        loadMob(x);
        mobFall();
        mobHitsKid();
        x = at(TransCurrent);
        saveMob(x);
    }
    int y = 0;
    const int count = at(MobCount);
    for (int k = 1; k <= count; ++k) {
        if (at(MobVel + uint32_t(k)) == 0xff)
            continue;
        ++y;
        for (uint32_t field : {MobX, MobY, MobScrn, MobVel, MobLife, MobRow})
            at(field + uint32_t(y)) = at(field + uint32_t(k));
    }
    at(MobCount) = uint8_t(y);
}

// 01:d58b: a falling floor falls, lands and breaks
void Play::mobFall()
{
    if (at(MobLife) == 0) {
        int v = at(MobVel);
        if (!(v & 0x80)) {
            if (v < 0x1d) {
                v += 3;
                at(MobVel) = uint8_t(v);
            }
            at(MobY) = uint8_t(at(MobY) + v);
            if (at(MobScrn) >= 0x18) {
                if (at(MobY) >= 0xd1)
                    at(MobVel) = 0xfe;
            } else if (at(MobY) >= console_.rom().byte(kMobFloorY + at(MobRow))) {
                Block b = rdBlock(at(MobScrn), int8_t(at(MobX)), at(MobRow));
                at(0x7e07fe) = uint8_t(b.kind);
                bool land = b.kind != 0;
                if (!land && b.object != 0 && b.object != 0x1b) {
                    if (b.object == 2)
                        mobKnocksFloor();
                    else
                        land = true;
                }
                if (land) {
                    sound(0x20);
                    at(0x7e04cf) = at(MobScrn);
                    at(0x7e04ce) = at(MobRow);
                    shakeRow(at(MobScrn), at(MobRow), at(MobX));
                    at(MobY) = console_.rom().byte(kMobFloorY + at(MobRow));
                    at(MobVel) = 0xfe;
                    mobLands();
                } else
                    mobNextRow();
            }
        }
    }
    if (at(MobVel) & 0x80)
        at(MobVel) = uint8_t(at(MobVel) + 1);
}

// 01:dbc6: a falling floor into the row below
void Play::mobNextRow()
{
    at(MobRow) = uint8_t(at(MobRow) + 1);
    if (at(MobRow) < 3)
        return;
    if (at(MobY) < 0xc8) {
        at(MobRow) = uint8_t(at(MobRow) - 1);
        return;
    }
    at(MobY) = uint8_t(at(MobY) - 0xc0);
    at(MobRow) = 0;
    at(MobScrn) = uint8_t(rdLink(at(MobScrn), 3));
}

// 01:d628: a falling floor hits a loose floor: that one falls too
void Play::mobKnocksFloor()
{
    const int scrn = at(0x7e04cf), place = at(0x7e04ce) * 10 + int8_t(at(0x7e04cd));
    setPlace(scrn, place, 1, at(0x7e0580) == 7 ? 0x1b : 0);
    setPlace(scrn, place, 2, 0);
    at(MobVel) = uint8_t(at(MobVel) >> 1);
    saveMob(at(TransCurrent));
    at(MobY) = uint8_t(at(MobY) + 6);
    mobNextRow();
    addMob();
    loadMob(at(TransCurrent));
}

// 01:db2a: the loose floors in a row shake when a floor lands on it
void Play::shakeRow(int scrn, int row, int column)
{
    for (int step : {1, -1})
        for (int x = column;; x += step) {
            if (((x + 1) & 0xff) >= 0x0b)
                break;
            Block b = rdBlock(scrn, int8_t(x), row);
            if (b.kind != 1) {
                if (b.object != 2)
                    break;
                // 01:db98
                const int s = at(0x7e04cf), place = at(0x7e04ce) * 10 + int8_t(at(0x7e04cd));
                if (modifierAt(s, place) == 0) {
                    setPlace(s, place, 2, 0x80);
                    startObject(s, place, 1);
                }
            }
        }
}

// 01:dbf0: where a falling floor lands, rubble (pressing a button there)
void Play::mobLands()
{
    Block b = rdBlock(at(MobScrn), int8_t(at(MobX)), at(MobRow));
    if (b.kind != 1)
        return;
    const int scrn = at(0x7e04cf), place = at(0x7e04ce) * 10 + int8_t(at(0x7e04cd));
    if (b.object == 4) {
        setPlace(scrn, place, 1, 0x17);
        setPlace(scrn, place, 0, 0xfe);
        pushButton(scrn, place, false);
    } else if (b.object == 5) {
        pushButton(scrn, place, false);
        setPlace(scrn, place, 1, 0x17);
        setPlace(scrn, place, 0, 0xfe);
    } else
        setPlace(scrn, place, 1, 0x17);
}

// 01:dc36: a falling floor on the prince's head
void Play::mobHitsKid()
{
    loadKid();
    // 01:dc45
    if (at(MobScrn) != at(CharScrn) || at(MobX) != at(CharBlockX))
        return;
    if (at(MobY) < at(CharY)) {
        if (((at(CharY) - 0x1e) & 0xff) >= at(MobY))
            return;
    } else {
        if (at(MobRow) != at(CharBlockY))
            return;
        if (at(CharPosn) != 0xb1 && at(CharID) < 0x64)
            return;
    }
    // 01:dc82
    const int posn = at(CharPosn);
    if (posn >= 5 && posn < 0x0f)
        return;
    const int action = at(CharAction);
    if (action >= 2 && action != 7)
        return;
    at(CharY) = console_.rom().byte(kRowTop + uint32_t(at(CharBlockY) + 1));
    if (at(CharID) < 0x64 && decStrength(1) != 0) {
        jumpSeq(posn == 0x6d ? 0x9f : 0x34);
    } else {
        if (posn == 0xb1)
            at(CharX) = uint8_t(addCharX(-7));
        at(CharID) = 0;
        jumpSeq(hardland);
    }
    saveKid();
}

// 01:cf74 DecStr: n of the character's strength lost (0: none left)
int Play::decStrength(int n)
{
    if (at(CharID) == 0) {
        if (n < at(0x7e0508)) {
            at(0x7e0509) = uint8_t(-n);
            return 1;
        }
        at(0x7e0509) = uint8_t(-at(0x7e0508));
        return 0;
    }
    if (n < at(0x7e050b)) {
        at(0x7e050c) = uint8_t(-n);
        return 1;
    }
    at(0x7e050c) = uint8_t(-at(0x7e050b));
    return 0;
}

} // namespace pop1snes
