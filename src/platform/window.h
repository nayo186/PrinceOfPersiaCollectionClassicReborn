#pragma once

// The program's window (SDL3) and the picture shown in it.

#include <string>
#include <vector>

#include "platform/gamepad.h"
#include "platform/indexedFrame.h"
#include "platform/rgbFrame.h"
#include "util/pictureFilter.h"

namespace platform {

// A key the player pressed.
struct KeyPress {
    // The key: its character for letters (lowercase), digits and symbols,
    // otherwise SDL's key code
    int key = 0;
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
    bool pad = false;   // a pad's button, standing for the key (0: none)
    int padButton = -1; // which (PadButton), or -1
    // A click of the mouse's left button on the frame, at this pixel of it
    // (key 0)
    bool click = false;
    int x = 0;
    int y = 0;
};

// The keys held down that move a character: the arrows and the keypad.
struct HeldKeys {
    bool up = false;        // Up, keypad 8
    bool down = false;      // Down, keypad 2
    bool left = false;      // Left, keypad 4
    bool right = false;     // Right, keypad 6
    bool upLeft = false;    // Home, keypad 7
    bool upRight = false;   // Page Up, keypad 9
    bool center = false;    // keypad 5
    bool shift = false;     // either Shift
};

// Starts SDL's video and opens a resizable window with this title and inner
// size; `hidden` keeps it off the screen (tests that must not disturb the
// user). Returns false (with SDL's reason in the log) if it fails.
bool openWindow(const char* title, int width, int height, bool hidden);

// Handles the pending window events and adds the keys pressed to `keys`.
// Returns false once the player has closed the window.
bool pumpWindowEvents(std::vector<KeyPress>& keys);

// The keys held down right now (all up while the window is not in front).
HeldKeys heldKeys();

// A console's pad held right now (all up while the window is not in front):
// the pad's buttons (padConsoleButtons) and, on the keyboard, the arrows
// (and keypad) as the directional pad, Shift as A, Space as B, Ctrl as X,
// T as Y, Q as L, W as R, Enter as Start (not with Alt) and Esc or
// Backspace as Select
ConsoleButtons consoleButtons();

// Full screen (the desktop's size: the screen's resolution never changes)
// or back to the window.
void setFullscreen(bool fullscreen);

// Shows a frame in the window: as large as fits, with the 4:3 shape of the
// monitors the game was made for, and black bands around it.
void presentFrame(const IndexedFrame& frame);

// The same for a frame with its own colours, of its own size (a console's
// 256x224), also shown at 4:3.
void presentFrame(const RgbFrame& frame);

// Exact pixels (off at first): every pixel of the game the same whole number
// of the screen's pixels wide and high, so that the dithered shadows do not
// shimmer; black bands around, and a shape a little off 4:3 (at most 5 %).
// Where no whole size fits (a small window) the frame is shown as usual.
void setExactPixels(bool on);

// The look of an old monitor over the frame (off at first): each of the
// game's lines as a beam, bright in its middle and darker at its edges,
// with the brightness made up. Only where each line is at least two of
// the window's rows high.
void setCrtFilter(bool on);

// A filter that enlarges the frame before it is shown (none at first):
// smooth (bilinear), Scale4x or xBRZ (util/pictureFilter.h). With it the
// pixels are no longer square and sharp; the CRT filter still goes over.
void setPictureFilter(util::PictureFilter filter);

// A picture over the frames shown from now on (nullptr: none): of its own
// size, its pixels 0xAARRGGBB (with their transparency), stretched smooth
// over the whole frame, so that it can be finer than the frame's pixels (a
// menu's drawing). It must last until it is changed; `version` tells when
// its pixels are new.
void setFrameOverlay(const RgbFrame* overlay, int version);

// For tests: the next presentFrame() also writes what the window shows to
// this BMP file.
void captureNextPresent(const std::string& path);

// Shows an error message in its own box (and in the log). With `quiet`
// (the test runs) only in the log, so that nothing waits for a click.
void showError(const char* title, const char* message, bool quiet = false);

// Closes the window and stops SDL.
void closeWindow();

} // namespace platform
