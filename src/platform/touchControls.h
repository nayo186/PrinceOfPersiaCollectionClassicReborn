#pragma once

// A pad on the screen for touch screens (Android phones and tablets), as in
// the other Classic Reborn games: a directional pad on the left, A B X Y on
// the right and LB, RB, Back and Start at the top, drawn over the game
// (window.cpp, before each frame is shown) and played as one of SDL's
// virtual gamepads, which gamepad.cpp reads like a real one (the buttons
// then do what each game gives them). A pad connected to the phone comes
// first: the one on the screen then hides. Nothing on computers.

union SDL_Event;
struct SDL_Renderer;

namespace platform {

// Starts the virtual pad on a touch screen (openGamepads calls it)
void openTouchControls();

// A finger's event of the window's loop (window.cpp passes them all)
void touchControlsEvent(const SDL_Event& event);

// Whether a point of the window (in the renderer's pixels) is on a control
// shown: a touch there is not a click on the picture
bool touchControlsAt(float x, float y);

// Draws the controls over what the renderer holds now (if shown)
void drawTouchControls(SDL_Renderer* renderer);

// Stops the virtual pad (closeGamepads calls it)
void closeTouchControls();

} // namespace platform
