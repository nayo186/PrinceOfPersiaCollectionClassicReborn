#pragma once

// The menu of options inside the game (ours: the original has only its
// small window of Ctrl+O): opened with Esc or the pad's Start, it stops
// everything until it closes. Drawn over the game's picture, darkened, with
// the letters of the game's bottom bar (FONT 100 of PRINCE.DAT): the sound
// (its device, and the music's and the effects' volumes), the video (window or
// full screen) and the controls (the keyboard's keys, and the pad's picture
// with what each button does, which can be changed); its last line goes
// back to the launcher, or out. Moved with the arrows or the directional
// pad, or clicked; Enter, Shift or the pad's A choose; Esc, Backspace, the
// pad's B or Start go back, as on the pads of today.

#include <array>
#include <string>
#include <vector>

#include "core/pop2dos/font.h"
#include "core/pop2dos/play.h"
#include "core/pop2dos/settings.h"
#include "platform/indexedFrame.h"
#include "platform/rgbFrame.h"
#include "platform/window.h"

namespace pop2dos {

class GameMenu {
public:
    // What the menu asks for
    enum class Action { None, Close, Quit, Changed };

    // Opens it at its first page, with these settings.
    void open(const Settings& settings);
    // Started by the launcher: its last line goes back to it, not out.
    void setFromLauncher(bool on) { fromLauncher_ = on; }
    // The sound's devices that can be chosen here (each needs its files;
    // General MIDI the system's synthesizer)
    void setSoundDevices(const std::array<bool, kSoundDevices>& usable) { usable_ = usable; }
    bool isOpen() const { return open_; }
    // The settings as the menu has left them.
    const Settings& settings() const { return settings_; }

    // A key pressed, a pad's button or a click on a line: Enter, Shift and
    // the pad's A choose, Esc, Backspace and the pad's B and Start go back,
    // a click chooses the line clicked. While a pad's button waits for its
    // new one, the next button pressed is that.
    Action key(const platform::KeyPress& press);
    // One tick (1/60 s) with these controls held: up and down move,
    // left and right change a value (repeating while held).
    Action tick(const HeldControls& held);

    // Draws the menu with `font` over `background` into `out` (and keeps
    // where its lines are, for the clicks).
    void draw(const TextFont& font, const platform::IndexedFrame& background, platform::IndexedFrame& out) const;
    // What draw() made finer than the game's pixels, to show over its frame
    // (the pad's picture and its lines; 0xAARRGGBB, 4 times the frame's
    // size); nullptr when the page has none. Its version changes with its
    // pixels.
    const platform::RgbFrame* overlay() const { return open_ && page_ == Page::Pad ? &overlay_ : nullptr; }
    int overlayVersion() const { return overlayVersion_; }

private:
    enum class Page { Main, Options, Video, Sound, Controls, Keyboard, Pad };
    enum class Item {
        Continue, OptionsPage, Quit, SoundPage, VideoPage, ControlsPage, Screen, Crt, Filter, Letters, Fps, Device, MusicVolume,
        EffectsVolume, KeyboardPage, PadPage, PadButton, RestorePad, Back
    };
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
    void goTo(Page page);
    // The pad's button of a line of its page (the lines' order: LT, LB,
    // Back, RT, RB, Y, X, B, A, Start)
    static int padButtonOf(int line);
    // Gives the button a PadAction (-1 none); the one that had it before
    // takes the button's old one
    void givePadAction(int button, int action);
    static std::string padActionName(int action);
    void drawList(const TextFont& font, Canvas& canvas) const;
    void drawKeyboard(const TextFont& font, Canvas& canvas) const;
    void drawPad(const TextFont& font, Canvas& canvas) const;

    bool open_ = false;
    bool fromLauncher_ = false;
    std::array<bool, kSoundDevices> usable_{true, true, true};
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

} // namespace pop2dos
