#pragma once

// The player's FM Towns CD (Riverhill Soft, 1992, Japanese): the image in
// the game's folder (a .cue, a .ccd or an .iso: util/cdImage), told by the CRC-32 of
// its MAIN.COM, and the files the game reads: those of the CD's data track
// and those of its game disk (PRI1.DAT). Nothing of the CD is in the code.

#include <cstdint>
#include <string>
#include <vector>

#include "core/pop1towns/gameDisk.h"
#include "util/cdImage.h"

namespace pop1towns {

class GameCd {
public:
    // Finds the CD's image in the folder and reads its game disk. False,
    // with a reason in `error`, if there is none or it is another CD.
    bool open(const std::string& folder, std::string& error);

    // MAIN.COM, the game's program (its tables are read from it)
    const std::vector<uint8_t>& mainProgram() const { return main_; }
    // The CD's image (its audio tracks)
    const util::CdImage& image() const { return image_; }
    // A file of the CD's data track ("RHLOGO.DAT"). False if there is none.
    bool cdFile(const std::string& name, std::vector<uint8_t>& data) const;
    // A file of the game disk ("TITLE.DAT"). False if there is none.
    bool diskFile(const std::string& name, std::vector<uint8_t>& data) const;

private:
    util::CdImage image_;
    GameDisk disk_;
    std::vector<uint8_t> main_;
};

} // namespace pop1towns
