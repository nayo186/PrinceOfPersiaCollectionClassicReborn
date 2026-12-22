#pragma once

// The Super Nintendo version's options, in UserData/pop1snes/options.ini
// (apart from the DOS version's): one "name=value" a line. What is missing
// or not understood keeps its default.

#include <array>

#include "platform/gamepad.h"
#include "platform/window.h"

struct SnesOptions {
    bool fullscreen = false;    // the desktop's size, without changing its resolution
    bool crtFilter = false;     // the look of an old television
    bool exactPixels = false;   // every pixel of the game the same size (black bands around)
    int pictureFilter = 0;      // util::PictureFilter (none, soft, Scale4x, xBRZ)
    int fps = 0;                // 0 the original's; 30, 60 or 120: the people moved smooth
    bool outline = true;        // ours: a black edge around the letters over the scenes
    int musicVolume = 100;      // 0-100 %, set in our options (OPTION in the game's menus)
    int effectsVolume = 100;
    // The key (scancode) of each of the console's buttons, and the console's
    // button each of the pad's gives (platform::setConsoleKeys,
    // setPadConsoleButtons)
    std::array<int, platform::kConsoleButtons> keys = platform::defaultConsoleKeys();
    std::array<int, platform::kPadConsoleButtons> pad = platform::defaultPadConsoleButtons();
};

// Reads the options; the defaults if there is no file.
SnesOptions loadSnesOptions();

// Writes the options. False if the file cannot be written.
bool saveSnesOptions(const SnesOptions& options);
