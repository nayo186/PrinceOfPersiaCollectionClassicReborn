#pragma once

// Reading whole files into memory.

#include <cstdint>
#include <string>
#include <vector>

namespace util {

// Reads the whole file at `path` (UTF-8) into `data`. Returns false if it
// cannot be opened or read.
bool readWholeFile(const std::string& path, std::vector<uint8_t>& data);

} // namespace util
