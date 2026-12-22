// The FM Towns game's menus (see menus.h)

#include "core/pop1towns/menus.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

#include "platform/gamepad.h"
#include "platform/padPicture.h"
#include "platform/window.h"

namespace pop1towns {

namespace {
// SUBPROG.COM's texts and data
constexpr uint16_t kTitleText = 0x1711;     // start, load, make the disk, name, replay, demo
constexpr int kMakeDiskItem = 2;             // its line left out (ours)
// Not the original's: the title's items as we show them, the original's
// number of each (its "make the user disk" left out) or ours
constexpr int kOptionsChoice = 100;
constexpr int kLeaveChoice = 101;
constexpr int kTitleItems[] = {0, 1, 3, 4, kOptionsChoice, 5, kLeaveChoice};
constexpr int kTitleOptionsLine = 4;
constexpr int kItemRows = 0x14;              // a line of a window
constexpr uint16_t kGameText = 0x048d;      // save, best times, name, speeds, screen, quit, go on
constexpr int kGameItems = 10;               // with our "options" and "back to the launcher"
constexpr int kOptionsItem = 6;              // after the screen blank's (ours)
constexpr int kGoOnItem = 8;
// Our windows' texts, given to the window as translations at places past
// SUBPROG.COM's end
constexpr uint16_t kOptionListText = 0xff00;  // sound, video
constexpr uint16_t kSoundText = 0xff01;       // music's volume, effects' volume
constexpr uint16_t kVideoText = 0xff02;       // full screen, soft filter, FPS
constexpr uint16_t kControlsText = 0xff03;    // keyboard, pad
constexpr uint16_t kKeysText = 0xff04;        // up, down, left, right, action, restore
constexpr uint16_t kPadText = 0xff05;         // action, jump, menu, restore
// The pad's window: its top, left and right (bytes); the picture's colours
// as the windows' (their gold frame, a blue darker than theirs) and its
// lines' (the one chosen white)
constexpr int kPadTop = 0x70, kPadLeft = 4, kPadRight = 0x4c, kPadRows = 0xb8;
constexpr uint32_t kPadOutline = 0xDDDD00, kPadInside = 0x000060;
constexpr uint32_t kPadLine = 0xFF8888CCu, kPadLineChosen = 0xFFEEEEEEu;
constexpr int kOverlayScale = 2;   // the overlay's pixels in each of the screen's
constexpr int kWaitFrames = 3 * 60;
constexpr int kLineBytes = 0x14 * 80;         // a line of a window on the page
constexpr uint16_t kNoSaveText = 0x0a75;    // "no saving in the replay"
constexpr uint16_t kMoveSpeedText = 0x055c;
constexpr uint16_t kFightSpeedText = 0x05de;
constexpr uint16_t kBlankText = 0x0c7e;     // "the screen blank between rooms: ON/OFF"
constexpr uint16_t kQuitText = 0x1024;      // "quit the game? yes / no"
constexpr uint16_t kOtherDiskText = 0x1da6; // "not the disk the game started with..."
constexpr uint16_t kNotThatDiskText = 0x18a1; // "not the disk the replay started with"
constexpr uint16_t kRecordParts = 0x1c22;   // the record's parts (0 one, 1 after the checkpoint, 2 levels 12-14)
constexpr uint16_t kMakeFirstText = 0x1a6f; // "make the user disk, then start the game"
constexpr uint16_t kNoReplayText = 0x1772;  // "there is nothing to replay"
constexpr uint16_t kReplayErrorText = 0x178c;
constexpr uint16_t kInsertText = 0x0a95;    // "put the user disk in drive 0, press a key"
constexpr uint16_t kWriteErrorText = 0x0acf;
constexpr uint16_t kReadErrorText = 0x0b00;
constexpr uint16_t kSavesText = 0x0b31;     // "save (load)": the ten places
constexpr uint16_t kSavesWord = 0x0b41;     // its word "セーブ" or "ロード"
constexpr uint16_t kLoadWord = 0x0bf9;
constexpr uint16_t kSaveWord = 0x0bff;
constexpr uint16_t kEmptySaveText = 0x0bae;
constexpr uint16_t kConfirmText = 0x0bda;   // "is that right? yes / no"
constexpr uint16_t kNameText = 0x0e37;      // "the player's name (8 letters)"
constexpr uint16_t kBestTimesText = 0x0fb1; // "level, time, player"
constexpr uint16_t kGameDiskName = 0x64e6;  // "GAME DISK"
constexpr uint16_t kUserDiskName = 0x64f0;  // "USER DISK"
constexpr uint16_t kKeptStamp = 0x65b0;     // the disk's 4 bytes at 0xf40c, kept
constexpr uint16_t kKeptTimes = 0x65b4;     // its best times (0xf480), kept
// MAIN.COM's memory
constexpr uint16_t kHeader = 0xf400;        // the user disk's first sector
constexpr uint16_t kSaves = 0xf410;         // 10 x 8 bytes: level, lives, time, speeds
constexpr uint16_t kSaveTimes = 0xf460;     // 10 x 3 bytes: the level's starting time
constexpr uint16_t kBestTimes = 0xf480;     // 12 x 16 bytes
constexpr uint16_t kLine = 0xf28b;          // a line of text made
constexpr uint16_t kTyped = 0xf27b;         // the name typed (16 bytes)
constexpr uint16_t kName = 0xcce8;          // the player's name
constexpr uint16_t kFound = 0xf2cc;         // the levels with a best time
constexpr size_t kKeysCc12 = 0x2000;        // the keys' segments 0xcc12, 0xcc14
constexpr size_t kKeysCc14 = 0x4000;
} // namespace

void Menus::title()
{
    // On the page shown, with its song
    ram_.setB(ram::kWritePage, ram_.b(ram::kShownPage));
    window_.writePage(ram_.b(ram::kWritePage));
    if (onSong)
        onSong(0x19);
    ram_.setW(0xf03c, 0);
    ram_.setW(menu::kChoice, 0);
    for (;;) {
        // 2810:1485: a new game (a saved one changes it)
        ram_.setW(0xcd24, 0);
        ram_.setB(ram::kLevel, 1);
        ram_.setB(0xe6ea, 3);
        ram_.setW(0xcd9c, 0x3c);
        ram_.setW(0xcd9e, 0);
        ram_.setW(0xcd10, 0);
        ram_.setW(0xcd12, 0);
        // Not the original's: without "make the user disk" (its third line:
        // ours is a file always in the drive, made when needed; the item
        // only erased it), with our "options" and "back to the launcher"
        // (the window as long as its lines)
        window_.open(0xa, 0x2c, 0x20, 0xa4, kTitleText);
        int item;
        atTop_ = true;
        do
            item = window_.choose(int(std::size(kTitleItems)));
        while (item < 0);
        item = kTitleItems[item];
        atTop_ = false;
        // Not the original's: the windows opened from here gone when left
        const MenuWindow::Kept kept = window_.keep();
        if (onLog)
            onLog("Title's menu: item " + std::to_string(item));
        bool start = false;
        switch (item) {
        case 0:
            start = startItem();
            break;
        case 1:
            start = loadItem();
            if (start)
                keepHeader();
            break;
        case 3:
            typeName();
            break;
        case kOptionsChoice:
            optionsWindow(0x82);
            break;
        case kLeaveChoice:
            // Ours: back to the launcher (or the program's end); no game
            // to lose here (the game's step as back to the demo)
            if (onLeave)
                onLeave();
            ram_.setB(0xf2cb, 0xff);
            return;
        case 4: {
            // 2810:14fd: a level's best time played again by its keys
            if (checkDisk(false) == Disk::Cancelled)
                break;
            keepHeader();
            const int level = bestTimes(true);
            if (level < 0)
                break;
            if (!replayOf(level)) {
                window_.open(0x1b, 0xdc, 0x35, 0xf0, kNoReplayText);
                window_.waitKey();
                break;
            }
            start = readReplay(level);
            if (start)
                keepHeader();
            break;
        }
        default:
            // 2810:1533: back to the demo (2810:1c99 asks for the game's
            // disk if the user disk's drive is the one the machine started
            // from: never with the CD)
            if (onFade)
                onFade(8);
            ram_.setB(0xf2cb, 0xff);
            return;
        }
        if (start) {
            toGame();
            return;
        }
        window_.putBack(kept);
    }
}

void Menus::game()
{
    window_.writePage(ram_.b(ram::kWritePage));
    ram_.setW(0xf03c, 0);
    ram_.setW(menu::kChoice, 0);
    for (;;) {
        ram_.setB(0xf2cb, 0);
        window_.open(0xa, 0x26, 0x18, 0xc6, kGameText);
        const int item = window_.choose(kGameItems);
        if (onLog)
            onLog("The game's menu: item " + std::to_string(item));
        // Not the original's: the windows opened from here gone when left
        const MenuWindow::Kept kept = window_.keep();
        switch (item) {
        case 0:
            saveItem();
            break;
        case 1:
            bestTimes(false);
            break;
        case 2:
            typeName();
            break;
        case 3:
            speed(0xcd08, 0x14, 0x8e, 0x2a, 0xb6, kMoveSpeedText, 0x335c);
            break;
        case 4:
            speed(0xcd0a, 0x16, 0xa8, 0x2e, 0xd0, kFightSpeedText, 0x3b80);
            break;
        case 5:
            screenBlank();
            break;
        case kOptionsItem:
            optionsWindow(0xa4);
            break;
        case 7:
            if (quit())
                return;
            break;
        case 9:
            // Ours: back to the launcher (or the program's end), asked as
            // the game's quitting
            if (askQuit()) {
                if (onLeave)
                    onLeave();
                return;
            }
            break;
        default:
            // 2810:044b: go on (B too), after two frames
            window_.lookChosen(kGoOnItem);
            window_.frame();
            window_.frame();
            return;
        }
        window_.putBack(kept);
    }
}

void Menus::saveItem()
{
    // Not in a replay
    ram_.setB(0xf233, 0);
    if (ram_.sw(0xcd24) > 0) {
        window_.open(0x18, 0x12c, 0x38, 0x140, kNoSaveText);
        window_.waitKey();
        return;
    }
    if (checkDisk(false) == Disk::Cancelled || !sameDisk())
        return;
    const uint16_t kept = ram_.w(menu::kChoice);
    ram_.setW(menu::kChoice, 0);
    for (;;) {
        listSaves();
        const int place = window_.choose(10);
        if (place < 0)
            break;
        putSave(place);
        if (writeSave(place)) {
            if (onLog)
                onLog("Saved in place " + std::to_string(place + 1));
            break;
        }
        undoSave();
    }
    ram_.setW(menu::kChoice, kept);
}

bool Menus::sameDisk()
{
    if (ram_.b(0xf233) != 0)
        return true;
    const std::vector<uint8_t>& cs = window_.subprogram();
    bool same = true;
    for (int k = 0; k < 4; ++k)
        same = same && cs[size_t(kKeptStamp + k)] == ram_.b(uint16_t(0xf40c + k));
    if (same)
        return true;
    window_.open(0x12, 0xdc, 0x3e, 0x140, kOtherDiskText);
    ram_.setW(menu::kTop, uint16_t(ram_.w(menu::kTop) + 0x3c));
    const uint16_t kept = ram_.w(menu::kChoice);
    ram_.setW(menu::kChoice, 0);
    int answer = window_.choose(2);
    ram_.setW(menu::kChoice, kept);
    if (answer < 0) {
        window_.lookChosen(1);
        answer = 1;
    }
    return answer == 0;
}

void Menus::putSave(int place)
{
    // The level and lives it started with (0xcd28), the time left, the
    // speeds; the player's name; the level's starting time
    const uint16_t di = uint16_t(kSaves + 8 * place);
    savedAt_ = di;
    for (int k = 0; k < 8; ++k) {
        savedBefore_[k] = ram_.b(uint16_t(di + k));
        nameBefore_[k] = ram_.b(uint16_t(di + 0x200 + k));
    }
    ram_.setW(di, ram_.w(0xcd28));
    ram_.setW(uint16_t(di + 2), ram_.w(0xcd9c));
    ram_.setW(uint16_t(di + 4), ram_.w(0xcd9e));
    ram_.setB(uint16_t(di + 6), ram_.b(0xcd08));
    ram_.setB(uint16_t(di + 7), ram_.b(0xcd0a));
    for (int k = 0; k < 8; ++k)
        ram_.setB(uint16_t(di + 0x200 + k), ram_.b(uint16_t(kName + k)));
    timeAt_ = uint16_t(kSaveTimes + 3 * place);
    for (int k = 0; k < 3; ++k)
        timeBefore_[k] = ram_.b(uint16_t(timeAt_ + k));
    ram_.setB(timeAt_, ram_.b(0xcd10));
    ram_.setW(uint16_t(timeAt_ + 1), ram_.w(0xcd12));
}

void Menus::undoSave()
{
    for (int k = 0; k < 8; ++k) {
        ram_.setB(uint16_t(savedAt_ + k), savedBefore_[k]);
        ram_.setB(uint16_t(savedAt_ + 0x200 + k), nameBefore_[k]);
    }
    for (int k = 0; k < 3; ++k)
        ram_.setB(uint16_t(timeAt_ + k), timeBefore_[k]);
}

bool Menus::writeSave(int place)
{
    // 2810:086b: the list again with the place chosen, "is that right?"
    listSaves();
    window_.lookChosen(ram_.w(menu::kChoice));
    if (!confirm())
        return false;
    uint8_t error = disk_.write(0, 0, 1, 1, &ram_.seg[kHeader]);
    if (error == 0) {
        const int track = 0x10 + 2 * place;
        error = disk_.write(track >> 1, track & 1, 1, 16, ram_.keys.data() + kKeysCc12);
    }
    if (error == 0)
        return true;
    diskError(error, kWriteErrorText);
    return false;
}

void Menus::speed(uint16_t variable, int left, int top, int right, int bottom, uint16_t text, uint16_t digit)
{
    window_.open(left, top, right, bottom, text);
    ram_.setB(0xe6c5, 0xff);
    const auto show = [&](int value) {
        window_.clearCell(digit);
        window_.fontLetter(digit, uint8_t('0' + value));
    };
    int dx = ram_.w(variable);
    for (;;) {
        show(dx);
        uint8_t keys;
        do
            keys = window_.pressed();
        while (keys == 0);
        while (!(keys & 0x30) && !(keys & 0xf)) {
            do
                keys = window_.pressed();
            while (keys == 0);
        }
        if (keys & 0x30) {
            if (keys & 0x10)
                ram_.setW(variable, uint16_t(dx));
            show(ram_.w(variable));
            return;
        }
        if (keys & 9) {
            dx = std::min(dx + 1, 9);
        } else {
            dx = std::max(dx - 1, 1);
        }
    }
}

void Menus::screenBlank()
{
    window_.open(0x32, 0x28, 0x4a, 0x50, kBlankText);
    // "O" then "N " or "FF"
    const auto show = [this](uint16_t on) {
        window_.clearCell(0x13a5);
        window_.fontLetter(0x13a5, on != 0 ? 'N' : 'F');
        window_.clearCell(0x13a7);
        window_.fontLetter(0x13a7, on != 0 ? ' ' : 'F');
    };
    uint16_t value = ram_.w(0xcd0e);
    for (;;) {
        show(value);
        uint8_t keys;
        do
            keys = window_.pressed();
        while (keys == 0 || !(keys & 0x3f));
        if (keys & 0x30) {
            if (keys & 0x10)
                ram_.setW(0xcd0e, value);
            show(ram_.w(0xcd0e));
            return;
        }
        value = uint16_t(~value);
    }
}

bool Menus::quit()
{
    if (!askQuit())
        return false;
    ram_.setB(0xf2cb, 0xff);
    return true;
}

bool Menus::askQuit()
{
    window_.open(0x1c, 0xfa, 0x3c, 0x136, kQuitText);
    ram_.setW(menu::kTop, uint16_t(ram_.w(menu::kTop) + 0x14));
    const uint16_t kept = ram_.w(menu::kChoice);
    ram_.setW(menu::kChoice, 0);
    const int answer = window_.choose(2);
    ram_.setW(menu::kChoice, kept);
    if (answer < 0)
        window_.lookChosen(1);
    return answer == 0;
}

// ---------------------------------------------------------------- ours

void Menus::addItems(uint16_t text, int at, const OwnMenuTexts& texts)
{
    // The menu's lines (its translation's or SUBPROG.COM's), ours put in
    std::vector<std::vector<uint8_t>> lines(1);
    for (const uint8_t c : window_.textBytes(text)) {
        if (c == 0)
            break;
        if (c == 0x0d)
            lines.emplace_back();
        else
            lines.back().push_back(c);
    }
    const auto line = [](const std::vector<uint8_t>& text) {
        std::vector<uint8_t> bytes;
        for (const uint8_t c : text) {
            if (c == 0 || c == 0x0d)
                break;
            bytes.push_back(c);
        }
        return bytes;
    };
    lines.insert(lines.begin() + std::min<size_t>(size_t(at), lines.size()), line(texts.options));
    lines.push_back(line(texts.leave));
    std::vector<uint8_t> menu;
    for (size_t k = 0; k < lines.size(); ++k) {
        if (k > 0)
            menu.push_back(0x0d);
        menu.insert(menu.end(), lines[k].begin(), lines[k].end());
    }
    menu.push_back(0);
    window_.translate(text, std::move(menu));
}

void Menus::openOwn(int left, int top, uint16_t text, int values)
{
    const int right = left + (window_.textPixels(text) + 7) / 8 + 1 + values;
    window_.open(left, top, right, top + kItemRows, text);
}

void Menus::showValue(int line, const char* text, int cells)
{
    // Its letters at the right, a byte from the window's edge
    const uint16_t di = uint16_t((ram_.w(menu::kTop) + 2) * 80 + line * kLineBytes + ram_.w(menu::kRight) - 1 -
                                 2 * cells);
    // (right-aligned: a shorter text with blanks before it)
    const int length = int(std::char_traits<char>::length(text));
    for (int k = 0; k < cells; ++k) {
        const int letter = k - (cells - length);
        window_.clearCell(uint16_t(di + 2 * k));
        window_.fontLetter(uint16_t(di + 2 * k), letter < 0 ? uint8_t(' ') : uint8_t(text[letter]));
    }
}

void Menus::optionsWindow(int top)
{
    optionsTop_ = top;
    const uint16_t kept = ram_.w(menu::kChoice);
    ram_.setW(menu::kChoice, 0);
    for (;;) {
        openOwn(0x16, top, kOptionListText, 0);
        const int item = window_.choose(3);
        if (item < 0)
            break;
        const uint16_t chosen = ram_.w(menu::kChoice);
        const MenuWindow::Kept kept = window_.keep();
        if (item == 0)
            soundWindow();
        else if (item == 1)
            videoWindow();
        else
            controlsWindow();
        window_.putBack(kept);
        ram_.setW(menu::kChoice, chosen);
    }
    ram_.setW(menu::kChoice, kept);
}

void Menus::soundWindow()
{
    int* const volumes[2] = {&options.musicVolume, &options.effectsVolume};
    const auto show = [&](int line) {
        const int tens = *volumes[line] / 10;   // 0 to 10
        const char text[2] = {tens >= 10 ? '1' : ' ', char('0' + tens % 10)};
        showValue(line, text, 2);
    };
    const auto changed = [this] {
        if (onOptions)
            onOptions();
    };
    ram_.setW(menu::kChoice, 0);
    for (;;) {
        openOwn(0x20, optionsTop_ + 0x18, kSoundText, 5);
        show(0);
        show(1);
        const int item = window_.choose(2);
        if (item < 0)
            return;
        // The volume changed with the arrows, heard at once
        const int before = *volumes[item];
        for (;;) {
            show(item);
            uint8_t keys;
            do
                keys = window_.pressed();
            while (!(keys & 0x3f));
            if (keys & 0x30) {
                if (keys & 0x20) {
                    *volumes[item] = before;
                    changed();
                }
                break;
            }
            const int value = (keys & 9) ? std::min(*volumes[item] + 10, 100) : std::max(*volumes[item] - 10, 0);
            if (value != *volumes[item]) {
                *volumes[item] = value;
                changed();
            }
        }
    }
}

std::array<int, 5> Menus::defaultKeys()
{
    // SDL's scancodes: the arrows up, down, left, right; Space
    return {82, 81, 80, 79, 44};
}

std::array<int, 3> Menus::defaultPadButtons()
{
    return {int(platform::PadButton::A), int(platform::PadButton::B), int(platform::PadButton::Start)};
}

const char* Menus::padButtonName(int button)
{
    static const char* const kNames[] = {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "BACK", "START"};
    return button >= 0 && button < int(std::size(kNames)) ? kNames[button] : "";
}

std::string Menus::keyText(int scancode, int cells)
{
    std::string text;
    for (const char c : platform::keyName(scancode))
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '.' || c == ',' || c == '/')
            text.push_back(c);
    if (int(text.size()) > cells)
        text.resize(size_t(cells));
    return text;
}

