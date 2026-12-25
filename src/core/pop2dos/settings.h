#pragma once

// The player's options (ours: the original has its setup program instead),
// changed in the menu (gameMenu.h) and kept in UserData by the program.

#include <array>

namespace pop2dos {

// The sound's device, for the music and the effects, as the setup program
// offers them (SETUP.CFG: [MIDI] types 33, 41, 0; with the speaker the
// digital sounds too, [DIGITAL], else the Sound Blaster Pro's). Not the
// Roland MT-32 (type 40): its sounds are in the device's own ROMs, which
// the game does not bring
enum class SoundDevice { SoundBlaster, GeneralMidi, Speaker };
constexpr int kSoundDevices = 3;

// Ours: what a pad's button can do
enum class PadAction { Action, Sword, Jump, Crouch, Time, Menu };
constexpr int kPadActions = 6;
// The pad's buttons that can be given one (platform::PadButton A to Start)
constexpr int kPadMapped = 10;
// As at first: A the action (Shift), B the sword (Ctrl), Back the time
// (Space), Start the menu (Esc); jumping and crouching with the
// directional pad
constexpr std::array<int, kPadMapped> kDefaultPadActions = {0, 1, -1, -1, -1, -1, -1, -1, 4, 5};

struct Settings {
    bool fullscreen = false;    // the desktop's size, without changing its resolution
    bool crtFilter = false;     // ours: the look of an old monitor
    int pictureFilter = 0;      // ours: util::PictureFilter (none, soft, Scale4x, xBRZ)
    bool ownLetters = false;    // ours: the texts with our letters in English (a translation has them always)
    // Ours: pictures a second while playing, 0 the original's (one a frame,
    // 12 a second); 30, 60 or 120 with the smooth motion between frames
    int fps = 0;
    SoundDevice sound = SoundDevice::SoundBlaster;
    int musicVolume = 100;      // 0 to 100
    int effectsVolume = 100;    // all the sounds that are not music
    // What each of the pad's buttons does (A, B, X, Y, LB, RB, LT, RT, Back,
    // Start): a PadAction, or -1 nothing
    std::array<int, kPadMapped> padActions = kDefaultPadActions;
};

} // namespace pop2dos
