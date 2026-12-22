#pragma once

// Playing a level, as the ROM's game loop (01:ed23) plays it: the same
// logic as the Apple II original (the names here are that source's), in
// work RAM where the ROM keeps it. The game advances once every 4 frames;
// the sprites are drawn every frame. Done so far: the prince's turn (his
// start, animation, controls, moves, falls and landings) and the rooms he
// goes through.
// See docs/POP1_SNES.md, "El juego".

#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

#include "core/pop1snes/console.h"
#include "core/pop1snes/menus.h"
#include "core/pop1snes/sprites.h"

namespace pop1snes {

class Play {
public:
    Play(Console& console, Sprites& sprites, Menus& menus) : console_(console), sprites_(sprites), menus_(menus) {}
    // A flash still on is put out (the console's next frame does it), as
    // when the ending's journey ends a level on the turn of a flash
    ~Play() { endFlash(); }

    // 01:ed23: level n (from 0) loaded and started, its first room shown
    // (development: from `room`, on its first floor place, if given)
    void startLevel(int level, int room = -1);

    // One frame (1/60 s)
    void tick();
    // The next startLevel a game from the password read (01:ed59)
    void startFromPassword() { fromPassword_ = true; }
    // The game is lost ($0579 fe: the time up, or the continue not taken):
    // the ROM then leaves the levels (00:8048 → 03:9bf0)
    bool over() const { return over_; }
    // Over after the princess's last scene (7): the ending next (01:f3d3)
    bool endingDue() const { return endingDue_; }

    // 02:c821: princess scene n (0-9, docs/POP1_SNES.md), then level `next`
    // (scene 0, the story's, ends with sceneOver())
    void startScene(int scene, int next);
    bool sceneOver() const { return scene_ == kSceneOver; }

    // The pad held this frame, as the console's word: A 0x0080, X 0x0040,
    // L 0x0020, R 0x0010, B 0x8000, Y 0x4000, Select 0x2000, Start 0x1000,
    // up 0x0800, down 0x0400, left 0x0200, right 0x0100
    void setPad(uint16_t buttons);

    // What happened since the last call, a line each, for the player's log:
    // the levels started, the rooms entered, the prince's deaths (where, how
    // he stood, his strength, the opponent's)
    std::vector<std::string> takeLog() { return std::move(log_); }

private:
    uint8_t& at(uint32_t address) { return *console_.ram(address); }
    void watchTurn();             // the log's lines of this turn
    void levelEndTurn();          // 01:ef65-01:f79e: faded out, then the next level
    int levelEnd_ = 0;            // 1 the level's window shown, 2 the fade
    bool fromPassword_ = false;
    std::vector<std::string> log_;
    int loggedLevel_ = -1, loggedRoom_ = -1;
    bool loggedAlive_ = true;
    int lastStrength_ = 0, lastPosn_ = 0, lastAction_ = 0, lastHurt_ = 0;

    void loadKid();               // 01:b565 LoadKid: the prince to the character's place
    void saveKid();               // 01:b571 SaveKid
    void startKid();              // 01:e01b startkid
    void jumpSeq(int sequence);   // 01:ae42 jumpseq
    uint8_t getSeq();             // 01:ae54
    void animChar();              // 01:958a animchar
    int addCharX(int dx);         // 01:ae6b addcharx: dx the way the character faces
    void drawKid();               // 01:f541: the prince's sprite, as 01:b0f1 and 01:bfac
    void doKid();
    void drawItems();             // 00:d159: the sword and the potions                 // 01:f033 DoKid: the prince's turn of the game