void Menus::showValueAt(int line, int column, const char* text, int cells)
{
    const uint16_t di = uint16_t((ram_.w(menu::kTop) + 2) * 80 + line * kLineBytes + column);
    const int length = int(std::char_traits<char>::length(text));
    for (int k = 0; k < cells; ++k) {
        window_.clearCell(uint16_t(di + 2 * k));
        window_.fontLetter(uint16_t(di + 2 * k), k < length ? uint8_t(text[k]) : uint8_t(' '));
    }
}

int Menus::waitControl(int kind, int line, int cells, int column)
{
    // "..." and the seconds left, blinking, until a key or button comes
    waiting_ = kind;
    controlGot_ = -2;
    int shown = -1;
    for (int left = kWaitFrames; left > 0 && controlGot_ == -2; --left) {
        const bool on = (left / 15) % 2 == 0;
        const int look = on ? (left + 59) / 60 : 0;
        if (look != shown) {
            shown = look;
            const std::string text = on ? "... " + std::to_string(look) : std::string();
            if (column != 0)
                showValueAt(line, column, text.c_str(), cells);
            else
                showValue(line, text.c_str(), cells);
        }
        window_.frame();
    }
    waiting_ = 0;
    const int got = controlGot_;
    controlGot_ = -2;
    return got >= 0 ? got : -1;
}

