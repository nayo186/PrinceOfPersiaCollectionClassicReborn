#pragma once

// Saving sound to a WAV file (test recordings).

#include <cstdint>
#include <string>
#include <vector>

namespace platform {

// Writes 16-bit stereo samples (left, right) at `rate` a second as a WAV
// file. Returns false (with the reason in the log) if it fails.
bool saveWav(const std::vector<int16_t>& stereo, int rate, const std::string& path);

} // namespace platform
