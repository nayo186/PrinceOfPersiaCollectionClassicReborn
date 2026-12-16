#pragma once

// The player's options, changed in the game's menu (gameMenu.h) and kept in
// UserData by the program.

#include <array>

#include "core/pop1dos/imageSet.h"
#include "core/pop1dos/sound.h"

namespace pop1dos {

// Ours: what a pad's button can do
enum class PadAction { Action, Jump, Crouch, Time, Menu };
constexpr int kPadActions = 5;
// The pad's buttons that can be given one (platform::PadButton A to Start)
constexpr int kPadMapped = 10;
// As at first: A the action (Shift), Back the time (Space), Start the menu
// (Esc); jumping and crouching with the directional pad
constexpr std::array<int, kPadMapped> kDefaultPadActions = {0, -1, -1, -1, -1, -1, -1, -1, 3, 4};

struct Settings {
    bool fullscreen = false;    // the desktop's size, without changing its resolution
    bool crtFilter = false;     // the look of an old monitor
    int pictureFilter = 0;      // ours: util::PictureFilter (none, soft, Scale4x, xBRZ)
    bool exactPixels = false;   // every pixel of the game the same size (black bands around)
    // Ours: how many pictures a second are shown (0: the original's, one a
    // frame of play, 12; 30, 60 or 120: the people, gates and doors drawn
    // between two frames, at most as often as the screen shows)
    int fps = 0;
    GraphicsMode graphics = GraphicsMode::Vga;  // the card the game draws for
    Sound::Device sound = Sound::Device::SoundBlaster;  // for the songs and the effects
    // Ours: what each of the pad's buttons does (A, B, X, Y, LB, RB, LT, RT,
    // Back, Start): a PadAction, or -1 nothing. Jumping is also holding Up,
    // crouching holding Down.
    std::array<int, kPadMapped> padActions = kDefaultPadActions;
    int musicVolume = 100;      // 0 to 100
    int effectsVolume = 100;
};

} // namespace pop1dos