    // The blocks around the character (Apple II: SUBS)
    struct Block {
        int kind = 0;     // 01:af21: its physical kind (0 space, 1 floor, 2 block, 3)
        int object = 0;   // its object (7f:e170: 0x0e spikes...)
        int modifier = 0; // its modifier (7f:e9e0)
    };
    int rdLink(int room, int direction);          // 01:b0cd-b0d9: the room left, right, up, down
    Block rdBlock(int scrn, int x, int y);        // 01:aef5 rdblock (neighbour rooms too)
    Block getUnderFt();                           // 01:b321
    Block getInFront();                           // 01:b32d
    Block getBehind();                            // 01:b35e
    bool cmpSpace(const Block& b);                // 01:ae78: true for no floor
    bool cmpWall(const Block& b);                 // 01:aee1: true for a wall
    void getFrameInfo();                          // 01:b194: the frame's entry to $04bc-$04c0
    int edgeX();                                  // 01:b449
    int blockOfX(int x);                          // 01:b458 (and $0594: x in the block)
    void rereadBlocks();                          // 01:a970
    int getDist();                                // 01:b433: pixels to the block's edge
    void gravity();                               // 01:dec3
    void addFall();                               // 01:deed
    void clrAll();                                // 01:a0c4
    void checkFloor();                            // 01:a976 CHECKFLOOR
    void falling();                               // 01:a9b4
    void hitFlr();                                // 01:a9d6
    void onGround();                              // 01:ab6a
    void startFall();                             // 01:abf2
    void insideBlock();                           // 01:acf1 InsideBlock
    void fallOn();                                // 01:aaab: grabbing a ledge while falling
    Block getAbove();                             // 01:b376
    Block getAboveInFront();                      // 01:b386
    Block getAboveBehind();                       // 01:b3a2
    int blockOfXRaw(int x);                       // 01:b45b: a column (and $0594) for x
    int getDistFrom(int x);                       // 01:b436: getdist from this edge
    bool checkLedge(const Block& blockid, const Block& ledge);   // 01:b643
    int drawingOf(int set, int image);            // 01:beff: the drawing of an image
    void setupChar();                             // 01:b0f1 setupchar
    void getEdges();                              // 01:b4c7 getedges: $04ef-$04fa
    struct Barrier {
        int distance = 0;  // pixels to it
        int what = 0;      // 0: an edge, 1: a barrier, 2: nothing near
    };
    Barrier barrierDist();                        // 01:9b92 getbarrdist
    int barrierKind(const Block& b);              // 01:aea3
    int barrierDistance(const Block& b);          // 01:9c1e: 0xff, none in the way
    int cutCheck();                               // 01:8122 cutcheck: the prince to the next room
    void setNeighbours();                         // 01:b47e: the rooms around the one shown
    Block rdBlock1();                             // 01:aefe: the block at $04cf, $04cd, $04ce again

    // Collisions with walls and gates (playCollisions.cpp, Apple II: COLL)
    void checkBarr();                             // 01:96e2 CHECKBARR
    void shiftCData();                            // 01:97ae: last turn's rows kept
    void getCData(uint32_t cd, uint32_t scrn, int row);   // 01:9810
    int getLeftBar(int scrn, int x, int y, bool& found);  // 01:99fa
    int getRightBar(int scrn, int x, int y, bool& found); // 01:9a10
    void collisions();                            // 01:9875 COLLISIONS
    bool checkColl1(int column);
    bool barrierAt(const Block& b);          // 01:9a49                  // 01:9a29
    int roomShiftX(int x);                        // 01:9aca: x seen from the room shown
    void collide(int distance, int direction);    // 01:98f9
    void bumpSound();                             // 01:996d
    bool gateOpen(const Block& b);                // 01:9b87: high enough to pass under
    void checkGate();                             // 01:9aef CHECKGATE

    // Controls (playControl.cpp)
    void readPad();                               // 01:bb3a: the pad to directions and actions
    void joystick();                              // 01:ba47: the Apple II joystick and button
    void demoControl();                           // 01:e3e3: the demo's moves
    void updatePresses();                         // 01:e890: the fresh presses (clrF...)
    void faceJstk();                              // 01:e908: forward made the way he faces
    void playerCtrl();                            // 01:a07f PLAYERCTRL
    void genCtrl();                               // 01:a101 GENCTRL
    void standing();                              // 01:a2ff
    void standUp();                               // 01:a3be: up, standing
    void standDown();                             // 01:a3fd: down, standing
    void doCrouch();                              // 01:a796
    void doTurn();                                // 01:a74e
    void doStandjump();                           // 01:a77f
    void doStartrun();                            // 01:a71f
    void doStepfwd();                             // 01:a8e0
    void doJumpup();                              // 01:a7c7
    void doJumpedge();                            // 01:a829
    void doJumphigh();                            // 01:a90d
    void running();                               // 01:a4d3
    void doRunjump();                             // 01:a860
    void hanging();                               // 01:a518
    void climbUp();                               // 01:a558
    void letGo();                                 // 01:a593
    void crouching();                             // 01:a47c
    bool tryPickup();                             // 01:a5cc

