#pragma once

// Prince of Persia for the FM Towns: the image of its CD (a .cue or .ccd
// with its .img), told by the CRC-32 of the program on it (MAIN.COM), with
// the game disk inside it (PRI1.DAT) checked too.

#include "knownFiles.h"

// The folder's CD image; None if there is no image of a CD, Unknown if it
// is another CD
FolderCheck checkTownsFolder(const std::string& folder);
