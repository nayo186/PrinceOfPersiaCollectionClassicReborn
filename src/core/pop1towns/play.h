#pragma once

// Playing a level of the FM Towns game as MAIN.COM plays it: a pass of its
// loop (1000:074c) at a time, on its memory (core/pop1towns/playRam) at the
// addresses where the original keeps each thing, so that a pass can be
// checked byte for byte against the machine's memory recorded in an
// emulator. The logic is the Apple II original's (its names are used where
// the routine is the same: the sequences' instructions, the objects). Each
// private function says the address of the routine it is. For now the demo
// (1000:0608 with the recorded keys). See docs/POP1_FMTOWNS.md, "El juego".

#include <cstdint>
#include <functional>
#include <vector>

#include "core/pop1towns/playRam.h"

namespace pop1towns {

class Play {
public:
    explicit Play(PlayRam& ram) : ram_(ram) {}

    // How a pass ends: on; the game over (or the demo's end); the level to
    // start again (after a death, a button); the level's exit; no time left
    enum class Step { Going, Over, Restart, LevelDone, TimeOut, Menu };
    // The loop before the drawing (1000:074c to 1000:0791): the timers, the
    // game's turn; Over when the game is over, Restart after a death
    Step beforeDraw();
    // After the drawing (1000:0794 to 1000:07af): the sounds, the level's
    // end, the demo's (over when a key is pressed or its keys end); Menu
    // when the game's menu is asked for (then afterMenu())
    Step afterDraw();
    // 1000:9b0e to 1000:07af: after the game's menu: its timers anew, the
    // game quit or its time over
    Step afterMenu();
    // 1000:8c7e: the variables the program's start sets (`colours`:
    // PALET.DAT, the colours 1 to 7)
    void boot(const std::vector<uint8_t>& colours);
    // 1000:0608 to 1000:0677: a game's variables (the demo's if 0xcd1c is
    // not 0: level 0 and its recorded keys; else level 1, before the
    // title's menu)
    void newGame();
    // 1000:069e to 1000:06e1: then the game's start, before its level's
    // files (level.cpp's loadLevel; the keys in PlayRam::keys)
    void startGame();
    // 1000:06e4 to 1000:074c: the level started, after its files
    void startLevel();
    // 1000:0bb9: the level started again after a death, with the time
    // left; true if its tiles and map are to be read again first (level
    // 14's), then restartGoesOn()
    bool restartLevel();
    void restartGoesOn();
    // 1000:07fe, 1000:0c0c: the level's exit taken: the keys' record over,
    // the time it ended with (then SUBPROG.COM's best time)
    void levelEnded();
    // 1000:07e7: in a replay, the next level's keys (levels 13 and 14:
    // already read; the others' read by SUBPROG.COM's function 5)
    void replayGoesOn();
    // 1000:0c29: the next level; the number of the level that comes (15:
    // the end). Then the scene between levels, and nextLevelGoesOn() before
    // its files
    int nextLevel();
    void nextLevelGoesOn();
    // The pad and the keyboard read at a vertical blank (1000:8a86): the
    // pad's 6 bits (up, down, left, right, A, B) and the keys' (the same
    // directions, 0x10 Space)
    void input(uint8_t pad, uint8_t keys);
    // Whether the room is drawn twice this pass (1000:5632: into a new room,
    // the screen off for the first and flip() after it); then
    // betweenDraws() between the two and afterDraws() after them
    bool drawsTwice();
    void betweenDraws();
    void afterDraws();
    // After the drawing, the blanks this pass lasts counted (1000:6e2b)
    void startWait();
    // A vertical blank (the timers' interrupt)
    void blank();
    // The pass's blanks over: the page drawn shown (then afterDraw())
    bool waitOver();
    // Not the original's: how far the wait is (0 just shown, 1 the next
    // page's turn), `fraction` of a blank after the last one counted
    double waitProgress(double fraction) const
    {
        return waitBlanks_ == 0 ? 0.0 : (w(0xcdaa) + fraction) / double(waitBlanks_);
    }
    // The page drawn shown at once (1000:6ebf)
    void flip();
    // The palette set by the last start or flip (its address), once, or 0
    uint16_t takePalette();
    // The palette (8 colours in MAIN.COM's memory) the frame of this pass
    // is shown with (a hit, a flask), or 0
    uint16_t flashPalette() const { return flashPalette_; }
    // The palette put back a blank after the frame is shown (1000:1074),
    // or 0
    uint16_t backPalette() const { return backPalette_; }

