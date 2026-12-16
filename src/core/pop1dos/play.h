#pragma once

// A level being played, as PRINCE.EXE plays it: the prince, how the keys
// move him (his animation sequences), falling, landing, walls and leaving
// a room, the things that move (gates, buttons, loose floors, spikes,
// chompers, torches, potions, the sword, the exit door), the guards, the
// shadow and the sword fights, the sounds, and what is drawn each frame.
//
// The functions keep the names SDLPoP gives them (only as names: the code
// comes from PRINCE.EXE, whose addresses are given); the variables say where
// the original keeps them (DS:xxxx). Positions are bytes, as in the original:
// they wrap around the same way.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/pop1dos/level.h"
#include "core/pop1dos/levelGraphics.h"
#include "core/pop1dos/princeExe.h"
#include "core/pop1dos/roomRenderer.h"
#include "core/pop1dos/sound.h"
#include "platform/indexedFrame.h"

namespace pop1dos {

// The keys that move the prince, held down now (the original reads the
// keyboard's state: arrows or keypad, and Shift).
struct HeldControls {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool upLeft = false;    // Home / keypad 7: jump to the left
    bool upRight = false;   // Page Up / keypad 9: jump to the right
    bool center = false;    // keypad 5: crouch
    bool shift = false;
};

// Someone of the game (16 bytes in the original: Char at DS:3f1e, the
// prince at DS:4556, the guard at DS:44d6, the opponent at DS:4f70).
struct Character {
    uint8_t frame = 0;
    uint8_t x = 0;          // 58 is the left edge of the room, 14 a tile
    uint8_t y = 0;          // the feet
    int8_t direction = 0;   // 0 looking right, -1 left (0x56: nobody, for guards)
    int8_t currCol = 0;
    int8_t currRow = 0;
    int8_t action = 0;      // 0 stand, 1 run/jump, 2 hang and climb, 3 in the air, 4 falling, 5 bumped, 6 hang straight, 7 turn
    int8_t fallX = 0;
    int8_t fallY = 0;
    uint8_t room = 0;
    uint8_t repeat = 0;
    int8_t charid = 0;      // 0 the prince, 1 his shadow, 2 a guard, 4 the skeleton, 5 the princess, 6 the vizier
    int8_t sword = 0;       // 2: drawn
    int8_t alive = 0;       // < 0 alive; from 0 counts the frames since he died
    uint16_t currSeq = 0;   // DS offset of the next byte of his sequence (seqtbl, DS:1a80 on)
};

class Play {
public:
    // Starts level `number` (already loaded) as play_level (1000:4ccc) and
    // do_startpos (1000:4e1b) do; `newGame` as start_level (1000:4c70) does
    // first (3 hit points). The exe, level and graphics must outlive this
    // object; the level is copied (playing changes it).
    void start(const PrinceExe& exe, const Level& level, const LevelGraphics& graphics, int number, bool newGame);

    // Whether the game is paused (Esc, "GAME PAUSED").
    bool isPaused() const { return paused_; }

    // A key pressed: kept until the next frame, which reads it as
    // process_key does (one each frame).
    void pressKey(int key, bool shift, bool ctrl);

    // Plays one frame of the game (play_frame, 1000:09d0) with the keys held
    // down, and draws it. Returns what the frame asks the game to do next.
    // TimeExpired: the scene of the time run out, then the title (1000:35ff);
    // TheEnd: the last scene and the victory (1000:333a).
    enum class Next { Play, RestartLevel, NextLevel, Title, TimeExpired, TheEnd };
    Next playFrame(const HeldControls& held);

    // The ticks (1/60 s) this frame lasts: 5, or 6 with the sword drawn
    // (play_level_2, 1000:5170).
    int ticksPerFrame() const;

    // The cheat keys of "improved" move the view between rooms (next_room).
    void setCheats(bool cheats) { cheats_ = cheats; }

    // For tests: the next start() puts the prince at this tile (0-29) of
    // this room instead of the level's start.
    // The sounds it plays (kept by the caller).
    void setSound(Sound* sound) { sound_ = sound; }

    void setStartOverride(int room, int tilepos)
    {
        startRoomOverride_ = room;
        startPosOverride_ = tilepos;
    }

    // Shows another room (tests); false if it does not exist.
    bool showRoom(int room);

