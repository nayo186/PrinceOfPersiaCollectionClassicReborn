#pragma once

// A level of Prince of Persia 2 being played, as PRINCE.EXE plays it: the
// prince, how the keys move him (his sequences, SEQUENCE.DAT), falling,
// landing, walls and leaving a room, and what is drawn each frame.
//
// The game's code comes from that of the first game (the same functions,
// frames, sequences and sounds, with more); the functions keep the names
// SDLPoP gives the first game's (only as names: the code comes from the
// second's PRINCE.EXE, whose addresses are given) and the variables say
// where the original keeps them (DS:xxxx). Positions are words: a tile is 32
// wide and a row 63 high.

#include <array>
#include <map>
#include <memory>
#include <cstdint>
#include <string>
#include <vector>

#include "core/pop2dos/datFile.h"
#include "core/pop2dos/digitalSound.h"
#include "core/pop2dos/fmMusic.h"
#include "core/pop2dos/font.h"
#include "core/pop2dos/gameFiles.h"
#include "core/pop2dos/levelView.h"
#include "core/pop2dos/programData.h"

namespace pop2dos {

// The keys that move the prince, held down now (the original reads the
// keyboard's state: arrows or keypad, and Shift).
struct HeldControls {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool shift = false;
    bool sword = false;   // Ctrl: the sword (DS:5cd6 = -2)
};

// Someone of the game: the 64 bytes the original keeps for each (Char at
// DS:5ab6, the opponent at 5af6, the prince at 5b36, the others of the room
// at 5b76 + 64 each). Offsets in the comments.
struct Character {
    int8_t slot = 0;           // +00 its place (10: the prince; 0-4 the room's)
    int8_t direction = 0;      // +01 0 looking right, -1 left (0x56: nobody)
    int16_t x = 0;             // +02 0x92 is the left side of column 0
    int16_t y = 0;             // +04 the feet: row * 63 + 56 on its floor
    int8_t charid = 0;         // +06 0 the prince, 1 his shadow, 2 a guard...
    uint16_t frame = 0;        // +07
    int8_t currCol = 0;        // +09
    int8_t currRow = 0;        // +0a
    int8_t action = 0;         // +0b 0 stand, 1 run/jump, 2 hang and climb, 3 in the air, 4 falling, 5 bumped, 6 hang straight, 7 turn
    int8_t fallX = 0;          // +0c
    int8_t fallY = 0;          // +0d
    uint8_t room = 0;          // +0e
    int8_t repeat = 0;         // +0f
    int8_t sword = 0;          // +10 1: drawn
    int8_t alive = 0;          // +11 < 0 alive; from 0 counts the frames since he died
    int8_t hitPoints = 0;      // +12
    int8_t maxHitPoints = 0;   // +13
    int8_t deltaHitPoints = 0; // +14 taken this frame (negative)
    uint16_t seqPos = 0;       // +15 the next word of the sequence
    uint16_t seqId = 0;        // +17 the sequence (SEQS resource)
    uint16_t seqStarted = 0;   // +19 the sequence last started (37bce)
    int16_t rect[4] = {};      // +1b where it was drawn: top, left, bottom, right
    int8_t kind23 = 0;         // +23 3 for the prince (1e78:02b8)
    int16_t special = 0;       // +24 a state some sequences set (the order -21)
    int16_t frameBefore = 0;   // +2a
    int16_t rectBefore[4] = {};// +2c the rectangle of the frame before
    int16_t picturePalette = 0;// +34 (610b)
    int8_t byte38 = 0;         // +38 from its record (+0d)
    int8_t opponent = -1;      // +39 the slot of its opponent (-1: none)
};

class Play {
public:
    using Palette = LevelView::Palette;

    // Its songs stop (the FM chip must not play a song gone)
    ~Play();

    // Opens the copy's level `number` and starts it as 1e78:0006 and
    // 1e78:0070 do: 75 minutes, 3 hit points, the prince where the level
    // puts him (1e78:01a4). False, with a reason, if it cannot.
    bool start(const GameFiles& files, const DatFile& prince, const ProgramData& program, int number,
               std::string& error);
    // For the tests: the next start() puts the prince in this room and tile
    // (0-29) instead of the level's start
    void setStartOverride(int room, int tile)
    {
        startRoom_ = room;
        startTile_ = tile;
    }

