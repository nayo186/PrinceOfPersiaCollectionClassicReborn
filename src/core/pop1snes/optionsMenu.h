#pragma once

// Ours, in place of the ROM's options (02:ddfd: the buttons, the sound, the
// repeat): what OPTION opens in the title's menu and in Select's menu. It is
// one more of the ROM's windows (Menus: its frame, its letters, its cursor
// and sounds), with pages: OPTION (video, sound), VIDEO (window or full
// screen, the CRT filter, the picture filter, the FPS), SOUND (the music's
// and the effects' volumes) and CONTROLS: KEYBOARD (the key of each of the
// console's buttons) and PAD (the pad's picture, platform/padPicture, in the
// windows' colours over the screen: Menus::overlay, with a line from each
// button to the console's button it gives; A waits 3 seconds for the new
// key or button, Menus::waitingControl). Up and down choose a line, left and
// right change its value, A chooses or changes; B, Start or Select go back.
// What it changes is in Menus::ours (Menus::oursChanged), for the program to
// apply and keep.

#include <memory>

#include "core/pop1snes/menus.h"

namespace pop1snes {

// The window, for Menus::push
std::unique_ptr<Menus::Screen> makeOptionsMenu(Menus& menus);

} // namespace pop1snes
