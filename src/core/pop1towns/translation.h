#pragma once

// The FM Towns game's texts in another language (Languages/pop1towns-
// <code>.txt, util/translation): which of SUBPROG.COM's Japanese texts each
// key takes the place of (see docs/POP1_FMTOWNS.md, "Los textos"). Without
// a file, or a key the file has not, the original's.

#include <cstdint>
#include <string>
#include <vector>

#include "core/pop1towns/menuWindow.h"
#include "core/pop1towns/playRam.h"
#include "util/translation.h"

namespace pop1towns {

// The menus' and messages' texts, given to their windows
void translateMenus(const util::Translation& translation, MenuWindow& window);

// Not the original's: the texts of our items and windows in the game's
// menu (core/pop1towns/menus), in the game's bytes: the translation's, or
// our Japanese. `fromLauncher`: "back to the launcher", else "quit the
// program".
struct OwnMenuTexts {
    std::vector<uint8_t> options;     // the game's menu's item "options"
    std::vector<uint8_t> leave;       // its last item
    std::vector<uint8_t> optionList;  // sound, video, controls
    std::vector<uint8_t> sound;       // music's volume, effects' volume
    std::vector<uint8_t> video;       // full screen, soft filter, FPS
    std::vector<uint8_t> controls;    // keyboard, pad
    std::vector<uint8_t> keys;        // up, down, left, right, action, restore
    std::vector<uint8_t> pad;         // action, jump, menu, restore
};
OwnMenuTexts ownMenuTexts(const util::Translation& translation, bool fromLauncher);

// The story's four pages and the words over the princess's room, put in
// `texts` (a copy of SUBPROG.COM, for the scenes that write them) past the
// program's end, its tables pointed at them
void translatePages(const util::Translation& translation, std::vector<uint8_t>& texts);

// The signs over the room (push space, the level, the time left), given
// to the game's memory: in capitals, written with our letters (ownFonts),
// '%' the number
void translateSigns(const util::Translation& translation, PlayRam& ram);

// The end's headings over the names ("ending.1" to "ending.9": Original
// Game, Programming...), to be written with our letters (ownFonts); empty
// where the file has none
std::vector<std::u32string> endingHeadings(const util::Translation& translation);

} // namespace pop1towns