    const platform::IndexedFrame& frame() const { return frame_; }
    // Not the original's (the smooth motion option): the picture between
    // the last two frames of play, `t` of the way (0: the one before, 1: the
    // last), drawn again with the people and the falling floors moved
    // between their two places; the rest as in the last frame. Its frames
    // drawn so far (to know whether a frame of play drew a new one)
    void drawBetweenFrames(double t, platform::IndexedFrame& out) const;
    int framesDrawn() const { return framesDrawn_; }
    // In a scene: how far the time is (0-1) from its last frame to its next,
    // `fraction` into the tick after the last one run; -1 when it is not
    // drawing frames (a wait, a fade) and there is nothing to draw between
    double sceneProgress(double fraction) const;
    // The graphics mode the frame was drawn in.
    GraphicsMode frameMode() const { return frameMode_; }
    const Character& kid() const { return kid_; }
    const Character& guard() const { return guard_; }
    int guardHitPoints() const { return guardhpCurr_; }
    // The level to play after Next::NextLevel
    int nextLevel() const { return nextLevel_; }
    int drawnRoom() const { return drawnRoom_; }
    int levelNumber() const { return currentLevel_; }

    // A saved game (PRINCE.SAV, save_game 1000:1f13 / load_game 1000:1ff3)
    struct SavedGame {
        int remMin = 60;
        int remTick = 719;
        int level = 1;
        int hitpBegLev = 3;
    };
    // The time left (DS:516e, 5172), for the Hall of Fame.
    int remainingMinutes() const { return remMin_; }
    int remainingTicks() const { return remTick_; }
    // Reads UserData/PRINCE.SAV; false if there is none or it is wrong.
    static bool readSavedGame(SavedGame& game);
    // The next start() with a new game uses this game's time and hit points.
    void useSavedGame(const SavedGame& game);

    // ---- The cutscenes (playCutscene.cpp) ----
    // A step of a scene: what one of the scene functions of PRINCE.EXE does
    struct CutsceneOp {
        enum class Kind {
            Init,               // place someone in Char (value: the exe's function)
            SaveKid, SaveShad,  // Char into the prince's or the guard's place
            KidSeq, ShadSeq,    // a sequence for one of them (1000:2b41, 1000:2b28)
            KidFrame0,          // the one in the prince's place goes
            Sound,              // ask for a sound
            Hourglass,          // the hourglass's state
            HourglassAndSand,   // its state, and the sand runs (1000:312a)
            Sand,               // the sand's state (-1: still)
            Flash,              // flashes for this many frames
            Speed,              // ticks per frame
            NoSkip,             // keys do not end the scene
            Show,               // the room on the screen, without a fade
            Wait,               // this many frames (1000:2944)
            WaitSoundFrames,    // frames until the sound ends
            WaitSoundTicks,     // the sound to end, nothing drawn
            FadeIn, FadeOut,    // frames during a fade
        };
        Kind kind;
        int value;
    };
    // The scene played before level `level` (tbl_cutscenes, DS:10b2): the
    // address of its function, or 0.
    static uint16_t cutsceneBeforeLevel(const PrinceExe& exe, int level);
    // Starts the scene of function `scene` (1000:2f3c the title's, 2f08,
    // 2ed4, 2c95, 2cff, 2e75 before levels, 2d64 the end, 2e1f the time
    // run out) with its graphics (loadCutsceneGraphics), which must outlive
    // it, as cutscene (1000:3638) does.
    void startCutscene(const PrinceExe& exe, const LevelGraphics& graphics, uint16_t scene);
    // One tick (1/60 s) of the scene; `keyPressed` ends it if it lets keys
    // do so. Returns false once it has ended. The picture is frame().
    bool cutsceneTick(bool keyPressed);

    // A line about the frame for the game log (empty if nothing changed).
    std::string logLine();

private:
    // ---- play.cpp: the frame, keys, rooms ----
    void do_startpos();
    bool process_key();
    void process_cheat_key(int code, std::string& message);
    void save_game();
    void do_paused(const HeldControls& held);
    void read_keyb_control(const HeldControls& held);
    void control_kid(const HeldControls& held);
    void read_user_control();
    void user_control();
    void flip_control_x();
    int release_arrows();
    void play_kid_frame(const HeldControls& held);
    void play_kid(const HeldControls& held);
    void do_delta_hp();
    void exit_room();
    int leave_room();
    int goto_other_room(int direction);
    void check_the_end();
    void load_room_links();
    bool take_hp(int count);
    void play_sound(int id);
    void stop_sounds();
    // play_death_music (1000:8715)
    void play_death_music();
    // The timers of each frame (1000:53b5)
    void timers();

