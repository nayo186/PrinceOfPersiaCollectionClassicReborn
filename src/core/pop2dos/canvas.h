#pragma once

// A picture of the screen's size (320x200, a palette index a pixel) and the
// game's ways of drawing on it: its pictures (SHAP), filled rectangles and
// copies from another canvas. Like the game's drawing ports (DS:2450),
// each canvas only draws inside its clipping rectangle.

#include <array>
#include <cstdint>
#include <vector>

#include "core/pop2dos/shape.h"

namespace pop2dos {

// A rectangle as the game keeps them (DS:13a0...): top, left, bottom,
// right; the bottom row and the right column are outside it
struct Rect {
    int top = 0, left = 0, bottom = 0, right = 0;
};

// The smallest rectangle holding both (2129:647e)
Rect unite(const Rect& a, const Rect& b);
// Two rectangles' common part (2129:5266): false if they have none
bool intersect(const Rect& a, const Rect& b, Rect& out);

// Ours (the smooth motion, play.h): one drawing on a canvas while it
// records, and whom it belongs to, to draw it again moved
struct DrawStep {
    // Still: nobody's, drawn again where it was; Body: a person's (or a
    // falling floor's) picture, whose place decides how it moves; Moves:
    // something that goes with its owner (a sword, a star); Covers: what
    // is drawn over the owner (the pieces in front of the tiles), in
    // place, only inside the owner's rectangle (cover) moved with it
    enum class Role { Still, Body, Moves, Covers };
    Role role = Role::Still;
    int owner = 0;
    Rect clip;
    Rect cover;               // Covers: the owner's rectangle when drawn
    bool fill = false;        // a filled rectangle (rect, colour), else a picture
    Rect rect;
    uint8_t colour = 0;
    Shape shape;
    int top = 0, left = 0;
    bool transparent = false;
};

// Where a canvas records its drawings (DrawStep), and what the next ones
// are
struct DrawRecord {
    std::vector<DrawStep> steps;
    int owner = 0;
    DrawStep::Role role = DrawStep::Role::Still;
    Rect bounds;              // the canvas' clipping rectangle when it began
    Rect cover;               // the owner's rectangle, for the Covers steps
    bool onlyRecord = false;  // keep the drawings without drawing them
    bool paused = false;      // draw without keeping
};

struct Canvas {
    static constexpr int kWidth = 320;
    static constexpr int kHeight = 200;

    std::array<uint8_t, kWidth * kHeight> pixels{};
    Rect clip = {0, 0, kHeight, kWidth};
    // Ours: while not null, the pictures and filled rectangles drawn are
    // also kept there (not the copies nor the letters)
    DrawRecord* record = nullptr;

    // The pixel at (x, y), which must be on the canvas
    uint8_t& at(int x, int y) { return pixels[size_t(y) * kWidth + x]; }
    uint8_t at(int x, int y) const { return pixels[size_t(y) * kWidth + x]; }
    // True if (x, y) is inside the clipping rectangle
    bool inside(int x, int y) const
    {
        return y >= clip.top && y < clip.bottom && x >= clip.left && x < clip.right;
    }
};

// Fills the rectangle (inside the clipping one) with a colour (2129:6632)
void fillRect(Canvas& canvas, const Rect& rect, uint8_t colour);

// Draws a picture with its top left corner at (top, left) (2e99:0876): all
// its pixels, or with `transparent` (the game's mode 10) not those of 0
void drawShape(Canvas& canvas, const Shape& shape, int top, int left, bool transparent);

// Copies the rectangle of `from` to the same place of `to` (2129:4cb0,
// mode 0)
void copyRect(const Canvas& from, Canvas& to, const Rect& rect);

// Ours (the smooth motion): draws a recorded step again, its owner's
// moved by (dx, dy): a Body or Moves step with its clipping rectangle,
// kept inside `bounds`; a Covers step in place, inside its clipping
// rectangle and its owner's rectangle moved
void drawStep(Canvas& canvas, const DrawStep& step, int dx, int dy, const Rect& bounds);

} // namespace pop2dos
