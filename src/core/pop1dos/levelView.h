#pragma once

// A level ready to be played: PRINCE.EXE's tables, the level and its
// graphics, loaded once.

#include <string>

#include "core/pop1dos/level.h"
#include "core/pop1dos/levelGraphics.h"
#include "core/pop1dos/princeExe.h"
#include "platform/indexedFrame.h"

namespace pop1dos {

class LevelView {
public:
    // Loads level `number` (0-15) from the game folder. Returns false if
    // something cannot be read; `error` says why.
    bool load(const std::string& gameFolder, int number, std::string& error);

    // Loads the level's graphics again (another graphics mode). Returns
    // false if they cannot be read; `error` says why.
    bool reloadGraphics(const std::string& gameFolder, std::string& error);

    int number() const { return number_; }
    const Level& level() const { return level_; }
    const PrinceExe& exe() const { return exe_; }
    const LevelGraphics& graphics() const { return graphics_; }

private:
    PrinceExe exe_;
    Level level_;
    LevelGraphics graphics_;
    int number_ = -1;
};

} // namespace pop1dos