    // One frame of the game (1e78:0504's loop: 1e78:05e0, then the drawing
    // 1e78:0a30) with these keys held down
    void playFrame(const HeldControls& held);
    // The ticks (1/60 s) this frame lasts: 5, or 6 with the sword drawn
    // (1e78:0ba6)
    int ticksPerFrame() const { return kid_.sword == 1 ? 6 : 5; }
    // The demonstration (1db8:0316), set before start(): the level played
    // by the keys recorded in `recording` (PRINCE.DAT, kind 0, 25-27: its
    // level, how many frames, then for each frame the keys of those whose
    // keys change), the player's ignored
    void setDemo(std::vector<uint8_t> recording) { demo_ = std::move(recording); }
    // The level a recording plays (0 if it is not one)
    static int demoLevel(const std::vector<uint8_t>& recording) { return recording.size() > 5 ? recording[0] : 0; }
    // In a demonstration: its frames are over (1db8:000c)
    bool demoOver() const;
    // A demonstration is played
    bool inDemo() const { return !demo_.empty(); }
    // The level is over: the number of the one a sequence asked for
    // (DS:5cec), 0 while this one goes on. The frames stop until
    // beginNextLevel(), so that the scene between them can be shown first
    // (1e78:0070 -> 1289:000e)
    int nextLevel() const { return levelOver_ ? nextLevel_ : 0; }
    // The level just finished
    int number() const { return number_; }
    // After nextLevel(): that level begins. False, with a reason, if it
    // cannot (the same one goes on)
    bool beginNextLevel(std::string& error);
    // For the developers: the level over at its next frame, as if its exit
    // were taken (its scene, then the next)
    void finishLevel() { nextLevel_ = int16_t(number_ + 1); }

    // The game's sounds: the digital ones (DIGISND.DAT), the songs (MIDISND.DAT)
    // and the FM chip that plays them (null: the system's MIDI synthesizer);
    // any may be null. They must outlive the game
    void setSounds(const DatFile* digital, const DatFile* songs, FmMusic* fm);
    // Every sound stops
    void stopSounds();

    // The picture of the last frame and its colours
    const Canvas& screen() const { return view_.screen(); }
    const Palette& palette() const { return view_.palette(); }
    // The space bar: the time left in the bar (1000:0528, DS:5cd0)
    void showTime() { if (minuteTicks_ >= 0) showTime_ = true; }
    // A line about the frame for the game log (empty if nothing changed)
    std::string logLine();

private:
    // What is known of the walls of a row near Char (OVL1 03a1cc): for each
    // column, whether his sides are inside its wall, and its room (-1: not
    // looked at)
    struct RowCollision {
        std::array<uint8_t, 10> flags{};
        std::array<int8_t, 10> room{};
    };

    // ---- play.cpp: the level, the frame, the rooms ----
    bool openLevel(int number, std::string& error);  // 1e78:0070
    void startLevel();                      // 1e78:01a4
    void initKid();                         // 1e78:02b8
    void playKidFrame(const HeldControls& held);   // 1e78:0692
    void playKid(const HeldControls& held); // 12dc:10e8
    void controlKid(const HeldControls& held);     // 12dc:11f8
    void readUserControl(const HeldControls& held);// 1000:10a0, 12dc:13b8
    void userControl();                     // 12dc:12ca
    void flipControlX();                    // 12dc:1336
    // ---- playDemo.cpp: the demonstration's keys ----
    void demoKeys();                        // 1db8:0064 (Char's)
    void demoApply(uint16_t keys);          // 1db8:01bc
    int releaseArrows();                    // 12dc:1376
    void applyHitPoints();                  // 1000:1008 (the prince's)
    bool isDeadFrame(int frame) const;      // 12dc:1ac2
    void areaSong();                        // 1dee:001c
    void areaFrame();                       // 1e78:11e2: the area's own step (the rooftops': 2bda:0232)
    void exitRoom();                        // OVL1 03623a
    int leaveRoom();                        // OVL1 03668e
    void goToRoom(int side);                // OVL1 036604
    void enterRoom(int room);               // 1000:0e72, 1790:0026
    void loadFrameToObj();                  // 1170:09b6
    void setCharCollision();                // OVL1 03a8ae
    void clipCharTop(Rect& rect);           // 12dc:15ae
    void drawFrame();                       // 1e78:0a30
    void drawPeople(Canvas& canvas);        // 1790:0ee0
    void drawChar(Canvas& canvas);          // 1790:0ee0 (Char)

