#pragma once

// The pad (SDL3's gamepads: Xbox, PlayStation, Switch...), played as the
// keyboard: the directional pad as the arrows, the left stick as the
// directional pad, and a few buttons as keys. The first pad connected is
// used; it may be connected and disconnected while the program runs.

#include <array>
#include <vector>

union SDL_Event;

namespace platform {

// The pad's buttons, by their place and their names on an Xbox pad (A
// below, B right, X left, Y above; the shoulders LB and RB, the triggers LT
// and RT, the sticks pressed)
enum class PadButton { A, B, X, Y, LB, RB, LT, RT, Back, Start, LeftStick, RightStick };
constexpr int kPadButtons = 12;

// The key (SDL's key code; 0 none) each button stands for, by PadButton.
// At first: A Shift, B Enter, Start Esc, Back Space, the left stick F1.
// The arrow Up and Down and Shift are also held while their button is
// (padKeys).
void setPadKeys(const std::array<int, kPadButtons>& keys);

// The keyboard's keys the pad stands for.
struct PadKeys {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool shift = false;     // the button that stands for Shift (A at first)
};

// Opens the pads' subsystem (after openWindow). False if it cannot.
bool openGamepads();

// An event of the window's loop: pads connected or gone, buttons pressed.
// A button pressed (a trigger pushed past half way) returns true, with
// which (PadButton) in `button` and the key it stands for in `key` (0 none).
bool gamepadEvent(const SDL_Event& event, int& key, int& button);

// The keys the pad holds down right now: the directional pad or the left
// stick pushed past half way, and the buttons that stand for Up, Down and
// Shift (setPadKeys).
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
