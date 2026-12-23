#pragma once

// Prince of Persia 2 for DOS: the game's folder (as installed) or an image
// of its CD in it (the game in its root, in PRINCE2 or in PRINCE\PRINCE2),
// told by the CRC-32 of its PRINCE.EXE, with its .DAT files checked too.

#include "knownFiles.h"

// The folder's copy; None if there is no PRINCE.EXE (nor a CD image with
// one), Unknown if it is another version's
FolderCheck checkPop2Folder(const std::string& folder);
