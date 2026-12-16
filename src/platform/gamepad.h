#pragma once

// The pad (SDL3's gamepads: Xbox, PlayStation, Switch...), played as the
// keyboard: the directional pad as the arrows, the left stick as the
// directional pad, and a few buttons as keys. The first pad connected is
// used; it may be connected and disconnected while the program runs.

#include <vector>

union SDL_Event;

namespace platform {

// The keyboard's keys the pad stands for.
struct PadKeys {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool shift = false;     // button A (cross)
};

// Opens the pads' subsystem (after openWindow). False if it cannot.
bool openGamepads();

// An event of the window's loop: pads connected or gone, buttons pressed.
// A button pressed that stands for a key returns true and that key (SDL's
// key code) in `key`.
bool gamepadEvent(const SDL_Event& event, int& key);

// The keys the pad holds down right now: the directional pad or the left
// stick pushed past half way, and button A.
PadKeys padKeys();

// A console's pad (the Super Nintendo's): its buttons by name
struct ConsoleButtons {
    bool up = false, down = false, left = false, right = false;
    bool a = false, b = false, x = false, y = false;
    bool l = false, r = false, start = false, select = false;
};

// The pad's buttons held right now, as a console's: the directional pad or
// the left stick, the four face buttons by the letters printed on them (A
// is the pad's A; a PlayStation pad's cross, circle, square and triangle
// as A, B, X and Y), the shoulders L and R, Start, and Back as Select
ConsoleButtons padConsoleButtons();

// Closes the pad.
void closeGamepads();

} // namespace platform
