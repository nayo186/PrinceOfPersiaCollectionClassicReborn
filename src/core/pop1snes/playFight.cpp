// Sword fights (Apple II: AUTO.S and the fight part of CTRL.S): the
// guard's mind (01:8b57 GuardProg), the moves with the sword drawn for
// both characters (01:a1de FightCtrl), the strikes that land (01:93b4) and
// the wounds (01:94a5, 01:ce0d).

#include "core/pop1snes/play.h"
#include "core/pop1snes/playRam.h"

namespace pop1snes {

using namespace playRam;

namespace {
constexpr uint32_t Skill = 0x7e0519;
constexpr uint32_t RefracTimer = 0x7e04dd;   // a guard waits before striking again
constexpr uint32_t BlockTimer = 0x7e04b8, StrikeTimer = 0x7e04b9;
// 01:8022-8094: the guards' skills (by $0519): chances out of 256
constexpr uint32_t kStrikeProb = 0x018022, kRestrikeProb = 0x018035, kBlockProb = 0x018048;
constexpr uint32_t kImpBlockProb = 0x01805b, kAdvProb = 0x01806e, kRefracTimer = 0x018081;
}

// 01:925f-92c0: the guard's "joystick"
void Play::guardNone()
{
    for (uint32_t a : {clrF, clrB, clrU, clrD, clrbtn, JSTKX, JSTKY, btn})
        at(a) = 0;
}

void Play::guardForward()
{
    at(clrF) = 0xff;
    at(JSTKX) = 0xff;
}

void Play::guardBack()
{
    at(clrB) = 0xff;
    at(JSTKX) = 1;
}

void Play::guardUp()
{
    at(clrU) = 0xff;
    at(JSTKY) = 0xff;
}

void Play::guardDown()
{
    at(clrD) = 0xff;
    at(JSTKY) = 1;
}

void Play::guardButton()
{
    at(clrbtn) = 0xff;
    at(btn) = 0xff;
}

// 01:92c6: a random number for the guard's skill
int Play::guardChance()
{
    random();
    return at(Random);
}

int Play::skillIndex()
{
    return at(0x7e0579) == 0x15 ? 0x12 : at(Skill);
}

bool Play::guardRolls(uint32_t table)
{
    const int r = guardChance();
    return r < console_.rom().byte(table + uint32_t(skillIndex()));
}

// 01:b3be getopdist: how far the other character is in front (negative:
// behind; 0x7f: another room)
int Play::oppDist()
{
    if (at(CharScrn) != at(OpScrn))
        return 0x7f;
    int adjust = 0;
    if (at(OpID) == 7)
        adjust = (at(OpFace) & 0x80) ? 0x0a : 0xf6;
    int a;
    if (at(OpX) >= at(CharX)) {
        a = (at(OpX) - at(CharX)) & 0xff;
        if (a & 0x80) {
            a = 0x7f;
        } else {
            a = (a + adjust) & 0xff;
            if (a & 0x80)
                a = 0;
        }
    } else {
        a = (at(CharX) - at(OpX)) & 0xff;
        if (a & 0x80) {
            a = 0x7f;
        } else {
            a = (a - adjust) & 0xff;
            if (a & 0x80)
                a = 0;
        }
        a = (-a) & 0xff;
    }
    if (at(CharFace) & 0x80)
        a = (-a) & 0xff;
    if ((at(CharFace) ^ at(OpFace)) & 0x80) {
        if (a < 0x72)
            a = (a + 0x0d) & 0xff;
    }
    return a;
}

// 01:a0d5 ShadCtrl: the opponent's controls
void Play::shadCtrl()
{
    const int id = at(CharID);
    if (id == 0x18) {
        guardProg();
        return;
    }
    if (at(CharLife) & 0x80) {
        if (at(0x7e050b) == 0) {
            guardDies();
            at(CharLife) = 0;
        } else {
            guardProg();
            genCtrl();
            return;
        }
    }
    if (at(CharID) == 1) {
        noGuard();
        return;
    }
    guardProg();
    genCtrl();
}

// 01:e194: the guard's strength gone: the prince's tune of victory
void Play::guardDies()
{
    if (!(at(0x7e0486) & 0x80))
        return;
    if (at(0x7e0579) == 0x14) {
        // (the last level's end: not done yet)
        music(console_.rom().song(0x1d), 2);
        return;
    }
    if (at(0x7e0484) != 1 && (at(KidLife) & 0x80))
        music(console_.rom().song(0x1d), 1);
}

// 01:8ff8: an ordinary guard
void Play::guardMind()
{
    if (at(0x7e0574))
        return;
    if (at(CharSword) >= 2) {
        guardFight();
        return;
    }
    if (!(at(KidLife) & 0x80))
        return;
    const int d = oppDist();
    bool alert = false;
    if (at(OpBlockY) == at(CharBlockY) && d >= 0xf8) {
        alert = true;
    } else if (at(0x7e0520)) {
        at(0x7e0520) = 0;
        if (d < 0x80) {
            alert = true;
        } else if (d < 0xfc) {
            guardDown();
            return;
        }
    } else if (d < 0x80) {
        alert = true;
    }
    if (!alert || at(EnemyAlert) == 0)
        return;
    if (at(0x7e0579) == 0x0d && at(0x7e0541))
        return;
    // 01:92b0: on guard
    guardDown();
    guardForward();
}

// 01:904a: the guard with his sword drawn
void Play::guardFight()
{
    const int posn = at(CharPosn);
    if (posn == 0xa6 || posn < 0x96)
        return;
    const int alert = at(EnemyAlert);
    if (alert < 2) {
        if (alert == 1)
            return;
        if (at(0x7e0523)) {
            if (at(CharBlockY) == 2)
                return;
            guardFollow();
            return;
        }
        if (at(CharID) == 4)
            return;
        guardDown();   // 01:92a9: the sword away
        guardBack();
        return;
    }
    int d = oppDist();
    if (!(d & 0x80) && d >= 0x0c && at(OpPosn) >= 0x66 && at(OpPosn) < 0x76 && at(OpAction) == 5)
        return;
    d = oppDist();
    if (d < 0x23) {
        const int near = at(CharSword) >= 2 ? 0x0c : 8;
        if (d < near) {
            if (at(CharFace) == at(OpFace))
                guardBack();
            else
                guardForward();
        } else {
            guardInRange();
        }
        return;
    }
    // 01:90b1: too far
    if (at(RefracTimer))
        return;
    bool approach = true;
    if (at(CharFace) != at(OpFace)) {
        const int op = at(OpPosn);
        if (op >= 7 && op < 0x0f) {
            if (oppDist() < 0x28)
                guardButton();
            return;
        }
        if (op >= 0x22 && op < 0x2c) {
            if (oppDist() < 0x32)
                guardButton();
            return;
        }
    }
    if (approach) {
        if (cmpSpace(getInFront()) || cmpSpace(getInFront2()))
            guardBack();
        else
            guardForward();
    }
}

// 01:b345: two places ahead
Play::Block Play::getInFront2()
{
    const int ahead = int8_t(console_.rom().byte(kAhead + uint32_t(int8_t(at(CharFace)) + 1)));
    return rdBlock(at(CharScrn), int8_t(at(CharBlockX) + ahead + ahead), at(CharBlockY));
}

// 01:9109: the prince went away: the guard follows on the floor ahead
void Play::guardFollow()
{
    if (at(OpAction) == 2 || at(OpAction) == 6)
        return;
    Block b = getInFront();
    bool back = barrierKind(b) != 0;
    if (!back) {
        if (!cmpSpace(b)) {
            guardForward();
            return;
        }
        getInFront();
        at(0x7e04ce) = uint8_t(at(0x7e04ce) + 1);
        const Block below = rdBlock1();
        if (below.object == 0x0e || below.object == 2 || barrierKind(below) != 0 || cmpSpace(below) ||
            !floorsAround()) {
            back = true;
        } else if (((at(CharBlockY) + 1) & 0xff) == at(OpBlockY)) {
            guardForward();
            return;
        } else {
            back = true;
        }
    }
    at(0x7e0523) = 0;
    guardBack();
}

// 01:9177: floor on two places in a row beside the one read
bool Play::floorsAround()
{
    auto floorAt = [&](int dx) {
        at(0x7e04cd) = uint8_t(at(0x7e04cd) + dx);
        return rdBlock1().kind == 1;
    };
    if (floorAt(-1)) {
        if (floorAt(-1))
            return true;
        return floorAt(2);
    }
    if (!floorAt(2))
        return false;
    return floorAt(1);
}

// 01:91b3: the prince within reach
void Play::guardInRange()
{
    if (at(OpSword) != 2) {
        if (at(RefracTimer))
            return;
        if (oppDist() >= 0x1d)
            guardForward();
        else
            guardButton();
        return;
    }
    int d = oppDist();
    if (d >= 0x0a && d < 0x1d) {
        guardBlock();
        if (at(RefracTimer))
            return;
        d = oppDist();
        if (d >= 0x0c && d < 0x1d) {
            guardStrike();
            return;
        }
    }
    // 01:91f4: closer?
    if (at(Skill) && at(StrikeTimer))
        return;
    if (guardRolls(kAdvProb))
        guardForward();
}

// 01:920a: block the prince's strike?
void Play::guardBlock()
{
    const int op = at(OpPosn);
    if (op != 0x98 && op != 0x99 && op != 0xa2)
        return;
    if (guardRolls(at(BlockTimer) ? kImpBlockProb : kBlockProb))
        guardUp();
}

// 01:9232: strike?
void Play::guardStrike()
{
    const int op = at(OpPosn);
    if (op == 0xa9 || op == 0x97)
        return;
    const int posn = at(CharPosn);
    if (guardRolls((posn == 0xa1 || posn == 0x96) ? kRestrikeProb : kStrikeProb))
        guardButton();
}

// 01:a106: dead: the sword falls with him
void Play::deadCtrl()
{
    const int posn = at(CharPosn), id = at(CharID);
    if (posn == 0x0f || posn == 0x9e || posn == 0xa6 || posn == 0xab) {
        if (id == 0 && at(CharSword) != 2) {
            jumpSeq(0x75);
            return;
        }
        dropSword();
        jumpSeq(id == 3 || id == 4 ? 0x89 : 0x47);
        return;
    }
    if (id == 7 && posn != 0 && (posn < 0x36 || posn >= 0x4d)) {
        dropSword();
        jumpSeq(0x7d);
    }
}

// 01:adb0: a guard down: in some levels it opens a way (a gate of the room)
void Play::dropSword()
{
    if (at(CharID) == 0)
        return;
    static const struct { int level, kind, scrn, state, place; } kOpens[] = {
        {5, 4, 0x12, 2, 0x14}, {8, 5, 0x11, 2, 0x12}, {0x0b, 3, 4, 1, 0x19},
        {0x0f, 0x0d, 0x17, 2, 0x13}, {0x10, 0x0f, 6, 2, 0x13}, {0x11, 0x0e, 0x0c, 2, 0x0b}};
    for (const auto& o : kOpens)
        if (at(0x7e0579) == o.level) {
            if (at(0x7e062b) != o.kind)
                return;
            at(TransScrn) = uint8_t(o.scrn);
            at(TransState) = uint8_t(o.state);
            at(TransPlace) = uint8_t(o.place);
            addTrans();
            return;
        }
}

// 01:a1de FightCtrl: with the sword drawn
void Play::fightCtrl()
{
    if (at(CharAction) >= 2)
        return;
    bool fight = getUnderFt().object == 2 || at(EnemyAlert) >= 2;
    if (fight) {
        const int d = oppDist();
        if (d >= 0x5a && d < 0x80) {
            fight = false;
        } else if (d >= 0x80 && d < 0xfc) {
            jumpSeq(0x3c);   // 01:a647: turn on guard
            return;
        }
    }
    if (!fight) {
        // 01:a207: nobody to fight: the sword away
        bool keep = (at(0x7e0579) == 0x12 && at(CharScrn) == 7 && at(0x7e09ee) != 6) ||
                    (at(0x7e0579) == 0x14 && (at(OpLife) & 0x80));
        if (!keep) {
            if (at(CharID) == 0)
                at(0x7e050f) = 0;
            else if (at(CharID) >= 2)
                keep = true;
        }
        if (!keep) {
            if (at(CharPosn) == 0xab) {
                at(CharSword) = 0;
                jumpSeq(0x5c);
            }
            return;
        }
    }
    // 01:a248
    if (at(CharPosn) == 0xa1 && !(at(clrbtn) & 0x80)) {
        jumpSeq(0x39);
        return;
    }
    if (at(clrbtn) & 0x80) {
        if (at(CharID) == 0)
            at(StrikeTimer) = 0x0f;
        fightStrike();
        if (at(clrbtn) == 1)
            return;
    }
    if (at(clrD) & 0x80) {
        const int posn = at(CharPosn);
        if (posn == 0x9e || posn == 0xaa || posn == 0xab) {
            at(clrD) = 1;
            at(CharSword) = 0;
            if (at(CharID) == 0) {
                at(offguard) = 1;
                at(RefracTimer) = 9;
                at(0x7e050f) = 0;
                jumpSeq(0x5d);
            } else if (at(CharID) == 1) {
                jumpSeq(0x5c);
            } else {
                jumpSeq(0x57);
            }
        }
        return;
    }
    if (at(clrU) & 0x80) {
        fightBlock();
        return;
    }
    if (at(CharID) == 0) {
        if (at(JSTKX) & 0x80) {
            fightAdvance();
            return;
        }
        if (at(JSTKX)) {
            fightRetreat();
            return;
        }
    } else if (at(clrF) & 0x80) {
        fightAdvance();
        return;
    }
    if (at(clrB) & 0x80)
        fightRetreat();
}

// 01:a6ae: strike
void Play::fightStrike()
{
    const int posn = at(CharPosn);
    int sequence;
    if (posn == 0x9d || posn == 0x9e || posn == 0xaa || posn == 0xab || posn == 0xa5)
        sequence = at(CharID) == 0 ? 0x4b : 0x3a;
    else if (posn == 0x96 || posn == 0xa1)
        sequence = 0x42;
    else
        return;
    at(clrbtn) = 1;
    jumpSeq(sequence);
}

// 01:a64c: block (or strike back after a block)
void Play::fightBlock()
{
    const int posn = at(CharPosn);
    if (posn == 0xa7) {
        at(clrU) = 1;
        jumpSeq(0x3d);
        return;
    }
    if (posn != 0x9e && posn != 0xaa && posn != 0xab && posn != 0xa8 && posn != 0xa5)
        return;
    auto block = [&]() {
        at(clrU) = 1;
        jumpSeq(0x3e);
    };
    if (oppDist() < 0x20) {
        const int op = at(OpPosn);
        if (at(CharID) != 0) {
            if (op == 0x98)
                block();
            return;
        }
        if (op == 0xa8)
            return;
        if (op == 0x97 || op == 0x98 || op == 0xa2) {
            block();
            return;
        }
        if (op == 0x99) {
            block();
            animChar();
            return;
        }
    }
    if (at(CharID) != 0) {
        fightRetreat();
        return;
    }
    block();
}

// 01:a6e2: step back
void Play::fightRetreat()
{
    const int posn = at(CharPosn);
    if (posn != 0x9e && posn != 0xaa && posn != 0xab)
        return;
    at(clrB) = 1;
    jumpSeq(0x39);
}

// 01:a6fc: step forward
void Play::fightAdvance()
{
    const int posn = at(CharPosn);
    if (posn != 0x9e && posn != 0xaa && posn != 0xab)
        return;
    at(clrF) = 1;
    jumpSeq(at(CharID) == 0 ? 0x56 : 0x38);
}

// 01:a7a2: on guard
void Play::doEngarde()
{
    clrAll();
    at(clrF) = 1;
    at(clrbtn) = 1;
    at(CharSword) = 2;
    const int id = at(CharID);
    if (id == 0)
        at(offguard) = 0;
    jumpSeq(id == 0 || id == 1 ? 0x37 : 0x5a);
}

// 01:a2de: a guard with his sword away
void Play::guardCtrl()
{
    if (at(CharPosn) != 0xa6 || !(at(clrD) & 0x80))
        return;
    if (at(clrF) & 0x80) {
        doEngarde();
        return;
    }
    at(clrD) = 1;
    jumpSeq(0x50);
}

// 01:cc10 firstguard: the guard behind the prince draws first: he turns
void Play::firstGuard()
{
    if (at(EnemyAlert) < 2 || at(CharSword) != 0 || at(CharAction) == 4 || at(OpSword) == 0 || at(OpAction) >= 2)
        return;
    if (at(OpID) == 7 || at(OpID) == 8 || at(CharFace) == at(OpFace))
        return;
    if (oppDist() < 0xf1)
        return;
    at(CharY) = console_.rom().byte(kFloorY + uint32_t(at(CharBlockY)));
    jumpSeq(0x2f);
    animChar();
}

// 01:ce00: the place at x in the prince's row
Play::Block Play::kidRowBlock(int x)
{
    return rdBlock(at(0x7e0472), int8_t(blockOfX(x)), at(KidBlockY));
}

// 01:cc61 EnemyAlert: 2 the two can fight, 1 something between them
void Play::enemyAlert()
{
    const int id = at(0x7e0484);
    if (id == 0x18)
        return;
    auto set = [&](int v) { at(EnemyAlert) = uint8_t(v); };
    if (id == 6 || (id == 1 && at(0x7e0579) != 0x0e)) {
        set(0);
        return;
    }
    if (id == 7 && (at(0x7e0486) & 0x80)) {
        set(2);
        return;
    }
    const int kid = at(0x7e0467);
    if (kid == 0 || (kid >= 0xdb && kid < 0xe5) || at(0x7e047a) == 0x7f || (id == 7 && !shadowMayFight())) {
        set(0);
        return;
    }
    if (!(at(KidLife) & at(0x7e0486) & 0x80) || at(0x7e0472) != at(0x7e0482) || at(KidBlockY) != at(0x7e047c)) {
        set(0);
        return;
    }
    set(2);
    if (at(0x7e0579) == 0x14 || (at(0x7e0579) == 0x12 && at(VisScrn) == 7))
        return;
    int a = (columnX(at(0x7e046b)) + 7) & 0xff;
    int b = (columnX(at(0x7e047b)) + 7) & 0xff;
    if (b < a)
        std::swap(a, b);
    if (kidRowBlock(a).object == 0x0c)
        a = (a + 0x0e) & 0xff;
    if (kidRowBlock(b).object == 6)
        b = (b - 0x0e) & 0xff;
    while (a <= b) {
        const Block k = kidRowBlock(a);
        if (k.kind == 2 || k.object == 0x18) {
            set(0);
            return;
        }
        bool between = false;
        if (k.object == 2 || k.object == 0x0c || k.object == 0x0d || k.object == 0x1e || k.object == 0x10)
            between = true;
        else if (k.object == 6)
            between = k.modifier < 0x70;
        else
            between = cmpSpace(k);
        if (between)
            set(1);
        a = (a + 0x0e) & 0xff;
        if (a == 0)
            break;
    }
}

// 01:cd7c: the shadow (7) only fights in some of his moves (and the
// skeleton, 4: 01:f834)
bool Play::shadowMayFight()
{
    const int p = at(0x7e0477);
    return !(p < 0x2e || (p >= 0x36 && p < 0x4d));
}

// 01:cfad: level 14: the prince hurts his shadow, he hurts himself
void Play::unholy()
{
    if (at(0x7e0579) != 0x0e || (at(OpID) | at(CharID)) != 1 || !(at(CharLife) & 0x80) || (at(OpLife) & 0x80))
        return;
    at(0x7e04c4) = 0x7f;
    at(0x7e04c3) = 5;
    sound(0x13);
    decStrength(0x64);
}

// 01:93b4: the strikes that reach the other one
void Play::checkStrikes()
{
    const int kid = at(0x7e0467);
    if (kid == 0 || (kid >= 0xdb && kid < 0xe5))
        return;
    loadShadWithOp();
    checkStrike();
    saveShadWithOp();
    loadKidWithOp();
    checkStrike();
    saveKidWithOp();
}

// 01:93d4: the character's strike against the other: blocked (0x45) or a
// hit (the other's action 0x63)
void Play::checkStrike()
{
    if (at(CharID) == 7 && at(CharAction) == 2 && at(CharPosn) == 0x31) {
        const int x = (at(CharX) + ((at(CharFace) & 0x80) ? 0x0a : 0xf6)) & 0xff;
        int d = int8_t(uint8_t(x - at(OpX)));
        if (d < 0)
            d = -d;
        if (d < 6)
            at(OpAction) = 0x63;
        return;
    }
    if (at(OpID) == 8 && at(OpPosn) >= 0x75 && at(OpPosn) < 0x7d)
        return;
    if (at(CharSword) != 2 || at(CharBlockY) != at(OpBlockY))
        return;
    const int posn = at(CharPosn);
    if (posn != 0x99 && posn != 0x9a)
        return;
    if (at(OpID) == 7) {
        if (at(OpY) != console_.rom().byte(0x01ed00) || at(OpAction) == 2 || at(OpPosn) == 0x32)
            return;
    }
    int d = oppDist();
    if (d < 0x1d) {
        const int op = at(OpPosn);
        if (op == 0x96)
            at(OpPosn) = 0xa1;
        if (op == 0xa1 || op == 0x96) {
            if (at(CharID) != 0)
                at(BlockTimer) = 4;
            jumpSeq(0x45);
            animChar();
            return;
        }
    }
    if (posn != 0x9a)
        return;
    d = oppDist();
    if (d < (at(OpSword) >= 2 ? 0x0c : 8) || d >= 0x1d)
        return;
    at(OpAction) = 0x63;
}

// 01:94a5: the wounds: the guard's first (and then the prince's strike is
// lost), then the prince's
void Play::takeHits()
{
    bool guard = at(0x7e047d) == 0x63;
    if (guard && at(0x7e046d) == 0x63)
        at(0x7e046d) = 1;
    if (guard) {
        loadShad();
        hit();
        saveShad();
        guardChance();
        at(RefracTimer) = console_.rom().byte(kRefracTimer + uint32_t(skillIndex()));
    }
    const int kid = at(0x7e046d);
    if (kid >= 0x60 && kid < 0x64) {
        loadKid();
        hit();
        saveKid();
    }
}

// 01:ce0d: the character is hit
void Play::hit()
{
    const int action = at(CharAction);
    if (action != 0x63) {
        // 01:cf1b: the others (0x60-0x62: the traps of the later levels)
        if (action != 0x60 && action != 0x61 && action != 0x62) {
            decStrength(1);
            return;
        }
        if (action == 0x60) {
            startEffects();   // 02:c3c3
            jumpSeq(0x98);
            animChar();
            return;
        }
        at(CharAction) = action == 0x61 ? 0xff : 0xfe;
        decStrength(1);
        at(CharID) = 0x64;
        at(CharSword) = 0;
        jumpSeq(0x96);
        animChar();
        return;
    }
    if (!(at(CharLife) & 0x80))
        return;
    const int id = at(CharID);
    bool dies;
    if (at(CharSword) != 2) {
        decStrength(0x64);
        dies = true;
    } else if (id == 4) {
        dies = false;
    } else {
        dies = decStrength(1) == 0;
        if (dies && id == 4) {
            at(0x7e050c) = 0;
            return;
        }
    }
    int sequence;
    if (dies) {
        dropSword();
        const Block behind = getBehind();
        bool fall = behind.kind == 0 && behind.object != 2;
        if (fall) {
            const Block under = getUnderFt();
            if (under.object == 6 && !gateOpen(under))
                fall = false;
        }
        if (fall && getDist() >= 4) {
            at(CharX) = uint8_t(addCharX(getDist() - 0x0e));
            at(CharBlockY) = uint8_t(at(CharBlockY) + 1);
            jumpSeq(0x51);
            hitSound();
            return;
        }
        sequence = (id == 3 || id == 4) ? 0x78 : 0x55;
    } else if (id == 7) {
        sequence = 0x7c;
    } else if (id == 8) {
        sequence = 0x8e;
    } else if (id == 4 && at(0x7e062b) == 2) {
        sequence = at(0x7e0579) == 0x11 ? 0xa0 : 0x8a;
    } else {
        sequence = 0x4a;
    }
    jumpSeq(sequence);
    at(CharY) = console_.rom().byte(kFloorY + uint32_t(at(CharBlockY)));
    at(CharYVel) = 0;
    hitSound();
}

// 01:ced1: the sound of the wound, by who is hit
void Play::hitSound()
{
    const int id = at(CharID);
    int s = 0x15;
    if (id == 0 || id == 0x64) {
        s = 0x14;
    } else {
        switch (at(0x7e062b)) {
        case 4: s = 0x24; break;
        case 1: case 2: case 3: s = 0x27; break;
        case 5: case 0x0d: case 0x0e: s = 0x2c; break;
        case 0x10: s = 0x2d; break;
        default: break;
        }
    }
    sound(s);
    animChar();
}

// 01:9c7c enemycoll: a guard fighting backs into a wall or a closed gate
void Play::enemyColl()
{
    if (at(0x7e0502) || at(CharAction) != 1 || !(at(CharLife) & 0x80) || at(CharSword) < 2)
        return;
    auto blocks = [&](const Block& b) { return b.object == 0x18 || (b.object == 6 && !gateOpen(b)); };
    Block b = getUnderFt();
    bool hitWall = b.kind == 2 || blocks(b);
    if (!hitWall) {
        if (at(CharFace) & 0x80)
            return;
        at(0x7e04cd) = uint8_t(at(0x7e04cd) - 1);
        if (!blocks(rdBlock1()))
            return;
    }
    setupChar();
    getEdges();
    const Block here = rdBlock(at(0x7e04cf), int8_t(at(0x7e04cd)), at(0x7e04ce));
    if (!barrierAt(here))
        return;
    int d = barrierOverlap(here, (at(CharFace) & 0x80) != 0);
    if (!(d & 0x80))
        return;
    d = (-d) & 0xff;
    if (d >= 0x15) {
        if (!cmpSpace(getBehind())) {
            int e = barrierOverlap(here, !(at(CharFace) & 0x80));
            if (!(e & 0x80))
                e = (-e) & 0xff;
            d = e;
        }
    }
    at(CharX) = uint8_t(addCharX(int8_t(uint8_t(d))));
    if (at(CharID) == 8)
        return;
    if (at(CharLife) & 0x80) {
        jumpSeq(0x41);
        animChar();
    }
    rereadBlocks();
}

// 01:9d27 / 01:9d20: how far the character's edge is into the barrier
// (negative: into it); the left side when facing left
int Play::barrierOverlap(const Block& b, bool left)
{
    const int kind = barrierKind(b);
    if (kind == 0)
        return 0xff;
    if (left) {
        at(0x7e0583) = uint8_t(at(0x7e04fd) + console_.rom().byte(0x019f40 + uint32_t(kind)));
        return (at(0x7e0583) - at(0x7e04fa)) & 0xff;
    }
    at(0x7e0583) = uint8_t(at(0x7e04fd) + 0x0d - console_.rom().byte(0x019f47 + uint32_t(kind)));
    return (at(0x7e04f9) - at(0x7e0583)) & 0xff;
}

// 01:9e89 checkslice2: the jaws or a crusher where the guard stands
void Play::checkSlice2()
{
    auto caught = [&](const Block& b) {
        if ((b.object == 0x0c || b.object == 0x0d) && (b.modifier & 0x7f) != 2)
            return false;
        if (b.object == 0x10 && (b.modifier & 0x7f) != 3)
            return false;
        if (b.object != 0x0c && b.object != 0x0d && b.object != 0x10)
            return false;
        at(0x7e04fd) = uint8_t(columnX(at(0x7e04cd)) + 7);
        bool found;
        if (getLeftBar(at(0x7e04cf), int8_t(at(0x7e04cd)), at(0x7e04ce), found) >= at(0x7e04fa))
            return false;
        const int right = getRightBar(at(0x7e04cf), int8_t(at(0x7e04cd)), at(0x7e04ce), found);
        if (right <= at(0x7e04f9))
            return false;
        const Block again = rdBlock1();
        if (again.object == 0x10)
            crushed(again.modifier);
        else
            sliced(again.modifier);
        return true;
    };
    if (caught(getUnderFt()))
        return;
    at(0x7e04cd) = uint8_t(at(0x7e04cd) + 1);
    caught(rdBlock1());
}

} // namespace pop1snes