    // ---- playGuards.cpp: the others in the rooms ----
    static constexpr int kGuardEntry = 0x17;
    int guardCount(int room);               // DS:43ab + room * 0x74
    int guardEntry(int slot, int room);     // OVL1 035a5c
    void removeGuardEntry(int slot, int room);   // OVL1 035966
    void addGuardEntry(std::array<uint8_t, kGuardEntry>& entry, int room);   // OVL1 035a14
    void takeNeighbourGuards();             // OVL1 03558a
    void loadRoomGuards();                  // OVL1 035214
    bool saveGuard();                       // OVL1 03567c
    void saveRoomGuards(int side);          // OVL1 036302
    int guardDestination();                 // OVL1 0364ea
    bool guardFollows(int side);            // OVL1 036452, 0364a4
    void moveGuardWithKid(int side);        // OVL1 035850
    static int rowTilepos(int row);         // 12dc:07d4
    void spawnGuards(int room);             // OVL1 035bfa
    int pendingSpawn(int row, int room);    // OVL1 035e16
    bool spawnAllowed(int room, int spawn); // OVL1 035ea8
    void spawnGuard(int room, int spawn);   // OVL1 035c50
    bool someoneFightsKid();                // OVL1 039994
    void victorySong();                     // 1dee:0068
    // The caverns' overlay (3e49, OVL10): skeletons, flames, dead guards
    bool specialRoom(int room) const;       // 03f688: level 4's far-seeing rooms
    void setSpecialTimer(int slot, int value);   // 03f6ee
    void resetRiseCount(int slot);          // 03f6b0
    bool flameInRoom();                     // DS:5b7c == 10
    void startSpecial(int at);              // 03f7b8: a skeleton from its record
    int deadPose(int levelKind) const;      // 03e512
    void deadGuardPose();                   // 03e4e2
    bool specialSeesKid(int range, int slot);   // 03f2da
    bool skeletonRises(int slot);           // 03f89e
    void wakeSpecials();                    // 03f3f0
    void faceKid();                         // 03f968
    void skeletonCollapse();                // 03f5f6
    bool specialMind();                     // 03f55c: true if it did its part
    // The ruins' overlay (3e49, OVL9): the heads
    int startHead(int at);                  // 03e8aa: its first sequence
    void playGuards();                      // 1e78:07ec
    void guardAlive();                      // 12dc:1258
    void clearControls();                   // OVL1 036aae
    void drawGuards(Canvas& canvas);
    int guardColours(int colour);           // OVL1 03605c
    void putGuardColours();                 // OVL1 036100

    // ---- playSound.cpp: the sounds ----
    struct Sound {
        std::unique_ptr<DigitalSound> digital;
        std::unique_ptr<util::MidiSong> song;
        bool loops = false;                 // its kind's bit 7: it plays again from the start
    };
    int soundRank(int n) const;             // DS:0d5c + n * 3 + 1
    void sound(int n);                      // 1dee:01c6
    void song(int n);                       // 1dee:01a8
    void deathSong();                       // 1dee:0002
    bool soundPlaying(int n) const;         // 2129:8426
    bool linePlaying(int n, int end) const; // a line's sound still going (a song: the player says)
    bool mayReplace(int playing, int wanted) const;   // 1dee:0582
    void playSounds();                      // 1dee:04d0
    void stopSound(int n);                  // 2129:83d2
    int startSound(int n);             // 1dee:053c
    // The level's music (1dee:03cc), after the sounds of each frame: pieces
    // one after the other, each chosen at random among those of the place
    // the prince is in (the level's map DS:56d3, a section a tile; each
    // area's pieces of each section from DS:091e, how many from DS:092c),
    // or among those of the fight (the area's section DS:093a)
    void levelMusic();
    bool musicWanted();                     // 1dee:0700: none playing, or the fight begins or ends
    bool musicBlocked();                    // 1dee:0696: the prince dead, or another song first
    bool musicFight();                      // OVL1 039994: one of his room fights him
    int specialMusic(bool fight) const;     // 1dee:0606: the few places with their own piece (-1: none)
    void seqSound(int n);                   // 12dc:0716
    void swordClash();                      // 1dee:0164
    void fallenOut();                       // 12dc:0dc4
    void objectSound(int n);                // 1b52:2546
    void gateOverKid();                     // 1b52:0b5a

