#pragma once

// A picture of 320x200 pixels where each pixel is an index into a palette of
// 256 colours, as the VGA cards of the old PCs showed it. The games draw into
// it; the window shows it.

#include <array>
#include <cstdint>

namespace platform {

struct IndexedFrame {
    static constexpr int kWidth = 320;
    static constexpr int kHeight = 200;

    // One palette index a pixel, row by row from the top left corner
    std::array<uint8_t, kWidth * kHeight> pixels{};
    // 256 colours, 3 bytes each (red, green, blue, 0-255)
    std::array<uint8_t, 256 * 3> palette{};
};

} // namespace platform
