#pragma once

// Our own letters for Prince of Persia 2 (the original's fonts have only
// English letters): drawn for this project in the style of the game's, as
// text in .inc files compiled into the program ('#' ink, '.' none). The
// text: "above", "below", "lines", "space" and "gap" lines, then each
// letter, "= X n" and its rows, the first one at row n (0 is the top; the
// baseline is under row above - 1); "//" starts a comment. The marks over
// the letters (accents, the tilde, the diaeresis), the cedilla, and ¿ and ¡
// (? and ! turned round) are made by the program from them.
//
// Three fonts: the scenes' (their bar below, with a highlight right of the
// ink as FONT 11 draws it), the small one of the game's bar and our menu,
// and the scenes' big first letters, in the colours of the original's
// pictures (SHAP 25003-25007 of NIS.DAT).

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/pop2dos/canvas.h"
#include "core/pop2dos/font.h"

namespace pop2dos {

class OwnFont : public TextFont {
public:
    // Reads the text of a font; false if it has no letters
    bool parse(const char* text);

    int above() const override { return above_; }
    int below() const override { return below_; }
    int lineSpace() const override { return lineSpace_; }
    // The width of `text` (UTF-8), each letter with the gap after it;
    // letters it cannot write count nothing
    int width(const std::string& text) const override;
    // Draws `text` (UTF-8) from (left, top): the ink in `colour`
    void draw(Canvas& canvas, const std::string& text, int top, int left, uint8_t colour) const override;
    // The highlight of the same text: the points right of the ink (as the
    // scenes' FONT 11 has them)
    void drawHighlight(Canvas& canvas, const std::string& text, int top, int left, uint8_t colour) const;
    // A big first letter (the capitals' font) with its top-left at (left,
    // top), as the original's pictures colour theirs: the ink gold, its
    // last two points of each row light, the point after them black.
    // False if the font cannot write it
    bool drawCapital(Canvas& canvas, char32_t c, int top, int left) const;
    // The width of that big letter (0 if the font cannot write it)
    int capitalWidth(char32_t c) const;
    // True if the font can write every letter of `text` (UTF-8)
    bool canWrite(const std::string& text) const;

private:
    struct Glyph {
        int first = 0;                  // its first row
        std::vector<std::string> rows;  // '#' ink, '.' none
        int width = 0;
    };
    // A letter as written: its rows from row `top` (negative: over the
    // font's top, an accent on a capital)
    struct Letter {
        int top = 0;
        int width = 0;
        std::vector<std::string> rows;
        bool ink(int x, int y) const;   // y counted from the font's top
    };
    const Glyph* findGlyph(char32_t c) const;
    const Letter* letter(char32_t c) const;
    // Calls `each(letter, x)` for the letters of `text` from `left`
    template <typename Each>
    void walk(const std::string& text, int left, Each each) const;

    int above_ = 0, below_ = 0, lineSpace_ = 0, space_ = 4, gap_ = 1, thick_ = 1;
    std::map<char32_t, Glyph> glyphs_;
    mutable std::map<char32_t, Letter> letters_;   // made when first written
};

// Our fonts, read once: the scenes', the bar's and menu's, the capitals'
const OwnFont& sceneFont();
const OwnFont& barFont();
const OwnFont& capitalFont();

} // namespace pop2dos
