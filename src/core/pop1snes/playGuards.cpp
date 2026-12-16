// The prince's opponent (Apple II: the "shadow" character, Shad at $0477):
// the guard of each room taken from the level's tables when the room is
// shown and put back when the prince leaves, his palette, his turn and his
// sprite.

#include "core/pop1snes/level.h"
#include "core/pop1snes/play.h"
#include "core/pop1snes/playRam.h"

namespace pop1snes {

using namespace playRam;

namespace {
// 7f:f110: the level's guards, one entry a room (after 4 bytes of the start)
constexpr uint32_t GuardPlace = 0x7ff114;    // place (0x1e or more: none)
constexpr uint32_t GuardType = 0x7ff12c;     // kind + 2, bit 7 the facing
constexpr uint32_t GuardSkill = 0x7ff144;
constexpr uint32_t GuardX = 0x7ff15c;
constexpr uint32_t GuardSeqLo = 0x7ff174, GuardSeqHi = 0x7ff18c;   // a sequence kept (0: none)
constexpr uint32_t kShad = 0x7e0477, kOp = 0x7e0487;
constexpr uint32_t ShadFace = 0x7e047a, ShadID = 0x7e0484, ShadLife = 0x7e0486, ShadScrn = 0x7e0482;
constexpr uint32_t GuardKind = 0x7e062b;     // the guard's kind: his drawings and palette
constexpr uint32_t Skill = 0x7e0519;
constexpr uint32_t kStrengths = 0x0180a7;    // 01:8b4a: a guard's strength by kind
constexpr uint32_t kGuardPalettes = 0x00f5a0;
}

void Play::copyChar(uint32_t to, uint32_t from)
{
    for (uint32_t k = 0; k < 16; ++k)
        at(to + k) = at(from + k);
}

// 01:b5ad / 01:b5bf: the prince with his opponent as the other one ($0487)
void Play::loadKidWithOp()
{
    copyChar(kChar, kKid);
    copyChar(kOp, kShad);
}

void Play::saveKidWithOp()
{
    copyChar(kKid, kChar);
    copyChar(kShad, kOp);
}

// 01:b57d / 01:b589 / 01:b5d1 / 01:b5e3: the opponent
void Play::loadShad()
{
    copyChar(kChar, kShad);
}

void Play::saveShad()
{
    copyChar(kShad, kChar);
}

void Play::loadShadWithOp()
{
    copyChar(kChar, kShad);
    copyChar(kOp, kKid);
}

void Play::saveShadWithOp()
{
    copyChar(kShad, kChar);
    copyChar(kKid, kOp);
}

// 01:8472: the character into the room on one side (0 left, 1 right, 2 up,
// 3 down; 4 and 5 down to the left and right; 0x7e and 0x7f the warps)
void Play::moveToRoom(int direction)
{
    auto move = [&](int d) {
        at(CharScrn) = uint8_t(rdLink(at(CharScrn), d));
        if (d == 0) {
            at(CharX) = uint8_t(at(CharX) + 0x8c);
            at(CharBlockX) = uint8_t(at(CharBlockX) + 10);
        } else if (d == 1) {
            at(CharX) = uint8_t(at(CharX) - 0x8c);
            at(CharBlockX) = uint8_t(at(CharBlockX) - 10);
        } else if (d == 2) {
            at(CharBlockY) = uint8_t(at(CharBlockY) + 3);
            at(CharY) = uint8_t(at(CharY) + 0xc0);
        } else {
            at(CharBlockY) = uint8_t(at(CharBlockY) - 3);
            at(CharY) = uint8_t(at(CharY) - 0xc0);
        }
    };
    if (direction == 0x7e) {
        // 01:856d: to room 0x11's second column, upper floor, standing
        at(CharScrn) = 0x11;
        at(CharFace) = 0xff;
        at(CharBlockX) = 1;
        at(CharX) = uint8_t(columnX(1) + 7);
        at(CharBlockY) = 1;
        at(CharY) = console_.rom().byte(kFloorY + 1);
        jumpSeq(2);
        animChar();
    } else if (direction == 0x7f) {
        // 01:8519: to the other place of the level with the object 0x23 and
        // the modifier of the place in front of the character
        const int column = (at(CharBlockX) + 1) & 0xff;
        const int row = at(CharBlockY);
        const int key = at(0x7fe093 + uint32_t((row * 16 + column) & 0xff));
        // 01:b623: the place's number in the room (0x1e: outside it)
        int place = column;
        if (!(row & 0x80))
            place = (row >= 3 || column >= 10) ? 0x1e : console_.rom().byte(0x01ea90 + uint32_t(row)) + column;
        at(0x7e04cd) = uint8_t(place);
        at(0x7e04ce) = uint8_t(row);
        // 00:ee57: the first such place in the level that is not this one
        for (int room = 0, index = 0; room < 0x18; ++room) {
            bool found = false;
            for (int p = 0; p < 30; ++p, ++index) {
                if (at(levelData::kObjectOf + at(levelData::kTiles + uint32_t(index))) != 0x23
                    || at(levelData::kModifiers + uint32_t(index)) != key)
                    continue;
                if (at(CharScrn) != room || place != p) {
                    at(CharScrn) = uint8_t(room);
                    at(CharBlockX) = uint8_t(p);
                    found = true;
                    break;
                }
            }
            if (found)
                break;
        }
        // 01:b6df: the place's row and column
        at(CharBlockY) = uint8_t(at(CharBlockX) / 10);
        at(CharBlockX) = uint8_t(at(CharBlockX) % 10);
        at(CharX) = uint8_t(columnX(at(CharBlockX)) + 7);
        at(CharY) = console_.rom().byte(kFloorY + at(CharBlockY));
        at(CharFace) = 0xff;
        jumpSeq(0x8c);
        animChar();
    } else if (direction == 4) {
        move(0);
        move(3);
    } else if (direction == 5) {
        move(1);
        move(3);
    } else if (direction >= 0 && direction < 4) {
        move(direction);
    }
}

// 01:e16c: at the level's start, each guard's x from his column
void Play::placeGuards()
{
    for (uint32_t room = 0; room < 0x18; ++room) {
        const int place = at(GuardPlace + room);
        if (place >= 0x1e)
            continue;
        at(GuardX + room) = uint8_t(columnX(place % 10) + 0x0e);
        at(GuardSeqHi + room) = 0;
    }
}

// 01:92d5: no opponent
void Play::noGuard()
{
    at(CharFace) = 0x7f;
    at(CharAction) = 0;
    at(CharLife) = 0;
    at(0x7e050c) = uint8_t(-at(0x7e050b));
}

// 01:813f (cutcheck's end): the prince went into another room; his
// opponent follows him (01:92ea) or stays and is kept in the level (01:9334)
void Play::guardAfterCut(int direction)
{
    if (at(ShadFace) == 0x7f)
        return;
    at(0x7e04a3) = 0;
    const int id = at(ShadID);
    bool follow = false;
    if (id == 7) {
        follow = true;
    } else if (id == 1 && at(0x7e0579) != 0x0e) {
        follow = false;
    } else {
        const int kidScrn = at(0x7e0472);
        bool chase;
        if (at(GuardPlace + uint32_t(kidScrn)) >= 0x1e)
            chase = !(at(ShadLife) & 0x80) || at(0x7e0485) == 2;
        else
            chase = at(GuardSeqHi + uint32_t(kidScrn)) != 0 && at(0x7e0485) == 2;
        if (chase) {
            switch (direction) {
            case 0: follow = at(0x7e0478) < 0x5b; break;
            case 1: follow = at(0x7e0478) >= 0xa5; break;
            case 2: follow = (at(0x7e047c) & 0x80) != 0; break;
            case 3: follow = at(0x7e047c) >= 3; break;
            default: break;
            }
        }
    }
    if (follow) {
        // 01:92ea: after the prince, out of the level's tables
        at(GuardPlace + uint32_t(at(0x7e0472))) = 0xff;
        at(GuardPlace + uint32_t(at(ShadScrn))) = 0xff;
        loadShad();
        moveToRoom(direction);
        if (at(CharID) == 7) {
            if (direction == 0) {
                if (at(CharX) >= 0xe2 || at(CharX) < 0x8c)
                    at(CharX) = 0xe2;
            } else if (at(CharX) < 0x1e || at(CharX) >= 0x74) {
                at(CharX) = 0x1e;
            }
        }
        saveShad();
        return;
    }
    storeGuard();
}

// 01:9334: the opponent back into the level's tables, where he is
void Play::storeGuard()
{
    if (at(ShadFace) == 0x7f)
        return;
    const int id = at(ShadID);
    if (id == 1 || id == 6 || id == 8 || id == 0x18)
        return;
    const uint32_t scrn = at(ShadScrn);
    const int row = at(0x7e047c);
    at(GuardPlace + scrn) = uint8_t((row & 0x80) ? 0 : row < 3 ? row * 10 : 0x1e);
    at(GuardX + scrn) = at(0x7e0478);
    at(ShadFace) &= 0x80;
    at(GuardType + scrn) = uint8_t(((at(GuardKind) + 2) & 0xff) | at(ShadFace));
    at(GuardSkill + scrn) = at(Skill);
    if (id != 4 && !(at(ShadLife) & 0x80)) {
        at(GuardSeqHi + scrn) = 0;
    } else {
        at(GuardSeqLo + scrn) = at(0x7e0480);
        at(GuardSeqHi + scrn) = at(0x7e0481);
    }
    at(ShadFace) = 0x7f;
    at(0x7e050b) = 0;
}

// 01:8a23: a guard's kind to the character's ID
void Play::guardId(int kind)
{
    int id = 2;
    switch (kind) {
    case 1: case 2: id = 4; break;
    case 3: id = 3; break;
    case 4: id = 9; break;
    case 6: id = 1; break;
    case 0x0f: id = 7; break;
    case 5: case 0x0d: case 0x0e: id = 0x0a; break;
    default: break;
    }
    at(CharID) = uint8_t(id);
}

// 01:8a72: the guard's sequence: the one kept, or his first
void Play::guardSequence(uint32_t scrn)
{
    if (at(GuardSeqHi + scrn) != 0) {
        at(CharSeq + 1) = at(GuardSeqHi + scrn);
        at(CharSeq) = at(GuardSeqLo + scrn);
        return;
    }
    at(CharSword) = 0;
    const int id = at(CharID);
    int sequence = 0x4d;   // ready
    if (id == 1) {
        sequence = 2;
    } else if (id == 4) {
        at(CharSword) = 2;
        sequence = 0x73;
    } else if (id == 7) {
        skeletonStart();   // 01:8ad0
        sequence = 0x7a;
    } else if (id == 9) {
        if (at(CharBlockY) == 0) {
            guardStill();   // 01:8b2d
            music(console_.rom().song(0x19), 0);
            sequence = 0x87;
        }
    } else if (id == 0x0a) {
        if (at(0x7e0510) == 0) {   // 01:8b3a: the song of the strong ones, once
            ++at(0x7e0510);
            music(console_.rom().song(0x21), 0);
        }
    }
    jumpSeq(sequence);
}

// 01:89f8: 0 alive, 1 dead on the floor, 2 gone
int Play::guardState()
{
    const int posn = at(CharPosn);
    if (posn == 0 && at(CharID) == 7)
        return 2;
    if (at(CharID) == 4)
        return 0;
    return (posn == 0xb9 || posn == 0xb1 || posn == 0xb2) ? 1 : 0;
}

// 01:877a: the room shown has a guard (or one in the rooms beside it near
// its edge, 01:8842 and 01:891e): he becomes the opponent
void Play::setupGuard()
{
    const uint32_t vis = at(VisScrn);
    uint32_t from = vis;
    int place = at(GuardPlace + vis);
    int x;
    bool neighbour = false;
    if (place < 0x1e) {
        x = at(GuardX + vis) ? at(GuardX + vis) : 0x4f;
    } else {
        const uint32_t left = at(0x7e0566), right = at(0x7e0567);
        if (left < 0x18 && at(GuardX + left) >= 0xaa && at(GuardPlace + left) < 0x1e) {
            from = left;
            x = (at(GuardX + left) - 0x8c) & 0xff;
        } else if (right < 0x18 && at(GuardX + right) < 0x56 && at(GuardPlace + right) < 0x1e) {
            from = right;
            x = (at(GuardX + right) + 0x8c) & 0xff;
        } else {
            return;
        }
        place = at(GuardPlace + from);
        neighbour = true;
    }
    at(CharScrn) = uint8_t(vis);
    at(CharBlockY) = uint8_t(place / 10);
    at(CharY) = console_.rom().byte(kFloorY + uint32_t(place / 10));
    at(CharX) = uint8_t(x);
    at(CharBlockX) = uint8_t(blockOfX(x));
    const int type = at(GuardType + from);
    at(CharFace) = (type & 0x80) ? 0xff : 0;
    const int kind = (type - 2) & 0x7f;
    guardId(kind);
    guardSequence(from);
    animChar();
    const int state = guardState();
    if (state == 0) {
        at(CharLife) = 0xff;
        at(0x7e0520) = at(0x7e04dd) = at(0x7e04b8) = 0;
        at(Skill) = uint8_t(kind < 0x13 ? kind : 8);
        // 01:8b4a: his strength
        at(0x7e050d) = at(0x7e050b) = console_.rom().byte(kStrengths + at(Skill));
    } else {
        if (state == 2)
            noGuard();
        at(CharLife) = 1;
        at(0x7e050b) = 0;
    }
    at(CharXVel) = at(CharYVel) = 0;
    at(CharAction) = 1;
    if (at(CharID) == 4 && at(CharPosn) == 0xb9)
        at(CharAction) = 0xff;
    at(GuardKind) = uint8_t(kind);
    if (neighbour)
        at(GuardPlace + from) = 0xff;
    saveShad();
}

// 00:f47e (from 01:c4b8): the guard's palette in a free sprite palette
void Play::guardPalette()
{
    const int level = at(0x7e0579), room = at(VisScrn);
    // 00:f5b3: the shadow's rooms of levels 5 and 7
    if ((level == 4 && room == 0x0f) || (level == 6 && room == 0x10))
        at(GuardKind) = 6;
    const int kind = at(GuardKind);
    if (at(0x7e0267) & 0x80)
        at(0x7e0267) = 5;
    if (kind != 0xff) {
        const int index = (level == 9 && kind >= 1 && kind < 4) ? 0x12 : kind;
        console_.paletteRow(0x10 | (8 + at(0x7e0267)), console_.rom().byte(kGuardPalettes + uint32_t(index)));
    }
    // 00:f4d9: the shadow (kind 6) see-through: the sprites added to the
    // backgrounds behind them; level 20's room 6 its own way; else no maths
    util::SnesPpu& ppu = console_.ppu;
    if ((level == 4 && room == 0x0f) || kind == 6) {
        ppu.writeRegister(0x212c, 0x17);
        ppu.writeRegister(0x212d, 0x07);
        ppu.writeRegister(0x2130, 0x02);
        ppu.writeRegister(0x2131, 0x10);
    } else if (level == 0x13 && room == 6) {
        ppu.writeRegister(0x212c, 0x17);
        ppu.writeRegister(0x212d, 0x15);
        ppu.writeRegister(0x2130, 0x02);
        ppu.writeRegister(0x2131, 0x02);
    } else {
        ppu.writeRegister(0x212c, 0x17);
        ppu.writeRegister(0x212d, 0x00);
        ppu.writeRegister(0x2130, 0x02);
        ppu.writeRegister(0x2131, 0x00);
    }
    // 00:f5e4: level 13's room 0x10, the third character's palette
    if (level == 0x0c && room == 0x10) {
        at(GuardKind) = 0x10;
        if (at(0x7e026b) & 0x80)
            at(0x7e026b) = 6;
        console_.paletteRow(0x10 | (8 + at(0x7e026b)), 0x11);
    } else {
        at(0x7e026b) = 0xff;
    }
    // 00:f63e: level 17's room 2, palette $026e (row 0x19)
    if (level == 0x10 && room == 2) {
        if (at(0x7e026e) & 0x80)
            at(0x7e026e) = 7;
        console_.paletteRow(0x10 | (8 + at(0x7e026e)), 0x19);
    }
    // 00:f66a: level 20's room 6, palette $0270 (row 0x1a), and what flies
    // across it (02:c3c3)
    if (level == 0x13 && room == 6) {
        if (at(0x7e0270) & 0x80)
            at(0x7e0270) = 7;
        console_.paletteRow(0x10 | (8 + at(0x7e0270)), 0x1a);
        startEffects();
    }
}

// 01:f12d DoShad: the opponent's turn
void Play::doShad()
{
    rocksTurn();   // 02:bed6
    if (at(ShadFace) == 0x7f)
        return;
    loadShadWithOp();
    rereadBlocks();
    unholy();
    shadCtrl();
    if (at(CharScrn) == at(VisScrn)) {
        animChar();
        if (at(CharX) >= 0x17 && at(CharX) < 0xe8) {
            gravity();
            addFall();
            setupChar();
            rereadBlocks();
            getEdges();
            enemyColl();
            checkFloor();
            checkPress();
            checkSpikes();
            checkImpale();
            checkSlice2();
        }
    }
    saveShad();
}

// 01:f17f: level 13's third character (in $04a3) moves in room 0x10
void Play::doThird()
{
    if (at(0x7e0579) != 0x0c)
        return;
    if (at(VisScrn) != 0x10) {
        at(0x7e04a3) = 0;
        return;
    }
    if (at(0x7e04a6) == 0x7f)
        return;
    copyChar(kChar, 0x7e04a3);
    rereadBlocks();
    shadCtrl();
    if (at(CharScrn) == at(VisScrn)) {
        animChar();
        gravity();
        addFall();
        setupChar();
        rereadBlocks();
        getEdges();
        if (at(CharAction) == 4)
            checkFloor();
        checkPress();
    }
    copyChar(0x7e04a3, kChar);
}

// 01:f5e6: the third character's sprite (no sword), at depth 0
void Play::drawThird()
{
    if (at(0x7e0579) != 0x0c)
        return;
    at(0x7e025b) = at(0x7e026b);
    at(0x7e0258) = 0;
    copyChar(kChar, 0x7e04a3);
    if (at(CharFace) == 0x7f || at(CharPosn) == 0 || (at(0x7e026b) & 0x80))
        return;
    drawChar(false);
}

// 01:f4d9: is the prince drawn in front of his opponent? (behind him
// unless a gate or the jaws are between them)
bool Play::kidDrawnInFront()
{
    if (!(at(KidLife) & 0x80))
        return true;
    const int kidX = at(0x7e046b);
    if (kidX & 0x80)
        return false;
    if (at(ShadFace) == 0x7f)
        return true;
    if (at(0x7e047c) != at(KidBlockY))
        return false;
    const int shadX = at(0x7e047b);
    if (((shadX + 1) & 0xff) == kidX) {
        const Block b = rdBlock(at(ShadScrn), int8_t(shadX), at(0x7e047c));
        return b.object == 6 || b.object == 0x18;
    }
    if (((shadX + 2) & 0xff) == kidX) {
        const Block b = rdBlock(at(ShadScrn), int8_t(shadX + 2), at(0x7e047c));
        return b.object == 0x0c || b.object == 0x0d;
    }
    return false;
}

// 01:f5a5: the opponent's sprite
void Play::drawShad()
{
    loadShad();
    if (at(CharPosn) == 0 || at(CharScrn) >= 0x18 || at(CharScrn) != at(VisScrn) || at(CharFace) == 0x7f)
        return;
    at(0x7e025b) = at(0x7e0267);
    drawChar();
    if (at(0x7e050c) & 0x80)   // 01:f5dd: hurt this turn
        drawHit();
}

} // namespace pop1snes
