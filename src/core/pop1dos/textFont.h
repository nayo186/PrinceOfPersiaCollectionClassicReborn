#pragma once
// The font inside PRINCE.EXE (the far pointer at DS:3152) and the drawing of
// a line of text in a rectangle, as 1cc8:3e99 lays it out.

#include <string>

#include "core/pop1dos/princeExe.h"
#include "platform/indexedFrame.h"

namespace pop1dos {

// A rectangle as the original keeps it: top, left, bottom, right.
struct TextRect {
    int top = 0;
    int left = 0;
    int bottom = 0;
    int right = 0;
};

// The rectangle stored at DS:offset (four words).
TextRect exeRect(const PrinceExe& exe, uint16_t offset);

// Width in pixels of a text (UTF-8; each character with its spacing).
int textWidth(const PrinceExe& exe, const std::string& text);

// Pixels of the font above and below the baseline.
int fontAbove(const PrinceExe& exe);
int fontBelow(const PrinceExe& exe);

// Draws one character with its baseline at y; returns its width.
int drawChar(const PrinceExe& exe, platform::IndexedFrame& frame, unsigned char c, int x, int y, int colour);

// Draws a line of text (UTF-8) with its baseline at y from x; returns the x
// after it. Letters with accents, the ñ, ¿ and ¡, which the font lacks, are
// its own letters with the mark drawn over them (or turned round). With
// `roomAbove` (lines with space between them, as in the menu) the marks go
// over the capitals; without it the capital is squashed to keep the mark
// inside the line.
int drawString(const PrinceExe& exe, platform::IndexedFrame& frame, const std::string& text, int x, int y,
               int colour, bool roomAbove = false);

// Draws one line in the rectangle: vertical -1 top, 0 centre, 1 bottom;
// horizontal -1 left, 0 centre, 1 right (1cc8:3de7).
void drawTextInRect(const PrinceExe& exe, platform::IndexedFrame& frame, const std::string& text,
                    const TextRect& rect, int vertical, int horizontal, int colour);

} // namespace pop1dos
