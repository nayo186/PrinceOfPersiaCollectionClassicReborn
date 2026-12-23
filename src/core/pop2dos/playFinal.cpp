// Level 14, the last one (overlay 8, the final level's own code, loaded at
// 2bda), and the prince who leaves his body as a flame (OVL1 3763, in
// the temple and in the final level).
//
// - Room 2: walking to the edge of the tower, the scene 5; then he is in
//   room 4 with his sword drawn.
// - Room 3: guards come out of nothing (sequence 0xee) one after the other;
//   dead, some leave a potion where they fell, then they vanish (0xef).
// - Room 6: four images of Jaffar (charid 6) attack him when he comes near;
//   the last one flies up to rooms 7-8.
// - Rooms 7-8: Jaffar goes from pillar to pillar (four, DS:1a2e) and throws
//   fire at the prince when he is on his floor; near him with the sword the
//   prince loses it.
// - Turning round and round (OVL1 0376a8: 4 times his colours change, each
//   further turn costs a hit point) the prince leaves his body at the eighth
//   if he has 5 hit points: he is a flame (charid 1) and his body lies
//   there (a record of kind 10, charid 0). The flame throws fire balls (the
//   sequence 0xf2, its frame 0x119: a moving thing of kind 0xc) for two hit
//   points; a ball meeting Jaffar on his floor kills him, and the level is
//   over when he has fallen (frame 0x15f). Crouching over the body the
//   flame goes back into it.

#include "core/pop2dos/play.h"

#include <cstdlib>