void Menus::controlsWindow()
{
    ram_.setW(menu::kChoice, 0);
    for (;;) {
        openOwn(0x20, optionsTop_ + 0x40, kControlsText, 0);
        const int item = window_.choose(2);
        if (item < 0)
            return;
        const uint16_t chosen = ram_.w(menu::kChoice);
        const MenuWindow::Kept kept = window_.keep();
        if (item == 0)
            keyboardWindow();
        else
            padWindow();
        window_.putBack(kept);
        ram_.setW(menu::kChoice, chosen);
    }
}

void Menus::keyboardWindow()
{
    constexpr int kCells = 11;   // "RIGHT SHIFT"
    const int width = (window_.textPixels(kKeysText) + 7) / 8 + 1 + 2 * kCells + 1;
    const int left = std::min(0x2a, 78 - width);
    ram_.setW(menu::kChoice, 0);
    for (;;) {
        openOwn(left, optionsTop_ + 0x54, kKeysText, 2 * kCells + 1);
        for (int k = 0; k < 5; ++k)
            showValue(k, keyText(options.keys[size_t(k)], kCells).c_str(), kCells);
        const int item = window_.choose(6);
        if (item < 0)
            return;
        if (item == 5) {
            options.keys = defaultKeys();
        } else {
            const int got = waitControl(1, item, kCells, 0);
            if (got < 0)
                continue;
            // The line that had it takes this one's old key
            for (int& key : options.keys)
                if (key == got)
                    key = options.keys[size_t(item)];
            options.keys[size_t(item)] = got;
        }
        if (onOptions)
            onOptions();
    }
}

