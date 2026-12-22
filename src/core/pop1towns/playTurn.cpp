// A pass of the FM Towns game's loop (see play.h): the timers, the kid's
// death, the game's turn (objects, kid, guard, swords, room changes), the
// palette's flashes, the sounds and the music asked, the level's end and
// the demo's.

#include "core/pop1towns/play.h"

#include <algorithm>

#include "core/pop1towns/level.h"

namespace pop1towns {

namespace {
constexpr uint16_t kTimerMinute = 0xcdac;   // counted by the vertical blanks
constexpr uint16_t kTimerFlames = 0xcdae;
constexpr uint16_t kTimerSlow = 0xcdb0;
constexpr uint16_t kBlanks = 0xcdaa;
constexpr uint16_t kMinutes = 0xcd9c;
constexpr uint16_t kSeconds = 0xcd9e;       // in 1/8 s... counted down by 7 blanks
constexpr uint16_t kSoundCount = 0xf180;
constexpr uint16_t kSongs = 0x87f0;         // the CD track (bit 7) of each song
constexpr uint16_t kLevelSongs = 0x895b;
} // namespace

// ---------------------------------------------------------------- the pass

Play::Step Play::beforeDraw()
{
    // 1000:074c to 1000:0778
    if (b(0xf26d) == 1 && b(0xf26b) == 0)
        setB(0xf26d, 0);
    timers();
    if (kidDeath())
        return Step::Over;
    if (sw(0xcd24) <= 0 && messages())
        return Step::Restart;
    flashCountdown();
    gameTurn();
    mirrorJump();
    flashStart();
    return Step::Going;
}

Play::Step Play::afterDraw()
{
    // 1000:0794 to 1000:07af
    playSounds();
    flashEnd();
    if (levelEnds())
        return Step::LevelDone;
    demoKey();
    // 1000:9aed: in the game, its menu asked for (the pad's RUN or SELECT,
    // a key)
    if (w(0xcd1c) == 0 && b(0xf227) != 0) {
        setB(0xf227, 0);
        return Step::Menu;
    }
    if (b(0xf2cb) != 0)
        return Step::Over;
    if (sw(0xcd24) <= 0 && w(kMinutes) == 0 && w(kSeconds) == 0)
        return Step::TimeOut;
    return Step::Going;
}

Play::Step Play::afterMenu()
{
    // The pad's B up again, the frames counted anew, the page drawn the one
    // not shown
    setW(0xcd26, 0);
    setW(0xcdac, 0);
    setW(0xcdaa, 0);
    setW(0xcdae, 0);
    setW(0xcdb0, 0);
    setB(ram::kWritePage, uint8_t(b(ram::kShownPage) ^ 1));
    if (b(0xf2cb) != 0)
        return Step::Over;
    if (sw(0xcd24) <= 0 && w(kMinutes) == 0 && w(kSeconds) == 0)
        return Step::TimeOut;
    return Step::Going;
}

bool Play::drawsTwice()
{
    // 1000:5632: into a new room the room is drawn twice (the screen off for
    // the first), the palette put back between them
    if (w(0xcd1e) != 0 || w(0xcd0e) == 0)
        setB(0xf21c, 0);
    return b(0xf21c) != 0;
}

void Play::betweenDraws()
{
    // 1000:5657
    flashEnd();
}

void Play::afterDraws()
{
    // 1000:5660
    for (uint16_t at : {kTimerMinute, kBlanks, kTimerFlames, kTimerSlow})
        setW(at, 0);
}

void Play::startWait()
{
    // 1000:6e2b: the blanks this pass lasts: 3 (6 in a fight; in the game
    // the player's speeds) and one more, one more again on frames 0x28 and
    // 0x29, 3 more once when 0xf22f asks
    const bool demo = w(0xcd1c) != 0;
    int ax = demo ? 3 : w(0xcd08);
    if (b(uint16_t(ram::kKid + 0x23)) == 2)
        ax = demo ? 6 : w(0xcd0a);
    ++ax;
    const uint8_t frame = b(uint16_t(ram::kKid + 2));
    if (frame >= 0x28 && frame < 0x2a)
        ++ax;
    if (b(0xf22f) == 1) {
        setB(0xf22f, 2);
        ax += 3;
    }
    waitBlanks_ = uint16_t(ax);
}

void Play::blank()
{
    // The vertical blank's interrupt counts
    setW(kBlanks, uint16_t(w(kBlanks) + 1));
}

void Play::gameTurn()
{
    // 1000:0f8c
    animateObjects();
    skeletonWakes();
    guardSees();
    kidTurn();
    guardTurn();
    swordsMeet();
    swordWounds();
    swordSounds();
    roomChange();
    roomObjects();
    guardComesIn();
    guardLeaves();
    if (b(ram::kLevel) == 6 && w(uint16_t(ram::kKid + 0x1c)) == 0 && w(uint16_t(ram::kKid + 6)) >= 0x100)
        setW(0xcd98, 0xffff);
}

// ---------------------------------------------------------------- timers

void Play::timers()
{
    // 1000:0c76
    if (w(kMinutes) == 0 && w(kSeconds) >= 0x10)
        showTime();
    setB(ram::kFlameTick, 0);
    if (w(kTimerFlames) >= 4) {
        setW(kTimerFlames, uint16_t(w(kTimerFlames) - 4));
        setB(ram::kFlameTick, 0xff);
    }
    setB(0xf275, 0);
    if (w(kTimerSlow) >= 0xa) {
        setW(kTimerSlow, uint16_t(w(kTimerSlow) - 0xa));
        setB(0xf275, 0xff);
    }
    if (w(kTimerMinute) < 7)
        return;
    setW(kTimerMinute, uint16_t(w(kTimerMinute) - 7));
    if (w(0xcd98) != 0)
        return;
    if (b(ram::kLevel) == 0xe && b(0xf212) == 2)
        return;
    const uint16_t seconds = uint16_t(w(kSeconds) - 1);
    setW(kSeconds, seconds);
    if (int16_t(seconds) < 0) {
        setW(kSeconds, 0x1df);
        const uint16_t minutes = uint16_t(w(kMinutes) - 1);
        setW(kMinutes, int16_t(minutes) < 0 ? 0 : minutes);
        return;
    }
    if (seconds != 0)
        return;
    const uint16_t minutes = w(kMinutes);
    if (minutes < 2)
        return;
    if (minutes < 5 || minutes % 10 == 0 || minutes % 10 == 5)
        showTime();
}

void Play::showTime()
{
    // 1000:0d07: the minutes left, shown for a while
    if (b(0xf269) != 0 || b(0xf268) == 2)
        return;
    setW(0xf18c, w(kMinutes));
    setW(0xf18e, w(kSeconds));
    setB(0xf269, 1);
    setB(0xf268, 3);
}

bool Play::kidDeath()
{
    // 1000:0d2c (carry: the game over)
    const uint16_t si = ram::kKid;
    if (b(uint16_t(si + 1)) == 4 && b(ram::kHideKid) == 0)
        return false;
    const uint8_t al = b(uint16_t(si + 0x22));
    if (al == 0)
        return false;
    const uint8_t frame = b(uint16_t(si + 2));
    const bool lying = frame == 0xb9 || frame == 0xb1 || frame == 0xb2;
    if (!lying && b(ram::kHideKid) == 0)
        return false;
    if (al >= 0xfc) {
        setB(uint16_t(si + 0x22), uint8_t(al - 1));
        if (al == 0xff) {
            // 1000:0d8a: his death's music
            playSong(b(0xf276) == 0 ? 0x10 : 0x11);
            setB(0xf26c, 0xff);
        }
        return false;
    }
    if (cdPlaying && cdPlaying())
        return false;
    if (b(0xf268) != 2) {
        setB(0xf268, 2);
        setB(0xf269, 0xff);
        return false;
    }
    return b(0xf269) < 2;
}

bool Play::messages()
{
    // 1000:0dac (carry: a button pressed after the death, to go on)
    if (b(0xf269) == 0)
        return false;
    setB(0xf269, uint8_t(b(0xf269) - 1));
    const uint16_t si = ram::kKid;
    const bool dying = b(uint16_t(si + 0x25)) == 0 && int8_t(uint8_t(b(uint16_t(si + 0x22)) + 4)) < 0
                       && !(b(uint16_t(si + 1)) == 4 && b(ram::kHideKid) == 0);
    if (dying) {
        const uint8_t count = b(0xf269);
        if (count >= 0x5f || (count >= 0xf && (count & 7) < 3)) {
            if (count < 0x5f && (count & 7) == 2)
                sound(0x15);
            // 1000:0e1a: lower when he lies in the room's bottom row
            setText(0xd, b(uint16_t(si + 0x1b)) == 3 ? 0xf : 7, 1, 0x0e33);
        }
        return keyBits(0xe6c0) & 0x30;
    }
    if (b(0xf269) >= 0x12)
        return false;
    const uint8_t what = b(0xf268);
    if (what == 1) {
        // 1000:0e42: "LEVEL n" (12 at most)
        const uint8_t level = std::min<uint8_t>(b(ram::kLevel), 0xc);
        if (level >= 10) {
            setB(0x0e84, uint8_t('0' + level / 10));
            setB(0x0e85, uint8_t('0' + level % 10));
        } else {
            setB(0x0e84, uint8_t('0' + level));
            setB(0x0e85, 0);
        }
        setText(0xf, 0xc, 1, 0x0e7e);
        if (b(0xf269) == 1) {
            setB(0xf268, 3);
            setB(0xf269, 0x14);
        }
    } else if (what == 3) {
        // 1000:0e87: the time left, lower when he is in the room's middle
        const int16_t y = sw(uint16_t(si + 6));
        const int row = (y > 0x70 && y <= 0xa4) ? 0x11 : 9;
        // (the tens' 0 as a half space, 0x1e)
        const auto digits = [&](uint16_t at, int n) {
            setB(at, n / 10 == 0 ? 0x1e : uint8_t('0' + n / 10));
            setB(uint16_t(at + 1), uint8_t('0' + n % 10));
        };
        if (w(0xf18c) >= 1) {
            digits(0x0ee9, w(0xf18c) % 100);
            setText(0xc, row, 0x20, 0x0ee9);
        } else {
            digits(0x0ef9, (w(0xf18e) >> 3) % 100);
            setText(0xc, row, 1, 0x0ef9);
        }
    }
    return false;
}

void Play::setText(int x, int y, int count, uint16_t si)
{
    // 1000:53c1: where, how long, and its size: the longest line (0x1f
    // not counted, a Shift-JIS letter as one) and the lines
    const auto measure = [](const auto& byteAt, int& lines, bool shiftJis) {
        lines = 0;
        int longest = 0;
        int width = 0;
        for (size_t k = 0;; ++k) {
            const char32_t c = byteAt(k);
            if (c == 0)
                break;
            if (c == 0x1f)
                continue;
            if (c == 0xd) {
                longest = std::max(longest, width);
                ++lines;
                width = 0;
                continue;
            }
            if (shiftJis && ((c >= 0x81 && c < 0xa0) || (c >= 0xe0 && c < 0xfc)))
                ++k;
            ++width;
        }
        return std::max(longest, width);
    };
    int lines = 0;
    int longest = measure([&](size_t k) { return char32_t(b(uint16_t(si + k))); }, lines, true);
    // Not the original's: a translated sign, its number put in, as wide
    // as it is and kept where the original's middle was
    ram_.signText.clear();
    if (const auto found = ram_.signs.find(si); found != ram_.signs.end()) {
        for (const char32_t c : found->second) {
            if (c != U'%') {
                ram_.signText.push_back(c);
                continue;
            }
            // The number's two places in the original's text
            const uint16_t at = si == 0x0e7e ? 0x0e84 : si;
            for (uint16_t k = 0; k < 2; ++k)
                if (b(uint16_t(at + k)) != 0)
                    ram_.signText.push_back(b(uint16_t(at + k)));
        }
        const int width = measure([&](size_t k) { return k < ram_.signText.size() ? ram_.signText[k] : 0; }, lines, false);
        x = std::max(0, x + (longest - width) / 2);
        longest = width;
    }
    setW(0xf01e, uint16_t(x));
    setW(0xf020, uint16_t(y));
    setW(0xf028, uint16_t(count));
    setW(0xf026, si);
    setW(0xf022, uint16_t(longest + x));
    setW(0xf024, uint16_t(lines + y));
}

void Play::flashCountdown()
{
    // 1000:0fd0: the kid's flashing (level 12), and level 8's mouse
    if (sb(ram::kKidFlash) > 0) {
        setB(ram::kKidFlash, uint8_t(b(ram::kKidFlash) - 1));
        if (b(ram::kKidFlash) == 0)
            setB(ram::kKidFlash, 0xff);
    }
    if (b(ram::kLevel) != 8 || b(ram::kRoom) != 0xf)
        return;
    const uint8_t al = b(0xf212);
    if (al == 0 || al > 0x96)
        return;
    if (al == 0x96)
        mouseComes();
    setB(0xf212, uint8_t(al + 1));
}

void Play::mouseComes()
{
    // 1000:34f9
    for (int k = 0; k < 0x40; ++k)
        setB(uint16_t(ram::kGuard + k), b(uint16_t(ram::kKid + k)));
    const uint16_t si = ram::kGuard;
    setB(si, 0x18);
    setW(uint16_t(si + 4), 0xa2);
    setB(uint16_t(si + 0x1b), 1);
    setW(uint16_t(si + 6), uint16_t(rowBottom(1)));
    setB(uint16_t(si + 3), 0);
    setB(uint16_t(si + 0x24), 1);
    setB(uint16_t(si + 0x25), 1);
    setSequence(si, 0x69);
    runSequence(si);
}

void Play::mirrorJump()
{
    // 1000:2ffa: through the mirror, the kid's shadow comes out
    if (b(0xcda1) == 0)
        return;
    for (int k = 0; k < 0x40; ++k)
        setB(uint16_t(ram::kGuard + k), b(uint16_t(ram::kKid + k)));
    const uint16_t si = ram::kGuard;
    // 1000:3002: mirrored about the mirror's column
    const int mirror = int8_t(b(uint16_t(si + 0x1a))) * 16 - 0x21;
    setW(0xf074, uint16_t(mirror));
    int ax = edgeDistance(si);
    if (b(uint16_t(si + 3)) & 0x80)
        ax = 0xf - ax;
    setW(0xf076, uint16_t(ax - 2));
    setW(uint16_t(si + 4), uint16_t(mirror * 2 - w(uint16_t(si + 4))));
    setB(uint16_t(si + 3), b(uint16_t(si + 3)) ^ 0x80);
    setB(0xcda1, 0);
    setB(si, 1);
    setB(0xe6eb, 1);
    sound(0x14);
}

// ---------------------------------------------------------------- the flashes

void Play::flashStart()
{
    // 1000:1025: a hit flashes the screen for a pass; the palette of the
    // flash (8 colours of MAIN.COM's table at 0xb6a6) into 0xcd40
    flashPalette_ = 0;
    backPalette_ = 0;
    if (b(uint16_t(ram::kKid + 0x2b)) != 0 && b(0xf21e) == 0) {
        setB(0xf21e, 1);
        setB(0xf21d, 2);
    }
    if (b(0xf21e) == 0)
        return;
    if (w(0xcce0) & 0x7fff) {
        flashPalette_ = 0xcd70;
        return;
    }
    const uint16_t colour = w(uint16_t(0xb6a6 + b(0xf21d) * 2));
    for (int k = 0; k < 8; ++k)
        setW(uint16_t(0xcd40 + k * 2), colour);
    flashPalette_ = 0xcd40;
}

void Play::flashEnd()
{
    // 1000:1074: the palette back (the slow fall's other one when 0xf21f),
    // a blank later
    if (b(0xf21e) == 0)
        return;
    setB(0xf21e, uint8_t(b(0xf21e) - 1));
    const bool other = w(0xcce0) & 0x7fff;
    if (b(0xf21f) != 0)
        backPalette_ = other ? 0xcd80 : 0xcd50;
    else
        backPalette_ = other ? 0xcd60 : 0xcd30;
}

// ---------------------------------------------------------------- sounds and music

void Play::swordSounds()
{
    // 1000:884f: the swords' clash
    if (b(uint16_t(ram::kKid + 2)) == 0xa7)
        sound(0xe);
    else if (b(uint16_t(ram::kGuard + 2)) == 0xa7)
        sound(0xf);
}

void Play::playSounds()
{
    // 1000:88a9: the effects asked, then the music (the fight's, or the
    // level's again after it)
    const int count = b(kSoundCount);
    for (int k = count; k > 0; --k) {
        const uint8_t n = b(uint16_t(kSoundCount + k));
        if (n < 0x1b && w(0xcce4) == 0 && onSound)
            onSound(n);
    }
    setB(kSoundCount, 0);
    if (w(0xcc00) == 0 || w(0xcd1e) != 0)
        return;
    const uint8_t now = b(uint16_t(ram::kKid + 0x23));
    const uint8_t before = b(0xf226);
    setB(0xf226, now);
    if (before == now) {
        songs();
        return;
    }
    uint8_t al;
    if (before != 0) {
        al = b(uint16_t(kLevelSongs + b(ram::kLevel)));
    } else {
        switch (b(ram::kLevel)) {
        case 3: al = 6; break;
        case 0xc: al = 7; break;
        case 0xe: al = 5; break;
        default: al = 4; break;
        }
    }
    setB(0xf26c, al);
    if (!songs())
        playSong(b(0xf26c));
}

bool Play::songs()
{
    // 1000:896a (carry: something done): the song asked, once the kid (and
    // the guard in the room) stand still if it must wait; the level's song
    // again when it ends
    if (b(0xf26a) != 0) {
        if (b(0xf270) != 0 && poseMoves(b(uint16_t(ram::kKid + 2))))
            return true;
        if ((b(uint16_t(ram::kGuard + 3)) & 0x7f) != 0x56 && uint8_t(w(uint16_t(ram::kGuard + 0x1c))) == b(ram::kRoom)
            && guardMoves(b(uint16_t(ram::kGuard + 2))))
            return true;
        setB(0xf26b, 0xff);
        const uint8_t keep = b(0xf26c);
        playSong(b(0xf26a));
        setB(0xf26c, keep);
        setB(0xf26a, 0);
        return true;
    }
    if (b(0xf26b) != 0) {
        if (cdPlaying && cdPlaying())
            return true;
        setB(0xf26b, 0);
        if (b(0xf26e) != 0)
            setB(0xf26f, 0xff);
        else
            playSong(b(0xf26c));
        return true;
    }
    if (b(0xf26f) != 0 && b(0xf26e) == 0) {
        setB(0xf26f, 0);
        playSong(b(0xf26c));
        return true;
    }
    return false;
}

bool Play::guardMoves(uint8_t al)
{
    // 1000:1cda: false for the poses that stand still
    switch (al) {
    case 0: case 0xf: case 0xe5: case 0x6d: case 0xab: case 0xa6: case 0xbe: case 0xb9: case 0xb1: case 0xb2:
        return false;
    default:
        return true;
    }
}

void Play::playSong(uint8_t n)
{
    // 1000:8722: a track of the CD (bit 7 of its byte; bit 6 to repeat)
    if (n == 0xff || n > 0x21 || w(0xcc00) == 0)
        return;
    setB(0xf26c, n);
    const uint8_t code = b(uint16_t(kSongs + n));
    if ((code & 0x80) && w(0xcce2) != 0)
        return;
    if (!(code & 0x80) && w(0xcce2) != 0)
        return;
    if (onSong)
        onSong(code & 0x3f, (code & 0x80) != 0, (code & 0x40) != 0);
}

// ---------------------------------------------------------------- the ends

bool Play::levelEnds()
{
    // 1000:0f36 (carry): the exit taken, once its music is over
    const uint16_t ax = w(0xcd98);
    if (ax == 0)
        return false;
    const uint8_t level = b(ram::kLevel);
    if (level == 6 || level == 0xc)
        return true;
    if (level == 0xe) {
        if (onCdStop)
            onCdStop();
        return true;
    }
    if (ax == 0xffff) {
        setW(0xcd98, 0xfffe);
        setB(0xf26e, 0xff);
        song(0xe, 0);
        return false;
    }
    return musicDone();
}

void Play::demoKey()
{
    // 1000:5709 and 1000:9ac0: in the demo, a key ends it (1000:a123
    // reads the keys again: the recorded ones are used up)
    if (w(0xcd1c) == 0 || w(0xcd1e) != 0 || b(0xf227) != 0)
        return;
    const uint8_t now = b(0xe6c2);
    setB(0xe6c2, 0);
    const uint8_t last = b(0xe6be);
    setB(0xe6be, now);
    setB(0xe6bf, last);
    const uint8_t pressed = uint8_t((last ^ now) & now);
    const uint8_t released = uint8_t((last ^ now) & ~now);
    setB(0xe6c0, pressed);
    setB(0xe6c1, released);
    if ((pressed | released) != 0 || (anyKey && anyKey())) {
        setB(0xf2cb, 0xff);
        setW(0xcd1c, 0xffff);
    }
}

// ---------------------------------------------------------------- rooms

void Play::roomChange()
{
    // 1000:2a72: the kid out of the room's edges into the next; the guard
    // fighting him follows
    setB(0xf260, 0);
    setB(0xf21c, 0);
    uint16_t si = ram::kKid;
    framePlace(si);
    frameBox(si);
    leaveRoom(si);
    if (b(0xf260) == 0)
        return;
    setB(0xf21c, 2);
    setW(uint16_t(si + 0x1c), b(ram::kRoom));
    si = ram::kGuard;
    if ((b(uint16_t(si + 3)) & 0x7f) == 0x56)
        return;
    bool follows = false;
    if (b(uint16_t(si + 0x25)) != 0 && b(uint16_t(si + 0x23)) == 2
        && b(uint16_t(0xe74a + w(uint16_t(ram::kKid + 0x1c)))) >= 0x1e) {
        switch (b(0xf260)) {
        case 1: follows = sw(uint16_t(si + 4)) <= 0x20; break;
        case 2: follows = sw(uint16_t(si + 4)) >= 0x80; break;
        case 3: follows = int8_t(b(uint16_t(si + 0x1b))) < 1; break;
        default: follows = int8_t(b(uint16_t(si + 0x1b))) >= 4; break;
        }
    }
    if (!follows) {
        storeGuard(si);
        return;
    }
    setB(uint16_t(0xe74a + w(uint16_t(ram::kKid + 0x1c))), 0xff);
    setB(uint16_t(0xe74a + w(uint16_t(si + 0x1c))), 0xff);
    const uint16_t room = w(uint16_t(si + 0x1c));
    switch (b(0xf260)) {
    case 1:
        setW(uint16_t(si + 0x1c), uint16_t(int16_t(int8_t(roomLink(room, 0)))));
        setW(uint16_t(si + 4), uint16_t(w(uint16_t(si + 4)) + 0xa0));
        setB(uint16_t(si + 0x1a), uint8_t(b(uint16_t(si + 0x1a)) + 0xa));
        break;
    case 2:
        setW(uint16_t(si + 0x1c), uint16_t(int16_t(int8_t(roomLink(room, 1)))));
        setW(uint16_t(si + 4), uint16_t(w(uint16_t(si + 4)) - 0xa0));
        setB(uint16_t(si + 0x1a), uint8_t(b(uint16_t(si + 0x1a)) - 0xa));
        break;
    case 3:
        setW(uint16_t(si + 0x1c), uint16_t(int16_t(int8_t(roomLink(room, 2)))));
        setW(uint16_t(si + 6), uint16_t(w(uint16_t(si + 6)) + 0xc0));
        setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) + 3));
        break;
    default:
        setW(uint16_t(si + 0x1c), uint16_t(int16_t(int8_t(roomLink(room, 3)))));
        setW(uint16_t(si + 6), uint16_t(w(uint16_t(si + 6)) - 0xc0));
        setB(uint16_t(si + 0x1b), uint8_t(b(uint16_t(si + 0x1b)) - 3));
        break;
    }
}

