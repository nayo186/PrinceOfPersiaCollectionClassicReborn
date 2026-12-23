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
// The arrow Up and Down, Shift and Ctrl are also held while their button
// is (padKeys).
void setPadKeys(const std::array<int, kPadButtons>& keys);

// The keyboard's keys the pad stands for.
struct PadKeys {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool shift = false;     // the button that stands for Shift (A at first)
    bool ctrl = false;      // a button that stands for Ctrl (none at first)
};

// Opens the pads' subsystem (after openWindow). False if it cannot.
bool openGamepads();

// An event of the window's loop: pads connected or gone, buttons pressed.
// A button pressed (a trigger pushed past half way) returns true, with
// which (PadButton) in `button` and the key it stands for in `key` (0 none).
bool gamepadEvent(const SDL_Event& event, int& key, int& button);

// The keys the pad holds down right now: the directional pad or the left
// stick pushed past half way, and the buttons that stand for Up, Down,
// Shift and Ctrl (setPadKeys).
PadKeys padKeys();

// A console's pad (the Super Nintendo's): its buttons
enum class ConsoleButton { Up, Down, Left, Right, A, B, X, Y, L, R, Select, Start };
constexpr int kConsoleButtons = 12;
// Which are held, by ConsoleButton
struct ConsoleButtons {
    std::array<bool, kConsoleButtons> held{};
    bool& operator[](ConsoleButton button) { return held[size_t(button)]; }
    bool operator[](ConsoleButton button) const { return held[size_t(button)]; }
};

// The pad's buttons that can stand for a console's (A to Start: not the
// sticks pressed)
constexpr int kPadConsoleButtons = 10;
// The console's button (ConsoleButton, -1 none) each of the pad's gives, by
// PadButton. At first: A, B, X and Y as their letters, LB and LT as L, RB
// and RT as R, Back as Select, Start as Start
std::array<int, kPadConsoleButtons> defaultPadConsoleButtons();
void setPadConsoleButtons(const std::array<int, kPadConsoleButtons>& buttons);

// The face button (PadButton A, B, X or Y, by place as gamepadEvent gives
// them) as the one with that letter printed on it: on Nintendo's pads A is
// on the right; a PlayStation pad's cross, circle, square and triangle are
// A, B, X and Y. Other buttons as they are.
int padButtonByLetter(int button);

// The pad's buttons held right now, as a console's: the directional pad or
// the left stick as the directions, and the buttons (the face ones by their
// letters, padButtonByLetter) as setPadConsoleButtons says; or, `asAtFirst`,
// as at first (defaultPadConsoleButtons), whatever was changed
ConsoleButtons padConsoleButtons(bool asAtFirst = false);

// Closes the pad.
void closeGamepads();

} // namespace platform
