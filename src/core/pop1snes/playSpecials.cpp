// The special characters and the levels' scenes with them, as the ROM's
// guard program does them (01:8b57): the skeletons, the shadow that runs
// by on its own recorded moves (01:94e1) or merges with the prince, the
// characters some rooms bring in when the prince enters (01:863b), and
// Jaffar's end. See docs/POP1_SNES.md, "El juego".

#include "core/pop1snes/play.h"

#include "core/pop1snes/playRam.h"

namespace pop1snes {

using namespace playRam;

namespace {
constexpr uint32_t GuardPlace = 0x7ff114;     // the level's guards: their places by room
constexpr uint32_t GuardKind = 0x7e062b;      // the guard's kind: his drawings and palette
constexpr uint32_t Skill = 0x7e0519;
constexpr uint32_t Demo = 0x7e0456;           // ff: the demo
constexpr uint32_t Frozen = 0x7e0574;         // ff: the prince's controls off (01:d204)
constexpr uint32_t ReplayTime = 0x7e04dc;     // the recorded moves' clock
constexpr uint32_t ReplayIndex = 0x7e0531;    // and where they are
constexpr uint32_t Script = 0x7e04c1;         // the room's scene step (the exit's flag elsewhere)
constexpr uint32_t Level = 0x7e0579;
constexpr uint32_t BlockTimer = 0x7e04b8, StrikeTimer = 0x7e04b9, RefracTimer = 0x7e04dd;
}

// 01:d204 / 01:d20a: the prince's controls off, or on again
void Play::freezeKid(bool frozen)
{
    at(Frozen) = frozen ? 0xff : 0;
}

// 01:b79b: one more of the prince's strength, kept
void Play::addMaxStrength()
{
    if (at(0x7e050a) < 0x0f)
        ++at(0x7e050a);
    at(0x7e0509) = uint8_t(at(0x7e050a) - at(0x7e0508));
}

// 01:80e2 / 01:8104: a character from the table at 01:(hi lo): place,
// x, y, face, block, row and action, then his sequence; ID 1, kind 6, his
// strength (3 before level 8, else 4), kept as the opponent
void Play::placeCharacter(int lo, int hi)
{
    const uint32_t table = 0x010000 | uint32_t(hi << 8) | uint32_t(lo);
    for (uint32_t k = 0; k < 7; ++k)
        at(CharPosn + k) = console_.rom().byte(table + k);
    jumpSeq(console_.rom().byte(table + 7));
    at(CharID) = 1;
    at(ReplayTime) = 0;
    at(Skill) = at(GuardKind) = 6;
    const int strength = at(Level) < 7 ? 3 : 4;
    at(0x7e050d) = at(0x7e050b) = uint8_t(strength);
    saveShad();
}

// 01:8b16 / 01:8aff: the prince put in sequence 1 (or 0x54), on his row's
// floor
void Play::kidToSequence(int sequence)
{
    loadKid();
    jumpSeq(sequence);
    animChar();
    at(CharY) = console_.rom().byte(kFloorY + at(CharBlockY));
    saveKid();
}

// 01:863b: the guard of the room just entered, or a level's own character
void Play::roomGuard()
{
    const int level = at(Level);
    if (level == 0x14) {
        loadShad();
        at(CharScrn) = at(VisScrn);
        at(CharSword) = 0;
        at(CharID) = 6;
        at(CharLife) = 0xff;
        jumpSeq(0x7f);
        animChar();
        at(GuardKind) = at(Skill) = 0x10;
        at(0x7e09f0) = 0;
        at(0x7e050d) = 0x0f;
        at(0x7e050b) = 7;
        saveShad();
        return;
    }
    if (level == 0x13) {
        timeLeft();
        if ((at(0x7e0527) | at(0x7e0529)) == 0 || at(0x7e04b5) != 0) {
            at(offguard) = 0;
            at(CharFace) = 0x7f;
            saveShad();
            return;
        }
    }
    at(offguard) = 0;
    if (level == 0x0e) {
        if (at(0x7e051b))
            return;
        at(CharScrn) = at(VisScrn);
        if (at(VisScrn) == 0x12) {
            if (at(Script)) {
                setupGuard();
                return;
            }
            ++at(Script);
            placeCharacter(0xd2, 0x80);
            at(CharID) = 6;
            at(GuardKind) = at(Skill) = 0x10;
            animChar();
            saveShad();
            kidToSequence(1);
            freezeKid(true);
            return;
        }
        if (at(VisScrn) == 0x11 && at(Script)) {
            at(0x7e062c) = 0;
            music(console_.rom().song(0x19), 0);
            placeCharacter(0xca, 0x80);
            return;
        }
        setupGuard();
        return;
    }
    if (level == 8) {
        at(CharScrn) = at(VisScrn);
        if (at(VisScrn) == 0x0b && at(Script) != 0x4d) {
            at(Script) = 0x4d;
            music(console_.rom().song(0x19), 0);
        }
        setupGuard();
        return;
    }
    if (level == 6) {
        at(CharScrn) = at(VisScrn);
        if (at(VisScrn) != 0x10) {
            setupGuard();
            return;
        }
        if (objectAt(at(VisScrn), 6) == 0x13)   // 01:aef5 (6, 0)
            placeCharacter(0xc2, 0x80);
        return;
    }
    if (level == 0x13) {
        at(CharScrn) = at(VisScrn);
        if (at(VisScrn) == 4) {
            placeCharacter(0xda, 0x80);
            at(CharID) = 6;
            at(GuardKind) = at(Skill) = 0x10;
            saveShad();
            kidToSequence(0x54);
            freezeKid(true);
            return;
        }
    }
    setupGuard();
}

// 01:8ad0 then 01:8b2d: the skeleton of level 17 lies at column 2, the
// prince put down and still
void Play::skeletonStart()
{
    at(CharFace) = 0xff;
    at(CharX) = uint8_t(columnX(2) - 0x0e);
    at(CharBlockX) = uint8_t(blockOfX(at(CharX)));
    at(CharY) = uint8_t(console_.rom().byte(kFloorY + 1) - 0x31);
    at(CharBlockY) = 1;
    at(CharSword) = 0;
    console_.sound.fadeSong();   // 00:f8df
    guardStill();
}

// 01:8b2d: the guard kept, the prince put in sequence 0x54 and still
void Play::guardStill()
{
    saveShad();
    kidToSequence(0x54);
    freezeKid(true);
    loadShad();
}

// 01:94e1: the shadow's recorded moves at 01:(hi lo): pairs of a time and
// the "joystick" to hold until then; ff: the level ends
void Play::replayMoves(int lo, int hi)
{
    const uint32_t table = 0x010000 | uint32_t(hi << 8) | uint32_t(lo);
    int y = at(ReplayIndex);
    if (at(ReplayTime) >= 0xfe)
        return;
    ++at(ReplayTime);
    int move;
    if (at(ReplayTime) < console_.rom().byte(table + uint32_t(y))) {
        move = console_.rom().byte(table + uint32_t(y - 1));
    } else {
        ++y;
        move = console_.rom().byte(table + uint32_t(y));
        ++y;
        at(ReplayIndex) = uint8_t(y);
    }
    switch (move) {
    case 0xff:
        if (at(Demo) == 0xff || at(Level) >= 0x15) {
            if (at(Level) != 0x80)   // 01:f3f1
                at(Level) = 0xfe;
        }
        break;
    case 0: guardNone(); break;
    case 1: guardForward(); break;
    case 2: guardBack(); break;
    case 3: guardUp(); break;
    case 4: guardDown(); break;
    case 5: guardUp(); guardForward(); break;
    case 6: guardButton(); break;
    case 7: at(btn) = 0; break;   // 01:92c0
    case 8: guardButton(); guardForward(); break;
    case 9: guardNone(); guardUp(); break;
    case 0x0a: guardNone(); guardForward(); break;
    case 0x0b: guardNone(); guardButton(); break;
    default: break;
    }
}

// 01:8bed: ID 1, by level: the shadow running by (levels 5 and 7), the
// one who goes away (level 9), the shadow to fight or merge with (level 15)
void Play::guardShadow()
{
    const int level = at(Level);
    if (level == 4) {
        if (at(CharScrn) != 0x0f) {
            noGuard();
            return;
        }
        if (at(ReplayTime) == 0)
            at(ReplayIndex) = 0;
        replayMoves(0x00, 0x80);
        if (at(CharBlockX) >= 0x0a)
            noGuard();
        return;
    }
    if (level == 8) {
        if (at(CharScrn) == 0x0b && at(0x7e0467) == 0x2b && at(0x7e0468) < 0x80) {
            guardButton();
            guardForward();
        }
        return;
    }
    if (level == 6) {
        if (at(CharScrn) != 0x10) {
            noGuard();
            return;
        }
        if (at(ReplayTime) == 0) {
            if (at(KidBlockY) != 1)
                return;
            at(ReplayIndex) = 0;
        }
        replayMoves(0x12, 0x80);
        if (at(CharX) >= 0xd4)
            noGuard();
        return;
    }
    if (level != 0x0e)
        return;
    if (at(CharScrn) == 0x10 && at(0x7e062c) == 0)
        at(0x7e062c) = 1;
    if (at(CharSword) >= 2) {
        if (at(offguard) && at(RefracTimer) == 0)
            guardDown();
        else
            guardFight();
        return;
    }
    if (at(OpSword) < 2 && at(offguard)) {
        // 01:8cc1: the prince put his sword away: come closer and merge
        const int d = oppDist();
        if (d & 0x80) {
            at(0x7e04c4) = 0x7f;
            at(0x7e04c3) = 0x0a;
            addMaxStrength();
            music(console_.rom().song(0x1d), 1);
            at(0x7e051b) = 0x2a;
            at(CharID) = 0;
            saveKid();
            noGuard();
            return;
        }
        if (at(EnemyAlert) != 2)
            return;
        const int posn = at(OpPosn);
        if (posn < 3)
            return;
        if (posn < 0x0f || (posn >= 0x7f && posn < 0x85))
            guardForward();
        return;
    }
    if (at(EnemyAlert) >= 2 && oppDist() < 0x5a) {
        if (at(CharPosn) == 0x0f) {
            at(clrD) = 0xff;   // 01:92b0
            guardForward();
        }
        return;
    }
    if (oppDist() & 0x80)
        guardBack();
}

// 01:8e1e: the skeleton's bones rattle while the prince has no sword out
void Play::skeletonSound()
{
    if (console_.sound.shortSongPlaying())
        return;
    if (at(0x7e0477) == 0 || !(at(0x7e0486) & 0x80) || at(0x7e050b) == 0)
        return;
    console_.sound.playSong(console_.rom().song(0x0b));
}

// 01:8ddb: where the skeleton of level 17 goes
int Play::skeletonTarget()
{
    const int room = at(CharScrn), kidX = at(0x7e0468);
    if (room == 2)
        return kidX;
    if (room == 3)
        return kidX >= 0x80 ? kidX : ((random() & 0x1f) + 0x80) & 0xff;
    return kidX < 0x80 ? kidX : (((random() & 0x1f) | 0xe0) + 0x80) & 0xff;
}

// 01:8d16: ID 7, the skeleton of level 17: asleep, wakes, crosses
void Play::guardSkeleton()
{
    if (!(at(OpLife) & 0x80))
        return;
    const int d = oppDist();
    if (d >= 4 && d < 0x80) {
        at(CharX) = uint8_t(addCharX(-0x14));
        at(CharFace) = uint8_t(~at(CharFace));
    }
    if (at(OpSword) != 2)
        skeletonSound();
    switch (at(CharPosn)) {
    case 1:
        if (at(0x7e0467) == 0x0f)
            startObject(1, 0x11, 3);   // 01:8e0c
        else
            jumpSeq(0x7a);
        break;
    case 0x1c:
        if (((at(CharY) + 1) & 0xff) >= console_.rom().byte(kFloorY + 1)) {
            at(CharY) = console_.rom().byte(kFloorY + 1);
            jumpSeq(0x7b);
        }
        break;
    case 0x4d: {
        freezeKid(false);
        const int action = at(CharAction);
        const int next = (action & 0x80) ? (action + 1) & 0xff : 0xfc;
        at(CharAction) = uint8_t(next);
        if (next == 0xff)
            jumpSeq(0x7e);
        break;
    }
    case 0x4e:
        if (console_.sound.songState()) {
            at(CharSword) = 2;
            jumpSeq(0x9e);
        }
        break;
    case 0x31: {
        const int target = skeletonTarget();
        int step = target - at(0x7e0478);
        step = (step & 0xffff) >> 4;   // 16 bits, shifted as unsigned
        at(CharXVel) = uint8_t(step);
        break;
    }
    case 0x32:
        at(CharX) = uint8_t(at(CharXVel) + at(CharX));
        break;
    default:
        break;
    }
}

// 01:8fbf: ID 9, the guard of level 6 who drops from the row above
void Play::guardDropping()
{
    const int posn = at(CharPosn);
    if (posn == 0xa6) {
        guardMind();
        return;
    }
    if (posn < 0xbe) {
        at(CharSword) = 2;
        guardMind();
        return;
    }
    if (posn == 0xbe) {
        if (at(0x7e0467) != 0x0f)
            jumpSeq(0x87);
        return;
    }
    if (posn == 0xd1) {
        at(CharBlockY) = 2;
        at(CharY) = console_.rom().byte(kFloorY + 2);
        freezeKid(false);
    }
}

// 01:8e39: IDs 6 and 8, the characters of levels 13, 15 and 20
void Play::guardScene()
{
    const int level = at(Level);
    auto seq = [&](int n) {
        jumpSeq(n);
        animChar();
    };
    if (level == 0x0c) {
        switch (at(Script)) {
        case 0x33:
            if (((at(CharPosn) - 0x36) & 0xff) < 3 || at(CharX) >= 0xb3)
                return;
            at(CharAction) = 0;
            ++at(Script);
            seq(0x80);
            return;
        case 0x34:
            if (at(CharAction) == 0) {
                at(CharID) = 8;
                ++at(Script);
            }
            return;
        case 0x35:
            if (at(CharPosn) == 0x4b)
                startObject(0x0e, 9, 3);   // 01:8ed6
            else if (at(CharPosn) == 1) {
                at(CharID) = 6;
                ++at(Script);
            }
            return;
        case 0x36:
            if ((at(CharFace) & 0x80) || at(CharBlockX) < 0x0a)
                return;
            freezeKid(false);
            ++at(Script);
            seq(0x61);
            return;
        default:
            if (at(Script) != 0xff) {
                ++at(Script);
                return;
            }
            at(0x7e04a6) = 0xff;
            at(CharAction) = 6;
            noGuard();
            return;
        }
    }
    if (level == 0x0e) {
        if (at(CharBlockX) & 0x80) {
            freezeKid(false);
            noGuard();
            return;
        }
        if (at(CharPosn) == 0x4c) {
            const int step = at(Script);
            if (step == 1) {
                shakeRoomFloors();
                at(0x7e04c4) = 0x7f;
                at(0x7e04c3) = 5;
            }
            if (step >= 0x14) {
                ++at(Script);
                return;
            }
            seq(0x64);
            return;
        }
        if ((at(Demo) == 0xff && at(0x7e0467) == 0x0f) || console_.sound.songState())
            seq(0x84);
        return;
    }
    if (level == 0x13) {
        if (at(CharID) == 8)
            return;
        switch (at(CharAction)) {
        case 0:
            if (at(0x7e0467) == 0x0f) {
                ++at(CharAction);
                seq(0x60);
            }
            return;
        case 1:
            if (at(CharX) >= 0x6e) {
                ++at(CharAction);
                seq(0x61);
            }
            return;
        case 2:
            if (at(CharPosn) == 0x36 && (at(Demo) == 0xff || console_.sound.songState())) {
                ++at(CharAction);
                seq(0x84);
            }
            return;
        case 3:
            if (at(CharPosn) != 0x4c)
                return;
            if (at(0x7e04c3) == 0) {
                at(0x7e04c4) = 0x7f;
                at(0x7e04c3) = 5;
            } else if (at(0x7e04c3) == 1) {
                at(CharAction) = 0xff;
                ++at(0x7e0544);
                console_.fadeOut(3);   // 01:9f09
            }
            return;
        default:
            return;
        }
    }
    // (level 0x14, 02:c046: the princess's room after the last level)
}

// 01:e3ac: in level 15's room 0x12, the loose floors of the middle row shake
void Play::shakeRoomFloors()
{
    if (at(Level) != 0x0e || at(VisScrn) != 0x12)
        return;
    at(0x7e04cf) = 0x12;
    at(0x7e04ce) = 1;
    for (int x = 9; x >= 0; --x) {
        at(0x7e04cd) = uint8_t(x);
        if (objectAt(0x12, 10 + x) == 2)
            shakeFloor((~(random() & 0x0f)) & 0xff);
    }
}

// 01:8bb1: ID 0x18
void Play::guard18()
{
    if (at(CharFace) == 0x7f)
        return;
    if (at(CharAction) == 1) {
        if (at(CharPosn) == 5) {
            jumpSeq(0x69);
            animChar();
            return;
        }
        if (at(CharBlockY) == 0) {
            if (at(CharX) >= 0xa6)
                return;
            jumpSeq(0x83);
            animChar();
            return;
        }
    }
    if (at(CharX) < 0x3a)
        noGuard();
}

// 01:859b: the opponent fallen off the room's bottom: the skeleton lands
// on the room below's first place of kind... object 0x28, the others die
void Play::fellOff()
{
    if (at(0x7e047a) == 0x7f || at(0x7e0479) < 0xdf)
        return;
    const int id = at(0x7e0484);
    auto dies = [&]() {
        guardDies();
        at(GuardPlace + at(VisScrn)) = 0xff;
        at(0x7e047a) = 0x7f;
        at(0x7e050b) = 0;
        at(0x7e050c) = 0xff;
    };
    if (id == 1) {
        if (at(0x7e047d) == 4) {
            loadShad();
            noGuard();
            saveShad();
        }
        return;
    }
    if (id != 4) {
        dies();
        return;
    }
    sound(0x27);
    at(GuardPlace + at(VisScrn)) = 0xff;
    loadShad();
    jumpSeq(0x3f);
    saveShad();
    const int below = rdLink(at(0x7e0482), 3);
    at(0x7e0482) = uint8_t(below);
    int place = -1;
    for (int y = 0x1d; y >= 0; --y)
        if (objectAt(below, y) == 0x28) {
            place = y;
            break;
        }
    if (place < 0) {
        dies();
        return;
    }
    at(0x7e047b) = uint8_t(place % 10);
    at(0x7e047c) = uint8_t(place / 10);
    int x = columnX(place % 10) + 7;
    if (!(at(0x7e047a) & 0x80))
        x += 7;
    at(0x7e0478) = uint8_t(x);
    at(0x7e0486) = 0xff;
    storeGuard();
}

// 01:f8cc: after the merge, its countdown; level 13's scene clock while
// the prince walks right in room 0x10 (at 0x32 Jaffar comes, 01:d190)
void Play::sceneTurn()
{
    const int c = at(0x7e051b);
    if (c && !(c & 0x80)) {
        --at(0x7e051b);
        if (at(0x7e051b) == 0)
            --at(0x7e051b);
    }
    if (at(Level) != 0x0c || at(0x7e0472) != 0x10 || at(Script) == 0)
        return;
    const int bx = at(0x7e046b);
    if ((bx & 0x80) || bx == 0 || (at(0x7e046a) & 0x80))
        return;
    if (at(Script) > 0x32)
        return;
    if (at(Script) == 0x32)
        jaffarComes();
    ++at(Script);
}

// 01:d190: level 13: Jaffar at the room's top right and the third one
// (ID 0x18), the prince still
void Play::jaffarComes()
{
    music(console_.rom().song(0x21), 1);
    freezeKid(true);
    loadKid();
    at(CharID) = 6;
    at(CharX) = 0xc7;
    at(CharBlockY) = 0;
    at(CharY) = console_.rom().byte(kFloorY);
    at(CharFace) = 0xff;
    at(CharLife) = 0xff;
    at(0x7e050b) = 1;
    at(CharAction) = 0;
    at(GuardKind) = 0x10;
    jumpSeq(0x60);
    animChar();
    saveShad();
    loadKid();
    at(CharID) = 0x18;
    at(CharX) = 0xc8;
    at(CharBlockY) = 0;
    at(CharY) = console_.rom().byte(kFloorY);
    at(CharFace) = 0x7f;
    at(CharLife) = 0x7f;
    at(0x7e050b) = 1;
    jumpSeq(0x69);
    animChar();
    for (uint32_t k = 0; k < 16; ++k)   // 01:b5a1: the third character
        at(0x7e04a3 + k) = at(CharPosn + k);
}

// 01:f907: frame 0xa7 sounds (the prince's 0x11, the opponent's 0x12)
void Play::loudFrames()
{
    if (at(0x7e0467) == 0xa7)
        sound(0x11);
    else if (at(0x7e0477) == 0xa7)
        sound(0x12);
}

void Play::mirrorChar()
{
    // $04eb: the mirror's middle; $04ec: how far in front of it he is
    const int middle = (columnX(at(CharBlockX)) + 8) & 0xff;
    int distance = getDist();
    if (!(at(CharFace) & 0x80))
        distance = ((distance ^ 0xff) + 0x0e) & 0xff;
    at(0x7e04eb) = uint8_t(middle);
    at(0x7e04ec) = uint8_t(distance - 2);
    at(CharX) = uint8_t(middle * 2 - at(CharX));
    at(CharFace) = uint8_t(~at(CharFace));
}

void Play::mirrorJump()
{
    loadKid();
    getFrameInfo();
    if (at(0x7e0521) != 0xff)
        return;
    mirrorChar();
    at(0x7e0521) = 0;
    at(CharX) = uint8_t(at(0x7e0468) + 7);
    at(CharID) = 1;
    at(0x7e062b) = 5;   // the shadow's drawings
    sound(0x16);
    saveShad();
    // The shadow takes the prince's strength; he keeps 1; the screen flashes
    at(0x7e050d) = at(0x7e050b) = at(0x7e050a);
    at(0x7e0508) = 1;
    at(0x7e04c4) = 0x2f;
    at(0x7e04c3) = 5;
}

void Play::drawReflection()
{
    loadKid();
    getFrameInfo();
    if (getUnderFt().object != 0x08)
        return;
    mirrorChar();
    if (at(0x7e04ec) & 0x80)
        return;
    setupChar();
    // (only above the floor's line: the mirror's height)
    if (console_.rom().byte(0x01ecf4 + uint32_t(int8_t(at(CharBlockY)) + 1)) >= at(0x7e049a))
        return;
    at(0x7e025b) = at(0x7e0266);
    at(0x7e025a) = 1;
    at(0x7e0258) = 4;
    drawCharBody(false);
}

// 01:8b57: the opponent's program, by his ID
void Play::guardProg()
{
    guardNone();
    const int id = at(CharID);
    if (id == 0) {
        guardMind();
        return;
    }
    if (at(BlockTimer))
        --at(BlockTimer);
    if (at(StrikeTimer))
        --at(StrikeTimer);
    if (at(RefracTimer))
        --at(RefracTimer);
    switch (id) {
    case 0x18: guard18(); return;
    case 4:
        at(CharSword) = 2;   // 01:8d08
        guardMind();
        return;
    case 6: case 8: guardScene(); return;
    case 7: guardSkeleton(); return;
    case 9: guardDropping(); return;
    default:
        if (id < 2)
            guardShadow();
        else
            guardMind();
        return;
    }
}

// 01:cda6: the skeleton (ID 4) lying in its bones (posture 0xb9) gets up:
// on level 3 when the prince is in column 2 or 3 (in room 0x0d only once
// the exit is open), on the others at once
void Play::skeletonWake()
{
    if (at(0x7e047a) == 0x7f || at(0x7e0484) != 4)
        return;
    if (at(0x7e0579) == 2) {
        if (at(0x7e0482) == 0x0d && at(ExitOpen) == 0)
            return;
        if (at(0x7e046b) != 2 && at(0x7e046b) != 3)
            return;
    }
    if (at(0x7e0477) != 0xb9)
        return;
    loadShad();
    jumpSeq(0x58);
    animChar();
    at(CharLife) = 0xff;
    at(0x7e0520) = 0;
    at(0x7e04dd) = 0;
    at(CharXVel) = 0;
    at(CharYVel) = 0;
    at(CharSword) = 2;
    saveShad();
}

// --- 02:ad21: level 19's room 7, guards dropping one after another ---------
// $09ee the wave (1-6), $09ef the trapdoor's opening (0-3), $09f0 the step
// (1 opening, 2 the guard in and closing, 3 the end), $09f1 the wait after
// a guard's death, $09f2 his palette to send

namespace {
constexpr uint32_t Wave = 0x7e09ee, Trapdoor = 0x7e09ef, WaveStep = 0x7e09f0;
constexpr uint32_t WaveWait = 0x7e09f1, WavePalette = 0x7e09f2;
constexpr uint32_t kWaveKinds = 0x02af09;     // the guard of each wave (ff: none)
constexpr uint32_t kTrapdoorSpots = 0x02b12b; // 4 x (map address, 3 blocks)

// 02:c2f2: a posture of the dead
bool deadPosture(int posn)
{
    return posn == 0xb0 || posn == 0xb1 || posn == 0xb2 || posn == 0xb8 || posn == 0xb9 || posn == 0xba;
}
} // namespace

void Play::waveRoom()
{
    const int level = at(0x7e0579);
    if (level == 0x14) {
        // 02:ad31: the opponent lying dead and the prince standing: the level
        // before
        if (!(at(0x7e0486) & 0x80) && at(0x7e0477) == 0xb9 && at(kKid) == 0x0f && at(0x7e0544) == level)
            at(0x7e0544) = uint8_t(level - 1);
        return;
    }
    if (level != 0x12)
        return;
    if (at(VisScrn) != 7) {
        at(Wave) = at(Trapdoor) = at(WaveStep) = 0;
        return;
    }
    waveStart();
    waveSteps();
    waveFall();
}

// 02:ad70: the first wave when the prince stands in the room; the next one
// 0x18 turns after a guard's death
void Play::waveStart()
{
    if (!(at(KidLife) & 0x80))
        return;
    if (at(Wave) == 0) {
        if (at(kKid) == 0x0f && !(at(0x7e0541) & 0x80) && at(WaveStep) == 0) {
            at(WaveStep) = 1;
            at(0x7e0574) = 0;   // 02:c316
        }
        return;
    }
    if (at(WaveStep) != 0 || (at(0x7e0486) & 0x80) || !deadPosture(at(0x7e0477)) || at(Wave) == 6)
        return;
    if (at(WaveWait) == 0) {
        at(WaveWait) = 0x18;
        return;
    }
    if (--at(WaveWait) == 0)
        at(WaveStep) = 1;
}

// 02:adc8
void Play::waveSteps()
{
    const int step = at(WaveStep);
    if (step == 1) {
        // the trapdoor opens; a flash, then the guard drops in
        at(Trapdoor) = uint8_t(std::min(at(Trapdoor) + 1, 3));
        if (at(0x7e04c3) == 0) {
            // 02:ae1c
            ++at(Wave);
            at(0x7e04c4) = at(Wave) < 6 ? 0x7f : 0x6f;
            at(0x7e04c3) = 5;
        } else if (at(0x7e04c3) == 1) {
            at(WaveStep) = 2;
            waveGuard();
        }
    } else if (step == 2) {
        // the trapdoor closes; after the last wave, the prince's end
        if (at(Trapdoor) != 0) {
            --at(Trapdoor);
            return;
        }
        at(WaveStep) = 0;
        if (at(Wave) == 6) {
            at(WaveStep) = 3;
            copyChar(kChar, kKid);
            jumpSeq(0x68);
            at(CharPosn) = 0x66;
            copyChar(kKid, kChar);
        }
    }
}

// 02:ae36: the wave's guard, on the far side from the prince, above
void Play::waveGuard()
{
    at(WaveWait) = 0;
    const int kind = console_.rom().byte(kWaveKinds + at(Wave));
    if (kind & 0x80) {
        at(0x7e047a) = 0x7f;   // no opponent
        return;
    }
    at(GuardKind) = uint8_t(kind);
    at(0x7e0519) = uint8_t(kind);
    at(WavePalette) = 0xff;
    copyChar(kChar, kKid);
    const bool left = (at(CharBlockX) & 0x80) || at(CharBlockX) < 5;
    at(CharBlockX) = left ? 8 : 2;
    at(CharX) = columnX(at(CharBlockX));
    at(CharFace) = left ? 0xff : 0x00;
    at(CharSword) = 2;
    at(CharID) = kind == 1 || kind == 2 ? 4 : kind == 3 ? 3 : 2;
    at(CharY) = uint8_t(at(CharY) - 0x40);
    --at(CharBlockY);
    at(CharXVel) = at(CharYVel) = 0;
    jumpSeq(0x5a);
    at(CharPosn) = 0x9e;
    // 02:c2e5: his strength by skill
    at(0x7e050d) = at(0x7e050b) = console_.rom().byte(0x0180a7 + at(0x7e0519));
    copyChar(0x7e0477, kChar);
}

// 02:aec4: the prince fallen below the room is dropped in again from above
void Play::waveFall()
{
    if (at(0x7e0469) < 0xd0)
        return;
    copyChar(kChar, kKid);
    at(0x7e0508) = 2;
    at(CharBlockX) = 0xfd;
    at(CharX) = console_.rom().byte(0x01ece2);   // 02:c28f: column fd, the index 8 bits
    at(CharBlockY) = 0;
    at(CharY) = uint8_t(console_.rom().byte(kFloorY) - 0x20);
    at(CharXVel) = 0;
    at(CharYVel) = 0x0f;
    jumpSeq(0x0c);
    at(CharPosn) = 0x6a;
    at(CharSword) = 0;
    copyChar(kKid, kChar);
}

// 02:af17: the trapdoor drawn into the front's map (4 spots of 3 x 8 tiles,
// blocks from 7e:b000 without priority), sent each frame; at the end
// (02:b0d7) two rows of the middle layer changed
void Play::drawWaveRoom()
{
    if (at(0x7e0579) != 0x12 || at(VisScrn) != 7 || at(WaveStep) == 0)
        return;
    if (at(WaveStep) == 2 && at(WavePalette)) {
        guardPalette();   // 02:b354
        at(WavePalette) = 0;
    }
    const Rom& rom = console_.rom();
    const int stage = std::min<int>(at(Trapdoor), 2);
    for (uint32_t spot = 0; spot < 4; ++spot) {
        const uint32_t entry = kTrapdoorSpots + spot * 6;
        const uint32_t map = rom.byte(entry) | rom.byte(entry + 1) << 8 | uint32_t(rom.byte(entry + 2)) << 16;
        const uint32_t block = 0x7eb000 + uint32_t(rom.byte(entry + 3 + uint32_t(stage))) * 48;
        for (uint32_t k = 0; k < 24; ++k) {
            const uint32_t to = map + (k / 3) * 0x40 + (k % 3) * 2;
            const uint16_t word = uint16_t((at(block + k * 2) | at(block + k * 2 + 1) << 8) & 0xdfff);
            at(to) = uint8_t(word);
            at(to + 1) = uint8_t(word >> 8);
        }
    }
    console_.copyToVram(0x7ef000, 0x5800, 0x800);
    if (at(WaveStep) == 3) {
        at(WaveStep) = 0;
        for (uint32_t k = 0; k < 0x20; ++k) {
            console_.setRamWord(0x7ee800 + 0x602 + k * 2, 0x1380);
            console_.setRamWord(0x7ee800 + 0x642 + k * 2, 0x1eff);
        }
        console_.copyToVram(0x7ee800, 0x5c00, 0x800);
    }
}

// --- 01:8286 ff: what leaving some rooms does --------------------------------

namespace {
// 01:836d / 01:83ad: the rooms whose leaving is a checkpoint (left, right)
struct Checkpoint { int level, room; };
constexpr Checkpoint kLeftCheckpoints[] = {{0x02, 0x04}, {0x08, 0x13}, {0x0f, 0x11}, {0x11, 0x04}, {0x12, 0x0a}};
constexpr Checkpoint kRightCheckpoints[] = {{0x05, 0x0f}};
} // namespace

// 01:9efa: off the level's side: its short song, and the next level
void Play::leaveLevel()
{
    music(console_.rom().song(0x1c), 5);
    at(0x7e0544) = uint8_t(at(0x7e0579) + 1);
}

// 01:83bd: a checkpoint: the level starts again from here (01:df0b), with
// the strength and time it had
void Play::checkpoint()
{
    at(0x7e0627) = 1;
    at(0x7e051d) = at(0x7e050a);
    for (uint32_t k = 0; k < 3; ++k) {
        at(0x7e0548 + k) = at(0x7e054b + k);
        at(0x7e054e + k) = at(0x7e052d + k);
    }
}

// 01:8349: falling off some rooms' floors
bool Play::fallAllowed()
{
    const int level = at(0x7e0579), room = at(CharScrn);
    if (level == 0x08 && room == 0x0b) {
        leaveLevel();
        return false;
    }
    return !(level == 0x12 && room == 0x07);
}

// 01:82d4, 8452, 836d, 842c, 83ee: leaving to the left; false: he stays
bool Play::leftExitEvents()
{
    const int level = at(0x7e0579), room = at(CharScrn);
    // 01:82d4: off the level (to the next), or level 19's room 7 (the
    // waves' room: pushed back in)
    if ((level == 0x0e && room == 0x12) || (level == 0x0f && room == 0x15) || (level == 0x10 && room == 0x03) ||
        (level == 0x13 && room == 0x04)) {
        leaveLevel();
        return false;
    }
    if (level == 0x12 && room == 0x06) {
        at(CharY) = console_.rom().byte(0x01ed01);
        at(CharBlockY) = 2;
        at(CharX) = uint8_t(at(CharX) - 0x2a);
        at(CharBlockX) = uint8_t(at(CharBlockX) - 3);
        jumpSeq(0x54);
        animChar();
        // 02:ad0b: the room's places of the floors' falls cleared
        for (uint32_t k = 0; k < 10; ++k)
            for (uint32_t row : {0x7e05a5u, 0x7e05b5u, 0x7e05c5u, 0x7e05d5u})
                at(row + k) = 0xf0;
        music(console_.rom().song(0x1e), 0);
        return false;
    }
    // 01:8452: level 5's room 20, the second time
    if (level == 0x04 && room == 0x13 && at(0x7e04c1) == 1) {
        ++at(0x7e04c1);
        music(console_.rom().song(0x19), 0);
    }
    for (const auto& c : kLeftCheckpoints)
        if (level == c.level && room == c.room)
            checkpoint();
    // 01:842c: level 20's room 3, Jaffar alive and time left
    if (level == 0x13 && room == 0x02 && at(0x7e04b5) == 0) {
        timeLeft();
        if (at(0x7e0527) | at(0x7e0529))
            music(console_.rom().song(0x1e), 2);
    }
    // 01:83ee: level 15's room 24, the first time: he stands, a gate opens
    if (level == 0x0e && room == 0x17 && at(0x7e04c1) == 0) {
        jumpSeq(1);
        animChar();
        at(CharY) = console_.rom().byte(kFloorY + at(CharBlockY));
        music(console_.rom().song(0x1e), 1);
        at(0x7e06b7) = 0x11;
        at(0x7e0697) = 0x13;
        at(0x7e06d7) = 3;
        addTrans();
    }
    return true;
}

// 01:83ad: leaving to the right
void Play::rightExitEvents()
{
    const int level = at(0x7e0579), room = at(CharScrn);
    for (const auto& c : kRightCheckpoints)
        if (level == c.level && room == c.room)
            checkpoint();
}

// 01:df0b: where some levels start: from their checkpoint ($0627, the
// start place changed, then 01:e01b startkid as always), or, back in level
// 20 with Jaffar dead and in his throne room (level 0x14), only the
// prince's floor and room set (true: no startkid)
bool Play::levelStartSpecial()
{
    if (at(0x7e0456) == 0xff) {
        // 01:e0c6: played by itself (the ending's journey): the start's
        // place, the way he faces and his strength from tables
        const uint32_t level = at(0x7e0579);
        at(kStartScrn + 2) = console_.rom().byte(0x01e0ff + level);
        at(kStartScrn) = console_.rom().byte(0x01e113 + level);
        at(kStartScrn + 1) = console_.rom().byte(0x01e127 + level);
        at(0x7e051d) = console_.rom().byte(0x01e13b + level);
        if (level == 0x02 || level == 0x04 || level == 0x0e) {
            at(0x7e04c1) = 1;
            // 01:e396: in level 5, room 0x0f's place 5 an open gate (8)
            if (level == 0x04)
                setPlace(0x0f, 5, 1, 8);
        }
        return false;
    }
    const int level = at(0x7e0579);
    auto start = [&](int room, int place, int face) {
        if (!at(0x7e0627))
            return;
        at(kStartScrn) = uint8_t(room);
        at(kStartScrn + 1) = uint8_t(place);
        at(kStartScrn + 2) = uint8_t(face);
    };
    switch (level) {
    case 0x14:
        // (started straight here, for the tests: no prince yet, so first
        // the usual start)
        if (at(0x7e0471) == 0)
            startKid();
        at(0x7e046c) = at(0x7e047c) = 2;
        at(0x7e0469) = at(0x7e0479) = console_.rom().byte(0x01ed01);
        at(0x7e0472) = 0;
        return true;
    case 0x13:
        if (!at(0x7e04b5))
            return false;
        at(0x7e046c) = 1;
        at(0x7e0469) = console_.rom().byte(0x01ed00);
        at(0x7e0472) = 4;
        return true;
    case 0x12: start(0x09, 0x10, 0xff); return false;
    case 0x11: start(0x08, 0x1c, 0xff); return false;
    case 0x0f: start(0x16, 0x13, 0x00); return false;
    case 0x08: start(0x0f, 0x13, 0x00); return false;
    case 0x05: start(0x10, 0x14, 0xff); return false;
    case 0x02:
        // (and 01:e00d: the room's place 4 of row 0 changed, 01:bcc2: not
        // done yet)
        start(0x0a, 0x09, 0x00);
        return false;
    default:
        return false;
    }
}

} // namespace pop1snes