uint8_t Play::roomLink(int room, int side)
{
    // 1000:469b, 46af, 46c3, 46d7: the room to the left, right, above, below
    return uint8_t(mapByte(levelMap::kLinks + room * 4 + side) - 1);
}

void Play::leaveRoom(uint16_t si)
{
    // 1000:2b69: past an edge (by his box, or his y)
    const uint8_t action = b(uint16_t(si + 1));
    const uint8_t frame = b(uint16_t(si + 2));
    const uint16_t y = w(uint16_t(si + 6));
    if (frame == 0)
        return;
    if (action == 7)
        return;
    const bool climbing = action >= 3 && action < 6;
    if (!climbing && (y < 0xa || y >= 0xfff0)) {
        goUp(si);
        return;
    }
    if (int16_t(y) >= 0xe0) {
        if (b(ram::kLevel) == 6 && b(ram::kRoom) == 0)
            return;
        goDown(si);
        return;
    }
    const bool keepsIn = (frame >= 0xa6 && frame < 0xa9) || (frame >= 0x96 && frame < 0xa3)
                         || (frame >= 0x87 && frame < 0x96) || (frame >= 0x6e && frame < 0x78);
    if (frame != 0x9e && keepsIn)
        return;
    if (!(b(uint16_t(si + 3)) & 0x80)) {
        const int16_t left = sw(0xf05c);
        if (left <= 0x2c) {
            checkpoint(si);
            goLeft(si);
        } else if (left >= 0xd4) {
            level12Floor();
            goRight(si);
        }
        return;
    }
    const uint8_t kind = uint8_t(tileAt(w(uint16_t(si + 0x1c)), 9, int8_t(b(uint16_t(si + 0x1b))) - 1)) >> 3;
    const int16_t right = sw(0xf05e);
    if (kind != 0x10 && right >= 0xd4) {
        level12Floor();
        goRight(si);
    } else if (right <= 0x2f) {
        checkpoint(si);
        goLeft(si);
    }
}

