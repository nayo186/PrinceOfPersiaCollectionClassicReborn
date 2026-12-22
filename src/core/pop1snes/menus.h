#pragma once

// The ROM's windows and menus: boxes of letters drawn on BG3's map (7e:e000,
// 00:8a03-00:8de4), and the screens made of them: the title's menu (00:9148:
// game start, continue, training, best time, option), the menu Select opens
// in a level (00:8f0a, with the level and the time left), the password's
// entry (02:d1f6) and its window (02:dd39), the best times (02:d5fd), the
// options (ours, optionsMenu, in place of the ROM's 02:ddfd), the window at a
// level's end (02:dc58: its time and the next one's password) and the sound
// test (02:e840: Start and Select during the pause).
//
// The ROM runs them as loops waiting for buttons; here one runs at a time
// (a stack of them: a screen opened from another), a frame each tick().

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/pop1snes/console.h"
#include "platform/gamepad.h"
#include "platform/rgbFrame.h"
#include "platform/window.h"

namespace pop1snes {

// Ours: what our options (optionsMenu) change; the program keeps them with
// its options
struct MenuSettings {
    bool fullscreen = false;
    bool crtFilter = false;
    int pictureFilter = 0;      // util::PictureFilter
    int fps = 0;                // 0 the original's; 30, 60 or 120: the people moved smooth
    bool outline = true;        // a black edge around the letters over the scenes
    int music = 100;            // 0-100 %
    int effects = 100;
    // The key of each of the console's buttons (platform::setConsoleKeys)
    // and the console's button each of the pad's gives
    // (platform::setPadConsoleButtons)
    std::array<int, platform::kConsoleButtons> keys = platform::defaultConsoleKeys();
    std::array<int, platform::kPadConsoleButtons> pad = platform::defaultPadConsoleButtons();
};

class Menus {
public:
    explicit Menus(Console& console) : console_(console) {}
    ~Menus();

    // 00:8055, 00:aa09, 02:dd91: at power on: the password's letters blank,
    // the buttons' actions, and, unless the memory kept holds a good
    // password (kept by the program between runs), the options and best
    // times cleared and the password of level 1
    void powerOn();

    // 00:9148: the title's menu; when it is done, $0579 holds the level to
    // start (0 a new game, 0x16 the training, 0xfd the password's). Ours: a
    // last line, LAUNCHER (or QUIT), as in Select's menu, ends the game
    void titleMenu();
    // 00:8f0a: Select's menu in a level ($0579 0xfe once the game is ended)
    void selectMenu();
    // 02:dc58 (01:fa04): the level's time and the next level's password
    void clearWindow();
    // 02:e840: the sound test (Start and Select during the pause)
    void soundTest();
    // 02:e51d: the test mode's menu (the same, once the test mode is on:
    // $106f 2): level select, sound select, one more life point
    void testMenu();

    // A menu runs: the game waits
    bool active() const { return !stack_.empty() || releaseWait_; }
    // One frame: the pad held, and the buttons pressed this frame
    void tick(uint16_t held, uint16_t pressed);

    // 02:d836: the level's time ($054b) as its best time, if better
    void recordBestTime();
    // 02:d894: the password of the level $0579 (7 letters)
    std::string password();
    // 02:da5d: the letters of $0e4d checked; true: their level, strength
    // and time in $0e5d-$0e63
    bool readPassword();
    // 02:d7e5 (01:ed59): a game started from the password read
    void startFromPassword();

    // The memory the console keeps while switched on, kept between runs:
    // the buttons' actions and the repeat ($0e1d-$0e24), the sound, the best
    // times and the last password ($106e-$10c8)
    std::vector<uint8_t> keptMemory();
    void setKeptMemory(const std::vector<uint8_t>& bytes);

    // --- What the screens are made of ---------------------------------------

    // A screen: opened, then a key at a time until it is done
    struct Screen {
        explicit Screen(Menus& menus) : m(menus) {}
        virtual ~Screen() = default;
        virtual void open() = 0;
        virtual void key(int code) = 0;     // keyOf's code of a button pressed
        virtual void resume(int) {}         // a screen opened by this one done
        virtual void frame() {}             // every frame it is on top
        // Ours: the key (its scancode) or the pad's button (PadButton) it
        // waited for (waitingControl), or -1: none came
        virtual void control(bool, int) {}
        // Ours: a click of the mouse on the screen's tile at this column
        // and row (as when shown the right way up): a line chosen
        virtual void click(int, int) {}
        Menus& m;
    };
    void push(std::unique_ptr<Screen> screen);
    void finish(int result = 0);    // the screen on top done
    void waitRelease() { releaseWait_ = true; }   // 00:8edc

