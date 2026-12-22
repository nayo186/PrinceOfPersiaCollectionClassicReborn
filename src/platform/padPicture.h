#pragma once

// The pad's picture of the controls' menus (ours: assets/padPicture.png, a
// pad with the Xbox's layout, made into padPicture.inc by
// tools/padPicture.py), drawn on a picture with transparency finer than the
// games' pixels (setFrameOverlay), and the lines that point at its buttons.

#include <array>
#include <cstdint>

#include "platform/rgbFrame.h"

namespace platform {

// Its size, in its own pixels
int padPictureWidth();
int padPictureHeight();

// Its 16 colours as drawn (0xFFRRGGBB): a gold outline, a dark blue-grey
// inside, black around it
std::array<uint32_t, 16> padPictureColours();

// Its colours made again in a game's own (0xRRGGBB): its gold outline in
// `outline`, its dark inside in `inside`, what is around it see-through.
// Each colour is taken as a mix of the outline and the inside over black,
// and made again of the new ones
std::array<uint32_t, 16> padPictureColours(uint32_t outline, uint32_t inside);

// Draws it on `picture` with its top left corner at x, y, in these colours
// (0xAARRGGBB, by the colours of padPictureColours; their pixels replace
// what was there)
void drawPadPicture(RgbFrame& picture, int x, int y, const std::array<uint32_t, 16>& colours);

// The middle of a button in it (its own pixels), by PadButton; and, as
// kPadPictureDpad, the directional pad's
constexpr int kPadPictureDpad = 12;
void padPicturePoint(int button, float& x, float& y);

// A line of this width (in the picture's pixels) on a picture with
// transparency, over what is there, its edges smooth; from a point to
// itself, a round dot
void drawOverlayLine(RgbFrame& picture, float x0, float y0, float x1, float y1, float width, uint32_t colour);

} // namespace platform
