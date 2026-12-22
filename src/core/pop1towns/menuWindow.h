#pragma once

// The FM Towns game's windows, as SUBPROG.COM draws them for its menus and
// messages: the box with its golden frame and shadow (2810:0071), the
// window under it darkened, the texts (Japanese letters from the font,
// the others from FONT.DAT, 2810:0388), the item chosen with the keys,
// blinking (2810:1ecf), and the keys as it reads them (2810:1f83; the
// keyboard's codes, 2810:21df). Its code waits in loops for the next
// frames: it runs as a util::BlockingTask, which wait() hands back to the
// game for a frame. The window's place is in MAIN.COM's memory, as the
// program keeps it (0xf02a-0xf032).

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <vector>

#include "core/pop1towns/kanjiFont.h"
#include "core/pop1towns/playRam.h"
#include "core/pop1towns/screen.h"
#include "util/blockingTask.h"

namespace pop1towns {

namespace menu {
// MAIN.COM's words for the window
constexpr uint16_t kLeft = 0xf02a;     // in bytes (8 pixels)
constexpr uint16_t kTop = 0xf02c;      // in rows: its first line of text 2 rows below
constexpr uint16_t kRight = 0xf02e;
constexpr uint16_t kBottom = 0xf030;
constexpr uint16_t kText = 0xf032;     // the text's address
constexpr uint16_t kChoice = 0xf198;   // the item chosen
// The FM Towns keyboard's codes the game knows (its key code - 1 is what
// 2810:21df gives)
constexpr uint8_t kKeyEscape = 0x01;
constexpr uint8_t kKeyBackSpace = 0x0f;
constexpr uint8_t kKeyReturn = 0x1d;
} // namespace menu

class MenuWindow {
public:
    // `subprogram` is a copy of SUBPROG.COM that the menus may change (they
    // keep some of their data in it); `typed` the keyboard's codes pressed
    MenuWindow(PlayRam& ram, Screen& screen, std::vector<uint8_t>& subprogram, const KanjiFont& font,
               util::BlockingTask& task, std::deque<uint8_t>& typed)
        : ram_(ram), screen_(screen), cs_(subprogram), font_(font), task_(task), typed_(typed)
    {
    }

