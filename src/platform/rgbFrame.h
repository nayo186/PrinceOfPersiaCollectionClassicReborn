#pragma once

// A picture where each pixel has its own colour (no palette), of any size:
// the consoles' frames (the Super Nintendo's 256x224). The games draw into
// it; the window shows it, like an IndexedFrame.

#include <cstdint>
#include <vector>

namespace platform {

struct RgbFrame {
    int width = 0;
    int height = 0;
    // 0xRRGGBB a pixel, row by row from the top left corner
    std::vector<uint32_t> pixels;
};

} // namespace platform
