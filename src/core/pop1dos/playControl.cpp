// What the keys make the prince do, as PRINCE.EXE decides it from the frame
// he is in (control, 1000:6487, and the functions it calls). "Forward" and
// "back" are as he looks: the keys are turned around when he looks right
// (user_control, 1000:7f14).

#include "core/pop1dos/play.h"

namespace pop1dos {

// control (1000:6487)
void Play::control()
{
    const int frame = char_.frame;
    if (char_.alive >= 0) {
        if (frame == 0x0F || frame == 0xA6 || frame == 0x9E || frame == 0xAB)
            seqtbl_offset_char(0x47);   // he falls dead
        return;
    }
    const int action = char_.action;
    if (action == 5 || action == 4) {
        release_arrows();
    } else if (char_.sword == 2) {
        control_with_sword();
    } else if (char_.charid >= 2) {
        control_guard_inactive();
    } else if (frame == 0x0F || (frame > 0x31 && frame < 0x35)) {
        control_standing();
    } else if (frame == 0x30) {
        control_turning();
    } else if (frame < 4) {
        control_startrun();
    } else if (frame >= 0x43 && frame <= 0x45) {
        control_jumpup();
    } else if (frame < 0x0F) {
        control_running();
    } else if (frame >= 0x57 && frame <= 0x63) {
        control_hanging();
    } else if (frame == 0x6D) {
        control_crouched();
    }
}

// control_crouched (1000:655f)
void Play::control_crouched()
{
    if (needLevel1Music_ != 0 && currentLevel_ == 1) {
        // At the start of level 1 he waits crouched while the music plays
        if (!check_sound_playing()) {
            if (needLevel1Music_ == 1) {
                play_sound(0x19);
                needLevel1Music_ = 2;
            } else {
                needLevel1Music_ = 0;
            }
        }
        return;
    }
    needLevel1Music_ = 0;
    if (controlShift2_ < 0 && check_get_item())
        return;
    if (controlY_ != 1) {
        seqtbl_offset_char(0x31);   // stand up
    } else if (controlForward_ < 0) {
        controlForward_ = 1;
        seqtbl_offset_char(0x4F);   // a crouched hop
    }
}

// control_standing (1000:65d0)
void Play::control_standing()
{
    if (controlShift2_ < 0 && controlShift_ < 0 && check_get_item())
        return;
    if (char_.charid != 0 && controlDown_ < 0 && controlForward_ < 0) {
        draw_sword();
        return;
    }
    bool shiftKeys = true;  // false: go straight to the keys without Shift
    if (haveSword_) {
        if (offguard_ != 0 && controlShift_ >= 0) {
            shiftKeys = false;
        } else {
            const int distance = canGuardSeeKid_ >= 2 ? char_opp_dist() : 0;
            if (canGuardSeeKid_ < 2) {
                offguard_ = 0;
            } else if (distance >= -10 && distance < 90) {
                holdingSword_ = 1;
                if (uint16_t(distance) >= uint16_t(-6)) {
                    back_pressed();
                    return;
                }
                if (opp_.charid != 1 || (opp_.action != 3 && (opp_.frame < 0x6B || opp_.frame > 0x75))) {
                    draw_sword();
                    return;
                }
                // The shadow in the air: he does not draw
                offguard_ = 0;
            }
        }
    }
    if (shiftKeys && controlShift_ < 0) {
        if (controlBackward_ < 0)
            back_pressed();
        else if (controlUp_ < 0)
            up_pressed();
        else if (controlDown_ < 0)
            down_pressed();
        else if (controlX_ < 0 && controlForward_ < 0)
            safe_step();
        return;
    }
    if (controlForward_ < 0) {
        if (isKeyboardMode_ != 0 && controlUp_ < 0)
            standing_jump();
        else
            forward_pressed();
    } else if (controlBackward_ < 0) {
        back_pressed();
    } else if (controlUp_ < 0) {
        if (isKeyboardMode_ != 0 && controlForward_ < 0)
            standing_jump();
        else
            up_pressed();
    } else if (controlDown_ < 0) {
        down_pressed();
    } else if (controlX_ < 0) {
        forward_pressed();
    }
}

// up_pressed (1000:66fa)
void Play::up_pressed()
{
    if ((get_tile_at_char() == kLeveldoorLeft || get_tile_behind_char() == kLeveldoorLeft ||
         get_tile_infrontof_char() == kLeveldoorLeft) &&
        level_.startRoom != drawnRoom_ && leveldoorOpen_ != 0) {
        go_up_leveldoor();
        return;
    }
    if (controlX_ < 0)
        standing_jump();
    else
        check_jump_up();
}

// down_pressed (1000:673f)
void Play::down_pressed()
{
    controlDown_ = 1;
    if (!tile_is_floor(get_tile_infrontof_char()) && distance_to_edge_weight() < 3) {
        char_.x = uint8_t(char_dx_forward(5));
        load_fram_det_col();
        return;
    }
    if (!tile_is_floor(get_tile_behind_char()) && distance_to_edge_weight() >= 8) {
        throughTile_ = get_tile_behind_char();
        get_tile_at_char();
        if (can_grab() &&
            (char_.direction >= 0 || get_tile_at_char() != kGate || (currRoomModif(currTilepos_) >> 2) >= 6)) {
            char_.x = uint8_t(char_dx_forward(distance_to_edge_weight() - 9));
            seqtbl_offset_char(0x44);   // climb down
            return;
        }
    }
    crouch();
}

// go_up_leveldoor (1000:67ec)
void Play::go_up_leveldoor()
{
    char_.x = uint8_t(x_bump(tileCol_) + 10);
    char_.direction = -1;
    seqtbl_offset_char(0x46);
}

// control_turning (1000:6807)
void Play::control_turning()
{
    if (controlShift_ >= 0 && controlX_ < 0 && controlY_ >= 0)
        seqtbl_offset_char(0x2B);   // turn and run
}

// crouch (1000:6825)
void Play::crouch()
{
    seqtbl_offset_char(0x32);
    controlDown_ = int8_t(release_arrows());
}

// back_pressed (1000:6836)
void Play::back_pressed()
{
    controlBackward_ = int8_t(release_arrows());
    int seq = 5;   // turn
    if (haveSword_ && canGuardSeeKid_ >= 2 && char_opp_dist() <= 0 && distance_to_edge_weight() >= 2) {
        char_.sword = 2;
        offguard_ = 0;
        seq = 0x59;
    }
    seqtbl_offset_char(seq);
}

// forward_pressed (1000:6887)
void Play::forward_pressed()
{
    const int distance = get_edge_distance();
    if (edgeType_ == 1 && currTile2_ != kChomper && distance < 8) {
        // A wall close in front: a careful step
        if (controlForward_ < 0)
            safe_step();
    } else {
        seqtbl_offset_char(1);   // start running
    }
}

// control_running (1000:68c1)
void Play::control_running()
{
    if (controlX_ == 0 && (char_.frame == 7 || char_.frame == 11)) {
        controlForward_ = int8_t(release_arrows());
        seqtbl_offset_char(0x0D);   // stop
    } else if (controlX_ > 0) {
        controlBackward_ = int8_t(release_arrows());
        seqtbl_offset_char(6);      // turn while running
    } else if (controlY_ < 0) {
        if (controlUp_ < 0)
            run_jump();
    } else if (controlDown_ < 0) {
        controlDown_ = 1;
        seqtbl_offset_char(0x1A);   // crouch while running
    }
}

// safe_step (1000:6920): a step forward, up to the edge
void Play::safe_step()
{
    controlShift2_ = 1;
    controlForward_ = 1;
    const int distance = get_edge_distance();
    if (distance != 0) {
        char_.repeat = 1;
        seqtbl_offset_char(distance + 0x1C);
    } else if (edgeType_ != 1 && char_.repeat != 0) {
        char_.repeat = 0;
        seqtbl_offset_char(0x2C);   // a step to the very edge
    } else {
        seqtbl_offset_char(0x27);
    }
}

// check_get_item (1000:6968): a potion or the sword where he is or in front
bool Play::check_get_item()
{
    if (get_tile_at_char() == kPotion || currTile2_ == kSword) {
        if (!tile_is_floor(get_tile_behind_char()))
            return false;
        char_.x = uint8_t(char_dx_forward(-14));
        load_fram_det_col();
    }
    if (get_tile_infrontof_char() == kPotion || currTile2_ == kSword) {
        get_item();
        return true;
    }
    return false;
}

// get_item (1000:69b6): first he crouches in front of it, then takes it
void Play::get_item()
{
    if (char_.frame != 0x6D) {
        const int distance = get_edge_distance();
        if (edgeType_ != 2)
            char_.x = uint8_t(char_dx_forward(distance));
        if (char_.direction >= 0)
            char_.x = uint8_t(char_dx_forward((currTile2_ == kPotion ? 1 : 0) - 2));
        crouch();
    } else if (currTile2_ == kSword) {
        do_pickup(-1);
        seqtbl_offset_char(0x5B);   // pick up the sword
    } else {
        do_pickup(currRoomModif(currTilepos_) >> 5);
        seqtbl_offset_char(0x4E);   // drink
        // Level 15 (the potions' room of the original's tests) keeps a list
        // of the potions drunk: not done
    }
}

// do_pickup (1000:81de): the object leaves the floor
void Play::do_pickup(int objectType)
{
    pickupObjType_ = objectType;
    controlShift2_ = 1;
    currRoomTile(currTilepos_) = kFloor;
    currRoomModif(currTilepos_) = 0;
    set_redraw(marks_.full, currTilepos_, 1);
}

// control_startrun (1000:6a77)
void Play::control_startrun()
{
    if (controlY_ < 0 && controlX_ < 0)
        standing_jump();
}

// control_jumpup (1000:6a8a)
void Play::control_jumpup()
{
    if (controlX_ < 0 || controlForward_ < 0)
        standing_jump();
}

// standing_jump (1000:6a9d)
void Play::standing_jump()
{
    controlForward_ = 1;
    controlUp_ = 1;
    seqtbl_offset_char(3);
}

// check_jump_up (1000:6aae)
void Play::check_jump_up()
{
    controlUp_ = int8_t(release_arrows());
    throughTile_ = get_tile_above_char();
    get_tile_front_above_char();
    if (can_grab()) {
        grab_up_with_floor_behind();
        return;
    }
    throughTile_ = get_tile_behind_above_char();
    get_tile_above_char();
    if (can_grab())
        jump_up_or_grab();
    else
        jump_up();
}

// jump_up_or_grab (1000:6af3)
void Play::jump_up_or_grab()
{
    const int distance = distance_to_edge_weight();
    if (distance < 6) {
        jump_up();
    } else if (!tile_is_floor(get_tile_behind_char())) {
        grab_up_no_floor_behind();
    } else {
        char_.x = uint8_t(char_dx_forward(distance - 14));
        load_fram_det_col();
        grab_up_with_floor_behind();
    }
}

// grab_up_no_floor_behind (1000:6b3f)
void Play::grab_up_no_floor_behind()
{
    get_tile_above_char();
    char_.x = uint8_t(char_dx_forward(distance_to_edge_weight() - 10));
    seqtbl_offset_char(0x10);
}

// jump_up (1000:6b5e)
void Play::jump_up()
{
    controlUp_ = int8_t(release_arrows());
    const int distance = get_edge_distance();
    if (distance < 4 && edgeType_ == 1)
        char_.x = uint8_t(char_dx_forward(distance - 3));
    const int room = char_.room;
    get_tile(char_.currRow - 1, get_tile_div_mod(back_delta_x(0) + dx_weight() - 6), room);
    if (currTile2_ != kWall && !tile_is_floor(currTile2_))
        seqtbl_offset_char(0x1C);   // jump up, nothing above
    else
        seqtbl_offset_char(0x0E);   // jump up and hit the ceiling
}

// control_hanging (1000:6be0)
void Play::control_hanging()
{
    if (char_.alive < 0) {
        if (grabTimer_ == 0 && controlY_ < 0) {
            can_climb_up();
            return;
        }
        if (controlShift_ < 0) {
            if (char_.action != 6 &&
                (get_tile_at_char() == kWall ||
                 (char_.direction == -1 && (currTile2_ == kDoortopWithFloor || currTile2_ == kDoortop)))) {
                if (grabTimer_ == 0)
                    play_sound(8);
                seqtbl_offset_char(0x19);   // hang against the wall
                return;
            }
            if (tile_is_floor(get_tile_above_char()))
                return;
        }
    }
    hang_fall();
}

// can_climb_up (1000:6c57)
void Play::can_climb_up()
{
    int seq = 10;   // climb up
    controlUp_ = controlShift2_ = int8_t(release_arrows());
    get_tile_above_char();
    if (((currTile2_ == kMirror || currTile2_ == kChomper) && char_.direction == 0) ||
        (currTile2_ == kGate && char_.direction != 0 && (currRoomModif(currTilepos_) >> 2) < 6))
        seq = 0x49;     // up to a closed gate: he cannot
    seqtbl_offset_char(seq);
}

// hang_fall (1000:6cbe)
void Play::hang_fall()
{
    controlDown_ = int8_t(release_arrows());
    if (!tile_is_floor(get_tile_behind_char()) && !tile_is_floor(get_tile_at_char())) {
        seqtbl_offset_char(0x17);   // let go and fall
        return;
    }
    if (get_tile_at_char() == kWall ||
        (char_.direction < 0 && (currTile2_ == kDoortopWithFloor || currTile2_ == kDoortop)))
        char_.x = uint8_t(char_dx_forward(-7));
    seqtbl_offset_char(0x0B);       // let go onto the floor
}

// grab_up_with_floor_behind (1000:6d20)
void Play::grab_up_with_floor_behind()
{
    const int distance = distance_to_edge_weight();
    if (distance < 4) {
        const int edgeDistance = get_edge_distance();
        if (edgeDistance < 4 && edgeType_ != 1) {
            char_.x = uint8_t(char_dx_forward(distance));
            seqtbl_offset_char(8);
            return;
        }
    }
    char_.x = uint8_t(char_dx_forward(distance - 4));
    seqtbl_offset_char(0x18);
}

// run_jump (1000:6d6f)
void Play::run_jump()
{
    if (char_.frame < 7)
        return;
    const int xpos = char_dx_forward(4);
    int col = get_tile_div_mod_m7(xpos);
    for (int i = 0; i < 2; ++i) {
        col += dir_front();
        get_tile(char_.currRow, col, char_.room);
        if (currTile2_ == kSpike || !tile_is_floor(currTile2_)) {
            // Jump from the edge
            int adjustment = distance_to_edge(xpos) + i * 14 - 14;
            if (uint16_t(adjustment) < uint16_t(-8) || adjustment >= 2) {
                if (adjustment < 128)
                    return;
                adjustment = -3;
            }
            char_.x = uint8_t(char_dx_forward(adjustment + 4));
            break;
        }
    }
    controlUp_ = int8_t(release_arrows());
    seqtbl_offset_char(4);
}

} // namespace pop1dos
