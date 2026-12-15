#pragma once

// Saving a frame to a picture file (test captures).

#include <string>

#include "platform/indexedFrame.h"
#include "platform/rgbFrame.h"

namespace platform {

// Writes the frame, 320x200 with its colours, as a BMP file. Returns false
// (with the reason in the log) if it fails.
bool saveFrameBmp(const IndexedFrame& frame, const std::string& path);

// The same for a frame with its own colours, at its own size.
bool saveFrameBmp(const RgbFrame& frame, const std::string& path);

} // namespace platform
