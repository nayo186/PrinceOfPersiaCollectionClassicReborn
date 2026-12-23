// Prince of Persia 2 (DOS): the flying heads and the snakes of the ruins
// (levels 6-9), from the ruins' overlay (3e49, OVL9). A head (charid 7 or 8)
// keeps its state in bytes 0x11-0x16 of its record: 0 hanging still, 1
// flying to the prince, 2 flying away, 3 biting; then the column and row it
// goes to, a timer and whether its song played. A snake (charid 11) keeps
// there the frames it waits before turning round.
#include "play.h"

#include <cstdlib>

namespace pop2dos {

namespace {

constexpr int kColumnX = 0xd06;        // the x of each column's left side
constexpr int kBiteSure = 0x1b84;      // by skill: so many bites at least
constexpr int kBiteMaybe = 0x1b90;     // by skill: up to so many, by chance
constexpr int kAwayTime = 0x1b9c;      // by skill: the frames it waits away
constexpr int kFleeStep = 0xcfb;       // by direction (−1, 0): a column's step
constexpr int kFleeBack = 0xcf9;       // by direction: the step back

bool waiting(int frame)
{
    // the frames where a head can begin to move
    return frame == 0x96 || frame == 0xa5 || frame == 0xa6 || frame == 0x9e || frame == 0xad;
}

} // namespace

int Play::startHead(int at)
{
    // 3e49:041a (03e8aa): a head from its record. Those of kind 8 (charid
    // 11, the snakes) wake up raised; the heads wait at their column
    // looking left (0x82)
    Level& level = view_.level();
    if (level.at(at + 0xf) == 0) {
        level.at(at + 0xf) = 5;
        char_.charid = program_->signedByte(0x9b);
        setCharY();
    }
    int seq;
    if (char_.charid == 11) {
        seq = int16_t(level.at(at + 5) | level.at(at + 6) << 8);
        char_.sword = 0;
        if (char_.alive < 0) {
            if (int8_t(level.at(at + 0x11)) < 1) {
                seq = 0xaa;
                level.at(at + 0x11) = 0xff;
            } else {
                seq = 0xaf;
                char_.special = 6;
            }
            char_.sword = 1;
            sound(0x47);
        }
    } else {
        char_.x = int16_t(program_->word(kColumnX + char_.currCol * 2) + 0x1e);
        char_.direction = -1;
        seq = 0x82;
        char_.sword = 0;
        level.at(at + 0x11) = 0;
    }
    return seq;
}

bool Play::oppFightable() const
{
    // (in 03f29a and others) the prince alive and not on his way out by
    // the level's door
    return opp_.hitPoints != 0 && !(opp_.seqStarted == 0x46 && (opp_.frame == 0 || opp_.frame > 0xde));
}

void Play::headMind()
{
    // 3e49:0e0a (03f29a): by its state
    if (char_.alive >= 0)
        return;
    const int at = guardEntry(char_.slot, char_.room);
    if (at == 0)
        return;
    const int p = at + 0x11;
    loadFrame();
    if (frameImage_ != -1) {
        loadFrameToObj();
        setCharCollision();
    }
    switch (view_.level().at(p)) {
    case 0:
        if (!oppFightable() || !waiting(char_.frame) || headPath() == -1)
            headIdle();
        else
            headWake(p);
        break;
    case 1:
        if (oppFightable())
            headFly(p);
        else
            headStop(p);
        break;
    case 2:
        headAway(p);
        break;
    case 3:
        if (oppFightable())
            headBite(p);
        else
            headStop(p);
        break;
    default:
        break;
    }
}

int Play::headPath()
{
    // 03e554: a line in half tiles from the head to the prince's middle,
    // stopped by walls (sideways) and floors (up and down): −1 if it is
    // stopped; else, if no other is nearer the prince on its side, the way
    // to go: 0 left, 1 right (same row), 2 down, 3 up; 4 if not (or there)
    if (char_.currCol == opp_.currCol && char_.currRow == opp_.currRow)
        return 4;
    const int room = char_.room;
    int y0 = char_.currRow * 2;
    int x0 = char_.currCol * 2;
    if ((frameDx_ + char_.x - 0x7a) % 0x20 > 0x10)
        ++x0;
    const int y1 = opp_.currRow * 2 + 1;
    int x1 = opp_.currCol * 2;
    if ((opp_.x - 0x82) % 0x20 > 0x10)
        ++x1;
    int dy = std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1;
    const int sy = y0 < y1 ? 1 : -1;
    int dx = std::abs(x1 - x0);
    bool free = true;
    auto sideways = [&]() {
        if ((sx > 0 && x0 % 2 == 0) || (sx < 0 && x0 % 2 != 0))
            free = !tileIsWallLike(getTile(room, x0 / 2, y0 / 2));
    };
    auto upDown = [&]() {
        if ((sy > 0 && y0 % 2 != 0) || (sy < 0 && y0 % 2 == 0))
            free = tileIsOpen(getTile(room, x0 / 2, sy < 0 ? (y0 - 1) / 2 : y0 / 2));
    };
    if (dy < dx) {
        int error = dy * 2 - dx;
        const int both = dy - dx;
        do {
            x0 += sx;
            sideways();
            if (free) {
                if (error < 0) {
                    error += dy * 2;
                } else {
                    upDown();
                    y0 += sy;
                    error += both * 2;
                }
            }
        } while (--dx != 0 && free);
    } else {
        int error = dx * 2 - dy;
        const int both = dx - dy;
        do {
            upDown();
            if (free) {
                y0 += sy;
                if (error < 0) {
                    error += dx * 2;
                } else {
                    x0 += sx;
                    sideways();
                    error += both * 2;
                }
            }
        } while (--dy != 0 && free);
    }
    if (!free)
        return -1;
    // OVL1 035bd6: the one nearest the prince on its side is this one
    if (findOpponent(kid_.x < char_.x ? 0 : -1) != char_.slot)
        return 4;
    if (char_.currRow == opp_.currRow)
        return sx < 1 ? 0 : 1;
    return sy < 1 ? 3 : 2;
}

bool Play::headCanMove(int way)
{
    // 03eb64: nothing in the way to the next tile (0 left, 1 right, 2
    // down, 3 up)
    const int room = char_.room;
    auto gate = [&](uint8_t type) { return type == 4 && gateClosed(); };
    switch (way) {
    case 0: {
        if (char_.currCol < -1 || headTurning())
            return false;
        const uint8_t type = getTile(room, char_.currCol - 1, char_.currRow);
        return !tileIsWallLike(type) && !gate(type);
    }
    case 1: {
        if (char_.currCol > 10 || headTurning())
            return false;
        const uint8_t type = getTile(room, char_.currCol + 1, char_.currRow);
        if (tileIsWallLike(type) || gate(type))
            return false;
        return !gate(getTile(room, char_.currCol, char_.currRow));
    }
    case 2:
        if (char_.currRow == 2 || !inColumnMiddle(8, char_.x))
            return false;
        return tileIsOpen(getTile(room, char_.currCol, char_.currRow));
    case 3:
        if (char_.currRow == 0 || !inColumnMiddle(8, char_.x))
            return false;
        return tileIsOpen(getTile(room, char_.currCol, char_.currRow - 1));
    default:
        return false;
    }
}

bool Play::headTurning() const
{
    // 03f5c6: still going up (0x8f) or down (0x90) to its row's height
    const int y = char_.currRow * 0x3f + 0x25;
    if (char_.seqStarted == 0x90)
        return char_.y > y;
    if (char_.seqStarted == 0x8f)
        return char_.y < y;
    return false;
}

bool Play::inColumnMiddle(int range, int x)
{
    // 03f5fc
    const int m = (x - 0x90) % 0x20;
    return m >= 0x10 - range && m <= range + 0x10;
}

bool Play::inRowMiddle(int range, int y)
{
    // 03f634
    const int m = (y - 3) % 0x3f;
    return m >= 0x1f - range && m <= range + 0x1f;
}

void Play::headIdle()
{
    // 03f1ec: hanging, now and then it sways
    if (char_.frame != 0x96)
        return;
    int way = random(3);
    if (way == 3) {
        if (char_.seqStarted >= 0x83 && char_.seqStarted <= 0x85)
            way = 0;
        else if (char_.seqStarted >= 0x86 && char_.seqStarted <= 0x88)
            way = 1;
        else
            way = -1;
    } else if (way == 2) {
        way = random(1) + 2;
    }
    if (way == -1 || !headCanMove(way))
        return;
    int seq;
    if (way == 3)
        seq = 0x89;
    else if (way == 2)
        seq = 0x8a;
    else if (way == 0)
        seq = random(2) + 0x83;
    else
        seq = random(2) + 0x86;
    seqtblOffsetChar(seq);
}

void Play::headWake(int p)
{
    // 03efc4: it sees him: off it flies, his opponent
    Level& level = view_.level();
    level.at(p) = 1;
    level.at(p + 2) = uint8_t(opp_.currRow);
    level.at(p + 1) = uint8_t(opp_.currCol);
    level.at(p + 3) = 1;
    seqtblOffsetChar(0x8c);
    clearFall();
    headFace();
    char_.kind23 = 3;
    char_.sword = 1;
    if (opp_.opponent == -1)
        opp_.opponent = char_.slot;
    sound(0x57);
}

void Play::headFace()
{
    // 03ed58: turned to the prince's column
    if (char_.currCol < opp_.currCol) {
        if (char_.direction != 0) {
            char_.x = int16_t(charDxForward(-0xe));
            char_.direction = 0;
        }
    } else if (char_.direction != -1) {
        char_.x = int16_t(charDxForward(-0xe));
        char_.direction = -1;
    }
}

void Play::headStop(int p)
{
    // 03ec90 (03f038): back to hanging still, in the middle of its column
    Level& level = view_.level();
    level.at(p) = 0;
    char_.sword = 0;
    clearFall();
    seqtblOffsetChar(0x8b);
    const int col = xToCol(dxWeight());
    char_.currCol = int8_t(col);
    char_.x = int16_t(program_->word(kColumnX + col * 2) + 0x1e);
    setCharY();
    char_.kind23 = 0;
    char_.special = 0;
}

void Play::headFly(int p)
{
    // 03e944: towards him by the way 03e554 gives; next to him it bites
    Level& level = view_.level();
    const int seq = char_.seqStarted;
    if (seq == 0x8c || seq == 0x98 || seq == 0x9c || seq == 0xa2)
        return;
    if (seq > 0x92 && seq < 0x98) {
        headBiteCheck(p);
        return;
    }
    if (!waiting(char_.frame))
        return;
    int way = headPath();
    if (way == -1) {
        if (level.at(p + 3) != 0) {
            level.at(p + 3) = 0;
            level.at(p + 1) = uint8_t(opp_.currCol);
            level.at(p + 2) = uint8_t(opp_.currRow);
        }
        headChase(p);
        return;
    }
    level.at(p + 3) = 1;
    const int cols = std::abs(char_.currCol - opp_.currCol);
    const int rows = std::abs(char_.currRow - opp_.currRow);
    int next = -1;
    if (rows == 0 && cols < 2) {
        if (cols == 0 || headCanMove(char_.x < opp_.x ? 1 : 0)) {
            if (seq == 0x93)
                return;
            next = 0x93;
        }
    } else if (cols == 0 && rows == 1 && headCanMove(way)) {
        next = opp_.currRow < char_.currRow ? 0x8f : 0x90;
        if (next == seq)
            return;
    } else if (way != 4) {
        level.at(p + 2) = uint8_t(opp_.currRow);
        level.at(p + 1) = uint8_t(opp_.currCol);
        if ((way == 3 || way == 2) && !headCanMove(way))
            way = char_.x < opp_.x ? 1 : 0;
        if (!headCanMove(way)) {
            next = 0xa6;
            clearFall();
        } else if (way == 3) {
            next = 0x8f;
        } else if (way == 2) {
            next = 0x90;
        } else {
            next = 0x8e;
            headFace();
            setCharY();
        }
        if (seq == next)
            return;
    } else if (cols == 0 && rows == 0) {
        return;
    }
    if (next == -1) {
        if (seq == 0xa6 || !inRowMiddle(0xf, char_.y))
            return;
        next = 0xa6;
    }
    seqtblOffsetChar(next);
}

void Play::headBiteCheck(int p)
{
    // 03eef0: near enough, it bites (the nearer if he holds his sword);
    // the sound of its teeth when it comes
    const int seq = char_.seqStarted;
    if (seq != 0x93 && seq != 0x90 && seq != 0x8f)
        return;
    const bool sword = opp_.sword == 1;
    const int low = sword ? -0x19 : -3;
    const int high = sword ? 0 : 0x1e;
    const int distance = oppDistance();
    if (char_.currRow == opp_.currRow && distance >= low && distance <= high) {
        clearFall();
        seqtblOffsetChar(random(1) + 0x96);
        view_.level().at(p) = 3;
        view_.level().at(p + 1) = 1;
        return;
    }
    if ((char_.currRow != opp_.currRow || distance < (sword ? -0x23 : -0xd)) && seq == 0x93) {
        clearFall();
        seqtblOffsetChar(0x9c);
    }
    if (distance - 0x40 <= high && char_.currRow == opp_.currRow && char_.seqStarted != 0x90)
        sound(0x5a);
}

bool Play::headChase(int p)
{
    // 03f080: to the place where it saw him last; there, it stops
    const Level& level = view_.level();
    const int col = int8_t(level.at(p + 1));
    const int row = int8_t(level.at(p + 2));
    bool moves = false;
    if (col != char_.currCol || row != char_.currRow) {
        if (row != char_.currRow) {
            const int way = char_.currRow < row ? 2 : 3;
            const int seq = way == 2 ? 0x90 : 0x8f;
            moves = headCanMove(way);
            if (moves && char_.seqStarted != seq)
                seqtblOffsetChar(seq);
        }
        if (!moves && col != char_.currCol) {
            moves = headCanMove(char_.currCol <= col ? 1 : 0);
            if (moves && char_.seqStarted != 0x8e)
                seqtblOffsetChar(0x8e);
        }
    }
    if (!moves)
        headStop(p);
    return moves;
}

void Play::headAway(int p)
{
    // 03ed94: hit, it flew away (0x99, then 0x9f) to its column; there it
    // waits (0xa0) its time, unless he comes near; its song once
    Level& level = view_.level();
    const int at = p - 0x11;
    auto nearHim = [&]() {
        return char_.currRow == opp_.currRow && std::abs(char_.currCol - opp_.currCol) < 3;
    };
    if (char_.seqStarted == 0x99) {
        if (char_.special == 2) {
            char_.kind23 = 0;
            seqtblOffsetChar(0x9f);
        }
        return;
    }
    if (char_.seqStarted == 0x9f) {
        if (int8_t(level.at(p + 1)) == char_.currCol && inColumnMiddle(2, char_.x)) {
            if (nearHim()) {
                headWake(p);
            } else {
                seqtblOffsetChar(0xa0);
                const int time = program_->word(kAwayTime + level.at(at + 4) * 2);
                level.at(p + 3) = uint8_t(time);
                level.at(p + 4) = uint8_t(time >> 8);
            }
        }
    } else if (nearHim() && oppFightable()) {
        headWake(p);
    } else {
        const int time = int16_t(level.at(p + 3) | level.at(p + 4) << 8) - 1;
        level.at(p + 3) = uint8_t(time);
        level.at(p + 4) = uint8_t(time >> 8);
        if (time == 0) {
            if (oppFightable() && headPath() != -1) {
                headWake(p);
                seqtblOffsetChar(0xa2);
            } else {
                headStop(p);
                seqtblOffsetChar(0xa3);
            }
        }
    }
    if (level.at(p + 5) == 0 && !soundPlaying(0x67)) {
        level.at(p + 5) = 1;
        song(0x92);
    }
}

void Play::headBite(int p)
{
    // 03f116: at the end of each bite, another (as many as its skill
    // gives) or away (0x98)
    Level& level = view_.level();
    bool done = false;
    if ((char_.seqStarted == 0x96 && char_.frame == 0xa7 && char_.special != 1) ||
        (char_.seqStarted == 0x97 && char_.frame == 0xa6)) {
        const int skill = level.at(p - 0x11 + 4);
        const int bites = int8_t(level.at(p + 1));
        bool more;
        if (bites < program_->signedByte(kBiteSure + skill))
            more = true;
        else if (bites < program_->signedByte(kBiteMaybe + skill))
            more = random(1) != 0;
        else
            more = false;
        if (!more) {
            seqtblOffsetChar(0x98);
            char_.x = int16_t(charDxForward(-8));
            done = true;
        } else if (opp_.alive < 0) {
            ++level.at(p + 1);
            seqtblOffsetChar(char_.seqStarted == 0x96 ? 0x97 : 0x96);
        } else if (skill >= 0xb) {
            seqtblOffsetChar(0xa5);
        }
    }
    if (done || char_.seqStarted == 0x9e || char_.seqStarted == 0x9d) {
        level.at(p) = 1;
        level.at(p + 1) = uint8_t(opp_.currCol);
        level.at(p + 2) = uint8_t(opp_.currRow);
    }
}

int Play::headParried()
{
    // 3e49:06ac (03eb3c): a head's bite parried costs it a hit point; if
    // it lives it cries (0x57), may fly away (03f3b4) and falls back (0x99)
    if (takeHp(1))
        return 0x9a;
    sound(0x57);
    headFlee();
    return 0x99;
}

bool Play::headFlee()
{
    // 3e49:0f24 (03f3b4): hit and still strong, it may fly away to a column
    // two or more from here, before the first wall behind it (not if
    // another of the room is away already, nor if it is alone)
    Level& level = view_.level();
    const int at = guardEntry(char_.slot, char_.room);
    if (at == 0)
        return false;
    const int count = guardCount(char_.room);
    if (count < 2)
        return false;
    for (int i = 0; i < count; ++i)
        if (level.at(guardEntry(i, char_.room) + 0x11) == 2)
            return false;
    const int skill = level.at(at + 4);
    if (random(skill / 3 + 1) != 0)
        return false;
    const int dir = char_.direction;
    if (!((dir == 0 && char_.currCol > 2) || (dir == -1 && char_.currCol + 3 < 0xb)))
        return false;
    bool ok = true;
    int col = char_.currCol;
    const int end = dir == 0 ? -1 : 10;
    const int step = program_->signedByte(kFleeStep + dir);
    while (col != end && ok) {
        const uint8_t type = getTile(char_.room, col, char_.currRow);
        if (wallType(type) != 0 && (type != 4 || gateClosed()))
            ok = false;
        col += step;
    }
    if (!ok) {
        col += program_->signedByte(kFleeBack + dir) * 2;
        ok = std::abs(col - char_.currCol) > 2;
    } else {
        col += program_->signedByte(kFleeBack + dir);
    }
    if (!ok)
        return false;
    char_.sword = 0;
    char_.kind23 = 1;
    level.at(at + 0x11) = 2;
    level.at(at + 0x12) = uint8_t(col);
    level.at(at + 0x13) = uint8_t(char_.currRow);
    level.at(at + 0x14) = 0xff;
    level.at(at + 0x15) = 0xff;
    level.at(at + 0x16) = 0;
    if (char_.slot == opp_.opponent)
        opp_.opponent = -1;
    return true;
}

bool Play::headBiting()
{
    // 3e49:1106 (03f596): it is biting him
    const int at = guardEntry(char_.slot, char_.room);
    return at != 0 && view_.level().at(at + 0x11) == 3;
}

int Play::headAgainstWall(int distance)
{
    // 3e49:0816 (03eca6): flying into a wall: it turns back (0x9d), or if
    // dying falls by it (0xa4); −1 if not
    if (char_.special == 1)
        return -1;
    if (distance >= 5 || -charWidth_ > distance)
        return -1;
    char_.x = int16_t(charDxForward(-(distance + 0xe)));
    if (char_.alive < 0 && char_.seqStarted != 0x99)
        return 0x9d;
    if (char_.seqStarted == 0xa4)
        return -1;
    if (char_.frame < 0xc0) {
        const int col = relativeCol();
        char_.x = int16_t(program_->word(kColumnX + col * 2) + 0xe);
        if (char_.direction == -1)
            char_.x = int16_t(char_.x + 0x20);
        takeHp(100);
        return 0xa4;
    }
    seqtblOffsetChar(0x91);
    takeHp(100);
    return -1;
}

int Play::firstWall(int side, int row, int col, int room)
{
    // 1b52:14c2: the first wall from a place to one side
    for (;;) {
        col += side;
        if (tileIsWallLike(getTile(room, col, row)) || col < 0 || col > 10)
            return col;
    }
}

void Play::snakeMind()
{
    // 3e49:11da (03f66a): waiting to turn round, or watching him
    if (char_.alive >= 0)
        return;
    const int at = guardEntry(char_.slot, char_.room);
    if (at == 0)
        return;
    if (int8_t(view_.level().at(at + 0x11)) < 0) {
        // 03fac2: looking at him, up: it strikes
        const bool facing = (char_.direction == 0 && char_.currCol <= opp_.currCol) ||
                            (char_.direction == -1 && opp_.currCol <= char_.currCol);
        if (char_.seqStarted != 0xab && char_.kind23 > 1 && facing)
            snakeStrike();
        else
            snakeWatch(at);
    } else {
        snakeTurn(at);
    }
}

void Play::snakeStrike()
{
    // 03f6ba: near enough it rises (0xb0) and bites (0xad); too near or
    // far, it goes on
    const int distance = oppDistance();
    const int oppFrame = opp_.frame;
    const int seq = char_.seqStarted;
    const bool oppLow = (oppFrame != 0 && oppFrame <= 0xe) || (oppFrame >= 0x31 && oppFrame <= 0x38);
    bool bite = false;
    if (distance < 0xd || distance > 0x2d) {
        const bool a = seq != 0xb0 || !oppLow || distance < 0xe || distance > 0x31;
        const bool b = seq != 0xb0 || oppFrame < 0x87 || oppFrame > 0x95 || distance < 0xe || distance > 0x2c;
        if (a && b) {
            if ((char_.frame == 0x116 || char_.frame == 0x117) && (distance < 0xd || distance > 0x31)) {
                const uint8_t front = getTileInfrontofChar(1);
                if (tileIsFloor(front) || (front == 7 && (currModifier_ & 0x80) != 0))
                    seqtblOffsetChar(0xb1);
            }
        } else {
            bite = true;
        }
    } else if (char_.frame != 0x116 && char_.frame != 0x117 && (seq != 0xb0 || !oppLow)) {
        if (seq != 0xb0 && seq != 0xad) {
            seqtblOffsetChar(0xb0);
            sound(0x47);
        }
    } else {
        bite = true;
    }
    if (bite && char_.seqStarted != 0xad) {
        char_.x = int16_t(charDxForward(distance - 0x20));
        seqtblOffsetChar(0xad);
    }
}

void Play::snakeTurn(int at)
{
    // 03f7f8: its time over, it turns to him if he is between its walls
    // (else round), and crawls on (0xac) or over the wall's edge (0xaa)
    Level& level = view_.level();
    level.at(at + 0x11) = uint8_t(level.at(at + 0x11) - 1);
    if (int8_t(level.at(at + 0x11)) > 0)
        return;
    level.at(at + 0x11) = 0xff;
    const int left = firstWall(-1, char_.currRow, char_.currCol, char_.room);
    const int right = firstWall(1, char_.currRow, char_.currCol, char_.room);
    const uint8_t here = getTileAtChar();
    const bool open = !tileIsWallLike(here) || tileIsFloor(here) || (here == 7 && (currModifier_ & 0x80) != 0);
    if (char_.room == opp_.room && char_.currRow == opp_.currRow && left < char_.currCol &&
        char_.currCol < right)
        char_.direction = int8_t(char_.currCol <= opp_.currCol && open ? 0 : -1);
    else
        char_.direction = int8_t(~char_.direction);
    if (open) {
        seqtblOffsetChar(0xac);
    } else {
        seqtblOffsetChar(0xaa);
        char_.x = int16_t(charDxForward(0x26));
    }
    char_.special = 0;
}

void Play::snakeWatch(int at)
{
    // 03f904: crawling, it stops at walls and edges to wait (then turns,
    // 03f7f8); with the prince dead it rises
    Level& level = view_.level();
    if (opp_.alive < 0) {
        if (char_.seqStarted == 0xab || char_.seqStarted == 0xac || char_.special == 9) {
            if (char_.special == 9) {
                const uint8_t here = getTileAtChar();
                const int edge = distanceToEdgeWeight();
                if (tileIsWallLike(here) && edge < 8) {
                    char_.frame = 0x108;
                    seqtblOffsetChar(0xa8);
                }
            }
            if (char_.frame != 0x108)
                return;
            char_.special = 6;
            level.at(at + 0x11) = uint8_t(char_.kind23 == 2 ? 6 : random(0x3c) + 0x24);
            return;
        }
        getTileAtChar();
        if (((currModifier_ >> 8) & 0xf) == 0xc) {
            const int m = (char_.x - 0x90) % 0x20;
            if (m < 0xe || m > 0x12)
                return;
            char_.x = int16_t(charDxForward(char_.direction == -1 ? m - 0x10 : 0x18 - m));
            seqtblOffsetChar(0xab);
            return;
        }
        if (char_.seqStarted == 0xb0 || char_.seqStarted == 0xa8 || char_.frame == 0x116 || char_.frame == 0x117) {
            const uint8_t front = getTileInfrontofChar(1);
            if (!tileIsFloor(front) && !(front == 7 && (currModifier_ & 0x80) != 0))
                return;
            seqtblOffsetChar(0xb1);
            return;
        }
        const uint8_t front = getTileInfrontofChar(1);
        if (tileIsFloor(front) || (front == 7 && (currModifier_ & 0x80) != 0))
            return;
        if (tileIsWallLike(front)) {
            if (front != 7) {
                if (char_.direction == 0) {
                    char_.special = 9;
                    return;
                }
                if (char_.frame != 0xfe)
                    return;
            }
            seqtblOffsetChar(0xa8);
            return;
        }
    } else if (char_.seqStarted == 0xb0 || char_.frame == 0x116 || char_.frame == 0x117) {
        return;
    }
    seqtblOffsetChar(0xb0);
}

void Play::snakeSaved(uint8_t* record)
{
    // 3e49:166a (03fafa): kept in its record: waiting, or turned round
    // back from an edge
    if (char_.seqStarted == 0xab || char_.special == 9) {
        char_.special = 6;
        record[0x11] = uint8_t(random(0x3c) + 0x24);
        return;
    }
    const uint8_t front = getTileInfrontofChar(1);
    if (!tileIsFloor(front) && !(front == 7 && (currModifier_ & 0x80) != 0) &&
        (char_.seqStarted == 0xb0 || char_.seqStarted == 0xa8 || char_.seqStarted == 0xaa)) {
        record[3] = uint8_t(~char_.direction);
        const int x = charDxForward(-0x20);
        record[1] = uint8_t(x);
        record[2] = uint8_t(x >> 8);
    }
}

} // namespace pop2dos
