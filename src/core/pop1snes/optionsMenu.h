#pragma once

// Our own menu, not the ROM's: the music's and the effects' volumes, saved
// with the program's options. Opened with F1 (or the pad's left stick
// pressed); while it is open the game waits and only its song goes on. It
// is drawn over the game's picture, darkened, with the ROM's own letters
// (those of its windows). Up and down choose a line, left and right change
// a volume by 10 %, A on CLOSE, B, Start or Select close it; A on its last
// line ends the game (BACK TO LAUNCHER when the launcher started it, QUIT
// GAME if not).

#include <cstdint>
#include <vector>

#include "core/pop1snes/rom.h"
#include "platform/rgbFrame.h"

namespace pop1snes {

class OptionsMenu {
public:
    // `fromLauncher`: the last line goes back to the launcher
    OptionsMenu(const Rom& rom, bool fromLauncher);

    // Opened at its first line with these volumes (0-100)
    void open(int music, int effects);
    void close() { open_ = false; }
    bool isOpen() const { return open_; }

    // The console's pad word pressed this frame (B Y Select Start up down
    // left right, then A X L R). True when a volume changed.
    bool press(uint16_t pressed);
    int music() const { return volumes_[0]; }
    int effects() const { return volumes_[1]; }
    // True once its last line was chosen: the game ends
    bool wantsExit() const { return exit_; }

    // The game's picture darkened, with the menu over it
    void draw(const platform::RgbFrame& game, platform::RgbFrame& out) const;

private:
    void text(platform::RgbFrame& out, int x, int y, const char* line, uint32_t colour) const;

    std::vector<uint8_t> font_;   // resource 0: 256 letters of 8x8, 2 bits a point
    bool open_ = false;
    bool fromLauncher_;
    bool exit_ = false;
    int line_ = 0;                // 0 music, 1 effects, 2 close, 3 exit
    int volumes_[2] = {100, 100};
};

} // namespace pop1snes