    // ---- playFight.cpp: sword fights ----
    void guardForward();                    // OVL10 03e492
    void guardBackward();                   // OVL10 03e49c
    void guardUp();                         // OVL10 03e4a8
    void guardShift(int value);             // OVL10 03e4d2
    int guardSkill() const;                 // its record's +4
    bool chance(int table);                 // rand(255) < table[skill]
    int oppDistance();                      // 12dc:1c78
    void fightDistances(int& close, int& far);   // OVL1 037376
    int findOpponent(int side);             // OVL1 035a98
    void guardsSeeKid();                    // 1e78:0ff0
    void guardMind();                       // 355a:1474, OVL1 036adc
    void guardInactive();                   // OVL10 03e872
    void guardAlert();                      // OVL10 03e8cc
    void guardJumpGap();                    // OVL10 03eaf8
    void guardActive();                     // OVL10 03ec04
    void guardInReach(int distance);        // OVL10 03e7f0
    void guardFight(int distance);          // OVL10 03f0d2
    void guardAdvance();                    // OVL10 03f13a
    void guardAdvance2();                   // OVL10 03eff0
    void guardBlock();                      // OVL10 03f1da
    void guardStrike();                     // OVL10 03f254
    void drawSword();                       // OVL1 039534
    int kidDrawSword();                     // OVL1 039594
    bool gateClosed();                      // OVL1 03a786
    void controlOthers();                   // 12dc:1c2e
    void controlWithSword();                // OVL1 0397ba
    void swordKeys();                       // OVL1 039a76
    void strike();                          // OVL1 039c72
    void parry();                           // OVL1 039cfe
    void advance();                         // OVL1 0394d6
    void retreat();                         // OVL1 03948c
    void sheatheSword();                    // OVL1 039b2a
    bool someoneSeesKid();                  // OVL1 039994
    void turnInFight();                     // OVL1 039b76, 039be0
    bool isStriking(int frame, int charid) const;   // OVL1 0374e2
    bool isHitFrame(int frame, int charid) const;   // OVL1 037578
    void checkStrike();                     // OVL1 037160
    void checkStrikes();                    // OVL1 0370f8
    void checkHits();                       // OVL1 036b72
    void takeHit();                         // OVL1 036c5a
    void dieBySword();                      // OVL1 036f24
    bool notSeen() const;                   // 12dc:1a64: Char is not drawn (nor the pieces in front over him)
    bool fallsBackDead();                   // 3e49:00fc (OVL10): a dying guard falls back
    bool roomKeepsComing(int room);         // OVL1 036004: more guards come in that room
    void hitSound();                        // OVL1 036e76
    void drawHitStar(Canvas& canvas);       // 1170:0a8e
    void drawSwordPicture(Canvas& canvas);  // 1170:0c3a

    // ---- playSequence.cpp: sequences, frames, positions ----
    void seqtblOffsetChar(int seq);         // OVL1 037bce
    void playSeq();                         // 12dc:03aa
    int seqWord();                          // 12dc:06d4
    void loadFrame();                       // 12dc:02ac
    void loadFramDetCol();                  // 12dc:0294
    void determineCol();                    // 12dc:029e
    int charDxForward(int delta) const;     // 12dc:0376
    void setCharY();                        // 12dc:07b0 (the floor of its row)
    static int rowLine(int row) { return row < 0 ? row * 10 + 9 : row * 10; }   // 12dc:07d4
    void fallAccel();                       // 12dc:08e4
    void fallSpeed();                       // 12dc:091c
    void clearFall();                       // 12dc:0952
    bool takeHp(int count);                 // 12dc:095c
    int dxWeight() const;                   // 12dc:0fb0
    int distanceToEdgeWeight();             // 12dc:0fc4
    int distanceToEdge(int x);              // 12dc:0fce
    int xToCol(int x);                      // 12dc:0ffc, 1010 (sets xInTile_)
    static int yToRow(int y);               // 12dc:1050
    int relativeCol();                      // 12dc:1078

