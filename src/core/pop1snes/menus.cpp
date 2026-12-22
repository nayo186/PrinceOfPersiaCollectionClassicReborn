#include "core/pop1snes/menus.h"

#include "core/pop1snes/optionsMenu.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "util/utf8.h"

namespace pop1snes {

namespace {
constexpr uint32_t kMap = 0x7ee000, kKeptMap = 0x7ef800;   // BG3's map and its copy
constexpr uint32_t Level = 0x7e0579, NextLevel = 0x7e0544;
constexpr uint32_t Buttons = 0x7e0e1d;          // 6 buttons' actions, then the repeat ($0e23)
constexpr uint32_t Entered = 0x7e0e2d;          // the password typed (and the options' copy)
constexpr uint32_t Length = 0x7e0e3a, Place = 0x7e0e3b;
constexpr uint32_t Checked = 0x7e0e4d;          // the letters checked
constexpr uint32_t Read = 0x7e0e5d;             // level, strength, 0, time (2), 0, 0
constexpr uint32_t Mono = 0x7e106e, Debug = 0x7e106f;
constexpr uint32_t KeptButtons = 0x7e1076, BestTimes = 0x7e107e, LastPassword = 0x7e10be;
constexpr uint32_t PlayTime = 0x7e054b;         // 3 bytes: the level's time
constexpr uint32_t kLetters = 0x02dc38;         // the password's 32 letters
constexpr uint32_t kFirstPassword = 0x02ddf2;
constexpr uint32_t kGrid = 0x02d583;            // the entry's 40 letters and keys
constexpr uint32_t kGridColumns = 0x02d5ab, kGridRows = 0x02d5d3;
constexpr int kTimeOver = 0xc738;               // 01:e93b: no time left from here

std::vector<uint8_t> place(int column, int row)
{
    return {1, uint8_t(column), uint8_t(row)};
}
} // namespace

Menus::~Menus() = default;

// --- The windows ------------------------------------------------------------------

void Menus::keepMap()
{
    for (uint32_t k = 0; k < 0x800; k += 2)
        console_.setRamWord(kKeptMap + k, console_.ramWord(kMap + k));
}

void Menus::restoreMap()
{
    for (uint32_t k = 0; k < 0x800; k += 2)
        console_.setRamWord(kMap + k, console_.ramWord(kKeptMap + k));
}

void Menus::openWindow(int x, int y, int width, int height, bool keep)
{
    if (keep)
        keepMap();
    // 00:8acc: the screen upside down ($04db): the window from below
    const bool flipped = at(0x7e04db) != 0;
    if (flipped)
        y = 0x1a - y - height;
    auto put = [&](int column, int row, uint16_t word) {
        console_.setRamWord(kMap + uint32_t((row & 0x1f) * 0x40 + (column & 0x1f) * 2), word);
    };
    // 00:8b40, 00:8b7b, 00:8bd2: the top, the middle rows, the bottom
    const bool menu = style != 0;
    const uint16_t inside = flipped ? 0xbe20 : 0x3e20;
    for (int r = 0; r < height; ++r) {
        uint16_t first, middle, last;
        if (r == 0) {
            first = menu ? 0x3eb0 : 0x3e18;
            middle = menu ? 0x3eb4 : 0x3e1c;
            last = menu ? 0x3eb1 : 0x3e19;
        } else if (r == height - 1) {
            first = menu ? 0x3eb2 : 0x3e1a;
            middle = menu ? 0x3eb5 : 0x3e1d;
            last = menu ? 0x3eb3 : 0x3e1b;
        } else {
            first = menu ? 0x3eb6 : 0x3e1e;
            middle = inside;
            last = menu ? 0x3eb7 : 0x3e1f;
        }
        put(x, y + r, first);
        for (int c = 1; c < width - 1; ++c)
            put(x + c, y + r, middle);
        put(x + width - 1, y + r, last);
    }
    left_ = x + 1;
    top_ = y + 1;
    right_ = x + width - 1;
    bottom_ = y + height - 1;
    column_ = row_ = 0;
}

void Menus::print(const std::vector<uint8_t>& text)
{
    otherLetters_ = false;
    const bool flipped = at(0x7e04db) != 0;
    int x = left_ + column_;
    int y = flipped ? bottom_ - row_ - 1 : top_ + row_;
    auto nextLine = [&] {   // 00:8d7d
        x = left_;
        column_ = 0;
        if (y + 1 < bottom_) {
            ++y;
            ++row_;
        }
    };
    for (size_t k = 0; k < text.size(); ++k) {
        int c = text[k];
        if (c == 0)
            break;
        if (c == 1 && k + 2 < text.size()) {   // 00:8d9f: a place in the window
            column_ = text[++k];
            x = left_ + column_;
            row_ = text[++k];
            y = flipped ? bottom_ - row_ - 1 : top_ + row_;
            continue;
        }
        if (c == 2 || c == 3) {
            otherLetters_ = c == 3;
            continue;
        }
        if (c == 0x0d) {
            nextLine();
            continue;
        }
        // 00:8d2e: the letter's code as the tile (the other letters: a0-bf
        // and c0-df swapped)
        if (otherLetters_ && c >= 0xa0 && c < 0xe0)
            c = c < 0xc0 ? c - 0x20 : c + 0x20;
        at(kMap + uint32_t((y & 0x1f) * 0x40 + (x & 0x1f) * 2)) = uint8_t(c);
        if (x + 1 < right_) {
            ++x;
            ++column_;
        } else {
            nextLine();
        }
    }
}

void Menus::printRom(uint32_t address)
{
    std::vector<uint8_t> text;
    for (;;) {
        const uint8_t c = console_.rom().byte(address++);
        text.push_back(c);
        if (c == 0 || text.size() > 0x400)
            break;
        if (c == 1) {
            text.push_back(console_.rom().byte(address++));
            text.push_back(console_.rom().byte(address++));
        }
    }
    print(text);
}

namespace {
// A translation's window text in lines, each in pieces: the column it
// starts at and its letters (UTF-8)
struct Piece {
    int column;
    std::string letters;
};
std::vector<std::vector<Piece>> windowLines(const std::string& text)
{
    std::vector<std::vector<Piece>> lines(1);
    Piece piece{0, {}};
    auto endPiece = [&] {
        if (!piece.letters.empty())
            lines.back().push_back(piece);
        piece.letters.clear();
    };
    for (size_t k = 0; k < text.size(); ++k) {
        const char c = text[k];
        if (c == '|') {
            endPiece();
            lines.emplace_back();
            piece.column = 0;
        } else if (c == '[' && text.find(']', k) != std::string::npos) {
            endPiece();
            const size_t end = text.find(']', k);
            piece.column = std::atoi(text.substr(k + 1, end - k - 1).c_str());
            k = end;
        } else {
            piece.letters += c;
        }
    }
    endPiece();
    return lines;
}
} // namespace

int Menus::translationWidth(const std::string& key)
{
    const std::string* text = console_.translation.find(key);
    if (!text)
        return 0;
    int width = 0;
    for (const std::vector<Piece>& line : windowLines(*text))
        for (const Piece& piece : line)
            width = std::max(width, piece.column + int(util::decodeUtf8(piece.letters).size()));
    return width;
}

bool Menus::printOver(const std::string& key)
{
    const std::string* text = console_.translation.find(key);
    if (!text)
        return false;
    printLines(*text);
    return true;
}

void Menus::printLines(const std::string& text)
{
    const std::vector<std::vector<Piece>> lines = windowLines(text);
    for (size_t row = 0; row < lines.size(); ++row) {
        if (lines[row].empty())
            continue;
        std::vector<uint8_t> bytes = {1, 0, uint8_t(row)};
        bytes.insert(bytes.end(), size_t(std::max(right_ - left_, 0)), uint8_t(' '));
        for (const Piece& piece : lines[row]) {
            bytes.insert(bytes.end(), {1, uint8_t(piece.column), uint8_t(row)});
            const std::vector<uint8_t> codes = console_.translation.encode(console_.ppu, piece.letters);
            bytes.insert(bytes.end(), codes.begin(), codes.end());
        }
        bytes.push_back(0);
        print(bytes);
    }
}

int Menus::openWide(int x, int y, int width, int height, bool keep, int textWidth)
{
    width = std::max(width, textWidth + 2);
    x = std::max(0, std::min(x, 0x20 - width));
    openWindow(x, y, width, height, keep);
    return x;
}

void Menus::mark(int column, int row, int letter)
{
    print({1, uint8_t(column), uint8_t(row), uint8_t(letter), 0});
}

void Menus::sendMap()
{
    // 00:8c23: where the screen's preset keeps BG3's map
    const int preset = at(0x7e020a);
    const uint16_t vram = (preset == 2 || preset == 4) ? 0x5800 : 0x7c00;
    console_.copyToVram(kMap, vram, 0x800);
}

void Menus::closeWindow()
{
    restoreMap();
    sendMap();
}

int Menus::keyOf(uint16_t pressed)
{
    const int high = pressed >> 8, low = pressed & 0xff;
    for (int bit = 0; bit < 8; ++bit)
        if (high & (1 << bit))
            return bit + 1;
    for (int bit = 0; bit < 4; ++bit)
        if (low & (0x80 >> bit))
            return 9 + bit;
    return 0;
}

// --- The screens' stack -------------------------------------------------------------

void Menus::push(std::unique_ptr<Screen> screen)
{
    stack_.push_back(std::move(screen));
    stack_.back()->open();
}

void Menus::finish(int result)
{
    if (stack_.empty())
        return;
    done_.push_back(std::move(stack_.back()));
    stack_.pop_back();
    if (!stack_.empty())
        stack_.back()->resume(result);
}

void Menus::tick(uint16_t held, uint16_t pressed)
{
    done_.clear();
    if (releaseWait_) {
        if (held == 0)
            releaseWait_ = false;
        return;
    }
    if (stack_.empty())
        return;
    stack_.back()->frame();
    // 00:8eba: a button pressed this frame (ours: not while a key or a
    // pad's button is waited for)
    if (pressed && !waitingControl && !stack_.empty())
        stack_.back()->key(keyOf(pressed));
}

void Menus::click(int x, int y)
{
    if (stack_.empty() || releaseWait_ || waitingControl || x < 0 || y < 0)
        return;
    int row = y / 8;
    // 00:8acc: the screen upside down: the windows' rows from below (tile
    // row t shown at 25 - t)
    if (at(0x7e04db) != 0)
        row = 25 - row;
    stack_.back()->click(x / 8, row);
}

void Menus::giveControl(bool pad, int code)
{
    if (!stack_.empty() && waitingControl)
        stack_.back()->control(pad, code);
}

// --- Time -----------------------------------------------------------------------------

void Menus::minutesLeft()
{
    // 01:e93b: the minutes and seconds left, in decimal digits
    const int t = at(0x7e052d) | at(0x7e052e) << 8;
    auto digits = [](int n, int most) {
        const int v = n < most ? most - n : 0;
        return uint8_t((v / 10) << 4 | (v % 10));
    };
    if (t >= kTimeOver) {
        at(0x7e0527) = at(0x7e0529) = 0;
        return;
    }
    at(0x7e0527) = digits(t / 0x1a9, 0x78);
    at(0x7e0529) = digits((t % 0x1a9) / 7, 0x3c);
}

std::vector<uint8_t> Menus::timeText()
{
    minutesLeft();
    // 02:e309: the minutes shown one less while seconds are left (decimal
    // digits: a tens of 0x0a-0x0c is 100-120)
    int minutes = at(0x7e0527);
    const int seconds = at(0x7e0529);
    if (minutes) {
        minutes = (minutes + (seconds == 0x60 ? 0 : 0xff)) & 0xff;
        if ((minutes & 0x0f) >= 0x0a)
            minutes -= 6;
    }
    std::vector<uint8_t> text = {' '};
    if (minutes >= 0xa0) {
        minutes -= 0xa0;
        text[0] = '1';
    }
    text.push_back(uint8_t('0' + (minutes >> 4)));
    text.push_back(uint8_t('0' + (minutes & 0x0f)));
    text.push_back(':');
    const int s = seconds == 0x60 ? 0 : seconds;
    text.push_back(uint8_t('0' + (s >> 4)));
    text.push_back(uint8_t('0' + (s & 0x0f)));
    text.push_back(0);
    return text;
}

std::vector<uint8_t> Menus::clockText(int count)
{
    // 02:e3fd: the minutes in 3 places (blank before), at least 2 digits;
    // ':'; the seconds (at most 59) in 2
    const int minutes = count / 0x1a9;
    const int seconds = std::min((count % 0x1a9) / 7, 0x3b);
    std::vector<uint8_t> text(7, ' ');
    const int units = minutes % 10, tens = (minutes / 10) % 10, hundreds = (minutes / 100) % 10;
    text[2] = uint8_t('0' + units);
    if (hundreds) {
        text[0] = uint8_t('0' + hundreds);
        text[1] = uint8_t('0' + tens);
    } else {
        text[1] = uint8_t(tens ? '0' + tens : '0');
    }
    text[3] = ':';
    text[4] = uint8_t('0' + seconds / 10);
    text[5] = uint8_t('0' + seconds % 10);
    text[6] = 0;
    return text;
}

// --- The password ------------------------------------------------------------------------

namespace {
// 02:dbd1: the password's check: a sum of the 7 values (5 bits) and a
// remainder of 12 bits (02:dc08: each value's 4 bits shifted in, 0x1600
// taken away past 0x1000) whose top 4 bits are kept
void passwordCheck(const uint8_t* v, int& high, int& sum)
{
    int h = 6;
    for (int i = 0; i < 8; ++i) {
        int s = (h << 8) | ((v[i] << 4) & 0xff);
        for (int k = 0; k < 4; ++k) {
            s <<= 1;
            if (s >= 0x1000)
                s ^= 0x1600;
        }
        h = s >> 8;
    }
    high = h;
    sum = 0;
    for (int i = 0; i < 7; ++i)
        sum += v[i];
    sum &= 0x1f;
}
} // namespace

std::string Menus::password()
{
    // 02:d894: the level (at most 19), the strength (at most 15) and the
    // time at the level's start, a bit at a time into 7 values of 5 bits
    const int level = std::min<int>(at(Level), 0x13);
    const int strength = std::min<int>(at(0x7e051d), 0x0f);
    const int t0 = at(0x7e054e), t1 = at(0x7e054f);
    uint8_t v[13] = {};
    auto spread = [&](int bit, int value, std::initializer_list<int> slots) {
        for (int s : slots) {
            if (value & 1)
                v[s] = uint8_t(v[s] | bit);
            value >>= 1;
        }
    };
    spread(0x08, level, {0, 1, 2, 3, 4});
    spread(0x04, strength, {3, 2, 1, 0});
    spread(0x02, t0, {0, 1, 2, 3});
    spread(0x01, t0 >> 4, {3, 2, 1, 0});
    auto bit = [](int value, int n) { return (value >> n) & 1; };
    v[4] = uint8_t(v[4] | bit(t1, 0) << 1 | bit(t1, 1));
    v[5] = uint8_t(v[5] | bit(t1, 2) << 3 | bit(t1, 3) << 2 | bit(t1, 4) << 1 | bit(t1, 5));
    v[6] = uint8_t(v[6] | bit(t1, 6) << 1 | bit(t1, 7));
    int high = 0, sum = 0;
    passwordCheck(v, high, sum);
    spread(0x10, high, {0, 1, 2, 3});
    spread(0x10, sum, {4, 5, 6});
    v[6] = uint8_t(v[6] | (bit(sum, 3) << 1 | bit(sum, 4)) << 2);
    std::string text;
    for (int i = 0; i < 7; ++i)
        text += char(console_.rom().byte(kLetters + v[i]));
    return text;
}

bool Menus::readPassword()
{
    // 02:daa0: each letter's place in the 32
    uint8_t v[12] = {};
    for (uint32_t i = 0; i < 7; ++i) {
        int found = -1;
        for (int x = 0x1f; x >= 0 && found < 0; --x)
            if (console_.rom().byte(kLetters + uint32_t(x)) == at(Checked + i))
                found = x;
        if (found < 0)
            return false;
        v[i] = uint8_t(found);
    }
    // 02:daca: the check made of their low bits
    uint8_t low[8] = {};
    for (int i = 0; i < 6; ++i)
        low[i] = v[i] & 0x0f;
    low[6] = v[6] & 3;
    int high = 0, sum = 0;
    passwordCheck(low, high, sum);
    // 02:db14 ff: the values taken back a bit at a time
    auto bit = [&](int i, int n) { return (v[i] >> n) & 1; };
    const int t1 = bit(4, 1) | bit(4, 0) << 1 | bit(5, 3) << 2 | bit(5, 2) << 3 | bit(5, 1) << 4 | bit(5, 0) << 5 |
                   bit(6, 1) << 6 | bit(6, 0) << 7;
    const int t0 = bit(0, 1) | bit(1, 1) << 1 | bit(2, 1) << 2 | bit(3, 1) << 3 | bit(3, 0) << 4 | bit(2, 0) << 5 |
                   bit(1, 0) << 6 | bit(0, 0) << 7;
    const int strength = bit(3, 2) | bit(2, 2) << 1 | bit(1, 2) << 2 | bit(0, 2) << 3;
    const int level = bit(0, 3) | bit(1, 3) << 1 | bit(2, 3) << 2 | bit(3, 3) << 3 | bit(4, 3) << 4;
    at(Read + 0) = uint8_t(level);
    at(Read + 1) = uint8_t(strength);
    at(Read + 2) = 0;
    at(Read + 3) = uint8_t(t0);
    at(Read + 4) = uint8_t(t1);
    if (level >= 0x14)
        return false;
    at(Read + 5) = at(Read + 6) = 0;
    const int readHigh = bit(0, 4) | bit(1, 4) << 1 | bit(2, 4) << 2 | bit(3, 4) << 3;
    const int readSum = bit(4, 4) | bit(5, 4) << 1 | bit(6, 4) << 2 | bit(6, 3) << 3 | bit(6, 2) << 4;
    return readHigh == high && readSum == sum;
}

void Menus::startFromPassword()
{
    // 02:d7e5: the time, level, strength and checkpoint read
    at(0x7e052d) = at(0x7e054e) = at(Read + 3);
    at(0x7e052e) = at(0x7e054f) = at(Read + 4);
    at(0x7e052f) = at(0x7e0550) = 0;
    at(Level) = at(NextLevel) = at(Read);
    at(0x7e0627) = at(Read + 2);
    at(0x7e051d) = at(Read + 1);
    at(0x7e0548) = at(Read + 5);
    at(0x7e0549) = at(Read + 6);
    at(0x7e054a) = 0;
}

// --- Power on, and the memory kept ------------------------------------------------------

namespace {
// 00:aa09: what each button does (A, B, X, Y, L, R) and the repeat off
void buttonDefaults(Menus& m)
{
    static const uint8_t kButtons[] = {0x51, 0x62, 0x4a, 0x81, 0x06, 0x06, 0x00};
    for (uint32_t k = 0; k < sizeof(kButtons); ++k)
        m.at(Buttons + k) = kButtons[k];
}
} // namespace

void Menus::powerOn()
{
    // 00:8055: the password's letters blank
    for (uint32_t k = 0; k < 8; ++k)
        at(0x7e0e25 + k) = 0x20;
    buttonDefaults(*this);
    // 02:dd91 (02:dde1): the password kept good: the buttons kept back
    for (uint32_t k = 0; k < 11; ++k)
        at(Checked + k) = at(LastPassword + k);
    if (readPassword()) {
        for (uint32_t k = 0; k < 8; ++k)
            at(Buttons + k) = at(KeptButtons + k);
    } else {
        for (uint32_t k = 0; k < 0x40; ++k)
            at(BestTimes + k) = 0;
        for (uint32_t k = 0; k < 8; ++k)
            at(Mono + k) = 0;
        for (uint32_t k = 0; k < 8; ++k)
            at(KeptButtons + k) = at(Buttons + k);
        for (uint32_t k = 0; k < 11; ++k)
            at(LastPassword + k) = console_.rom().byte(kFirstPassword + k);
    }
    console_.sound.setMono(at(Mono));
}

std::vector<uint8_t> Menus::keptMemory()
{
    std::vector<uint8_t> bytes;
    for (uint32_t a = Buttons; a < Buttons + 8; ++a)
        bytes.push_back(at(a));
    for (uint32_t a = Mono; a < LastPassword + 11; ++a)
        bytes.push_back(at(a));
    return bytes;
}

void Menus::setKeptMemory(const std::vector<uint8_t>& bytes)
{
    if (bytes.size() != 8 + (LastPassword + 11 - Mono))
        return;
    size_t k = 0;
    for (uint32_t a = Buttons; a < Buttons + 8; ++a)
        at(a) = bytes[k++];
    for (uint32_t a = Mono; a < LastPassword + 11; ++a)
        at(a) = bytes[k++];
}

void Menus::recordBestTime()
{
    // 02:d836: levels 1-20 (the last only with Jaffar dead, not from his
    // room), a time below the counter's end, better than the one kept
    const int next = at(NextLevel), level = at(Level);
    if (next >= 0x15)
        return;
    if (next == 0x14 && at(0x7e04b5) == 0)
        return;
    if (next == 0x13 && level == 0x14)
        return;
    if (level >= 0x20 || at(PlayTime + 2) >= 2)
        return;
    const int t = at(PlayTime) | at(PlayTime + 1) << 8;
    if (t >= kTimeOver)
        return;
    const uint32_t slot = BestTimes + uint32_t(level) * 2;
    const int best = at(slot) | at(slot + 1) << 8;
    if (best == 0 || t < best) {
        at(slot) = uint8_t(t);
        at(slot + 1) = uint8_t(t >> 8);
    }
}

// --- The screens ------------------------------------------------------------------------

namespace {

// Ours: the menus' last line, back to the launcher (BACK TO LAUNCHER)
// when it started the game, else QUIT; in the translation, menu.launcher
// or menu.quit (one line, "[n]" its column)
const char* exitKey(const Menus& m)
{
    return m.fromLauncher ? "menu.launcher" : "menu.quit";
}
const char* exitLabel(const Menus& m)
{
    return m.fromLauncher ? "BACK TO LAUNCHER" : "QUIT";
}
// The columns it needs (with the space before it)
int exitWidth(Menus& m)
{
    return m.console().translation.find(exitKey(m)) ? m.translationWidth(exitKey(m))
                                                     : 1 + int(std::strlen(exitLabel(m)));
}
void exitLine(Menus& m, int row)
{
    const std::string* translated = m.console().translation.find(exitKey(m));
    if (translated) {
        m.printLines(std::string(size_t(row), '|') + *translated);
        return;
    }
    const char* label = exitLabel(m);
    std::vector<uint8_t> text = {1, 0, uint8_t(row), ' '};
    text.insert(text.end(), label, label + std::strlen(label));
    text.push_back(0);
    m.print(text);
}

bool trainingLevel(int level)
{
    return level >= 0x16 && level < 0x1b;
}

// 02:d5fd: the best time of each level
struct BestTimesScreen : Menus::Screen {
    using Screen::Screen;
    void open() override
    {
        m.soundOpen();
        m.openWide(5, 7, 0x15, 0x0e, true, m.translationWidth("menu.bestTimes"));
        m.printRom(0x02d6dc);
        m.printOver("menu.bestTimes");
        // 02:d630: the levels with a time kept
        for (int i = 0; i < 0x14; ++i) {
            const uint32_t slot = BestTimes + uint32_t(i) * 2;
            const int t = m.at(slot) | m.at(slot + 1) << 8;
            if (t == 0)
                continue;
            m.print({1, uint8_t(i < 10 ? 3 : 0x0d), uint8_t(i % 10 + 2), 0});
            m.print(Menus::clockText(t));
        }
        m.sendMap();
    }
    void key(int) override
    {
        m.soundClose();
        m.closeWindow();
        m.waitRelease();
        m.finish();
    }
};

// 02:d1f6: the password typed
struct PasswordEntryScreen : Menus::Screen {
    using Screen::Screen;
    int saved = 0;
    void open() override
    {
        saved = m.cursor;
        // 02:d49e: the last password shown, the cursor on OK if it is good
        m.cursor = 0;
        m.at(Length) = 0;
        for (uint32_t k = 0; k < 11; ++k)
            m.at(Checked + k) = m.at(Entered + k) = m.at(LastPassword + k);
        if (m.readPassword()) {
            m.at(Length) = 7;
            m.cursor = 0x27;
        }
        m.at(Place) = m.at(Length);
        m.soundOpen();
        m.openWide(5, 8, 0x17, 0x0b, true, m.translationWidth("menu.passwordEntry"));
        draw();
    }
    // 02:d39f: the window's text, the letters typed, the mark under the next
    void draw()
    {
        m.printRom(0x02d4d7);
        m.printOver("menu.passwordEntry");
        m.print({1, 0x0b, 2, 0});
        m.at(Entered + m.at(Length)) = 0;
        std::vector<uint8_t> typed;
        for (uint32_t k = 0; k < 11 && m.at(Entered + k); ++k)
            typed.push_back(m.at(Entered + k));
        typed.push_back(0);
        m.print(typed);
        m.print({1, uint8_t(m.at(Place) + 0x0b), 3, 0x14, 0});
        cursor(0x7f);
        m.sendMap();
    }
    void cursor(int letter)
    {
        const uint32_t c = uint32_t(m.cursor);
        m.mark(m.console().rom().byte(kGridColumns + c), m.console().rom().byte(kGridRows + c), letter);
    }
    void key(int code) override
    {
        cursor(0x20);
        if (code)
            m.soundMove();
        int& c = m.cursor;
        int result = 0;
        switch (code) {
        case 3:   // 02:d32e
            c = c == 0x27 ? 6 : c >= 0x24 ? c - 0x24 : c >= 0x1e ? 0x27 : c + 9;
            break;
        case 4:   // 02:d30b
            c = c < 3 ? c + 0x24 : c < 9 ? 0x27 : c == 0x27 ? 0x21 : c - 9;
            break;
        case 2:   // 02:d353
            c = (c == 0 || c == 9 || c == 0x12 || c == 0x1b) ? c + 8 : c == 0x24 ? 0x27 : c - 1;
            break;
        case 1:   // 02:d378
            c = (c == 8 || c == 0x11 || c == 0x1a || c == 0x23) ? c - 8 : c == 0x27 ? 0x24 : c + 1;
            break;
        case 5:
        case 6: result = 0xff; break;
        case 8: result = 0xfe; break;
        case 9: result = c + 1; break;
        default: break;
        }
        if (result == 0 || result == 0xff) {
            cursor(0x7f);
            m.sendMap();
            return;
        }
        if (result == 0xfe) {
            back();
            return draw();
        }
        // 02:d3fa: the letter or key under the cursor
        const int letter = m.console().rom().byte(kGrid + uint32_t(result - 1));
        if (letter >= 0x20) {
            const int at = m.at(Place);
            if (at < 7) {
                m.at(Place) = uint8_t(at + 1);
                m.at(Entered + uint32_t(at)) = uint8_t(letter);
                if (m.at(Place) >= m.at(Length))
                    m.at(Length) = m.at(Place);
                if (m.at(Place) == 7)
                    c = 0x27;
            }
            return draw();
        }
        if (letter == 0x08) {
            back();
            return draw();
        }
        if (letter == 0x09) {   // 02:d26b
            if (m.at(Place) < m.at(Length))
                ++m.at(Place);
            return draw();
        }
        if (letter == 0x0d) {
            if (!accept())
                return draw();
        }
        // 02:d259: done (OK with a good password, or CANCEL)
        m.soundClose();
        m.closeWindow();
        m.waitRelease();
        m.cursor = saved;
        m.finish();
    }
    void back()   // 02:d277
    {
        if (m.at(Place))
            --m.at(Place);
    }
    // 02:d43d: OK: 7 letters, not the ROM's secret word, a good password
    bool accept()
    {
        if (m.at(Length) != 7)
            return false;
        bool secret = true;
        for (uint32_t k = 0; k < 7; ++k)
            secret = secret && m.at(Entered + k) == m.console().rom().byte(0x02d497 + k);
        if (secret) {
            m.console().sound.effect(0x14, 7);
            if (m.at(Debug) == 0)
                m.at(Debug) = 1;
            return false;
        }
        for (uint32_t k = 0; k < 11; ++k)
            m.at(Checked + k) = m.at(Entered + k);
        if (!m.readPassword()) {
            m.soundClose();
            return false;
        }
        for (uint32_t k = 0; k < 11; ++k)
            m.at(LastPassword + k) = m.at(Entered + k);
        m.at(NextLevel) = 0xfd;
        return true;
    }
};

// 00:90c7 (02:dd39): the password of the level played (or "TRAINING MODE")
struct PasswordWindowScreen : Menus::Screen {
    using Screen::Screen;
    void open() override
    {
        if (trainingLevel(m.at(Level))) {
            m.openWide(7, 0x0b, 0x12, 3, true, m.translationWidth("menu.trainingMode"));
            m.printRom(0x0090f2);
            m.printOver("menu.trainingMode");
        } else {
            // (ours: the password after the translation's word)
            const int column = std::max(0x0a, m.translationWidth("menu.password") + 1);
            m.openWide(6, 0x0c, 0x13, 3, true, column + 7);
            m.printRom(0x02dd7c);
            m.printOver("menu.password");
            std::vector<uint8_t> text = {1, uint8_t(column), 0};
            for (char c : m.password())
                text.push_back(uint8_t(c));
            text.push_back(0);
            m.print(text);
        }
        m.sendMap();
    }
    void key(int) override
    {
        m.closeWindow();
        m.finish();
    }
};

// 00:9148: the title's menu
struct TitleMenuScreen : Menus::Screen {
    using Screen::Screen;
    void open() override
    {
        m.style = 0xff;
        m.cursor = 0;
        m.at(NextLevel) = m.at(Level);
        show();
    }
    void show()   // 00:9163
    {
        m.soundOpen();
        // (ours: a row more, for the exit; as wide as the translation needs)
        const int width = std::max(m.translationWidth("menu.title"), exitWidth(m));
        left = m.openWide(3, 3, 0x0d, 9, true, width) + 1;
        right = left + std::max(0x0b, width) - 1;
        m.printRom(0x00925c);
        m.printOver("menu.title");
        exitLine(m, 6);
        cursor(0x7f);
        m.sendMap();
    }
    void cursor(int letter) { m.mark(0, m.cursor + 1, letter); }
    int left = 4, right = 14;   // ours: the window's first and last columns inside
    // Ours: a click on a line (the window's letters from column `left`, its
    // lines from row 5), as A on it
    void click(int column, int row) override
    {
        if (column < left || column > right || row < 5 || row > 10)
            return;
        cursor(0x20);
        m.cursor = row - 5;
        key(9);
    }
    void key(int code) override
    {
        cursor(0x20);
        if (code)
            m.soundMove();
        int result = 0;
        switch (code) {   // 00:9205 (ours: 6 lines)
        case 3: m.cursor = (m.cursor + 1) % 6; break;
        case 4: m.cursor = m.cursor ? m.cursor - 1 : 5; break;
        case 5:
        case 6: result = 0xff; break;
        case 8: result = 0xfe; break;
        case 9: result = m.cursor + 1; break;
        default: break;
        }
        if (result == 0 || result >= 7) {
            cursor(0x7f);
            m.sendMap();
            return;
        }
        m.soundClose();
        m.closeWindow();
        switch (result) {
        case 1: return done();
        case 2: return m.push(std::make_unique<PasswordEntryScreen>(m));
        case 3:
            m.at(Level) = 0x16;
            return done();
        case 4: return m.push(std::make_unique<BestTimesScreen>(m));
        case 5: return m.push(makeOptionsMenu(m));
        default:   // ours: the game ends (back to the launcher)
            m.exitChosen = true;
            return done();
        }
    }
    void resume(int) override
    {
        // After the password: a good one starts its level
        if (m.at(NextLevel) != m.at(Level)) {
            m.at(Level) = m.at(NextLevel);
            return done();
        }
        show();
    }
    void done()   // 00:91c4
    {
        m.waitRelease();
        m.style = 0;
        m.finish();
    }
};

// 00:8f0a: Select's menu in a level
struct SelectMenuScreen : Menus::Screen {
    using Screen::Screen;
    void open() override
    {
        m.cursor = 0;
        m.style = 0xff;
        show();
    }
    void show()   // 00:8f1d
    {
        m.soundOpen();
        m.openWide(0x0a, 0x13, 0x0b, 5, true, m.translationWidth("menu.status"));
        m.printRom(0x0090a2);
        m.printOver("menu.status");
        levelText();
        if (!trainingLevel(m.at(Level))) {   // 00:9079
            std::vector<uint8_t> text = {1, 3, 2};
            const std::vector<uint8_t> time = m.timeText();
            text.insert(text.end(), time.begin(), time.end());
            m.print(text);
        }
        // (ours: a row more, for the exit; as wide as the translation needs)
        const int width = std::max(m.translationWidth("menu.select"), exitWidth(m));
        left = m.openWide(4, 4, 0x0c, 8, false, width) + 1;
        right = left + std::max(0x0a, width) - 1;
        m.printRom(0x009106);
        m.printOver("menu.select");
        exitLine(m, 5);
        cursor(0x7f);
        m.sendMap();
    }
    int left = 5, right = 14;   // ours: the window's first and last columns inside
    // Ours: a click on a line (the window's letters from column `left`, its
    // lines from row 6), as A on it
    void click(int column, int row) override
    {
        if (column < left || column > right || row < 6 || row > 10)
            return;
        cursor(0x20);
        m.cursor = row - 6;
        key(9);
    }
    // 00:9022: the level's number (training: its own number)
    void levelText()
    {
        int v = m.at(Level) + 1;
        if (v >= 0x14) {
            if (v == 0x15)
                v = 0x14;
            else if (v >= 0x17 && v < 0x1d)
                v -= 0x16;
        }
        std::vector<uint8_t> text = {1, 0, 2, ' ', uint8_t('0' + v % 10), 0};
        if (v >= 10)
            text[3] = uint8_t('0' + v / 10);
        m.print(text);
    }
    void cursor(int letter) { m.mark(0, m.cursor + 1, letter); }
    void key(int code) override
    {
        cursor(0x20);
        if (code)
            m.soundMove();
        int result = 0;
        switch (code) {   // 00:8fcd (ours: 5 lines)
        case 3: m.cursor = (m.cursor + 1) % 5; break;
        case 4: m.cursor = m.cursor ? m.cursor - 1 : 4; break;
        case 5:
        case 6: result = 0xff; break;
        case 8: result = 0xfe; break;
        case 9: result = m.cursor + 1; break;
        default: break;
        }
        if (result == 0) {
            cursor(0x7f);
            m.sendMap();
            return;
        }
        m.soundClose();
        m.closeWindow();
        switch (result) {
        case 1: return m.push(std::make_unique<BestTimesScreen>(m));
        case 2:
            m.soundOpen();
            return m.push(std::make_unique<PasswordWindowScreen>(m));
        case 3:   // 00:901c: the game ended
            m.at(Level) = 0xfe;
            return done();
        case 4: return m.push(makeOptionsMenu(m));
        case 5:   // ours: the game ends (back to the launcher)
            m.exitChosen = true;
            return done();
        default: return done();
        }
    }
    void resume(int) override
    {
        show();
    }
    void done()   // 00:8f8c
    {
        m.waitRelease();
        m.style = 0;
        m.finish();
    }
};

// 01:fa04 (02:dc58): the level's time and the next one's password
struct ClearWindowScreen : Menus::Screen {
    using Screen::Screen;
    void open() override
    {
        // 01:fa1d: the password of the next level, with the strength now
        // and the time at its start; kept as the last one ($10be)
        const uint8_t level = m.at(Level), strength = m.at(0x7e051d);
        m.at(Level) = m.at(NextLevel);
        m.at(0x7e051d) = m.at(0x7e050a);
        m.at(0x7e0548) = m.at(0x7e0549) = m.at(0x7e054a) = 0;
        for (uint32_t k = 0; k < 3; ++k)
            m.at(0x7e054e + k) = m.at(0x7e052d + k);
        const std::string next = m.password();
        for (uint32_t k = 0; k < 11; ++k)
            m.at(LastPassword + k) = k < next.size() ? uint8_t(next[k]) : 0;
        // (ours: the time and the password after the translation's words)
        const int labels = m.translationWidth("menu.clear");
        const int timeColumn = labels ? std::max(12, labels + 1) : 12;
        const int passwordColumn = labels ? std::max(0x0b, labels + 1) : 0x0b;
        m.openWide(6, 0x0c, 0x14, 4, true, std::max(timeColumn + 6, passwordColumn + 7));
        m.printRom(0x02dd0b);
        if (m.printOver("menu.clear"))
            m.print({1, uint8_t(timeColumn), 0, '-', '-', '-', ':', '-', '-', 1, uint8_t(timeColumn), 0, 0});
        // 02:dc9e: the time, if it was counted
        const int t = m.at(PlayTime) | m.at(PlayTime + 1) << 8;
        if (m.at(PlayTime + 2) < 2 && t < kTimeOver)
            m.print(Menus::clockText(t));
        // 02:dc80
        std::vector<uint8_t> text = {1, uint8_t(passwordColumn), 1};
        for (char c : next)
            text.push_back(uint8_t(c));
        text.push_back(0);
        m.print(text);
        m.sendMap();
        m.at(0x7e051d) = strength;
        m.at(Level) = level;
    }
    void key(int) override
    {
        m.closeWindow();
        m.finish();
    }
};

// 02:e840 / 02:e642: a list of 10 numbered lines (" SOUND nn", " LEVEL
// nn") that scrolls one line at a time past its ends, one of them chosen
struct NumberListScreen : Menus::Screen {
    NumberListScreen(Menus& menus, uint32_t text, int tops) : Screen(menus), text_(text), tops_(tops) {}
    int top = 0;   // $0054
    void open() override
    {
        top = 0;
        m.cursor = 0;
        m.openWindow(6, 5, 0x0c, 0x0c, true);
        list();
        cursor(0x7f);
        m.sendMap();
    }
    // 02:e888 / 02:e68e: the 10 lines from `top`, each with its number (02:e983)
    void list()
    {
        for (int k = 0; k < 10; ++k) {
            std::vector<uint8_t> text = {1, 0, uint8_t(k)};
            for (uint32_t a = text_; m.console().rom().byte(a); ++a)
                text.push_back(m.console().rom().byte(a));
            const int n = top + k + 1;
            text[3 + 7] = uint8_t(n >= 10 ? '0' + n / 10 : ' ');
            text[3 + 8] = uint8_t('0' + n % 10);
            text.push_back(0);
            m.print(text);
        }
    }
    void cursor(int letter) { m.mark(0, m.cursor, letter); }
    void key(int code) override
    {
        cursor(0x20);
        int result = 0;
        switch (code) {   // 02:e8ef / 02:e6f5
        case 3:
            if (m.cursor + 1 < 10) {
                ++m.cursor;
            } else {
                top = top + 1 < tops_ ? top + 1 : 0;
                list();
                m.cursor = top ? 9 : 0;
            }
            break;
        case 4:
            if (m.cursor) {
                --m.cursor;
            } else {
                top = (top ? top : tops_) - 1;
                list();
                m.cursor = top == tops_ - 1 ? 9 : 0;
            }
            break;
        case 5:
        case 6: result = 0xff; break;
        case 8:
        case 9: result = m.cursor + top + 1; break;
        default: break;
        }
        if (result == 0) {
            cursor(0x7f);
            m.sendMap();
            return;
        }
        chosen(result);
        m.waitRelease();
        m.closeWindow();
        m.finish();
    }
    virtual void chosen(int result) = 0;   // 1-based; 0xff: none
    uint32_t text_;
    int tops_;
};

// 02:e840: the sound test: songs 1-34 (the Japanese ROM's 1-33), one
// played; the list's last top (02:e91e) and the songs (02:e871) as the
// ROM's code has them
struct SoundTestScreen : NumberListScreen {
    explicit SoundTestScreen(Menus& menus)
        : NumberListScreen(menus, 0x02e966, menus.console().rom().byte(0x02e91e))
    {
    }
    void chosen(int result) override
    {
        if (result - 1 < m.console().rom().byte(0x02e871))
            m.console().sound.playSong(result - 1);   // 00:f993
    }
};

// 02:e642: the test mode's level select: levels 1-20, the level ended and
// the one chosen next ($0579 0x80, as a level's exit)
struct LevelSelectScreen : NumberListScreen {
    explicit LevelSelectScreen(Menus& menus) : NumberListScreen(menus, 0x02e768, 0x0b) {}
    void chosen(int result) override
    {
        if (result - 1 < 0x14) {
            m.at(NextLevel) = uint8_t(result - 1);
            m.at(Level) = 0x80;
        }
    }
};

// 02:e51d: the test mode's menu (Start and Select in the pause once the
// test mode is on): LEVEL SELECT, SOUND SELECT, BOOST METER (one more life
// point, up to 15, all of them full)
struct TestMenuScreen : Menus::Screen {
    using Screen::Screen;
    void open() override
    {
        m.cursor = 0;
        m.openWindow(4, 4, 0x12, 5, true);
        m.printRom(0x02e612);
        cursor(0x7f);
        m.sendMap();
    }
    void cursor(int letter) { m.mark(0, m.cursor, letter); }
    void key(int code) override
    {
        cursor(0x20);
        int result = 0;
        switch (code) {   // 02:e5cd
        case 3: m.cursor = m.cursor + 1 < 3 ? m.cursor + 1 : 0; break;
        case 4: m.cursor = (m.cursor ? m.cursor : 3) - 1; break;
        case 5:
        case 6: result = 0xff; break;
        case 8:
        case 9: result = m.cursor + 1; break;
        default: break;
        }
        if (result == 0) {
            cursor(0x7f);
            m.sendMap();
            return;
        }
        m.closeWindow();   // 00:8c1f
        m.finish();
        if (result == 1)
            return m.push(std::make_unique<LevelSelectScreen>(m));
        if (result == 2)
            return m.push(std::make_unique<SoundTestScreen>(m));
        if (result == 3) {   // 02:e56c
            if (m.at(0x7e050a) < 0x0f)
                ++m.at(0x7e050a);
            m.at(0x7e0508) = m.at(0x7e050a);
            m.at(0x7e0509) = 0;
        }
        m.waitRelease();   // 00:8edc
    }
};

} // namespace

void Menus::soundTest()
{
    push(std::make_unique<SoundTestScreen>(*this));
}

void Menus::testMenu()
{
    push(std::make_unique<TestMenuScreen>(*this));
}

void Menus::titleMenu()
{
    push(std::make_unique<TitleMenuScreen>(*this));
}

void Menus::selectMenu()
{
    push(std::make_unique<SelectMenuScreen>(*this));
}

void Menus::clearWindow()
{
    push(std::make_unique<ClearWindowScreen>(*this));
}

} // namespace pop1snes
