#pragma once

// A page of the story in the crystal ball, as SUBPROG.COM plays it
// (function 0xE with DX=0, 2810:37ab): its Japanese text rising under the
// ball a row every 4 frames, each line with a black outline and a colour
// from yellow to white, fading at the top and the bottom; the two pages of
// the screen drawn in turns. On the second page the garden's pool moves
// (OPEN11, OPEN12), on the fourth the tower (OPEN32, OPEN33). The game's
// work memory (its segment [f2cd]) is kept as the game lays it out.

#include <cstdint>
#include <string>
#include <vector>

#include "core/pop1towns/kanjiFont.h"
#include "core/pop1towns/screen.h"

namespace pop1towns {

class StoryScene {
public:
    // Keeps SUBPROG.COM (its texts and tables) and the letters. False,
    // with a reason in `error`, if SUBPROG.COM is too short.
    bool load(const std::vector<uint8_t>& subprogram, const KanjiFont& font, std::string& error);

    // Starts page `page` (0-3) over what page 0 shows; `first` and
    // `second` are the pictures that move on pages 1 and 3 (empty on the
    // others), drawn on page 1 to keep their frames
    void start(Screen& screen, int page, const std::vector<uint8_t>& first, const std::vector<uint8_t>& second);
    // A frame of it; false when it has ended
    bool tick(Screen& screen);

private:
    // 2810:3984: the picture that moves, on the page being drawn
    void animate(Screen& screen);
    // 2810:3ae4: the text's rows, on the page being drawn
    void drawText(Screen& screen);
    // 2810:3f32: the rows one up, and the next row (or line) at the bottom
    void scroll();
    // 2810:4326, 2810:435a: a line of text in slot `slot` and its outline
    void renderLine(int slot);

    uint16_t word(size_t at) const;        // a word of the work memory
    void setWord(size_t at, uint16_t value);

    const std::vector<uint8_t>* subprogram_ = nullptr;
    const KanjiFont* font_ = nullptr;
    std::vector<uint8_t> work_;            // the segment [f2cd], 64 KB
    std::vector<uint8_t> frames_;          // the moving picture's frames (the stack segment)
    int page_ = 0;
    int writePage_ = 0;                    // [cda3]: the page being drawn
    uint16_t lineRow_ = 0;                 // [b200]
    uint16_t slot_ = 0;                    // [b202]
    uint16_t text_ = 0;                    // [b204]: the next character in SUBPROG.COM
    uint16_t animations_ = 0;              // [b20a]
    bool started_ = false;                 // past the first wait
    int frame_ = 0;
};

} // namespace pop1towns
