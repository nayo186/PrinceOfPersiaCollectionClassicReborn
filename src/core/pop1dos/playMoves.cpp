// The prince's animation and the physics of PRINCE.EXE: sequences (seqtbl),
// frames, tiles around him, falling and landing (code segment 1000, 6000-7d00).

#include "core/pop1dos/play.h"

namespace pop1dos {

namespace {
// Data segment of PRINCE.EXE
constexpr uint16_t kSeqtblOffsets = 0x199A;     // words: where each sequence starts
constexpr uint16_t kFrameTableKid = 0x10F2;     // 5 bytes a frame
constexpr uint16_t kFrameTableGuard = 0x12BF;
constexpr uint16_t kFrameTableCutscene = 0x1676;
constexpr uint16_t kTileDivTbl = 0x23B8;        // column of an x (index: x)
constexpr uint16_t kTileModTbl = 0x24B8;        // place in the column
constexpr uint16_t kTblLine = 0x2386;           // words: first tile of each row
constexpr uint16_t kWallDistFromLeft = 0x25CC;  // by wall type
constexpr uint16_t kWallDistFromRight = 0x25D2;
} // namespace

// seqtbl_offset_char (1000:627e)
void Play::seqtbl_offset_char(int seq)
{
    // The sequences are kept by their own version's offsets (see play_seq)
    char_.currSeq = exe_->word(uint16_t(kSeqtblOffsets + seq * 2));
}

// play_seq (1000:739c): runs the sequence's instructions up to the next frame
void Play::play_seq()
{
    for (;;) {
        const uint8_t item = exe_->nativeByte(char_.currSeq++);
        switch (item) {
        case 0xF1:  // the level is done
            ++nextLevel_;
            break;
        case 0xF2: {  // a sound
            const uint8_t which = exe_->nativeByte(char_.currSeq++);
            // The guards hear the silent "sound", the footsteps and the bumps
            if (which == 0) {
                isGuardNotice_ = 1;
            } else if (which == 1) {
                play_sound(0x17);   // footstep
                isGuardNotice_ = 1;
            } else if (which == 2) {
                play_sound(8);      // bumped
                isGuardNotice_ = 1;
            } else if (which == 3) {
                play_sound(0x12);   // drink
            } else if (which == 4 && soundOn_) {
                // The level's end: its music (none on levels 13 and 15)
                if (currentLevel_ == 4)
                    play_sound(0x20);
                else if (currentLevel_ != 13 && currentLevel_ != 15)
                    play_sound(0x29);
            }
            break;
        }
        case 0xF3:  // he takes the object (potion, sword)
            if (exe_->nativeByte(char_.currSeq++) == 1)
                proc_get_object();
            break;
        case 0xF4:
            knock_ = -1;
            break;
        case 0xF5:
            knock_ = 1;
            break;
        case 0xF6:  // die: nothing to do
            break;
        case 0xF7:  // jump if falling slowly (feather)
            if (isFeatherFall_ == 0) {
                char_.currSeq = uint16_t(char_.currSeq + 2);
                break;
            }
            char_.currSeq = exe_->nativeWord(char_.currSeq);
            break;
        case 0xF8:
            char_.fallX = int8_t(exe_->nativeByte(char_.currSeq++));
            char_.fallY = int8_t(exe_->nativeByte(char_.currSeq++));
            break;
        case 0xF9:
            char_.action = int8_t(exe_->nativeByte(char_.currSeq++));
            break;
        case 0xFA:
            char_.y = uint8_t(char_.y + int8_t(exe_->nativeByte(char_.currSeq++)));
            break;
        case 0xFB:
            char_.x = uint8_t(char_dx_forward(int8_t(exe_->nativeByte(char_.currSeq++))));
            break;
        case 0xFC:  // a row down
            ++char_.currRow;
            start_chompers();
            break;
        case 0xFD:  // a row up
            --char_.currRow;
            start_chompers();
            break;
        case 0xFE:
            char_.direction = int8_t(~char_.direction);
            break;
        case 0xFF:
            char_.currSeq = exe_->nativeWord(char_.currSeq);
            break;
        default:
            char_.frame = item;
            return;
        }
    }
}

// load_frame (1000:72a2): the frame's image, sword, position and flags
void Play::load_frame()
{
    const int frame = char_.frame;
    int add = 0;
    uint16_t at = 0;
    switch (char_.charid) {
    case 0:     // the prince
    case 0x18:  // the mouse
        at = uint16_t(kFrameTableKid + frame * 5);
        break;
    case 1:     // the shadow: the guards' frames for the sword, else the prince's
        at = uint16_t((frame > 0x95 && frame < 0xBE) ? kFrameTableGuard + frame * 5 : kFrameTableKid + frame * 5);
        break;
    case 2:     // a guard
    case 4:     // the skeleton
        if (frame > 0x65 && frame < 0x6B)
            add = 0x46;
        at = uint16_t(kFrameTableGuard + (frame + add) * 5);
        break;
    case 5:     // the princess
    case 6:     // the vizier
        at = uint16_t(kFrameTableCutscene + frame * 5);
        break;
    default:
        return;
    }
    curFrame_.image = exe_->byte(at);
    curFrame_.sword = exe_->byte(uint16_t(at + 1));
    curFrame_.dx = exe_->signedByte(uint16_t(at + 2));
    curFrame_.dy = exe_->signedByte(uint16_t(at + 3));
    curFrame_.flags = exe_->byte(uint16_t(at + 4));
}

// load_fram_det_col (1000:728c)
void Play::load_fram_det_col()
{
    load_frame();
    determine_col();
}

// determine_col (1000:7295)
void Play::determine_col()
{
    char_.currCol = int8_t(get_tile_div_mod_m7(dx_weight()));
}

// dx_weight (1000:733d): where his weight is, by the frame
int Play::dx_weight()
{
    return char_dx_forward(int8_t(curFrame_.dx - (curFrame_.flags & 0x1F)));
}

// char_dx_forward (1000:735b)
int Play::char_dx_forward(int dx)
{
    if (char_.direction < 0)
        dx = -dx;
    return char_.x + dx;
}

// get_tile_div_mod (1000:7538): the column of an x and the place in it
// (obj_xl), from two tables indexed by x (outside them the original reads
// the data around, and so does this)
int Play::get_tile_div_mod(int x)
{
    objXl_ = exe_->byte(uint16_t(kTileModTbl + x));
    return exe_->signedByte(uint16_t(kTileDivTbl + x));
}

// y_to_row_mod4 (1000:757b)
int Play::y_to_row_mod4(int y) const
{
    return (y + 60) / 63 % 4 - 1;
}

// reset_obj_clip (1000:764f)
void Play::reset_obj_clip()
{
    objClipLeft_ = 0;
    objClipTop_ = 0;
    objClipRight_ = 320;
    objClipBottom_ = 192;
}

// load_frame_to_obj (1000:c55c)
void Play::load_frame_to_obj()
{
    reset_obj_clip();
    load_frame();
    objDirection_ = char_.direction;
    objId_ = curFrame_.image;
    objChtab_ = (curFrame_.sword >> 6) + 2;
    objX_ = char_dx_forward(curFrame_.dx) * 2 - 116;
    objY_ = uint8_t(curFrame_.dy + char_.y);
    if (int8_t(curFrame_.flags ^ uint8_t(objDirection_)) >= 0)
        ++objX_;
}

// set_char_collision (1000:786b): his box, from the image's size
void Play::set_char_collision()
{
    int width = 0;
    int height = 0;
    const ImageSet& set = graphics_->sets[size_t(objChtab_)];
    if (size_t(objId_) < set.images.size()) {
        width = set.images[size_t(objId_)].width;
        height = set.images[size_t(objId_)].height;
    }
    charWidthHalf_ = (width + 1) / 2;
    charHeight_ = height;
    charXLeft_ = objX_ / 2 + 58;
    if (char_.direction >= 0)
        charXLeft_ -= charWidthHalf_;
    charXLeftColl_ = charXLeft_;
    charXRight_ = charXRightColl_ = charXLeft_ + charWidthHalf_;
    charTopY_ = objY_ - charHeight_ + 1;
    if (charTopY_ >= 192)
        charTopY_ = 0;
    charTopRow_ = y_to_row_mod4(charTopY_);
    charBottomRow_ = y_to_row_mod4(objY_);
    if (charBottomRow_ == -1)
        charBottomRow_ = 3;
    charColLeft_ = get_tile_div_mod(charXLeft_) < 0 ? 0 : get_tile_div_mod(charXLeft_);
    charColRight_ = get_tile_div_mod(charXRight_) < 10 ? get_tile_div_mod(charXRight_) : 9;
    if (curFrame_.flags & 0x20) {
        // A thin frame
        charXLeftColl_ += 4;
        charXRightColl_ -= 4;
    }
}

// fall_accel (1000:76c4)
void Play::fall_accel()
{
    if (char_.action != 4)
        return;
    if (isFeatherFall_ == 0) {
        char_.fallY = int8_t(char_.fallY + 3);
        if (char_.fallY > 33)
            char_.fallY = 33;
    } else {
        char_.fallY = int8_t(char_.fallY + 1);
        if (char_.fallY > 4)
            char_.fallY = 4;
    }
}

// fall_speed (1000:76f6)
void Play::fall_speed()
{
    char_.y = uint8_t(char_.y + char_.fallY);
    if (char_.action == 4) {
        char_.x = uint8_t(char_dx_forward(char_.fallX));
        load_fram_det_col();
    }
}

// check_action (1000:7715)
void Play::check_action()
{
    const int action = char_.action;
    const int frame = char_.frame;
    if (action == 6)
        return;
    if (action == 5) {
        if (frame != 0x6D)
            return;
    } else if (action == 4) {
        do_fall();
        return;
    } else if (action == 3) {
        if (frame >= 0x66 && frame < 0x6A)
            check_grab();
        return;
    } else if (action == 2) {
        return;
    }
    check_on_floor();
}

// check_on_floor (1000:795d)
void Play::check_on_floor()
{
    if ((curFrame_.flags & 0x40) == 0)
        return;
    if (get_tile_at_char() == kWall)
        in_wall();
    if (tile_is_floor(currTile2_))
        return;
    if (currentLevel_ == 12 && unitedWithShadow_ < 0 && char_.currRow == 0 &&
        (char_.room == 2 || (char_.room == 13 && tileCol_ > 5))) {
        // Level 12, one with his shadow: the floor appears under his feet
        currRoomTile(currTilepos_) = kFloor;
        set_redraw(marks_.full, currTilepos_, 1);
        ++currTilepos_;
        set_redraw(marks_.full, currTilepos_, 1);
        return;
    }
    start_fall();
}

// start_fall (1000:7a01)
void Play::start_fall()
{
    const int frame = char_.frame;
    char_.sword = 0;
    ++char_.currRow;
    start_chompers();
    prevFrame_ = frame;
    int seq = 7;
    if (frame == 9) {
        seq = 7;
    } else if (frame == 0x0D) {
        seq = 0x13;
    } else if (frame == 0x1A) {
        seq = 0x12;
    } else if (frame == 0x2C) {
        seq = 0x15;
    } else if (frame > 0x50 && frame < 0x56) {
        seq = 0x13;
        char_.x = uint8_t(char_dx_forward(5));
        load_fram_det_col();
    } else if (frame > 0x95 && frame < 0xB4) {
        if (char_.charid == 2) {
            if (char_.currRow == 3 && char_.currCol == 10) {
                clear_char();
                return;
            }
            if (char_.fallX < 0) {
                seq = 0x52;
                if (char_.direction < 0 && distance_to_edge_weight() < 8)
                    char_.x = uint8_t(char_dx_forward(-5));
            } else {
                droppedout_ = 0;
                seq = 0x53;
            }
        } else {
            droppedout_ = 1;
            if (char_.direction < 0 && distance_to_edge_weight() < 8)
                char_.x = uint8_t(char_dx_forward(-5));
            seq = 0x51;
        }
    }
    seqtbl_offset_char(seq);
    play_seq();
    load_fram_det_col();
    if (get_tile_at_char() == kWall) {
        in_wall();
    } else if (get_tile_infrontof_char() == kWall) {
        if (prevFrame_ == 0x2C && distance_to_edge_weight() < 6) {
            seqtbl_offset_char(0x68);
            play_seq();
        } else {
            char_.x = uint8_t(char_dx_forward(-1));
        }
        load_fram_det_col();
    }
}

// do_fall (1000:62a4)
void Play::do_fall()
{
    if (isScreaming_ == 0 && char_.fallY > 30) {
        play_sound(1);
        isScreaming_ = 1;
    }
    if (unsigned(char_.y) < unsigned(uint16_t(y_land(char_.currRow)))) {
        check_grab();
        return;
    }
    if (get_tile_at_char() == kWall)
        in_wall();
    if (tile_is_floor(currTile2_))
        land();
    else
        ++char_.currRow;
}

// land (1000:6304)
void Play::land()
{
    isScreaming_ = 0;
    char_.y = uint8_t(y_land(char_.currRow));
    bool onSpikes = false;
    bool dies = false;
    if (get_tile_at_char() == kSpike) {
        onSpikes = true;
    } else {
        if (!tile_is_floor(get_tile_infrontof_char()) && distance_to_edge_weight() < 3)
            char_.x = uint8_t(char_dx_forward(-3));
        start_chompers();
        if (char_.alive < 0) {
            if ((distance_to_edge_weight() >= 12 && get_tile_behind_char() == kSpike) ||
                get_tile_at_char() == kSpike)
                onSpikes = true;
        } else {
            dies = true;
        }
    }
    if (onSpikes && is_spike_harmful() != 0) {
        spiked();
        return;
    }
    if (!dies) {
        if (char_.fallY < 22 || (char_.fallY < 33 && char_.charid == 1)) {
            // A soft landing (the shadow always lands softly)
            int seq = 0x11;
            if (char_.charid >= 2 || char_.sword == 2) {
                char_.sword = 2;
                seq = 0x3F;
            }
            if (char_.charid == 0)
                play_sound(0x11);
            seqtbl_offset_char(seq);
            play_seq();
            char_.fallY = 0;
            return;
        }
        if (char_.fallY < 33) {
            if (char_.charid != 2) {
                if (!take_hp(1)) {
                    // A hard landing: he loses a hit point
                    play_sound(0x10);
                    seqtbl_offset_char(0x14);
                    play_seq();
                    char_.fallY = 0;
                    return;
                }
                // The last hit point: he dies
                play_sound(0);
                seqtbl_offset_char(0x16);
                play_seq();
                char_.fallY = 0;
                return;
            }
        }
    }
    // Too high: dead
    take_hp(100);
    play_sound(0);
    seqtbl_offset_char(0x16);
    play_seq();
    char_.fallY = 0;
}

// spiked (1000:642b)
void Play::spiked()
{
    currRoomModif(currTilepos_) = 0xFF;
    char_.y = uint8_t(y_land(char_.currRow));
    char_.x = uint8_t(x_bump(tileCol_) + 10);
    char_.x = uint8_t(char_dx_forward(8));
    char_.fallY = 0;
    play_sound(0x30);
    take_hp(100);
    seqtbl_offset_char(0x33);
    play_seq();
}

// is_spike_harmful (1000:9f53)
int Play::is_spike_harmful()
{
    const int8_t modifier = int8_t(currRoomModif(currTilepos_));
    if (modifier != 0 && modifier != -1) {
        if (modifier < 0)
            return 1;
        if (modifier < 5)
            return 2;
    }
    return 0;
}

// check_grab (1000:7b61): grabbing a ledge while falling, with Shift
void Play::check_grab()
{
    if (controlShift_ < 0 && char_.fallY < 32 && char_.alive < 0 &&
        unsigned(uint16_t(y_land(char_.currRow))) <= unsigned(char_.y + 25)) {
        const uint8_t oldX = char_.x;
        char_.x = uint8_t(char_dx_forward(-8));
        load_fram_det_col();
        if (!can_grab_front_above()) {
            char_.x = oldX;
        } else {
            char_.x = uint8_t(char_dx_forward(distance_to_edge_weight()));
            char_.y = uint8_t(y_land(char_.currRow));
            char_.fallY = 0;
            seqtbl_offset_char(0x0F);
            play_seq();
            grabTimer_ = 12;
            play_sound(9);
            isScreaming_ = 0;
        }
    }
}

// can_grab_front_above (1000:7c05)
bool Play::can_grab_front_above()
{
    throughTile_ = get_tile_above_char();
    get_tile_front_above_char();
    return can_grab();
}

// can_grab (1000:80a9): is there an edge to hold on to?
bool Play::can_grab()
{
    const uint8_t modifier = currRoomModif(currTilepos_);
    if (throughTile_ == kWall || (throughTile_ == kDoortop && char_.direction >= 0) || tile_is_floor(throughTile_))
        return false;
    if (currTile2_ == kLoose && modifier != 0)
        return false;
    if (currTile2_ == kDoortopWithFloor && char_.direction < 0)
        return false;
    return tile_is_floor(currTile2_);
}

// in_wall (1000:7c15): out of a wall he ended up in
void Play::in_wall()
{
    int delta = distance_to_edge_weight();
    if (delta < 8 && get_tile_infrontof_char() != kWall)
        delta += 4;
    else
        delta = 6 - delta;
    char_.x = uint8_t(char_dx_forward(delta));
    load_fram_det_col();
    get_tile_at_char();
}

// distance_to_edge_weight (1000:7cd2)
int Play::distance_to_edge_weight()
{
    return distance_to_edge(dx_weight());
}

// distance_to_edge (1000:7cdc)
int Play::distance_to_edge(int x)
{
    get_tile_div_mod_m7(x);
    int distance = objXl_;
    if (char_.direction == 0)
        distance = 13 - distance;
    return distance;
}

// get_edge_distance (1000:5e30): how far the edge in front is, and what
// kind it is (edge_type: 0 a drop, 1 a wall, 2 far)
int Play::get_edge_distance()
{
    determine_col();
    load_frame_to_obj();
    set_char_collision();
    int tile = get_tile_at_char();
    int distance = 0;
    bool done = false;
    if (wall_type(tile) != 0) {
        tileCol_ = char_.currCol;
        distance = wall_distance(tile);
        if (distance >= 0) {
            if (distance < 14)
                edgeType_ = 1;
            else {
                edgeType_ = 2;
                distance = 11;
            }
            done = true;
        }
    }
    if (!done) {
        tile = get_tile_infrontof_char();
        if (tile == kDoortop && char_.direction >= 0) {
            edgeType_ = 0;
            distance = distance_to_edge_weight();
        } else {
            if (wall_type(tile) != 0) {
                tileCol_ = infrontx_;
                distance = wall_distance(tile);
                if (distance >= 0) {
                    if (distance < 14)
                        edgeType_ = 1;
                    else {
                        edgeType_ = 2;
                        distance = 11;
                    }
                    done = true;
                }
            }
            if (!done) {
                if (tile == kLoose) {
                    edgeType_ = 0;
                    distance = distance_to_edge_weight();
                } else if (tile == kCloser || tile == kSword || tile == kPotion) {
                    distance = distance_to_edge_weight();
                    if (distance != 0)
                        edgeType_ = 0;
                    else {
                        edgeType_ = 2;
                        distance = 11;
                    }
                } else if (!tile_is_floor(tile)) {
                    edgeType_ = 0;
                    distance = distance_to_edge_weight();
                } else {
                    edgeType_ = 2;
                    distance = 11;
                }
            }
        }
    }
    currTile2_ = tile;
    return distance;
}

// 1000:61c4: how far a wall (gate, mirror...) in his column is
int Play::wall_distance(int tile)
{
    if (tile == kGate && !gate_blocks())
        return -1;
    tileXpos_ = x_bump(tileCol_) + 7;
    const int type = wall_type(tile);
    if (type == 0)
        return -1;
    if (char_.direction < 0)
        return exe_->signedByte(uint16_t(kWallDistFromRight + type)) + charXLeftColl_ - tileXpos_ - 13;
    return exe_->signedByte(uint16_t(kWallDistFromLeft + type)) + tileXpos_ - charXRightColl_;
}

// 1000:622f: the same, looking back
int Play::wall_distance_back(int tile)
{
    const int type = wall_type(tile);
    if (type == 0)
        return 99;
    if (char_.direction < 0)
        return exe_->signedByte(uint16_t(kWallDistFromLeft + type)) + tileXpos_ - charXRightColl_;
    return exe_->signedByte(uint16_t(kWallDistFromRight + type)) + charXLeftColl_ - tileXpos_ - 13;
}

// stuck_lower (1000:853a)
void Play::stuck_lower()
{
    if (get_tile_at_char() == kStuck)
        char_.y = uint8_t(char_.y + 1);
}

// clip_char (1000:8385): what hides part of him (a floor above while he
// climbs, a wall or a door in front)
void Play::clip_char()
{
    const int frame = char_.frame;
    const int action = char_.action;
    const int room = char_.room;
    const int row = char_.currRow;
    reset_obj_clip();
    if (frame >= 0xE0 && frame <= 0xE4) {
        // Frames of the princess's cutscenes: not done yet
        return;
    }
    // The floor above
    if ((get_tile(charTopRow_, charColLeft_, room) == kWall || tile_is_floor(currTile2_)) &&
        ((action == 0 && (frame == 0x4F || frame == 0x51)) ||
         get_tile(charTopRow_, charColRight_, room) == kWall || tile_is_floor(currTile2_))) {
        const int rowBelow = row + 1;
        const int floorY = exe_->signedWord(uint16_t(0x23A4 + rowBelow * 2));
        if (rowBelow == 1 || (unsigned(uint16_t(floorY)) < unsigned(objY_) && floorY - 15 < charTopY_)) {
            charTopY_ = floorY;
            objClipTop_ = floorY;
        }
    }
    // A door just behind his back, or a wall in front: he is cut off at its edge
    const int col = get_tile_div_mod(charXLeftColl_ - 4);
    bool leftEdge = false;
    if (get_tile(row, col + 1, room) == kDoortopWithFloor || currTile2_ == kDoortop) {
        leftEdge = true;
    } else if ((get_tile(row, col, room) == kDoortopWithFloor || currTile2_ == kDoortop) && action != 3 &&
               (action != 4 || frame != 0x6A) && (action != 5 || frame != 0x6B) &&
               (char_.direction >= 0 ||
                (action != 2 && action != 6 && (action != 1 || frame < 0x89 || frame > 0x8C)))) {
        leftEdge = true;
    }
    if (leftEdge) {
        objClipRight_ = (tileCol_ << 5) + 0x20;
        return;
    }
    const int rightCol = get_tile_div_mod(charXRightColl_);
    if (get_tile(row, rightCol, room) != kWall) {
        if (currTile2_ != kMirror || char_.direction != 0)
            return;
    }
    if (get_tile(charTopRow_, rightCol, room) != kWall && currTile2_ != kMirror)
        return;
    if (room != tileRoom_)
        return;
    objClipRight_ = tileCol_ << 5;
}

// ---- Tiles ----

// get_tile (1000:714e): the tile at (row, col) of a room; rows and columns
// outside the room lead to the rooms around. No room: a wall
int Play::get_tile(int row, int col, int room)
{
    tileRoom_ = room;
    tileCol_ = col;
    tileRow_ = row;
    tileRoom_ = find_room_of_tile();
    if (tileRoom_ == 0) {
        currTile2_ = kWall;
    } else {
        get_room_address(tileRoom_);
        currTilepos_ = uint8_t(exe_->word(uint16_t(kTblLine + tileRow_ * 2)) + tileCol_);
        currTile2_ = currRoomTile(currTilepos_) & 0x1F;
    }
    return currTile2_;
}

// find_room_of_tile (1000:71a5)
int Play::find_room_of_tile()
{
    for (;;) {
        if (tileCol_ < 0) {
            tileCol_ += 10;
            if (tileRoom_ != 0)
                tileRoom_ = level_.roomlinks[size_t(tileRoom_ - 1)][0];
        } else if (tileCol_ >= 10) {
            tileCol_ -= 10;
            if (tileRoom_ != 0)
                tileRoom_ = level_.roomlinks[size_t(tileRoom_ - 1)][1];
        } else if (tileRow_ < 0) {
            tileRow_ += 3;
            if (tileRoom_ != 0)
                tileRoom_ = level_.roomlinks[size_t(tileRoom_ - 1)][2];
        } else if (tileRow_ >= 3) {
            tileRow_ -= 3;
            if (tileRoom_ != 0)
                tileRoom_ = level_.roomlinks[size_t(tileRoom_ - 1)][3];
        } else {
            return tileRoom_;
        }
    }
}

// get_tile_infrontof_char (1000:7c54)
int Play::get_tile_infrontof_char()
{
    infrontx_ = int8_t(dir_front() + char_.currCol);
    return get_tile(char_.currRow, infrontx_, char_.room);
}

// get_tile_infrontof2_char (1000:7c78)
int Play::get_tile_infrontof2_char()
{
    infrontx_ = int8_t(dir_front() * 2 + char_.currCol);
    return get_tile(char_.currRow, infrontx_, char_.room);
}

// get_tile_behind_char (1000:7cae)
int Play::get_tile_behind_char()
{
    tileColBehind_ = int8_t(dir_behind() + char_.currCol);
    return get_tile(char_.currRow, tileColBehind_, char_.room);
}

// get_tile_above_char (1000:8159)
int Play::get_tile_above_char()
{
    aboveRow_ = int8_t(char_.currRow - 1);
    return get_tile(aboveRow_, char_.currCol, char_.room);
}

// get_tile_behind_above_char (1000:8174)
int Play::get_tile_behind_above_char()
{
    tileColBehind_ = int8_t(dir_behind() + char_.currCol);
    aboveRow_ = int8_t(char_.currRow - 1);
    return get_tile(aboveRow_, tileColBehind_, char_.room);
}

// get_tile_front_above_char (1000:819d)
int Play::get_tile_front_above_char()
{
    infrontx_ = int8_t(dir_front() + char_.currCol);
    aboveRow_ = int8_t(char_.currRow - 1);
    return get_tile(aboveRow_, infrontx_, char_.room);
}

// tile_is_floor (1000:7770)
bool Play::tile_is_floor(int tile)
{
    switch (tile) {
    case kEmpty:
    case kBigpillarTop:
    case kDoortop:
    case kWall:
    case kLatticeDown:
    case kLatticeSmall:
    case kLatticeLeft:
    case kLatticeRight:
        return false;
    default:
        return true;
    }
}

// wall_type (1000:8117): 1 gate or door top, 2 mirror, 3 chomper, 4 wall
int Play::wall_type(int tile)
{
    switch (tile) {
    case kGate:
    case kDoortopWithFloor:
    case kDoortop:
        return 1;
    case kMirror:
        return 2;
    case kChomper:
        return 3;
    case kWall:
        return 4;
    default:
        return 0;
    }
}

// 1000:5e0b: is the gate low enough to stop him?
bool Play::gate_blocks() const
{
    const uint8_t modifier = level_.bg[size_t((currRoom_ - 1) * 30 + currTilepos_)];
    return (modifier >> 2) + 6 < charHeight_;
}

// char_opp_dist (1000:89b2)
int Play::char_opp_dist() const
{
    if (char_.room != opp_.room)
        return 999;
    int distance = int(opp_.x) - int(char_.x);
    if (char_.direction < 0)
        distance = -distance;
    if (distance >= 0 && char_.direction != opp_.direction)
        distance += 13;
    return distance;
}

} // namespace pop1dos
