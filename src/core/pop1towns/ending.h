#pragma once

// The FM Towns game's end, after the princess's last scene (MAIN.COM
// 1000:082b): three pictures (ENDING1-3.DAT) with CD track 11; then nine
// clips of the game played by their own keys (kept in SUBPROG.COM), each
// closed by a black frame around part of the screen and the names of who
// made the game rising beside it (SUBPROG.COM's function 7, 3: its letters
// EFONT.DAT); then the palace (ENDING4.DAT), "The End" (ENDING5.DAT) and
// what moves on it (ENDING6.DAT); then to black. Its parts run as the game's
// SUBPROG task: each waits for its frames there.

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/pop1towns/gameCd.h"
#include "core/pop1towns/ownFonts.h"
#include "core/pop1towns/screen.h"
#include "util/blockingTask.h"

namespace pop1towns {

class Ending {
public:
    Ending(Screen& screen, util::BlockingTask& task) : screen_(screen), task_(task) {}

    // Its pictures and letters from the game disk, its texts and the
    // clips' keys from SUBPROG.COM (kept). False, with a reason, if one is
    // missing.
    bool load(const GameCd& cd, const std::vector<uint8_t>& subprogram, std::string& error);

    // Not the original's: the headings over the names (the first line of
    // each of the 9, "Original Game"...) in another language, written with
    // our letters (ownFonts), each with its middle where the original's was;
    // an empty one the original's
    void translateHeadings(const std::vector<std::u32string>& headings);

    // 1000:0852: to black, CD track 11, the three pictures (each drawn on
    // page 1 and dissolved onto page 0). In the task.
    void pictures();
    // SUBPROG.COM 2810:56bb: clip `clip`'s keys (1 to 9)
    void clipKeys(int clip, std::vector<uint8_t>& keys) const;
    // 2810:50ca, then 1000:095e: after clip `clip` (1 to 9), the black
    // frame and the names, on the page shown; that page copied to the
    // other one. In the task.
    void credits(int clip);
    // 1000:08da: the last names a while, then to black; the palace, "The
    // End" and what moves on it (2810:579f); to black. In the task.
    void finale();

    // A CD track (`repeat`), as INT 51h plays it
    std::function<void(int track, bool repeat)> onCdTrack;
    // A song of the game's table (1000:8722)
    std::function<void(int song)> onSong;
    // 1000:87c9: the music stopped
    std::function<void()> onStop;

private:
    // A character's width in EFONT.DAT (a space 16)
    int letterWidth(uint8_t c) const;
    // One of our letters or'ed in at `x` on the names' row `row`
    void ownLetter(const HeadingGlyph& glyph, int x, int row);
    // `count` frames waited (each one the task's)
    void frames(int count);
    // 1000:ac73: page 0 dissolved to black (16 steps of 3 frames)
    void toBlack();
    // A picture of the end (ENDINGn.DAT, from 1) drawn on `page` at `at`
    void draw(int number, int page, int at);
    // 2810:55b3: the pixels of a box cleared on the page shown
    void clearBox(int left, int top, int right, int bottom);
    // 2810:50db: the black frame closing in on clip `clip`'s window, 16
    // steps of 2 frames
    void closeIn(int clip);
    // 2810:51d3: clip `clip`'s names drawn as a mask, then risen into
    // their place a row at a time (2810:52fd)
    void names(int clip, int offset);
    // 2810:52a4: a letter of EFONT.DAT or'ed into the mask
    void letter(int glyph, int x, int row);
    // 2810:5328: a row more of each line of names
    void riseStep(int step, int offset);
    // 2810:5880: the next pictures of ENDING6.DAT on page 0
    void animate();
    // 2810:5804: page 1 dissolved onto page 0 in 64 steps (animating
    // unless `still`)
    void fineIn(bool still);
    uint16_t word(size_t at) const;

    Screen& screen_;
    util::BlockingTask& task_;
    std::vector<uint8_t> subprogram_;
    std::vector<std::u32string> headings_;   // translated (ours)
    std::vector<uint8_t> font_;                     // EFONT.DAT
    std::vector<std::vector<uint8_t>> pictures_;    // ENDING1-6.DAT
    std::vector<std::vector<uint8_t>> moving_;      // ENDING6.DAT's 12 pictures
    std::vector<uint8_t> mask_;                     // the names (the stack's segment)
    // The names' lines (2810:54f7): their left and row in the mask
    struct Line {
        int x = 0;
        int row = 0;
    };
    std::vector<Line> lines_;
    int column_ = 0;       // [54e7]: where the names go: a byte of the row
    int row_ = 0;          // [54e9]
    int left_ = 0;         // [54f3]: the lines' smallest left
    int right_ = 0;        // [54f5]: and largest right
    int sky_ = 0;          // [58da]: ENDING6's first moving picture (0-5)
    int other_ = 0;        // [58dc]: the second (6-11)
};

} // namespace pop1towns
