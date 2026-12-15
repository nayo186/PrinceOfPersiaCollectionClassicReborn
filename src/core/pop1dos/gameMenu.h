#pragma once

// The menu of options inside the game (not in the original): opened with
// Esc or the pad's Start, it stops everything until it closes. Drawn over
// the game's picture, darkened, with the font of PRINCE.EXE: the video
// (window or full screen, the graphics card, the old monitor's look) and
// the sound (the device, for the songs and the
// effects, and their volumes). Moved with the arrows or the directional
// pad; Enter, Shift or the pad's A choose; Esc, the pad's B or Start go
// back, as on the pads of today.

#include <array>
#include <string>
#include <vector>

#include "core/pop1dos/play.h"
#include "core/pop1dos/princeExe.h"
#include "core/pop1dos/settings.h"
#include "platform/indexedFrame.h"

namespace pop1dos {

class GameMenu {
public:
    // What the menu asks for
    enum class Action { None, Close, Quit, Changed };

    // Opens it at its first page, with these settings.
    void open(const Settings& settings);
    bool isOpen() const { return open_; }
    // The settings as the menu has left them.
    const Settings& settings() const { return settings_; }
    // Shows the graphics mode the game kept (the files of the one chosen
    // are missing).
    void keepGraphics(GraphicsMode mode) { settings_.graphics = mode; }

    // A key pressed (KeyPress::key; `pad`: a pad's button standing for it):
    // Enter and Shift choose, Esc and Backspace go back, and so does the
    // pad's B (Enter); the others do nothing.
    Action key(int key, bool pad);
    // One tick (1/60 s) with these controls held: up and down move,
    // left and right change a value (repeating while held).
    Action tick(const HeldControls& held);

    // Draws the menu over `background` into `out`.
    void draw(const PrinceExe& exe, const platform::IndexedFrame& background, platform::IndexedFrame& out) const;

private:
    enum class Page { Main, Video, Sound };
    enum class Item { Continue, VideoPage, SoundPage, Quit, Screen, ExactPixels, Graphics, Crt, Device, MusicVolume, EffectsVolume, Back };

    const std::vector<Item>& items() const;
    std::string label(Item item) const;
    std::string value(Item item) const;
    Action choose();
    Action change(Item item, int step);
    Action back();

    bool open_ = false;
    Page page_ = Page::Main;
    int cursor_ = 0;
    Settings settings_;
    // The directions held: up, down, left, right; ticks held
    std::array<int, 4> heldTicks_{};
    bool waitRelease_ = false;  // what was held when it opened, until let go
};

} // namespace pop1dos
