#pragma once

// Our own menu, not the ROM's: the music's and the effects' volumes, and
// what a button does in the start (SKIP: the next SCENE, Start still to the
// menu; or the whole STORY, any button to the menu as in the ROM), saved with the program's options. Opened with F1 (or the pad's left stick
// pressed); while it is open the game waits and only its song goes on. It
// is drawn over the game's picture, darkened, with the ROM's own letters
// (those of its windows). Up and down choose a line, left and right change
// a volume by 10 % or the skip, A on CLOSE, B, Start or Select close it.

#include <cstdint>
#include <vector>

#include "core/pop1snes/rom.h"
#include "platform/rgbFrame.h"

namespace pop1snes {

class OptionsMenu {
public:
    explicit OptionsMenu(const Rom& rom);

    // Opened at its first line with these volumes (0-100) and skip
    void open(int music, int effects, bool skipScenes);
    void close() { open_ = false; }
    bool isOpen() const { return open_; }

    // The console's pad word pressed this frame (B Y Select Start up down
    // left right, then A X L R). True when a volume or the skip changed.
    bool press(uint16_t pressed);
    int music() const { return volumes_[0]; }
    int effects() const { return volumes_[1]; }
    bool skipScenes() const { return skipScenes_; }

    // The game's picture darkened, with the menu over it
    void draw(const platform::RgbFrame& game, platform::RgbFrame& out) const;

private:
    void text(platform::RgbFrame& out, int x, int y, const char* line, uint32_t colour) const;

    std::vector<uint8_t> font_;   // resource 0: 256 letters of 8x8, 2 bits a point
    bool open_ = false;
    int line_ = 0;                // 0 music, 1 effects, 2 skip, 3 close
    int volumes_[2] = {100, 100};
    bool skipScenes_ = true;
};

} // namespace pop1snes
