// Walls, gates and bumping into them (see play.h)

#include "core/pop2dos/play.h"

#include <algorithm>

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
    collisionRow_ = char_.currRow;
    moveCollToPrev();
    prevCollisionRow_ = collisionRow_;
    colRightChecked_ = int8_t(std::min(xToCol(collRight_) + 4, 11));
    colLeftChecked_ = int8_t(xToCol(collLeft_) - 2);
    getRowCollisionData(collisionRow_, currRow_);
    getRowCollisionData(collisionRow_ + 1, belowRow_);
    getRowCollisionData(collisionRow_ - 1, aboveRow_);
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
                const int x = leftWallX(tileRow_, tileCol_, tileRoom_);
                bumped(-1, x - collRight_);
            }
        }
    } else if (bumpColRightOfWall_ >= 0) {
        // 03a312
        if (char_.sword == 1 || char_.direction != 0) {
            if (isObstacleAtCol(bumpColRightOfWall_)) {
                const int x = rightWallX(tileRow_, tileCol_, tileRoom_);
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
    const uint8_t type = getTile(currRow_.room[col], col, row);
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
    if (!tileIsOpen(below))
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
    // OVL1 03a5aa (with the sword drawn: with the guards)
    (void)side;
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
    if (frame >= 0xf6 && frame <= 0x105) {
        char_.x = int16_t(charDxForward(-3));
        seq = 0x79;
        char_.repeat = 0;
    } else if (frame == 0x18 || frame == 0x19 || (frame > 0x27 && frame < 0x2b) || (frame > 0x65 && frame < 0x6b)) {
        seq = 0x2e;
    } else {
        seq = 0x2f;
    }
    seqtblOffsetChar(seq);
    playSeq();
    loadFramDetCol();
}

} // namespace pop2dos