void Menus::padWindow()
{
    constexpr int kCells = 5;   // "START"
    const int labels = (window_.textPixels(kPadText) + 7) / 8 + 1;
    padTop_ = kPadTop;
    padValuesEnd_ = kPadLeft + labels + 2 + 2 * kCells;
    ram_.setW(menu::kChoice, 0);
    for (;;) {
        // (open() makes it a line longer for each line past the first)
        window_.open(kPadLeft, kPadTop, kPadRight, kPadTop + kPadRows - 3 * kItemRows, kPadText);
        padOpen_ = true;
        overlayChoice_ = -1;
        for (int k = 0; k < 3; ++k)
            showValueAt(k, kPadLeft + labels + 2, padButtonName(options.padButtons[size_t(k)]), kCells);
        const int item = window_.choose(4);
        if (item < 0)
            break;
        if (item == 3) {
            options.padButtons = defaultPadButtons();
        } else {
            const int got = waitControl(2, item, kCells, kPadLeft + labels + 2);
            if (got < 0 || got >= platform::kPadConsoleButtons)
                continue;
            for (int& button : options.padButtons)
                if (button == got)
                    button = options.padButtons[size_t(item)];
            options.padButtons[size_t(item)] = got;
        }
        if (onOptions)
            onOptions();
    }
    padOpen_ = false;
}

