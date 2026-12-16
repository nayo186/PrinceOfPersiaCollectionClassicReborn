#pragma once

// The menu of options inside the game (not in the original): opened with
// Esc or the pad's Start, it stops everything until it closes. Drawn over
// the game's picture, darkened, with the font of PRINCE.EXE: the video
// (window or full screen, the graphics card, the old monitor's look) and
// the sound (the device, for the songs and the
// effects, and their volumes) and the controls (the keyboard's keys, and
// the pad's picture with what each button does, which can be changed).
// Moved with the arrows or the directional pad, or clicked; Enter, Shift
// or the pad's A choose; Esc, the pad's B or Start go back, as on the pads
// of today.

#include <array>
#include <string>
#include <vector>

#include "core/pop1dos/play.h"
#include "core/pop1dos/princeExe.h"
#include "core/pop1dos/settings.h"
#include "platform/indexedFrame.h"
#include "platform/rgbFrame.h"
#include "platform/window.h"

namespace pop1dos {

class GameMenu {
public:
    // What the menu asks for
    enum class Action { None, Close, Quit, Changed };

    // Opens it at its first page, with these settings.
    void open(const Settings& settings);
    // Started by the launcher: its last line goes back to it, not out.
    void setFromLauncher(bool on) { fromLauncher_ = on; }
    bool isOpen() const { return open_; }
    // The settings as the menu has left them.
    const Settings& settings() const { return settings_; }
    // Shows the graphics mode the game kept (the files of the one chosen
    // are missing).
    void keepGraphics(GraphicsMode mode) { settings_.graphics = mode; }

    // A key pressed, a pad's button or a click on a line: Enter, Shift and
    // the pad's A choose, Esc, Backspace and the pad's B and Start go back,
    // a click chooses the line clicked. While a pad's button waits for its
    // new one, the next button pressed is that.
    Action key(const platform::KeyPress& press);
    // One tick (1/60 s) with these controls held: up and down move,
    // left and right change a value (repeating while held).
    Action tick(const HeldControls& held);

    // Draws the menu over `background` into `out` (and keeps where its
    // lines are, for the clicks).
    void draw(const PrinceExe& exe, const platform::IndexedFrame& background, platform::IndexedFrame& out) const;
    // Ours: what draw() made finer than the game's pixels, to show over its
    // frame (the pad's picture and its lines; 0xAARRGGBB, 4 times the
    // frame's size); nullptr when the page has none. Its version changes
    // with its pixels.
    const platform::RgbFrame* overlay() const { return open_ && page_ == Page::Pad ? &overlay_ : nullptr; }
    int overlayVersion() const { return overlayVersion_; }

private:
    enum class Page { Main, Video, Sound, Controls, Keyboard, Pad };
    enum class Item { Continue, VideoPage, SoundPage, ControlsPage, Quit, Screen, ExactPixels, Graphics, Crt, Filter, Fps, Device, MusicVolume, EffectsVolume, KeyboardPage, PadPage, PadButton, RestorePad, Back };
    // A line of the menu where it was drawn
    struct Hit {
        int line, left, top, right, bottom;
    };

    const std::vector<Item>& items() const;
    std::string label(Item item) const;
    std::string value(Item item) const;
    Action choose();
    Action change(Item item, int step);
    Action back();
    // The pad's button of a line of its page (the lines' order: LT, LB,
    // Back, RT, RB, Y, X, B, A, Start)
    static int padButtonOf(int line);
    // Gives the button a PadAction (-1 none); the one that had it before
    // takes the button's old one
    void givePadAction(int button, int action);
    std::string padActionName(int action) const;
    void drawList(const PrinceExe& exe, platform::IndexedFrame& out) const;
    void drawKeyboard(const PrinceExe& exe, platform::IndexedFrame& out) const;
    void drawPad(const PrinceExe& exe, platform::IndexedFrame& out) const;

    bool open_ = false;
    bool fromLauncher_ = false;
    Page page_ = Page::Main;
    int cursor_ = 0;
    Settings settings_;
    // The directions held: up, down, left, right; ticks held
    std::array<int, 4> heldTicks_{};
    bool waitRelease_ = false;  // what was held when it opened, until let go
    int waitingButton_ = -1;    // the pad's button waiting for its new one
    int waitTicks_ = 0;         // left for it (3 seconds)
    mutable std::vector<Hit> hits_;
    mutable platform::RgbFrame overlay_;
    mutable int overlayCursor_ = -1;    // the line chosen when it was made
    mutable int overlayVersion_ = 0;
};

} // namespace pop1dos
