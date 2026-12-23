// Sword fights (see play.h): the guards' minds (OVL1 036adc and OVL10),
// what the keys do with the sword drawn (OVL1 0397ba), the strikes, the
// parries and the hits (OVL1 0370f8, 036b72). Only the guards that fight as
// men (charids 2, 3, 5 and 9) and the prince for now: the other kinds' and
// the areas' own come with them, and where the original calls their code, a
// comment says so.

#include "core/pop2dos/play.h"

#include <cstdlib>

namespace pop2dos {

namespace {

// The guard's skill: the byte +4 of its record (the tables of OVL10)
constexpr int kStrikeChance = 0x1bb6;      // a strike at a guard on guard
constexpr int kRestrikeChance = 0x1bce;    // a strike after his parry
constexpr int kBlockChance = 0x1be6;       // a parry
constexpr int kImpBlockChance = 0x1bfe;    // a parry soon after another
constexpr int kAdvanceChance = 0x1c16;     // a step forward
constexpr int kRefractTimer = 0x13d0;      // the frames without striking after a hit

bool inRange(int value, int low, int high) { return value >= low && value <= high; }

// The frames of someone on guard with the sword drawn
bool onGuard(int frame) { return frame == 0x9e || frame == 0xaa || frame == 0xab; }

} // namespace

// ---- the guard presses keys (OVL10 03e492-03e4d2) ----

void Play::guardForward() { controlX_ = -1; ctrlForward_ = -1; }
void Play::guardBackward() { ctrlBackward_ = -1; controlX_ = 1; }
void Play::guardUp() { controlY_ = -1; ctrlUp_ = -1; }
void Play::guardShift(int value) { controlShift_ = int8_t(value); ctrlShift_ = int8_t(value); }

int Play::guardSkill() const
{
    Play& self = const_cast<Play&>(*this);
    const int at = self.guardEntry(char_.slot, char_.room);
    return at != 0 ? self.view_.level().at(at + 4) : 0;
}

bool Play::chance(int table)
{
    // rand(255) against the guard's skill's chance
    return random(0xff) < program_->word(table + guardSkill() * 2);
}

int Play::oppDistance()
{
    // 12dc:1c78: how far the opponent is in front (999: not in reach)
    if (opp_.hitPoints == 0 || char_.room != opp_.room || char_.currRow != opp_.currRow || opp_.direction == 0x56)
        return 999;
    int distance = opp_.x - char_.x;
    if (char_.direction != 0)
        distance = -distance;
    if (distance >= 0 && char_.direction != opp_.direction)
        return distance + 0xd;
    return distance;
}

void Play::fightDistances(int& close, int& far)
{
    // OVL1 037376: the distances of the fight for Char (too close below
    // `close`, out of reach from `far`)
    close = 0;
    far = -1;
    if (char_.charid == 0 || char_.charid == 1) {
        // (the other kinds' come with them)
        close = 0x13;
        far = 0x2e;
        if (opp_.kind23 == 0) {
            close += 0xe;
            far += 0xe;
        }
        if (opp_.charid == 4)
            far += 2;
        if (swordKind_ == 2)
            far -= 5;
        return;
    }
    if (char_.direction == opp_.direction) {
        if (opp_.sword == 1) {
            close = 0x22;
            far = 0x39;
        } else {
            close = 0x16;
            far = 0x2a;
        }
        return;
    }
    close = 0x13;
    far = char_.charid == 4 ? 0x30 : 0x2e;
}

int Play::findOpponent(int side)
{
    // OVL1 035a98: the nearest one alive of the prince's room that can
    // fight him (side 1: either; -1: on his left; 0: on his right)
    if (kid_.room == 0)
        return -1;
    int best = -1;
    const int count = guardCount(kid_.room);
    for (int i = 0; i < count && i < 5; ++i) {
        const Character& guard = slots_[size_t(i)];
        const int at = guardEntry(i, drawnRoom_);
        const int dy = std::abs(guard.y - kid_.y);
        int dx = -1;
        const bool canFight = guard.alive < 0 && guard.charid != 11 &&
                              ((guard.charid != 7 && guard.charid != 8) ||
                               (at != 0 && view_.level().at(at + 0x11) != 2));
        int distance = dy;
        if (canFight) {
            if (side == 1) {
                dx = std::abs(guard.x - kid_.x);
            } else if (side == -1 && guard.x <= kid_.x) {
                dx = kid_.x - guard.x;
            } else if (side == 0 && guard.x > kid_.x) {
                dx = guard.x - kid_.x;
            } else {
                distance = -1;
            }
            if (dx < 0 && distance >= 0)
                dx = 0;
        } else {
            distance = -1;
        }
        if (distance < 0 || dx < 0)
            continue;
        if (best != -1) {
            const Character& other = slots_[size_t(best)];
            const int otherDx = std::abs(other.x - kid_.x);
            const int otherDy = std::abs(other.y - kid_.y);
            const int rows = std::abs(distance - otherDy);
            if ((rows < 0x2b || otherDy <= distance) && (rows > 0x29 || otherDx <= dx))
                continue;
        }
        best = i;
    }
    return best;
}

// ---- who sees whom (1e78:0ff0) ----

void Play::guardsSeeKid()
{
    // Each one of the prince's room: 0 he does not see him, 1 something
    // between them, 2 he sees him (not his opponent), 3 he faces him
    if (kid_.room == 0 || kid_.room != drawnRoom_)
        return;
    const int kidFrame = kid_.frame;
    const int right = findOpponent(0);
    const int left = findOpponent(-1);
    const int count = guardCount(kid_.room);
    for (int i = 0; i < count; ++i) {
        char_ = slots_[size_t(i)];
        if (kidFrame == 0 || inRange(kidFrame, 0xd9, 0xe1) || kid_.alive >= 0 || char_.alive >= 0 ||
            char_.direction == 0x56 ||
            (char_.currRow != kid_.currRow && char_.charid != 7 && char_.charid != 8) ||
            (char_.charid == 11 && char_.special == 6) ||
            (kid_.charid == 1 && view_.level().area() == Area(2))) {
            char_.kind23 = 0;
        } else {
            char_.kind23 = 3;
            int high = kid_.currCol;
            int low = char_.currCol;
            if (high < low)
                std::swap(high, low);
            if (getTile(kid_.room, high, kid_.currRow) == 4)
                --high;
            if (low < high) {
                while (low <= high && char_.kind23 == 3) {
                    const uint8_t type = getTile(kid_.room, low, kid_.currRow);
                    if (!tileIsWallLike(type) ||
                        (char_.charid == 11 && type == 7 && (currModifier_ & 0x80) != 0)) {
                        if ((type == 4 && (currModifier_ & 0xff) < 0x70) ||
                            (tileIsLoose(type) && char_.charid != 10) ||
                            (tileIsOpen(type) && char_.charid != 10 && char_.charid != 7 && char_.charid != 8))
                            char_.kind23 = 1;
                    } else {
                        char_.kind23 = 0;
                    }
                    ++low;
                }
            }
            if (char_.kind23 == 3 && char_.charid != 11) {
                if (left == i || right == i) {
                    if (char_.charid == 10)
                        char_.sword = 1;
                } else {
                    char_.kind23 = 2;
                }
            }
        }
        slots_[size_t(i)] = char_;
    }
    char_ = kid_;
}

// ---- the guard's mind ----

void Play::guardMind()
{
    // 355a:1474: by its kind (the men's: OVL1 036adc; the others' come with
    // them). Its timers first.
    if (strikeTimer_ != 0)
        --strikeTimer_;
    if (advanceTimer_ != 0)
        --advanceTimer_;
    if (refractTimer_ != 0)
        --refractTimer_;
    const int charid = char_.charid;
    // 036a52: the kinds' table (CS:14b8): the ruins' heads and snakes
    // (OVL9)
    if (charid == 7 || charid == 8) {
        headMind();
        return;
    }
    if (charid == 11) {
        snakeMind();
        return;
    }
    // 2bda:0694: Jaffar and his images, in the final level
    if (charid == 6) {
        if (view_.level().area() == Area::Final)
            jaffarMind();
        return;
    }
    // 351b:1918: a shadow, in level 13's room 4 (2fcd:0078)
    if (charid == 1) {
        if (inFlameRoom(char_.room))
            flameShadowMind();
        return;
    }
    if ((charid == 4 || charid == 10) && specialMind())
        return;
    if (charid != 2 && charid != 3 && charid != 5 && charid != 9 && charid != 4 && charid != 10)
        return;
    // 036adc
    if (char_.alive >= 0 || char_.hitPoints == 0 || char_.hitPoints + char_.deltaHitPoints == 0)
        return;
    if (char_.sword == 0) {
        if (char_.frame < 0xba || char_.frame > 0xd4)
            guardInactive();
        else
            guardAlert();
        if (isLooseShaken_ && guardCount(char_.room) - char_.slot == 1) {
            isLooseShaken_ = false;
            return;
        }
    } else if (kid_.special != 0xd) {
        guardActive();
    } else if (view_.level().at(0x4414) != 0 && char_.seqStarted != 0x6e) {
        seqtblOffsetChar(0x6e);
    }
}

void Play::guardInactive()
{
    // OVL10 03e872: the sword put away, not standing on watch
    if (opp_.alive >= 0)
        return;
    const int distance = oppDistance();
    if (char_.currRow == opp_.currRow && distance < 0 && distance > -0x13) {
        if (char_.kind23 < 2 || char_.frame != 0xa6)
            return;
    } else if (isLooseShaken_) {
        if (distance >= 0)
            return;
        if (distance < -4) {
            // OVL10 03e4b2: down
            ctrlDown_ = -1;
            controlY_ = 1;
        }
        return;
    } else if (distance < 0 || char_.kind23 == 0) {
        return;
    }
    // OVL10 03e4c8: down and forward (the sword drawn, 12dc:1c2e)
    ctrlDown_ = -1;
    guardForward();
}

void Play::guardAlert()
{
    // OVL10 03e8cc: standing on watch (frames 0xba-0xd4)
    const int frame = char_.frame;
    if ((frame < 0xc2 || frame > 199 || (frame & 1) == 0) && frame != 0xd4) {
        // walking on its rounds: a gap in front, perhaps jumped
        if (char_.byte38 >= 1 && (frame == 0xc0 || frame == 0xc4))
            guardJumpGap();
        return;
    }
    // the nearest one behind him (none: the original reads the slot before
    // the first, the prince's x)
    const int opponent = findOpponent(char_.direction == 0 ? -1 : 0);
    int otherDistance = 0x79;
    if (opponent == -1)
        otherDistance = std::abs(char_.x - kid_.x);
    else if (opponent != char_.slot)
        otherDistance = std::abs(char_.x - slots_[size_t(opponent)].x);
    const uint8_t front = getTileInfrontofChar(1);
    const int frontModifier = currModifier_;
    int kidDistance = std::abs(char_.x - kid_.x);
    const int kidFrame = kid_.frame;
    const bool kidMoving = (kidFrame != 0 && kidFrame <= 0xe) || inRange(kidFrame, 0x31, 0x38) ||
                           inRange(kidFrame, 0x22, 0x2c);
    if (kidMoving) {
        if (char_.direction == kid_.direction)
            kidDistance += 0x20;
        else
            kidDistance -= 0x20;
    } else if (kid_.sword != 1) {
        kidDistance += 0x20;
    }
    const int at = guardEntry(char_.slot, char_.room);
    const int entryRow = at != 0 ? int8_t(view_.level().at(at + 0x15)) : -100;
    int seq = -1;
    auto keepWatch = [&]() {
        char_.kind23 = 0;
        seq = 0x65;
    };
    const bool sameRow = char_.currRow == kid_.currRow || entryRow == kid_.currRow;
    if (sameRow && isStandable(frontModifier, front)) {
        const int oppFrame = opp_.frame;
        const bool oppMoving = (oppFrame != 0 && oppFrame <= 0xe) || inRange(oppFrame, 0x31, 0x38) ||
                               inRange(oppFrame, 0x22, 0x2c);
        if ((char_.currRow == kid_.currRow &&
             (char_.direction != opp_.direction || !oppMoving || opp_.action == 7) &&
             (otherDistance < 0x79 || kidDistance < 0x79)) ||
            (char_.direction == -1 && char_.currCol < kid_.currCol) ||
            (char_.direction == 0 && kid_.currCol < char_.currCol)) {
            char_.kind23 = 2;
            seq = 0x65;
        } else if (kid_.alive >= 0 || kid_.special == 0xd) {
            keepWatch();
        }
        // (else 03f688: level 4's own rooms, with them)
    } else {
        const int edge = distanceToEdgeWeight();
        if (!sameRow || (char_.byte38 > 0 && edge < 0x1b) || char_.byte38 < 1 || front == 4)
            keepWatch();
    }
    if (seq != -1) {
        seqtblOffsetChar(seq);
        if (char_.frame == 0xd4 && !isStandable(currModifier_, getTileBehindChar()))
            char_.x = int16_t(charDxForward(8));
    }
}

void Play::guardJumpGap()
{
    // OVL10 03eaf8: open tiles in front: up to 3 jumped (a running jump,
    // 100), 4 sometimes (by its skill to jump, +38), 4 or 5 if its record
    // says it goes to another row; else it turns back to its watch
    const uint8_t first = getTileInfrontofChar(1);
    const uint8_t second = getTileInfrontofChar(2);
    if (!tileIsOpen(second))
        return;
    int start = 1;
    uint8_t type = first;
    if (!tileIsOpen(first)) {
        start = 2;
        type = second;
    }
    int open = 0;
    while (tileIsOpen(type) && open < 5) {
        ++open;
        type = getTile(char_.room, char_.currCol + frontDir() * (open + start), char_.currRow);
    }
    bool jump = true;
    if (open > 3 && !(open == 4 && random(char_.byte38 - 1) == 0) &&
        (char_.room != 13 || number_ != 13 || kid_.special == 0xd)) {
        const int at = guardEntry(char_.slot, char_.room);
        if (at == 0 || int8_t(view_.level().at(at + 0x15)) == char_.currRow)
            jump = false;
    }
    if (!jump || !runJump(100)) {
        seqtblOffsetChar(0x65);
        char_.kind23 = 2;
    }
}

void Play::guardActive()
{
    // OVL10 03ec04: the sword drawn (03ed80 is never reached: its test asks
    // for kind23 1 and 2 at once)
    const int frame = char_.frame;
    if (frame == 0xa6 || frame < 0x96)
        return;
    if (char_.kind23 == 0) {
        if (bumpedInFight_) {
            // (03e6ce: after bumping into a wall in a fight, with them)
        } else if (char_.charid != 4) {
            // OVL10 03e4be: down and back (the sword put away)
            ctrlDown_ = -1;
            guardBackward();
        }
        return;
    }
    const int oppFrame = opp_.frame;
    const int distance = oppDistance();
    if (distance > 0x1a && oppFrame >= 0x66 && oppFrame < 0x76 && opp_.action == 5)
        return;
    int close = 0, far = 0;
    fightDistances(close, far);
    if (distance < far + 0xc) {
        if (distance < close) {
            // too close: back if he can, else forward (at the end of level
            // 5's bridge, forward)
            if (onBridgeRooms() && bridgeHoldsGuard()) {
                guardForward();
                return;
            }
            const uint8_t behind = getTileBehindChar();
            if (isStandable(currModifier_, behind) && distance > 0)
                guardBackward();
            else
                guardForward();
            return;
        }
        guardInReach(distance);
        return;
    }
    if (refractTimer_ != 0)
        return;
    if (char_.direction == opp_.direction) {
        guardAdvance2();
        return;
    }
    if (oppFrame >= 7 && oppFrame < 0xf) {
        if (distance < 0x47)
            guardShift(-2);
        return;
    }
    if (oppFrame >= 0x22 && oppFrame < 0x2c) {
        if (distance < 0x5e)
            guardShift(-2);
        return;
    }
    guardAdvance2();
}

void Play::guardInReach(int distance)
{
    // OVL10 03e7f0
    if (opp_.sword == 1 && char_.direction != opp_.direction) {
        guardFight(distance);
        return;
    }
    if (refractTimer_ != 0)
        return;
    // (closer than the far distance: a strike; Ghidra swaps the two here)
    int close = 0, far = 0;
    fightDistances(close, far);
    if (distance < far) {
        guardShift(-2);
        return;
    }
    guardForward();
}

void Play::guardFight(int distance)
{
    // OVL10 03f0d2: both with swords, face to face
    int close = 0, far = 0;
    fightDistances(close, far);
    if (distance < close || distance >= far || (onBridgeRooms() && bridgeHoldsGuard())) {
        guardAdvance();
        return;
    }
    guardBlock();
    if (refractTimer_ == 0)
        guardStrike();
}

void Play::guardAdvance()
{
    // OVL10 03f13a (on level 5's bridge: towards its middle, and at its
    // end always)
    if (onBridgeRooms() && bridgeHoldsGuard()) {
        guardForward();
        return;
    }
    if (guardSkill() != 0 && advanceTimer_ != 0)
        return;
    if (onBridgeRooms() && !bridgeLetsAdvance())
        return;
    if (chance(kAdvanceChance))
        guardForward();
}

void Play::guardAdvance2()
{
    // OVL10 03eff0: no floor in front: back; the prince running away
    // behind him: the sword put away; else perhaps a step forward
    const uint8_t front1 = getTileInfrontofChar(1);
    const uint8_t front2 = getTileInfrontofChar(2);
    if (tileIsOpen(front1) && tileIsOpen(front2)) {
        if (!onBridgeRooms() || !bridgeHoldsGuard())
            guardBackward();
        return;
    }
    const int oppFrame = opp_.frame;
    const bool oppMoving = (oppFrame != 0 && oppFrame < 0xf) || inRange(oppFrame, 0x31, 0x38) ||
                           inRange(oppFrame, 0x22, 0x2c);
    if (char_.direction == opp_.direction && oppMoving && opp_.action != 7 && char_.byte38 != 0) {
        // OVL10 03e56e
        seqtblOffsetChar(char_.charid == 4 ? 0x66 : 0x54);
        char_.sword = 0;
        char_.kind23 = 0;
        return;
    }
    guardAdvance();
}

void Play::guardBlock()
{
    // OVL10 03f1da: a parry when the opponent strikes
    const int oppFrame = opp_.frame;
    if (char_.charid == 10 || (oppFrame != 0x98 && oppFrame != 0x99 && oppFrame != 0xa2))
        return;
    if (chance(strikeTimer_ == 0 ? kBlockChance : kImpBlockChance))
        guardUp();
}

void Play::guardStrike()
{
    // OVL10 03f254
    const int oppFrame = opp_.frame;
    if (oppFrame == 0xa9 || oppFrame == 0x97)
        return;
    const bool afterParry = char_.charid != 7 && char_.charid != 8 &&
                            (char_.frame == 0xa1 || char_.frame == 0x96);
    if (chance(afterParry ? kRestrikeChance : kStrikeChance))
        guardShift(-2);
}

// ---- the keys with the sword (OVL1) ----

void Play::drawSword()
{
    // OVL1 039534
    ctrlForward_ = int8_t(releaseArrows());
    ctrlShift_ = 2;
    char_.sword = 1;
    int seq = -1;
    if (char_.charid == 0 || char_.charid == 1)
        seq = kidDrawSword();
    else if (char_.charid != 7 && char_.charid != 8)
        seq = 0x5a;
    if (seq != -1)
        seqtblOffsetChar(seq);
}

int Play::kidDrawSword()
{
    // OVL1 039594: sequence 0x37 if there is room, the prince moved away
    // from the edge behind him, or from a temple's sliding wall in front
    // (1b52:14fc). Not in level 14's rooms 1 and 2; there the prince's
    // flame, in rooms 7-8, throws fire instead (3d56:068a), its sword its
    // body's
    const bool final12 = number_ == 14 && (char_.room == 1 || char_.room == 2);
    if (!inRange(char_.frame, 0xf6, 0x105) && !final12 && char_.charid == 1 &&
        (char_.room == 7 || char_.room == 8) && view_.level().area() == Area::Final) {
        const int seq = flameSword();
        char_.sword = slots_[size_t(bodySlot() < 5 ? bodySlot() : 4)].sword;
        if (char_.sword != -1)
            char_.sword = 0;
        return seq;
    }
    if (!inRange(char_.frame, 0xf6, 0x105) && !final12) {
        int shift = -1;
        int wall = wallNearChar();
        if (wall != 0 && std::abs(xToCol(wall) - char_.currCol) > 1)
            wall = 0;
        const bool wallInFront = wall != 0 && ((char_.direction == -1 && char_.x >= wall) ||
                                               (char_.direction == 0 && char_.x <= wall));
        const uint8_t here = char_.direction == 0 ? getTileAtChar() : 0;
        if (here == 4 && gateClosed()) {
            shift = -0x20;
        } else if (wallInFront) {
            const int gap = std::abs(wall - char_.x) - distanceToEdgeWeight();
            shift = (gap == -1 ? -2 : gap) - 4;
        } else {
            const uint8_t front = getTileInfrontofChar(1);
            if (!tileIsFloor(front) || front == 0xb || (front == 4 && gateClosed()))
                shift = 0;
        }
        if (shift == -1) {
            sound(0x13);
            return 0x37;
        }
        const uint8_t behind = getTileBehindChar();
        if (tileIsFloor(behind) && behind != 0xb && !(behind == 4 && gateClosed()) &&
            (wall == 0 || wallInFront) && char_.special != 4) {
            const int edge = distanceToEdgeWeight() + shift;
            if (char_.direction == 0 && edge < 0x15)
                char_.x = int16_t(charDxForward(edge - 0x15));
            else if (char_.direction == -1 && edge <= 0xe)
                char_.x = int16_t(charDxForward(edge - 0xf));
            sound(0x13);
            return 0x37;
        }
    }
    if (char_.sword != -1)
        char_.sword = 0;
    return -1;
}

bool Play::gateClosed()
{
    // OVL1 03a786: the gate looked at low enough to stop Char
    const int low = currModifier_ & 0xff;
    if (view_.level().area() == Area(1))
        return (low & 0x1f) < 0x13;
    if (char_.charid == 1)
        return false;
    int height = char_.rect[2] - char_.rect[0];
    if (char_.charid == 7)
        height += 0x1a;
    else if (char_.charid == 8)
        height += 0x13;
    return (low >> 2) + 6 < height + 7;
}

void Play::controlOthers()
{
    // 12dc:1c2e: the guards on watch: down and forward, the sword; down
    // alone, back to watching
    if (char_.frame != 0xa6 || ctrlDown_ >= 0)
        return;
    if (ctrlForward_ < 0) {
        if (!isStandable(currModifier_, getTileBehindChar()))
            char_.x = int16_t(charDxForward(5));
        drawSword();
        return;
    }
    ctrlDown_ = 1;
    seqtblOffsetChar(0x50);
}

void Play::controlWithSword()
{
    // OVL1 0397ba: the sword drawn
    if (char_.slot == 10) {
        kid_ = char_;
        int opponent = -1;
        if (char_.opponent != -1 && char_.opponent < guardCount(char_.room) && char_.hitPoints > 0)
            opponent = char_.opponent;
        if (opponent == -1) {
            opponent = findOpponent(1);
            if (opponent == -1)
                opponent = 0;
            else
                char_.opponent = int8_t(opponent);
        }
        opp_ = slots_[size_t(opponent)];
    }
    if (char_.action > 1)
        return;
    if (char_.hitPoints <= std::abs(char_.deltaHitPoints))
        return;
    bool keys = true;
    const uint8_t here = getTileAtChar();
    if (here == 0xb || here == 0xf || opp_.kind23 >= 2) {
        const int distance = oppDistance();
        if (distance < -10 || distance > 0xcf) {
            if (distance >= 0)
                goto turnKey;
            if (distance > -5 || (distance > -0x1f && (opp_.charid == 7 || opp_.charid == 8))) {
                swordKeys();
            } else if (char_.charid != 11) {
                if ((char_.slot == 10 && !autoTurn_) || opp_.charid == 6 ||
                    (onBridgeRooms() && bridgeHoldsGuard()))
                    swordKeys();
                else
                    turnInFight();
            }
        } else {
            swordKeys();
        }
        keys = false;
    }
turnKey:
    if (char_.slot == 10 && ctrlBackward_ < 0 && (ctrlShift_ == -1 || ctrlShift_ == 1) &&
        (number_ != 5 || char_.room != 10 || bridgeState_ < 1)) {
        // Shift and back: turned round to the one behind
        turnInFight();
        ctrlShift_ = 2;
        ctrlBackward_ = int8_t(releaseArrows());
        autoTurn_ = !autoTurn_;
        char_.opponent = int8_t(findOpponent(char_.direction == 0 ? -1 : 0));
        return;
    }
    if (keys) {
        if (char_.slot == 10 && ctrlDown_ < 0) {
            sheatheSword();
            return;
        }
        swordKeys();
    }
}

void Play::swordKeys()
{
    // OVL1 039a76 (the flying ones' 3e49:0d5a: with them)
    if (char_.charid == 7 || char_.charid == 8)
        return;
    const int frame = char_.frame;
    if (frame == 0xa1 && ctrlShift_ >= 0) {
        seqtblOffsetChar(0x39);
        return;
    }
    if (ctrlShift_ == -2) {
        if (char_.charid == 0 || char_.charid == 1)
            advanceTimer_ = 0xf;
        strike();
        return;
    }
    if (ctrlDown_ < 0) {
        if (onGuard(frame))
            sheatheSword();
    } else if (ctrlUp_ < 0) {
        parry();
    } else if (ctrlForward_ < 0) {
        advance();
    } else if (ctrlBackward_ < 0 && ctrlShift_ == 0) {
        retreat();
    }
}

void Play::strike()
{
    // OVL1 039c72
    if (char_.charid == 7 || char_.charid == 8)
        return;
    const int frame = char_.frame;
    int seq = -1;
    if (onGuard(frame) || frame == 0x9d || frame == 0xa5) {
        if (char_.charid == 0 || char_.charid == 1)
            seq = opp_.charid == 11 ? 0x60 : 0x4b;
        else if (char_.charid == 10)
            seq = 0x6d;
        else
            seq = 0x3a;
    } else if (frame == 0x96 || frame == 0xa1) {
        seq = 0x42;
    }
    if (seq == -1)
        return;
    seqtblOffsetChar(seq);
    ctrlShift_ = 2;
    releaseArrows();
}

void Play::parry()
{
    // OVL1 039cfe
    if (char_.charid == 7 || char_.charid == 8)
        return;
    const int oppFrame = opp_.frame;
    const int frame = char_.frame;
    int seq = 0x3e;
    bool now = false;
    if (onGuard(frame) || frame == 0xa8 || frame == 0xa5) {
        if (char_.charid == 0 || char_.charid == 1) {
            if (oppFrame == 0xa8)
                seq = -1;
            else if (oppFrame == 0x99)
                now = true;
        } else if (oppDistance() < 0x33) {
            if (oppFrame != 0x98)
                seq = -1;
        } else {
            retreat();
            seq = -1;
        }
    } else if (frame == 0xa7) {
        seq = 0x3d;
    } else {
        seq = -1;
    }
    if (seq == -1)
        return;
    ctrlUp_ = 1;
    seqtblOffsetChar(seq);
    if (now)
        playSeq();
}

void Play::advance()
{
    // OVL1 0394d6
    if (char_.charid == 7 || char_.charid == 8 || char_.charid == 11 || !onGuard(char_.frame))
        return;
    if (char_.charid == 0 || char_.charid == 1)
        seqtblOffsetChar(0x38);
    else
        seqtblOffsetChar(char_.charid == 10 ? 0x6c : 0x56);
    ctrlForward_ = int8_t(releaseArrows());
}

void Play::retreat()
{
    // OVL1 03948c
    if (char_.charid == 7 || char_.charid == 8 || char_.charid == 11 || !onGuard(char_.frame))
        return;
    seqtblOffsetChar(char_.charid == 10 ? 0x68 : 0x39);
    ctrlBackward_ = int8_t(releaseArrows());
}

void Play::sheatheSword()
{
    // OVL1 039b2a
    char_.sword = 0;
    ctrlDown_ = int8_t(releaseArrows());
    if (char_.charid == 0 || char_.charid == 1) {
        refractTimer_ = 9;
        seqtblOffsetChar(someoneSeesKid() ? 0x5d : 0x5c);
    } else {
        seqtblOffsetChar(char_.charid == 10 ? 0x5a : 0x4d);
    }
}

bool Play::someoneSeesKid()
{
    // OVL1 039994: one alive of his room sees him
    if (kid_.special == 0xd || kid_.charid == 1 || kid_.action == 3 || kid_.action == 4 || isDeadFrame(kid_.frame))
        return false;
    const int count = guardCount(kid_.room);
    for (int i = 0; i < count; ++i) {
        const Character& guard = slots_[size_t(i)];
        if (guard.alive < 0 && guard.kind23 > 0 && guard.charid != 11)
            return true;   // (the flying ones' own test: with them)
    }
    return false;
}

void Play::turnInFight()
{
    // OVL1 039b76 (charid 10's own: with them). A head turns with 0x9c
    // (not while turning, waiting, or biting him)
    if (char_.charid == 7 || char_.charid == 8) {
        if (char_.seqStarted != 0x9c && char_.seqStarted != 0xa6 && !headBiting())
            seqtblOffsetChar(0x9c);
        return;
    }
    if (char_.charid == 0 || char_.charid == 1) {
        // 039be0: turned round, moved off the edge
        int shift = -1;
        uint8_t front = getTileInfrontofChar(1);
        if (!tileIsFloor(front) || (front == 4 && gateClosed())) {
            shift = 0;
        } else {
            front = getTileInfrontofChar(2);
            if (!tileIsFloor(front) || (front == 4 && gateClosed()))
                shift = 0x20;
        }
        if (char_.seqStarted == 0x5e)
            shift += 0x12;
        if (shift != -1) {
            const int edge = distanceToEdgeWeight();
            if (edge + shift < 0x38)
                char_.x = int16_t(charDxForward(edge + shift - 0x38));
        }
        seqtblOffsetChar(0x7f);
        return;
    }
    if (char_.charid == 10 && char_.frame > 0xd4 && char_.frame < 0xda)
        return;
    seqtblOffsetChar(0x3c);
}

// ---- strikes and hits ----

bool Play::isStriking(int frame, int charid) const
{
    // OVL1 0374e2: the frames of a strike (the other kinds' too)
    if (charid == 7 || charid == 8)
        return (frame > 0xa4 && frame < 0xa8) || frame == 0xb5;
    if (charid == 10)
        return frame == 0xdf || frame == 0xe0;
    if (charid == 11)
        return char_.seqStarted == 0xad && (frame == 0x112 || frame == 0x118);
    if (frame == 0x99 || frame == 0x9a)
        return true;
    return charid == 0 && (frame == 0xf4 || frame == 0xf5);
}

bool Play::isHitFrame(int frame, int charid) const
{
    // OVL1 037578: the frame the strike reaches
    if (charid == 10)
        return frame == 0xe0;
    if (charid == 11)
        return char_.seqStarted == 0xad && frame == 0x118;
    if (frame == 0x9a)
        return true;
    return charid == 0 && frame == 0xf5;
}

void Play::checkStrike()
{
    // OVL1 037160: Char strikes his opponent: parried or a hit (opp's
    // action 99); a stroke that hits nothing whistles (sound 0xd)
    if (char_.sword != 1 || char_.currRow != opp_.currRow)
        return;
    const bool flying = char_.charid == 7 || char_.charid == 8 || opp_.charid == 7 || opp_.charid == 8;
    if (std::abs(char_.y - opp_.y) > 6 && !flying)
        return;
    if (!isStriking(char_.frame, char_.charid))
        return;
    if (opp_.alive >= 0 || opp_.charid == 10 || opp_.charid == 1 || opp_.action == 8 || opp_.seqStarted == 0x6e)
        return;
    if (char_.charid == 1 && opp_.charid == 0)
        return;
    const int distance = oppDistance();
    const int reach = char_.charid == 7 || char_.charid == 8 ? 0x1c : 0x2c;
    if (char_.direction == opp_.direction || distance < 0 || distance > reach || opp_.charid == 7 ||
        opp_.charid == 8 || opp_.charid == 11 || char_.charid == 11 || (opp_.frame != 0xa1 && opp_.frame != 0x96)) {
        if (!isHitFrame(char_.frame, char_.charid)) {
            // a head bites when its sequence says (special 1)
            if ((char_.charid == 7 || char_.charid == 8) && char_.special == 1 && strikeTimer_ == 0)
                opp_.action = 99;
        } else if (distance >= 0 && distance <= reach) {
            opp_.action = 99;
            if (char_.charid == 0)
                char_.opponent = opp_.slot;
        }
    } else {
        // Parried: he bounces back
        opp_.frame = 0xa1;
        if (char_.charid == 0) {
            char_.opponent = opp_.slot;
        } else {
            opp_.opponent = char_.slot;
            strikeTimer_ = 4;
        }
        // the heads (3e49:06ac) and the flames (3e49:1580) are hurt by it
        int seq = 0x45;
        if (char_.charid == 7 || char_.charid == 8)
            seq = headParried();
        else if (char_.charid == 10)
            seq = flameParried();
        if (seq != -1)
            seqtblOffsetChar(seq);
        playSeq();
    }
    if (isHitFrame(char_.frame, char_.charid) && (opp_.frame != 0xa1 || opp_.charid == 7 || opp_.charid == 8) &&
        opp_.action != 99)
        sound(char_.charid == 10 ? 0xc1 : 0xd);
}

void Play::checkStrikes()
{
    // OVL1 0370f8: each one of the room against the prince and the prince
    // against each one
    if (kid_.frame == 0 || inRange(kid_.frame, 0xdb, 0xe4))
        return;
    const int count = guardCount(drawnRoom_);
    for (int i = 0; i < count; ++i) {
        // 12dc:0878: the guard, the prince his opponent
        char_ = slots_[size_t(i)];
        opp_ = kid_;
        checkStrike();
        // 12dc:089a
        slots_[size_t(i)] = char_;
        kid_ = opp_;
        // 12dc:080a: the prince, the guard his opponent
        char_ = kid_;
        opp_ = slots_[size_t(i)];
        checkStrike();
        // 12dc:0840
        kid_ = char_;
        slots_[size_t(i)] = opp_;
    }
    char_ = kid_;
}

void Play::checkHits()
{
    // OVL1 036b72: those hit (action 99) take it
    const int count = guardCount(drawnRoom_);
    for (int i = 0; i < count; ++i) {
        if (slots_[size_t(i)].action != 99)
            continue;
        char_ = slots_[size_t(i)];
        opp_ = kid_;
        if (opp_.action == 99)
            opp_.action = 1;
        takeHit();
        refractTimer_ = program_->word(kRefractTimer + guardSkill() * 2);
        slots_[size_t(i)] = char_;
        kid_ = opp_;
    }
    if (kid_.action == 99) {
        int striker = 0;
        for (; striker < count; ++striker) {
            const Character& guard = slots_[size_t(striker)];
            if (guard.charid == 7 || guard.charid == 8) {
                if (guard.frame == 0xa7 || guard.frame == 0xb5)
                    break;
            } else {
                char_ = guard;
                if (isHitFrame(guard.frame, guard.charid))
                    break;
            }
        }
        if (striker < count) {
            char_ = kid_;
            opp_ = slots_[size_t(striker)];
            takeHit();
            kid_ = char_;
            slots_[size_t(striker)] = opp_;
        }
    }
    char_ = kid_;
}

void Play::takeHit()
{
    // OVL1 036c5a: Char is hit (the flying ones' and the others' own come
    // with them)
    if (char_.alive >= 0)
        return;
    bool dies = false;
    if (char_.sword == -1 || char_.seqStarted == 10 || char_.seqStarted == 0x10 || char_.seqStarted == 0x1c ||
        char_.seqStarted == 0xe) {
        // not on guard: killed
        takeHp(100);
        dieBySword();
        dies = true;
    } else {
        int damage = 1;
        int seq = 0x99;
        if (char_.charid == 7 || char_.charid == 8) {
            // a head: one less with the strong sword (DS:5cba 2); still
            // strong, it may fly away (3e49:0f24)
            damage = swordKind_ == 2 ? 1 : 2;
            if (damage < char_.hitPoints)
                headFlee();
        } else if (char_.charid == 11 || opp_.charid == 11) {
            damage = 100;
        } else {
            damage = char_.charid == 6 || opp_.charid == 6 ? 100 : 1;
            seq = char_.direction == opp_.direction ? 0x5e : 0x4a;
            if (opp_.charid == 7 || opp_.charid == 8) {
                // bitten by a head: off guard, pushed back (0x2d); on guard
                // (or in a frame of flag 0x40), crouched (frames 0xf6-0x105)
                // he is pushed out of a wall
                const bool guarded = char_.sword == 1 || (program_->byte(-0x2940 + char_.frame * 7 + 6) & 0x40) != 0;
                if (!guarded) {
                    seq = 0x2d;
                } else if (char_.frame > 0xf5 && char_.frame < 0x106) {
                    int push = 0;
                    if (tileIsWallLike(getTileBehindChar()))
                        push = 0x10;
                    else if (tileIsWallLike(getTileInfrontofChar(1)))
                        push = -0x10;
                    if (push != 0)
                        char_.x = int16_t(charDxForward(push));
                }
            }
            if (char_.charid == 0 && seq != 0x2d)
                char_.sword = 1;
        }
        if (takeHp(damage) || char_.charid == 11) {
            dies = true;
        } else {
            seqtblOffsetChar(seq);
        }
    }
    if (dies) {
        // dead: falls if there is no floor here (or behind, near the edge)
        loadFrame();
        const int edge = distanceToEdgeWeight();
        bool falls = tileIsOpen(getTileAtChar());
        if (!falls)
            falls = tileIsOpen(getTileBehindChar()) && edge > 3;
        if (falls && char_.charid != 7 && char_.charid != 8 && char_.charid != 11 && char_.charid != 6) {
            const int shift = char_.currCol != tileCol_ ? edge - 0x28 : edge - 8;
            char_.x = int16_t(charDxForward(shift));
            loadFramDetCol();
            ++char_.currRow;
            seqtblOffsetChar(0x51);
            hitSound();
            playSeq();
            return;
        }
        dieBySword();
    }
    setCharY();
    char_.fallY = 0;
    hitSound();
    playSeq();
    if (char_.seqStarted == 0x55) {
        loadFramDetCol();
        const uint8_t here = getTileAtChar();
        if (tileIsOpen(here) || tileIsLoose(here)) {
            char_.x = int16_t(charDxForward(-0x18));
            loadFramDetCol();
        }
        deadBodyPlace();
    }
}

void Play::hitSound()
{
    // OVL1 036e76: the cry of the one hit, by who he is (none against the
    // flying ones and charid 11)
    if (opp_.charid == 7 || opp_.charid == 8 || opp_.charid == 11)
        return;
    int n = 0x15;
    if (char_.charid == 0)
        n = opp_.charid == 10 ? 0xc2 : 0xe;
    else if (char_.charid == 4)
        n = 0x48;
    else if (char_.charid == 7 || char_.charid == 8)
        n = 0x56;
    else if (char_.charid == 11)
        n = 0x46;
    sound(n);
}

void Play::dieBySword()
{
    // OVL1 036f24: Char falls dead (the prince's kind of death for the
    // music, DS:5cb8, comes with the music; 3e49:00fc's falls, with them)
    char_.kind23 = 0;
    char_.repeat = 1;
    int seq = 0x55;
    if (char_.charid == 0 && inRange(char_.frame, 0xf6, 0x105))
        seq = 0x62;
    if (char_.charid != 0 && fallsBackDead()) {
        // 351b:1e8c: a guard falls back (off the roof, or away from one
        // already lying there)
        seq = 0xb9;
        char_.x = int16_t(charDxForward(-8));
    }
    // (351b:1e7d: killed by an image of Jaffar, the others fly up)
    if (opp_.charid == 6)
        imagesLeave();
    if (opp_.charid == 0 || opp_.charid == 1) {
        // the prince looks for another opponent (12dc:089a first: this one
        // back in its slot)
        if (char_.slot >= 0 && char_.slot < 5)
            slots_[size_t(char_.slot)] = char_;
        kid_ = opp_;
        opp_.opponent = int8_t(findOpponent(opp_.direction));
    }
    seqtblOffsetChar(seq);
}

bool Play::fallsBackDead()
{
    // 3e49:00fc (OVL10; the ruins' overlay has another function there): on
    // the rooftops, in the harbour or with a drop behind him while he looks
    // left; else, in a room where more guards come (a record with bit 7 of
    // +9), at random the more dead ones there are, or if one lies dead on
    // his tile; not with his back to his opponent nor at some tiles
    const Area area = view_.level().area();
    if (area != Area::Caverns && area != Area::Temple && area != Area::Rooftops && area != Area::Final)
        return false;
    if (area == Area::Rooftops &&
        (char_.room == 0x13 || char_.room == 0x10 || (tileIsOpen(getTileBehindChar()) && char_.direction == -1)))
        return true;
    if (!roomKeepsComing(char_.room))
        return false;
    // OVL10 03e7a8: the dead ones of the room shown
    const int slotCount = guardCount(drawnRoom_);
    int dead = 0;
    for (int i = 0; i < slotCount && i < int(slots_.size()); ++i)
        if (slots_[size_t(i)].alive >= 0)
            ++dead;
    bool falls = random(3) <= dead;
    if (!falls && dead != 0) {
        const Character self = char_;
        for (int i = 0; i < slotCount && i < int(slots_.size()) && !falls; ++i) {
            if (i == self.slot)
                continue;
            char_ = slots_[size_t(i)];
            falls = char_.currRow == self.currRow && char_.currCol == self.currCol && isDeadFrame(char_.frame);
        }
        char_ = self;
    }
    if (!falls)
        return false;
    const uint8_t here = getTileAtChar();
    const uint8_t behind = getTileBehindChar();
    return !(char_.direction == opp_.direction || here == 3 || here == 8 || here == 4 || behind == 3 || behind == 8);
}

// ---- the sword drawn ----

void Play::drawHitStar(Canvas& canvas)
{
    // 1170:0a8e: the red star where Char is hit: picture 0xda of the
    // prince's set, moved from his place by his frame and kind
    int set = 2;
    int image = 0xda;
    int x = objX_;
    int y = objY_;
    int dx = 0;
    const int frame = char_.frame;
    if (frame == 0xb9 || (frame > 0x69 && frame < 0x6f)) {
        y += 4;
        dx = 0xc;
    } else if (char_.charid == 11) {
        y += 5;
        dx = -8;
        set = 3;
        image = 0x77;
    } else if (char_.charid == 12) {
        y -= 0xb;
        dx = -8;
    } else if (char_.charid == 0) {
        if (opp_.charid == 11 || frame == 0x109) {
            dx = 10;
        } else if (frame == 0x8a || frame == 0x8b || frame == 0x8c) {
            y -= 10;
            dx = -5;
        } else if (frame == 0x152) {
            y -= 0x1e;
            dx = 0x1d;
        } else if (frame == 0x154) {
            y -= 0x1e;
            dx = -0x11;
        } else {
            y -= 0xf;
            dx = 10;
        }
    } else {
        y -= 0xb;
        dx = 7;
    }
    x += objDirection_ != 0 ? -dx : dx;   // (12dc:0390)
    const bool mirrored = objDirection_ == 0;
    const Shape* shape = view_.pictures().sets[size_t(set)].picture(image + 1, mirrored);
    if (!shape)
        return;
    const int left = mirrored ? x - shape->width : x;
    const int top = y - shape->height + 1;
    const Rect rect = {top, left, y + 1, left + shape->width};
    const Rect canvasClip = canvas.clip;
    Rect clip;
    if (intersect(rect, canvasClip, clip)) {
        canvas.clip = clip;
        drawShape(canvas, *shape, top, left, true);
    }
    canvas.clip = canvasClip;
    drawFrontOver(rect);
}

void Play::drawSwordPicture(Canvas& canvas)
{
    // 1170:0c3a: the sword of Char's frame (FRAM 1000 of PRINCE.DAT: its
    // picture of set 0 and where, 4 bytes each), if he holds it
    const int frame = char_.frame;
    const int sword = frameSword_;
    if (sword == 0 || char_.special == 4 || char_.special == 5 || char_.special == 6 || char_.special == 7 ||
        char_.special == 10 || char_.special == 12)
        return;
    if (!(sword < 0x91 || (sword > 199 && sword < 0xfb) || (sword > 0x123 && sword < 0x131)))
        return;
    if (!(char_.charid != 0 || char_.sword != 0 || frame == 0x85 || (frame > 0xe4 && frame < 0xf1) ||
          frame == 0x143 || frame == 0x144))
        return;
    const std::vector<uint8_t>& table = view_.swordFrames();
    const size_t at = size_t(sword) * 4;
    if (at + 4 > table.size())
        return;
    const int image = int16_t(table[at] | table[at + 1] << 8);
    if (image == -1)
        return;
    const int dx = int8_t(table[at + 2]);
    const int dy = int8_t(table[at + 3]);
    const bool mirrored = objDirection_ == 0;
    const int x = objX_ + (objDirection_ != 0 ? -dx : dx);
    const int y = objY_ + dy;
    const Shape* shape = view_.pictures().sets[0].picture(image + 1, mirrored);
    if (!shape)
        return;
    const int left = mirrored ? x - shape->width : x;
    const int top = y - shape->height + 1;
    Rect rect = {top, left, y + 1, left + shape->width};
    clipCharTop(rect);
    const Rect canvasClip = canvas.clip;
    Rect clip;
    if (intersect(rect, canvasClip, clip)) {
        canvas.clip = clip;
        drawShape(canvas, *shape, top, left, true);
    }
    canvas.clip = canvasClip;
    if (char_.action != 9)
        drawFrontOver(rect);
}

} // namespace pop2dos