    uint8_t& at(uint32_t address) { return *console_.ram(address); }
    Console& console() { return console_; }

    // 00:8a27 / 00:8a03: BG3's map kept (at 7e:f800) / put back
    void keepMap();
    void restoreMap();
    // 00:8a4b (00:8a76 with `keep`: the map kept first): a window at x, y,
    // width and height in tiles
    void openWindow(int x, int y, int width, int height, bool keep);
    // 00:8cb4: text written in the window (0 its end, 1 x y a place, 2/3
    // the letters plain or other, 0x0d the next line)
    void print(const std::vector<uint8_t>& text);
    void printRom(uint32_t address);
    // Ours: a window's text in the translation (`key`): its lines one a
    // row from the window's first ('|' between them), "[n]" going to
    // column n; an empty line leaves that row as it is. Its widest line's
    // end (0: the file has none); and each of its lines written over its
    // row (blanked first), true if there was one
    int translationWidth(const std::string& key);
    bool printOver(const std::string& key);
    void printLines(const std::string& text);   // the same with a text of that kind
    // A window as openWindow, widened to `textWidth` letters inside if it
    // needs (then moved left if it would go past the screen's right side);
    // its x
    int openWide(int x, int y, int width, int height, bool keep, int textWidth);
    // [01 col row letter 00]: a letter at a place (the cursor 0x7f, or blank)
    void mark(int column, int row, int letter);
    // 00:8c23: the map to video memory; 00:8c1f: put back, then sent
    void sendMap();
    void closeWindow();
    // 00:92d7: the button pressed as the menus' key (1 right, 2 left, 3
    // down, 4 up, 5 Start, 6 Select, 7 Y, 8 B, 9 A, 0x0a X, 0x0b L, 0x0c R)
    static int keyOf(uint16_t pressed);
    // 00:92a4, 00:92b5, 00:92c6: the menus' sounds (opened, closed, moved)
    void soundOpen() { console_.sound.effect(0x1d, 6); }
    void soundClose() { console_.sound.effect(0x1e, 7); }
    void soundMove() { console_.sound.effect(0x1c, 7); }
    // 02:e309: the minutes and seconds left ("119:49")
    std::vector<uint8_t> timeText();
    // 02:dcbe / 02:d68f: a count of the level's time as "mmm:ss"
    static std::vector<uint8_t> clockText(int count);

    int style = 0;      // $0210: 0 the levels' frame, else the menus'
    int cursor = 0;     // $0855

    // Ours, for our options: their values, true once one changed (the
    // program takes it back to false); true once the menus' last line
    // (ours: LAUNCHER, or QUIT) was chosen; and how they are written
    MenuSettings ours;
    bool oursChanged = false;
    bool exitChosen = false;
    bool fromLauncher = false;   // LAUNCHER, not QUIT
    // Ours: a screen waits for a key (1) or a pad's button (2), which the
    // program gives it (giveControl) instead of the console's buttons
    int waitingControl = 0;
    void giveControl(bool pad, int code);
    // Ours: a click of the mouse at this pixel of the screen, for the
    // screen on top (as in the DOS version's menu: a line chosen)
    void click(int x, int y);
    // Ours: our options are open (in them the keys and the pad are read as
    // at first, so that what they change never locks them)
    bool oursOpen = false;
    // Ours: a picture over the screen, finer than its pixels (the pad's,
    // platform::setFrameOverlay), while overlayShown; its version changes
    // with its pixels
    platform::RgbFrame overlay;
    int overlayVersion = 0;
    bool overlayShown = false;

private:
    void minutesLeft();   // 01:e93b

    Console& console_;
    std::vector<std::unique_ptr<Screen>> stack_, done_;
    bool releaseWait_ = false;
    int left_ = 0, top_ = 0, right_ = 0x20, bottom_ = 0x1c;   // $0846-$0849
    int column_ = 0, row_ = 0;    // $084a, $084b: where the text goes on
    bool otherLetters_ = false;   // $0854
};

} // namespace pop1snes
