// Prince of Persia 2 (DOS): the special people of the caverns' overlay
// (3e49, OVL10): the skeletons that lie in pieces until the prince comes
// near, get up, fight, and fall apart again; the flames that rise from the
// floor; and the dead guards' poses.
#include "play.h"

namespace pop2dos {

namespace {

// A record's word
int recordWord(Level& level, int at, int k)
{
    return int16_t(level.at(at + k) | level.at(at + k + 1) << 8);
}

void setRecordWord(Level& level, int at, int k, int value)
{
    level.at(at + k) = uint8_t(value);
    level.at(at + k + 1) = uint8_t(value >> 8);
}

}

bool Play::specialRoom(int room) const
{
    // 03f688: level 4's rooms 0x16-0x1c (not 0x17), where they see farther
    return number_ == 4 && room > 0x15 && room < 0x1d && room != 0x17;
}

void Play::setSpecialTimer(int slot, int value)
{
    // 03f6ee: the record's timer, in the caverns or against a flame
    if (view_.level().at(0x441e) != 2 && !flameInRoom())
        return;
    const int at = guardEntry(slot, char_.room);
    if (at != 0)
        setRecordWord(view_.level(), at, 0x13, value);
}

void Play::resetRiseCount(int slot)
{
    // 03f6b0: the times it must see the prince before it gets up
    const int at = guardEntry(slot, char_.room);
    if (at == 0)
        return;
    Level& level = view_.level();
    level.at(at + 0x16) = level.at(at + 4) == 0 ? 3 : uint8_t((level.at(at + 4) + 1) % 2);
}

bool Play::flameInRoom()
{
    // (DS:5b7c: the first of the room shown is a flame)
    return guardCount(drawnRoom_) > 0 && slots_[0].charid == 10;
}

void Play::skeletonsShake(int row, int room)
{
    // 03f724: the floor knocked in that row: the skeletons lying in pieces
    // there (frame 0xce, their record's state 0) shake (0x70)
    const Character saved = char_;
    const int count = guardCount(room);
    for (int i = 0; i < count && i < 5; ++i) {
        char_ = slots_[size_t(i)];
        if (char_.currRow == row && char_.frame == 0xce && char_.special != 5) {
            const int at = guardEntry(i, kid_.room);
            if (at != 0 && recordWord(view_.level(), at, 0x11) == 0) {
                seqtblOffsetChar(0x70);
                slots_[size_t(i)] = char_;
            }
        }
    }
    char_ = saved;
}

void Play::startSpecial(int at)
{
    // 03f7b8: a skeleton in its record's state: 1 standing with its sword
    // drawn; otherwise lying in pieces (0x70 the first one, the others
    // 0x77), its timer from the state and away from the edge it faces
    Level& level = view_.level();
    if (recordWord(level, at, 0x11) == 1) {
        setRecordWord(level, at, 5, 0x3f);
        char_.sword = 1;
    } else {
        const int seq = char_.slot == 0 && recordWord(level, at, 0x11) == 0 ? 0x70 : 0x77;
        setRecordWord(level, at, 5, seq);
        setRecordWord(level, at, 0x13, recordWord(level, at, 0x11));
        resetRiseCount(char_.slot);
        char_.sword = 0;
        int distance = -1;
        if (char_.direction == -1) {
            if (tileIsOpen(getTileInfrontofChar(1)))
                distance = distanceToEdgeWeight();
        } else if (char_.direction == 0) {
            if (tileIsOpen(getTileBehindChar()))
                distance = 0x20 - distanceToEdgeWeight();
        }
        if (distance >= 0 && distance < 0x24) {
            distance = 0x23 - distance;
            if (char_.direction == -1)
                distance = -distance;
            char_.x = int16_t(charDxForward(distance));
        }
    }
    setRecordWord(level, at, 7, 0);
}

void Play::flamePicture()
{
    // 1a63:0568 with 3e49:150a (03f99a): a flame's picture is the one of its
    // frame's sword entry (FRAM 1000: picture, x, y) in its own set, moved
    // by that entry; standing (pictures 4, 0x13, 0x14) it flickers through
    // 0x13-0x16 as its counter (+3a) goes down
    const std::vector<uint8_t>& table = view_.swordFrames();
    const size_t at = size_t(frameSword_) * 4;
    if (frameSword_ <= 0 || at + 4 > table.size()) {
        objImage_ = -1;
        return;
    }
    objImage_ = int16_t(table[at] | table[at + 1] << 8);
    const int dx = int8_t(table[at + 2]);
    objX_ = int16_t(objDirection_ == 0 ? objX_ + dx : objX_ - dx);   // (12dc:0390)
    objY_ = int16_t(objY_ + int8_t(table[at + 3]));
    if (objImage_ == 4 || objImage_ == 0x13 || objImage_ == 0x14) {
        if (char_.flicker != 0)
            objImage_ = int16_t(0x12 - char_.flicker);
        if (char_.flicker < -3)
            char_.flicker = 0;
        else
            --char_.flicker;
    }
}

int Play::flameBob()
{
    // 3e49:15f6 (03fa86): standing, a flame goes up and down at random
    // about its floor (1-2 down while high, up to 2 up while low)
    if (objImage_ != 4 && objImage_ != 0x13 && objImage_ != 0x14)
        return 0;
    const int floor = char_.currRow * 0x3f;
    int most = 4;
    int base = 1;
    if (floor + 0x36 < char_.y) {
        base = -2;
        if (floor + 0x3a <= char_.y)
            most = 1;
    } else {
        most = 1;
    }
    const int down = random(most) + base;
    char_.y = int16_t(char_.y + down);
    return down;
}

int Play::flameParried()
{
    // 03fa10: a flame's stroke parried costs it a hit point (03fa36); it
    // falls back (0x67) or dies (03fa5c)
    const bool dies = takeHp(1);
    if (dies)
        flameGoesOut();
    sound(0xc);
    setCharY();
    return dies ? -1 : 0x67;
}

void Play::flameGoesOut()
{
    // 03fa5c: it goes out (0x6b), lies for 480 frames, its song
    seqtblOffsetChar(0x6b);
    setSpecialTimer(char_.slot, 0x1e0);
    song(0xc0);
    char_.alive = 0;
    char_.repeat = 1;
}

int Play::deadPose(int levelKind) const
{
    // 03e512: the dead guards' other poses (the birds' levels and the
    // guards' out of the palace), by its slot
    int first = 0;
    int count = 0;
    if (levelKind == 7) {
        first = 0xbf;
        count = 4;
    } else if (levelKind == 0 && view_.level().area() != Area(6)) {
        first = 0xc3;
        count = 1;
    }
    if (first == 0)
        return 0;
    const int pose = char_.slot % (count + 1);
    return pose != 0 ? first + pose - 1 : 0;
}

void Play::deadGuardPose()
{
    // 03e4e2: a guard fallen dead (frame 0xb9) takes its pose
    if (char_.frame != 0xb9)
        return;
    const int pose = deadPose(int8_t(view_.level().at(0x441e)));
    if (pose != 0) {
        seqtblOffsetChar(pose);
        playSeq();
    }
    if (char_.alive < 0x14)
        ++char_.alive;
}

bool Play::specialSeesKid(int range, int slot)
{
    // 03f2da: lying on the prince's row, near enough, nothing between them
    // (walls, gates, loose floors but for the flames)
    const int at = guardEntry(slot, char_.room);
    if (at == 0 || char_.alive < 0 || char_.special == 5 || kid_.charid != 0)
        return false;
    if (recordWord(view_.level(), at, 0x13) != 0 && !specialRoom(char_.room))
        return false;
    const int kidCol = kid_.currCol;
    const int kidRow = kid_.currRow;
    if (char_.currRow != kidRow || kidCol - range > char_.currCol || char_.currCol > kidCol + range)
        return false;
    const int step = kidCol < char_.currCol ? 1 : -1;
    const int end = char_.currCol + step;
    bool clear = true;
    for (int col = kidCol; clear && col != end; col += step) {
        const uint8_t tile = getTile(char_.room, col, kidRow);
        clear = (!tileIsLoose(tile) || char_.charid == 10) && !tileIsWallLike(tile) &&
                (tile != 4 || !gateClosed());
    }
    return clear;
}

bool Play::skeletonRises(int slot)
{
    // 03f89e: true when it gets up now; otherwise it counts the times it saw
    // the prince and waits a while (in level 4's rooms, the song when he
    // comes from its left with the door open)
    const int at = guardEntry(slot, char_.room);
    if (at == 0)
        return false;
    Level& level = view_.level();
    if (recordWord(level, at, 0x11) == -1)
        return false;
    bool wait = false;
    if (!specialRoom(char_.room)) {
        if (level.at(at + 0x16) == 0)
            return true;
        --level.at(at + 0x16);
        wait = true;
    } else {
        getTile(0x16, 4, 2);
        if (levelDoorOpen() && char_.room == kid_.room && kid_.x < char_.x) {
            if (!soundPlaying(0x6a))
                song(0x6a);
            return true;
        }
        wait = recordWord(level, at, 0x13) == 0 && char_.seqStarted == 0x70;
    }
    if (wait)
        setSpecialTimer(slot, random(0x1e) + 0xf);
    return false;
}

void Play::wakeSpecials()
{
    // 3e49:0f60 (03f3f0): in the caverns, or against a flame, those lying in
    // the room who see the prince: a skeleton gets up (0x58) or shakes
    // (0x70); elsewhere they rise as flames (0x6a)
    const int levelKind = int8_t(view_.level().at(0x441e));
    const int range = specialRoom(kid_.room) ? 8 : levelKind == 2 ? 4 : 5;
    const int count = guardCount(drawnRoom_);
    for (int i = 0; i < count; ++i) {
        char_ = slots_[i];
        if (kid_.alive < 0 && kid_.action != 4 && kid_.action != 3 && kid_.action != 5 &&
            specialSeesKid(range, i)) {
            const int at = guardEntry(i, char_.room);
            bool rise = false;
            if (levelKind == 2) {
                if (recordWord(view_.level(), at, 0x11) != -1) {
                    const int timer = recordWord(view_.level(), at, 0x13);
                    if (skeletonRises(i)) {
                        seqtblOffsetChar(0x58);
                        rise = true;
                        char_.charid = 4;
                    } else if (timer == 0 && char_.seqStarted != 0x70) {
                        seqtblOffsetChar(0x70);
                    }
                }
            } else {
                seqtblOffsetChar(0x6a);
                rise = true;
                char_.charid = 10;
            }
            playSeq();
            if (rise) {
                // 0351b8: its hit points
                const uint8_t maxHp = view_.level().at(at + 0x10);
                char_.maxHitPoints = int8_t(maxHp != 0 ? maxHp : 3);
                char_.hitPoints = char_.deltaHitPoints =
                    (char_.charid == 4 && char_.seqStarted == 0x77) ||
                            (char_.charid == 10 && char_.seqStarted == 0x69)
                        ? 0
                        : char_.maxHitPoints;
                char_.alive = -1;
                char_.sword = 1;
                char_.kind23 = 3;
                if (char_.charid == 10)
                    char_.direction = int8_t(char_.x < kid_.x ? 0 : -1);
                isLooseShaken_ = false;
                refractTimer_ = 0;
                clearFall();
                if (kid_.opponent == -1)
                    kid_.opponent = int8_t(i);
            }
        }
        slots_[i] = char_;
    }
    char_ = kid_;
}

void Play::faceKid()
{
    // 03f968: turned to the prince, ten forward
    const int8_t toward = int8_t(char_.x < kid_.x ? 0 : -1);
    if (char_.direction == toward)
        return;
    char_.direction = toward;
    char_.x = int16_t(charDxForward(10));
}

void Play::skeletonCollapse()
{
    // 03f5f6: it falls to pieces (0x78) and lies a while
    seqtblOffsetChar(0x78);
    sound(0x4c);
    char_.repeat = 1;
    char_.sword = 0;
    if (char_.alive < 0)
        char_.alive = 0;
    if (char_.direction == 0 && tileIsOpen(getTileBehindChar())) {
        const int distance = distanceToEdgeWeight();
        if (0x20 - distance < 0x24)
            char_.x = int16_t(charDxForward(distance + 3));
    }
    setSpecialTimer(char_.slot, 0x78);
    resetRiseCount(char_.slot);
}

bool Play::specialMind()
{
    // 3e49:10cc (03f55c): the skeletons' and the flames' mind: lying, its
    // timer runs; standing, it falls apart when the prince has died, turns
    // to him once up, and otherwise fights as the men do (false)
    if (char_.alive >= 0) {
        const int at = guardEntry(char_.slot, char_.room);
        if (at != 0 && recordWord(view_.level(), at, 0x13) > 0)
            setRecordWord(view_.level(), at, 0x13, recordWord(view_.level(), at, 0x13) - 1);
        return true;
    }
    if (onBridgeRooms()) {
        if (!skeletonOnBridge())
            return true;
    } else if (kid_.alive > 4 && char_.charid == 4 && char_.seqStarted != 0x78) {
        skeletonCollapse();
        return true;
    }
    if (char_.seqStarted == 0x58 && char_.frame == 0xb1) {
        faceKid();
        return true;
    }
    return false;
}

}