    // ---- playTiles.cpp: the tiles around ----
    uint8_t findRoomOfTile();               // 12dc:000c
    uint8_t getTile(int room, int col, int row);   // 12dc:00fa
    uint8_t tileOutsideRooms(int row, int col) const;   // 12dc:0174
    static int getTilepos(int col, int row);        // 12dc:0220
    uint8_t getTileAtChar();                // 12dc:09e6
    uint8_t getTileInfrontofChar(int n);    // 12dc:0f6c
    uint8_t getTileBehindChar();            // 12dc:0f94
    uint8_t getTileAboveChar();             // 12dc:14e2
    uint8_t getTileBehindAboveChar();       // 12dc:14f6
    uint8_t getTileFrontAboveChar();        // 12dc:1514
    static bool tileIsOpen(uint8_t type);   // 1790:28d4
    static bool tileIsWallLike(uint8_t type);   // 1790:290a
    static bool tileIsLoose(uint8_t type);  // 1790:283c
    static bool tileIsFloor(uint8_t type);  // 1790:2810
    static bool isSolidFloor(uint8_t type); // 1790:2878
    int frontDir() const { return program_->signedByte(0xcf9 + kid0Dir()); }   // DS:0cf8/0cf9
    int behindDir() const { return program_->signedByte(0xcfb + kid0Dir()); }  // DS:0cfa/0cfb
    int kid0Dir() const { return char_.direction < 0 ? -1 : 0; }
    int columnLeft(int col) const { return program_->word(0x0d06 + col * 2); }  // DS:0d06
    int rowFloor(int row) const { return program_->word(0x0d40 + row * 2); }    // DS:0d40

    // ---- playControl.cpp: what the keys do (OVL1) ----
    void control();                         // 03804c
    void controlStanding();                 // 038644
    bool pickup();                          // 038c0c
    bool pickupItem();                      // 038c7e
    void takeItem(int kind);                // 12dc:1548
    void itemEffect();                      // 12dc:1954
    void flipScreen();                      // 1000:139c
    void controlCrouched();                 // 038400
    bool underGate();                       // 03a7de
    void controlTurning();                  // 03899a
    void controlStartrun();                 // 038e08
    void controlJumpup();                   // 038e26
    void standingJump();                    // 038e32
    void controlRunning();                  // 038ae6
    bool runJump(int seq);                  // 039366
    bool isStandable(int modifier, uint8_t type) const;   // 0375d0
    void upPressed();                       // 038802
    void downPressed();                     // 038850
    void crouch();                          // 0389ee
    void backPressed();                     // 038a1a
    void forwardPressed();                  // 038ab0
    int safeStep(int steps);                // 038b5c
    int edgeDistance();                     // 03aa54
    int wallDistance(int col, int room, uint8_t type);   // 03af4a
    bool canGrabTiles(int frontModifier, int aboveModifier, uint8_t front, uint8_t above) const; // 12dc:146e
    void jumpUp();                          // 038e44
    void jumpBackHang();                    // 038f08, 038f5a
    void jumpHang(bool back);               // 039300
    void jumpStraight();                    // 038f7a
    void controlHanging();                  // 03904a
    void climbUp();                         // 0390f0
    void hangRelease();                     // 039196
    bool sequenceGoesBack();                // 0392b6

    // ---- playMoves.cpp: falling, landing ----
    void checkAction();                     // 1b52:06f2
    void doFall();                          // OVL1 037c56
    void land();                            // OVL1 037db0
    void deadBodyPlace();                   // OVL1 037fa2
    void checkOnFloor();                    // 12dc:09f8
    void startFall();                       // 12dc:0aaa
    void checkGrab();                       // 12dc:0e28
    bool canGrab();                         // 12dc:0ecc
    bool hangsOnShip() const;               // 2bda:0ae2: Char hangs from the ship (level 1's harbour)
    uint8_t inWall();                       // 12dc:0f10