    Console& console_;
    Sprites& sprites_;
    Menus& menus_;
    // The moving objects (Apple II: MOVER; playObjects.cpp)
    uint32_t placeIndex(int scrn, int place);
    bool windowOffset(int scrn, int& column, int& row);   // 01:bd70
    void setPlace(int scrn, int place, int what, int value);   // 01:bc60/bcc2/bd19: 0 kind, 1 object, 2 modifier
    int modifierAt(int scrn, int place);
    int objectAt(int scrn, int place);
    void sound(int id);                 // 01:c93a
    int random();                       // 01:be17
    void addTrans();                    // 01:dcfa addtrans
    void startObject(int scrn, int place, int state);
    void stopObject();                  // 01:dcdb
    bool objectSeen();
    void animTrans();                   // 01:d4e4 animtrans
    void animObject(int x);             // 01:d650
    void animFloor();                   // 01:d70f
    void animSpikes();                  // 01:d77c
    void anim20();                      // 01:d7c0
    bool kidInObjectRow();
    void animTeeth(int object);         // 01:d7e0
    void anim1e();                      // 01:d85f
    void animSlicer();                  // 01:d8b5
    void animButton();                  // 01:d918
    void animGate();                    // 01:d93a
    void gateDrop(int endSound);        // 01:d990
    void gateSound();                   // 01:e2c9
    void animExit();                    // 01:d9b5
    void animSword();                   // 01:da16
    void animPotion();                  // 01:da31
    void anim1b();                      // 01:da58
    void anim19();                      // 01:da9b
    void anim2a();                      // 01:dadf
    void pushButton(int scrn, int place, bool jam);   // 01:d3c3 / 01:d408
    void triggerObject(int scrn, int place);          // 01:d30a
    void closeStartGate();              // 01:eeb2
    void startRowObjects();             // 01:e1d7
    void startRoomObjects();            // 01:e22c
    void music(int id, int kind);       // 01:ea4d
    int columnX(int column);            // 01:b607
    int foundPlace();
    int spikeState(int modifier);       // 01:d42f
    void checkImpale();                 // 01:9f4e
    void impale();                      // 01:b69b
    void trap20();                      // 01:9f98
    void checkSlice();                  // 01:9d70
    void sliced(int modifier);          // 01:9dc1
    void crushed(int modifier);         // 01:9e00
    void caught19();                    // 01:9e4d
    void heldBy19();                    // 01:f0da

    // The opponent (playGuards.cpp)
    void copyChar(uint32_t to, uint32_t from);
    void loadKidWithOp();               // 01:b5ad
    void saveKidWithOp();               // 01:b5bf
    void loadShad();                    // 01:b57d
    void saveShad();                    // 01:b589
    void loadShadWithOp();              // 01:b5d1
    void saveShadWithOp();              // 01:b5e3
    void moveToRoom(int direction);     // 01:8472
    void placeGuards();                 // 01:e16c
    void noGuard();                     // 01:92d5
    void guardAfterCut(int direction);  // 01:813f
    void storeGuard();                  // 01:9334
    void guardId(int kind);             // 01:8a23
    void guardSequence(uint32_t scrn);  // 01:8a72
    int guardState();                   // 01:89f8
    void setupGuard();                  // 01:877a
    void guardPalette();                // 00:f47e
    void doShad();                      // 01:f12d DoShad
    void drawShad();                    // 01:f5a5
    bool kidDrawnInFront();             // 01:f4d9
    void drawChar(bool sword = true);   // 01:b0f1 and 01:bfac (then 01:c0b8 / c26d, the sword)
    void drawCharBody(bool sword);      // 01:bfac, after setupchar
    // The princess's scenes (playScenes.cpp)
    struct SceneStep {
        std::function<void()> action;   // done at once, or else:
        int turns = 0;                  // turns waited
        bool move = false;              // the characters moving in them (02:cd5e) or still (02:cd55)
        bool whileSong = false;         // turns while the song plays (02:cb71)
    };
    static constexpr int kSceneOver = -2;
    void sceneProgram(int scene);       // table 02:c92d
    void placeSceneChar(int id, int x, int y, int face, int seq);   // 02:ca29 and the like
    void sceneTick();                   // 02:cd61, a frame
    void sceneTurnStep(bool move);      // 02:cd67, a turn
    void sceneDraw();                   // 02:ce06
    void gameOverBox();                 // 02:cb82
    int sceneRandom();                  // 02:c90b
    int scene_ = -1;                    // $0a84 while a scene runs
    int sceneNext_ = 0;
    int sceneWait_ = 0;
    bool sceneEnding_ = false;
    bool endingDue_ = false;   // scene 7 over: 03:aba8 next
    uint16_t sceneKeys_ = 0;            // the buttons pressed since the last turn ($0280-$0281)
    std::deque<SceneStep> sceneSteps_;
    void startEffects();                // 02:c3c3
    void moveEffects();                 // 02:c4a8
    void moveEffectX(uint32_t i);
    void dropEffectOffScreen(uint32_t i);
    void drawEffects();                 // 02:c5bb
    void rocksTurn();                   // 02:bed6
    void drawRocks();                   // 02:be27
    void flashTurn();                   // 01:cbd0, 01:cbea
    void endFlash();                    // the flash's frame over: the screen as it was
    void testCode();                    // 02:e4c7: the buttons that turn the test mode on
    void skeletonWake();                // 01:cda6
    void waveRoom();                    // 02:ad21: level 19's room 7
    void waveStart();                   // 02:ad70
    void waveSteps();                   // 02:adc8
    void waveGuard();                   // 02:ae36
    void waveFall();                    // 02:aec4
    void drawWaveRoom();                // 02:af17
    void doThird();                     // 01:f17f: level 13's third character
    void drawThird();                   // 01:f5e6
    void drawHit();                     // 01:c3c5 / 01:c3f8: the star of a wound on the last one drawn
    void drawSword(int bodyX, int bodyY);   // 01:c0b8 and 01:c26d