    // ---- playCutscene.cpp ----
    void addCutscene2or6(uint16_t princess);
    int hourglass_state() const;
    void cutscene_init(uint16_t function);
    bool runOps();
    bool blindTick();
    bool fadeTick();
    void cutscene_frame();
    void draw_cutscene_frame();
    void draw_star(int star, bool onScreen);
    void showCutscenePalette(bool flash = false);

    // ---- playGuards.cpp: the guards, the shadow, the skeleton, the mouse ----
    void loadshad() { char_ = guard_; }
    void saveshad() { guard_ = char_; }
    void savekid_and_opp() { savekid(); guard_ = opp_; }
    void loadshad_and_opp() { loadshad(); opp_ = kid_; }
    void saveshad_and_opp() { saveshad(); kid_ = opp_; }
    // do_init_shad (1000:3b00): the shadow from 7 bytes of the exe's data
    void do_init_shad(int seq, uint16_t source);
    // get_guard_hp (1000:3b44)
    void get_guard_hp();
    // check_shadow (1000:3b64): the shadow or the room's guard as the room changes
    void check_shadow();
    // enter_guard (1000:3c12)
    void enter_guard();
    // leave_guard (1000:3df5): the guard stays in his room as he is now
    void leave_guard();
    // follow_guard (1000:3e9e): the guard goes into the next room with the prince
    void follow_guard();
    // check_guard_fallout (1000:3d69)
    void check_guard_fallout();
    // init_guards_x (1000:5597): each guard's x from his tile, at the level's start
    void init_guards_x();
    // check_skel (1000:491f): the skeleton of level 3 wakes up
    void check_skel();
    // check_can_guard_see_kid (1000:55dd)
    void check_can_guard_see_kid();
    // 1000:571d: the tile of the prince's row at x
    int get_tile_at_kid(int x);
    // play_guard_frame (1000:1103)
    void play_guard_frame();
    // play_guard (1000:7ed9)
    void play_guard();
    // on_guard_killed (1000:8748)
    void on_guard_killed();
    // clear_char (1000:8794)
    void clear_char();
    // check_killed_shadow (1000:88bd): level 12, hurting the shadow hurts him
    void check_killed_shadow();
    // bump_into_opponent (1000:552e)
    void bump_into_opponent();
    // check_guard_bumped (1000:6077)
    void check_guard_bumped();
    // check_chomped_guard (1000:613d, 1000:6164)
    void check_chomped_guard();
    bool check_chomped_here();
    // check_mirror (1000:541c) and check_mirror_image (1000:54df)
    void check_mirror();
    void check_mirror_image();
    // jump_through_mirror (1000:548e): the shadow comes out of the mirror
    void jump_through_mirror();
    // mouse_arrives (1000:573e): level 8
    void mouse_arrives();
    // draw_guard_hp (1000:1314): the guard's triangles, `curr` of `max`
    void draw_guard_hp(int max, int curr);
    // control_guard_inactive (1000:8987)
    void control_guard_inactive();
    // The guards' moves (autocontrol_*, 1000:4206 to 1000:4b82)
    void move_0_nothing();
    void move_1_forward();
    void move_2_backward();
    void move_3_up();
    void move_4_down();
    void move_up_back();
    void move_down_back();
    void move_down_forw();
    void move_6_shift();
    void move_7();
    void autocontrol_opponent();
    void autocontrol_kid_demo();
    void autocontrol_mouse();
    void autocontrol_shadow();
    void autocontrol_guard();
    void autocontrol_guard_inactive();
    void autocontrol_guard_active();
    void autocontrol_guard_kid_far();
    void guard_follows_kid_down();
    void autocontrol_guard_kid_in_sight(int distance);
    void autocontrol_guard_kid_armed(int distance);
    void guard_advance();
    void guard_block();
    void guard_strike();
    void do_auto_moves(uint16_t moves);
    void autocontrol_shadow_level4();
    void autocontrol_shadow_level5();
    void autocontrol_shadow_level6();
    void autocontrol_shadow_level12();
    // A word of the exe's tables of the guards' skills (12 words each)
    int skillTable(uint16_t table) const { return exe_->word(uint16_t(table + guardSkill_ * 2)); }