namespace pop2dos {

namespace {
constexpr int kFinalRoom2 = 2, kGhostRoom = 3, kImagesRoom = 6;
// The four pillars of rooms 7-8 (13 bytes each): column (from room 7's
// left, 10 more in room 8), row, direction, the x from and to (words) where
// Jaffar stands; for each side (looking left, right) the row, the first and
// the last column (from room 7's left) where the prince is "on that side"
constexpr int kPillars = 0x1a2e, kPillar = 13;
// The rooms' songs, the fire balls' sounds (2129:83d2 takes 10000 + n)
constexpr int kFireSound = 0x102, kFireWall = 0x103;
constexpr uint8_t kFireMob = 0xc;
}

// ---- the final level's step (2bda:03c6) ----

void Play::finalFrame()
{
    // 03c166: room 2's edge and the flame in rooms 7-8 (03c310), room 3's
    // guards (03c3e0), then the room's song once none plays
    finalKid();
    if (drawnRoom_ == kGhostRoom)
        ghostsAppear(guardCount(kGhostRoom));
    // (DS:2b98, the music on: always)
    if (playingSong_ >= 0 && soundPlaying(playingSong_))
        return;
    if (kid_.alive >= 0 || nextLevel_ != number_)
        return;
    int n = -1;
    if (drawnRoom_ == 3) {
        n = 0x10d;
    } else if (drawnRoom_ == 6) {
        n = view_.level().at(0x4663) == 0 ? 0x10c : 0x10e;
    } else if (drawnRoom_ == 7 || drawnRoom_ == 8) {
        if (drawnRoom_ == 8)
            finalRoom8Seen_ = true;   // (DS:2bb4)
        n = finalRoom8Seen_ ? 0x107 : 0x10c;
    }
    if (n != -1 && !soundPlaying(n))
        song(n);
}

void Play::finalKid()
{
    // 03c310: in room 2, at the tower's edge and not falling, the scene 5
    // (03c1fc); the flame in room 5 near its left side while his body lies
    // in rooms 7-8 dies
    char_ = kid_;
    if (char_.room == kFinalRoom2) {
        if (collRight_ < 0x132 && char_.action != 4 && demo_.empty())
            flightDue_ = true;
    } else if (char_.charid == 1 && char_.seqStarted != 0x47) {
        const int body = bodySlot();
        if (body < guardCount(drawnRoom_)) {
            char_ = slots_[size_t(body)];
            const int room = guardDestination();
            if ((room == 7 || room == 8) && kid_.room == 5 && kid_.currCol < 5 &&
                (program_->byte(-0x2940 + kid_.frame * 7 + 6) & 0x40) != 0) {
                char_ = kid_;
                takeHp(100);
                seqtblOffsetChar(0x47);
                kid_ = char_;
                applyHitPoints();
            }
        }
        char_ = kid_;
    }
    kid_ = char_;
}

void Play::afterFlight()
{
    // 03c1fc after the scene 5: the sword's colours and the prince's of the
    // area, then 03c0fa: in room 4, column 5 of its middle floor, looking
    // right with his sword drawn (the sequence 0x37 and its sound)
    flightDue_ = false;
    view_.putColours(1000, 0, 0x10, 0xf0);
    view_.putColours(25001, int(Area::Final) - 1, 0x10, 0x10);
    char_ = kid_;
    char_.picturePalette = 2;
    char_.direction = 0;
    seqtblOffsetChar(0x37);
    char_.sword = 1;
    sound(0x13);
    char_.room = 4;
    nextRoom_ = 4;
    char_.currCol = 5;
    char_.x = int16_t(columnLeft(5) + 0xe);
    char_.currRow = 1;
    setCharY();
    char_.deltaHitPoints = char_.hitPoints;
    playSeq();
    kid_ = char_;
    releaseArrows();
    ctrlShift_ = 0;
    enterRoom(4);
}

void Play::finalClip(Rect& rect)
{
    // 2bda:0330 (03c0d0): dead on room 3's middle floor, not below its line
    if (char_.room == kGhostRoom && char_.currRow == 1 && isDeadFrame(char_.frame))
        rect.bottom = 0x77;
}

int Play::finalLeaveSide()
{
    // 2bda:02e4 (03c084): while Jaffar falls (the sequence 0xf3) the room
    // shown follows him: from room 7 past its right side, from room 8 past
    // its left
    const Character& falling = slots_[0].seqStarted == 0xf3 ? slots_[0] : slots_[1];
    if (drawnRoom_ == 7 && falling.currCol > 9)
        return 1;
    if (drawnRoom_ == 8 && falling.currCol < 0)
        return 0;
    return -1;
}

// ---- room 3: the guards out of nothing ----

void Play::ghostsAppear(int count)
{
    // 03bec6: with none, one on the floor the prince is not on; with one
    // that is there already, now and then another on the other floor
    int row = -1;
    if (count < 2) {
        if (count == 1) {
            if (slots_[0].seqStarted != 0xee) {
                row = slots_[0].currRow == 1 ? 2 : 1;
                if (row == kid_.currRow)
                    row = -1;
            }
        } else {
            row = kid_.currRow == 2 ? 1 : 2;
        }
    }
    if (row < 0)
        return;
    if (count != 0 && random(0x14) != 0)
        return;
    int col = row == 1 ? 4 : 2;
    if (random(1) != 0)
        col += 4;
    ghostAppears(row, col);
}

void Play::ghostAppears(int row, int col)
{
    // 03bf5a: a guard of the level's kind at that column, looking to the
    // middle, 3-5 hit points, the sequence 0xee (and its sound)
    Level& level = view_.level();
    const int slot = guardCount(kGhostRoom);
    if (slot >= int(slots_.size()))
        return;
    std::array<uint8_t, kGuardEntry> entry{};
    const int x = columnLeft(col);
    entry[0] = uint8_t(rowTilepos(row) + col);
    entry[1] = uint8_t(x);
    entry[2] = uint8_t(x >> 8);
    entry[3] = uint8_t(col < 5 ? 0 : -1);
    entry[4] = 5;
    if (guardColours_[0] == 0) {
        guardColours(1);
        putGuardColours();
    }
    entry[9] = uint8_t(guardColours_[0]);
    entry[0xf] = level.at(0x441e);
    entry[0x15] = uint8_t(row);
    const int hp = random(2) + 3;
    entry[0xc] = uint8_t(hp);
    entry[0x10] = uint8_t(hp);
    addGuardEntry(entry, kGhostRoom);
    char_ = Character{};
    char_.slot = int8_t(slot);
    char_.direction = int8_t(entry[3]);
    char_.x = int16_t(x);
    char_.charid = program_->signedByte(0x96 + level.at(0x441e));
    char_.currCol = int8_t(col);
    char_.currRow = int8_t(row);
    char_.byte38 = 0;
    char_.room = kGhostRoom;
    char_.maxHitPoints = char_.hitPoints = char_.deltaHitPoints = int8_t(hp);
    char_.alive = -1;
    char_.picturePalette = 4;
    setCharY();
    clearFall();
    char_.special = 0;
    char_.repeat = 1;
    char_.sword = 0;
    seqtblOffsetChar(0xee);
    char_.kind23 = 0;
    playSeq();
    sound(0xc5);
    if (kid_.opponent == -1)
        kid_.opponent = int8_t(slot);
    slots_[size_t(slot)] = char_;
    char_ = kid_;
}

void Play::ghostDying()
{
    // 2bda:0054 (03bdf4): a guard of room 3 dead: at its sixth frame, now
    // and then a potion where it lies (not in the middle of the lower
    // floor; four things moving at most); later it vanishes (0xef)
    if (char_.alive == 6) {
        const uint8_t type = getTile(char_.room, char_.currCol, char_.currRow);
        const int kind = random(2);
        if (kind != 0 && type == 1 && trobs_.size() < 4) {
            const int tilepos = rowTilepos(char_.currRow) + char_.currCol;
            if (tilepos < 0x16 || tilepos > 0x18) {
                Level& level = view_.level();
                level.tileAt(kGhostRoom, tilepos) = 0xa;
                // (1b52:1160: its bubbles from a random step)
                const uint16_t low = uint16_t((kind | 0x200) << 5);
                level.setModifier(kGhostRoom, tilepos, uint16_t((low & 0xffe0) | (random(0x1a) + 1)));
                addTrob(0xa, 1, tilepos, kGhostRoom);
            }
        }
        ++char_.alive;
    } else if (char_.alive >= 0x60 && char_.seqStarted != 0xef) {
        seqtblOffsetChar(0xef);
        sound(0xc5);
        ++char_.alive;
    }
    if (char_.repeat == 0 && char_.alive > 6)
        ++char_.alive;
}

// ---- Jaffar (charid 6) ----

void Play::jaffarMind()
{
    // 2bda:0694 (03c434): his images in room 6, himself in rooms 7-8
    if (char_.room == kImagesRoom)
        jaffarImage();
    else
        jaffarPillars();
}

void Play::jaffarImage()
{
    // 03cdba: the last image flies up (0xf0, then 03d1b6); standing, the
    // prince near in front (or behind, turning round) and not crouched nor
    // hanging: it strikes with the sword (0x4b)
    if (char_.alive >= 0)
        return;
    int left = guardCount(char_.room);
    if (opp_.charid == 1)
        --left;   // (his body)
    if (left == 1 && char_.seqStarted != 0xf0 && kid_.alive < 0) {
        seqtblOffsetChar(0xf0);
        return;
    }
    if (char_.frame != 0xf) {
        if (char_.frame == 0xab) {
            char_.sword = 0;
            seqtblOffsetChar(0x5c);
        } else if (char_.frame == 0x34 && kid_.alive > 0) {
            seqtblOffsetChar(0xc5);
            sound(0x106);
        } else if (char_.frame == 0x6d) {
            seqtblOffsetChar(0x31);
        }
        return;
    }
    if (kid_.alive >= 0 || kid_.seqStarted == 0x2c || kid_.seqStarted == 6 || kid_.charid != 0 ||
        (program_->byte(-0x2940 + kid_.frame * 7 + 6) & 0x40) == 0 || kid_.action == 3 || kid_.action == 4)
        return;
    bool strike = false;
    const int distance = oppDistance();
    if (char_.direction == opp_.direction) {
        strike = distance - 0xf > 0x12 && distance - 0xf < 0x30;
    } else if (distance < 0) {
        if (-0xf - distance > 0x12 && -0xf - distance < 0x30) {
            char_.direction = int8_t(~char_.direction);
            strike = true;
        }
    } else if (kid_.frame == 0x91) {
        strike = distance - 0xf > 0x12 && distance - 0xf < 0x34;
    }
    if (!strike)
        return;
    char_.x = int16_t(charDxForward(0xf));
    char_.sword = 1;
    seqtblOffsetChar(0x4b);
}

void Play::imagesLeave()
{
    // 2bda:06ae (03c44e), the prince killed by one of the images: the
    // others standing fly up (0xf0)
    const Character self = char_;
    const int count = guardCount(opp_.room);
    for (int i = 0; i < count && i < int(slots_.size()); ++i) {
        char_ = slots_[size_t(i)];
        if (char_.charid == 6 && char_.slot != opp_.slot && char_.frame == 0xf) {
            seqtblOffsetChar(0xf0);
            slots_[size_t(i)] = char_;
        }
    }
    char_ = self;
}

void Play::jaffarFlees()
{
    // 3c9e:07d6 (03d1b6), the last image gone up from room 6: at the first
    // pillar, above (row -3), in its record
    char_.currCol = 0x11;
    char_.x = 0x2c8;
    char_.currRow = -3;
    char_.y = -0x85;
    char_.direction = program_->signedByte(kPillars + 2);
    const int at = guardEntry(char_.slot, char_.room);
    if (at != 0) {
        view_.level().at(at + 0x15) = 0;
        view_.level().at(at + 0x16) = 0;
    }
    seqtblOffsetChar(2);
    playSeq();
    saveGuard();
}

void Play::jaffarSaved(uint8_t* rec)
{
    // 3c9e:06a4 (03d084), Char back in his record: unless the prince goes
    // on in rooms 7-8, Jaffar on his way is at his pillar at once; his y
    // kept (+0x15)
    const Level& level = view_.level();
    if (!((nextRoom_ == 7 || nextRoom_ == 8) && level.area() == Area::Final) && rec[0x13] != rec[0x12]) {
        rec[0x13] = rec[0x12];
        const int p = kPillars + int8_t(rec[0x12]) * kPillar;
        char_.currRow = program_->signedByte(p + 1);
        char_.currCol = program_->signedByte(p);
        char_.x = int16_t(program_->word(p + 3) + 6);
        if (char_.room == 8) {
            char_.x = int16_t(char_.x - 0x140);
            char_.currCol = int8_t(char_.currCol - 10);
        }
        char_.direction = program_->signedByte(p + 2);
        setCharY();
        seqtblOffsetChar(2);
        playSeq();
        rec[0] = uint8_t(getTilepos(char_.currCol, char_.currRow));
        rec[1] = uint8_t(char_.x);
        rec[2] = uint8_t(char_.x >> 8);
        rec[3] = uint8_t(char_.direction);
        rec[7] = uint8_t(char_.seqPos);
        rec[8] = uint8_t(char_.seqPos >> 8);
        rec[5] = uint8_t(char_.seqId);
        rec[6] = uint8_t(char_.seqId >> 8);
    }
    rec[0x15] = uint8_t(char_.y);
    rec[0x16] = uint8_t(char_.y >> 8);
}

void Play::jaffarPillars()
{
    // 03cf26: with the prince himself (not the flame): his sword drawn too
    // near, he loses it (0xf1, the song 0x109); Jaffar keeps away from a
    // prince turning round on his floor while he is strong, else he comes
    // to him when he has no sword. With the flame: away from it while it is
    // strong, else to it. His fall over (frame 0x15f): the level is over
    const int at = guardEntry(char_.slot, char_.room);
    if (at == 0)
        return;
    const uint8_t* rec = &view_.level().at(at);
    bool away = rec[0x11] == 1 && rec[0x13] != rec[0x12];
    bool toward = false;
    const bool strong = !(opp_.hitPoints < 3 && opp_.seqStarted != 0xf2);
    if (opp_.charid == 0) {
        if (opp_.sword == 1 && (char_.frame < 0xcf || char_.frame > 0xd2) && char_.frame != 0x9e) {
            if (std::abs(oppDistance()) < 0x3e) {
                const Character self = char_;
                slots_[size_t(self.slot)] = char_;
                char_ = kid_;
                seqtblOffsetChar(0xf1);
                song(0x109);
                char_.sword = -1;
                kid_ = char_;
                opp_ = kid_;
                char_ = slots_[size_t(self.slot)];
            }
        } else if (char_.currRow == opp_.currRow && turnCount_ > 3) {
            away = strong;
        } else {
            toward = opp_.sword == -1;
        }
    } else {
        away = strong;
        toward = !strong;
    }
    if (char_.seqStarted == 0xf3 && char_.frame == 0x15f)
        ++nextLevel_;
    if (away)
        jaffarAway();
    else if (toward)
        jaffarToward();
}

void Play::jaffarToward()
{
    // 03c534 (mode 2): throwing fire (0xf2: its sound at frame 0x119; at
    // 0x11a the prince burns if he is in reach); at his pillar, the prince
    // in reach: he turns to him or throws; else the next pillar toward him
    const int at = guardEntry(char_.slot, char_.room);
    uint8_t* p = &view_.level().at(at + 0x11);
    p[0] = 2;
    bool going = true;
    if (char_.seqStarted == 0xf2) {
        if (char_.frame == 0x119)
            sound(0x3e);
        else if (char_.frame == 0x11a && jaffarReaches())
            kidBurns();
        going = false;
    } else if (p[2] == p[1]) {
        if (char_.currRow == opp_.currRow && jaffarReaches()) {
            jaffarThrows();
            going = false;
        } else if (opp_.seqStarted != 0xf1) {
            if (!kidOnSide(-1, int8_t(p[1])))
                p[1] = uint8_t(p[1] == 0 ? 3 : p[1] - 1);
            else
                p[1] = uint8_t(p[1] == 3 ? 0 : p[1] + 1);
        }
    }
    if (going && p[2] != p[1] && opp_.hitPoints > 0) {
        if (char_.currRow == 1 && jaffarReaches()) {
            jaffarThrows();
            return;
        }
        jaffarWay(p);
    }
}

void Play::jaffarAway()
{
    // 03c600 (mode 1): at his pillar, the next one away from the prince
    const int at = guardEntry(char_.slot, char_.room);
    uint8_t* p = &view_.level().at(at + 0x11);
    p[0] = 1;
    if (p[2] == p[1]) {
        if (kidOnSide(-1, int8_t(p[1])))
            p[1] = uint8_t(p[1] == 0 ? 3 : p[1] - 1);
        else if (kidOnSide(1, int8_t(p[1])))
            p[1] = uint8_t(p[1] == 3 ? 0 : p[1] + 1);
    }
    if (p[2] != p[1])
        jaffarWay(p);
}

bool Play::jaffarReaches()
{
    // 03c660: the prince alive in rooms 7-8 on Jaffar's floor, Jaffar in a
    // frame that may throw, and the prince within the reach of his floor
    if (opp_.hitPoints < 1 || (opp_.room != 7 && opp_.room != 8) || view_.level().area() != Area::Final ||
        opp_.seqStarted == 0xf1 || char_.currRow != opp_.currRow ||
        (program_->byte(-0x2940 + char_.frame * 7 + 6) & 0x40) == 0 || char_.frame == 0x6d)
        return false;
    const int col = char_.currCol + (char_.room == 8 ? 10 : 0);
    if (char_.currRow == 0)
        return !(col > 6 && col < 0xd);
    if (char_.currRow == 1) {
        const int kidCol = opp_.currCol + (opp_.room == 8 ? 10 : 0);
        return col < 0xd ? kidCol <= 0xc : kidCol >= 0xe;
    }
    return char_.currRow == 2;
}

void Play::jaffarThrows()
{
    // 03c4c8: standing, he turns to the prince or throws fire (0xf2);
    // running, he stops (0xd)
    int seq = -1;
    if (char_.frame == 0xf) {
        if ((char_.x < opp_.x && char_.direction != -1) || (opp_.x <= char_.x && char_.direction != 0))
            seq = 5;
        else
            seq = 0xf2;
    } else if (((char_.frame != 0 && char_.frame < 0xf) || (char_.frame > 0x30 && char_.frame < 0x39)) &&
               char_.seqStarted != 0xd && char_.seqStarted != 5) {
        seq = 0xd;
    }
    if (seq != -1)
        seqtblOffsetChar(seq);
}

void Play::kidBurns()
{
    // 03cd58: the fire meets the prince: Jaffar laughs (0xf4); the prince
    // dies (0x47, the sound 0xe, the death 0x11)
    seqtblOffsetChar(0xf4);
    const Character self = char_;
    slots_[size_t(self.slot)] = char_;
    char_ = kid_;
    seqtblOffsetChar(0x47);
    sound(0xe);
    takeHp(100);
    deathKind_ = 0x11;
    kid_ = char_;
    char_ = slots_[size_t(self.slot)];
    opp_ = kid_;
}

bool Play::kidOnSide(int side, int pillar)
{
    // 03d142: the prince on that side of the pillar (its row and columns)
    const int p = kPillars + pillar * kPillar + (side >= 0 ? 1 : 0);
    const int col = opp_.currCol + (opp_.room == 8 ? 10 : 0);
    return program_->signedByte(p + 7) == opp_.currRow && program_->signedByte(p + 9) <= col &&
           col <= program_->signedByte(p + 0xb);
}

void Play::jaffarWay(uint8_t* p)
{
    // 03c764: toward the pillar p[1] from where he is (DS:1a62: never 0)
    int seq = -1;
    switch (p[1]) {
    case 0: seq = pillarWay0(p); break;
    case 1: seq = pillarWay1(p); break;
    case 2: seq = pillarWay2(p); break;
    case 3: seq = pillarWay3(p); break;
    default: break;
    }
    if (seq != -1)
        seqtblOffsetChar(seq);
}

int Play::pillarArrive(uint8_t* p)
{
    // 03c7be: standing on the pillar's floor: careful steps to its place,
    // turning round to look its way; there, arrived
    if (char_.frame != 0xf)
        return -1;
    if (p[0] == 2 && jaffarReaches()) {
        jaffarThrows();
        return -1;
    }
    const int e = kPillars + int8_t(p[1]) * kPillar;
    const int dir = program_->signedByte(e + 2);
    int x = char_.x;
    if (dir != char_.direction)
        x += program_->signedByte(0xcf9 + dir) * 6;
    if (program_->signedByte(e) < 10) {
        if (char_.room == 8)
            x += 0x140;
    } else if (char_.room == 7) {
        x -= 0x140;
    }
    const int from = int16_t(program_->word(e + 3)), to = int16_t(program_->word(e + 5));
    if (x < from) {
        if (char_.direction == 0) {
            safeStep(from - x + 2);
            return -1;
        }
        return 5;
    }
    if (to < x) {
        if (char_.direction == -1) {
            safeStep(x - from + 2);
            return -1;
        }
        return 5;
    }
    if (dir != char_.direction)
        return 5;
    p[2] = p[1];
    return -1;
}

int Play::pillarWay0(uint8_t* p)
{
    // 03c892: to the first pillar (room 8's right, top floor)
    const int col = char_.currCol + (char_.room == 8 ? 10 : 0);
    const int target = program_->signedByte(kPillars + int8_t(p[1]) * kPillar);
    const int frame = char_.frame;
    if (p[2] == 3) {
        if (frame != 0xf) {
            if (frame != 7 && frame != 0xb)
                return -1;
            if ((col > 4 && col < 7) || (col > 9 && col < 0xc)) {
                runJump(4);
                return -1;
            }
            return col < target - 1 ? -1 : 0xd;
        }
        if (col == 6) {
            standingJump();
            return -1;
        }
        if (col > 7 && col < target - 1) {
            forwardPressed();
            return -1;
        }
        return pillarArrive(p);
    }
    if (char_.currRow == 2) {
        if (frame != 0xf) {
            if (frame != 0x5b)
                return -1;
            climbUp();
            return -1;
        }
        if (char_.direction == 0) {
            jumpUp();
            return -1;
        }
        return 5;
    }
    if (char_.currRow != 1)
        return pillarArrive(p);
    if (frame != 0xf) {
        if (frame == 7 && col > 0x10)
            return 0xd;
        if (frame == 0x5b) {
            climbUp();
            return -1;
        }
        return frame == 0x6d ? 0x31 : -1;
    }
    if (char_.direction == 0) {
        if (col < 0x11) {
            forwardPressed();
            return -1;
        }
    } else if (col > 0x10) {
        jumpUp();
        return -1;
    }
    return 5;
}

int Play::pillarWay1(uint8_t* p)
{
    // 03c9ea: to the second pillar (room 8, the lowest floor)
    const int frame = char_.frame;
    if (p[2] < p[1]) {
        if (char_.currRow == 0) {
            if (char_.direction != 0 || char_.seqStarted == 5) {
                if (frame == 0xf)
                    downPressed();
                return -1;
            }
        } else if (char_.currRow == 1) {
            if (frame > 0x56 && frame < 0x5c) {
                hangRelease();
                return -1;
            }
            if (frame != 0xf)
                return frame == 0x6d ? 0x31 : -1;
            if (char_.direction == -1) {
                forwardPressed();
                return -1;
            }
        } else {
            if (char_.currRow != 2)
                return -1;
            if (frame == 0x6d)
                return 0x31;
            return pillarArrive(p);
        }
        return 5;
    }
    const int col = char_.currCol + (char_.room == 8 ? 10 : 0);
    if (col == program_->signedByte(kPillars + 2 * kPillar) && frame == 0xf) {
        forwardPressed();
        return -1;
    }
    if (col > 5 && col < 8) {
        runJump(4);
        return -1;
    }
    if (col > 0xa && frame == 7) {
        if (program_->signedByte(kPillars + int8_t(p[1]) * kPillar) - 1 <= col)
            return 0xd;
    }
    if (col < 0xb)
        return -1;
    return pillarArrive(p);
}

int Play::pillarWay2(uint8_t* p)
{
    // 03cb12: to the third pillar (room 7, the lowest floor)
    const int frame = char_.frame;
    if (p[2] < p[1]) {
        const int col = char_.currCol + (char_.room == 8 ? 10 : 0);
        if (col == program_->signedByte(kPillars + kPillar) && frame == 0xf) {
            forwardPressed();
            return -1;
        }
        if (col > 10 && char_.x < columnLeft(2) + 0x24 && char_.seqStarted != 4 &&
            (frame == 7 || frame == 0xb)) {
            char_.x = int16_t(charDxForward(2));
            runJump(4);
            return -1;
        }
        if (col < 7 && frame == 7)
            return 0xd;
        return pillarArrive(p);
    }
    if (char_.currRow == 0) {
        if (frame != 0xf)
            return -1;
        if (char_.direction != 0) {
            downPressed();
            return -1;
        }
        return 5;
    }
    if (char_.currRow == 1) {
        if (frame > 0x56 && frame < 0x5c) {
            hangRelease();
            return -1;
        }
        if (frame == 0xf) {
            if (char_.direction == -1) {
                forwardPressed();
                return -1;
            }
            return 5;
        }
        return frame == 0x6d ? 0x31 : -1;
    }
    if (char_.currRow != 2)
        return -1;
    if (frame != 0x6d)
        return pillarArrive(p);
    return 0x31;
}

int Play::pillarWay3(uint8_t* p)
{
    // 03cc2e: to the fourth pillar (room 7, the top floor)
    const int e = kPillars + int8_t(p[1]) * kPillar;
    const int col = char_.currCol + (char_.room == 8 ? 10 : 0);
    const int frame = char_.frame;
    if (p[2] == 0) {
        if (frame != 0xf) {
            if (frame != 7 && frame != 0xb)
                return -1;
            if (col <= program_->signedByte(e))
                return 0xd;
            if ((col >= 0xe && col <= 0xf) || (col >= 9 && col <= 10))
                runJump(4);
            return -1;
        }
        if (col > 10) {
            forwardPressed();
            return -1;
        }
        if (program_->signedByte(e) < col)
            return -1;
        return pillarArrive(p);
    }
    if (char_.currRow == 2) {
        if (frame != 0xf) {
            if (frame == 0x5b)
                climbUp();
            return -1;
        }
    } else {
        if (char_.currRow != 1)
            return pillarArrive(p);
        if (frame != 0xf) {
            if (frame == 0x5b) {
                climbUp();
                return -1;
            }
            return frame == 0x6d ? 0x31 : -1;
        }
        if (char_.direction == 0) {
            if (col == 6) {
                safeStep(0x20);
                return -1;
            }
            return 5;
        }
    }
    jumpUp();
    return -1;
}

// ---- the fire balls (moving things of kind 0xc) ----

int Play::flameSword()
{
    // 3d56:068a (03dbea): the flame "draws its sword" in rooms 7-8: with 3
    // hit points, two of them for the fire (0xf2, the song 0x10a)
    if (char_.hitPoints < 3)
        return -1;
    takeHp(2);
    song(0x10a);
    return 0xf2;
}

void Play::throwFire()
{
    // 03dd2a, the frames 0x110-0x119 of his throw: at 0x119 the ball
    // leaves (03dd40); its sound
    if (char_.frame == 0x119) {
        Mob mob;
        mob.x = int16_t(charDxForward(0x1b) - 0x82);
        mob.y = int16_t(char_.y - 0x1d);
        mob.room = char_.room;
        mob.speed = 0;
        mob.unused = int16_t(frontDir() * 8);
        mob.kind = kFireMob;
        mob.row = int8_t(yToRow(char_.y - 0x1d));
        mob.image = 2;
        mob_ = mob;
        fireAgainstWall();
        addMob(mob_);
    }
    sound(kFireSound);
}

void Play::fireAgainstWall()
{
    // 03db60: its front in a wall: it bursts there (bit 3), with its sound
    const int width = fireWidth_;
    int front = width + mob_.x - 0xe;
    if (mob_.unused < 0)
        front -= width * 2;
    int col = front < 0 ? -(-front >> 5) : front >> 5;
    if (front < 0)
        --col;
    if (tileIsWallLike(getTile(mob_.room, col, mob_.row))) {
        mob_.x = int16_t(col * 0x20 + 0xe + (mob_.unused < 0 ? 0x20 : 0));
        mob_.image = 8;
        sound(kFireWall);
        stopSound(0x10a);
    }
}

void Play::fireMove()
{
    // 2bda:1ed0 (03dc70): faster up to 16 a frame, its pictures 0-3 in
    // turn, until a wall or out of the rooms; bursting, pictures 0-5 of
    // the burst; gone, the flame's colours back if he is weak
    if (mob_.speed < 0)
        return;
    int step = mob_.image & 7;
    if ((mob_.image & 8) == 0) {
        if (mob_.unused < 1) {
            if (mob_.unused > -0x10)
                mob_.unused = int16_t(mob_.unused - 2);
        } else if (mob_.unused < 0x10) {
            mob_.unused = int16_t(mob_.unused + 2);
        }
        mob_.x = int16_t(mob_.x + mob_.unused);
        if (mob_.room == 0) {
            mob_.speed = -1;
            stopSound(kFireSound);
        } else {
            fireAgainstWall();
            if ((mob_.image & 8) == 0) {
                step = step < 3 ? step + 1 : 0;
                sound(kFireSound);
            }
        }
    } else if (step < 5) {
        ++step;
    } else {
        mob_.speed = -1;
    }
    if (mob_.speed == -1) {
        if (kid_.hitPoints < 3)
            view_.putColours(2000, 0, 0x10, 0x30);
        return;
    }
    mob_.image = int16_t((mob_.image & ~7) | step);
}

void Play::fireHitsJaffar()
{
    // 2bda:1cea (03da8a), Jaffar alive (not falling yet): a ball on his
    // floor meeting him bursts there; he falls (0xf3, the sound 0x3e) and
    // the room shown is his
    if (char_.charid != 6 || char_.alive >= 0 || char_.seqStarted == 0xf3)
        return;
    for (Mob& mob : mobs_) {
        if (mob.kind != kFireMob || mob.row != char_.currRow || (mob.image & 8) != 0)
            continue;
        int shift = 0x140;
        if (mob.room == char_.room)
            shift = 0;
        else if (char_.room == 8 && view_.level().area() == Area::Final)
            shift = -0x140;
        const int x = shift + mob.unused + mob.x + 0x71;
        if (collLeft_ < x + 0x22 && x < collRight_) {
            mob.image = 8;
            mob.x = int16_t(mob.unused < 1 ? collRight_ - 0x87 : collLeft_ - 0x7d);
            takeHp(100);
            seqtblOffsetChar(0xf3);
            playSeq();
            sound(0x3e);
            nextRoom_ = char_.room;
        }
    }
}

void Play::drawFire(Canvas& canvas, Mob& mob)
{
    // 2bda:1be6 (03d986): seen in the room shown (from the rooms beside it
    // when it comes in), its picture (0x130-0x133 flying, 0x134-0x139
    // bursting, of the prince's set) by its middle, the pieces in front over
    // it (1b52:2296 with 1)
    bool shown = true;
    if (mob.room == drawnRoom_) {
        shown = mob.x < 0x1c2 && mob.x >= 0;
    } else if (mob.room == roomL_ && roomL_ != 0 && fireWidth_ + mob.x > 0x140) {
        mob.x = int16_t(mob.x - 0x140);
        mob.room = drawnRoom_;
    } else if (mob.room == roomR_ && roomR_ != 0 && mob.x - fireWidth_ < 0x140) {
        mob.x = int16_t(mob.x + 0x140);
        mob.room = drawnRoom_;
    } else {
        shown = false;
    }
    if (!shown)
        return;
    const int picture = (mob.image & 8) == 0 ? (mob.image & 7) + 0x130 : (mob.image & 7) + 0x134;
    const Shape* shape = view_.pictures().sets[2].picture(picture + 1, false);
    if (!shape)
        return;
    fireWidth_ = shape->width;
    const int left = mob.x - shape->width / 2;
    const int bottom = mob.y + shape->height / 2;
    const int top = bottom - shape->height + 1;
    drawShape(canvas, *shape, top, left, true);
    drawFrontOver({top, left, bottom + 1, left + shape->width});
}

// ---- the crystals' sparkles (rooms 6-8) ----

void Play::finalRoomEntered(int id)
{
    // 2bda:1494 / 1708, entering a room of another of the level's CUST
    // rooms (the sparkles' counts: in enterRoom), the songs (room 4:
    // 0x10c, room 3: 0x10d; rooms 6-8: 0x10e, room 7 after room 8's,
    // room 8's once)
    if (id >= 0x19 && id <= 0x1b) {
        if (drawnRoom_ == 4)
            song(0x10c);
        else if (drawnRoom_ == 3)
            song(0x10d);
    } else if (id >= 0x1c && id <= 0x1e) {
        if (drawnRoom_ == 7) {
            if (finalRoom8Seen_)
                song(0x107);
        } else if (drawnRoom_ == 8) {
            if (!soundPlaying(0x107) && view_.level().at(0x474b) != 0)
                song(0x107);
        } else {
            song(0x10e);
        }
    }
}

void Play::sparkleTrob(int tile, int room)
{
    // 3d56:01a2 / 03d4 (03d702, 03d934), entering rooms 6-8: a tile with
    // bit 12 shows a sparkle (0x29 in room 6, 0x2a in 7-8) at the next
    // place, after a random wait
    const bool six = room == kImagesRoom;
    const int place = six ? sparkle6_++ : sparkle78_++;
    const uint16_t wait = uint16_t((random(0x28) | 0x100) << 4);
    view_.level().setModifier(room, tile, uint16_t(wait | (place & 0xf)));
    addTrob(six ? 0x29 : 0x2a, 1, tile, room);
}

void Play::animateSparkle()
{
    // 2bda:17ac / 19b4 (03d54c, 03d754): bits 4-10 count down the wait; up
    // (bit 11) they count the sparkle's pictures (6 in room 6, 8 in rooms
    // 7-8), then another wait (bit 12 kept). Not in its CUST room any more
    // (0x1c; rooms 7-8: 0x1d or 0x1e, its places 0-5 in room 7), it ends
    const int id = view_.custId();
    const bool six = trob_.type == 0x29;
    const int place = modifier_ & 0xf;
    const bool here = six ? id == 0x1c
                          : (id == 0x1d || id == 0x1e) &&
                                ((place < 6 && drawnRoom_ == 7) || (place > 5 && drawnRoom_ == 8));
    if (!here) {
        trob_.state = -1;
        return;
    }
    const int last = six ? 7 : 9;
    const int pause = six ? 0x28 : 0x50;
    uint16_t value = modifier_;
    const int count = (value & 0x7f0) >> 4;
    if ((value & 0x800) == 0) {
        value &= 0xf80f;
        if (count - 1 < 1) {
            value |= 0x800;   // (DS:2ba4, a slow machine's count, is 0 here)
        } else {
            value = uint16_t(value | ((count - 1) << 4));
        }
    } else if (count + 1 < last) {
        value = uint16_t((value & 0xf80f) | ((count + 1) << 4));
    } else {
        value = uint16_t(((value & 0xf80f) | ((random(0x28) + pause) << 4)) & 0xf7ff);
    }
    modifier_ = uint16_t(value | 0x1000);
}

void Play::animateBlink()
{
    // 2bda:162a (tile 0x28, in CUST room 0x19): the spider's eye. Bits 3-10
    // count the frames; bit 11, blinking (each frame a picture at random,
    // bits 0-2, for 1 to 3 frames); then it looks there for 30 to 90 frames
    // (on a slow machine, DS:2ba4, it does not blink)
    if (view_.custId() != 0x19) {
        trob_.state = -1;
        return;
    }
    int look = modifier_;
    int count = (modifier_ & 0x7f8) >> 3;
    if ((look & 0x800) != 0) {
        look = random(5);
        --count;
        if (count > 0)
            look |= 0x800;   // (and not while the whole room is drawn, DS:610e)
        else
            count = random(0x3c) + 0x1e;
    } else if (--count <= 0) {
        count = random(2) + 1;
        look |= 0x800;
    }
    modifier_ = uint16_t((look & 0xf807) | (count << 3));
}

void Play::animateGlint()
{
    // 2bda:15a2 (03d342, tile 0x1f): its count goes up; in CUST room 0x1a,
    // past 4 its pictures 5-10, then it stops
    ++modifier_;
    if ((modifier_ & 0xf) > 4 && view_.custId() == 0x1a && (modifier_ & 0xf) - 5 >= 6) {
        trob_.state = -1;
        modifier_ = 0;
    }
}

// ---- the prince's flame (OVL1 3763) ----

void Play::turnCount()
{
    // 3763:0078 (0376a8), turning round (the sequence 5) again: from the
    // fourth turn his colours change (and the sound 0x105), each one a hit
    // point (dying: 0x47); at the eighth, with 5 hit points, he leaves his
    // body as a flame (the song 0x110), else he dies
    if (char_.charid != 0 || char_.seqStarted != 5) {
        turnCount_ = 1;
        return;
    }
    ++turnCount_;
    if (turnCount_ <= 3)
        return;
    if (turnCount_ == 4) {
        view_.putColours(2000, flameStrong() ? 1 : 0, 0x10, 0x30);
        stopSound(0x105);
    }
    if (!takeHp(1))
        --char_.maxHitPoints;
    else
        seqtblOffsetChar(0x47);
    if (turnCount_ == 8) {
        if (char_.hitPoints < 5) {
            seqtblOffsetChar(0x47);
            takeHp(100);
        } else {
            leaveBody();
            char_.charid = 1;
            char_.picturePalette = 8;
            seqtblOffsetChar(2);
            sound(0x105);
            song(0x110);
        }
        turnCount_ = 0;
    }
    sound(0x5d);
}

void Play::turnGlow()
{
    // 3763:01fc (03782c), standing or turning: the turns counted blink his
    // colours; no more turns: his colours back, the count 0
    if (char_.frame != 0xf) {
        if (char_.frame > 0x2c && char_.frame < 0x35 && !(number_ == 14 && (char_.room == 1 || char_.room == 2))) {
            if (turnCount_ < 4)
                return;
            char_.picturePalette = glowFrame(turnCount_, char_.frame) ? 8 : 0;
            return;
        }
        if (char_.seqStarted == 5 || turnCount_ == 0)
            return;
        view_.putColours(25001, int(view_.level().area()) - 1, 0x10, 0x10);
    }
    turnCount_ = 0;
}

bool Play::glowFrame(int count, int frame)
{
    // 3763:045e (037a86): which turning frames show the other colours
    if (count < 4 || frame < 0x2e || frame > 0x33)
        return false;
    if (count - 4 < 2)
        return (frame - 0x2e) % (3 - (count - 4)) == 0;
    return (frame - 0x2d) % 3 != 0;
}

bool Play::flameStrong() const
{
    // 3763:04ae (037ade): a shadow at the blue flame (+24 0xd), or in the
    // final level with 3 hit points
    return char_.special == 0xd || (view_.level().area() == Area::Final && char_.hitPoints > 2);
}

void Play::leaveBody()
{
    // 3763:0264 (037894): a step from the wall behind or in front; his body
    // stays there, a record of kind 10 (charid 0) with his hit points,
    // falling dead (0x47)
    if (tileIsOpen(getTileBehindChar()))
        char_.x = int16_t(charDxForward(0x10));
    else if (tileIsOpen(getTileInfrontofChar(1)))
        char_.x = int16_t(charDxForward(-0x10));
    kid_ = char_;
    const int slot = guardCount(char_.room);
    if (slot >= int(slots_.size()))
        return;
    std::array<uint8_t, kGuardEntry> entry{};
    entry[0] = uint8_t(rowTilepos(char_.currRow) + char_.currCol);
    entry[1] = uint8_t(char_.x);
    entry[2] = uint8_t(char_.x >> 8);
    entry[3] = uint8_t(char_.direction);
    entry[0xc] = uint8_t(char_.hitPoints);
    entry[0xf] = 0xa;
    entry[0x10] = uint8_t(char_.maxHitPoints);
    addGuardEntry(entry, char_.room);
    Character body = char_;
    char_.slot = int8_t(slot);
    char_.charid = 0;
    char_.picturePalette = 2;
    seqtblOffsetChar(0x47);
    playSeq();
    if (char_.room == drawnRoom_)
        slots_[size_t(slot)] = char_;
    char_ = body;
}

int Play::bodySlot()
{
    // 3763:03cc (0379fc): the first of the room shown whose charid is 0
    int i = 0;
    const int count = guardCount(drawnRoom_);
    while (i < count && slots_[size_t(i)].charid != 0)
        ++i;
    return i;
}

int Play::bodyDistance()
{
    // 3763:040c (037a3c): from the flame to its body on its floor (999: not
    // on it), as close as two looking the same way
    const int body = bodySlot();
    if (body >= int(slots_.size()))
        return 999;
    opp_ = slots_[size_t(body)];
    if (char_.currRow != opp_.currRow)
        return 999;
    int distance = char_.x - opp_.x;
    if (char_.direction == opp_.direction && opp_.frame != 0xb9)
        distance += behindDir() * 6;
    return distance;
}

int Play::flameCrouch()
{
    // 3763:000a (03763a), the flame crouching near its body: it lies down
    // into it (0x47), turned its way
    const Character opponent = opp_;
    const int distance = bodyDistance();
    int seq = -1;
    if (std::abs(distance) < 0x20) {
        if (char_.direction != opp_.direction) {
            char_.direction = int8_t(~char_.direction);
            char_.x = int16_t(charDxForward(6));
        }
        char_.x = int16_t(char_.x - distance);
        --char_.y;
        char_.repeat = 0;
        kid_ = char_;
        seq = 0x47;
    }
    opp_ = opponent;
    return seq;
}

void Play::backInBody()
{
    // 3763:04ce (037afe), the flame lying on its body: the prince again
    // (charid 0) rising (0xe7), the body gone
    const int body = bodySlot();
    if (opp_.charid != 0 || body >= guardCount(drawnRoom_))
        return;
    kid_ = char_;
    char_ = slots_[size_t(body)];
    removeChar();
    slots_[size_t(body)] = char_;
    char_ = kid_;
    char_.charid = 0;
    char_.picturePalette = 0;
    char_.repeat = 1;
    seqtblOffsetChar(0xe7);
    playSeq();
    kid_ = char_;
}

void Play::flameDies()
{
    // 3763:0344 (037974), the flame dead: the prince is his body again,
    // with the flame's hit points
    kid_ = char_;
    const int body = bodySlot();
    if (body >= guardCount(drawnRoom_))
        return;
    char_ = slots_[size_t(body)];
    const Character lying = char_;
    char_.slot = 10;
    char_.picturePalette = 0;
    char_.hitPoints = kid_.hitPoints;
    char_.maxHitPoints = kid_.maxHitPoints;
    char_.deltaHitPoints = kid_.deltaHitPoints;
    kid_ = char_;
    char_ = lying;
    removeChar();
    slots_[size_t(body)] = char_;
    char_ = kid_;
}

void Play::dyingFrames()
{
    // OVL1 038572, the frames 0xb3-0xb7 and the dead ones: the prince's
    // body falling (not its first and last frame) costs the flame a hit
    // point (or one of the most) and the body one; in the desert, dead in
    // the frame 0xb9, all of them; the flame lying on its body (within 2)
    // goes back into it
    if (!isDeadFrame(char_.frame)) {
        if (char_.charid != 0 || char_.slot == 10 || char_.frame == 0xb3 || char_.frame == 0xb7)
            return;
        const int slot = char_.slot;
        slots_[size_t(slot)] = char_;
        char_ = kid_;
        if (!takeHp(1))
            --char_.maxHitPoints;
        kid_ = char_;
        char_ = slots_[size_t(slot)];
        takeHp(1);
        return;
    }
    if (view_.level().area() == Area::Desert && char_.frame == 0xb9 && char_.hitPoints != 0) {
        takeHp(char_.hitPoints);
        return;
    }
    if (char_.charid != 1 || char_.repeat != 0)
        return;
    if (std::abs(bodyDistance()) < 2)
        backInBody();
}

void Play::flameSeq()
{
    // 3763:0142 (037772), the flame starting a sequence after its throw
    // with no ball left and few hit points: its weak colours again (level
    // 13's shadow at the blue flame: a picture effect, 1790:294c, instead)
    if (char_.room == 4 && number_ == 13 && char_.special == 0xd)
        return;
    if (char_.seqStarted != 0xf2)
        return;
    for (const Mob& mob : mobs_)
        if (mob.kind == kFireMob && mob.speed >= 0)
            return;
    if (char_.hitPoints < 3)
        view_.putColours(2000, 0, 0x10, 0x30);
}

void Play::flameColours()
{
    // 3763:0192 (0377c2), the flame's hit points changing past 3: its
    // colours, strong or weak (not while it throws)
    const int before = kid_.hitPoints, after = kid_.hitPoints + kid_.deltaHitPoints;
    int which = -1;
    if (before < 3 || after > 2 || kid_.seqStarted == 0xf2) {
        if (before < 3 && after > 2)
            which = 1;
    } else {
        which = 0;
    }
    if (which != -1)
        view_.putColours(2000, which, 0x10, 0x30);
}

void Play::drawFlame(Canvas& canvas)
{
    // 3763:052e (037b5e), the flame strong: its fire over it, one of nine
    // pictures (0x122 + the frame count) of the prince's set
    if (!flameStrong())
        return;
    const Shape* shape = view_.pictures().sets[2].picture(demoFrame_ % 9 + 0x122 + 1, objDirection_ == 0,
                                                           uint16_t(char_.picturePalette));
    if (!shape)
        return;
    // (12dc:0390: moved forward by that much)
    const int shift = -(charWidth_ / 2 - 0xd);
    const int x = objDirection_ == 0 ? objX_ + shift : objX_ - shift;
    const int left = objDirection_ == 0 ? x - shape->width : x;
    const int top = objY_ - shape->height + 1;
    drawShape(canvas, *shape, top, left, true);
    drawFrontOver({top, left, top + shape->height, left + shape->width});
}

void Play::drawRisingGuard(Canvas& canvas)
{
    // 3c9e:08d2 (OVL8 03d2b2): a guard rising from the floor (frames
    // 0xe5-0xfe) has a second picture of its set, the one of its frame's
    // sword entry (FRAM 1000: picture, x, y), moved from his, with the
    // pieces in front of it over it
    if (char_.charid != 2 || char_.frame <= 0xe4 || char_.frame >= 0xff)
        return;
    const std::vector<uint8_t>& table = view_.swordFrames();
    const size_t at = size_t(frameSword_) * 4;
    if (at + 4 > table.size())
        return;
    const int image = int16_t(table[at] | table[at + 1] << 8);
    if (image == -1)
        return;
    const Shape* shape = view_.pictures().sets[3].picture(image + 1, objDirection_ == 0,
                                                           uint16_t(char_.picturePalette));
    if (!shape)
        return;
    const int dx = int8_t(table[at + 2]);
    const int x = objDirection_ == 0 ? objX_ + dx : objX_ - dx;   // (12dc:0390)
    const int y = objY_ + int8_t(table[at + 3]);
    const int left = objDirection_ == 0 ? x - shape->width : x;
    const int top = y - shape->height + 1;
    drawShape(canvas, *shape, top, left, true);
    drawFrontOver({top, left, top + shape->height, left + shape->width});
}

} // namespace pop2dos