    // Sword fights (playFight.cpp)
    void guardNone();                   // 01:925f
    void guardForward();                // 01:927a
    void guardBack();                   // 01:9283
    void guardUp();                     // 01:928e
    void guardDown();                   // 01:9297
    void guardButton();                 // 01:92b7
    int guardChance();                  // 01:92c6
    int skillIndex();
    bool guardRolls(uint32_t table);
    int oppDist();                      // 01:b3be getopdist
    void shadCtrl();                    // 01:a0d5 ShadCtrl
    void guardDies();                   // 01:e194
    void guardProg();                   // 01:8b57 GuardProg (playSpecials.cpp)
    // playSpecials.cpp: the special characters and the levels' scenes
    void freezeKid(bool frozen);        // 01:d204 / 01:d20a
    void addMaxStrength();              // 01:b79b
    void placeCharacter(int lo, int hi);// 01:8104 (01:80e2)
    void kidToSequence(int sequence);   // 01:8b16 / 01:8aff
    void roomGuard();                   // 01:863b
    void skeletonStart();               // 01:8ad0
    void guardStill();                  // 01:8b2d
    void replayMoves(int lo, int hi);   // 01:94e1
    void guardShadow();                 // 01:8bed (ID 1)
    void skeletonSound();               // 01:8e1e
    int skeletonTarget();               // 01:8ddb
    void guardSkeleton();               // 01:8d16 (ID 7)
    void guardDropping();               // 01:8fbf (ID 9)
    void guardScene();                  // 01:8e39 (IDs 6, 8)
    void shakeRoomFloors();             // 01:e3ac
    void guard18();                     // 01:8bb1 (ID 0x18)
    void fellOff();                     // 01:859b: the opponent fallen off the room's bottom
    void leaveLevel();                  // 01:9efa
    void checkpoint();                  // 01:83bd
    bool fallAllowed();                 // 01:8349
    bool leftExitEvents();              // 01:8286's
    void rightExitEvents();             // 01:829b's
    bool levelStartSpecial();           // 01:df0b
    void sceneTurn();                   // 01:f8cc: the merge's countdown, level 13's scene clock
    void loudFrames();                  // 01:f907: the sound of frame 0xa7
    void mirrorChar();                  // 01:d114: the character turned round in the mirror before him
    void mirrorJump();                  // 01:d147: through level 5's mirror, his shadow out of it
    void drawReflection();              // 01:d0db: the prince's reflection, at a mirror
    void listBackPlaces();              // 02:b6b6: the moving background pieces of the room (and the one above)
    void animateBack();                 // 02:b773: those pieces a step on, on the back map
    void jaffarComes();                 // 01:d190
    // playTimer.cpp: the time and the banners
    void timeLeft();                    // 01:e93b
    void timeTurn();                    // 01:e9be
    void timeBanner();                  // 01:e30c
    void countPlayTime();               // 01:f968
    void drawBox(const std::string& text, int line);   // 01:cb36
    std::string romText(uint32_t address) const;       // 01:cba0: a text of the ROM, to its 0
    // Ours: a sign's text in the translation (`key`, '%' the number), in
    // the font's codes; empty if there is none
    std::string translatedSign(const char* key, const std::string& number = {});
    // The translation's sign, or the ROM's text
    std::string signOr(const char* key, const std::string& rom)
    {
        const std::string translated = translatedSign(key);
        return translated.empty() ? rom : translated;
    }
    void bannerTime();                  // 01:c949
    void bannerLevel();                 // 01:ca3b
    void bannerTurn();                  // 01:f61a
    void sendBanner();                  // 01:c5f5
    void guardMind();                   // 01:8ff8
    void guardFight();                  // 01:904a
    Block getInFront2();                // 01:b345
    void guardFollow();                 // 01:9109
    bool floorsAround();                // 01:9177
    void guardInRange();                // 01:91b3
    void guardBlock();                  // 01:920a
    void guardStrike();                 // 01:9232
    void deadCtrl();                    // 01:a106
    void dropSword();                   // 01:adb0
    void fightCtrl();                   // 01:a1de FightCtrl
    void fightStrike();                 // 01:a6ae
    void fightBlock();                  // 01:a64c
    void fightRetreat();                // 01:a6e2
    void fightAdvance();                // 01:a6fc
    void doEngarde();                   // 01:a7a2
    void guardCtrl();                   // 01:a2de
    void firstGuard();                  // 01:cc10 firstguard
    Block kidRowBlock(int x);           // 01:ce00
    void enemyAlert();                  // 01:cc61 EnemyAlert
    bool shadowMayFight();              // 01:cd7c
    void unholy();                      // 01:cfad
    void checkStrikes();                // 01:93b4
    void checkStrike();                 // 01:93d4
    void takeHits();                    // 01:94a5
    void hit();                         // 01:ce0d
    void hitSound();                    // 01:ced1
    void enemyColl();                   // 01:9c7c enemycoll
    int barrierOverlap(const Block& b, bool left);   // 01:9d27 / 01:9d20
    void checkSlice2();                 // 01:9e89 checkslice2
    void shakeLoose();                  // 01:f7fd
    void shortSongTurn();               // 01:f6f4
    void levelSong();                   // 02:9429
    void fightSong();                   // 02:9361
    void checkPress();                  // 01:ad4c checkpress
    void shakeFloor(int value = 1);     // 01:dd26 (01:dd28 with another modifier)
    void checkSpikes();                 // 01:b6ec checkspikes
    void addMob();                      // 01:d48c
    void loadMob(int x);                // 01:d4bf
    void saveMob(int x);                // 01:d49a
    void animMobs();                    // 01:d538
    void drawMobs();                    // 01:bde8 / 00:bddc: the places the falling floors touch drawn again
    void mobFall();                     // 01:d58b
    void mobNextRow();                  // 01:dbc6
    void mobKnocksFloor();              // 01:d628
    void shakeRow(int scrn, int row, int column);   // 01:db2a
    void mobLands();                    // 01:dbf0
    void mobHitsKid();                  // 01:dc36
    int decStrength(int n);             // 01:cf74 DecStr