void Play::checkpoint(uint16_t si)
{
    // 1000:2c2a: level 3's checkpoint; the first time, in the game, the
    // keys so far kept apart (the level's replay goes on from them)
    if (b(ram::kLevel) != 3 || b(ram::kRoom) != 6)
        return;
    if (b(0xf216) == 0 && w(0xcd24) == 0)
        copyKeys(0, 0x2000);
    setB(0xf216, 1);
    setB(0xcd29, b(uint16_t(si + 0x24)));
}

void Play::level12Floor()
{
    // 1000:2c55: level 12's hidden floor appears, once
    if (b(0xf224) != 0 || b(ram::kLevel) != 0xc || b(ram::kRoom) != 0x11)
        return;
    tileAt(0xe, 1, 0);
    ++mapByte(levelMap::kTiles + w(ram::kLookIndex));
    setB(0xf224, 0xff);
}

void Play::roomObjects()
{
    // 1000:3f38: the new room's objects and flames
    if (b(0xf260) == 0)
        return;
    dropObjects();
    addObjects();
    looseFloorsShake();
    setW(ram::kFlameCount, 0);
    const uint8_t room = b(ram::kRoom);
    if (room >= 0x18)
        return;
    uint16_t di = ram::kFlames;
    int dx = 0x1d;
    for (int row = 2; row >= 0; --row) {
        for (int column = 9; column >= 0; --column) {
            if (tileAt(room, column, row) & 4) {
                setB(di, uint8_t(dx));
                setB(uint16_t(di + 1), random() & 0xf);
                di = uint16_t(di + 2);
                setW(ram::kFlameCount, uint16_t(w(ram::kFlameCount) + 1));
            }
            --dx;
        }
    }
    // (the loop leaves the place looked at before the room's corner)
    setW(ram::kLookColumn, 0xffff);
    setW(ram::kLookRow, 0xffff);
}