    // ---- playFight.cpp: the sword fights ----
    void draw_sword();
    void control_with_sword();
    void swordfight();
    void sword_strike();
    void parry();
    void back_with_sword();
    void forward_with_sword();
    void check_sword_hurting();
    void check_sword_hurt();
    void hurt_by_sword();
    void check_hurting();
    void check_sword_vs_sword();

    // ---- The bottom bar (playStatus.cpp) ----
    // A text of the exe's data segment
    std::string exeText(uint16_t offset) const;
    // display_text_bottom (1000:c758)
    void display_text_bottom(const std::string& text);
    // erase_bottom_text (1000:c781); with `resetTimes` the text's time ends
    void erase_bottom_text(bool resetTimes);
    // show_level (1000:c6bc)
    void show_level();
    // show_time (1000:c5bc)
    void show_time();
    // The bottom text's time at the end of draw_game_frame (1000:0b74)
    void update_bottom_text();
    // "Press Button to Continue" after the death music (1000:7dd5)
    void show_press_button();
    // draw_kid_hp (1000:12a5)
    void draw_kid_hp(int curr, int max);
    // The bottom bar of the frame: life and text
    void draw_bottom_bar();
    // draw_text (1cc8:3de7) of one line in the bottom text's rectangle
    void draw_text_in_rect(const std::string& text);
    bool check_sound_playing() const;
    int prandom(int max);

    // ---- playMoves.cpp: sequences, frames, tiles, falling ----
    void loadkid() { char_ = kid_; }
    void savekid() { kid_ = char_; }
    void loadkid_and_opp() { loadkid(); opp_ = guard_; }
    void seqtbl_offset_char(int seq);
    void play_seq();
    void load_frame();
    void load_fram_det_col();
    void determine_col();
    int dx_weight();
    int char_dx_forward(int dx);
    int get_tile_div_mod(int x);
    int get_tile_div_mod_m7(int x) { return get_tile_div_mod(x - 7); }
    int y_to_row_mod4(int y) const;
    void load_frame_to_obj();
    void reset_obj_clip();
    void set_char_collision();
    void fall_accel();
    void fall_speed();
    void check_action();
    void check_on_floor();
    void start_fall();
    void do_fall();
    void land();
    void spiked();
    void check_grab();
    bool can_grab_front_above();
    bool can_grab();
    void in_wall();
    int distance_to_edge_weight();
    int distance_to_edge(int x);
    int get_edge_distance();
    int wall_distance(int tile);
    int wall_distance_back(int tile);
    int is_spike_harmful();
    void stuck_lower();
    void clip_char();

    // get_tile (1000:714e) and its forms around the character
    int get_tile(int row, int col, int room);
    int find_room_of_tile();
    void get_room_address(int room) { currRoom_ = room; }
    // The tiles of the room get_room_address chose (room 0, outside the
    // level: a spare tile, as the original's buffer for it)
    uint8_t& currRoomTile(int tilepos)
    {
        return validTile(tilepos) ? level_.fg[size_t((currRoom_ - 1) * 30 + tilepos)] : spareTile_;
    }
    uint8_t& currRoomModif(int tilepos)
    {
        return validTile(tilepos) ? level_.bg[size_t((currRoom_ - 1) * 30 + tilepos)] : spareModif_;
    }
    bool validTile(int tilepos) const
    {
        return currRoom_ >= 1 && currRoom_ <= Level::kRooms && tilepos >= 0 && tilepos < 30;
    }
    int get_tile_at_char() { return get_tile(char_.currRow, char_.currCol, char_.room); }
    int get_tile_infrontof_char();
    int get_tile_infrontof2_char();
    int get_tile_behind_char();
    int get_tile_above_char();
    int get_tile_behind_above_char();
    int get_tile_front_above_char();
    static bool tile_is_floor(int tile);
    static int wall_type(int tile);
    int get_left_wall_xpos(int row, int col, int room);
    int get_right_wall_xpos(int row, int col, int room);
    int x_bump(int col) const { return exe_->byte(uint16_t(0x25BD + col)); }
    int y_land(int row) const { return exe_->signedWord(uint16_t(0x23B0 + row * 2)); }
    int dir_front() const { return exe_->signedByte(uint16_t(0x23A1 + char_.direction)); }
    int dir_behind() const { return exe_->signedByte(uint16_t(0x23A3 + char_.direction)); }
    int char_opp_dist() const;
    bool gate_blocks() const;

