#pragma once

// The files of Prince of Persia for DOS, by size and CRC-32, to tell which
// version a folder holds and whether its files are all there and as they
// should be. Only the files the engine reads (not SETUP.EXE). 1.0 and 1.3
// share most files; PRINCE.EXE tells them apart.

#include "knownFiles.h"

// Reads the folder's files (a few hundred KB) and says what it holds
FolderCheck checkDosFolder(const std::string& folder);
