#pragma once

// What the check of a version's folder found: the same for every version.
// Each version has its own check (knownFilesDos.h, knownFilesSnes.h,
// knownFilesTowns.h, knownFilesPop2.h), so
// that adding one never touches the others.

#include <string>
#include <vector>

// What a folder holds
enum class Edition {
    None,       // not the game's folder (no PRINCE.EXE, no ROM, no CD image)
    Unknown,    // the game's main file, but of another version (or changed)
    Dos10,      // Prince of Persia 1.0 for DOS (English)
    Dos10Es,    // Prince of Persia 1.0 for DOS translated to Spanish
    Dos13,      // Prince of Persia 1.3 for DOS (English)
    SnesUsa,    // Prince of Persia for the Super Nintendo, American ROM
    SnesJapan,  // Prince of Persia for the Super Nintendo, Japanese ROM
    TownsJapan, // Prince of Persia for the FM Towns, the Japanese CD
    Pop2Dos11,  // Prince of Persia 2 for DOS, 1.1 (English)
};

struct FolderCheck {
    Edition edition = Edition::None;
    std::vector<std::string> missing;    // files of that edition not found
    std::vector<std::string> different;  // found, but not of that edition
    std::string language;                // a copy translated already: the translation's code
    bool noCdMusic = false;              // a CD image without its music tracks (an .iso)
};
