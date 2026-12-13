#pragma once
// Letters of our own, drawn as text ('#' ink, '.' none) in .inc files that
// are compiled into the program: the story's pages in other languages and
// the letters the exe's font lacks (Cyrillic). The text: "above", "below",
// "space" and "gap" lines, then each letter, "= X n" and its rows, the first
// one at row n (0 is the top; the baseline is row `above`); "//" starts a
// comment.

#include <map>
#include <string>
#include <vector>

namespace pop1dos {

struct OwnGlyph {
    int first = 0;                  // its first row
    std::vector<std::string> rows;  // '#' ink, '.' none
    int width = 0;
};

struct OwnFont {
    int above = 0;                  // rows above the baseline
    int below = 0;                  // rows below it
    int space = 0;                  // between two words
    int gap = 1;                    // between two letters
    std::map<char32_t, OwnGlyph> glyphs;

    // The letter, or nullptr if the font lacks it
    const OwnGlyph* find(char32_t c) const;
};

// Reads the text of a font and adds its letters to `font` (so a font can be
// made of several texts: Latin, then Cyrillic)
void parseOwnFont(const char* text, OwnFont& font);

} // namespace pop1dos
