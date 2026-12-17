#pragma once

// Reading whole files into memory.

#include <cstdint>
#include <string>
#include <vector>

namespace util {

// The file at `path` (UTF-8); if there is none, the one in its folder whose
// name differs only in capitals (on Linux PRINCE.EXE and prince.exe are not
// the same file; the games' copies come either way). `path` if neither.
std::string findFileAnyCase(const std::string& path);

// Reads the whole file at `path` (UTF-8, its name in any case:
// findFileAnyCase) into `data`. Returns false if it cannot be opened or read.
bool readWholeFile(const std::string& path, std::vector<uint8_t>& data);

} // namespace util