const platform::RgbFrame* Menus::overlay()
{
    if (!padOpen_)
        return nullptr;
    const int choice = ram_.w(menu::kChoice);
    if (choice == overlayChoice_ && !overlay_.pixels.empty())
        return &overlay_;
    overlayChoice_ = choice;
    ++overlayVersion_;
    platform::RgbFrame& o = overlay_;
    o.width = kScreenWidth * kOverlayScale;
    o.height = kScreenHeight * kOverlayScale;
    o.pixels.assign(size_t(o.width) * size_t(o.height), 0);
    // The picture in the middle of the window's room right of the values
    const int pictureWidth = platform::padPictureWidth() / kOverlayScale;
    const int room = kPadRight * 8 - padValuesEnd_ * 8;
    const int pictureLeft = padValuesEnd_ * 8 + std::max(16, (room - pictureWidth) / 2);
    const int pictureTop = padTop_ + 2;
    platform::drawPadPicture(o, pictureLeft * kOverlayScale, pictureTop * kOverlayScale,
                             platform::padPictureColours(kPadOutline, kPadInside));
    // A line from each value to its button, a dot on the button
    for (int k = 0; k < 3; ++k) {
        const uint32_t colour = k == choice ? kPadLineChosen : kPadLine;
        float x = 0, y = 0;
        platform::padPicturePoint(options.padButtons[size_t(k)], x, y);
        x += float(pictureLeft * kOverlayScale);
        y += float(pictureTop * kOverlayScale);
        const float endX = float((padValuesEnd_ * 8 + 6) * kOverlayScale);
        const float endY = float((padTop_ + 2 + k * kItemRows + 8) * kOverlayScale);
        platform::drawOverlayLine(o, x, y, endX, endY, k == choice ? 3.0f : 2.2f, colour);
        platform::drawOverlayLine(o, x, y, x, y, 8.0f, colour);
    }
    return &overlay_;
}

void Menus::videoWindow()
{
    static const int kFps[] = {0, 30, 60, 120};
    const auto onOff = [](bool on) { return std::string(on ? "ON" : "OFF"); };
    ram_.setW(menu::kChoice, 0);
    for (;;) {
        openOwn(0x20, optionsTop_ + 0x2c, kVideoText, 17);
        showValue(0, onOff(options.fullscreen).c_str(), 3);
        showValue(1, onOff(options.softFilter).c_str(), 3);
        const std::string fps = options.fps == 0 ? "ORIGINAL" : std::to_string(options.fps);
        showValue(2, fps.c_str(), 8);
        const int item = window_.choose(3);
        if (item < 0)
            return;
        if (item == 0) {
            options.fullscreen = !options.fullscreen;
        } else if (item == 1) {
            options.softFilter = !options.softFilter;
        } else {
            int at = 0;
            while (at < 3 && kFps[at] != options.fps)
                ++at;
            options.fps = kFps[(at + 1) % 4];
        }
        if (onOptions)
            onOptions();
    }
}

void Menus::bestTime()
{
    ram_.setW(0xf03c, 0);
    if (ram_.sw(0xcd24) > 0)
        return;
    window_.writePage(ram_.b(ram::kShownPage));
    int level = ram_.b(ram::kLevel);
    if (level >= 0xc && level != 0xe)
        return;
    level = std::min(level, 0xc);
    std::vector<uint8_t>& cs = window_.subprogram();
    const size_t si = kKeptTimes + size_t(level - 1) * 0x10;
    const auto csw = [&cs](size_t at) { return uint16_t(cs[at] | cs[at + 1] << 8); };
    const auto setCsw = [&cs](size_t at, uint16_t value) {
        cs[at] = uint8_t(value);
        cs[at + 1] = uint8_t(value >> 8);
    };
    // The time it took: minutes and ticks (0x1e0 a minute)
    if (ram_.w(0xcd10) < ram_.w(0xcd14))
        return;
    uint16_t dx = uint16_t(ram_.w(0xcd10) - ram_.w(0xcd14));
    uint16_t ax = uint16_t(ram_.w(0xcd12) - ram_.w(0xcd16));
    if (ram_.w(0xcd12) < ram_.w(0xcd16))
        --dx;
    if (int16_t(dx) < 0)
        return;
    if (int16_t(ax) < 0)
        ax = uint16_t(ax + 0x1e0);
    if ((csw(si) | csw(si + 2)) != 0) {
        if (dx > csw(si) || (dx == csw(si) && ax >= csw(si + 2)))
            return;
    }
    setCsw(si, dx);
    setCsw(si + 2, ax);
    const uint16_t started = ram_.w(0xcd18);
    uint8_t parts = (started >> 8) != 0 ? 1 : 0;
    if ((started & 0xff) >= 0xc)
        parts = 2;
    cs[si + 0xf] = parts;
    cs[kRecordParts] = parts;
    // Its replay only if its keys were all recorded
    setCsw(si + 0xc, ram_.w(0xcd24) == 0 ? 0xffff : 0);
    cs[si + 0xe] = ram_.b(0xcd1a);
    for (int k = 0; k < 8; ++k)
        cs[si + 4 + size_t(k)] = ram_.b(uint16_t(kName + k));
    if (onLog)
        onLog("Best time of level " + std::to_string(level) + ": " + std::to_string(dx) + " minutes and " +
              std::to_string(ax) + " ticks");
    for (;;) {
        while (checkDisk(false) == Disk::Cancelled) {
        }
        if (!sameDisk()) {
            diskError(0x60, kWriteErrorText);
            continue;
        }
        for (int k = 0; k < 0xc0; ++k)
            ram_.setB(uint16_t(kBestTimes + k), cs[size_t(kKeptTimes + k)]);
        uint8_t error = writeRecord(level);
        if (error == 0)
            error = disk_.write(0, 0, 1, 1, &ram_.seg[kHeader]);
        // (2810:1c99 then asks for the user disk if the game's is in its
        // drive: never ours)
        if (error == 0)
            return;
        diskError(error, kWriteErrorText);
    }
}

uint8_t Menus::writeRecord(int level)
{
    if (ram_.keys.size() < 0x6000)
        ram_.keys.resize(0x6000);
    const auto track = [this](int number, size_t from) {
        return disk_.write(number >> 1, number & 1, 1, 8, ram_.keys.data() + from);
    };
    const int parts = window_.subprogram()[kRecordParts];
    if (parts == 0)
        return track(level, 0);
    uint8_t error = 0;
    if (level == 0xc) {
        error = track(0xf, 0);
        if (error == 0)
            error = track(0xe, kKeysCc14);
        if (error == 0)
            error = track(0xc, kKeysCc12);
        return error;
    }
    error = track(level, kKeysCc12);
    if (error == 0)
        error = track(parts + 0xc, 0);
    return error;
}