    // ---- playCollisions.cpp: walls (OVL1) ----
    int wallType(uint8_t type) const;       // 03a148
    int leftWallX(int row, int col, int room);  // 03a264
    int rightWallX(int row, int col, int room); // 03a2a0
    void getRowCollisionData(int row, RowCollision& out);   // 03a1cc
    void moveCollToPrev();                  // 03a0be
    void checkCollisions();                 // 039efc
    int roomX(int x, int room) const;       // 03a472
    void checkBumped();                     // 03a2dc, 03a312, 03a36a
    bool isObstacleAtCol(int col);          // 03a3c4, 03a406
    bool gateStops();                       // 03a786
    void bumped(int8_t side, int delta);    // 03a4b2
    void bumpedFall();                      // 03a578
    void bumpedFloor(int8_t side);          // 03a5aa

    // ---- playObjects.cpp: the things that move ----
    // A tile being animated (DS:6676, 4 bytes each; the one being moved at
    // DS:6672): its place, its room, its state (< 0: done), its kind
    struct Trob {
        int8_t tilepos = 0;
        uint8_t room = 0;
        int8_t state = 0;
        uint8_t type = 0;
    };
    // A floor falling (DS:293e, 13 bytes each; the one being moved at
    // DS:6662): where (x from the room's left, y its bottom), its room, its
    // speed (-1: done), its kind, its row and its picture's state
    struct Mob {
        int16_t x = 0, y = 0;
        uint8_t room = 0;
        int16_t speed = 0;
        int16_t unused = 0;
        uint8_t kind = 0;
        int8_t row = 0;
        int16_t image = 0;
    };
    int random(int n);                      // 2f2e:008c
    Trob* findTrob(int tilepos, int room);  // 1b52:2598
    void addTrob(uint8_t type, int8_t state, int tilepos, int room);   // 1b52:1414
    bool trobVisible() const;               // 1b52:2620
    void addRoomTrobs();                    // 1000:0b78
    void animateTiles();                    // 1b52:0006
    void animateTile(int index);            // 1b52:0096
    void animateGate();                     // 1b52:0910
    void gateStopped(int open);             // 1b52:0ae8
    int cavernGateHeld(int open);           // OVL4 03c8ae
    int linkTimer(int link) const;          // 1b52:152e
    void setLinkTimer(int link, int timer); // 1b52:1546
    void animateButton();                   // 1b52:16bc
    void pressButton(int link, uint8_t type);   // 1b52:15d4
    void holdButton();                      // 1b52:16a0
    void triggerLinks(uint8_t button, int link);    // 1b52:10e0
    int linkedTile(uint8_t button, int tile, int room, uint8_t type);   // 1b52:12cc
    int gateButton(uint8_t button, int tile, int room);    // 1b52:11a6
    int cavernGateButton(int tile, int room);   // OVL4 03bda0
    bool floorOnButton() const;             // 1b52:1f42
    void checkPress();                      // 1b52:0758
    void shakeLoose(int8_t state);          // 1b52:184e
    void knockLoose();                      // 1b52:18b0
    void knockFloors();                     // 1e78:0e50
    void knockRow(int row, int room);       // 1b52:191c
    void animateLoose();                    // 1b52:1744
    void removeLoose(int tile, int room);   // 1b52:17fc
    void animatePotion();                   // 1b52:088c
    void animateTorch(int index);           // 1b52:08d0
    // the broken window's glass flying apart (OVL2 2bda:058a)
    void animateWindow();
    void animateShip();                     // OVL2 2bda:08a2
    void animateLevelDoor();                // 1b52:0c66
    void shutStartDoor();                   // 1e78:034a
    bool levelDoorOpen() const;             // 1b52:0cfa
    void moveMobs();                        // 1b52:1a52
    void looseFall();                       // 1b52:1b7c
    void looseHitsLoose();                  // 1b52:1e86
    void mobNextRow();                      // 1b52:1f1a
    void looseLand(int col);                // 1b52:1c7e
    void mobHitsPeople();                   // 1b52:2342
    bool mobHitsChar();                     // 1b52:23e8
    void hurtByFloor();                     // OVL1 039dc0
    void drawMobs(Canvas& canvas);          // 1b52:1fba
    // Over someone drawn, the pieces in front of the tiles under `rect`
    // (1b52:0f5a with 1b52:0f16)
    void drawFrontOver(const Rect& rect);

