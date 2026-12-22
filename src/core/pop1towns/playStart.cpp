// Starting the FM Towns game's demo and its level (see play.h): the
// variables the program's start sets, the game's variables cleared, the kid
// placed where the level's map says, each room's guard, the gates and the
// door; and the end of a pass's wait (the page shown).

#include "core/pop1towns/play.h"

#include <algorithm>

#include "core/pop1towns/level.h"

namespace pop1towns {

namespace {
constexpr uint16_t kNormalPalette = 0xcd30;
constexpr uint16_t kSlowFallPalette = 0xcd50;
constexpr uint16_t kGameStart = 0xcd90;     // the game's variables, cleared at its start
constexpr uint16_t kGameEnd = 0xf2e8;
constexpr uint16_t kLevelSongs = 0x895b;
} // namespace

void Play::boot(const std::vector<uint8_t>& colours)
{
    // 1000:8c7e: the game's speeds (blanks a pass: 3 and 6 in a fight, one
    // more each), the room's change drawn twice, the palettes (colour 0
    // black and PALET.DAT's 1 to 7; the slow fall's from MAIN.COM); 1000:8dba
    // the CD's music; 1000:017e the picture tables loaded first (0 to 4)
    setW(0xcd0e, 0xffff);
    setW(0xcd08, 3);
    setW(0xcd0a, 6);
    setW(kNormalPalette, 0);
    for (size_t k = 0; k < 14 && k < colours.size(); ++k)
        setB(uint16_t(kNormalPalette + 2 + k), colours[k]);
    for (int k = 0; k < 16; ++k)
        setB(uint16_t(kSlowFallPalette + k), b(uint16_t(0xb6b6 + k)));
    setW(0xcc00, 1);
    setW(0xccfe, 5);
}

void Play::newGame()
{
    // 1000:0608 (0xcd1c set by the caller: the demo's 1; in the end, its
    // clip's number, as 0xcd1e); 1000:9671 the game's variables cleared,
    // the random seeds
    const uint16_t clip = w(0xcd1e);
    for (uint32_t at = kGameStart; at < kGameEnd; ++at)
        setB(uint16_t(at), 0);
    setW(0xf188, 0x4e);
    setW(0xf18a, 0x4f);
    setW(0xf277, 0x65);
    setW(ram::kRandom, 0x65);
    const bool demo = w(0xcd1c) != 0;
    if (clip != 0) {
        // 1000:09ea: a clip of the end: its level and lives (1000:0a08),
        // the pages as they are
        const uint16_t at = uint16_t(0xa08 + 2 * (clip - 1));
        setB(ram::kLevel, b(at));
        setB(uint16_t(ram::kKid + 0x24), b(uint16_t(at + 1)));
    } else {
        // 1000:6f21: both pages cleared (by the caller), page 0 shown and
        // drawn; then 1000:9668's page shown at once
        setB(ram::kShownPage, 0);
        setB(ram::kWritePage, 0);
        flip();
        // 1000:062b: the demo's level 0 with 4 lives, or level 1 with 3
        setB(ram::kLevel, demo ? 0 : 1);
        setB(uint16_t(ram::kKid + 0x24), demo ? 4 : 3);
    }
    // 1000:0648: an hour
    setW(0xcd9c, 0x3c);
    setW(0xcd9e, 0);
    setW(0xcd10, 0);
    setW(0xcd12, 0);
    setW(0xcc9c, w(0xccfe));
    setW(0xcd2e, 0xffff);
    setW(0xcd0c, 0);
    // 1000:05b7: in the demo (and the end's clips), the recorded keys from
    // their start (the game's: the title's menu sets 0xcd24)
    if (demo)
        setW(0xcd24, 1);
}

void Play::startGame()
{
    // 1000:069e: the keys' record or replay from its start; the level and
    // lives (the title's menu may have changed them)
    setW(0xcd20, 0);
    setW(0xcd22, 0);
    const uint8_t level = b(ram::kLevel);
    setW(0xcd18, level);
    setW(0xcd1a, uint16_t(b(uint16_t(ram::kKid + 0x24)) - (level == 0xd || level == 0xe ? 1 : 0)));
    beforeFiles();
}

void Play::beforeFiles()
{
    // 1000:06c4: the level and lives kept (not on 13 and 14), the palette
    // to set again
    const uint8_t level = b(ram::kLevel);
    if (level != 0xd && level != 0xe) {
        setW(0xcd18, level);
        setW(0xcd1a, b(uint16_t(ram::kKid + 0x24)));
    }
    setB(0xf222, 0xff);
    setB(0xf21f, 0);
}

void Play::startLevel()
{
    // 1000:06e4 (after the level's files, level.cpp): the palette, the time
    // it started with
    checkPalette();
    setW(0xcd2e, 0);
    if (b(ram::kLevel) <= 0xc) {
        setW(0xcd10, w(0xcd9c));
        setW(0xcd12, w(0xcd9e));
    }
    levelBegins();
}

void Play::levelBegins()
{
    // 1000:0730, 1000:0b2d: the lives and the level kept; the map kept as
    // it is (1000:9270), for a start again
    setB(0xcd29, b(uint16_t(ram::kKid + 0x24)));
    setB(0xcd28, b(ram::kLevel));
    ram_.mapCopy = ram_.map;
    placeKid();
    // 1000:55e8
    setB(uint16_t(ram::kKid + 0x24), b(0xcd29));
    setB(uint16_t(ram::kKid + 0x25), b(0xcd29));
    setB(ram::kLevel, b(0xcd28));
    makeRoom(ram_);
    redrawRoom();
    startGates();
    startGuards();
    setB(0xf260, 0xff);
    guardComesIn();
    roomObjects();
    closeDoor();
    setB(0xf221, 0);
    for (uint16_t at : {uint16_t(0xcdac), uint16_t(0xcdae), uint16_t(0xcdb0)})
        setW(at, 0);
    // 1000:0733: the level's song, kept for later (1000:892c) after a
    // restart, or played (1000:893a)
    const uint8_t song = b(uint16_t(kLevelSongs + b(ram::kLevel)));
    if (w(0xcd0c) != 0 && b(ram::kLevel) != 0xe)
        setB(0xf26c, song);
    else if (w(0xcd1e) == 0)
        playSong(song);
    else if (w(0xcd1e) == 1)
        playSong(0x16);
    // 1000:0c43: the level's number shown (not in the demo's level 0)
    if (w(0xcd1e) == 0 && b(ram::kLevel) != 0) {
        if (w(0xcd0c) != 0) {
            setW(0xcd0c, 0);
        } else {
            setB(0xf269, 0x14);
            setB(0xf268, 1);
            setW(0xf18c, w(0xcd9c));
            setW(0xf18e, w(0xcd9e));
        }
    }
}

bool Play::restartLevel()
{
    // 1000:0bb9: the keys from their start, both pages cleared (by the
    // caller), the palette, the map as the level started
    setW(0xcd20, 0);
    setW(0xcd22, 0);
    setW(0xcd18, uint16_t(b(ram::kLevel) | b(0xf216) << 8));
    setB(ram::kShownPage, 0);
    setB(ram::kWritePage, 0);
    setB(0xf21f, 0);
    checkPalette();
    if (!ram_.mapCopy.empty())
        ram_.map = ram_.mapCopy;
    return b(ram::kLevel) == 0xe && b(0xf212) != 0;
}

void Play::restartGoesOn()
{
    // 1000:0bee: the game's variables cleared but the checkpoint and the
    // time; 1000:55e8 the lives and the level back; then 1000:0709
    const uint8_t checkpoint = b(0xf216);
    const uint16_t minutes = w(0xcd9c);
    const uint16_t ticks = w(0xcd9e);
    for (uint32_t at = kGameStart; at < kGameEnd; ++at)
        setB(uint16_t(at), 0);
    setW(0xf188, 0x4e);
    setW(0xf18a, 0x4f);
    setW(0xf277, 0x65);
    setW(ram::kRandom, 0x65);
    flip();
    setW(0xcd9c, minutes);
    setW(0xcd9e, ticks);
    setB(0xf216, checkpoint);
    setB(uint16_t(ram::kKid + 0x24), b(0xcd29));
    setB(uint16_t(ram::kKid + 0x25), b(0xcd29));
    setB(ram::kLevel, b(0xcd28));
    levelBegins();
}

void Play::levelEnded()
{
    // 1000:07fe: the keys' record over, the time the level ended with;
    // 1000:0c0c: in the game, levels 12 and 13's keys kept apart (their best
    // time is the three last levels')
    setW(0xcd20, 0);
    setW(0xcd22, 0);
    setW(0xcd14, w(0xcd9c));
    setW(0xcd16, w(0xcd9e));
    if (w(0xcd24) == 0) {
        if (b(ram::kLevel) == 0xc)
            copyKeys(0, 0x2000);
        else if (b(ram::kLevel) == 0xd)
            copyKeys(0, 0x4000);
    }
}

void Play::replayGoesOn()
{
    // 1000:07e7: in a replay, levels 13 and 14's keys in their place
    if (b(ram::kLevel) == 0xc)
        copyKeys(0x2000, 0);
    else if (b(ram::kLevel) == 0xd)
        copyKeys(0x4000, 0);
}

void Play::copyKeys(size_t from, size_t to)
{
    // 1000:0b7f, 1000:0b9c, 1000:2c8a, 1000:2ca7: one of the keys' segments
    // (8 KB) copied to another
    if (ram_.keys.size() < 0x6000)
        ram_.keys.resize(0x6000);
    std::copy_n(ram_.keys.begin() + std::ptrdiff_t(from), 0x2000, ram_.keys.begin() + std::ptrdiff_t(to));
}

int Play::nextLevel()
{
    // 1000:0c29: the next level, its lives and time kept (1000:5619)
    setB(ram::kShownPage, 0);
    setB(ram::kWritePage, 0);
    setB(ram::kLevel, uint8_t(b(ram::kLevel) + 1));
    setB(0xcd28, b(ram::kLevel));
    setB(0xcd29, b(uint16_t(ram::kKid + 0x24)));
    setW(0xcd2a, w(0xcd9c));
    setW(0xcd2c, w(0xcd9e));
    return b(ram::kLevel);
}

void Play::nextLevelGoesOn()
{
    // 1000:0c36: the variables cleared (1000:9668), the time, lives and
    // level back (1000:55fb), the next tables' slot; then 1000:06c4
    for (uint32_t at = kGameStart; at < kGameEnd; ++at)
        setB(uint16_t(at), 0);
    setW(0xf188, 0x4e);
    setW(0xf18a, 0x4f);
    setW(0xf277, 0x65);
    setW(ram::kRandom, 0x65);
    flip();
    setW(0xcd9c, w(0xcd2a));
    setW(0xcd9e, w(0xcd2c));
    setB(uint16_t(ram::kKid + 0x24), b(0xcd29));
    setB(uint16_t(ram::kKid + 0x25), b(0xcd29));
    setB(ram::kLevel, b(0xcd28));
    setW(0xcc9c, w(0xccfe));
    beforeFiles();
}

void Play::input(uint8_t pad, uint8_t keys)
{
    // 1000:8a86: the pad's bits; in the game (not a menu, 0xcd26) its B is
    // up; the keyboard's (1000:8ae5) as they are; gathered until read
    setB(0xe6c4, pad);
    // 1000:8bfd: the pad's RUN and SELECT (up and down, or left and right,
    // alone) ask for the game's menu
    if (pad == 0x03 || pad == 0x0c)
        setB(0xf227, 1);
    if (w(0xcd26) == 0 && (pad & 0x20))
        pad = uint8_t((pad | 1) & ~0x20);
    const uint8_t bits = uint8_t(pad | keys);
    setB(0xe6c2, uint8_t(b(0xe6c2) | bits));
    setB(0xe6c3, uint8_t(b(0xe6c3) | bits));
}

void Play::placeKid()
{
    // 1000:969e: the kid where the map says (room, place, facing), his first
    // sequence; the guard none yet; the blocks around none
    for (int k = 0; k < 0x40; ++k)
        setB(uint16_t(ram::kKid + k), 0);
    const uint16_t si = ram::kKid;
    setB(ram::kRoom, uint8_t(mapByte(levelMap::kStart) - 1));
    const uint8_t place = mapByte(levelMap::kStart + 1);
    const int row = place / 10 + 1;
    setB(uint16_t(si + 0x1b), uint8_t(row));
    setW(uint16_t(si + 6), uint16_t(rowBottom(row)));
    setW(uint16_t(si + 4), uint16_t((place % 10) * 16 + 0xf));
    setB(uint16_t(si + 3), mapByte(levelMap::kStart + 2) & 0x80);
    const uint8_t level = b(ram::kLevel);
    setB(0xcda0, level == 1 ? 0 : 0xff);
    int n = 5;
    if (level == 1)
        n = 7;
    if (level == 0xd)
        n = 0x54;
    setSequence(si, n);
    runSequence(si);
    runSequence(si);
    if (level == 7 && b(ram::kRoom) == 0x10) {
        setW(uint16_t(si + 4), uint16_t(xFacing(si, -4)));
        for (int k = 0; k < 4; ++k)
            setB(uint16_t(ram::kRoomLeft + k), uint8_t(mapByte(levelMap::kLinks + b(ram::kRoom) * 4 + k) - 1));
        goDown(si);
    }
    setB(ram::kGuard, 2);
    setB(uint16_t(ram::kGuard + 3), 0x56);
    for (int k = 0; k < 0x40; ++k)
        setB(uint16_t(0xf098 + k), 0xff);
}

void Play::startGates()
{
    // 1000:9631: each gate of the level starts open (modifier 1) or shut
    for (int tile = 0; tile < 0x2d0; ++tile) {
        const uint8_t piece = uint8_t(mapByte(levelMap::kTiles + tile) << 1);
        if ((mapByte(levelMap::kKinds + piece) >> 3) != 4)
            continue;
        uint8_t& mod = mapByte(levelMap::kMods + tile);
        mod = mod == 1 ? 0xbc : 0;
    }
}

void Play::startGuards()
{
    // 1000:98c3: each room's guard from the map, at its tile's column
    for (int k = 0; k < 0x90; ++k)
        setB(uint16_t(0xe74a + k), mapByte(levelMap::kStart + 7 + k));
    for (int room = 0x17; room >= 0; --room) {
        const uint8_t tile = b(uint16_t(0xe74a + room));
        if (tile >= 0x1e)
            continue;
        setB(uint16_t(0xe77a + room), uint8_t((tile % 10) * 16 + 0x10));
        setB(uint16_t(0xe7c2 + room), 0);
    }
    setB(ram::kGuard, 2);
    setB(uint16_t(ram::kGuard + 3), 0x56);
    setB(uint16_t(ram::kGuard + 0x25), 0);
}

void Play::closeDoor()
{
    // 1000:47cc: the door the kid came in by (level 1: the gate) shuts
    const uint8_t type = b(ram::kLevel) == 1 ? 4 : 0xe;
    int cx = w(ram::kObjectCount);
    uint16_t bx = ram::kObjects;
    while (cx > 0) {
        if (b(bx) == 0) {
            bx = uint16_t(bx + ram::kObjectSize);
            continue;
        }
        const uint8_t room = b(uint16_t(bx + 1));
        if (b(bx) == type && (room == b(ram::kRoom) || room == b(ram::kRoomLeft))) {
            setB(uint16_t(bx + 4), 4);
            tileAt(room, b(uint16_t(bx + 2)), b(uint16_t(bx + 3)));
            mapByte(levelMap::kMods + w(ram::kLookIndex)) = 0xbc;
            return;
        }
        bx = uint16_t(bx + ram::kObjectSize);
        --cx;
    }
}

// ---------------------------------------------------------------- the pass's wait

bool Play::waitOver()
{
    // 1000:6e2b's wait, counted by blank(): over, the blanks go to the
    // timers (1000:6eac) and the page drawn is shown
    if (w(0xcdaa) < waitBlanks_)
        return false;
    const uint16_t blanks = w(0xcdaa);
    setW(0xcdaa, 0);
    for (uint16_t at : {uint16_t(0xcdac), uint16_t(0xcdae), uint16_t(0xcdb0)})
        setW(at, uint16_t(w(at) + blanks));
    flip();
    return true;
}

void Play::flip()
{
    // 1000:6ebf: the page drawn shown; 1000:526e the slow fall's palette,
    // the screen's way up kept
    const uint8_t shown = b(ram::kShownPage);
    setB(ram::kWritePage, shown);
    setB(ram::kShownPage, shown ^ 1);
    checkPalette();
    setB(0xf221, b(ram::kUpsideDown));
}

void Play::checkPalette()
{
    // 1000:5296: the palette changed with the slow fall's blinking (0xf21f)
    const uint8_t now = b(0xf21f);
    if (now == b(0xf222))
        return;
    setB(0xf222, now);
    const bool other = w(0xcce0) & 0x7fff;
    if (now == 0)
        palette_ = other ? 0xcd60 : kNormalPalette;
    else
        palette_ = other ? 0xcd80 : kSlowFallPalette;
}

uint16_t Play::takePalette()
{
    const uint16_t at = palette_;
    palette_ = 0;
    return at;
}

} // namespace pop1towns
