#pragma once

// Prince of Persia for the Super Nintendo: one file, the ROM, told by its
// CRC-32 (the American or the Japanese one).

#include "knownFiles.h"

// The folder's ROM (a .sfc or .smc of 1 MB, with or without a copier's
// 512-byte header); None if there is no such file, Unknown if it is another
// ROM
FolderCheck checkSnesFolder(const std::string& folder);
