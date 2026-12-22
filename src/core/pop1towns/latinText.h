#pragma once

// The translations' letters in the FM Towns game: Latin and Cyrillic ones
// (townsLatin.inc, from the same free font as the Japanese ones), each as
// wide as it is, with the marks of the accented ones drawn over them
// (util::splitLetter), and drawn as the game draws its own (bold, with
// their outline). In the game's texts a translation's letter takes two
// bytes, as a Japanese one: kLatin and its Latin-1 code, or kCyrillic and
// the low byte of its code (U+04xx); codes the Japanese texts never use.
// kColumn and a number moves to that byte of the line (to keep the places
// where the menus write their numbers and names).

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace pop1towns {

constexpr uint8_t kLatin = 0xf0;    // then a Latin-1 letter
constexpr uint8_t kColumn = 0xf1;   // then the byte of the line to go to
constexpr uint8_t kCyrillic = 0xf2; // then a Cyrillic letter's code - 0x400
constexpr int kLatinGap = 2;        // between two letters (with the bold pixel)
constexpr int kLatinSpace = 5;      // a space's width

// Whether a byte starts one of our letters; the letter it and the next
// byte make
inline bool isOwnLetter(uint8_t lead) { return lead == kLatin || lead == kCyrillic; }
inline char32_t ownLetter(uint8_t lead, uint8_t trail)
{
    return lead == kCyrillic ? char32_t(0x400 + trail) : char32_t(trail);
}

// A letter's rows: the 16 of the cell and one above it (row 0, for the
// capitals' accents); the leftmost pixel in the highest bit, before the
// bold one. And how far the next one goes. False for a letter there is not
constexpr int kLatinAbove = 1;
struct LatinGlyph {
    std::array<uint16_t, 16 + kLatinAbove> rows{};
    int advance = 0;
};
bool latinGlyph(char32_t code, LatinGlyph& glyph);

// How wide a text in the game's bytes is (its widest line, in pixels, as
// the windows write it) and how many lines it has
int textWidth(const std::vector<uint8_t>& text, int& lines);

// A translation's text (UTF-8) in the game's bytes, 0 ended: its letters
// (Latin-1 and Cyrillic), '|' a new line (0x0D), "[n]" byte n of the line, "{c}" the
// character c as the original writes it (FONT.DAT's letters, '#' its key),
// the Japanese signs the menus use (【】：−〜・) as they are
std::vector<uint8_t> encodeText(const std::string& text);

// A page of text (the story, the words over the princess's room) in lines
// as wide as the original's (`width` pixels): each part between '|' a
// paragraph starting with a wide space, each line ended with CR LF; 0 0 at
// the end
std::vector<uint8_t> encodePage(const std::string& text, int width);

} // namespace pop1towns
