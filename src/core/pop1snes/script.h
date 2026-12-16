#pragma once

// The ROM's start and scenes are programs that run straight on and wait
// for frames now and then. Here each becomes a queue of steps: an action
// (what the program does up to its next wait) and the frames it then
// waits. A loop whose end depends on what happens puts its next turn back
// at the front. One run() is one frame.

#include <deque>
#include <functional>

namespace pop1snes {

class Script {
public:
    // Appends a step: its action, then `frames` frames waited
    void add(std::function<void()> action, int frames = 0);
    // Puts a step before the others (a loop's next turn)
    void addFirst(std::function<void()> action, int frames = 0);

    // One frame: the steps up to the next wait, then a frame of it
    void run();

    // All steps dropped (a button left the start: 03:a2a6 drops its stack)
    void clear()
    {
        steps_.clear();
        waiting_ = 0;
    }

    // Nothing left to do
    bool done() const { return steps_.empty() && waiting_ == 0; }

    // Our own (not the ROM's): a mark between two scenes, as a step; once
    // run, marked() is true until clearMark() (to play on to the next scene)
    void mark()
    {
        add([this] { marked_ = true; });
    }
    bool marked() const { return marked_; }
    void clearMark() { marked_ = false; }

private:
    struct Step {
        std::function<void()> action;
        int frames = 0;
    };
    std::deque<Step> steps_;
    int waiting_ = 0;
    bool marked_ = false;
};

} // namespace pop1snes