    // An effect asked (1000:8a42: INT 50h function 5)
    std::function<void(int)> onSound;
    // A song (1000:8722): a track of the CD (cd true; repeat to loop it), or
    // a tune of the sound chips
    std::function<void(int track, bool cd, bool repeat)> onSong;
    // The CD's music stopped (1000:87c9)
    std::function<void()> onCdStop;
    // Whether the CD still plays (1000:8706)
    std::function<bool()> cdPlaying;
    // Whether a key was pressed (1000:a123), which ends the demo
    std::function<bool()> anyKey;

private:
    // Memory
    uint8_t b(uint16_t at) const { return ram_.b(at); }
    int8_t sb(uint16_t at) const { return ram_.sb(at); }
    uint16_t w(uint16_t at) const { return ram_.w(at); }
    int16_t sw(uint16_t at) const { return ram_.sw(at); }
    void setB(uint16_t at, uint8_t v) { ram_.setB(at, v); }
    void setW(uint16_t at, uint16_t v) { ram_.setW(at, v); }
    uint8_t& mapByte(size_t at) { return ram_.map[at]; }
    static int rowBottom(int row) { return ((row << 6) & 0xffc0) - 4; }  // 1000:498d
    bool dead(uint16_t si) const { return b(uint16_t(si + 0x25)) == 0; }

