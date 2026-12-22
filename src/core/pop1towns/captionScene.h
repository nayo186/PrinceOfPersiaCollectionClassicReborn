#pragma once

// Words over a picture, as SUBPROG.COM shows them (function 0xE with DX=1,
// 2810:3fd0): the screen darkened (every other pixel black, in 16 steps),
// then the text's lines one under another, each dissolved in with its
// black outline and its colours from yellow to white, and a long wait. The
// princess's scene ends with it (text 0: Jaffar's choice and the hour).

#include <cstdint>
#include <string>
#include <vector>

#include "core/pop1towns/kanjiFont.h"
#include "core/pop1towns/screen.h"

namespace pop1towns {

class CaptionScene {
public:
    // Keeps SUBPROG.COM (its texts and tables) and the letters. False,
    // with a reason in `error`, if SUBPROG.COM is too short.
    bool load(const std::vector<uint8_t>& subprogram, const KanjiFont& font, std::string& error);

    // Starts text `text` on page 0 (shown)
    void start(int text);
    // A frame of it; false when it has ended
    bool tick(Screen& screen);

private:
    enum class Phase { Darken, Line, Pause, End, Done };
    uint16_t word(size_t at) const;   // of SUBPROG.COM
    // 2810:4051: step `step` (0-15) of the darkening
    void darken(Screen& screen, int step) const;
    // 2810:40ea: step `step` (0-15) of the line's dissolve
    void drawLine(Screen& screen, int step) const;
    // The next line and the first step of its dissolve
    void beginLine(Screen& screen);

    const std::vector<uint8_t>* subprogram_ = nullptr;
    const KanjiFont* font_ = nullptr;
    std::vector<uint8_t> work_;   // the segment 0xb000: the line and its outline
    uint16_t text_ = 0;           // [a00]: the next character
    int at_ = 0;                  // [a04]: where the line goes on the page
    int lineStep_ = 0;            // [a06]: from a line to the next
    Phase phase_ = Phase::Done;
    int frames_ = 0;
};

} // namespace pop1towns
