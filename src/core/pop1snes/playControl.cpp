// The prince's controls as the ROM reads them each turn: the pad turned into
// the Apple II original's joystick and button (01:bb3a, 01:ba47), the fresh
// presses (01:e890) and GENCTRL (01:a101) with the moves it starts.

#include "core/pop1snes/play.h"
#include "core/pop1snes/playRam.h"

namespace pop1snes {

namespace {
using namespace playRam;
constexpr uint32_t kPadMasks = 0x00a9f9;      // 00:a9b7: A, B, X, Y, L and R in the pad's word
constexpr uint32_t ButtonActions = 0x7e0e1d;  // each button's actions (set by 00:aa0a)
constexpr uint32_t Pad = 0x7e027e;            // the pad held (2 bytes), and pressed this frame
constexpr uint32_t PadPressed = 0x7e0280;
constexpr uint32_t StickX = 0x7e0570, StickY = 0x7e0571;
constexpr uint32_t PadActions = 0x7e0553, PadActionsNew = 0x7e0554;
constexpr uint32_t ClrSaved = 0x7e0536;       // the kid's fresh presses between turns
constexpr uint32_t Stun = 0x7e0522;
constexpr uint32_t StepAlways = 0x7e0e23;     // an option: a careful step while held
// The sequences GENCTRL starts (01:ae42's numbers, the Apple II's names)
constexpr int startrun = 0x01, standjump = 0x03, runjump = 0x04, turn = 0x05, runturn = 0x06;
constexpr int jumphangMed = 0x08, climbup = 0x0a, hangdrop = 0x0b, runstop = 0x0d, jumpup = 0x0e;
constexpr int jumpbackhang = 0x10, hangfall = 0x17, jumphangLong = 0x18, hangstraight = 0x19;
constexpr int rdiveroll = 0x1a, highjump = 0x1c, step1 = 0x1d, turnrun = 0x2b, testfoot = 0x2c;
constexpr int stoop = 0x32, climbdown = 0x44, climbfail = 0x49;
constexpr int kStep11 = 0x0b;
} // namespace

void Play::setPad(uint16_t buttons)
{
    const uint16_t old = uint16_t(at(Pad) | at(Pad + 1) << 8);
    const uint16_t pressed = uint16_t(buttons & ~old);
    at(Pad) = uint8_t(buttons);
    at(Pad + 1) = uint8_t(buttons >> 8);
    at(PadPressed) = uint8_t(pressed);
    at(PadPressed + 1) = uint8_t(pressed >> 8);
    menuKeys_ = uint8_t(menuKeys_ | (pressed >> 8));
    sceneKeys_ = uint16_t(sceneKeys_ | pressed);
    // 01:f3fe: a button in the demo's level ends it at once ($0579 fc)
    if (pressed && at(0x7e0579) == 0x15 && at(0x7e0456) != 0xff && !over_) {
        at(0x7e0579) = 0xfc;
        console_.stopFade();
        console_.setBrightness(0x80);
        console_.sound.stopSongs();
        over_ = true;
    }
}

void Play::readPad()
{
    if (at(0x7e0574)) {   // a short song plays (01:d204): no controls
        at(StickX) = at(StickY) = at(PadActions) = at(PadActionsNew) = 0;
        return;
    }
    // 01:bbae: the directions
    auto axis = [](int bits) { bits &= 3; return bits == 1 ? 1 : bits == 2 ? 0xff : 0; };
    at(StickX) = uint8_t(axis(at(Pad + 1)));
    at(StickY) = uint8_t(axis(at(Pad + 1) >> 2));
    // 01:bc10: the actions of the buttons held and pressed
    const int held = at(Pad) | at(Pad + 1) << 8;
    const int pressed = at(PadPressed) | at(PadPressed + 1) << 8;
    int actions = 0, fresh = 0;
    for (uint32_t k = 0; k < 6; ++k) {
        const int mask = console_.rom().word(kPadMasks + k * 2);
        if (held & mask)
            actions |= at(ButtonActions + k);
        if (pressed & mask)
            fresh |= at(ButtonActions + k);
    }
    at(PadActions) = uint8_t(actions);
    at(PadActionsNew) = uint8_t(fresh);
}

// 01:e3e3: the demo's moves: pairs of (directions and button, turns),
// from the level's list (01:e473) or, out of the intro, 01:e49b's; 0xff
// ends the game ($0579 fe)
void Play::demoControl()
{
    if (at(0x7e0579) & 0x80)
        return;
    if (at(0x7e0a76)) {
        --at(0x7e0a76);
    } else {
        const uint32_t list = at(0x7e0456) == 0xff
                                  ? console_.rom().word(0x01e473 + uint32_t(at(0x7e0579)) * 2)
                                  : 0xe49b;
        const int step = at(0x7e0a77) | at(0x7e0a78) << 8;
        const uint32_t from = 0x010000 | ((list + uint32_t(step)) & 0xffff);
        at(0x7e0a75) = console_.rom().byte(from);
        at(0x7e0a76) = console_.rom().byte(from + 1);
        const int next = step + 2;
        at(0x7e0a77) = uint8_t(next);
        at(0x7e0a78) = uint8_t(next >> 8);
    }
    at(JSTKX) = at(JSTKY) = at(btn) = 0;
    const int moves = at(0x7e0a75);
    if (moves == 0xff) {
        at(0x7e0579) = 0xfe;
        return;
    }
    if (moves & 0x01) at(JSTKX) = 1;
    if (moves & 0x02) at(JSTKX) = 0xff;
    if (moves & 0x04) at(JSTKY) = 1;
    if (moves & 0x08) at(JSTKY) = 0xff;
    if (moves & 0x10) at(btn) = 1;
    if (moves & 0x20) at(btn) = 0xff;
}

void Play::joystick()
{
    at(JSTKX) = at(StickX);
    at(JSTKY) = at(StickY);
    at(btn) = 0;
    const int actions = at(PadActions);
    // 01:bb11: what the buttons mean now
    int mode = 0;
    const int action = at(CharAction), posn = at(CharPosn);
    if (at(CharSword) == 2)
        mode = 1;
    else if (action >= 2 && action < 7)
        mode = 2;
    else if (posn < 4 || posn == 0x0f)
        mode = 3;
    switch (mode) {
    case 0:
        if (actions & 0x10)
            at(btn) = 0xff;
        if ((actions & 0x20) && at(JSTKX) && !at(JSTKY))
            at(JSTKY) = 0xff;
        if ((actions & 0x04) && !at(JSTKY))
            at(JSTKY) = 1;
        break;
    case 1:
        if (actions & 0x01)
            at(btn) = 0xff;
        if ((actions & 0x02) && !at(JSTKY))
            at(JSTKY) = 0xff;
        break;
    case 2:
        if (actions & 0x50)
            at(btn) = 0xff;
        break;
    default:
        if (actions & 0x10)
            at(btn) = 0xff;
        if ((actions & 0x20) && (at(JSTKY) == 0 || (at(JSTKY) & 0x80))) {
            at(JSTKX) = (at(CharFace) & 0x80) ? 0xff : 1;   // a jump the way he faces
            at(JSTKY) = 0xff;
        }
        if ((actions & 0x04) && !at(JSTKY))
            at(JSTKY) = 1;
        break;
    }
}

void Play::updatePresses()
{
    // -1: pressed and not used yet; 1: used, still held; 0: let go
    auto update = [&](uint32_t flag, bool held) {
        if (at(flag) & 0x80)
            return;
        at(flag) = held ? (at(flag) == 0 ? 0xff : at(flag)) : 0;
    };
    update(clrF, at(JSTKX) & 0x80);
    update(clrB, at(JSTKX) == 1);
    update(clrU, at(JSTKY) & 0x80);
    update(clrD, at(JSTKY) == 1);
    update(clrbtn, at(btn) & 0x80);
}

void Play::faceJstk()
{
    at(JSTKX) = uint8_t(-int8_t(at(JSTKX)));
    const uint8_t f = at(clrF);
    at(clrF) = at(clrB);
    at(clrB) = f;
    at(0x7e0284) = uint8_t(-int8_t(at(0x7e0284)));
}

void Play::playerCtrl()
{
    if ((at(CharLife) & 0x80) && at(0x7e0508) == 0)
        at(CharLife) = 0;
    if (at(Stun))
        --at(Stun);
    for (uint32_t k = 0; k < 5; ++k)
        at(clrF + k) = at(ClrSaved + k);
    readPad();
    // 01:a097: the demo's level (0x15) plays itself
    if (at(0x7e0456) == 0xff || at(0x7e0579) == 0x15)
        demoControl();
    else
        joystick();
    updatePresses();
    // 01:a0b6 UserCtrl: forward is the way he faces
    if (at(CharFace) & 0x80)
        genCtrl();
    else {
        faceJstk();
        genCtrl();
        faceJstk();
    }
    for (uint32_t k = 0; k < 5; ++k)
        at(ClrSaved + k) = at(clrF + k);
}

void Play::clrAll()
{
    at(clrF) = 0;
    at(clrB) = 0;
    at(clrU) = 0;
    at(clrD) = 0;
}

void Play::genCtrl()
{
    if (!(at(CharLife) & 0x80)) {
        deadCtrl();
        return;
    }
    const int id = at(CharID), action = at(CharAction);
    if (id == 6 || id == 7 || id == 8 || action == 4 || action == 5) {
        clrAll();
        return;
    }
    if (at(CharSword) == 2) {
        fightCtrl();
        return;
    }
    if (id >= 2) {
        guardCtrl();
        return;
    }
    const int posn = at(CharPosn);
    if (posn == 0x0f || (posn >= 0x32 && posn < 0x35))
        standing();
    else if (posn == 0x30) {   // turning
        if (!(at(btn) & 0x80) && (at(JSTKX) & 0x80) && !(at(JSTKY) & 0x80))
            jumpSeq(turnrun);
    } else if (posn < 4) {     // starting
        if ((at(JSTKY) & 0x80) && (at(JSTKX) & 0x80))
            doStandjump();
    } else if (posn >= 0x43 && posn < 0x46) {   // stjumpup
        if ((at(JSTKX) & 0x80) || (at(clrF) & 0x80))
            doStandjump();
    } else if (posn < 0x0f)
        running();
    else if (posn >= 0x57 && posn < 0x64)
        hanging();
    else if (posn == 0x6d)
        crouching();
}

void Play::standing()
{
    if ((at(clrbtn) & 0x80) && (at(btn) & 0x80) && tryPickup())
        return;
    bool buttonDown = at(btn) & 0x80;
    if (at(CharID) != 0) {
        if ((at(clrD) & 0x80) && (at(clrF) & 0x80)) {
            doEngarde();
            return;
        }
    } else if (at(gotsword) && !(at(offguard) && !buttonDown)) {
        // 01:a330: a guard near: on guard (or turn to him)
        if (at(EnemyAlert) >= 2) {
            const int d = oppDist();
            if (d >= 0xf6 || d < 0x5a) {
                at(0x7e050f) = 1;
                if (d >= 0xfa) {
                    doTurn();
                    return;
                }
                const bool shadowAway = at(OpID) == 1 &&
                    (at(OpAction) == 3 || (at(OpPosn) >= 0x6b && at(OpPosn) < 0x76));
                if (!shadowAway) {
                    doEngarde();
                    return;
                }
            }
        }
        at(offguard) = 0;
    }
    if (buttonDown) {
        if (at(clrB) & 0x80)
            doTurn();
        else if (at(clrU) & 0x80)
            standUp();
        else if (at(clrD) & 0x80)
            standDown();
        else if (at(JSTKX) & 0x80) {
            if ((at(clrF) & 0x80) || at(StepAlways))
                doStepfwd();
        }
        return;
    }
    if (at(clrU) & 0x80)
        standUp();
    else if (at(clrD) & 0x80)
        standDown();
    else if (at(clrF) & 0x80)
        doStartrun();
    else if (at(clrB) & 0x80)
        doTurn();
    else if (at(JSTKX) & 0x80)
        doStartrun();
}

void Play::standUp()
{
    // 01:a3be: the level's door (7) or a warp door (0x23) under his feet,
    // behind him or in front, each looked at as it is read ($04cd its column)
    for (int k = 0; k < 3; ++k) {
        const Block b = k == 0 ? getUnderFt() : k == 1 ? getBehind() : getInFront();
        if (b.object == 0x23) {
            // 01:a95a: into it, then to its pair (01:8519)
            at(CharX) = uint8_t(columnX(at(0x7e04cd)) + 3);
            at(CharFace) = 0xff;
            jumpSeq(0x8b);
            return;
        }
        if (b.object == 7) {
            if (at(0x7e04c1) && (b.modifier >> 2) >= 0x1e) {   // 01:a466: the door open, up the stairs
                at(CharX) = uint8_t(columnX(at(0x7e04cd)) - 2);
                at(CharFace) = 0xff;
                jumpSeq(0x46);
                return;
            }
            break;
        }
    }
    if (at(JSTKX) & 0x80)
        doStandjump();
    else
        doJumpup();
}

void Play::standDown()
{
    at(clrD) = 1;
    // Facing the edge: a step off it
    if (cmpSpace(getInFront()) && getDist() < 3) {
        at(CharX) = uint8_t(addCharX(5));
        rereadBlocks();
        return;
    }
    // The back to it: climb down and hang
    if (!cmpSpace(getBehind()) || getDist() < 8) {
        doCrouch();
        return;
    }
    const Block behind = getBehind();
    const Block under = getUnderFt();
    if (!checkLedge(behind, under)) {
        doCrouch();
        return;
    }
    if ((at(CharFace) & 0x80) && under.object == 6 && (under.modifier >> 2) < 6) {
        doCrouch();
        return;
    }
    at(CharX) = uint8_t(addCharX((getDist() - 9) & 0xff));
    jumpSeq(climbdown);
}

void Play::doCrouch()
{
    jumpSeq(stoop);
    clrAll();
    at(clrD) = 1;
}

void Play::doTurn()
{
    clrAll();
    at(clrB) = 1;
    // a guard behind: turn and draw the sword
    if (at(gotsword) && at(EnemyAlert) >= 2 && (oppDist() & 0x80) && getDist() >= 2) {
        at(CharSword) = 2;
        at(offguard) = 0;
        jumpSeq(0x59);
        return;
    }
    jumpSeq(turn);
}

void Play::doStandjump()
{
    at(clrU) = 1;
    at(clrF) = 1;
    jumpSeq(standjump);
}

void Play::doStartrun()
{
    Barrier b = barrierDist();
    if (b.what == 1) {
        const int object = at(0x7e0588);
        if (object != 0x0c && object != 0x0d && object != 0x10 && object != 0x19) {
            b = barrierDist();
            if (b.distance < 8) {
                if (at(clrF) & 0x80)
                    doStepfwd();
                return;
            }
        }
    }
    jumpSeq(startrun);
}

void Play::doStepfwd()
{
    at(clrF) = 1;
    at(clrbtn) = 1;
    const Barrier b = barrierDist();
    int distance = b.distance;
    if (distance == 0) {
        if (b.what != 1 && at(CharRepeat) != 0) {
            at(CharRepeat) = 0;   // at the edge: try it with the foot first
            jumpSeq(testfoot);
            return;
        }
        distance = kStep11;
    }
    at(CharRepeat) = uint8_t(distance);
    jumpSeq(distance + step1 - 1);
}

void Play::doJumpup()
{
    clrAll();
    at(clrU) = 1;
    Block blockid = getAbove();
    if (checkLedge(blockid, getAboveInFront())) {
        doJumpedge();
        return;
    }
    blockid = getAboveBehind();
    if (!checkLedge(blockid, getAbove()) || getDist() < 6) {
        doJumphigh();
        return;
    }
    if (!cmpSpace(getBehind())) {
        at(CharX) = uint8_t(addCharX((getDist() - 0x0e) & 0xff));
        rereadBlocks();
        doJumpedge();
        return;
    }
    getAbove();
    at(CharX) = uint8_t(addCharX((getDist() - 0x0a) & 0xff));
    jumpSeq(jumpbackhang);
}

void Play::doJumpedge()
{
    getAboveInFront();
    const int distance = getDist();
    if (distance >= 4) {
        at(CharX) = uint8_t(addCharX((distance - 4) & 0xff));
        jumpSeq(jumphangLong);
        return;
    }
    barrierDist();
    at(CharX) = uint8_t(addCharX(distance));
    jumpSeq(jumphangMed);
}

void Play::doJumphigh()
{
    clrAll();
    at(clrU) = 1;
    const Barrier b = barrierDist();
    if (b.distance < 4 && b.what == 1)
        at(CharX) = uint8_t(addCharX((b.distance - 3) & 0xff));
    const int ahead = (at(CharFace) & 0x80) ? 0xfa : 6;
    const int column = blockOfXRaw((edgeX() + 0xfa + ahead) & 0xff);
    const Block above = rdBlock(at(CharScrn), column, (at(CharBlockY) - 1) & 0xff);
    jumpSeq(above.kind != 2 && cmpSpace(above) ? highjump : jumpup);
}

void Play::running()
{
    const int x = int8_t(at(JSTKX));
    if (x == 0) {
        const int posn = at(CharPosn);
        if (posn == 7 || posn == 0x0b) {
            clrAll();
            at(clrF) = 1;
            jumpSeq(runstop);
        }
        return;
    }
    if (x > 0) {
        clrAll();
        at(clrB) = 1;
        jumpSeq(runturn);
        return;
    }
    if (at(JSTKY) & 0x80) {
        if (at(clrU) & 0x80)
            doRunjump();
        return;
    }
    if (at(clrD) & 0x80) {
        at(clrD) = 1;
        jumpSeq(rdiveroll);
    }
}

void Play::doRunjump()
{
    if (at(CharPosn) < 7)
        return;
    // 01:a867: the last floor within two blocks ahead
    int looked = 0;
    const int x = addCharX(4);
    int column = blockOfX(x);
    const int ahead = int8_t(console_.rom().byte(kAhead + uint32_t((at(CharFace) + 1) & 0xff)));
    bool edge = false;
    for (;;) {
        column = (column + ahead) & 0xff;
        const Block b = rdBlock(at(CharScrn), column, at(CharBlockY));
        if (b.object == 0x0e || cmpSpace(b)) {
            edge = true;
            break;
        }
        if (++looked >= 2)
            break;
    }
    if (edge) {
        // The take-off a little before the edge: a little fudge, or wait
        int lead = getDistFrom(x) + 2 * console_.rom().byte(0x01ea80 + uint32_t(looked)) - 0x0e;
        lead &= 0xff;
        if (!(lead >= 0xf8 || lead < 2)) {
            if (lead < 0x80)
                return;
            lead = 0xfd;
        }
        at(CharX) = uint8_t(addCharX((lead + 4) & 0xff));
    }
    clrAll();
    at(clrU) = 1;
    jumpSeq(runjump);
}

void Play::hanging()
{
    if (at(Stun) == 0 && (at(JSTKY) & 0x80)) {
        climbUp();
        return;
    }
    if (!(at(btn) & 0x80)) {
        letGo();
        return;
    }
    if (at(CharAction) != 6) {
        const Block under = getUnderFt();
        if (under.kind == 2 || (at(CharFace) == 0xff && under.object == 0x18)) {
            jumpSeq(hangstraight);
            return;
        }
    }
    const Block above = getAbove();
    if (cmpSpace(above) || above.object == 0x2a || above.object == 0x2b)
        letGo();
}

void Play::climbUp()
{
    clrAll();
    at(clrU) = 1;
    at(clrbtn) = 1;
    const Block above = getAbove();
    if (above.object == 8 || above.object == 0x0c || above.object == 0x0d) {
        jumpSeq(at(CharFace) == 0 ? climbfail : climbup);
        return;
    }
    if (above.object == 6 && at(CharFace) != 0 && (above.modifier >> 2) < 6) {
        jumpSeq(climbfail);
        return;
    }
    jumpSeq(climbup);
}

void Play::letGo()
{
    clrAll();
    at(clrD) = 1;
    if (cmpSpace(getBehind()) && cmpSpace(getUnderFt())) {
        jumpSeq(hangfall);
        return;
    }
    const Block under = getUnderFt();
    if (under.kind == 2 || ((at(CharFace) & 0x80) && under.object == 0x18))
        at(CharX) = uint8_t(addCharX(0xf9));
    jumpSeq(hangdrop);
}

void Play::crouching()
{
    if ((at(clrbtn) & 0x80) && tryPickup())
        return;
    if (int8_t(at(JSTKY)) != 1) {
        jumpSeq(standup);
        return;
    }
    if (at(clrF) & 0x80) {
        at(clrF) = 1;
        jumpSeq(crawl);
    }
}

} // namespace pop1snes