bool Menus::nextReplay()
{
    ram_.setW(0xf03c, 0);
    ram_.setB(0xf233, 0);
    ram_.setB(ram::kWritePage, ram_.b(ram::kShownPage));
    window_.writePage(ram_.b(ram::kShownPage));
    for (;;) {
        while (checkDisk(false) == Disk::Cancelled) {
        }
        const std::vector<uint8_t>& cs = window_.subprogram();
        bool same = true;
        for (int k = 0; k < 4; ++k)
            same = same && cs[size_t(kKeptStamp + k)] == ram_.b(uint16_t(0xf40c + k));
        if (ram_.b(0xf233) == 0 && !same) {
            window_.open(0x12, 0xb4, 0x3e, 0xdc, kNotThatDiskText);
            window_.waitKey();
            continue;
        }
        // The next level's replay (its slot is the level just played's
        // number)
        const uint8_t level = ram_.b(ram::kLevel);
        const bool has = replayOf(level);
        ram_.setB(ram::kLevel, level);
        if (has && !readReplay(level)) {
            window_.waitKey();
            continue;
        }
        ram_.setB(ram::kWritePage, ram_.b(ram::kWritePage) ^ 1);
        window_.writePage(ram_.b(ram::kWritePage));
        if (onLog)
            onLog(has ? "The replay goes on" : "The replay over");
        return has;
    }
}

bool Menus::startItem()
{
    // 2810:1a3f: the user disk (another disk: it is to be made first)
    const Disk disk = checkDisk(true);
    if (disk == Disk::UserDisk) {
        keepHeader();
        return true;
    }
    if (disk == Disk::OtherDisk) {
        window_.open(0xb, 0xbe, 0x45, 0xd2, kMakeFirstText);
        window_.waitKey();
    }
    return false;
}

Menus::Disk Menus::checkDisk(bool anyDisk)
{
    // 2810:1e2b: drive 0
    ram_.setB(0xf230, 0);
    for (;;) {
        bool userDisk = false;
        if (readHeader(anyDisk, userDisk))
            return userDisk ? Disk::UserDisk : Disk::OtherDisk;
        // B gives up; another key reads it again
        if (window_.waitKey() & 0x20)
            return Disk::Cancelled;
    }
}

bool Menus::readHeader(bool anyDisk, bool& userDisk)
{
    // 2810:2954: the drive ready (ours always is), then its first sector
    const uint8_t error = disk_.read(0, 0, 1, 1, &ram_.seg[kHeader]);
    if (error != 0) {
        ram_.setB(0xf232, error);
        askForDisk();
        return false;
    }
    const auto named = [this](uint16_t name) {
        for (int k = 0; k < 10; ++k)
            if (ram_.b(uint16_t(kHeader + 2 + k)) != window_.subprogram()[size_t(name + k)])
                return false;
        return true;
    };
    if (named(kGameDiskName)) {
        askForDisk();
        return false;
    }
    userDisk = named(kUserDiskName);
    if (!userDisk && !anyDisk) {
        askForDisk();
        return false;
    }
    return true;
}

void Menus::askForDisk()
{
    // (its drive's number in the text: always '0')
    window_.subprogram()[0x0ab0] = '0';
    window_.open(0xa, 0xe2, 0x46, 0xf6, kInsertText);
}

bool Menus::loadItem()
{
    // 2810:05f4 with 1 (0xf233: load, not save): the disk, the list, a
    // place with a game, "is that right?", then the game taken
    ram_.setB(0xf233, 1);
    if (checkDisk(false) == Disk::Cancelled)
        return false;
    const uint16_t kept = ram_.w(menu::kChoice);
    ram_.setW(menu::kChoice, 0);
    for (;;) {
        listSaves();
        int place;
        for (;;) {
            place = window_.choose(10);
            if (place < 0 || savedThere(place))
                break;
        }
        if (place < 0) {
            ram_.setW(menu::kChoice, kept);
            return false;
        }
        if (!confirm())
            continue;
        ram_.setW(menu::kChoice, kept);
        return loadSave(place);
    }
}

void Menus::listSaves()
{
    std::vector<uint8_t>& cs = window_.subprogram();
    const uint16_t word = ram_.b(0xf233) != 0 ? kLoadWord : kSaveWord;
    std::copy_n(cs.begin() + word, 6, cs.begin() + kSavesWord);
    window_.useVariant(kSavesText, ram_.b(0xf233) != 0 ? 1 : 0);
    window_.open(0x19, 0x3c, 0x4c, 0x12c, kSavesText);
    ram_.setW(menu::kTop, 0x64);
    for (int k = 0; k < 10; ++k) {
        const uint16_t si = uint16_t(kSaves + 8 * k);
        if (ram_.b(si) == 0) {
            ram_.setW(menu::kText, kEmptySaveText);
            window_.text();
        } else {
            saveLine(si);
            window_.textFromRam(kLine);
        }
        ram_.setW(menu::kTop, uint16_t(ram_.w(menu::kTop) + 0x14));
    }
    ram_.setW(menu::kTop, 0x64);
}

void Menus::saveLine(uint16_t si)
{
    // "    LL HH MM：SS NAME    ": level, lives, minutes and seconds left
    uint16_t di = kLine;
    for (int k = 0; k < 4; ++k)
        di = putRam(di, ' ');
    const int level = std::min<int>(ram_.b(si), 0xc);
    if (level < 10) {
        di = putRam(di, ' ');
        di = putRam(di, uint8_t('0' + level));
        di = putRam(di, ' ');
    } else {
        di = putRam(di, 0x1e);
        di = putRam(di, uint8_t('0' + level / 10));
        di = putRam(di, uint8_t('0' + level % 10));
        di = putRam(di, 0x1e);
    }
    di = putRam(di, ' ');
    const int lives = ram_.b(uint16_t(si + 1));
    if (lives < 10) {
        di = putRam(di, 0x1e);
        di = putRam(di, uint8_t('0' + lives));
        di = putRam(di, 0x1e);
    } else {
        di = putRam(di, uint8_t('0' + lives / 10));
        di = putRam(di, uint8_t('0' + lives % 10));
    }
    di = putRam(di, ' ');
    const int minutes = ram_.b(uint16_t(si + 2));
    di = putRam(di, uint8_t('0' + minutes / 10));
    di = putRam(di, uint8_t('0' + minutes % 10));
    di = putRam(di, 0x81);
    di = putRam(di, 0x46);
    const int seconds = uint8_t(ram_.w(uint16_t(si + 4)) >> 3);
    di = putRam(di, uint8_t('0' + seconds / 10));
    di = putRam(di, uint8_t('0' + seconds % 10));
    di = putRam(di, ' ');
    for (int k = 0; k < 8; ++k)
        di = putRam(di, ram_.b(uint16_t(si + 0x200 + k)));
    putRam(di, 0);
}

