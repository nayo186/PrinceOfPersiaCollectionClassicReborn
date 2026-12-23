// Walls, gates and bumping into them (see play.h)

#include "core/pop2dos/play.h"

#include <algorithm>
#include <cstdlib>

namespace pop2dos {

int Play::wallType(uint8_t type) const
{
    // OVL1 03a148: what of a tile stops someone (0: nothing)
    switch (type) {
    case 0x14:
    case 0x19:
        return 4;
    case 7:
        return objHeight_ < 0x13 ? 2 : 0;
    case 2:
        return currModifier_ % 256 < 5 && safeStepping_ ? 3 : 0;
    case 4:
        if (view_.level().area() == Area::Caverns)
            return 5;
        if (drawnRoom_ == 9 && view_.level().number() == 8)
            return 8;
        return 1;
    case 0xc:
        return 6;
    default:
        return 0;
    }
}

int Play::leftWallX(int row, int col, int room)
{
    // OVL1 03a264: where the wall of the tile begins on the left
    const int kind = wallType(getTile(room, col, row));
    return kind == 0 ? program_->word(0x0d22) : program_->signedByte(0x0d48 + kind) + collisionX_;
}

int Play::rightWallX(int row, int col, int room)
{
    // OVL1 03a2a0: where it ends on the right
    const int kind = wallType(getTile(room, col, row));
    return kind == 0 ? 0 : collisionX_ - program_->signedByte(0x0d52 + kind) + 0x1f;
}

void Play::getRowCollisionData(int row, RowCollision& out)
{
    // OVL1 03a1cc: for each column near Char, whether his sides are inside
    // a wall (0x0f: his right one, 0xf0: his left one) and its room
    collisionX_ = columnLeft(colLeftChecked_) + 0xe;
    for (int col = colLeftChecked_; col <= colRightChecked_; ++col) {
        const int left = leftWallX(row, col, char_.room);
        const int right = rightWallX(row, col, char_.room);
        uint8_t flags = left < collRight_ ? 0x0f : 0;
        if (collLeft_ < right)
            flags |= 0xf0;
        if (tileCol_ >= 0 && tileCol_ < 10) {
            out.flags[tileCol_] = flags;
            out.room[tileCol_] = int8_t(tileRoom_);
        }
        collisionX_ += 0x20;
    }
}

void Play::moveCollToPrev()
{
    // OVL1 03a0be: the row of the frame before, from the one it was in
    const RowCollision* from = &currRow_;
    if (prevCollisionRow_ != collisionRow_) {
        const int delta = collisionRow_ - prevCollisionRow_;
        if (delta != -3 && delta != 3)
            from = delta == -1 || delta == 2 ? &aboveRow_ : &belowRow_;
    }
    prevRow_ = *from;
    for (RowCollision* row : {&currRow_, &aboveRow_, &belowRow_}) {
        row->flags.fill(0xff);
        row->room.fill(-1);
    }
    // (03a0be fills the rooms with 0xff and leaves the flags; both are
    // written again before they are read)
}

void Play::checkCollisions()
{
    // OVL1 039efc: the walls Char's sides have just entered
    bumpColLeftOfWall_ = bumpColRightOfWall_ = -1;
    if (char_.action == 7 || char_.seqStarted == 0x4e || char_.seqStarted == 0x46)
        return;
    const bool walls = view_.level().usesPictures(5);   // (DS:440a: the temple's sliding walls)
    if (walls && slidingWall(char_.room, char_.currRow) && char_.special == 4)
        return;
    collisionRow_ = char_.currRow;
    moveCollToPrev();
    prevCollisionRow_ = collisionRow_;
    colRightChecked_ = int8_t(std::min(xToCol(collRight_) + 4, 11));
    colLeftChecked_ = int8_t(xToCol(collLeft_) - 2);
    getRowCollisionData(collisionRow_, currRow_);
    getRowCollisionData(collisionRow_ + 1, belowRow_);
    getRowCollisionData(collisionRow_ - 1, aboveRow_);
    if (walls) {
        wallCollisions(currRow_, collisionRow_);
        wallCollisions(belowRow_, collisionRow_ + 1);
        wallCollisions(aboveRow_, collisionRow_ - 1);
    }
    for (int col = 9; col >= 0; --col) {
        if (currRow_.room[col] == -1 || prevRow_.room[col] != currRow_.room[col])
            continue;
        if ((prevRow_.flags[col] & 0x0f) == 0 && (currRow_.flags[col] & 0x0f) != 0)
            bumpColLeftOfWall_ = int8_t(col);
        if ((prevRow_.flags[col] & 0xf0) == 0 && (currRow_.flags[col] & 0xf0) != 0)
            bumpColRightOfWall_ = int8_t(col);
    }
    // (with the feather, falling against a ledge: 03a070, with the items)
}

int Play::roomX(int x, int room) const
{
    // OVL1 03a472: a place in that room, counted from the room drawn
    if (room != drawnRoom_) {
        if (room == roomL_ || room == roomBL_)
            x -= 0x140;
        else if (room == roomR_ || room == roomBR_)
            x += 0x140;
    }
    return x;
}

void Play::checkBumped()
{
    // OVL1 03a2dc
    if (char_.action == 2 || char_.action == 6 || (char_.frame >= 0x87 && char_.frame <= 0x90))
        return;
    if (bumpColLeftOfWall_ >= 0) {
        // 03a36a: into a wall in front, looking right
        if (char_.sword == 1 || char_.direction != -1) {
            if (isObstacleAtCol(bumpColLeftOfWall_)) {
                int x = leftWallX(tileRow_, tileCol_, tileRoom_);
                if (x >= program_->word(0x0d22) && view_.level().usesPictures(5))
                    x = wallEdge(tileRow_, tileRoom_, true);
                bumped(-1, x - collRight_);
            }
        }
    } else if (bumpColRightOfWall_ >= 0) {
        // 03a312
        if (char_.sword == 1 || char_.direction != 0) {
            if (isObstacleAtCol(bumpColRightOfWall_)) {
                int x = rightWallX(tileRow_, tileCol_, tileRoom_);
                if (x < 1 && view_.level().usesPictures(5))
                    x = wallEdge(tileRow_, tileRoom_, false);
                bumped(0, x - collLeft_);
            }
        }
    }
}

bool Play::isObstacleAtCol(int col)
{
    // OVL1 03a3c4, 03a406: whether the tile of that column in Char's row
    // stops him; then where its column begins (DS:2b66)
    int row = char_.currRow;
    if (row < 0)
        row += 3;
    if (row > 2)
        row -= 3;
    return tileStops(getTile(currRow_.room[col], col, row));
}

bool Play::tileStops(uint8_t type)
{
    // OVL1 03a406: whether a tile (DS:6132-6133 the place it was read)
    // stops Char; then where its column begins (DS:2b66)
    bool obstacle = true;
    switch (type) {
    case 0xc:   // 03a872 (the area's own test, with the things)
        obstacle = false;
        break;
    case 4:     // 03a786: a gate, by how open it is
        obstacle = gateStops();
        break;
    case 7:     // 03a760
        obstacle = char_.charid == 7 || char_.charid == 8 || objHeight_ > 0x12 || (currModifier_ & 3) == 3;
        break;
    case 10:
        obstacle = false;
        break;
    default:
        break;
    }
    if (obstacle && char_.charid == 0xb)
        obstacle = false;
    if (obstacle) {
        collisionX_ = roomX(columnLeft(tileCol_), tileRoom_) + 0xe;
    }
    return obstacle;
}

int Play::wallDistanceBack(int col, int room, uint8_t type)
{
    // OVL1 03afbe: as 03af4a from the other side (gates as walls; 99:
    // no wall)
    const int x = roomX(columnLeft(col) + 0xe, room);
    collisionX_ = x;
    const int kind = wallType(type);
    if (kind == 0)
        return 99;
    if (char_.direction < 0)
        return program_->signedByte(0x0d48 + kind) - collRight_ + x;
    return program_->signedByte(0x0d52 + kind) - x + collLeft_ - 0x1f;
}

void Play::swordAgainstWall()
{
    // OVL1 03ad7e: someone fighting (with his sword out, standing or a
    // head flying) inside a wall or a closed gate is put out of it: a step
    // back (0x41), or forward out of a gate (0x40); a head turns (0x9e,
    // 3e49:0816)
    const bool head = char_.charid == 7 || char_.charid == 8;
    if (!((char_.action == (head ? 0 : 1) || (head && char_.seqStarted != 0xa4)) &&
          (char_.alive < 0 || head) && char_.sword == 1 && char_.seqStarted != 0x46))
        return;
    auto inWay = [&](uint8_t type) { return tileIsWallLike(type) || (type == 4 && gateClosed()); };
    uint8_t type = getTileAtChar();
    if (!inWay(type)) {
        type = getTileInfrontofChar(1);
        if (!inWay(type))
            return;
    }
    loadFrameToObj();
    setCharCollision();
    if (!tileStops(type))
        return;
    const int col = tileCol_;
    const int room = tileRoom_;
    int distance = wallDistanceBack(col, room, type);
    const int front = wallDistance(col, room, type);
    if (std::abs(front) < std::abs(distance))
        distance = front;
    int seq = -1;
    if (head)
        seq = headAgainstWall(front);
    if (seq == -1 && distance < 5 && -charWidth_ <= distance) {
        if (type == 4 && distance > 0)
            distance = -distance;
        char_.x = int16_t(charDxForward(-distance));
        if (distance < 0 || type != 4 || head) {
            if (!head || (char_.seqStarted != 0x91 && char_.seqStarted != 0xa4 && char_.special != 1))
                seq = head ? 0x9e : 0x41;
        } else {
            seq = 0x40;
        }
    }
    if (seq != -1) {
        seqtblOffsetChar(seq);
        playSeq();
        loadFramDetCol();
    }
}

void Play::gateAgainstGuard()
{
    // OVL1 03ab78: a guard alive inside a closed gate (here, behind or in
    // front; not the desert's gate of room 9 in level 8) is put out of it
    if (char_.alive >= 0 || char_.charid == 12)
        return;
    uint8_t type = getTileAtChar();
    if (type != 4) {
        type = getTileBehindChar();
        if (type != 4)
            type = getTileInfrontofChar(1);
    }
    if (type != 4 || (tileRoom_ == 9 && number_ == 8) || !gateClosed())
        return;
    collisionX_ = program_->word(0x0d06 + tileCol_ * 2) + 0xe;
    int left = leftWallX(tileRow_, tileCol_, tileRoom_);
    int right = rightWallX(tileRow_, tileCol_, tileRoom_);
    if (tileRoom_ != drawnRoom_) {
        if (tileRoom_ == roomL_) {
            left -= 0x140;
            right -= 0x140;
        } else if (tileRoom_ == roomR_) {
            left += 0x140;
            right += 0x140;
        } else {
            left = 999;
            right = 0;
        }
    }
    if (left < collRight_ && collLeft_ < right)
        outOfGate();
}

void Play::outOfGate()
{
    // OVL1 03acf0: the shorter way out of the gate
    const int front = std::abs(wallDistance(tileCol_, tileRoom_, 4));
    int back = std::abs(wallDistanceBack(tileCol_, tileRoom_, 4));
    if (front < back)
        back = -front;
    char_.x = int16_t(charDxForward(back));
}

bool Play::gateStops()
{
    // OVL1 03a786: a gate stops someone taller than its opening
    if (view_.level().area() == Area::Desert)
        return (currModifier_ & 0x1f) < 0x13;
    if (char_.charid == 1)
        return false;
    int height = char_.rect[2] - char_.rect[0];
    if (char_.charid == 7)
        height += 0x1a;
    else if (char_.charid == 8)
        height += 0x13;
    return int((currModifier_ & 0xff) >> 2) + 6 < height + 7;
}

void Play::bumped(int8_t side, int delta)
{
    // OVL1 03a4b2: pushed out of the wall; bumping into it, or falling if
    // there is nothing under him
    if (char_.alive >= 0 || char_.frame == 0xf2 || char_.frame == 0xf3)
        return;
    char_.x = int16_t(char_.x + delta);
    uint8_t below = currTile_;
    if (tileIsWallLike(below)) {
        int room = tileRoom_;
        int col = tileCol_;
        if (side == -1) {
            --col;
        } else {
            ++col;
            if (room == 0 && col == 10) {
                room = char_.room;
                col = 0;
            }
        }
        below = getTile(room, col, tileRow_);
    }
    if (!tileIsOpen(below) || (view_.level().area() == Area::Temple && wallAt(8)))
        bumpedFloor(side);
    else
        bumpedFall();
}

void Play::bumpedFall()
{
    // OVL1 03a578
    char_.x = int16_t(charDxForward(-8));
    if (char_.action == 4) {
        char_.fallX = 0;
    } else {
        seqtblOffsetChar(0x2d);
        playSeq();
    }
    loadFramDetCol();
}

void Play::bumpedFloor(int8_t side)
{
    // OVL1 03a5aa: on the floor (or with the sword drawn) he stops against
    // the wall; falling fast, he is only moved back
    if (char_.sword != 1 && char_.currRow * 0x3f - char_.y + 0x38 >= 0xf) {
        bumpedFall();
        return;
    }
    setCharY();
    if (char_.fallY >= 0x16) {
        char_.x = int16_t(charDxForward(-10));
        loadFramDetCol();
        return;
    }
    char_.fallY = 0;
    if (char_.alive == 0)
        return;
    int seq;
    const int frame = char_.frame;
    if (char_.sword == 1) {
        // in a fight: his back to the wall he steps forward (0x41), facing it
        // he is held (0x40) or, striking, pushed back (not by a gate open
        // more than 0x40); before a sliding wall it takes his sword (0x5d)
        const int wall = wallNearChar();
        if (char_.direction == side) {
            if (char_.seqId == 0x37 && frame == 0xcf)
                char_.x = int16_t(charDxForward(10));
            char_.x = int16_t(charDxForward(2));
            seq = 0x41;
        } else {
            seq = 0x40;
            if (isStriking(frame, char_.charid)) {
                if (currTile_ == 4 && (currModifier_ & 0xff) > 0x40)
                    seq = -1;
                else
                    char_.x = int16_t(charDxForward(0x10));
            }
        }
        if (wall != 0 && char_.x < wall) {
            seq = 0x5d;
            char_.sword = 0;
        }
    } else if (frame >= 0xf6 && frame <= 0x105) {
        char_.x = int16_t(charDxForward(-3));
        seq = 0x79;
        char_.repeat = 0;
    } else if (frame == 0x18 || frame == 0x19 || (frame > 0x27 && frame < 0x2b) || (frame > 0x65 && frame < 0x6b)) {
        seq = 0x2e;
    } else {
        seq = 0x2f;
    }
    if (seq != -1) {
        seqtblOffsetChar(seq);
        playSeq();
        loadFramDetCol();
    }
    if (seq == 0x40) {
        if (char_.seqStarted != 0x38)
            sound(0xc);
    } else if (char_.charid != 1) {
        isLooseShaken_ = true;   // (03a71e: the guards hear him, DS:6140)
    }
}

} // namespace pop2dos
