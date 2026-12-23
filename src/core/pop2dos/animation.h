#pragma once

// The scenes' animations (SCR resources), played as PRINCE.EXE plays them
// (ovl0 2ab1:0be4, its interpreter ovl0 03abc8; docs/FORMATOS.md, "SCR"):
// a script moves up to 32 objects, each a picture or a run of pictures of a
// set, over a part of the screen (its window), frame by frame. Each frame the
// window is drawn again: what was under it when the animation began, then
// the objects in their order.

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "core/pop2dos/canvas.h"

namespace pop2dos {

class NisPlayer;

class Animation {
public:
    // The scene's own function (DS:6934 and the script's commands 10-13):
    // called with the script's number, or after each frame with the
    // number given to callAfterFrames(). True asks the animation to stop.
    using Call = std::function<bool(Animation&, int number)>;

    // The script SCR `script`, with the pictures of the set `set`; its
    // window keeps what the screen shows now. Throws NisPlayer::Missing.
    Animation(NisPlayer& nis, int script, int set);

    // The scene's function, and the number it is called with after each
    // frame (0: not called then)
    void setCall(Call call) { call_ = std::move(call); }
    void callAfterFrames(int number) { frameNumber_ = number; }

    // Plays the script to its end (as ovl0 2ab1:0be4 with its keys on): a
    // key throws NisPlayer::Ended; true if the scene's function stopped it
    bool play();

    // The window on the screen, and the picture of it being made (the
    // scene's function draws on it, clipped to the window)
    const Rect& window() const { return window_; }
    Canvas& picture() { return picture_; }
    // The window drawn again now (ovl0 03b4e0)
    void redraw();
    // What is under the window, clipped to it: the scenes' functions draw
    // there (ovl0 03b932 swaps it with the window's picture)
    Canvas& background()
    {
        background_.clip = window_;
        return background_;
    }
    // What is under the window taken again from the screen (the scenes'
    // functions that draw a new background, 2129:50ec)
    void keepScreen();
    // The pictures the script uses (its commands 8k), those the animation
    // loads (its handles from +0x4c0)
    std::vector<int> pictures() const;
    // When the next frame is due (the last one's tick and its delay)
    uint32_t nextFrame() const { return lastFrame_ + frameDelay_; }

private:
    enum class Step { Done, Waiting, End, Stopped };

    // An object of the script (0x22 bytes from its +0x78)
    struct Object {
        int current = 0, first = 0, last = 0;   // pictures; 0: none
        uint16_t flags = 0;    // low byte: drawing (bits 0-3), frames a move (4-7);
                               // high byte: frames a picture (0-3), backwards (4), to and fro (5)
        uint8_t moveCount = 0, pictureCount = 0;
        int32_t x = 0, y = 0;  // 16.16, from the window's corner
        int32_t vx = 0, vy = 0, ax = 0, ay = 0;
    };

    Step step();
    void frame();
    void reset(Object& object);
    void draw(const Object& object, Canvas& on, int top, int left);
    int16_t word(size_t at) const;
    int32_t longWord(size_t at) const;

    NisPlayer& nis_;
    int set_ = 0;
    std::vector<uint8_t> script_;
    size_t at_ = 0;
    Rect window_{};
    Canvas background_, picture_;
    std::array<Object, 32> objects_{};
    std::array<int, 4> loops_{};       // the counters of the loops (+0x70)
    int counter_ = 0;                  // of the command waiting (+0x52)
    uint32_t until_ = 0;               // the end of a wait (+0x52)
    uint32_t lastFrame_ = 0;           // tick of the last frame (+0x5c)
    int frameDelay_ = 0;               // ticks between frames (+0x5a)
    bool drawn_ = false;               // the frame was drawn by command 7 (+0x56)
    bool stopped_ = false;
    Call call_;
    int frameNumber_ = 0;
};

} // namespace pop2dos
