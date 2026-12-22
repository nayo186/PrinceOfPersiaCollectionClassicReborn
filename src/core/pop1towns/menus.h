#pragma once

// The FM Towns game's menus, as SUBPROG.COM has them. The title's (function
// 1, 2810:146a) over MOYOU.DAT: start the game (with the user disk in the
// drive), load a saved game, make the user disk (not ours), the player's
// name, watch a level's best time again (its recorded keys), back to the
// demo. The game's (function 0, 2810:03f5), over the level: save the game, the best
// times, the name, the speeds when moving and fighting, the screen blank
// between rooms, quit the game, go on. In both, ours (not the original's):
// the options (the sound's volumes, the full screen) and back to the
// launcher (or the program's end).
// Drawn with core/pop1towns/menuWindow; the user disk is
// core/pop1towns/userDisk. Its code waits in loops: it runs as the
// window's util::BlockingTask. What it leaves in MAIN.COM's memory (the
// level, the lives, the time, 0xcd24 the keys' record or replay, 0xf2cb
// back to the demo) is what MAIN.COM goes on with.

#include <array>
#include <cstdint>
#include <functional>
#include <string>

#include "core/pop1towns/menuWindow.h"
#include "core/pop1towns/playRam.h"
#include "core/pop1towns/translation.h"
#include "core/pop1towns/userDisk.h"
#include "platform/rgbFrame.h"

namespace pop1towns {

class Menus {
public:
    // Not the original's: our options, changed in our windows
    struct Options {
        int musicVolume = 100;    // 0 to 100 %, in tens
        int effectsVolume = 100;
        bool fullscreen = false;
        bool softFilter = false;    // enlarged smoothly
        int fps = 0;                // 0 the original's; 30, 60 or 120: the people slid between steps
        // The keys (SDL's scancodes) of up, down, left, right and the action
        std::array<int, 5> keys = defaultKeys();
        // The pad's buttons (platform::PadButton) of the action, the jump
        // and the game's menu
        std::array<int, 3> padButtons = defaultPadButtons();
    };
    // The keys and buttons as at first: the arrows and Space; A, B and Start
    static std::array<int, 5> defaultKeys();
    static std::array<int, 3> defaultPadButtons();

    Menus(PlayRam& ram, MenuWindow& window, UserDisk& disk) : ram_(ram), window_(window), disk_(disk) {}

    // 2810:591d: a song of the game's table
    std::function<void(int)> onSong;
    // 2810:59c4: the FM chip's song faded out at that speed
    std::function<void(int)> onFade;
    // A line for the play log
    std::function<void(const std::string&)> onLog;
    // Not the original's: an option changed (a volume as soon as it does)
    std::function<void()> onOptions;
    // Not the original's: back to the launcher (or the program's end)
    // chosen in the game's menu
    std::function<void()> onLeave;
    // Our options as they are
    Options options;