void Play::dropObjects()
{
    // 1000:3f97: the objects at rest out of sight are dropped
    int cx = w(ram::kObjectCount);
    uint16_t si = ram::kObjects;
    while (cx > 0) {
        if (b(si) == 0) {
            si = uint16_t(si + ram::kObjectSize);
            continue;
        }
        bool keep = b(uint16_t(si + 4)) != 0;
        const uint8_t room = b(uint16_t(si + 1));
        if (!keep) {
            if (room == b(ram::kRoom))
                keep = true;
            else if (room == b(ram::kRoomAbove))
                keep = b(uint16_t(si + 3)) == 2;
            else if (room == b(ram::kRoomLeft))
                keep = b(uint16_t(si + 2)) == 9;
        }
        if (!keep) {
            setB(si, 0);
            setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) - 1));
        }
        si = uint16_t(si + ram::kObjectSize);
        --cx;
    }
}

void Play::addObjects()
{
    // 1000:3fe2: an object for each tile seen (the room, the bottom row
    // above, the last column to the left)
    setB(0xf267, 0);
    const uint8_t room = b(ram::kRoom);
    for (int row = 2; row >= 0; --row)
        addRowObjects(room, row);
    addRowObjects(b(ram::kRoomAbove), 2);
    const uint8_t left = b(ram::kRoomLeft);
    if (left >= 0x18)
        return;
    for (int row = 2; row >= 0; --row) {
        const uint8_t kind = uint8_t(tileAt(left, 9, row)) >> 3;
        if (kind != 0)
            addObject(kind);
    }
}