    // playStatus.cpp: the bar at the bottom
    void countTime();                       // 1000:0d5a
    void showMessage(const std::string& text);  // 1790:204c
    void clearMessage();                    // 1790:2136
    bool messageFrame();                    // 1e78:0ab8 (true: the level starts again)
    void checkDeath();                      // 12dc:1144
    void drawStatus(Canvas& canvas);        // 1000:0f38, 1790:24ea
    void drawHitPoints(Canvas& canvas, int max, int count);  // 1790:24ea

    // ---- the level ----
    const ProgramData* program_ = nullptr;
    DatFile sequences_;                     // SEQUENCE.DAT
    LevelView view_;
    const GameFiles* files_ = nullptr;
    const DatFile* prince_ = nullptr;
    int number_ = 0;
    int startRoom_ = 0, startTile_ = -1;
    int overrideLevel_ = 0;                 // the level the tests' place is for
    bool levelBegins_ = false;              // for the log

    // ---- the people ----
    Character char_;                        // DS:5ab6
    Character kid_;                         // DS:5b36
    Character opp_;                         // DS:5af6 the opponent of Char
    std::array<Character, 5> slots_{};      // DS:5b76 the others of the room shown
    std::array<int8_t, 2> guardColours_{};  // DS:5d08 the colours in rows 2 and 3 (0: none)
    const DatFile* digitalSounds_ = nullptr;
    const DatFile* songSounds_ = nullptr;
    FmMusic* fm_ = nullptr;
    std::map<int, Sound> soundCache_;
    int pendingSound_ = -1;                 // DS:087e
    int playingSound_ = -1;                 // DS:0882
    int pendingSong_ = -1;                  // DS:0880
    int playingSong_ = -1;                  // DS:0884
    int soundEnd_ = 0;                      // the ticks they end at (digital ones)
    int songEnd_ = 0;
    int8_t musicSection_ = 0;               // DS:2b99 the music's section (-1: a song of its own)
    int musicSong_ = 0;                     // DS:2b9a what the music plays (a piece, or a song)
    int playingMusic_ = -1;                 // the piece started by the music (1dee:053c)
    int musicEnd_ = 0;
    int footsteps_ = 0;                     // DS:27d6
    std::string soundLog_;                  // the sounds started, for the log
    int8_t deathKind_ = 0;                  // DS:5cb8
    int16_t strikeTimer_ = 0;               // DS:68f0 after a parry: the harder parries
    int16_t advanceTimer_ = 0;              // DS:68ec no steps forward
    int16_t refractTimer_ = 0;              // DS:68ee no strikes
    bool bumpedInFight_ = false;            // DS:6146
    bool autoTurn_ = true;                  // DS:5cc4 with the sword, he turns round by himself to
                                            // the one behind (from the level's start; Shift and back switch it)
    std::vector<uint8_t> seq_;              // the sequence being played (its words)
    // The frame of Char (12dc:02ac: DS:5cc6-5ccc)
    int16_t frameImage_ = 0;
    int16_t frameSword_ = 0;
    int8_t frameDx_ = 0;
    int8_t frameDy_ = 0;
    uint8_t frameFlags_ = 0;
    int8_t xInTile_ = 0;                    // DS:6b70
    // Its picture and place (1170:09b6: DS:60fc-6102)
    int16_t objImage_ = 0;
    int objSet_ = 2;
    int8_t objDirection_ = 0;
    int16_t objX_ = 0, objY_ = 0;
    // Its sides (OVL1 03a8ae: DS:6112-611e)
    int16_t objHeight_ = 0;                 // 6112
    int16_t charWidth_ = 0;                 // 6114
    int16_t collLeft_ = 0, collRight_ = 0;  // 6116, 6118
    int16_t charLeft_ = 0, charRight_ = 0;  // 611a, 611c
    int16_t charTop_ = 0;                   // 611e
    int8_t leftCol_ = 0, rightCol_ = 0;     // 6135, 6136
    int8_t topRow_ = 0, bottomRow_ = 0;     // 6137, 6138

    // ---- walls (OVL1 039efc) ----
    RowCollision prevRow_, currRow_, belowRow_, aboveRow_;   // 2b52/6948, 2b5c/6952, 2b48/2b30, 2b3e/2b24
    int8_t collisionRow_ = 0, prevCollisionRow_ = 0;         // 2b2f, 2b2e
    int8_t colLeftChecked_ = 0, colRightChecked_ = 0;        // 2b3a, 2b3b
    int8_t bumpColLeftOfWall_ = -1, bumpColRightOfWall_ = -1;   // 2b3c, 2b3d
    int collisionX_ = 0;                    // 2b66
    int8_t edgeType_ = 0;                   // 13e8
    bool safeStepping_ = false;             // 0174