    bool roomChanged_ = false;          // a place of the window changed: the room drawn again
    bool newRoom_ = false;              // and it is another room (01:f699: black, edges waited for)
    bool randomCarry_ = false;

    // The prince's life (playLife.cpp)
    void ctrlPlayer();                  // 01:f33b ctrlplayer
    void pickItUp(int object);          // 01:a605 PickItUp
    void itemEffect();                  // 01:cfdd
    void otherEffect(int value);        // 01:d0ad
    void updateStrength();              // 01:f865
    void weightlessTime();              // 01:f8af
    void drawLifeBar();                 // 00:d0cc
    void torchSettings();               // 01:c4f4
    void drawTorches();                 // 01:c330
    bool newGame_ = true;               // the first level of a game: its start

    int loadWait_ = 0;            // frames left of the level's unpacking (the screen dark)
    int frame_ = 0;               // frames since the level's start
    int bodyLeft_ = 0, bodyTop_ = 0, bodySize_ = 0;   // $0812, $0814, $0816-$0818: the last character drawn
    int nextTurn_ = 0;
    bool over_ = false;
    bool flashing_ = false;       // this frame shows the flash
    bool paused_ = false;         // 01:beb5: Start pressed
    uint8_t menuKeys_ = 0;        // the high buttons pressed since the last turn ($0281)
};

} // namespace pop1snes
