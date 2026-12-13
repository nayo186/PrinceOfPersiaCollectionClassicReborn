#pragma once

// Saving a frame to a picture file (test captures).

#include <string>

#include "platform/indexedFrame.h"

namespace platform {

// Writes the frame, 320x200 with its colours, as a BMP file. Returns false
// (with the reason in the log) if it fails.
bool saveFrameBmp(const IndexedFrame& frame, const std::string& path);

} // namespace platform