    // ---- the keys (DS:6122-6126: forward, backward, up, down, Shift;
    // 0 up, -1 held, 1 held and used) ----
    int8_t ctrlForward_ = 0, ctrlBackward_ = 0, ctrlUp_ = 0, ctrlDown_ = 0, ctrlShift_ = 0;
    int8_t savedForward_ = 0, savedBackward_ = 0, savedUp_ = 0, savedDown_ = 0, savedShift_ = 0;
    int8_t controlX_ = 0, controlY_ = 0, controlShift_ = 0;   // 5cd4-5cd6

    // ---- the tile looked at (DS:612e-6134) ----
    uint8_t currTile_ = 0;                  // 612e
    uint16_t currModifier_ = 0;             // 612f
    int8_t currTilepos_ = 0;                // 6131
    uint8_t tileRoom_ = 0;                  // 6132
    int8_t tileCol_ = 0;                    // 6133
    int8_t tileRow_ = 0;                    // 6134

    // ---- the rooms ----
    uint8_t drawnRoom_ = 0;                 // DS:5cde
    uint8_t nextRoom_ = 0;                  // DS:6b6d
    uint8_t roomL_ = 0, roomR_ = 0, roomA_ = 0, roomB_ = 0;   // DS:5cdf-5ce2
    uint8_t roomAL_ = 0, roomAR_ = 0, roomBL_ = 0, roomBR_ = 0; // DS:5ce3-5ce6

    // ---- the things that move ----
    std::vector<Trob> trobs_;               // DS:6670 (how many), 6676
    Trob trob_;                             // DS:6672
    uint16_t modifier_ = 0;                 // DS:5cf0
    uint8_t trobKind_ = 0;                  // DS:6b72
    std::vector<Mob> mobs_;                 // DS:6186 (how many), 293e
    Mob mob_;                               // DS:6662
    size_t mobIndex_ = 0;                   // DS:66c6
    uint32_t seed_ = 1;                     // DS:2b7a
    bool isLooseShaken_ = false;            // DS:6140

    // ---- the rest ----
    int16_t knock_ = 0;                     // DS:613e
    int16_t isScreaming_ = 0;               // DS:6142
    int16_t grabTimer_ = 0;                 // DS:6144
    int16_t featherFall_ = 0;               // DS:5d36
    int16_t upsideDown_ = 0;                // DS:5d38 the frames left with the screen upside down
    int16_t pickedItem_ = 0;                // DS:27c0 the potion taken (its kind), -1 the sword
    int8_t swordKind_ = 1;                  // DS:5cba his sword (-1 none; 2 the levels 7-8's)
    int16_t nextLevel_ = 0;                 // DS:5cec
    bool levelOver_ = false;                // waiting for beginNextLevel()
    std::vector<uint8_t> demo_;             // DS:2ad6 the recording (empty: none)
    int demoFrame_ = 0;                     // DS:5d04 the frames since the level began
    int demoAt_ = 0;                        // DS:2ac6 the frame's keys in it
    int demoIndex_ = 0;                     // DS:2ac8 those of the frame used
    std::array<uint16_t, 6> demoHeld_{};    // DS:2aca the keys held by each (5: the prince)
    int16_t remainingMinutes_ = 75;         // DS:5cd2
    int16_t minuteTicks_ = 0x2cf;           // DS:5cea the frames left of this minute
    bool showTime_ = false;                 // DS:5cd0 the time left is to be shown
    std::string message_;                   // in the bar
    int messageTimer_ = 0;                  // DS:5cda its frames left (it shows while not 0)
    int messageKind_ = 0;                   // DS:5cdc 0x18 a message, 600 "press button"
    bool messageShown_ = false;             // drawn now (the blinking)
    Font statusFont_;                       // FONT 100
    int8_t hitPoints_ = 3;                  // DS:6b71
    int frameCount_ = 0;
    int soundTicks_ = 0;                    // the ticks played (60 a second), for the sounds' ends
    bool pressedBefore_ = false;
    std::string lastLog_;
};

} // namespace pop2dos
