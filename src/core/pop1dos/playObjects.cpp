// The things that move, as PRINCE.EXE moves them: tiles that animate
// ("trobs": gates, buttons, loose floors shaking, spikes, chompers, torches,
// potions, the sword, the exit door) and loose floors falling ("mobs"),
// and what the prince does to them (pressing buttons, shaking floors,
// spikes and chompers).

#include "core/pop1dos/play.h"

namespace pop1dos {

namespace {
constexpr uint16_t kTblLine = 0x2386;           // words: first tile of each row
constexpr uint16_t kYLooseLand = 0x2396;        // words: where a falling floor is drawn, by row + 1
constexpr uint16_t kYLooseLanded = 0x238E;      // words: where it lands, by row
constexpr uint16_t kGateCloseSpeed = 0x28C4;    // bytes: closing fast, by trob type (3-8)
constexpr uint16_t kGateOpenSpeed = 0x28D2;     // signed bytes: closing slowly (0) or opening (1, 2)
constexpr uint16_t kLeveldoorCloseSpeed = 0x28CA;
constexpr uint16_t kLooseShakeSound = 0x2846;   // bytes: a sound at this frame of the shaking
constexpr uint16_t kLevelIsPalace = 0x0256;     // bytes, by level
constexpr int kMaxTrobs = 30;
constexpr int kMaxMobs = 14;
} // namespace

// prandom (1cc8:0406): the random numbers of Microsoft C
int Play::prandom(int max)
{
    randomSeed_ = randomSeed_ * 0x343FDu + 0x269EC3u;
    return int(((randomSeed_ >> 16) & 0xFFFF) % uint32_t(max + 1));
}

// ---- Tiles that move ----

// process_trobs (1000:8a00)
void Play::process_trobs()
{
    if (trobs_.empty())
        return;
    bool someDone = false;
    for (size_t i = 0; i < trobs_.size(); ++i) {
        trob_ = trobs_[i];
        animate_tile();
        trobs_[i].type = trob_.type;
        if (trob_.type < 0)
            someDone = true;
    }
    if (someDone) {
        std::vector<Trob> kept;
        for (const Trob& trob : trobs_) {
            if (trob.type >= 0)
                kept.push_back(trob);
        }
        trobs_ = kept;
    }
}

// animate_tile (1000:8aaf)
void Play::animate_tile()
{
    get_room_address(trob_.room);
    switch (get_curr_tile(trob_.tilepos)) {
    case kEmpty: animate_empty(); break;
    case kSpike: animate_spike(); break;
    case kGate: animate_door(); break;
    case kCloser:
    case kOpener: animate_button(); break;
    case kPotion: animate_potion(); break;
    case kLoose: animate_loose(); break;
    case kLeveldoorLeft: animate_leveldoor(); break;
    case kChomper: animate_chomper(); break;
    case kTorch:
    case kTorchWithDebris: animate_torch(); break;
    case kSword: animate_sword(); break;
    default: trob_.type = -1; break;
    }
    currRoomModif(trob_.tilepos) = uint8_t(currModifier_);
}

// trob_is_in_drawn_room (1000:8b66): those that only move while seen
bool Play::trob_in_drawn_room()
{
    if (trob_.room != drawnRoom_) {
        trob_.type = -1;
        return false;
    }
    return true;
}

// set_redraw_anim_right (1000:8b7e)
void Play::set_redraw_anim_right()
{
    set_redraw(marks_.anim, get_trob_right_pos_in_drawn_room(), 1);
}

// set_redraw_anim_curr (1000:8b8c)
void Play::set_redraw_anim_curr()
{
    set_redraw(marks_.anim, get_trob_pos_in_drawn_room(), 1);
}

// redraw_at_trob (1000:8b9a)
void Play::redraw_at_trob()
{
    set_redraw(marks_.full, get_trob_pos_in_drawn_room(), 1);
}

// redraw_tile_height (1000:8c18); redraw_21h, redraw_11h, redraw_20h
// (1000:8bc5, 8bd0, 8bdb) only give it the height to wipe
void Play::redraw_tile_height()
{
    set_redraw(marks_.full, get_trob_pos_in_drawn_room(), 1);
    set_redraw(marks_.full, get_trob_right_pos_in_drawn_room(), 1);
}

// draw_trob (1000:8be6)
void Play::draw_trob()
{
    const int right = get_trob_right_pos_in_drawn_room();
    set_redraw(marks_.anim, right, 1);
    set_redraw_fore(right, 1);
    set_redraw(marks_.anim, get_trob_right_above_pos_in_drawn_room(), 1);
}

// get_trob_pos_in_drawn_room (1000:8c58)
int Play::get_trob_pos_in_drawn_room() const
{
    const int tilepos = trob_.tilepos;
    if (trob_.room == roomA_) {
        if (tilepos >= 20 && tilepos < 30)
            return 19 - tilepos;
    } else if (trob_.room == drawnRoom_) {
        return tilepos;
    }
    return 30;
}

// get_trob_right_pos_in_drawn_room (1000:8c9d)
int Play::get_trob_right_pos_in_drawn_room() const
{
    const int tilepos = trob_.tilepos;
    if (trob_.room == drawnRoom_) {
        if (tilepos % 10 != 9)
            return tilepos + 1;
    } else if (trob_.room == roomL_) {
        if (tilepos % 10 == 9)
            return tilepos - 9;
    } else if (trob_.room == roomA_) {
        if (tilepos >= 20 && tilepos < 29)
            return 18 - tilepos;
    } else if (trob_.room == roomAL_ && tilepos == 29) {
        return -1;
    }
    return 30;
}

// get_trob_right_above_pos_in_drawn_room (1000:8d2c)
int Play::get_trob_right_above_pos_in_drawn_room() const
{
    const int tilepos = trob_.tilepos;
    if (trob_.room == drawnRoom_) {
        if (tilepos % 10 != 9)
            return tilepos < 10 ? -(tilepos + 2) : tilepos - 9;
    } else if (trob_.room == roomL_) {
        if (tilepos == 9)
            return -1;
        if (tilepos % 10 == 9)
            return tilepos - 19;
    } else if (trob_.room == roomB_) {
        if (tilepos < 9)
            return tilepos + 21;
    } else if (trob_.room == roomBL_ && tilepos == 9) {
        return 20;
    }
    return 30;
}

// animate_torch (1000:8dcf)
void Play::animate_torch()
{
    if (!trob_in_drawn_room())
        return;
    // get_torch_frame (1000:90ca)
    int frame = prandom(255);
    if (frame != currModifier_) {
        if (frame < 9) {
            currModifier_ = frame;
            set_redraw_anim_right();
            return;
        }
        frame = currModifier_;
    }
    ++frame;
    if (frame > 8)
        frame = 0;
    currModifier_ = frame;
    set_redraw_anim_right();
}

// animate_potion (1000:8de9): its bubbles
void Play::animate_potion()
{
    if (trob_.type < 0 || !trob_in_drawn_room())
        return;
    // bubble_next_frame (1000:90aa)
    int bubble = (currModifier_ & 0x1F) + 1;
    if (bubble > 7)
        bubble = 1;
    currModifier_ = (currModifier_ & 0xE0) | bubble;
    set_redraw_anim_curr();
}

// animate_sword (1000:8e25): it shines now and then
void Play::animate_sword()
{
    if (!trob_in_drawn_room())
        return;
    currModifier_ = (currModifier_ - 1) & 0xFF;
    if (currModifier_ == 0)
        currModifier_ = (prandom(255) & 0x3F) + 0x28;
    set_redraw_anim_curr();
}

// animate_chomper (1000:8e48)
void Play::animate_chomper()
{
    if (trob_.type >= 0) {
        const int before = currModifier_;
        int frame = (before & 0x7F) + 1;
        if (frame > 15)
            frame = 1;
        currModifier_ = (before & 0x80) | frame;
        if (frame == 2)
            play_sound(0x2F);
        // It stops when the prince is not on its row (or is dead, unless it has blood)
        if ((trob_.room != drawnRoom_ || trob_.tilepos / 10 != kid_.currRow ||
             (kid_.alive >= 0 && (before & 0x80) == 0)) &&
            (currModifier_ & 0x7F) > 5)
            trob_.type = -1;
    }
    if ((currModifier_ & 0x7F) < 6)
        redraw_at_trob();
}

// animate_spike (1000:8ed3)
void Play::animate_spike()
{
    if (trob_.type >= 0) {
        if (currModifier_ == 0xFF)
            return;     // stuck out (someone died on them)
        if ((currModifier_ & 0x80) == 0) {
            ++currModifier_;
            if (currModifier_ == 5) {
                currModifier_ = 0x8F;   // out: they wait
            } else if (currModifier_ == 9) {
                currModifier_ = 0;
                trob_.type = -1;
            }
        } else {
            --currModifier_;
            if ((currModifier_ & 0x7F) != 0)
                return;
            currModifier_ = 6;          // they go back in
        }
    }
    redraw_tile_height();
}

// animate_door (1000:8f22): a gate. Trob type 0 closes it slowly, 1 opens
// it (then it closes slowly), 2 opens it for good, 3-8 close it fast
void Play::animate_door()
{
    int type = trob_.type;
    if (type >= 0) {
        if (type > 2) {
            if (type < 8)
                trob_.type = int8_t(++type);
            const int speed = exe_->byte(uint16_t(kGateCloseSpeed + type));
            if (currModifier_ >= speed) {
                currModifier_ -= speed;
            } else {
                currModifier_ = 0;
                trob_.type = -1;
                play_sound(6);
            }
        } else if (currModifier_ == 0xFF) {
            gate_stop();
        } else {
            currModifier_ = (currModifier_ + exe_->signedByte(uint16_t(kGateOpenSpeed + type))) & 0xFF;
            if (type != 0) {
                if (currModifier_ < 0xBC) {
                    if ((currModifier_ & 7) == 0)
                        play_sound(5);
                } else if (type > 1) {
                    currModifier_ = 0xFF;
                    gate_stop();
                } else {
                    currModifier_ = 0xEE;   // open: now it waits, closing slowly
                    trob_.type = 0;
                    play_sound(7);
                }
            } else if (currModifier_ != 0) {
                if (currModifier_ < 0xBC && (currModifier_ & 3) == 3)
                    play_door_sound_if_visible(4);
            } else {
                gate_stop();
            }
        }
    }
    draw_trob();
}

// gate_stop (1000:8fe3)
void Play::gate_stop()
{
    trob_.type = -1;
    play_door_sound_if_visible(7);
}

// animate_leveldoor (1000:8ff1): the exit door. Types 0-2 open it, 3 and
// more close it (behind the prince at the start of a level)
void Play::animate_leveldoor()
{
    if (trob_.type >= 0) {
        if (trob_.type < 3) {
            ++currModifier_;
            if (currModifier_ > 0x2A) {
                if (leveldoorOpen_ == 0 || leveldoorOpen_ == 2) {
                    trob_.type = -1;
                    stop_sounds();
                    leveldoorOpen_ = 1;
                    if (currentLevel_ == 4) {
                        // Level 4: the mirror appears
                        get_tile(0, 4, 4);
                        currRoomTile(currTilepos_) = kMirror;
                    }
                }
            } else {
                // While it opens no other sound cuts it
                if (sound_)
                    sound_->setInterruptible(0x0F, false);
                play_sound(0x0F);
            }
        } else {
            ++trob_.type;
            const int speed = exe_->byte(uint16_t(kLeveldoorCloseSpeed + trob_.type));
            if (currModifier_ >= speed) {
                currModifier_ -= speed;
                // With digitized sound, closing it can be cut
                if (trob_.type == 4) {
                    if (sound_)
                        sound_->setInterruptible(0x0F, true);
                    play_sound(0x0F);
                }
            } else {
                currModifier_ = 0;
                trob_.type = -1;
                play_sound(0x0E);
            }
        }
    }
    set_redraw_anim_right();
}

// animate_button (1000:9737): it rises again when its timer runs out
void Play::animate_button()
{
    if (trob_.type < 0)
        return;
    const int timer = get_doorlink_timer(currModifier_) - 1;
    set_doorlink_timer(currModifier_, timer);
    if (timer < 2) {
        trob_.type = -1;
        redraw_tile_height();
    }
}

// animate_empty (1000:9790)
void Play::animate_empty()
{
    trob_.type = -1;
    redraw_tile_height();
}

// animate_loose (1000:979a): a loose floor shakes, then falls
void Play::animate_loose()
{
    if (trob_.type >= 0) {
        currModifier_ = (currModifier_ + 1) & 0xFF;
        if ((currModifier_ & 0x80) == 0) {
            if (currModifier_ > 10) {
                // It falls: the tile becomes empty and a mob starts
                const int room = trob_.room;
                const int tilepos = trob_.tilepos;
                currModifier_ = remove_loose(tilepos);
                trob_.type = -1;
                curmob_.xh = uint8_t((tilepos % 10) << 2);
                const int row = tilepos / 10;
                curmob_.y = uint8_t(exe_->word(uint16_t(kYLooseLand + 2 + row * 2)));
                curmob_.room = uint8_t(room);
                curmob_.speed = 0;
                curmob_.type = 0;
                curmob_.row = uint8_t(row);
                add_mob();
                redraw_tile_height();
                return;
            }
            loose_shake(false);
        } else {
            // Shaking only (someone landed near it)
            if (currentLevel_ == 13)
                return;     // level 13: the floors that fall from above
            if (currModifier_ > 0x83) {
                currModifier_ = 0;
                trob_.type = -1;
            }
            loose_shake(currModifier_ == 0);
        }
    }
    redraw_tile_height();
}

// loose_shake (1000:9852): its sound, two by turns
void Play::loose_shake(bool always)
{
    if (!always && exe_->byte(uint16_t(kLooseShakeSound + (currModifier_ & 0x7F))) == 0)
        return;
    int sound = 0;
    do {
        sound = prandom(2) + 0x14;
    } while (sound == lastLooseSound_);
    lastLooseSound_ = sound;
    play_sound(sound);
}

// remove_loose (1000:98b5): the loose floor leaves an empty tile
int Play::remove_loose(int tilepos)
{
    currRoomTile(tilepos) = kEmpty;
    return exe_->byte(uint16_t(kLevelIsPalace + currentLevel_));
}

// start_anim_torch (1000:921b)
void Play::start_anim_torch(int tilepos, int room)
{
    currRoomModif(tilepos) = uint8_t(prandom(8));
    add_trob(1, tilepos, room);
}

// start_anim_potion (1000:9244)
void Play::start_anim_potion(int tilepos, int room)
{
    currRoomModif(tilepos) = uint8_t((currRoomModif(tilepos) & 0xE0) | (prandom(6) + 1));
    add_trob(1, tilepos, room);
}

// start_anim_sword (1000:9279)
void Play::start_anim_sword(int tilepos, int room)
{
    currRoomModif(tilepos) = uint8_t(prandom(255) & 0x1F);
    add_trob(1, tilepos, room);
}

// start_anim_chomper (1000:92a4)
void Play::start_anim_chomper(int modifier, int tilepos, int room)
{
    const int now = currRoomModif(tilepos);
    if (now == 0 || now > 5) {
        currRoomModif(tilepos) = uint8_t(modifier);
        add_trob(1, tilepos, room);
    }
}

// start_anim_spike (1000:92e0)
void Play::start_anim_spike(int tilepos, int room)
{
    const int8_t now = int8_t(currRoomModif(tilepos));
    if (now > 0)
        return;
    if (now == 0) {
        add_trob(1, tilepos, room);
        play_sound(0x31);
    } else if (now != -1) {
        currRoomModif(tilepos) = 0x8F;  // out again: they wait
    }
}

// trigger_gate (1000:9329): the trob type a button gives a gate (-1: none)
int Play::trigger_gate(int buttonType, int tilepos)
{
    const int modifier = currRoomModif(tilepos);
    if (buttonType == kOpener) {
        if (modifier != 0xFF) {
            if (modifier < 0xBC) {
                currRoomModif(tilepos) = uint8_t((modifier + 3) & 0xFC);
                return 1;
            }
            currRoomModif(tilepos) = 0xEE;  // already open: it waits again
        }
    } else if (buttonType == kDebris) {
        // Something fell on the opener: open for good
        if (modifier < 0xBC)
            return 2;
        currRoomModif(tilepos) = 0xFF;
    } else if (modifier != 0) {
        return 3;   // a closer: close it fast
    }
    return -1;
}

// trigger_1 (1000:9396)
int Play::trigger_1(int buttonType, int tilepos, int tileType)
{
    if (tileType == kGate)
        return trigger_gate(buttonType, tilepos);
    if (tileType == kLeveldoorLeft)
        return currRoomModif(tilepos) == 0 ? 1 : -1;
    return -1;
}

// do_trigger_list (1000:93e2): everything a button is linked to
void Play::do_trigger_list(int buttonType, int index)
{
    for (; index < 256; ++index) {
        const int room = get_doorlink_room(index);
        get_room_address(room);
        const int tilepos = get_doorlink_tile(index);
        const int type = trigger_1(buttonType, tilepos, currRoomTile(tilepos) & 0x1F);
        if (type >= 0)
            add_trob(type, tilepos, room);
        if (!get_doorlink_next(index))
            break;
    }
}

// add_trob (1000:9457), find_trob (1000:94c7)
void Play::add_trob(int type, int tilepos, int room)
{
    trob_.tilepos = uint8_t(tilepos);
    trob_.room = uint8_t(room);
    trob_.type = int8_t(type);
    const int found = find_trob();
    if (found >= 0)
        trobs_[size_t(found)].type = trob_.type;
    else if (int(trobs_.size()) < kMaxTrobs)
        trobs_.push_back(trob_);
}

int Play::find_trob() const
{
    for (size_t i = 0; i < trobs_.size(); ++i) {
        if (trobs_[i].tilepos == trob_.tilepos && trobs_[i].room == trob_.room)
            return int(i);
    }
    return -1;
}

// set_doorlink_timer (1000:95ca)
void Play::set_doorlink_timer(int index, int value)
{
    uint8_t& link = level_.doorlinks2[size_t(index & 0xFF)];
    link = uint8_t((link & 0xE0) | (value & 0x1F));
}

// get_doorlink_room (1000:9623)
int Play::get_doorlink_room(int index) const
{
    return ((level_.doorlinks1[size_t(index)] & 0x60) >> 5) + ((level_.doorlinks2[size_t(index)] & 0xE0) >> 3);
}

// trigger_button (1000:9650): a button pressed. modifier -1: the current
// tile's; buttonType 0: the current tile's
void Play::trigger_button(int modifier, int buttonType, bool sound)
{
    get_curr_tile(currTilepos_);
    if (buttonType == 0)
        buttonType = currTile_;
    if (modifier == -1)
        modifier = currModifier_;
    modifier &= 0xFF;
    const int timer = get_doorlink_timer(modifier);
    if (timer == 0x1F)
        return;
    set_doorlink_timer(modifier, 5);
    if (timer < 2) {
        // It goes down now
        add_trob(1, currTilepos_, tileRoom_);
        trob_.tilepos = uint8_t(currTilepos_);
        trob_.room = uint8_t(tileRoom_);
        redraw_tile_height();
        isGuardNotice_ = 1;
        if (sound)
            play_sound(3);
    }
    do_trigger_list(buttonType, modifier);
}

// died_on_button (1000:96d6): a dead body keeps it down
void Play::died_on_button()
{
    int buttonType = get_curr_tile(currTilepos_);
    const int modifier = currModifier_;
    if (currTile_ == kOpener) {
        currRoomTile(currTilepos_) = kFloor;
        currRoomModif(currTilepos_) = 0;
        buttonType = kDebris;
    } else {
        currRoomTile(currTilepos_) = kStuck;
    }
    trigger_button(modifier, buttonType, true);
}

// start_level_door (1000:976f): it closes behind the prince
void Play::start_level_door(int tilepos, int room)
{
    currRoomModif(tilepos) = 0x2B;
    add_trob(3, tilepos, room);
}

// make_loose_fall (1000:98d2)
void Play::make_loose_fall(int modifier)
{
    if ((currRoomTile(currTilepos_) & 0x20) != 0)
        return;     // fixed (it does not fall)
    uint8_t& now = currRoomModif(currTilepos_);
    if (int8_t(now) <= 0) {
        now = uint8_t(modifier);
        add_trob(0, currTilepos_, tileRoom_);
        trob_.tilepos = uint8_t(currTilepos_);
        trob_.room = uint8_t(tileRoom_);
        redraw_tile_height();
    }
}

// start_chompers (1000:9910): the chompers of his row start, one after the other
void Play::start_chompers()
{
    int timing = 15;
    if (uint8_t(char_.currRow) >= 3)
        return;
    get_room_address(char_.room);
    int tilepos = exe_->word(uint16_t(kTblLine + char_.currRow * 2));
    for (int col = 0; col < 10; ++col, ++tilepos) {
        if (get_curr_tile(tilepos) != kChomper)
            continue;
        const int frame = currModifier_ & 0x7F;
        if (frame == 0 || frame > 5) {
            start_anim_chomper(timing | (currModifier_ & 0x80), tilepos, char_.room);
            // next_chomper_timing (1000:9997)
            const int next = (timing - 3) & 0xFF;
            timing = next < 6 ? timing + 7 : next;
        }
    }
}

// loose_make_shake (1000:99b1)
void Play::loose_make_shake()
{
    if (currRoomModif(currTilepos_) == 0 && currentLevel_ != 13) {
        currRoomModif(currTilepos_) = 0x80;
        add_trob(1, currTilepos_, tileRoom_);
    }
}

// do_knock (1000:99dd): the loose floors of a row shake
void Play::do_knock(int row, int room)
{
    for (int col = 0; col < 10; ++col) {
        if (get_tile(row, col, room) == kLoose)
            loose_make_shake();
    }
}

// add_mob (1000:9a0d)
void Play::add_mob()
{
    if (int(mobs_.size()) < kMaxMobs)
        mobs_.push_back(curmob_);
}

// get_curr_tile (1000:9a3e)
int Play::get_curr_tile(int tilepos)
{
    currModifier_ = currRoomModif(tilepos);
    currTile_ = currRoomTile(tilepos) & 0x1F;
    return currTile_;
}

// ---- Loose floors falling ----

// do_mobs (1000:9a60)
void Play::do_mobs()
{
    const size_t count = mobs_.size();
    for (size_t i = 0; i < count; ++i) {
        curmob_ = mobs_[i];
        mobIndex_ = i;
        move_mob();
        check_loose_fall_on_kid();
        mobs_[i] = curmob_;
    }
    std::vector<Mob> kept;
    for (const Mob& mob : mobs_) {
        if (mob.speed != -1)
            kept.push_back(mob);
    }
    mobs_ = kept;
}

// move_mob (1000:9b0c)
void Play::move_mob()
{
    if (curmob_.type == 0)
        move_loose();
    if (curmob_.speed <= 0)
        ++curmob_.speed;
}

// move_loose (1000:9b23)
void Play::move_loose()
{
    if (curmob_.speed < 0)
        return;
    if (curmob_.speed < 29)
        curmob_.speed = int8_t(curmob_.speed + 3);
    curmob_.y = uint8_t(curmob_.y + curmob_.speed);
    if (curmob_.room == 0) {
        if (curmob_.y > 0xD1)
            curmob_.speed = -2;     // out of the level
        return;
    }
    if (curmob_.y >= 0xE2 || curmob_.y < exe_->word(uint16_t(kYLooseLanded + curmob_.row * 2)))
        return;
    currTileTemp_ = get_tile(curmob_.row, curmob_.xh >> 2, curmob_.room);
    if (currTileTemp_ == kLoose)
        loose_fall();
    if (currTileTemp_ == kEmpty || currTileTemp_ == kLoose) {
        mob_down_a_row();
        return;
    }
    // It lands
    play_sound(2);
    do_knock(curmob_.row, curmob_.room);
    curmob_.y = uint8_t(exe_->word(uint16_t(kYLooseLanded + curmob_.row * 2)));
    curmob_.speed = -2;
    loose_land();
}

// loose_land (1000:9be5): what is left where it lands
void Play::loose_land()
{
    int buttonType = 0;
    int tile = get_tile(curmob_.row, curmob_.xh >> 2, curmob_.room);
    switch (tile) {
    case kPotion:
    case kFloor:
    case kSpike:
    case kTorch:
    case kTorchWithDebris:
        break;
    case kOpener:
        currRoomTile(currTilepos_) = kDebris;
        buttonType = kDebris;
        [[fallthrough]];
    case kCloser:
        trigger_button(-1, buttonType, true);
        tile = get_tile(curmob_.row, curmob_.xh >> 2, curmob_.room);
        break;
    default:
        return;
    }
    currRoomTile(currTilepos_) = (tile == kTorch || tile == kTorchWithDebris) ? kTorchWithDebris : kDebris;
    redraw_mob();
    if (tileCol_ != 0)
        set_redraw(marks_.full, currTilepos_ - 1, 1);
}

// loose_fall (1000:9cc8): it falls on another loose floor, which falls too
void Play::loose_fall()
{
    currRoomModif(currTilepos_) = uint8_t(remove_loose(currTilepos_));
    curmob_.speed = int8_t(curmob_.speed >> 1);
    mobs_[mobIndex_] = curmob_;
    curmob_.y = uint8_t(curmob_.y + 6);
    mob_down_a_row();
    add_mob();
    curmob_ = mobs_[mobIndex_];
    redraw_mob();
}

// redraw_mob (1000:9d29)
void Play::redraw_mob()
{
    if (curmob_.room != drawnRoom_)
        return;
    set_redraw(marks_.full, currTilepos_, 1);
    set_redraw(marks_.full, currTilepos_ + 1, 1);  // the original's test for the last column is always true
}

// mob_down_a_row (1000:9d84)
void Play::mob_down_a_row()
{
    ++curmob_.row;
    if (curmob_.row > 2) {
        curmob_.y = uint8_t(curmob_.y + 64);
        curmob_.row = 0;
        curmob_.room = curmob_.room == 0 ? 0 : level_.roomlinks[size_t(curmob_.room - 1)][3];
    }
}

// check_loose_fall_on_kid (1000:9f8e)
void Play::check_loose_fall_on_kid()
{
    loadkid();
    if (char_.room == curmob_.room && (curmob_.xh >> 2) == char_.currCol && curmob_.y < char_.y &&
        int(char_.y) - 30 < int(curmob_.y)) {
        fell_on_your_head();
        savekid();
    }
}

// fell_on_your_head (1000:9fd0)
void Play::fell_on_your_head()
{
    const int frame = char_.frame;
    if (!(currentLevel_ == 13 || frame < 5 || frame > 14) || !(char_.action < 2 || char_.action == 7))
        return;
    char_.y = uint8_t(y_land(char_.currRow));
    if (!take_hp(1)) {
        if (frame != 0x6D) {
            if (get_tile_behind_char() == kEmpty)
                char_.x = uint8_t(char_dx_forward(-2));
            seqtbl_offset_char(0x34);   // he crouches, hit
        }
    } else {
        seqtbl_offset_char(0x16);       // dead
        if (frame == 0xB1)
            char_.x = uint8_t(char_dx_forward(-12));
    }
}

// play_door_sound_if_visible (1000:a066)
void Play::play_door_sound_if_visible(int sound)
{
    const int tilepos = trob_.tilepos;
    bool visible = true;
    if (currentLevel_ != 3 || trob_.room != 2) {
        if (trob_.room == roomL_)
            visible = tilepos % 10 == 9;
        else
            visible = trob_.room == drawnRoom_ && tilepos % 10 != 9;
    }
    if (visible)
        play_sound(sound);
}

// ---- The prince and the tiles ----

// check_press (1000:823a): buttons and loose floors under him
void Play::check_press()
{
    const int frame = char_.frame;
    const int action = char_.action;
    if ((frame >= 0x57 && frame <= 0x63) || (frame >= 0x87 && frame <= 0x8C)) {
        get_tile_above_char();      // hanging: the tile he holds
    } else {
        if (action != 7 && action != 5 && action > 1)
            return;
        if (frame == 0x4F && get_tile_above_char() == kLoose) {
            make_loose_fall(1);     // he hits it from below
        } else {
            if ((curFrame_.flags & 0x40) == 0)
                return;             // his feet are not on the floor
            get_tile_at_char();
        }
    }
    if (currTile2_ == kOpener || currTile2_ == kCloser) {
        if (char_.alive < 0)
            trigger_button(-1, 0, true);
        else
            died_on_button();
    } else if (currTile2_ == kLoose) {
        isGuardNotice_ = 1;
        make_loose_fall(1);
    }
}

// check_spike_below (1000:82ed): the spikes under him come out
void Play::check_spike_below()
{
    const int right = get_tile_div_mod_m7(charXRight_);
    if (right < 0)
        return;
    const int room = char_.room;
    for (int col = get_tile_div_mod_m7(charXLeft_); col <= right; ++col) {
        int row = char_.currRow;
        for (;;) {
            if (get_tile(row, col, room) == kSpike) {
                start_anim_spike(currTilepos_, tileRoom_);
                break;
            }
            if (tile_is_floor(currTile2_) || tileRoom_ == 0 || room != tileRoom_)
                break;
            ++row;  // nothing here: the row below
        }
    }
}

// check_knock (1000:5386)
void Play::check_knock()
{
    if (knock_ == 0)
        return;
    do_knock(char_.currRow - (knock_ > 0 ? 1 : 0), char_.room);
    knock_ = 0;
}

// check_chomped_kid (1000:5f1f)
void Play::check_chomped_kid()
{
    const int row = char_.currRow;
    for (int col = 0; col < 10; ++col) {
        if (currRowCollFlags_[size_t(col)] != 0xFF)
            continue;
        if (get_tile(row, col, currRowCollRoom_[size_t(col)]) == kChomper &&
            (currRoomModif(currTilepos_) & 0x7F) == 2)
            chomped();
    }
}

// chomped (1000:5f73)
void Play::chomped()
{
    currRoomModif(currTilepos_) |= 0x80;   // blood
    if (char_.frame == 0xB2 || char_.room != tileRoom_)
        return;
    char_.x = uint8_t(x_bump(tileCol_) + 7);
    char_.x = uint8_t(char_dx_forward(char_.direction == 0 ? 6 : 7));
    char_.y = uint8_t(y_land(char_.currRow));
    take_hp(100);
    play_sound(0x2E);
    seqtbl_offset_char(0x36);
    play_seq();
}

// anim_tile_modif (1000:0c03): what moves in a room shown
void Play::anim_tile_modif()
{
    get_room_address(drawnRoom_);
    for (int tilepos = 0; tilepos < 30; ++tilepos) {
        switch (get_curr_tile(tilepos)) {
        case kPotion: start_anim_potion(tilepos, drawnRoom_); break;
        case kTorch:
        case kTorchWithDebris: start_anim_torch(tilepos, drawnRoom_); break;
        case kSword: start_anim_sword(tilepos, drawnRoom_); break;
        default: break;
        }
    }
}

// check_fall_flo (1000:11c4): level 13, the floors that fall from above
void Play::check_fall_flo()
{
    if (currentLevel_ != 13 || (drawnRoom_ != 23 && drawnRoom_ != 16))
        return;
    tileRoom_ = roomA_;
    get_room_address(roomA_);
    for (currTilepos_ = 22; currTilepos_ < 28; ++currTilepos_)
        make_loose_fall(-(prandom(255) & 0x0F));
}

// 1000:4f5e: the exit door of the start room closes behind him
void Play::find_level_door_in_start_room()
{
    get_room_address(kid_.room);
    for (int tilepos = 0; tilepos < 30; ++tilepos) {
        if ((currRoomTile(tilepos) & 0x1F) == kLeveldoorLeft) {
            start_level_door(tilepos, kid_.room);
            return;
        }
    }
}

// proc_get_object (1000:85b7): what a potion or the sword does
void Play::proc_get_object()
{
    if (char_.charid != 0 || pickupObjType_ == 0)
        return;
    if (pickupObjType_ == -1) {
        haveSword_ = true;
        play_sound(0x25);
        flashColor_ = 0x0E;
        flashTime_ = 8;
        return;
    }
    switch (--pickupObjType_) {
    case 0:     // heal one hit point
        if (hitpCurr_ != hitpMax_) {
            stop_sounds();
            play_sound(0x21);
            hitpDelta_ = 1;
            flashColor_ = 4;
            flashTime_ = 2;
        }
        break;
    case 1:     // one hit point more
        stop_sounds();
        play_sound(0x1E);
        flashColor_ = 4;
        flashTime_ = 4;
        add_life();
        break;
    case 2:     // fall slowly (1000:17bb)
        isFeatherFall_ = 1;
        flashColor_ = 2;
        flashTime_ = 3;
        stop_sounds();
        play_sound(0x27);
        break;
    case 3:     // the screen upside down (1000:17ac)
        upsideDown_ = !upsideDown_;
        break;
    case 4:     // poison
        stop_sounds();
        play_sound(0x0D);
        hitpDelta_ = currentLevel_ == 15 ? -((hitpMax_ + 1) >> 1) : -1;
        break;
    case 5:     // opens the gate of room 8 (level 15)
        get_tile(0, 0, 8);
        trigger_button(-1, 0, false);
        break;
    default:
        break;
    }
}

// add_life (1000:13a7)
void Play::add_life()
{
    int hitpMax = hitpMax_ + 1;
    if (hitpMax > 10)
        hitpMax = 10;
    hitpMax_ = hitpMax;
    hitpDelta_ = hitpMax_ - hitpCurr_;  // set_health_life (1000:13bb)
}

} // namespace pop1dos