    // ---- playCollisions.cpp: walls and gates ----
    void check_collisions();
    void clear_coll_rooms();
    void move_coll_to_prev();
    void get_row_collision_data(int row, std::array<int8_t, 10>& rooms, std::array<uint8_t, 10>& flags);
    void check_bumped();
    void check_bumped_look_left();
    void check_bumped_look_right();
    bool is_obstacle_at_col(int col);
    bool is_obstacle();
    int adjust_for_room_offset(int x);
    void bumped(int delta, int pushDirection);
    void bumped_fall();
    void bumped_floor(int pushDirection);
    void bumped_sound();
    void check_gate_push();
    void check_spiked();

    // ---- playControl.cpp: what the keys make the prince do ----
    void control();
    void control_crouched();
    void control_standing();
    void up_pressed();
    void down_pressed();
    void go_up_leveldoor();
    void control_turning();
    void crouch();
    void back_pressed();
    void forward_pressed();
    void control_running();
    void safe_step();
    bool check_get_item();
    void get_item();
    void do_pickup(int objectType);
    void control_startrun();
    void control_jumpup();
    void standing_jump();
    void check_jump_up();
    void jump_up_or_grab();
    void grab_up_no_floor_behind();
    void jump_up();
    void control_hanging();
    void can_climb_up();
    void hang_fall();
    void grab_up_with_floor_behind();
    void run_jump();
    int back_delta_x(int delta) const { return char_.direction >= 0 ? -delta : delta; }

    // ---- playDraw.cpp: the picture of a frame ----
    void draw_game_frame();
    void add_kid_to_objtable();
    // add_guard_to_objtable (1000:c438)
    void add_guard_to_objtable();
    // add_objtable (1000:c49c): the object (obj_*) into the list to draw
    void add_objtable(int type);
    // 1000:737c: moves the object dx forward
    void add_obj_x(int dx);
    // calc_screen_x_coord (1000:c716)
    static int calc_screen_x_coord(int x);
    // draw_hurt_splash (1000:882e)
    void draw_hurt_splash();
    // add_sword_to_objtable (1000:88f8)
    void add_sword_to_objtable();
    void set_objtile_at_char();
    void redraw_at_char();
    void redraw_at_char2();
    void drawStaticRoom();
    void set_redraw(std::array<uint8_t, 30>& marks, int tilepos, uint8_t frames);
    void set_redraw_fore(int tilepos, uint8_t frames);
    int get_tilepos(int row, int col) const;
    int get_tilepos_nominus(int row, int col) const;
    void draw_mobs();
    void draw_mob();
    void add_mob_to_objtable(int y);

    // ---- playObjects.cpp: the things that move ----
    struct Trob {           // a tile that moves (trob, DS:4582: 3 bytes)
        uint8_t tilepos = 0;
        uint8_t room = 0;
        int8_t type = 0;    // < 0: done
    };
    struct Mob {            // a loose floor falling (mob, DS:4db2: 6 bytes)
        uint8_t xh = 0;     // its column * 4
        uint8_t y = 0;
        uint8_t room = 0;
        int8_t speed = 0;   // -1: landed, gone
        uint8_t type = 0;
        uint8_t row = 0;
    };
    void process_trobs();
    void animate_tile();
    bool trob_in_drawn_room();
    void set_redraw_anim_right();
    void set_redraw_anim_curr();
    void redraw_at_trob();
    void redraw_tile_height();
    void draw_trob();
    int get_trob_pos_in_drawn_room() const;
    int get_trob_right_pos_in_drawn_room() const;
    int get_trob_right_above_pos_in_drawn_room() const;
    void animate_torch();
    void animate_potion();
    void animate_sword();
    void animate_chomper();
    void animate_spike();
    void animate_door();
    void gate_stop();
    void animate_leveldoor();
    void animate_button();
    void animate_empty();
    void animate_loose();
    void loose_shake(bool always);
    int remove_loose(int tilepos);
    void start_anim_torch(int tilepos, int room);
    void start_anim_potion(int tilepos, int room);
    void start_anim_sword(int tilepos, int room);
    void start_anim_chomper(int modifier, int tilepos, int room);
    void start_anim_spike(int tilepos, int room);
    int trigger_gate(int buttonType, int tilepos);
    int trigger_1(int buttonType, int tilepos, int tileType);
    void do_trigger_list(int buttonType, int index);
    void add_trob(int type, int tilepos, int room);
    int find_trob() const;
    int get_doorlink_timer(int index) const { return level_.doorlinks2[size_t(index)] & 0x1F; }
    void set_doorlink_timer(int index, int value);
    int get_doorlink_tile(int index) const { return level_.doorlinks1[size_t(index)] & 0x1F; }
    bool get_doorlink_next(int index) const { return (level_.doorlinks1[size_t(index)] & 0x80) == 0; }
    int get_doorlink_room(int index) const;
    void trigger_button(int modifier, int buttonType, bool sound);
    void died_on_button();
    void start_level_door(int tilepos, int room);
    void make_loose_fall(int modifier);
    void start_chompers();
    void loose_make_shake();
    void do_knock(int row, int room);
    void add_mob();
    int get_curr_tile(int tilepos);
    void do_mobs();
    void move_mob();
    void move_loose();
    void loose_land();
    void loose_fall();
    void redraw_mob();
    void mob_down_a_row();
    void check_loose_fall_on_kid();
    void fell_on_your_head();
    void play_door_sound_if_visible(int sound);
    void check_press();
    void check_spike_below();
    void check_knock();
    void check_chomped_kid();
    void chomped();
    void anim_tile_modif();
    void check_fall_flo();
    void find_level_door_in_start_room();
    void proc_get_object();
    void add_life();

