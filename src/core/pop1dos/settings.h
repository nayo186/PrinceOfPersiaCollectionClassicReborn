#pragma once

// The player's options, changed in the game's menu (gameMenu.h) and kept in
// UserData by the program.

#include "core/pop1dos/imageSet.h"
#include "core/pop1dos/sound.h"

namespace pop1dos {

struct Settings {
    bool fullscreen = false;    // the desktop's size, without changing its resolution
    bool crtFilter = false;     // the look of an old monitor
    bool exactPixels = false;   // every pixel of the game the same size (black bands around)
    GraphicsMode graphics = GraphicsMode::Vga;  // the card the game draws for
    Sound::Device sound = Sound::Device::SoundBlaster;  // for the songs and the effects
    int musicVolume = 100;      // 0 to 100
    int effectsVolume = 100;
};

} // namespace pop1dos