    // 2810:146a: the title's menu, until the game starts (0xf2cb 0) or
    // the demo comes back (0xf2cb 0xff)
    void title();
    // 2810:03f5: the game's menu, until the game goes on (0xf2cb 0) or is
    // quit (0xf2cb 0xff)
    void game();
    // 2810:1ac3: after a level, its time kept as its best (levels 12 to 14
    // together) with the player's name and its keys, if better than the
    // one on the user disk; nothing in a replay
    void bestTime();
    // 2810:1820: in a replay, after a level, the next level's keys read
    // from the user disk; false if it has none (the replay over)
    bool nextReplay();
    // The first sector of a user disk just made (2810:1902) given to the
    // user disk: a disk without its file is one
    void prepareDisk();
    // Not the original's: the title's menu without "make the user disk",
    // with our "options" before "back to the demo" and our last item (back
    // to the launcher); the game's menu with "options" after the screen
    // blank's and the same last item; our windows' texts (after the
    // translation is given to the window)
    void prepareMenus(const OwnMenuTexts& texts);
    // The title's menu waits for its item (not in one of its windows)
    bool atTop() const { return atTop_; }
    // Not the original's: a new key (1) or pad's button (2) is waited for
    // in the controls' windows (0 none): what is pressed goes to control()
    int waitingControl() const { return waiting_; }
    // The key (its scancode) or the pad's button (PadButton) pressed; -1
    // to give up (Esc)
    void control(int code) { controlGot_ = code; }
    // Not the original's: the pad's picture with its lines over the screen
    // while the pad's window is open (nullptr if it is not), made again
    // when the line chosen changes; its version tells when it is new
    const platform::RgbFrame* overlay();
    int overlayVersion() const { return overlayVersion_; }

private:
    enum class Disk { Cancelled, UserDisk, OtherDisk };
    // 2810:09cc: the user disk in its drive (`anyDisk`: a disk that is not
    // the game's will do, the caller says what then)
    Disk checkDisk(bool anyDisk);
    // 2810:09e9: its first sector read (0xf400) and recognised; false
    // after the message to put it in
    bool readHeader(bool anyDisk, bool& userDisk);
    // 2810:0a44: "put the user disk in drive 0"
    void askForDisk();
    // 2810:1a3f: "start the game": true to start
    bool startItem();
    // 2810:05f4 with 1: a saved game loaded; true to start
    bool loadItem();
    // 2810:05f4 with 0: the game saved in one of the ten places
    void saveItem();
    // 2810:1d3b: the disk the game started with (or the player agrees to
    // write over another): true to go on
    bool sameDisk();
    // 2810:0743: the game put in place `place` (what was there kept)
    void putSave(int place);
    // 2810:07be: what was there put back
    void undoSave();
    // 2810:07ee: "is that right?", then the first sector and the place's
    // keys written; false if not
    bool writeSave(int place);
    // 2810:04f0, 2810:0572: a speed (the word at `variable`, 1 to 9) set
    // with the arrows in its window, its digit at `digit` of the page
    void speed(uint16_t variable, int left, int top, int right, int bottom, uint16_t text, uint16_t digit);
    // 2810:0c07: the screen blank while a new room is drawn (0xcd0e), on
    // or off
    void screenBlank();
    // 2810:0fd1: "quit the game?": true for yes (0xf2cb 0xff)
    bool quit();
    // 2810:0fd1's question alone: true for yes
    bool askQuit();
    // Not the original's: our options' window (sound, video, controls), its top at
    // `top` (its windows below it)
    void optionsWindow(int top);
    // Not the original's: menu `text`'s lines with "options" put in as line
    // `at` and `leave` at the end
    void addItems(uint16_t text, int at, const OwnMenuTexts& texts);
    // Not the original's: the volumes' window: one chosen, then changed
    // with the arrows (heard at once; A keeps it, B puts it back)
    void soundWindow();
    // Not the original's: the video's window: the full screen and the soft
    // filter, each turned on or off with A, and the pictures a second
    // (ORIGINAL, 30, 60, 120, the next one with A)
    void videoWindow();
    // Not the original's: the controls' window (the keyboard, the pad)
    void controlsWindow();
    // Not the original's: the keyboard's keys: a line chosen, then the
    // next key pressed is its (within 3 seconds; the one that had it takes
    // the line's old one); and back to the first ones
    void keyboardWindow();
    // Not the original's: the pad's buttons, as the keys, with the pad's
    // picture beside them and lines to the buttons
    void padWindow();
    // The next key or button (`kind` 1 or 2) waited for on line `line`
    // (its value `cells` wide, at byte `column` of the page if not 0), the
    // seconds left shown; -1 if none came or Esc was pressed
    int waitControl(int kind, int line, int cells, int column);
    // A pad's button's name (FONT.DAT's letters)
    static const char* padButtonName(int button);
    // A key's name in FONT.DAT's letters, at most `cells` long
    static std::string keyText(int scancode, int cells);
    // One of our windows at (left, top) with its text at `text`, as wide as
    // its text and `values` bytes more for the values at the right
    void openOwn(int left, int top, uint16_t text, int values);
    // Value `text` (FONT.DAT's letters) at the right of line `line` of
    // the window open, in a place `cells` letters wide (right-aligned)
    void showValue(int line, const char* text, int cells);
    // The same at byte `column` of the page, left-aligned
    void showValueAt(int line, int column, const char* text, int cells);
    // 2810:08c1: the list of the ten saved games
    void listSaves();
    // 2810:0942: a saved game's line, at 0xf28b
    void saveLine(uint16_t si);
    // 2810:0874: "is that right?": true for yes
    bool confirm();
    // 2810:0688: false (the item greyed) if place `place` is empty
    bool savedThere(int place);
    // 2810:06cb: the saved game at `place` taken (its level, lives, time,
    // speeds and its keys); false if it cannot be
    bool loadSave(int place);
    // 2810:083a, 2810:0835: the read or write error's message (or the
    // disk asked for), a key waited
    void diskError(uint8_t error, uint16_t text);
    // 2810:0cab: the player's name typed
    void typeName();
    void showName();                           // 2810:0d4c
    void showTyped();                          // 2810:0d91
    void cursor(int at);                       // 2810:0dae
    uint16_t typedPlace() const;               // 2810:0de2
    // 2810:0e9c: the best times of the levels (`choose`: one chosen for
    // its replay, its number, -1 if none; else a key waited)
    int bestTimes(bool choose);
    void bestTimeLine(int count, uint16_t si);  // 2810:0f0e
    // 2810:1563: level `level`'s replay set (0xcd24 1 to 3 by its parts);
    // true if it has one
    bool replayOf(int level);
    // 2810:15d3: its recorded keys read; false after the error's message
    bool readReplay(int level);
    // 2810:1aa9: the disk's name and best times kept in SUBPROG.COM
    void keepHeader();
    // 2810:1549: to the game: the pages cleared
    void toGame();
    // 2810:1bbc: the level's keys written on its track (and the parts
    // after level 3's checkpoint, or of levels 12 to 14, on 0xc to 0xf)
    uint8_t writeRecord(int level);
    // A track (8 KB) or more read into the keys' segments (0xcc10 at 0)
    uint8_t readTracks(int track, int sectors, size_t to);
    uint16_t putRam(uint16_t di, uint8_t value)
    {
        ram_.setB(di, value);
        return uint16_t(di + 1);
    }

    PlayRam& ram_;
    MenuWindow& window_;
    UserDisk& disk_;
    bool atTop_ = false;
    int optionsTop_ = 0;        // our options' window's top
    int waiting_ = 0;           // waitingControl()
    int controlGot_ = -1;
    // The pad's window: open, its place, where its values end (bytes)
    bool padOpen_ = false;
    int padTop_ = 0;
    int padValuesEnd_ = 0;
    int overlayChoice_ = -1;
    int overlayVersion_ = 0;
    platform::RgbFrame overlay_;
    // 2810:0743's: what the place held before (0xf236-0xf245, cs:07e9-07ed)
    uint16_t savedAt_ = 0;
    uint8_t savedBefore_[8] = {};
    uint8_t nameBefore_[8] = {};
    uint16_t timeAt_ = 0;
    uint8_t timeBefore_[3] = {};
};

} // namespace pop1towns