bool Menus::confirm()
{
    window_.open(0xe, 0xaa, 0x1c, 0xe6, kConfirmText);
    ram_.setW(menu::kTop, uint16_t(ram_.w(menu::kTop) + 0x14));
    const uint16_t kept = ram_.w(menu::kChoice);
    ram_.setW(menu::kChoice, 0);
    const int answer = window_.choose(2);
    ram_.setW(menu::kChoice, kept);
    if (answer < 0) {
        window_.lookChosen(1);
        return false;
    }
    return answer == 0;
}

bool Menus::savedThere(int place)
{
    if (ram_.b(uint16_t(kSaves + 8 * place)) != 0)
        return true;
    window_.greyItem(place);
    return false;
}

bool Menus::loadSave(int place)
{
    const uint16_t si = uint16_t(kSaves + 8 * place);
    if (ram_.b(si) == 0)
        return true;
    ram_.setB(ram::kLevel, ram_.b(si));
    ram_.setB(0xe6ea, ram_.b(uint16_t(si + 1)));
    ram_.setW(0xcd9c, ram_.w(uint16_t(si + 2)));
    ram_.setW(0xcd9e, ram_.w(uint16_t(si + 4)));
    ram_.setW(0xcd08, uint16_t(int16_t(ram_.sb(uint16_t(si + 6)))));
    ram_.setW(0xcd0a, uint16_t(int16_t(ram_.sb(uint16_t(si + 7)))));
    const uint16_t time = uint16_t(kSaveTimes + 3 * place);
    ram_.setW(0xcd10, uint16_t(int16_t(ram_.sb(time))));
    ram_.setW(0xcd12, ram_.w(uint16_t(time + 1)));
    // Its keys: two tracks from track 0x10 + 2 x place, into 0xcc12
    for (;;) {
        const uint8_t error = readTracks(0x10 + 2 * place, 16, kKeysCc12);
        if (error == 0)
            break;
        diskError(error, kReadErrorText);
    }
    if (onLog)
        onLog("Saved game " + std::to_string(place + 1) + " loaded: level " + std::to_string(ram_.b(ram::kLevel)));
    return true;
}

uint8_t Menus::readTracks(int track, int sectors, size_t to)
{
    if (ram_.keys.size() < 0x6000)
        ram_.keys.resize(0x6000);
    return disk_.read(track >> 1, track & 1, 1, sectors, ram_.keys.data() + to);
}

void Menus::diskError(uint8_t error, uint16_t text)
{
    // 2810:083d: not ready (0x60): the disk asked for
    if (error == 0x60)
        askForDisk();
    else
        window_.open(0xf, 0xd8, 0x41, 0xec, text);
    window_.waitKey();
}

void Menus::prepareMenus(const OwnMenuTexts& texts)
{
    window_.dropLine(kTitleText, kMakeDiskItem);
    addItems(kTitleText, kTitleOptionsLine, texts);
    addItems(kGameText, kOptionsItem, texts);
    window_.translate(kOptionListText, texts.optionList);
    window_.translate(kSoundText, texts.sound);
    window_.translate(kVideoText, texts.video);
    window_.translate(kControlsText, texts.controls);
    window_.translate(kKeysText, texts.keys);
    window_.translate(kPadText, texts.pad);
}

void Menus::prepareDisk()
{
    // 2810:1902: 1, "USER DISK", the rest 0
    std::vector<uint8_t> sector(UserDisk::kSectorBytes, 0);
    sector[0] = 1;
    for (int k = 0; k < 10; ++k)
        sector[size_t(2 + k)] = window_.subprogram()[size_t(kUserDiskName + k)];
    disk_.setNewHeader(sector);
}

void Menus::typeName()
{
    window_.open(0x18, 0x80, 0x38, 0xbc, kNameText);
    ram_.setW(menu::kTop, uint16_t(ram_.w(menu::kTop) + 0x14));
    showName();
    ram_.setW(menu::kTop, uint16_t(ram_.w(menu::kTop) + 0x14));
    // Not the original's: the button that chose the item let go first. The
    // name ends with the pad's A or B held (2810:2076 reads them as they
    // are), and the machine took long enough drawing the window for the
    // player to let go; here it is drawn at once, and the A (Return, Space)
    // still held would end the name before it was typed
    while (ram_.b(0xe6c4) & 0x30)
        window_.frame();
    int at = 0;
    const auto remove = [this](int from) {
        // 2810:0e01: the letters after it one place to the left
        if (from >= 8)
            return;
        for (int k = from; k < 7; ++k)
            ram_.setB(uint16_t(kTyped + k), ram_.b(uint16_t(kTyped + k + 1)));
        ram_.setB(uint16_t(kTyped + 7), ' ');
    };
    for (;;) {
        cursor(at);
        const uint8_t key = window_.typedKey();
        cursor(at);
        if (key == 0)
            return;
        if (key == 0x0d) {
            // 2810:0d2e: kept unless nothing was typed
            bool blank = at == 0;
            for (int k = 0; blank && k < 16; ++k)
                blank = ram_.b(uint16_t(kTyped + k)) == ' ';
            if (!blank)
                for (int k = 0; k < 16; ++k)
                    ram_.setB(uint16_t(kName + k), ram_.b(uint16_t(kTyped + k)));
            return;
        }
        if (key == 0x7f) {
            remove(at);
            showTyped();
        } else if (key == 8) {
            at = std::max(at - 1, 0);
            remove(at);
            showTyped();
        } else if (key == 0x1c) {
            at = std::min(at + 1, 8);
        } else if (key == 0x1d) {
            at = std::max(at - 1, 0);
        } else if (key >= 0x20) {
            // 2810:0e1d: put in at the cursor, the rest to the right
            if (at < 8) {
                for (int k = 6; k >= at; --k)
                    ram_.setB(uint16_t(kTyped + k + 1), ram_.b(uint16_t(kTyped + k)));
                ram_.setB(uint16_t(kTyped + at), key);
            }
            showTyped();
            at = std::min(at + 1, 8);
        }
    }
}

