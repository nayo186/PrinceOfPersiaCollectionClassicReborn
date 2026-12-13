#pragma once

// The files of each version the collection knows, by size and CRC-32, to
// tell which version a folder holds and whether its files are all there and
// as they should be. Only the files the engine reads (not SETUP.EXE).
// Prince of Persia for DOS: 1.0 and 1.3 share most files; PRINCE.EXE tells
// them apart.

#include <string>
#include <vector>

// What a folder holds
enum class Edition {
    None,       // no PRINCE.EXE: not the game's folder
    Unknown,    // a PRINCE.EXE of another version (or changed)
    Dos10,      // Prince of Persia 1.0 for DOS (English)
    Dos13,      // Prince of Persia 1.3 for DOS (English)
};

struct FolderCheck {
    Edition edition = Edition::None;
    std::vector<std::string> missing;    // files of that edition not found
    std::vector<std::string> different;  // found, but not of that edition
};

// Reads the folder's files (a few hundred KB) and says what it holds
FolderCheck checkDosFolder(const std::string& folder);
