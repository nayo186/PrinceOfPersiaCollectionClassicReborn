// A frame of the game as PRINCE.EXE plays it (play_frame, 1000:09d0): the
// keys, the prince, leaving a room, the room to show; and the start of a
// level (play_level, 1000:4ccc; do_startpos, 1000:4e1b).

#include "core/pop1dos/play.h"

#include <algorithm>
#include <cstdio>

#include "platform/userData.h"
#include <ctime>

namespace pop1dos {

namespace {
constexpr uint16_t kDemoMoves = 0x1034;   // the demo's moves (time, move)
} // namespace

void Play::start(const PrinceExe& exe, const Level& level, const LevelGraphics& graphics, int number, bool newGame)
{
    exe_ = &exe;
    graphics_ = &graphics;
    level_ = level;
    if (startRoomOverride_ >= 1 && startRoomOverride_ <= Level::kRooms && startPosOverride_ >= 0 &&
        startPosOverride_ < 30) {
        level_.startRoom = uint8_t(startRoomOverride_);
        level_.startPos = uint8_t(startPosOverride_);
    }
    startRoomOverride_ = 0;
    currentLevel_ = number;
    nextLevel_ = number;
    next_ = Next::Play;
    keys_.clear();
    if (newGame) {
        // start_level (1000:4c70); a loaded game (DS:44ae) keeps its time
        // and hit points
        hitpBegLev_ = 3;
        needLevel1Music_ = number == 1 ? 1 : 0;
        textTimeRemaining_ = textTimeTotal_ = 0;
        isShowTime_ = 0;
        remMin_ = 60;
        remTick_ = 719;
        bottomText_.clear();
        checkpoint_ = 0;
        if (loadedGame_) {
            remMin_ = savedGame_.remMin;
            remTick_ = savedGame_.remTick;
            hitpBegLev_ = savedGame_.hitpBegLev;
            needLevel1Music_ = 0;
            loadedGame_ = false;
        }
    }
    paused_ = false;
    blind_ = false;
    // play_level (1000:4ccc)
    if (randomSeed_ == 0)
        randomSeed_ = uint32_t(std::time(nullptr));
    leveldoorOpen_ = 0;
    exitRoomTimer_ = 0;
    grabTimer_ = 0;
    trobs_.clear();
    mobs_.clear();
    isGuardNotice_ = 0;
    flashTime_ = 0;
    hitpDelta_ = 0;
    guardhpDelta_ = 0;
    upsideDown_ = false;
    init_guards_x();
    canGuardSeeKid_ = 0;
    holdingSword_ = 0;
    unitedWithShadow_ = 0;
    demoIndex_ = 0;
    demoTime_ = 0;
    guardhpCurr_ = 0;
    guard_ = Character();
    guard_.direction = 0x56;    // nobody
    guard_.charid = 2;
    jumpedThroughMirror_ = 0;
    clear_coll_rooms();
    currGuardColor_ = 0;
    guardTriangles_.fill(false);
    guardColors_ = graphics.sets[5].colors;
    do_startpos();
    haveSword_ = number != 1;
    find_level_door_in_start_room();
    marks_ = RedrawMarks();
    smoothDrawnRoom_ = -1;   // (the smooth motion: nothing to draw between)
    drawnRoom_ = 0;
    nextRoom_ = kid_.room;
    check_the_end();
    prevCharTopRow_ = prevCharColRight_ = prevCharColLeft_ = 0;
    show_level();
    draw_game_frame();
}

// do_startpos (1000:4e1b)
void Play::do_startpos()
{
    if (currentLevel_ == 3 && checkpoint_ != 0) {
        // Level 3 after the checkpoint: he starts in room 2, and the loose
        // floor of room 7 is gone
        level_.startDir = -1;
        level_.startRoom = 2;
        level_.startPos = 6;
        get_tile(0, 4, 7);
        currRoomTile(currTilepos_) = kEmpty;
    }
    char_ = Character();
    char_.room = level_.startRoom;
    nextRoom_ = char_.room;
    char_.currCol = int8_t(level_.startPos % 10);
    char_.currRow = int8_t(level_.startPos / 10);
    char_.x = uint8_t(x_bump(char_.currCol) + 14);
    char_.direction = int8_t(~level_.startDir);
    if (!seamless_)
        hitpMax_ = hitpCurr_ = currentLevel_ == 0 ? 4 : hitpBegLev_;
    int seq = 5;    // turn
    if (currentLevel_ == 1) {
        // The gate behind him closes
        get_tile(0, 2, 5);
        trigger_button(-1, 0, false);
        seq = 7;    // he falls in
    } else if (currentLevel_ == 13) {
        seq = 0x54; // he runs in
    }
    seqtbl_offset_char(seq);
    // 1000:4f02
    char_.y = uint8_t(y_land(char_.currRow));
    char_.alive = -1;
    char_.charid = 0;
    isScreaming_ = 0;
    knock_ = 0;
    isFeatherFall_ = 0;
    char_.fallY = 0;
    char_.fallX = 0;
    offguard_ = 0;
    char_.sword = 0;
    droppedout_ = 0;
    play_seq();
    if (currentLevel_ == 7 && char_.room == 17)
        goto_other_room(3);     // level 7 starts falling from the room above
    savekid();
}

void Play::pressKey(int key, bool shift, bool ctrl)
{
    if (key < 0 || key > 0xFF)
        key = 0;    // a key without a character (Shift alone): only its Shift and Ctrl count
    keys_.push_back(key | (shift ? 0x100 : 0) | (ctrl ? 0x200 : 0));
}

int Play::ticksPerFrame() const
{
    return kid_.sword == 2 ? 6 : 5;
}

// play_level_2 (1000:5170), one turn of its loop
Play::Next Play::playFrame(const HeldControls& held)
{
    next_ = Next::Play;
    if (paused_) {
        // 1000:1650: "GAME PAUSED" until a key (Esc again pauses again)
        if (!pauseShown_) {
            pauseShown_ = true;
            display_text_bottom(exeText(0x0B78));
            draw_bottom_bar();
            return next_;
        }
        paused_ = false;
        controlShift_ = 0;
        if (!process_key()) {
            paused_ = true;
            return next_;
        }
        pauseShown_ = false;
        erase_bottom_text(true);
        if (next_ != Next::Play)
            return next_;
    }
    ++frameCount_;
    hitpDelta_ = 0;
    guardhpDelta_ = 0;
    timers();
    // play_frame (1000:09d0)
    do_mobs();
    process_trobs();
    check_skel();
    check_can_guard_see_kid();
    play_kid_frame(held);
    if (next_ != Next::Play)
        return next_;
    play_guard_frame();
    if (resurrectTime_ == 0) {
        check_sword_hurting();
        check_sword_hurt();
    }
    check_sword_vs_sword();
    do_delta_hp();
    exit_room();
    check_the_end();
    if (next_ != Next::Play)
        return next_;
    if (currentLevel_ == 0 && kid_.room == 24) {
        // The demo ends in room 24: back to the title (1000:0a16)
        return Next::Title;
    }
    check_guard_fallout();
    if (currentLevel_ == 6 && roomleaveResult_ == -2) {
        // Level 6 ends by falling out of its first room
        kid_.y = 0xFF;
        ++nextLevel_;
    } else if (currentLevel_ == 12 && kid_.room == 23) {
        // Level 13 follows without a break (1000:0a69)
        ++nextLevel_;
        stop_sounds();
        seamless_ = true;
    }
    show_time();
    if (currentLevel_ < 13 && remMin_ == 0) {
        // expired (1000:35ff): the princess scene of the end of time, then
        // the game starts again
        return Next::TimeExpired;
    }
    if (nextLevel_ != currentLevel_ && !check_sound_playing())
        return Next::NextLevel;
    draw_game_frame();
    return next_;
}

bool Play::showRoom(int room)
{
    if (room < 1 || room > level_.usedRooms || room > Level::kRooms)
        return false;
    nextRoom_ = room;
    check_the_end();
    draw_game_frame();
    return true;
}

// ---- The keys ----

// do_paused (1000:1650)
void Play::do_paused(const HeldControls& held)
{
    nextRoom_ = 0;
    controlShift_ = 0;
    controlY_ = 0;
    controlX_ = 0;
    read_keyb_control(held);
    process_key();
}

// read_keyb_control (1000:16c3): the arrows or the keypad, and Shift
void Play::read_keyb_control(const HeldControls& held)
{
    if (held.up || held.upLeft || held.upRight)
        controlY_ = -1;
    else if (held.center || held.down)
        controlY_ = 1;
    if (held.left || held.upLeft)
        controlX_ = -1;
    else if (held.right || held.upRight)
        controlX_ = 1;
    if (held.shift)
        controlShift_ = -1;
}

// process_key (1000:05a1): one key of the keyboard's buffer, as the
// original turns it into a code (1cc8:0011): Ctrl+letter its control code,
// Shift+letter the capital. Returns true if there was one.
bool Play::process_key()
{
    int code = 0;
    if (!keys_.empty()) {
        int key = keys_.front() & 0xFF;
        const bool shift = (keys_.front() & 0x100) != 0;
        const bool ctrl = (keys_.front() & 0x200) != 0;
        keys_.erase(keys_.begin());
        if (key >= 'a' && key <= 'z') {
            if (ctrl)
                key = key - 'a' + 1;
            else if (shift)
                key = key - 'a' + 'A';
        } else if (key == '=' && shift) {
            key = '+';
        }
        code = key;
    }
    // Dead: Shift or Enter starts the level again (as Ctrl+A)
    if (remMin_ != 0 && kid_.alive > 6 && (controlShift_ != 0 || code == 13))
        code = 1;
    if (code == 0)
        return false;

    std::string message;
    switch (code) {
    case 0x12:  // Ctrl+R: the game starts again from the title
        next_ = Next::Title;
        return true;
    case 0x13:  // Ctrl+S: the sound on or off
        soundOn_ = !soundOn_;
        if (sound_)
            sound_->setEnabled(soundOn_);
        message = exeText(soundOn_ ? 0x0B1E : 0x0B28);
        break;
    case 0x16:  // Ctrl+V: the version
        message = exeText(0x0112);
        break;
    case 0x1B:  // Esc: pause
        paused_ = true;
        break;
    case ' ':   // the time left
        isShowTime_ = 1;
        break;
    case 'L':   // Shift+L: the next level, up to level 4 without cheats
        if (currentLevel_ <= 3 || cheats_) {
            if (currentLevel_ == 14) {
                nextLevel_ = 1;
            } else if (currentLevel_ != 15) {
                nextLevel_ = currentLevel_ + 1;
                // Without cheats, at most 15 minutes are left
                if (!cheats_ && remMin_ > 15) {
                    remMin_ = 15;
                    remTick_ = 0x2CF;
                }
            }
            stop_sounds();
        }
        break;
    case 1:     // Ctrl+A: the level again
        if (currentLevel_ != 15) {
            stop_sounds();
            next_ = Next::RestartLevel;
        }
        break;
    case 7:     // Ctrl+G: save the game (levels 3 to 13)
        if (currentLevel_ > 2 && currentLevel_ < 14)
            save_game();
        break;
    case 10:    // Ctrl+J: the joystick (none yet)
        message = exeText(0x0B56);
        break;
    case 11:    // Ctrl+K: the keyboard
        message = exeText(0x0B6A);
        break;
    default:
        break;
    }
    // The 1.3 leaves the cheats out on level 15; the 1.0 does not (1000:04cd)
    if (cheats_ && (currentLevel_ != 15 || exe_->isV10()))
        process_cheat_key(code, message);
    if (!message.empty()) {
        display_text_bottom(message);
        textTimeTotal_ = textTimeRemaining_ = 24;
    }
    return true;
}

// The cheat keys of "improved" (1000:07ca)
void Play::process_cheat_key(int code, std::string& message)
{
    char line[64];
    int link = -1;
    switch (code) {
    case 'T':   // one more hit point to have (10 at most)
        play_sound(0x1E);
        flashColor_ = 4;
        flashTime_ = 4;
        hitpMax_ = std::min(hitpMax_ + 1, 10);
        hitpCurr_ = std::min(hitpCurr_, hitpMax_);
        break;
    case 'S':   // one hit point back
        if (hitpCurr_ != hitpMax_) {
            play_sound(0x21);
            hitpDelta_ = 1;
            flashColor_ = 4;
            flashTime_ = 2;
        }
        break;
    case 'W':   // falling like a feather (1000:17bb)
        isFeatherFall_ = 1;
        flashColor_ = 2;
        flashTime_ = 3;
        stop_sounds();
        play_sound(0x27);
        break;
    case 'I':   // the screen upside down (1000:17ac)
        upsideDown_ = !upsideDown_;
        break;
    case 'B':   // blind: only the people are drawn
        blind_ = !blind_;
        break;
    case '+':
    case '-':   // a minute more or less
        if (code == '+')
            ++remMin_;
        else if (remMin_ > 1)
            --remMin_;
        textTimeTotal_ = textTimeRemaining_ = 0;
        isShowTime_ = 1;
        break;
    case 'C':   // the rooms at the corners
        std::snprintf(line, sizeof(line), exeText(0x027C).c_str(), roomAL_, roomAR_, roomBL_, roomBR_);
        message = line;
        break;
    case 'c':   // this room and the rooms around
        std::snprintf(line, sizeof(line), exeText(0x0268).c_str(), drawnRoom_, roomL_, roomR_, roomA_, roomB_);
        message = line;
        break;
    case 'k':   // the guard dies
        guardhpDelta_ = -guardhpCurr_;
        guard_.alive = 0;
        break;
    case 'r':   // the prince lives again
        if (kid_.alive > 0) {
            resurrectTime_ = 20;
            kid_.alive = -1;
            erase_bottom_text(true);
        }
        break;
    case 'h': link = roomL_; break;     // look at the room on the left,
    case 'j': link = roomR_; break;     // right,
    case 'u': link = roomA_; break;     // above
    case 'n': link = roomB_; break;     // or below
    default:
        break;
    }
    if (link >= 0) {
        draw_guard_hp(0, 10);
        nextRoom_ = link;
    }
}

// save_game (1000:1f13): PRINCE.SAV, 4 words: the minutes and ticks left,
// the level, the hit points at its start (into UserData, not the game's folder)
void Play::save_game()
{
    bool saved = false;
    const std::string folder = platform::userDataFolder("");
    if (!folder.empty()) {
        if (std::FILE* file = std::fopen((folder + "PRINCE.SAV").c_str(), "wb")) {
            const int values[4] = {remMin_, remTick_, currentLevel_, hitpBegLev_};
            uint8_t bytes[8];
            for (int i = 0; i < 4; ++i) {
                bytes[i * 2] = uint8_t(values[i] & 0xFF);
                bytes[i * 2 + 1] = uint8_t((values[i] >> 8) & 0xFF);
            }
            saved = std::fwrite(bytes, 1, sizeof(bytes), file) == sizeof(bytes);
            saved = std::fclose(file) == 0 && saved;
        }
    }
    display_text_bottom(exeText(saved ? 0x0BA2 : 0x0BAE));
    textTimeTotal_ = textTimeRemaining_ = 24;
    // The 1.0 beeps when it cannot save (1000:1d45): a speaker sound of its
    // own at 1a90:0000 of the image, 1000 Hz for 20 ticks
    if (!saved && exe_->isV10() && sound_) {
        std::vector<uint8_t> beep;
        for (uint16_t i = 0; i < 32; ++i)
            beep.push_back(exe_->farByte(0x1A90, i));
        sound_->play_speaker_data(beep);
    }
}

bool Play::readSavedGame(SavedGame& game)
{
    const std::string folder = platform::userDataFolder("");
    if (folder.empty())
        return false;
    std::FILE* file = std::fopen((folder + "PRINCE.SAV").c_str(), "rb");
    if (!file)
        return false;
    uint8_t bytes[8];
    const bool read = std::fread(bytes, 1, sizeof(bytes), file) == sizeof(bytes);
    std::fclose(file);
    if (!read)
        return false;
    auto word = [&](int i) { return int(int16_t(bytes[i * 2] | (bytes[i * 2 + 1] << 8))); };
    game.remMin = word(0);
    game.remTick = word(1);
    game.level = word(2);
    game.hitpBegLev = word(3);
    return game.level >= 1 && game.level <= 15;
}

void Play::useSavedGame(const SavedGame& game)
{
    savedGame_ = game;
    loadedGame_ = true;
}

// control_kid (1000:7e25)
void Play::control_kid(const HeldControls& held)
{
    if (char_.alive < 0 && hitpCurr_ == 0)
        char_.alive = 0;
    if (grabTimer_ != 0)
        --grabTimer_;
    if (currentLevel_ == 0) {
        // The demo (1000:7e25): the prince plays by himself; a key goes back
        // to the game (done by the caller)
        autocontrol_kid_demo();
        control();      // 1000:6487, the moves already say forward or back
        return;
    }
    // rest_ctrl_1 (1000:7f85)
    controlForward_ = ctrl1Forward_;
    controlBackward_ = ctrl1Backward_;
    controlUp_ = ctrl1Up_;
    controlDown_ = ctrl1Down_;
    controlShift2_ = ctrl1Shift2_;
    do_paused(held);
    read_user_control();
    user_control();
    // save_ctrl_1 (1000:7f66)
    ctrl1Forward_ = controlForward_;
    ctrl1Backward_ = controlBackward_;
    ctrl1Up_ = controlUp_;
    ctrl1Down_ = controlDown_;
    ctrl1Shift2_ = controlShift2_;
}

// read_user_control (1000:8003): a key held becomes "pressed" (-1) once;
// after it is used (1) it must be let go (0) before it counts again
void Play::read_user_control()
{
    auto update = [](int8_t& control, bool pressed) {
        if (control < 0)
            return;
        if (pressed) {
            if (control == 0)
                control = -1;
        } else {
            control = 0;
        }
    };
    update(controlForward_, controlX_ < 0);
    update(controlBackward_, controlX_ == 1);
    update(controlUp_, controlY_ < 0);
    update(controlDown_, controlY_ == 1);
    update(controlShift2_, controlShift_ < 0);
}

// user_control (1000:7f14)
void Play::user_control()
{
    if (char_.direction < 0) {
        control();
    } else {
        flip_control_x();
        control();
        flip_control_x();
    }
}

// flip_control_x (1000:7f30)
void Play::flip_control_x()
{
    controlX_ = int8_t(-controlX_);
    std::swap(controlForward_, controlBackward_);
}

// 1000:7e9d: the demo's moves (DS:1034); with the sword drawn he fights as
// a guard of skill 10; after the guard dies he stops
void Play::autocontrol_kid_demo()
{
    if (checkpoint_ == 0) {
        if (char_.sword == 0) {
            do_auto_moves(kDemoMoves);
        } else {
            guardSkill_ = 10;
            autocontrol_opponent();
            guardSkill_ = 11;
        }
    } else {
        controlShift2_ = int8_t(release_arrows());
        controlX_ = -1;
        controlForward_ = -1;
    }
}

// release_arrows (1000:7f54)
int Play::release_arrows()
{
    controlBackward_ = controlForward_ = controlUp_ = controlDown_ = 0;
    return 1;
}

// ---- The prince ----

// play_kid_frame (1000:1063)
void Play::play_kid_frame(const HeldControls& held)
{
    loadkid_and_opp();
    load_fram_det_col();
    check_killed_shadow();
    play_kid(held);
    if (next_ != Next::Play)
        return;
    if (char_.room != 0) {
        play_seq();
        fall_accel();
        fall_speed();
        load_frame_to_obj();
        load_fram_det_col();
        set_char_collision();
        bump_into_opponent();
        check_collisions();
        check_bumped();
        check_gate_push();
        check_action();
        check_press();
        check_spike_below();
        if (resurrectTime_ == 0) {
            check_spiked();
            check_chomped_kid();
        }
        check_knock();
    }
    savekid();
}

// play_kid (1000:7d36)
void Play::play_kid(const HeldControls& held)
{
    // fell_out (1000:7d0c): out of the level's rooms
    if (char_.alive < 0 && char_.room == 0) {
        take_hp(100);
        char_.alive = 0;
        char_.frame = 0xB9;
    }
    control_kid(held);
    if (char_.alive < 0)
        return;
    // is_dead (1000:86f9)
    const int frame = char_.frame;
    if (!((frame >= 0xB1 && frame <= 0xB2) || frame == 0xB9))
        return;
    // 1000:7d53, the resurrection potion's (resurrect_time): with the
    // cheats, later
    if (check_sound_playing() && sound_->current() != 5)
        return;
    if (char_.alive >= 0 && char_.alive < 6) {
        ++char_.alive;
    } else if (char_.alive == 6) {
        if (soundOn_ && currentLevel_ != 0 && currentLevel_ != 15)
            play_death_music();
        ++char_.alive;
    } else if (char_.alive == 7) {
        if (check_sound_playing())
            return;
        if (remMin_ == 0) {
            next_ = Next::TimeExpired;  // expired (1000:35ff)
            return;
        }
        show_press_button();
        ++char_.alive;
    }
}

// The timers of each frame (1000:53b5)
void Play::timers()
{
    if (unitedWithShadow_ > 0) {
        --unitedWithShadow_;
        if (unitedWithShadow_ == 0)
            --unitedWithShadow_;
    }
    if (guardNoticeTimer_ > 0)
        --guardNoticeTimer_;
    if (resurrectTime_ > 0)
        --resurrectTime_;
    // The slow fall lasts as long as its music
    if (isFeatherFall_ != 0 && !check_sound_playing())
        isFeatherFall_ = 0;
    // Level 8: the mouse comes 150 frames after the exit door opens
    if (currentLevel_ == 8 && drawnRoom_ == 16 && leveldoorOpen_ != 0) {
        ++leveldoorOpen_;
        if (leveldoorOpen_ == 150)
            mouse_arrives();
    }
}

// play_death_music (1000:8715): 32 against the shadow, 28 with the sword in
// the hand, else 24
void Play::play_death_music()
{
    int id = 0x18;
    if (guard_.charid == 1)
        id = 0x20;
    else if (holdingSword_ != 0)
        id = 0x1C;
    play_sound(id);
}

// check_spiked (1000:77a0)
void Play::check_spiked()
{
    const int frame = char_.frame;
    if (get_tile(char_.currRow, char_.currCol, char_.room) != kSpike)
        return;
    const int harmful = is_spike_harmful();
    if ((harmful >= 2 && ((frame > 6 && frame < 15) || (frame > 0x21 && frame < 0x28))) ||
        ((frame == 0x2B || frame == 0x1A) && harmful != 0))
        spiked();
}

// take_hp (1000:7805): true if it was the last hit point
bool Play::take_hp(int count)
{
    if (char_.charid == 0) {
        if (count < hitpCurr_) {
            hitpDelta_ = -count;
            return false;
        }
        hitpDelta_ = -hitpCurr_;
    } else {
        if (count < guardhpCurr_) {
            guardhpDelta_ = -count;
            return false;
        }
        guardhpDelta_ = -guardhpCurr_;
    }
    return true;
}

// do_delta_hp (1000:1436): on level 12 the shadow's wounds are his
void Play::do_delta_hp()
{
    if (opp_.charid == 1 && currentLevel_ == 12 && guardhpDelta_ != 0)
        hitpDelta_ = guardhpDelta_;
    int hp = hitpCurr_ + hitpDelta_;
    if (hp < 0)
        hp = 0;
    if (hp > hitpMax_)
        hp = hitpMax_;
    hitpCurr_ = hp;
    hp = guardhpCurr_ + guardhpDelta_;
    if (hp < 0)
        hp = 0;
    if (hp > guardhpMax_)
        hp = guardhpMax_;
    guardhpCurr_ = hp;
}

// play_sound (1000:1480); the log shows the sounds asked for
void Play::play_sound(int id)
{
    if (sound_)
        sound_->play_sound(id);
    char line[32];
    std::snprintf(line, sizeof(line), " sound %d", id);
    lastLog_ += line;
}

// check_sound_playing (1cc8:6723)
bool Play::check_sound_playing() const
{
    return sound_ && sound_->check_sound_playing();
}

// stop_sounds (1cc8:667f)
void Play::stop_sounds()
{
    if (sound_)
        sound_->stop_sounds();
}

// ---- Rooms ----

// exit_room (1000:3ec7)
void Play::exit_room()
{
    if (exitRoomTimer_ != 0) {
        --exitRoomTimer_;
        return;
    }
    loadkid();
    load_frame_to_obj();
    set_char_collision();
    roomleaveResult_ = leave_room();
    if (roomleaveResult_ < 0)
        return;
    savekid();
    nextRoom_ = char_.room;
    if (guard_.direction == 0x56)
        return;
    // The guard follows him if he fights and the next room has no guard of its own
    bool leave = true;
    const size_t kidRoom = size_t(kid_.room - 1);
    if (guard_.alive < 0 && guard_.sword == 2 && kid_.room >= 1 && kid_.room <= Level::kRooms &&
        (level_.guardsTile[kidRoom] >= 30 || level_.guardsSeqHi[kidRoom] != 0)) {
        switch (roomleaveResult_) {
        case 0:
            leave = guard_.x >= 91;
            break;
        case 1:
            leave = guard_.x < 165;
            break;
        case 2:
            leave = guard_.currRow >= 0;
            break;
        default:
            leave = guard_.currRow < 3;
            break;
        }
    }
    if (leave)
        leave_guard();
    else
        follow_guard();
}

// leave_room (1000:4004): which side he leaves the room by (-1: he stays)
int Play::leave_room()
{
    const int frame = char_.frame;
    const int action = char_.action;
    const int8_t y = int8_t(char_.y);
    int side;
    if (action != 5 && action != 4 && action != 3 && y <= 9 && y >= -16) {
        side = 2;   // up
    } else if (char_.y > 210) {
        side = 3;   // down
    } else if ((frame >= 0x87 && frame <= 0x95) || (frame >= 0x6E && frame <= 0x77) ||
               (frame >= 0x96 && frame <= 0xA2) || (frame >= 0xA6 && frame <= 0xA8) || action == 7) {
        return -1;  // climbing, standing up, with the sword, turning
    } else if (char_.direction != 0) {
        if (charXLeft_ < 0x37)
            side = 0;
        else if (charXLeft_ > 0xC5)
            side = 1;
        else
            return -1;
    } else {
        get_tile(char_.currRow, 9, char_.room);
        if (currTile2_ != kDoortopWithFloor && currTile2_ != kDoortop && charXRight_ > 200)
            side = 1;
        else if (charXRight_ < 0x3A)
            side = 0;
        else
            return -1;
    }
    switch (side) {
    case 0:
        // Level 4: the music when he comes back to the mirror (1000:41d3)
        if (leveldoorOpen_ != 0 && leveldoorOpen_ != 0x4D && currentLevel_ == 4 && char_.currRow == 0 &&
            char_.room == 11) {
            play_sound(0x19);
            leveldoorOpen_ = 0x4D;
        }
        // Level 3: the checkpoint (1000:4165)
        if (currentLevel_ == 3 && char_.room == 7) {
            checkpoint_ = 1;
            hitpBegLev_ = hitpMax_;
        }
        // Level 13, Jaffar dead: the exit door opens (1000:4143), with the moving objects
        break;
    case 1:
        // Level 12: the sword disappears (1000:4180)
        if (currentLevel_ == 12 && char_.room == 18) {
            get_tile(0, 1, 15);
            currRoomTile(currTilepos_) = kFloor;
        }
        // Level 13: he meets Jaffar (1000:41ae)
        if (currentLevel_ == 13 && leveldoorOpen_ == 0 && char_.room == 3)
            play_sound(0x1D);
        break;
    case 3:
        if (currentLevel_ == 6 && char_.room == 1)
            return -2;
        break;
    default:
        break;
    }
    goto_other_room(side);
    return side;
}

// goto_other_room (1000:3f86): into the room beside, with x or y moved by a room
int Play::goto_other_room(int direction)
{
    char_.room = level_.roomlinks[size_t(char_.room - 1)][size_t(direction)];
    switch (direction) {
    case 0:
        char_.x = uint8_t(char_.x + 140);
        return 1;
    case 1:
        char_.x = uint8_t(char_.x - 140);
        return 0;
    case 2:
        char_.y = uint8_t(char_.y + 189);
        char_.currRow = int8_t(y_to_row_mod4(char_.y));
        return 3;
    default:
        char_.y = uint8_t(char_.y - 189);
        char_.currRow = int8_t(y_to_row_mod4(char_.y));
        return 2;
    }
}

// check_the_end (1000:1178): the room shown changes
void Play::check_the_end()
{
    if (nextRoom_ == 0 || nextRoom_ == drawnRoom_)
        return;
    drawnRoom_ = nextRoom_;
    load_room_links();
    // Level 14, room 5: the princess; the end (1000:333a)
    if (currentLevel_ == 14 && drawnRoom_ == 5) {
        next_ = Next::TheEnd;
        return;
    }
    differentRoom_ = true;
    loadkid();
    anim_tile_modif();
    start_chompers();
    check_fall_flo();
    check_shadow();
}

// load_room_links (1000:a101)
void Play::load_room_links()
{
    roomBR_ = roomBL_ = roomAR_ = roomAL_ = 0;
    if (drawnRoom_ == 0) {
        roomB_ = roomA_ = roomR_ = roomL_ = 0;
        return;
    }
    const auto& links = level_.roomlinks[size_t(drawnRoom_ - 1)];
    roomL_ = links[0];
    roomR_ = links[1];
    roomA_ = links[2];
    roomB_ = links[3];
    if (roomA_ == 0) {
        if (roomL_ != 0)
            roomAL_ = level_.roomlinks[size_t(roomL_ - 1)][2];
        if (roomR_ != 0)
            roomAR_ = level_.roomlinks[size_t(roomR_ - 1)][2];
    } else {
        roomAL_ = level_.roomlinks[size_t(roomA_ - 1)][0];
        roomAR_ = level_.roomlinks[size_t(roomA_ - 1)][1];
    }
    if (roomB_ == 0) {
        if (roomL_ != 0)
            roomBL_ = level_.roomlinks[size_t(roomL_ - 1)][3];
        if (roomR_ != 0)
            roomBR_ = level_.roomlinks[size_t(roomR_ - 1)][3];
    } else {
        roomBL_ = level_.roomlinks[size_t(roomB_ - 1)][0];
        roomBR_ = level_.roomlinks[size_t(roomB_ - 1)][1];
    }
}

std::string Play::logLine()
{
    char line[160];
    std::snprintf(line, sizeof(line), "room %d x %d y %d dir %d row %d col %d anim %d action %d hp %d",
                  kid_.room, kid_.x, kid_.y, kid_.direction, kid_.currRow, kid_.currCol, kid_.frame, kid_.action,
                  hitpCurr_);
    std::string state = line;
    if (guard_.direction != 0x56) {
        // The guard of the room: where, his frame and hit points
        std::snprintf(line, sizeof(line), " | guard %d room %d x %d dir %d anim %d action %d hp %d", guard_.charid,
                      guard_.room, guard_.x, guard_.direction, guard_.frame, guard_.action, guardhpCurr_);
        state += line;
    }
    state += lastLog_;
    lastLog_.clear();
    if (state == lastLogState_)
        return std::string();
    lastLogState_ = state;
    return "frame " + std::to_string(frameCount_) + " " + state;
}

} // namespace pop1dos
