#pragma once

// The image sets a level uses, as load_level_graphics (1000:0e70) loads
// them for VGA: set 0 (the swords in the hands; PRINCE.DAT), set 1 (flames,
// potions; PRINCE.DAT), set 2 (the prince; KID.DAT), set 5 (the level's
// guard: GUARD, FAT, SKEL, VIZIER or SHADOW.DAT), set 6 (the scenery, with
// the extra images of load_more_opt_graf) and set 7 (the walls); the level's
// colour variation of the scenery (1.3), and the guards' colours.

#include <array>
#include <string>
#include <vector>

#include "core/pop1dos/imageSet.h"
#include "core/pop1dos/princeExe.h"

namespace pop1dos {

struct LevelGraphics {
    // By the original's slot number (chtab_addrs, DS:4534); unused slots empty
    std::array<ImageSet, 10> sets;
    // 0 dungeon, 1 palace (tbl_level_type, DS:256)
    int levelType = 0;
    // The level's guard (tbl_guard_type, DS:392): 0 guard, 1 fat guard,
    // 2 skeleton, 3 vizier, 4 shadow, -1 none
    int guardType = -1;
    // The guards' colours (PRINCE.DAT resource 10, loaded at 1000:0313):
    // colour n (1-7) is 48 bytes from (n - 1) * 48, for palette row 8
    std::vector<uint8_t> guardPalettes;
};

// Loads the graphics of level `number` from the game folder. Returns false
// if a file cannot be read; `error` says why.
bool loadLevelGraphics(const std::string& gameFolder, const PrinceExe& exe, int number,
                       LevelGraphics& graphics, std::string& error);

// Loads the graphics of a cutscene, as 1000:3638 loads them from PV.DAT:
// set 3 the princess (800, palette row 9), set 4 the vizier (850) or, with
// `princessInCutscenes`, the princess's other images (900; row 10), set 8
// the room (950, row 13: the room itself is image 0, then the pillar, the
// hourglass and its sand) and set 9 the rug (980, row 14); with sets 1 (the
// torches' flames) and 2 (the prince) as a level has them. Returns false if
// a file cannot be read; `error` says why.
bool loadCutsceneGraphics(const std::string& gameFolder, bool princessInCutscenes, LevelGraphics& graphics,
                          std::string& error);

// Puts the colours of the loaded sets into the frame's palette.
void setLevelPalette(const LevelGraphics& graphics, platform::IndexedFrame& frame);

} // namespace pop1dos