    // 2810:2a93: the page drawn on
    void writePage(int page) { page_ = page & 1; }
    // The window at those places (left and right in bytes, top and bottom
    // in rows) with its text at `text` of SUBPROG.COM (2810:0071)
    void open(int left, int top, int right, int bottom, uint16_t text);
    // 2810:0071: the window as MAIN.COM's words 0xf02a-0xf032 say
    void open();
    // 2810:038c: a line of text at `text` of MAIN.COM's memory (0
    // ended), from the window's top
    void textFromRam(uint16_t text);
    // 2810:0388: the same from SUBPROG.COM, at 0xf032
    void text();
    // 2810:1ecf: one of `count` items chosen (0xf198 the one shown first and
    // kept); -1 if B (or Esc) was pressed
    int choose(int count);
    // 2810:1c23: the keys pressed when one is
    uint8_t waitKey();
    // 2810:1f83: two frames waited; the keys pressed since the last call
    uint8_t pressed();
    // 2810:2098: item `item` shown as chosen
    void lookChosen(int item);
    // 2810:20df: item `item` shown as not chosen
    void lookNormal(int item);
    // 2810:211c: item `item`'s colours turned over
    void invertItem(int item);
    // 2810:06a1 (in 2810:0688): item `item` out of its chosen look (an
    // empty place cannot be chosen)
    void greyItem(int item);
    // 2810:1fbf: a key for typing a name: a letter, 0x0d Return (also the
    // pad's A), 8 Back Space, 0x7f Delete, 0x1c right, 0x1d left, 0 the
    // pad's B; waits a frame at a time for one
    uint8_t typedKey();
    // 2810:22a1: a letter of FONT.DAT at `di` of the page (16 rows)
    void fontLetter(uint16_t di, uint8_t letter);
    // 2810:1ea1: 2 bytes x 16 rows at `di` turned into the window's blue
    void clearCell(uint16_t di);
    // 2810:0dae's: 1 byte x 16 rows at `di` turned over (the name's cursor)
    void invertCell(uint16_t di);
    // 2810:23d4: both pages cleared, page 0 shown (0xcda2, 0xcda3 0)
    void clearPages();
    // A frame handed back to the game
    void frame() { task_.wait(); }
    // SUBPROG.COM's bytes (to read and change its data)
    std::vector<uint8_t>& subprogram() { return cs_; }
    // A translation's text (latinText's bytes) written in place of the one
    // at `text` of SUBPROG.COM; `variant` 1 for its other one (the list of
    // saved games when loading)
    void translate(uint16_t text, std::vector<uint8_t> bytes, int variant = 0)
    {
        translated_[uint32_t(variant) << 16 | text] = std::move(bytes);
    }
    // Not the original's: line `line` (from 0) of SUBPROG.COM's text at
    // `text` left out (a translation of it has it already left out)
    void dropLine(uint16_t text, int line);
    // Not the original's (its windows stay, darkened, after they are left):
    // the page drawn on and which window is the last, as they are now, to
    // be put back when the windows opened after them are left
    struct Kept {
        Page page;
        std::array<uint16_t, 5> last{};
    };
    Kept keep() const;
    void putBack(const Kept& kept);
    // Which of the text's translations is written from now on
    void useVariant(uint16_t text, int variant) { variants_[text] = variant; }
    // The bytes written for the text at `text`: its translation's, or
    // SUBPROG.COM's (up to its 0, included)
    std::vector<uint8_t> textBytes(uint16_t text) const;
    // The width in pixels of the text at `text` (the widest line)
    int textPixels(uint16_t text) const;

private:
    // The planes as port 0xFF81 picks them: written by its low 4 bits
    // (plane 3 is not shown: ignored), read from its bits 6-7
    void planes(uint8_t value) { planes_ = value; }
    uint8_t get(uint16_t di) const;
    void put(uint16_t di, uint8_t value);
    // 2810:0129: the last window darkened; this one kept as the last
    void darkenLast();
    // 2810:01a6: the frame at `bp` (its shadow with `pattern` 0xaaaa)
    void frame(uint16_t bp, uint16_t pattern);
    void corners(uint16_t& si, uint16_t bp, uint16_t pattern, int width);  // 2810:025c
    void piece(uint16_t& si, uint16_t& di, uint16_t pattern);              // 2810:0293
    void across(uint16_t& si, uint16_t di, uint16_t pattern, int width);   // 2810:0342
    void down(uint16_t& si, uint16_t di, uint16_t pattern);                // 2810:030f
    void inside(uint16_t bp, int width);                                    // 2810:02d9
    void patternByte(uint16_t& di, uint8_t bits);                           // 2810:0353
    // 2810:0394: the text at the window's top, from SUBPROG.COM or from
    // MAIN.COM's memory
    void drawText(bool fromRam);
    void kanji(uint16_t di, uint16_t shiftJis);                             // 2810:2247
    // A translation's letter at `di` and `shift` pixels further (white,
    // bold); how far the next one goes
    int latin(uint16_t di, int shift, char32_t code);
    uint16_t itemPlace(int item, int& width) const;                         // 2810:2184
    // 2810:21ad: the keyboard's Esc as B, its 0x0e as the pad's A
    void keyboardKeys();
    // 2810:21df: the next keyboard code - 1, -1 if none
    int keyboard();
    uint16_t word(uint16_t at) const { return uint16_t(cs_[at] | cs_[uint16_t(at + 1)] << 8); }

    PlayRam& ram_;
    Screen& screen_;
    std::vector<uint8_t>& cs_;
    const KanjiFont& font_;
    util::BlockingTask& task_;
    std::deque<uint8_t>& typed_;
    int page_ = 0;
    uint8_t planes_ = 1;
    uint8_t colours_[4] = {};   // cs:28be: the frame's colour for each plane
    int blink_ = 0;             // 0xf19c
    std::map<uint32_t, std::vector<uint8_t>> translated_;
    std::map<uint16_t, int> variants_;
};

} // namespace pop1towns
