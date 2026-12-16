#pragma once

// Filters that enlarge a picture of the game (0xRRGGBB pixels) before the
// window shows it, as many old-game players and emulators offer: smooth
// edges instead of square pixels. Nothing of the game; the window uses them.

#include <cstdint>
#include <vector>

namespace util {

enum class PictureFilter {
    None,       // the pixels as they are (square and sharp)
    Soft,       // enlarged smoothly (bilinear): softer, a little blurred
    Scale4x,    // Scale2x (AdvanceMAME) twice: the stairs of the edges rounded, no new colours
    Xbrz,       // xBRZ 4x: curves and slopes redrawn smooth (ThirdParty/xBRZ)
};

constexpr int kPictureFilters = 4;

// How many times larger the filter makes the picture (1: the window does it)
int pictureFilterScale(PictureFilter filter);

// Enlarges `source` (width x height) with the filter into `target`
// (pictureFilterScale times wider and higher). Only for Scale4x and Xbrz.
void applyPictureFilter(PictureFilter filter, const std::vector<uint32_t>& source, int width, int height,
                        std::vector<uint32_t>& target);

} // namespace util
