#pragma once

// The game's fonts (FONT resources of PRINCE.DAT): letters of one bit a
// pixel, like the first game's. FONT 10 is the body of the scenes' letters
// and FONT 11 their highlight, drawn over it in another colour.

#include <cstdint>
#include <string>
#include <vector>

#include "core/pop2dos/canvas.h"

namespace pop2dos {

// What writes a text: the game's font or ours (ownFont.h)
class TextFont {
public:
    virtual ~TextFont() = default;
    // Its height above the baseline, below it, and the space between lines
    virtual int above() const = 0;
    virtual int below() const = 0;
    virtual int lineSpace() const = 0;
    // The width of the text, each letter with the space after it
    virtual int width(const std::string& text) const = 0;
    // Draws the text from (left, top) in `colour`
    virtual void draw(Canvas& canvas, const std::string& text, int top, int left, uint8_t colour) const = 0;
};

class Font : public TextFont {
public:
    // Reads a FONT resource; false if it is damaged
    bool load(const std::vector<uint8_t>& data);

    int above() const override { return above_; }
    int below() const override { return below_; }
    int lineSpace() const override { return lineSpace_; }
    // The width of the text, each letter with the space after it (2129:53e2);
    // characters the font lacks count nothing
    int width(const std::string& text) const override;
    // Draws the text from (left, top): each letter's set bits in `colour`
    // (2129:4cd2 with the baseline at top + above())
    void draw(Canvas& canvas, const std::string& text, int top, int left, uint8_t colour) const override;

private:
    struct Letter {
        int width = 0, height = 0;
        std::vector<uint8_t> rows;   // (width + 7) / 8 bytes a row, the leftmost pixel in bit 7
    };
    const Letter* letter(char c) const;

    int first_ = 0;
    int above_ = 0, below_ = 0, lineSpace_ = 0, letterSpace_ = 0;
    std::vector<Letter> letters_;
};

} // namespace pop2dos