    // In playTurn, playControl, playMoves, playGuards, playFight and
    // playObjects (each with its address there)
    void gameTurn();
    void timers();
    void showTime();
    bool kidDeath();
    bool messages();
    void flashCountdown();
    void mouseComes();
    void mirrorJump();
    void flashStart();
    void flashEnd();
    void swordSounds();
    void playSounds();
    bool songs();
    static bool guardMoves(uint8_t al);
    void playSong(uint8_t n);
    bool levelEnds();
    void demoKey();
    void roomChange();
    uint8_t roomLink(int room, int side);
    void leaveRoom(uint16_t si);
    void checkpoint(uint16_t si);
    // One of the keys' 8 KB segments copied to another (offsets in
    // PlayRam::keys: 0xcc10 0, 0xcc12 0x2000, 0xcc14 0x4000)
    void copyKeys(size_t from, size_t to);
    void level12Floor();
    void roomObjects();
    void dropObjects();
    void addObjects();
    void addRowObjects(uint8_t room, int row);
    void addObject(uint8_t al);
    void looseFloorsShake();
    void guardComesIn();
    uint8_t keyBits(uint16_t at) const;
    void readKeys();
    void replayKeys();
    void recordKeys();
    uint8_t heldKeys(uint16_t si) const;
    uint8_t pressedKeys(uint16_t si) const;
    uint8_t forwardBit(uint16_t si) const;
    void clearLatches();
    void latchKeys(uint16_t si);
    int8_t backKey(uint16_t si) const;
    int8_t forwardKey(uint16_t si) const;
    int8_t upKey(uint16_t si) const;
    int8_t downKey(uint16_t si) const;
    int8_t buttonKey(uint16_t si) const;
    void kidTurn();
    bool musicDone() const;
    bool musicDone2() const;
    void bumpGuard(uint16_t si);
    void climbingFix(uint16_t si);
    void slowFallTimer();
    void shadowMerges(uint16_t si, uint16_t di);
    void hurtSound(uint16_t si);
    void goUp(uint16_t si);
    void goDown(uint16_t si);
    void goLeft(uint16_t si);
    void goRight(uint16_t si);
    void enterRoom(uint16_t si, uint8_t room, uint8_t side);
    void control(uint16_t si, uint16_t di);
    int poseClass(uint16_t si) const;
    static bool poseMoves(uint8_t al);
    void standing(uint16_t si, uint16_t di);
    void standUp(uint16_t si);
    void standDown(uint16_t si);
    void running(uint16_t si);
    void hanging(uint16_t si);
    void crouching(uint16_t si);
    static bool potionKind(uint16_t look, uint8_t& kind);
    bool pickUp(uint16_t si);
    void swordControl(uint16_t si, uint16_t di);
    void guardReady(uint16_t si);
    void jumpUp(uint16_t si);
    void standBack(uint16_t si);
    void stepCareful(uint16_t si);
    void runStart(uint16_t si);
    void runJump(uint16_t si);
    void drawSword(uint16_t si);
    void swordAdvance(uint16_t si);
    bool parryCheck(uint16_t si);
    void swordStrikeKey(uint16_t si, uint16_t di);
    void swordBack(uint16_t si);
    void swordForward(uint16_t si);
    int frameX(uint16_t si) const;
    void setColumn(uint16_t si);
    void placeFromFrame(uint16_t si);
    void framePlace(uint16_t si);
    uint16_t lookAt(uint16_t si, int column, int row);
    uint16_t lookHere(uint16_t si);
    uint16_t lookAhead(uint16_t si);
    uint16_t lookAhead2(uint16_t si);
    uint16_t lookAheadFar(uint16_t si);
    uint16_t lookAbove(uint16_t si);
    uint16_t lookAboveBehind(uint16_t si);
    uint16_t lookAboveAhead(uint16_t si);
    void frameBox(uint16_t si);
    uint16_t characterSize(uint16_t si);
    int edgeDistance(uint16_t si);
    int distanceInColumn(uint16_t si, int x);
    int edgeDistance(uint16_t si, int& dx);
    int edgeDistance(uint16_t si, int& dx, uint16_t& cx);
    int blockKind(uint16_t look) const;
    int gapReach(uint16_t si);
    bool edgeAhead(uint16_t si, uint16_t look);
    int distance(uint16_t si, uint16_t di) const;
    void runSequence(uint16_t si);
    void drinkEffect(uint16_t si);
    void redrawRoom();
    void startSlicers(uint16_t si);
    void startSlicer(uint8_t al);
    void fallSpeed(uint16_t si);
    void fallMove(uint16_t si);
    void blocksAround(uint16_t si);
    void keepBlocks();
    void blockRow(uint16_t si, uint16_t rooms, uint16_t sides);
    uint16_t blockLeft(int room, int column, int row);
    uint16_t blockRight(int room, int column, int row);
    void bumpWalls(uint16_t si);
    bool blockAt(uint16_t si, int column);
    bool blockStops(uint16_t si, uint16_t look);
    bool gateOpen(uint8_t mod) const;
    int roomX(int ax);
    void bump(uint16_t si, int ax, uint16_t dx);
    void bumpBack(uint16_t si);
    void bumpSound();
    void bumpGate(uint16_t si);
    void landOrGrab(uint16_t si);
    void falling(uint16_t si);
    uint16_t tileAtLast();
    void landHard(uint16_t si);
    void land(uint16_t si, int n);
    static uint8_t spikeState(uint8_t ah);
    void grabLedge(uint16_t si);
    void startFall(uint16_t si);
    bool wallSide(uint16_t si, uint16_t look) const;
    uint16_t outOfWall(uint16_t si);
    void pressFloor(uint16_t si);
    void shakeLoose();
    void spikesAhead(uint16_t si);
    void spikesIn(uint16_t si, int column);
    void spikesOut(uint8_t ah);
    void spikesState(uint8_t al);
    void spikesUnderFeet(uint16_t si);
    void impaled(uint16_t si);
    void slicerCuts(uint16_t si);
    void slicerCut(uint16_t si);
    void landingShakes();
    uint16_t tileAt(int room, int column, int row);
    int columnOf(int x);
    void skeletonWakes();
    uint16_t lookSee(int x);
    void guardSees();
    void guardTurn();
    void guardControl(uint16_t si, uint16_t di);
    void lifeUp(uint16_t si);
    void guardDies(uint16_t si);
    void removeGuard(uint16_t si);
    void guardBumps(uint16_t si);
    bool gateBehind(uint16_t si);
    int pushOut(uint16_t si);
    void guardSlicer(uint16_t si);
    bool slicerOn(uint16_t si, uint16_t look);
    void guardLeaves();
    void storeGuard(uint16_t si);
    uint8_t tileIndex() const;
    void guardEnters();
    void skeletonStands(uint16_t si);
    void copyKid(uint16_t bx);
    bool standable(uint8_t al) const;
    void pressBack(uint16_t si);
    void pressForward(uint16_t si);
    void pressKeys(uint16_t si, uint8_t al);
    bool guardChance(uint16_t si, uint16_t table);
    void guardMind(uint16_t si, uint16_t di);
    void shadowMind(uint16_t si, uint16_t di);
    void guardScript(uint16_t si, uint16_t bx);
    void mouseMind(uint16_t si);
    void guardFights(uint16_t si, uint16_t di);
    void guardSword(uint16_t si, uint16_t di);
    void guardFollows(uint16_t si, uint16_t di);
    void guardDuel(uint16_t si, uint16_t di);
    void guardParries(uint16_t si, uint16_t di);
    void guardStrikes(uint16_t si, uint16_t di);
    void swordsMeet();
    void swordHits(uint16_t si, uint16_t di);
    void swordWounds();
    void wounded(uint16_t si);
    void woundedLands(uint16_t si, int n);
    uint16_t tileAt();
    uint8_t random();
    uint8_t random2();
    uint8_t roomBelow(int room);
    void hurt(uint16_t si, uint8_t al);
    void setSequence(uint16_t si, int n);
    int xFacing(uint16_t si, int ax) const;
    void kidSound(uint16_t si, uint8_t al);
    void sound(uint8_t n);
    void soundIfSeen(uint16_t si, uint8_t al);
    void song(uint8_t n, uint8_t ah);
    void animateObjects();
    void animateObject(uint16_t si);
    void bubble(uint16_t si);
    void looseFloor(uint16_t si);
    void floorBreaks(uint16_t si);
    void floorDown(uint16_t si);
    void markTile(uint16_t si);
    void floorLands(uint16_t si);
    void plate(uint16_t si);
    void gate(uint16_t si);
    void closeDown(uint16_t si, int step);
    void spikes(uint16_t si);
    void flaskBubbles(uint16_t si);
    void slicer(uint16_t si);
    void sword(uint16_t si);
    void exitDoor(uint16_t si);
    void loadMod(uint16_t si);
    void storeMod(uint16_t si);
    uint16_t lookObject(uint16_t si);
    void floorHits(uint16_t si);
    bool findObject(uint8_t type, uint16_t& bx, int& cx);
    bool findNextObject(uint8_t type, uint16_t& bx, int& cx);
    bool scanObjects(uint8_t type, uint16_t& bx, int& cx);
    uint16_t freeObject();
    void shakeFloors();
    void removeObject(uint8_t type);
    void levelFourGate();
    void pressPlate(uint8_t dl);
    void raisePlate(uint8_t dl);
    void plateLinks(uint8_t dl);
    void plateOnce();
    void triggerLinks();
    void trigger(uint16_t look);
    void setPlateObject();
    uint8_t linkTimer(uint8_t at);
    void setLinkTimer(uint8_t at, uint8_t v);
    uint8_t linkPlace(uint8_t at);
    bool linkLast(uint8_t at);
    uint8_t linkRoom(uint8_t at);
    void potionEffect(uint8_t kind);

    // playStart.cpp
    void placeKid();       // 1000:969e
    void startGates();     // 1000:9631
    void startGuards();    // 1000:98c3
    void closeDoor();      // 1000:47cc
    void checkPalette();   // 1000:5296
    void levelBegins();    // 1000:0709 to 1000:074c
    void beforeFiles();    // 1000:06c4 to 1000:06e1
    // 1000:53c1: a text over the room (MAIN.COM's at `si`) at x, y (in 16
    // pixels), drawn `count` frames (PlayDraw)
    void setText(int x, int y, int count, uint16_t si);

    PlayRam& ram_;
    uint16_t flashPalette_ = 0;
    uint16_t palette_ = 0;
    uint16_t waitBlanks_ = 0;
    uint16_t backPalette_ = 0;
};

} // namespace pop1towns
