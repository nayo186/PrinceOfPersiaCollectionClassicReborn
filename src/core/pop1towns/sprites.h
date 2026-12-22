#pragma once

// The FM Towns version's characters: the pictures of an unpacked CHTAB*.DAT
// and how MAIN.COM draws them (1000:7151 and its kin): over what the page
// shows, through the picture's own mask and the screen's (what stands in
// front, such as the pillars of the princess's room). See
// docs/POP1_FMTOWNS.md, "Los muñecos".

#include <cstdint>
#include <vector>

#include "core/pop1towns/screen.h"

namespace pop1towns {

// A picture's size: its width in bytes (8 pixels) and its height in rows
struct SpriteSize {
    int width = 0;
    int height = 0;
};

// The colours a picture may be drawn in: its own; all white where it has
// no green and black elsewhere (1000:7f84, the kid hurt); or with its pure
// green turned blue (1000:8004, a guard)
enum class SpriteEffect { None, Flash, Guard };

class SpriteTable {
public:
    // Keeps an unpacked CHTAB*.DAT: a word with the number of pictures,
    // then for each an offset and a segment (in 16 bytes) of its data.
    // False if it is too short for that list.
    bool load(std::vector<uint8_t> unpacked);
    // The size of picture `index` (from 0); 0 x 0 if there is none
    SpriteSize size(int index) const;
    // Draws picture `index` with its left at pixel `x` (a multiple of 4;
    // not the original's: any other, for the smooth motion)
    // and its top at `row`, turned left to right if `mirrored`; a pixel is
    // drawn where both its mask and `screenMask` (a bit a pixel, 80 bytes a
    // row, as the page) have a 1. Bytes past the right edge are not drawn.
    void draw(Page& page, const std::vector<uint8_t>& screenMask, int index, int x, int row, bool mirrored) const;
    // The same as the play draws (1000:6b9b and the 9 ways it calls): the
    // left at `x` in steps of 4 pixels (odd: half a byte to the right), the
    // picture's first `cut` rows left out and the next one at `row`, all
    // clipped to the screen (either side may be outside it)
    // Not the original's: `pixels` (0 to 3) more to the right, for the
    // smooth motion between steps.
    void drawAt(Page& page, const std::vector<uint8_t>& screenMask, int index, int x, int row, bool mirrored, int cut = 0,
                SpriteEffect effect = SpriteEffect::None, int pixels = 0) const;
    // Not the original's: the middle of picture `index`'s pixels (by its
    // mask, the first `cut` rows left out) in pixels from its left, turned
    // if `mirrored`; -1 if it has none
    double middle(int index, bool mirrored, int cut = 0) const;

private:
    // Where picture `index`'s data starts (its width and height), or 0
    size_t start(int index) const;

    std::vector<uint8_t> data_;
    int count_ = 0;
};

} // namespace pop1towns