    const PrinceExe* exe_ = nullptr;
    const LevelGraphics* graphics_ = nullptr;
    Level level_;
    bool cheats_ = false;
    int startRoomOverride_ = 0, startPosOverride_ = 0;
    std::vector<int> keys_;         // pressed keys (key code | 0x100 Shift | 0x200 Ctrl)
    Next next_ = Next::Play;

    // The level and the rooms
    int currentLevel_ = 0;          // DS:10b0
    int nextLevel_ = 0;             // DS:3f12
    int drawnRoom_ = 0;             // DS:4298
    int nextRoom_ = 0;              // DS:4eb8
    bool differentRoom_ = false;    // DS:4f86
    int roomL_ = 0, roomR_ = 0, roomA_ = 0, roomB_ = 0;         // DS:4eb0, 4ebe, 4e90, 4e94
    int roomAL_ = 0, roomAR_ = 0, roomBL_ = 0, roomBR_ = 0;     // DS:45dc, 4812, 4600, 4818
    bool haveSword_ = false;        // DS:369e
    int leveldoorOpen_ = 0;         // DS:4294
    int needLevel1Music_ = 0;       // DS:4e9a
    int pickupObjType_ = 0;         // DS:5170
    int checkpoint_ = 0;            // DS:4e6c (level 3)
    int roomleaveResult_ = 0;       // DS:4ee8
    int exitRoomTimer_ = 0;         // DS:5d9a
    std::vector<Trob> trobs_;       // DS:4582, count DS:516a (30 at most)
    Trob trob_;                     // the one being animated (DS:4eac)
    std::vector<Mob> mobs_;         // DS:4db2, count DS:4288 (14 at most)
    Mob curmob_;                    // DS:4e9c
    size_t mobIndex_ = 0;           // DS:4580
    int currModifier_ = 0;          // DS:4524 (get_curr_tile)
    int currTile_ = 0;              // DS:4ebd (get_curr_tile)
    int currTileTemp_ = 0;          // DS:5b3a
    int lastLooseSound_ = 0;        // DS:6174
    int isGuardNotice_ = 0;         // DS:456e
    int flashColor_ = 0;            // DS:4f84
    int flashTime_ = 0;             // DS:454e
    bool upsideDown_ = false;       // DS:5082
    uint32_t randomSeed_ = 0;       // DS:4dac
    uint8_t spareTile_ = 0, spareModif_ = 0;
    Sound* sound_ = nullptr;
    int remMin_ = 60;               // DS:516e, minutes left
    int remTick_ = 719;             // DS:5172, frames left of the minute
    int isShowTime_ = 0;            // DS:451a
    int textTimeRemaining_ = 0;     // DS:617a
    int textTimeTotal_ = 0;         // DS:4e56
    bool seamless_ = false;         // DS:5a78: level 13 follows 12 without "LEVEL"
    std::string bottomText_;        // the text at the bottom (empty: none)
    bool soundOn_ = true;           // DS:3188, the sound option (Ctrl+S)
    int guardSkill_ = 0;            // DS:4566
    int currGuardColor_ = 0;        // DS:5a7a
    std::array<uint8_t, 48> guardColors_{};    // palette row 8 as the last room with a coloured guard left it
    int justblocked_ = 0;           // DS:36c6
    int kidSwordStrike_ = 0;        // DS:4296
    int guardRefrac_ = 0;           // DS:452c
    int demoTime_ = 0;              // DS:4ec4
    int demoIndex_ = 0;             // DS:480e
    int guardNoticeTimer_ = 0;      // DS:3f30
    int unitedWithShadow_ = 0;      // DS:5080
    int jumpedThroughMirror_ = 0;   // DS:449a
    int shadowInitialized_ = 0;     // DS:44ea
    int distanceMirror_ = 0;        // DS:3f16
    std::array<bool, 16> guardTriangles_{};    // the guard's triangles drawn at the bottom right

