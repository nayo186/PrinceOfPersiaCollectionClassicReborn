// The traps that kill the character standing in them, as the ROM checks
// them each turn after his moves (Apple II: checkimpale, checkslice,
// shakeloose): spikes, the slicers and jaws, the crushers, and the floor
// shaken by a landing.

#include "core/pop1snes/play.h"

#include <algorithm>

#include "core/pop1snes/playRam.h"

namespace pop1snes {

using namespace playRam;

namespace {
constexpr uint32_t kRowTop = 0x01ecfe;       // 01:ecfe: the y of the floor, by row (+1: the row's own)
constexpr uint32_t kTrapReach = 0x01a079;    // 01:a079: how far object 0x1e reaches, by its state
}

// 01:b607: a column's left x
int Play::columnX(int column)
{
    return console_.rom().byte(kBlockLeft + uint32_t(column & 0xff));
}

// The place rdBlock found last ($04cf, $04ce * 10 + $04cd)
int Play::foundPlace()
{
    return at(0x7e04ce) * 10 + int8_t(at(0x7e04cd));
}

// 01:d42f: the spikes' state: 0 in, 1 jammed or going in, 2 out
int Play::spikeState(int modifier)
{
    if (modifier & 0x80)
        return modifier == 0xff ? 0 : 1;
    if (modifier == 0 || modifier >= 5)
        return 0;
    return 2;
}

// 01:9f4e checkimpale: the spikes he lands or runs on, the trap 0x20 he
// steps in, the trap 0x1e beside him
void Play::checkImpale()
{
    Block b = rdBlock(at(CharScrn), at(CharBlockX), at(CharBlockY));
    if (b.object == 0x0e) {
        const int posn = at(CharPosn);
        if (posn < 7)
            return;
        if (posn < 0x0f) {
            if (spikeState(b.modifier) < 2)
                return;
        } else if (posn == 0x2b || posn == 0x1a) {
            if (spikeState(b.modifier) == 0)
                return;
        } else {
            return;
        }
        impale();
        return;
    }
    if (b.object == 0x20) {
        const int action = at(CharAction);
        if (action == 3 || action == 4 || action == 7)
            return;
        trap20();
        return;
    }
    if (b.object != 0x1e) {
        const int x = (at(CharFace) & 0x80) ? at(CharBlockX) - 1 : at(CharBlockX) + 1;
        b = rdBlock(at(CharScrn), int8_t(x), at(CharBlockY));
        if (b.object != 0x1e)
            return;
    }
    // 01:a00c: caught by the trap beside him
    const int posn = at(CharPosn);
    if (at(CharID) != 0 || (posn >= 0x64 && posn < 0x73) || !(at(CharLife) & 0x80))
        return;
    const int left = columnX(at(0x7e04cd));
    const int reach = console_.rom().byte(kTrapReach + uint32_t(std::min(b.modifier & 0x0f, 4)));
    if (left >= at(CharX) || ((left + reach) & 0xff) < at(CharX) || posn == 0xb2)
        return;
    at(CharXVel) = (at(CharFace) & 0x80) ? 0xf9 : 0x07;
    at(CharYVel) = 0;
    at(CharY) = uint8_t(console_.rom().byte(kRowTop + 1 + uint32_t(at(CharBlockY))) - 4);
    decStrength(1);
    sound(0x13);
    jumpSeq(0x85);
    animChar();
}

// 01:9f98: held by the trap 0x20 (the prince only)
void Play::trap20()
{
    if (at(CharID) != 0)
        return;
    rdBlock(at(CharScrn), at(CharBlockX), at(CharBlockY));
    setPlace(at(0x7e04cf), foundPlace(), 2, 0x2f);
    at(CharY) = console_.rom().byte(kRowTop + uint32_t(at(CharBlockY) + 1));
    at(CharX) = uint8_t(columnX(at(0x7e04cd)) + 0x0a);
    at(CharX) = uint8_t(addCharX(8));
    at(CharYVel) = 0;
    decStrength(0x64);
    at(0x7e04c4) = 0x7f;
    at(0x7e04c3) = 0x0a;
    sound(0x0b);
    jumpSeq(0x86);
    animChar();
}

// 01:b69b: on the spikes
void Play::impale()
{
    // 01:d425: the spikes jammed, kept moving (01:d276)
    const int scrn = at(0x7e04cf), place = foundPlace();
    setPlace(scrn, place, 2, 0xff);
    startObject(scrn, place, 0xff);
    sound(0x22);
    at(CharY) = console_.rom().byte(kRowTop + uint32_t(at(CharBlockY) + 1));
    at(CharX) = uint8_t(roomShiftX(columnX(at(0x7e04cd))) + 0x0a);
    at(CharX) = uint8_t(addCharX(8));
    at(CharYVel) = 0;
    sound(0x23);
    decStrength(0x64);
    jumpSeq(0x33);
    animChar();
}

// 01:9d70 checkslice: the places he collides with this turn: jaws shut,
// a crusher down, a trap 0x19 closing
void Play::checkSlice()
{
    at(0x7e04ce) = at(CharBlockY);
    for (int x = 9; x >= 0; --x) {
        at(0x7e04cd) = uint8_t(x);
        if (at(0x7e05a5 + uint32_t(x)) != 0xff)
            continue;
        at(0x7e04cf) = at(0x7e05e5 + uint32_t(x));
        const Block b = rdBlock1();
        if (b.object == 0x0c || b.object == 0x0d) {
            if ((b.modifier & 0x7f) == 2) {
                sliced(b.modifier);
                return;
            }
        } else if (b.object == 0x10) {
            if ((b.modifier & 0x7f) == 3) {
                crushed(b.modifier);
                return;
            }
        } else if (b.object == 0x19) {
            if (((b.modifier - 1) & 0xff) < 8) {
                caught19();
                return;
            }
        }
    }
}

// 01:9dc1: cut by the jaws
void Play::sliced(int modifier)
{
    setPlace(at(0x7e04cf), foundPlace(), 2, modifier | 0x80);
    if (at(CharPosn) == 0xb2)
        return;
    at(CharX) = uint8_t(columnX(at(0x7e04cd)) + 7);
    at(CharX) = uint8_t(addCharX(8));
    at(CharY) = console_.rom().byte(kRowTop + uint32_t(at(CharBlockY) + 1));
    decStrength(0x64);
    sound(0x13);
    jumpSeq(0x36);
    animChar();
}

// 01:9e00: crushed
void Play::crushed(int modifier)
{
    setPlace(at(0x7e04cf), foundPlace(), 2, modifier | 0x80);
    at(CharX) = uint8_t(columnX(at(0x7e04cd)) + 0x0e);
    at(CharX) = uint8_t(addCharX(0x0d));
    at(CharY) = console_.rom().byte(kRowTop + uint32_t(at(CharBlockY) + 1));
    if (at(CharID) != 4)
        decStrength(0x64);
    if (at(CharLife) & 0x80)
        sound(0x13);
    jumpSeq(at(CharID) == 0 ? 0x76 : 0x77);
    animChar();
}

// 01:9e4d: caught by the trap 0x19 (held: CharID 0x64, 01:f0da)
void Play::caught19()
{
    if (at(CharID) == 0x64)
        return;
    at(CharX) = uint8_t(columnX(at(0x7e04cd)) + 7);
    at(CharX) = uint8_t(addCharX(0x11));
    at(CharY) = console_.rom().byte(kRowTop + 1 + uint32_t(at(CharBlockY)));
    decStrength(0x64);
    sound(0x13);
    at(CharID) = 0x64;
    jumpSeq(0x88);
    animChar();
}

// 01:f0da: held by the trap 0x19
void Play::heldBy19()
{
    if (at(CharID) != 0x64)
        return;
    const int posn = at(CharPosn);
    if (posn == 8) {
        at(CharID) = 0;
        if (decStrength(1) == 0)
            jumpSeq(0x99);
        at(CharID) = 0x64;
    } else if (posn == 0x5f) {
        animChar();
        at(CharID) = 0;
        at(0x7e0465) = 0;
        at(CharY) = console_.rom().byte(0x01ed01);
        at(0x7e0574) = 0;   // 01:d20a
    } else if (posn == 0x60) {
        at(CharID) = 0;
        decStrength(0x64);
        at(CharID) = 0x64;
    }
}

// 01:f7fd shakeloose: a landing ($0507, from the sequences) shakes the
// loose floors of his row, or of the row above
void Play::shakeLoose()
{
    const int v = at(0x7e0507);
    at(0x7e0507) = 0;
    if (v & 0x80)
        shakeRow(at(VisScrn), at(CharBlockY), v & 0x7f);
    else if (v != 0)
        shakeRow(at(VisScrn), at(CharBlockY) - 1, (v - 0x10) & 0xff);
}

} // namespace pop1snes