void Menus::showName()
{
    for (int k = 0; k < 16; ++k)
        ram_.setB(uint16_t(kTyped + k), ' ');
    uint16_t di = uint16_t((ram_.w(menu::kTop) + 2) * 80 + ram_.w(menu::kLeft) + 9);
    for (int k = 0; k < 8; ++k) {
        const uint8_t letter = ram_.b(uint16_t(kName + k));
        if (letter == 0)
            break;
        window_.fontLetter(di, letter);
        di = uint16_t(di + 2);
    }
}

uint16_t Menus::typedPlace() const
{
    return uint16_t((ram_.w(menu::kTop) + 2) * 80 + ram_.w(menu::kLeft) + 8);
}

void Menus::showTyped()
{
    uint16_t di = typedPlace();
    for (int k = 0; k < 8; ++k) {
        window_.clearCell(di);
        window_.fontLetter(di, ram_.b(uint16_t(kTyped + k)));
        di = uint16_t(di + 2);
    }
}

void Menus::cursor(int at)
{
    window_.invertCell(uint16_t(typedPlace() + 2 * at));
}

int Menus::bestTimes(bool choose)
{
    // 2810:0f92: the levels up to the last with a best time (at least 1)
    const std::vector<uint8_t>& cs = window_.subprogram();
    const auto word = [&cs](size_t at) { return cs[at] | cs[at + 1] << 8; };
    int count = 12;
    for (uint16_t si = kKeptTimes + 11 * 0x10; count > 0; si = uint16_t(si - 0x10), --count)
        if ((word(si) | word(si + 2u)) != 0)
            break;
    ram_.setB(kFound, uint8_t(std::max(count, 1)));
    const int found = ram_.b(kFound);
    window_.open(0x15, 0x50, 0x3b, (found + 1) * 0x14 + 0x50, kBestTimesText);
    uint16_t si = kKeptTimes;
    for (int cx = found; cx > 0; --cx) {
        ram_.setW(menu::kTop, uint16_t(ram_.w(menu::kTop) + 0x14));
        bestTimeLine(cx, si);
        si = uint16_t(si + 0x10);
    }
    if (!choose) {
        window_.waitKey();
        return -1;
    }
    ram_.setW(menu::kTop, 0x64);
    const uint16_t kept = ram_.w(menu::kChoice);
    ram_.setW(menu::kChoice, 0);
    const int level = window_.choose(found);
    ram_.setW(menu::kChoice, kept);
    return level;
}

void Menus::bestTimeLine(int count, uint16_t si)
{
    // " NN  MM：SS NAME" or dashes
    const std::vector<uint8_t>& cs = window_.subprogram();
    const auto word = [&cs](size_t at) { return cs[at] | cs[at + 1] << 8; };
    uint16_t di = kLine;
    di = putRam(di, ' ');
    const int level = ram_.b(kFound) + 1 - count;
    if (level / 10 == 0) {
        di = putRam(di, ' ');
        di = putRam(di, uint8_t('0' + level % 10));
    } else {
        di = putRam(di, uint8_t('0' + level / 10));
        di = putRam(di, uint8_t('0' + level % 10));
    }
    di = putRam(di, 0x1e);
    di = putRam(di, ' ');
    if ((word(si) | word(si + 2u)) == 0) {
        for (const uint8_t c : {0x81, 0x7c, 0x81, 0x7c, 0x81, 0x46, 0x81, 0x7c, 0x81, 0x7c, 0x20})
            di = putRam(di, c);
        for (int k = 0; k < 8; ++k) {
            di = putRam(di, 0x81);
            di = putRam(di, 0x7c);
        }
    } else {
        const int minutes = cs[si];
        di = putRam(di, uint8_t('0' + minutes / 10));
        di = putRam(di, uint8_t('0' + minutes % 10));
        di = putRam(di, 0x81);
        di = putRam(di, 0x46);
        const int seconds = uint8_t(word(si + 2u) >> 3);
        di = putRam(di, uint8_t('0' + seconds / 10));
        di = putRam(di, uint8_t('0' + seconds % 10));
        di = putRam(di, ' ');
        for (int k = 0; k < 8; ++k)
            di = putRam(di, cs[size_t(si + 4 + k)]);
    }
    putRam(di, 0);
    window_.textFromRam(kLine);
}

bool Menus::replayOf(int level)
{
    ram_.setW(0xcd24, 1);
    ram_.setB(ram::kLevel, uint8_t(level + 1));
    const uint16_t bx = uint16_t(kBestTimes + level * 0x10);
    ram_.setB(0xe6ea, ram_.b(uint16_t(bx + 0xe)));
    const uint8_t parts = ram_.b(uint16_t(bx + 0xf));
    if (parts == 1)
        ram_.setW(0xcd24, 2);
    else if (parts > 1)
        ram_.setW(0xcd24, 3);
    if (ram_.w(uint16_t(bx + 0xc)) == 0)
        return false;
    return ram_.w(bx) != 0 || ram_.w(uint16_t(bx + 2)) != 0;
}

bool Menus::readReplay(int level)
{
    // The level's track; the last levels' second and third parts on tracks
    // 0xd to 0xf
    const int track = level + 1;
    uint8_t error = readTracks(track, 8, 0);
    if (error == 0 && ram_.w(0xcd24) == 2)
        error = readTracks(0xd, 8, kKeysCc12);
    if (error == 0 && ram_.w(0xcd24) == 3) {
        error = readTracks(0xe, 8, kKeysCc12);
        if (error == 0)
            error = readTracks(0xf, 8, kKeysCc14);
    }
    if (error == 0)
        return true;
    window_.open(0xf, 0xdc, 0x41, 0xf0, kReplayErrorText);
    window_.waitKey();
    return false;
}

void Menus::keepHeader()
{
    std::vector<uint8_t>& cs = window_.subprogram();
    for (int k = 0; k < 4; ++k)
        cs[size_t(kKeptStamp + k)] = ram_.b(uint16_t(0xf40c + k));
    for (int k = 0; k < 0xc0; ++k)
        cs[size_t(kKeptTimes + k)] = ram_.b(uint16_t(kBestTimes + k));
}

void Menus::toGame()
{
    if (onFade)
        onFade(0x10);
    window_.clearPages();
    // Page 0 shown, page 1 drawn
    ram_.setB(ram::kWritePage, uint8_t(ram_.b(ram::kShownPage) ^ 1));
}

} // namespace pop1towns