    // The people
    Character char_;                // DS:3f1e
    Character kid_;                 // DS:4556
    Character guard_;               // DS:44d6
    Character opp_;                 // DS:4f70
    int hitpCurr_ = 0, hitpMax_ = 0, hitpDelta_ = 0;    // DS:4e96, 61e2, 61e0
    int hitpBegLev_ = 3;            // DS:4806
    int guardhpCurr_ = 0, guardhpMax_ = 0, guardhpDelta_ = 0;   // DS:5b5a, 4e54, 4e36
    int canGuardSeeKid_ = 0;        // DS:5b3c
    int holdingSword_ = 0;          // DS:5b3e
    int offguard_ = 0;              // DS:44e8
    int grabTimer_ = 0;             // DS:36a6
    int isScreaming_ = 0;           // DS:44f2
    int isFeatherFall_ = 0;         // DS:425a
    int knock_ = 0;                 // DS:449c: +1 or -1 when he lands hard (loose floors shake)
    int droppedout_ = 0;            // DS:3f2e (guards: the prince dropped down out of sight)
    int resurrectTime_ = 0;         // DS:3f32
    int isKeyboardMode_ = 1;        // DS:2a6e: 1 without a joystick

    // The frame being shown (cur_frame, DS:677c: image, sword, dx, dy, flags)
    struct Frame {
        uint8_t image = 0, sword = 0;
        int8_t dx = 0, dy = 0;
        uint8_t flags = 0;
    } curFrame_;
    int prevFrame_ = 0;             // DS:4292 (start_fall)

    // The object being placed (obj_*)
    int objDirection_ = 0;          // DS:4ea8
    int objId_ = 0;                 // DS:449e
    int objChtab_ = 0;              // DS:4e98
    int objX_ = 0;                  // DS:4802
    uint8_t objY_ = 0;              // DS:4811
    int objClipLeft_ = 0, objClipTop_ = 0, objClipRight_ = 320, objClipBottom_ = 192;   // DS:44a0, 44c0, 44ba, 427e
    int objTilepos_ = 0;            // DS:451c
    int objXl_ = 0;                 // DS:4814 (also tile_mod of get_tile_div_mod)

    // The character's box (set_char_collision)
    int charWidthHalf_ = 0;         // DS:610c
    int charHeight_ = 0;            // DS:4816
    int charXLeft_ = 0, charXLeftColl_ = 0, charXRight_ = 0, charXRightColl_ = 0;  // DS:3f18, 3f1c, 3f0c, 44f4
    int charTopY_ = 0;              // DS:4f88
    int charTopRow_ = 0, charBottomRow_ = 0;    // DS:5b8c, 36a0
    int charColLeft_ = 0, charColRight_ = 0;    // DS:6176, 4570
    int prevCharTopRow_ = 0, prevCharColRight_ = 0, prevCharColLeft_ = 0;   // DS:4548, 4528, 44c8

    // What get_tile found
    int tileRoom_ = 0;              // DS:4526
    int tileCol_ = 0;               // DS:452e
    int tileRow_ = 0;               // DS:4532
    int currRoom_ = 0;              // the room curr_room_tiles points to (DS:677a)
    int currTilepos_ = 0;           // DS:44e7
    int currTile2_ = 0;             // DS:44f7
    int infrontx_ = 0;              // DS:6172
    int tileColBehind_ = 0;         // DS:44f0
    int aboveRow_ = 0;              // DS:452a
    int throughTile_ = 0;           // DS:4e0c
    int tileXpos_ = 0;              // DS:4e0a
    int edgeType_ = 0;              // DS:6781

