// Walls and gates in the prince's way, as PRINCE.EXE finds them
// (code segment 1000, 5700-6100): each frame it marks where walls are in his
// row and the rows above and below, and he bumps into the ones he reaches.

#include "core/pop1dos/play.h"

namespace pop1dos {

namespace {
constexpr uint16_t kWallDistFromLeft = 0x25CC;  // by wall type (DS)
constexpr uint16_t kWallDistFromRight = 0x25D2;
} // namespace

// check_collisions (1000:57b8)
void Play::check_collisions()
{
    bumpColRightOfWall_ = -1;
    bumpColLeftOfWall_ = -1;
    if (char_.action == 7)
        return;
    collisionRow_ = char_.currRow;
    move_coll_to_prev();
    prevCollisionRow_ = collisionRow_;
    const int right = get_tile_div_mod_m7(charXRightColl_) + 2;
    rightCheckedCol_ = right < 12 ? right : 11;
    leftCheckedCol_ = int8_t(get_tile_div_mod_m7(charXLeftColl_) - 1);
    get_row_collision_data(collisionRow_, currRowCollRoom_, currRowCollFlags_);
    get_row_collision_data(collisionRow_ + 1, belowRowCollRoom_, belowRowCollFlags_);
    get_row_collision_data(collisionRow_ - 1, aboveRowCollRoom_, aboveRowCollFlags_);
    for (int col = 9; col >= 0; --col) {
        if (currRowCollRoom_[size_t(col)] < 0 || prevCollRoom_[size_t(col)] != currRowCollRoom_[size_t(col)])
            continue;
        // He has just reached the left side of a wall, or its right side
        if ((prevCollFlags_[size_t(col)] & 0x0F) == 0 && (currRowCollFlags_[size_t(col)] & 0x0F) != 0)
            bumpColLeftOfWall_ = col;
        if ((prevCollFlags_[size_t(col)] & 0xF0) == 0 && (currRowCollFlags_[size_t(col)] & 0xF0) != 0)
            bumpColRightOfWall_ = col;
    }
}

// clear_coll_rooms (1000:5db5), as a level starts: no walls remembered
void Play::clear_coll_rooms()
{
    prevCollRoom_.fill(-1);
    currRowCollRoom_.fill(-1);
    belowRowCollRoom_.fill(-1);
    aboveRowCollRoom_.fill(-1);
    prevCollisionRow_ = -1;
}

// move_coll_to_prev (1000:5893): the last frame's walls of the row he is in now
void Play::move_coll_to_prev()
{
    const std::array<int8_t, 10>* rooms = &currRowCollRoom_;
    const std::array<uint8_t, 10>* flags = &currRowCollFlags_;
    if (collisionRow_ != prevCollisionRow_ && collisionRow_ + 3 != prevCollisionRow_ &&
        collisionRow_ - 3 != prevCollisionRow_) {
        if (collisionRow_ + 1 == prevCollisionRow_ || collisionRow_ - 2 == prevCollisionRow_) {
            rooms = &aboveRowCollRoom_;
            flags = &aboveRowCollFlags_;
        } else {
            rooms = &belowRowCollRoom_;
            flags = &belowRowCollFlags_;
        }
    }
    prevCollRoom_ = *rooms;
    prevCollFlags_ = *flags;
    belowRowCollRoom_.fill(-1);
    aboveRowCollRoom_.fill(-1);
    currRowCollRoom_.fill(-1);
}

// get_row_collision_data (1000:5939): for each column near him, whether a
// wall's left side is left of his right side (0x0F) and a wall's right side
// right of his left side (0xF0)
void Play::get_row_collision_data(int row, std::array<int8_t, 10>& rooms, std::array<uint8_t, 10>& flags)
{
    const int room = char_.room;
    int col = leftCheckedCol_;
    tileXpos_ = x_bump(col) + 7;
    for (; col <= rightCheckedCol_; ++col) {
        const int leftWall = get_left_wall_xpos(row, col, room);
        const int rightWall = get_right_wall_xpos(row, col, room);
        flags[size_t(tileCol_)] = uint8_t((leftWall < charXRightColl_ ? 0x0F : 0) | (charXLeftColl_ < rightWall ? 0xF0 : 0));
        rooms[size_t(tileCol_)] = int8_t(tileRoom_);
        tileXpos_ += 14;
    }
}

// get_left_wall_xpos (1000:59da)
int Play::get_left_wall_xpos(int row, int col, int room)
{
    const int type = wall_type(get_tile(row, col, room));
    if (type == 0)
        return 0xFF;
    return exe_->signedByte(uint16_t(kWallDistFromLeft + type)) + tileXpos_;
}

// get_right_wall_xpos (1000:5a13)
int Play::get_right_wall_xpos(int row, int col, int room)
{
    const int type = wall_type(get_tile(row, col, room));
    if (type == 0)
        return 0;
    return tileXpos_ - exe_->signedByte(uint16_t(kWallDistFromRight + type)) + 13;
}

// check_bumped (1000:5a51)
void Play::check_bumped()
{
    if (char_.action == 2 || char_.action == 6 || (char_.frame >= 0x87 && char_.frame <= 0x94))
        return;
    if (bumpColLeftOfWall_ >= 0)
        check_bumped_look_right();
    else if (bumpColRightOfWall_ >= 0)
        check_bumped_look_left();
}

// check_bumped_look_left (1000:5a86)
void Play::check_bumped_look_left()
{
    if ((char_.sword == 2 || char_.direction < 0) && is_obstacle_at_col(bumpColRightOfWall_))
        bumped(get_right_wall_xpos(tileRow_, tileCol_, tileRoom_) - charXLeftColl_, 0);
}

// check_bumped_look_right (1000:5abe)
void Play::check_bumped_look_right()
{
    if ((char_.sword == 2 || char_.direction == 0) && is_obstacle_at_col(bumpColLeftOfWall_))
        bumped(get_left_wall_xpos(tileRow_, tileCol_, tileRoom_) - charXRightColl_, -1);
}

// is_obstacle_at_col (1000:5af7)
bool Play::is_obstacle_at_col(int col)
{
    int row = char_.currRow;
    if (row < 0)
        row += 3;
    if (row > 2)
        row -= 3;
    get_tile(row, col, currRowCollRoom_[size_t(col)]);
    return is_obstacle();
}

// is_obstacle (1000:5b32)
bool Play::is_obstacle()
{
    if (currTile2_ == kPotion)
        return false;
    if (currTile2_ == kGate) {
        if (!gate_blocks())
            return false;
    } else if (currTile2_ == kChomper) {
        if (currRoomModif(currTilepos_) != 2)
            return false;
    } else if (currTile2_ == kMirror && char_.charid == 0 && char_.frame >= 0x27 && char_.frame <= 0x2B &&
               char_.direction < 0) {
        // He jumps through the mirror (level 4): his shadow comes out of it
        currRoomModif(currTilepos_) = 0x56;
        jumpedThroughMirror_ = -1;
        return false;
    }
    tileXpos_ = adjust_for_room_offset(x_bump(tileCol_)) + 7;
    return true;
}

// 1000:5bb9: x of a tile of the rooms beside, seen from the drawn one
int Play::adjust_for_room_offset(int x)
{
    if (tileRoom_ != drawnRoom_) {
        if (tileRoom_ == roomL_ || tileRoom_ == roomBL_)
            x -= 140;
        else if (tileRoom_ == roomR_ || tileRoom_ == roomBR_)
            x += 140;
    }
    return x;
}

// bumped (1000:5bfc)
void Play::bumped(int delta, int pushDirection)
{
    if (char_.alive >= 0 || char_.frame == 0xB1)
        return;
    char_.x = uint8_t(char_.x + delta);
    if (pushDirection < 0) {
        if (currTile2_ == kWall) {
            --tileCol_;
            get_tile(tileRow_, tileCol_, tileRoom_);
        }
    } else if (currTile2_ == kDoortop || currTile2_ == kDoortopWithFloor || currTile2_ == kWall) {
        ++tileCol_;
        if (tileRoom_ == 0 && tileCol_ == 10) {
            tileRoom_ = char_.room;
            tileCol_ = 0;
        }
        get_tile(tileRow_, tileCol_, tileRoom_);
    }
    if (tile_is_floor(currTile2_))
        bumped_floor(pushDirection);
    else
        bumped_fall();
}

// bumped_fall (1000:5c98)
void Play::bumped_fall()
{
    const int action = char_.action;
    char_.x = uint8_t(char_dx_forward(-4));
    if (action == 4) {
        char_.fallX = 0;
    } else {
        seqtbl_offset_char(0x2D);
        play_seq();
    }
    bumped_sound();
}

// bumped_floor (1000:5cd4)
void Play::bumped_floor(int pushDirection)
{
    if (char_.sword != 2 && uint16_t(y_land(char_.currRow) - char_.y) >= 15) {
        bumped_fall();
        return;
    }
    char_.y = uint8_t(y_land(char_.currRow));
    if (char_.fallY >= 22) {
        char_.x = uint8_t(char_dx_forward(-5));
        return;
    }
    char_.fallY = 0;
    if (char_.alive == 0)
        return;
    int seq;
    if (char_.sword == 2) {
        if (pushDirection == char_.direction) {
            seqtbl_offset_char(0x41);
            play_seq();
            char_.x = uint8_t(char_dx_forward(1));
            return;
        }
        seq = 0x40;
    } else {
        const int frame = char_.frame;
        if (frame == 0x18 || frame == 0x19 || (frame > 0x27 && frame < 0x2B) || (frame > 0x65 && frame < 0x6B))
            seq = 0x2E;
        else
            seq = 0x2F;
    }
    seqtbl_offset_char(seq);
    play_seq();
    bumped_sound();
}

// bumped_sound (1000:5da5)
void Play::bumped_sound()
{
    play_sound(8);
}

// check_gate_push (1000:5fe7): a gate closing on him pushes him out
void Play::check_gate_push()
{
    const int frame = char_.frame;
    if (char_.action != 7 && frame != 0x0F && (frame <= 0x6B || frame >= 0x6F))
        return;
    get_tile_at_char();
    const int origCol = tileCol_;
    if (currTile2_ != kGate) {
        --tileCol_;
        if (get_tile(tileRow_, tileCol_, tileRoom_) != kGate)
            return;
    }
    if ((currRowCollFlags_[size_t(tileCol_)] & prevCollFlags_[size_t(tileCol_)]) == 0xFF && gate_blocks()) {
        bumped_sound();
        char_.x = uint8_t(char_.x - ((origCol <= tileCol_ ? 10 : 0) - 5));
    }
}

} // namespace pop1dos