void Play::addRowObjects(uint8_t room, int row)
{
    // 1000:400f
    if (room >= 0x18)
        return;
    for (int column = 9; column >= 0; --column) {
        const uint8_t kind = uint8_t(tileAt(room, column, row)) >> 3;
        if (kind != 0)
            addObject(kind);
    }
}

void Play::addObject(uint8_t al)
{
    // 1000:4061: unless it is there already (a loose floor at rest is
    // made again)
    if (al == 0x10)
        return;
    uint16_t bx = 0;
    int cx = w(ram::kObjectCount);
    uint16_t si = ram::kObjects;
    while (cx > 0) {
        if (b(si) == 0) {
            if (bx == 0)
                bx = si;
            si = uint16_t(si + ram::kObjectSize);
            continue;
        }
        if (b(si) == al && b(uint16_t(si + 1)) == uint8_t(w(ram::kLookRoom)) && b(uint16_t(si + 2)) == w(ram::kLookColumn)
            && b(uint16_t(si + 3)) == w(ram::kLookRow)) {
            if (al != 1)
                return;
            if (b(uint16_t(si + 4)) == 0) {
                bx = si;
                setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) - 1));
                break;
            }
            if (b(uint16_t(si + 5)) != 0)
                return;
        }
        si = uint16_t(si + ram::kObjectSize);
        --cx;
    }
    if (bx != 0)
        si = bx;
    setB(si, al);
    setW(ram::kObjectCount, uint16_t(w(ram::kObjectCount) + 1));
    if (al == 0x11) {
        setB(uint16_t(si + 5), b(0xf267));
        setB(0xf267, uint8_t(b(0xf267) + 4));
    }
    setB(uint16_t(si + 1), uint8_t(w(ram::kLookRoom)));
    setB(uint16_t(si + 2), uint8_t(w(ram::kLookColumn)));
    setW(uint16_t(si + 8), uint16_t(w(ram::kLookColumn) * 16 + 8));
    setB(uint16_t(si + 3), uint8_t(w(ram::kLookRow)));
    setW(uint16_t(si + 0xa), uint16_t(rowBottom(w(ram::kLookRow) + 1)));
    setB(uint16_t(si + 4), 0);
    setB(uint16_t(si + 6), 0);
}

void Play::looseFloorsShake()
{
    // 1000:482f: level 13's floors that fall on their own (Jaffar's rooms)
    if (b(ram::kLevel) != 0xd)
        return;
    const uint8_t room = b(ram::kRoom);
    if (room != 0x16 && room != 0xf)
        return;
    const uint8_t above = b(ram::kRoomAbove);
    for (int column = 7; column >= 2; --column) {
        if ((uint8_t(tileAt(above, column, 2)) >> 3) != 1)
            continue;
        const uint8_t ah = uint8_t((random2() & 0xf) + 0xa);
        uint16_t bx;
        int cx;
        if (!findObject(1, bx, cx))
            continue;
        if (b(uint16_t(bx + 4)) != 0 && !findNextObject(1, bx, cx))
            continue;
        setB(uint16_t(bx + 4), 1);
        setB(uint16_t(bx + 5), ah);
    }
}

void Play::guardComesIn()
{
    // 1000:2cc4
    if (b(0xf260) == 0)
        return;
    startSlicers(ram::kKid);
    guardEnters();
}

} // namespace pop1towns