    // Walls near the character (check_collisions)
    int collisionRow_ = 0, prevCollisionRow_ = 0;           // DS:4256, 44bc
    int leftCheckedCol_ = 0, rightCheckedCol_ = 0;          // DS:4286, 4e08
    int bumpColLeftOfWall_ = -1, bumpColRightOfWall_ = -1;  // DS:452b, 456c
    std::array<int8_t, 10> currRowCollRoom_{}, belowRowCollRoom_{}, aboveRowCollRoom_{}, prevCollRoom_{};
    std::array<uint8_t, 10> currRowCollFlags_{}, belowRowCollFlags_{}, aboveRowCollFlags_{}, prevCollFlags_{};

    // The keys (control_*: < 0 pressed now, 1 used up until released)
    int8_t controlX_ = 0, controlY_ = 0, controlShift_ = 0;                 // DS:4810, 481a, 4eb6
    int8_t controlForward_ = 0, controlBackward_ = 0, controlUp_ = 0, controlDown_ = 0, controlShift2_ = 0;  // DS:44a2, 4284, 4520, 4293, 4804
    int8_t ctrl1Forward_ = 0, ctrl1Backward_ = 0, ctrl1Up_ = 0, ctrl1Down_ = 0, ctrl1Shift2_ = 0;          // DS:4ece, 4ec2, 4f82, 4ec6, 44f6

    // Drawing
    platform::IndexedFrame frame_;
    GraphicsMode frameMode_ = GraphicsMode::Vga;
    RedrawMarks marks_;
    std::vector<SceneObject> objects_;
    // The smooth motion (ours): what the last two frames drew, kept by
    // draw_game_frame for drawBetweenFrames
    // where an object is seen (drawBetweenFrames)
    bool seenAt(const SceneObject& object, double& x, double& y) const;
    int framesDrawn_ = 0;
    int drawOwner_ = 0;                       // SceneObject::owner of what is added now
    platform::IndexedFrame smoothRoom_;       // the room before the people
    RedrawMarks smoothMarks_, smoothMarksBefore_;
    std::vector<SceneObject> smoothObjects_, smoothObjectsBefore_;
    int smoothDrawnRoom_ = 0;
    bool smoothScene_ = false;                // the last frame was a scene's
    std::vector<TableImage> smoothImages_;    // a scene's other images
    std::array<uint8_t, Level::kRooms * 30> smoothBg_{}, smoothBgBefore_{};   // the gates' and doors' openness
    int smoothKidFrame_ = 0;
    PrinceTile smoothPrince_;
    std::string lastLog_;           // the sounds of this frame, for the log
    std::string lastLogState_;
    int frameCount_ = 0;

    // ---- The cutscenes ----
    enum class Fade { None, In, Out };
    std::vector<CutsceneOp> ops_;
    size_t pc_ = 0;
    int framesLeft_ = 0;            // DS:4ea4
    int frameTicks_ = 0;            // timer 0 (DS:34c6)
    int cutsceneFrameTicks_ = 6;    // DS:3f10
    bool inFrames_ = false;
    bool canSkipCutscene_ = true;   // DS:5a7c == 0
    bool cutsceneShown_ = false;    // the room is on the screen
    Fade fading_ = Fade::None;
    int fadeRowsDim_ = 64;          // how much the faded rows are darkened
    int fadeMax_ = 0;
    int fadeTicks_ = 0;
    std::vector<uint8_t> blindPicture_;     // what a fade in shows, outside VGA
    int hourglassState_ = 0;        // DS:5b54
    int hourglassSand_ = -1;        // DS:4568
    int flashShowing_ = 0;
    int torchToggle_ = 0;           // DS:4eb4
    bool cutsceneTablesRead_ = false;
    std::array<int, 6> starStep_{}; // DS:0ed8 + 6n
    std::array<int, 2> flameFrame_{}; // DS:0f0e
    platform::IndexedFrame background_; // the room off the screen

    bool paused_ = false;           // DS:507a (Esc)
    bool pauseShown_ = false;
    bool blind_ = false;            // DS:4eb2 (cheat Shift+B)
    bool loadedGame_ = false;       // DS:44ae
    SavedGame savedGame_;
};

} // namespace pop1dos
