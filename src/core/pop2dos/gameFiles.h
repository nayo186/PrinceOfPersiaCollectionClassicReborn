#pragma once

// The player's copy of Prince of Persia 2 for DOS: the game's folder (with
// PRINCE.EXE and its .DAT files, as installed on a hard disk) or an image of
// its CD in that folder (.cue, .ccd or .iso: util/cdImage), with the game
// in its root, in PRINCE2 or in PRINCE\PRINCE2 (the 1998 CD). Only read:
// nothing of the copy is in the code.

#include <cstdint>
#include <string>
#include <vector>

#include "util/cdImage.h"

namespace pop2dos {

class GameFiles {
public:
    // Finds the game in the folder. False, with a reason in `error`, if it
    // is not there.
    bool open(const std::string& folder, std::string& error);

    // A file of the game ("NIS.DAT", any case). False if there is none.
    bool read(const std::string& name, std::vector<uint8_t>& data) const;
    // Where the game was found (the folder, or the image and its folder)
    const std::string& place() const { return place_; }
    // The CRC-32 of its PRINCE.EXE (which version it is)
    uint32_t programCrc() const { return programCrc_; }

private:
    std::string folder_;   // the folder's files; empty if the game is in an image
    bool inImage_ = false;
    util::CdImage image_;
    std::string imageFolder_;   // inside the image ("PRINCE/PRINCE2/")
    std::string place_;
    uint32_t programCrc_ = 0;
};

} // namespace pop2dos
