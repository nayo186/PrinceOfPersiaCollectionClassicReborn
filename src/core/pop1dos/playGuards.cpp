// The guards, the shadow, the skeleton and the mouse, as PRINCE.EXE moves
// them: entering and leaving the rooms, seeing the prince, what they decide
// to do (autocontrol_*), the mirror of level 4 and the guard's hit points.

#include "core/pop1dos/play.h"

#include <cstdlib>
#include <utility>

namespace pop1dos {

namespace {
// Data segment of PRINCE.EXE
constexpr uint16_t kExtraStrength = 0x0FD4;     // 12 words: hit points by skill
constexpr uint16_t kTblGuardHp = 0x0FEC;        // 16 bytes: hit points by level
constexpr uint16_t kStrikeProb = 0x0F44;        // the guards' skills: 12 words each
constexpr uint16_t kRestrikeProb = 0x0F5C;
constexpr uint16_t kBlockProb = 0x0F74;
constexpr uint16_t kImpBlockProb = 0x0F8C;
constexpr uint16_t kAdvProb = 0x0FA4;
constexpr uint16_t kInitShad6 = 0x0FFC;         // 7 bytes each: frame, x, y, direction, column, row, action
constexpr uint16_t kInitShad5 = 0x1004;
constexpr uint16_t kInitShad12 = 0x100C;
constexpr uint16_t kShadDrinkMove = 0x1014;     // level 5: the shadow's moves (time, move)
constexpr uint8_t kNone = 0x56;                 // direction of nobody (dir_56_none)
constexpr int kSetGuard = 5;
} // namespace

// ---- Into and out of the rooms ----

// do_init_shad (1000:3b00)
void Play::do_init_shad(int seq, uint16_t source)
{
    char_.frame = exe_->byte(source);
    char_.x = exe_->byte(uint16_t(source + 1));
    char_.y = exe_->byte(uint16_t(source + 2));
    char_.direction = exe_->signedByte(uint16_t(source + 3));
    char_.currCol = exe_->signedByte(uint16_t(source + 4));
    char_.currRow = exe_->signedByte(uint16_t(source + 5));
    char_.action = exe_->signedByte(uint16_t(source + 6));
    seqtbl_offset_char(seq);
    char_.charid = 1;
    demoTime_ = 0;
    guardSkill_ = 3;
    guardhpDelta_ = guardhpCurr_ = guardhpMax_ = 4;
    saveshad();
}

// get_guard_hp (1000:3b44)
void Play::get_guard_hp()
{
    const int hp = exe_->word(uint16_t(kExtraStrength + guardSkill_ * 2)) + exe_->byte(uint16_t(kTblGuardHp + currentLevel_));
    guardhpDelta_ = guardhpCurr_ = guardhpMax_ = hp;
}

// check_shadow (1000:3b64): as the room shown changes
void Play::check_shadow()
{
    offguard_ = 0;
    if (currentLevel_ == 12) {
        if (unitedWithShadow_ == 0 && drawnRoom_ == 15) {
            char_.room = uint8_t(drawnRoom_);
            if (get_tile(0, 1, 15) == kSword)
                return;
            shadowInitialized_ = 0;
            do_init_shad(7, kInitShad12);   // he falls in
            return;
        }
    } else if (currentLevel_ == 6) {
        char_.room = uint8_t(drawnRoom_);
        if (drawnRoom_ == 1) {
            if (leveldoorOpen_ != 0x4D) {
                play_sound(0x19);
                leveldoorOpen_ = 0x4D;
            }
            do_init_shad(2, kInitShad6);    // he stands
            return;
        }
    } else if (currentLevel_ == 5) {
        char_.room = uint8_t(drawnRoom_);
        if (drawnRoom_ == 24) {
            if (get_tile(0, 3, 24) != kPotion)
                return;
            do_init_shad(2, kInitShad5);
            return;
        }
    }
    enter_guard();
}

// enter_guard (1000:3c12): the room's guard, as it was left
void Play::enter_guard()
{
    const size_t room = size_t(drawnRoom_ - 1);
    if (drawnRoom_ < 1 || drawnRoom_ > Level::kRooms)
        return;
    const uint8_t tile = level_.guardsTile[room];
    if (tile >= 30)
        return;
    char_.room = uint8_t(drawnRoom_);
    char_.currRow = int8_t(tile / 10);
    char_.y = uint8_t(y_land(char_.currRow));
    char_.x = level_.guardsX[room];
    char_.currCol = int8_t(get_tile_div_mod_m7(char_.x));
    char_.direction = int8_t(level_.guardsDir[room]);
    // A guard's colour (VGA, plain guards only)
    currGuardColor_ = graphics_->guardType == 0 ? level_.guardsColor[room] : 0;
    char_.charid = currentLevel_ == 3 ? 4 : 2;
    if (level_.guardsSeqHi[room] == 0) {
        int seq;
        if (char_.charid == 4) {
            char_.sword = 2;
            seq = 0x3F;     // the skeleton stands with his sword
        } else {
            char_.sword = 0;
            seq = 0x4D;     // the guard stands
        }
        seqtbl_offset_char(seq);
    } else {
        char_.currSeq = uint16_t(level_.guardsSeqHi[room] << 8 | level_.guardsSeqLo[room]);
    }
    play_seq();
    guardSkill_ = level_.guardsSkill[room];
    if (guardSkill_ >= 12)
        guardSkill_ = 3;
    const int frame = char_.frame;
    if (frame == 0xB9 || frame == 0xB1 || frame == 0xB2) {
        // He was left dead
        char_.alive = 1;
        draw_guard_hp(guardhpCurr_, 0);
        guardhpCurr_ = 0;
    } else {
        char_.alive = -1;
        justblocked_ = 0;
        guardRefrac_ = 0;
        isGuardNotice_ = 0;
        get_guard_hp();
    }
    char_.fallY = 0;
    char_.fallX = 0;
    char_.action = 1;
    saveshad();
}

// leave_guard (1000:3df5)
void Play::leave_guard()
{
    if (guard_.direction == int8_t(kNone) || guard_.charid == 1 || guard_.charid == 0x18)
        return;
    if (guard_.room < 1 || guard_.room > Level::kRooms)
        return;
    const size_t room = size_t(guard_.room - 1);
    level_.guardsTile[room] = uint8_t(get_tilepos(guard_.currRow, 0));
    level_.guardsColor[room] = uint8_t(currGuardColor_);
    level_.guardsX[room] = guard_.x;
    level_.guardsDir[room] = uint8_t(guard_.direction);
    level_.guardsSkill[room] = uint8_t(guardSkill_);
    if (guard_.alive < 0) {
        level_.guardsSeqHi[room] = 0;
    } else {
        level_.guardsSeqLo[room] = uint8_t(guard_.currSeq);
        level_.guardsSeqHi[room] = uint8_t(guard_.currSeq >> 8);
    }
    guard_.direction = int8_t(kNone);
    draw_guard_hp(guardhpCurr_, 0);
    guardhpCurr_ = 0;
}

// follow_guard (1000:3e9e)
void Play::follow_guard()
{
    level_.guardsTile[size_t(kid_.room - 1)] = 0xFF;
    level_.guardsTile[size_t(guard_.room - 1)] = 0xFF;
    loadshad();
    goto_other_room(roomleaveResult_);
    saveshad();
}

// check_guard_fallout (1000:3d69): a guard fallen out of the room
void Play::check_guard_fallout()
{
    if (guard_.direction == int8_t(kNone) || guard_.y < 211)
        return;
    if (guard_.charid == 1) {
        if (guard_.action == 4) {
            loadshad();
            clear_char();
            saveshad();
        }
        return;
    }
    if (guard_.charid == 4) {
        // The skeleton falls into the room below: it waits there in room 3
        guard_.room = level_.roomlinks[size_t(guard_.room - 1)][3];
        if (guard_.room == 3) {
            guard_.x = 0x85;
            guard_.currRow = 1;
            guard_.direction = 0;
            guard_.alive = -1;
            leave_guard();
            return;
        }
    }
    on_guard_killed();
    level_.guardsTile[size_t(drawnRoom_ - 1)] = 0xFF;
    guard_.direction = int8_t(kNone);
    draw_guard_hp(guardhpCurr_, 0);
    guardhpCurr_ = 0;
}

// 1000:5597: each guard's x from his tile and no sequence, as the level starts
void Play::init_guards_x()
{
    for (size_t room = 0; room < size_t(Level::kRooms); ++room) {
        if (level_.guardsTile[room] < 30) {
            level_.guardsX[room] = uint8_t(x_bump(level_.guardsTile[room] % 10) + 14);
            level_.guardsSeqHi[room] = 0;
        }
    }
}

// check_skel (1000:491f): level 3, the skeleton gets up when the exit door
// is open and the prince comes near
void Play::check_skel()
{
    if (currentLevel_ != 3 || guard_.direction != int8_t(kNone) || drawnRoom_ != 1 || leveldoorOpen_ == 0 ||
        (kid_.currCol != 2 && kid_.currCol != 3))
        return;
    if (get_tile(1, 5, drawnRoom_) != kSkeleton)
        return;
    currRoomTile(currTilepos_) = kFloor;
    // The two tiles are drawn again (with a wipe of 24 lines, 1000:91dc: here
    // every frame is drawn whole)
    set_redraw(marks_.full, currTilepos_, 1);
    ++currTilepos_;
    set_redraw(marks_.full, currTilepos_, 1);
    char_.room = uint8_t(drawnRoom_);
    char_.currRow = 1;
    char_.y = uint8_t(y_land(1));
    char_.currCol = 5;
    char_.x = uint8_t(x_bump(5) + 14);
    char_.direction = -1;
    seqtbl_offset_char(0x58);
    play_seq();
    play_sound(0x2C);
    guardSkill_ = 2;
    char_.alive = -1;
    guardhpCurr_ = guardhpMax_ = 3;
    char_.fallY = 0;
    char_.fallX = 0;
    guardRefrac_ = 0;
    isGuardNotice_ = 0;
    char_.sword = 2;
    char_.charid = 4;
    saveshad();
}

// check_can_guard_see_kid (1000:55dd): 0 no, 1 only through something he
// cannot cross, 2 yes
void Play::check_can_guard_see_kid()
{
    const int kidFrame = kid_.frame;
    if (guard_.charid == 0x18)
        return;
    if ((guard_.charid == 1 && currentLevel_ != 12) || kidFrame == 0 || (kidFrame > 0xDA && kidFrame < 0xE5) ||
        guard_.direction == int8_t(kNone) || kid_.alive >= 0 || guard_.alive >= 0 || kid_.room != guard_.room ||
        kid_.currRow != guard_.currRow) {
        canGuardSeeKid_ = 0;
        return;
    }
    canGuardSeeKid_ = 2;
    int left = x_bump(kid_.currCol) + 7;
    int right = x_bump(guard_.currCol) + 7;
    if (right < left)
        std::swap(left, right);
    if (get_tile_at_kid(left) == kWall)
        left += 14;
    if (get_tile_at_kid(right) == kGate)
        right -= 14;
    for (; left <= right; left += 14) {
        const int tile = get_tile_at_kid(left);
        if (tile == kWall || currTile2_ == kDoortopWithFloor || currTile2_ == kDoortop) {
            canGuardSeeKid_ = 0;
            return;
        }
        if (currTile2_ == kLoose || currTile2_ == kChomper ||
            (currTile2_ == kGate && currRoomModif(currTilepos_) < 0x70) || !tile_is_floor(currTile2_))
            canGuardSeeKid_ = 1;
    }
}

// 1000:571d
int Play::get_tile_at_kid(int x)
{
    return get_tile(kid_.currRow, get_tile_div_mod_m7(x), kid_.room);
}

// ---- A frame of the guard ----

// play_guard_frame (1000:1103)
void Play::play_guard_frame()
{
    if (guard_.direction == int8_t(kNone))
        return;
    loadshad_and_opp();
    load_fram_det_col();
    check_killed_shadow();
    play_guard();
    if (char_.room == drawnRoom_) {
        play_seq();
        if (char_.x >= 44 && char_.x < 211) {
            fall_accel();
            fall_speed();
            load_frame_to_obj();
            load_fram_det_col();
            set_char_collision();
            check_guard_bumped();
            check_action();
            check_press();
            check_spike_below();
            check_spiked();
            check_chomped_guard();
        }
    }
    saveshad();
}

// play_guard (1000:7ed9)
void Play::play_guard()
{
    if (char_.charid == 0x18) {
        autocontrol_opponent();
        return;
    }
    if (char_.alive < 0) {
        if (guardhpCurr_ != 0) {
            autocontrol_opponent();
            control();
            return;
        }
        char_.alive = 0;
        on_guard_killed();
    }
    if (char_.charid == 1)
        clear_char();
    autocontrol_opponent();
    control();
}

// on_guard_killed (1000:8748)
void Play::on_guard_killed()
{
    if (currentLevel_ == 0) {
        // The demo: its end
        checkpoint_ = 1;
        demoTime_ = 0;
        demoIndex_ = 0;
        return;
    }
    if (currentLevel_ == 13) {
        // Jaffar: the exit door opens
        flashColor_ = 15;
        flashTime_ = 18;
        isShowTime_ = 1;
        leveldoorOpen_ = 2;
        play_sound(0x2B);
        return;
    }
    if (char_.charid == 1)
        return;
    play_sound(0x25);
}

// clear_char (1000:8794)
void Play::clear_char()
{
    char_.direction = int8_t(kNone);
    char_.alive = 0;
    char_.action = 0;
    draw_guard_hp(guardhpCurr_, 0);
    guardhpCurr_ = 0;
}

// check_killed_shadow (1000:88bd)
void Play::check_killed_shadow()
{
    if (currentLevel_ == 12 && (opp_.charid | char_.charid) == 1 && char_.alive < 0 && opp_.alive >= 0) {
        flashColor_ = 15;
        flashTime_ = 5;
        take_hp(100);
    }
}

// bump_into_opponent (1000:552e): the prince without a sword bumps into a guard with one
void Play::bump_into_opponent()
{
    if (canGuardSeeKid_ < 2 || char_.sword != 0 || opp_.sword == 0 || opp_.action >= 2 ||
        char_.direction == opp_.direction)
        return;
    if (std::abs(char_opp_dist()) < 16) {
        char_.y = uint8_t(y_land(char_.currRow));
        char_.fallY = 0;
        seqtbl_offset_char(0x2F);
        play_seq();
    }
}

// check_guard_bumped (1000:6077): a guard pushed against a wall (its first
// check, DS:4e6e, is never set)
void Play::check_guard_bumped()
{
    if (char_.action != 1 || char_.alive >= 0 || char_.sword < 2)
        return;
    bool near = get_tile_at_char() == kWall || currTile2_ == kDoortopWithFloor ||
                (currTile2_ == kGate && gate_blocks());
    if (!near) {
        if (char_.direction < 0)
            return;
        --tileCol_;
        if (get_tile(tileRow_, tileCol_, tileRoom_) != kDoortopWithFloor &&
            (currTile2_ != kGate || !gate_blocks()))
            return;
    }
    load_frame_to_obj();
    set_char_collision();
    if (!is_obstacle())
        return;
    const int delta = wall_distance_back(currTile2_);
    if (delta < 0 && delta > -13) {
        char_.x = uint8_t(char_dx_forward(-delta));
        seqtbl_offset_char(0x41);
        play_seq();
        load_fram_det_col();
    }
}

// check_chomped_guard (1000:613d)
void Play::check_chomped_guard()
{
    get_tile_at_char();
    if (!check_chomped_here()) {
        ++tileCol_;
        get_tile(tileRow_, tileCol_, tileRoom_);
        check_chomped_here();
    }
}

// 1000:6164
bool Play::check_chomped_here()
{
    if (currTile2_ != kChomper || (currRoomModif(currTilepos_) & 0x7F) != 2)
        return false;
    tileXpos_ = x_bump(tileCol_) + 7;
    if (get_left_wall_xpos(tileRow_, tileCol_, tileRoom_) < charXRightColl_ &&
        get_right_wall_xpos(tileRow_, tileCol_, tileRoom_) > charXLeftColl_) {
        chomped();
        return true;
    }
    return false;
}

// ---- The mirror of level 4 ----

// check_mirror (1000:541c), from draw_people: the prince's image in the mirror
void Play::check_mirror()
{
    if (jumpedThroughMirror_ == -1) {
        jump_through_mirror();
        return;
    }
    if (get_tile_at_char() != kMirror)
        return;
    loadkid();
    load_frame();
    check_mirror_image();
    if (distanceMirror_ < 0)
        return;
    load_frame_to_obj();
    reset_obj_clip();
    const int clipTop = exe_->word(uint16_t(0x23A6 + char_.currRow * 2));
    if (clipTop < objY_) {
        objClipTop_ = clipTop;
        objClipLeft_ = char_.currCol * 32 + 9;
        add_objtable(4);
    }
}

// check_mirror_image (1000:54df): the prince mirrored at the mirror
void Play::check_mirror_image()
{
    const int xpos = x_bump(char_.currCol) + 10;
    int distance = distance_to_edge_weight();
    if (char_.direction >= 0)
        distance = uint8_t(~distance) + 14;
    distanceMirror_ = int8_t(distance - 2);
    char_.x = uint8_t(xpos * 2 - char_.x);
    char_.direction = int8_t(~char_.direction);
}

// jump_through_mirror (1000:548e)
void Play::jump_through_mirror()
{
    loadkid();
    load_frame();
    check_mirror_image();
    jumpedThroughMirror_ = 0;
    char_.charid = 1;
    play_sound(0x2D);
    saveshad();
    guardhpMax_ = guardhpCurr_ = hitpMax_;
    hitpCurr_ = 1;
    draw_guard_hp(guardhpMax_, guardhpCurr_);
}

// mouse_arrives (1000:573e): level 8, the mouse comes to open the gate
void Play::mouse_arrives()
{
    loadkid();
    char_.charid = 0x18;
    char_.x = 200;
    char_.currRow = 0;
    char_.y = uint8_t(y_land(0));
    char_.alive = -1;
    char_.direction = -1;
    guardhpCurr_ = 1;
    seqtbl_offset_char(0x69);
    play_seq();
    saveshad();
}

// draw_guard_hp (1000:1314): triangles 0 to curr-1 drawn, curr to max-1
// erased (they are drawn with the bottom bar)
void Play::draw_guard_hp(int max, int curr)
{
    const int charid = guard_.charid;
    if (charid == 4 || charid == 0x18 || (charid == 1 && currentLevel_ != 12))
        return;
    for (int i = curr; i < max; ++i) {
        if (i >= 0 && size_t(i) < guardTriangles_.size())
            guardTriangles_[size_t(i)] = false;
    }
    for (int i = 0; i < curr; ++i) {
        if (size_t(i) < guardTriangles_.size())
            guardTriangles_[size_t(i)] = true;
    }
}

// control_guard_inactive (1000:8987)
void Play::control_guard_inactive()
{
    if (char_.frame != 0xA6 || controlDown_ >= 0)
        return;
    if (controlForward_ < 0) {
        draw_sword();
    } else {
        controlDown_ = 1;
        seqtbl_offset_char(0x50);
    }
}

// ---- What the guards decide (1000:4206 on) ----

void Play::move_0_nothing()
{
    controlShift_ = controlY_ = controlX_ = controlShift2_ = 0;
    controlDown_ = controlUp_ = controlBackward_ = controlForward_ = 0;
}

void Play::move_1_forward()
{
    controlX_ = -1;
    controlForward_ = -1;
}

void Play::move_2_backward()
{
    controlBackward_ = -1;
    controlX_ = 1;
}

void Play::move_3_up()
{
    controlY_ = -1;
    controlUp_ = -1;
}

void Play::move_4_down()
{
    controlDown_ = -1;
    controlY_ = 1;
}

void Play::move_up_back()
{
    controlUp_ = -1;
    move_2_backward();
}

void Play::move_down_back()
{
    controlDown_ = -1;
    move_2_backward();
}

void Play::move_down_forw()
{
    controlDown_ = -1;
    move_1_forward();
}

void Play::move_6_shift()
{
    controlShift_ = -1;
    controlShift2_ = -1;
}

void Play::move_7()
{
    controlShift_ = 0;
}

// autocontrol_opponent (1000:4276)
void Play::autocontrol_opponent()
{
    move_0_nothing();
    const int charid = char_.charid;
    if (charid == 0) {
        autocontrol_guard();    // autocontrol_kid (1000:435f)
        return;
    }
    if (justblocked_ != 0)
        --justblocked_;
    if (kidSwordStrike_ != 0)
        --kidSwordStrike_;
    if (guardRefrac_ != 0)
        --guardRefrac_;
    if (charid == 0x18) {
        autocontrol_mouse();
    } else if (charid == 4) {
        char_.sword = 2;        // autocontrol_skeleton (1000:4350)
        autocontrol_guard();
    } else if (charid == 1) {
        autocontrol_shadow();
    } else {
        autocontrol_guard();    // Jaffar too (1000:435a)
    }
}

// autocontrol_mouse (1000:42eb)
void Play::autocontrol_mouse()
{
    if (char_.direction == int8_t(kNone))
        return;
    if (char_.action == 0) {
        if (char_.x >= 200)
            clear_char();
    } else if (char_.x < 166) {
        seqtbl_offset_char(0x6B);
        play_seq();
    }
}

// autocontrol_shadow (1000:431d)
void Play::autocontrol_shadow()
{
    if (currentLevel_ == 4)
        autocontrol_shadow_level4();
    else if (currentLevel_ == 5)
        autocontrol_shadow_level5();
    else if (currentLevel_ == 6)
        autocontrol_shadow_level6();
    else if (currentLevel_ == 12)
        autocontrol_shadow_level12();
}

// autocontrol_guard (1000:4364)
void Play::autocontrol_guard()
{
    if (char_.sword < 2)
        autocontrol_guard_inactive();
    else
        autocontrol_guard_active();
}

// autocontrol_guard_inactive (1000:4376): he draws his sword when he sees
// the prince, or turns when he hears him behind
void Play::autocontrol_guard_inactive()
{
    if (kid_.alive >= 0)
        return;
    const int distance = char_opp_dist();
    if (opp_.currRow != char_.currRow || uint16_t(distance) < uint16_t(-8)) {
        if (isGuardNotice_ == 0) {
            if (distance < 0)
                return;
        } else {
            isGuardNotice_ = 0;
            if (distance < 0) {
                if (uint16_t(distance) < uint16_t(-4))
                    move_4_down();
                return;
            }
        }
    }
    if (canGuardSeeKid_ != 0 && (currentLevel_ != 13 || guardNoticeTimer_ == 0))
        move_down_forw();
}

// autocontrol_guard_active (1000:43dc)
void Play::autocontrol_guard_active()
{
    const int frame = char_.frame;
    if (frame == 0xA6 || frame < 0x96 || canGuardSeeKid_ == 1)
        return;
    if (canGuardSeeKid_ == 0) {
        if (droppedout_ != 0) {
            guard_follows_kid_down();
            return;
        }
        if (char_.charid != 4)
            move_down_back();
        return;
    }
    const int oppFrame = opp_.frame;
    const int distance = char_opp_dist();
    if (distance > 11 && oppFrame > 0x65 && oppFrame < 0x76 && opp_.action == 5)
        return;
    if (distance < 35) {
        if ((char_.sword > 1 || distance > 7) && distance > 11) {
            autocontrol_guard_kid_in_sight(distance);
        } else if (char_.direction == opp_.direction) {
            move_2_backward();
        } else {
            move_1_forward();
        }
        return;
    }
    if (guardRefrac_ != 0)
        return;
    if (char_.direction == opp_.direction) {
        autocontrol_guard_kid_far();
    } else if (oppFrame >= 7 && oppFrame <= 14) {
        if (distance < 40)
            move_6_shift();     // he runs at the guard: strike
    } else if (oppFrame >= 34 && oppFrame <= 43) {
        if (distance < 50)
            move_6_shift();     // he jumps at the guard: strike
    } else {
        autocontrol_guard_kid_far();
    }
}

// autocontrol_guard_kid_far (1000:44cb)
void Play::autocontrol_guard_kid_far()
{
    if (tile_is_floor(get_tile_infrontof_char()) || tile_is_floor(get_tile_infrontof2_char()))
        move_1_forward();
    else
        move_2_backward();
}

// guard_follows_kid_down (1000:44f8)
void Play::guard_follows_kid_down()
{
    const int oppAction = opp_.action;
    if (oppAction == 2 || oppAction == 6)
        return;
    bool back = wall_type(get_tile_infrontof_char()) != 0;
    if (!back && !tile_is_floor(currTile2_)) {
        ++tileRow_;
        get_tile(tileRow_, tileCol_, tileRoom_);
        back = currTile2_ == kSpike || currTile2_ == kLoose || wall_type(currTile2_) != 0 ||
               !tile_is_floor(currTile2_) || char_.currRow + 1 != opp_.currRow;
    }
    if (back) {
        droppedout_ = 0;
        move_2_backward();
    } else {
        move_1_forward();
    }
}

// autocontrol_guard_kid_in_sight (1000:4593)
void Play::autocontrol_guard_kid_in_sight(int distance)
{
    if (opp_.sword == 2) {
        autocontrol_guard_kid_armed(distance);
    } else if (guardRefrac_ == 0) {
        if (distance < 29)
            move_6_shift();
        else
            move_1_forward();
    }
}

// autocontrol_guard_kid_armed (1000:45c1)
void Play::autocontrol_guard_kid_armed(int distance)
{
    if (distance > 9 && distance < 29) {
        guard_block();
        if (guardRefrac_ != 0)
            return;
        if (distance > 11 && distance < 29) {
            guard_strike();
            return;
        }
    }
    guard_advance();
}

// guard_advance (1000:45f5)
void Play::guard_advance()
{
    if (guardSkill_ == 0 || kidSwordStrike_ == 0) {
        if (prandom(0xFF) < skillTable(kAdvProb))
            move_1_forward();
    }
}

// guard_block (1000:461d)
void Play::guard_block()
{
    const int oppFrame = opp_.frame;
    if (oppFrame != 0x98 && oppFrame != 0x99 && oppFrame != 0xA2)
        return;
    const int probability = skillTable(justblocked_ == 0 ? kBlockProb : kImpBlockProb);
    if (probability > prandom(0xFF))
        move_3_up();
}

// guard_strike (1000:4673)
void Play::guard_strike()
{
    const int oppFrame = opp_.frame;
    if (oppFrame == 0xA9 || oppFrame == 0x97)
        return;
    const int frame = char_.frame;
    const int probability = skillTable((frame == 0xA1 || frame == 0x96) ? kRestrikeProb : kStrikeProb);
    if (probability > prandom(0xFF))
        move_6_shift();
}

// do_auto_moves (1000:4a3f): moves from a table of the exe (time, move)
void Play::do_auto_moves(uint16_t moves)
{
    if (demoTime_ >= 0xFE)
        return;
    ++demoTime_;
    int index = demoIndex_;
    if (demoTime_ < exe_->signedWord(uint16_t(moves + index * 4)))
        index = demoIndex_ - 1;
    else
        ++demoIndex_;
    switch (exe_->signedWord(uint16_t(moves + index * 4 + 2))) {
    case 0:
        move_0_nothing();
        break;
    case 1:
        move_1_forward();
        break;
    case 2:
        move_2_backward();
        break;
    case 3:
        move_3_up();
        break;
    case 4:
        move_4_down();
        break;
    case 5:
        move_3_up();
        move_1_forward();
        break;
    case 6:
        move_6_shift();
        break;
    case 7:
        move_7();
        break;
    default:
        break;
    }
}

// 1000:4b00: level 4, the shadow runs away through the mirror's room
void Play::autocontrol_shadow_level4()
{
    if (char_.room != 4)
        return;
    if (char_.x < 80)
        clear_char();
    else
        move_1_forward();
}

// 1000:4b1a: level 5, the shadow drinks the potion behind the gate
void Play::autocontrol_shadow_level5()
{
    if (char_.room != 24)
        return;
    if (demoTime_ == 0) {
        get_tile(0, 1, 24);
        if (currRoomModif(currTilepos_) < 0x50)
            return;     // the gate is not open enough yet
        demoIndex_ = 0;
    }
    do_auto_moves(kShadDrinkMove);
    if (char_.x < 15)
        clear_char();
}

// 1000:4b64: level 6, the shadow jumps over the gap when the prince runs
void Play::autocontrol_shadow_level6()
{
    if (char_.room == 1 && kid_.frame == 43 && kid_.x < 128) {
        move_6_shift();
        move_1_forward();
    }
}

// 1000:4b82: level 12, the shadow fights the prince, or they become one
void Play::autocontrol_shadow_level12()
{
    if (char_.room == 15 && shadowInitialized_ == 0) {
        if (opp_.x >= 150) {
            do_init_shad(7, kInitShad12);
            return;
        }
        shadowInitialized_ = 1;
    }
    if (char_.sword >= 2) {
        if (offguard_ == 0 || guardRefrac_ == 0)
            autocontrol_guard_active();
        else
            move_4_down();
        return;
    }
    if (opp_.sword < 2 && offguard_ != 0) {
        const int distance = char_opp_dist();
        if (distance < 10) {
            // They become one: a white flash and one more hit point
            flashColor_ = 15;
            flashTime_ = 18;
            add_life();
            unitedWithShadow_ = 42;
            char_.charid = 0;
            savekid();
            clear_char();
            return;
        }
        const int oppFrame = opp_.frame;
        if (canGuardSeeKid_ == 2 && ((oppFrame > 2 && oppFrame < 15) || (oppFrame > 0x7E && oppFrame < 0x85)))
            move_1_forward();
        return;
    }
    // When the shadow cannot see him, the original reads a distance it has
    // not set (whatever is on the stack): here no move then
    int distance = 0x7000;
    if (canGuardSeeKid_ >= 2) {
        distance = char_opp_dist();
        if (distance < 90) {
            if (char_.frame == 15)
                move_down_forw();
            return;
        }
    }
    if (distance < 0)
        move_2_backward();
}

} // namespace pop1dos
