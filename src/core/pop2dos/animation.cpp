// The scenes' animations (see animation.h)

#include "core/pop2dos/animation.h"

#include "core/pop2dos/nisPlayer.h"

#include <algorithm>

namespace pop2dos {

namespace {
// The script: the window (top, left, bottom, right), then the commands
constexpr size_t kHeaderSize = 8;
// The drawing of an object that draws every pixel (the others leave out
// those of colour 0, as the game's mode 10)
constexpr int kOpaque = 0;
// An object's drawing when it is set again (ovl0 03b6c0)
constexpr uint16_t kResetFlags = 2;
// Where an object without a place is (ovl0 03b6c0: 0x8000 in the high word)
constexpr int32_t kNowhere = int32_t(0x80000000u);
} // namespace

Animation::Animation(NisPlayer& nis, int script, int set) : nis_(nis), set_(set)
{
    script_ = nis.resource("\0SCR", script);
    if (script_.size() < kHeaderSize + 1)
        throw NisPlayer::Missing{"SCR " + std::to_string(script) + " (damaged)"};
    window_ = {word(0), word(2), word(4), word(6)};
    at_ = kHeaderSize;
    for (Object& object : objects_)
        reset(object);
    // ovl0 03b034: what is under the window is kept, and the window drawn
    background_ = nis.screen();
    picture_ = background_;
    picture_.clip = window_;
    redraw();
}

int16_t Animation::word(size_t at) const
{
    if (at + 2 > script_.size())
        return 0;
    return int16_t(script_[at] | script_[at + 1] << 8);
}

int32_t Animation::longWord(size_t at) const
{
    return int32_t(uint32_t(uint16_t(word(at))) | uint32_t(uint16_t(word(at + 2))) << 16);
}

void Animation::reset(Object& object)
{
    object = Object();
    object.flags = kResetFlags;
    object.x = kNowhere;
    object.y = kNowhere;
}

bool Animation::play()
{
    // ovl0 2ab1:0be4: the script goes on as far as it can; when it waits,
    // a tick passes (and a key ends it); a fade going on makes its steps
    for (;;) {
        const Step result = step();
        nis_.stepFade();
        if (result == Step::End)
            return false;
        if (result == Step::Stopped)
            return true;
        if (result == Step::Waiting)
            nis_.tick();
    }
}

Animation::Step Animation::step()
{
    // ovl0 03abc8: the commands of the objects and the loops follow one
    // another; one of 0-7 ends the step
    for (;;) {
        if (at_ >= script_.size())
            return Step::End;
        const uint8_t command = script_[at_];
        const uint32_t now = nis_.now();
        const bool frameDue = now >= lastFrame_ + uint32_t(frameDelay_);
        switch (command) {
        case 0:  // the end, once the last frame has had its time
            return frameDue ? Step::End : Step::Waiting;
        case 1:  // frames: how many, and the ticks between them
            if (!frameDue)
                return Step::Waiting;
            frame();
            if (counter_ == 0) {
                counter_ = word(at_ + 1);
                frameDelay_ = word(at_ + 3);
            }
            if (--counter_ <= 0) {
                counter_ = 0;
                at_ += 5;
            }
            return stopped_ ? Step::Stopped : Step::Done;
        case 2:  // a wait of so many ticks; the frames wait as long
            if (until_ == 0) {
                until_ = now + uint32_t(word(at_ + 1));
                if (lastFrame_ != 0)
                    lastFrame_ += uint32_t(word(at_ + 1));
                return Step::Done;
            }
            if (now < until_)
                return Step::Waiting;
            until_ = 0;
            at_ += 3;
            return stopped_ ? Step::Stopped : Step::Done;
        case 3:  // a sound starts, with the next frame
            if (!frameDue)
                return Step::Waiting;
            nis_.playSound(word(at_ + 1));
            at_ += 3;
            return stopped_ ? Step::Stopped : Step::Done;
        case 4:  // a sound stops (0: all)
            nis_.stopSound(word(at_ + 1));
            at_ += 3;
            return stopped_ ? Step::Stopped : Step::Done;
        case 5:  // waits while a sound plays
            if (nis_.soundPlaying(word(at_ + 1)))
                return Step::Waiting;
            at_ += 3;
            return stopped_ ? Step::Stopped : Step::Done;
        case 6:  // waits for a mark of the music (none reached yet: no wait)
            if (counter_ == 0)
                counter_ = script_[at_ + 1];
            if (nis_.mark() != 0 && counter_ > nis_.mark())
                return Step::Waiting;
            counter_ = 0;
            at_ += 2;
            return stopped_ ? Step::Stopped : Step::Done;
        case 7:  // the frame drawn now
            redraw();
            drawn_ = true;
            at_ += 1;
            return stopped_ ? Step::Stopped : Step::Done;
        default:
            break;
        }
        if ((command & 0xFC) == 0x10) {
            // the scene's function (only the first one is given)
            if ((command & 3) == 0 && call_ && call_(*this, word(at_ + 1)))
                stopped_ = true;
            at_ += 3;
            continue;
        }
        if ((command & 0xFC) == 0x14) {
            // a loop: so many times back (or on) by its distance
            int& loop = loops_[command & 3];
            if (loop != 0 && --loop == 0) {
                at_ += 5;
                continue;
            }
            if (loop == 0)
                loop = word(at_ + 1);
            at_ = size_t(ptrdiff_t(at_) + word(at_ + 3) + 3);
            continue;
        }
        Object& object = objects_[command & 0x1F];
        switch (command & 0xE0) {
        case 0x20: {  // its flags: and, or
            const uint16_t old = object.flags;
            object.flags = uint16_t((object.flags & uint16_t(word(at_ + 1))) | uint16_t(word(at_ + 3)));
            if ((old ^ object.flags) & 0x00F0)
                object.moveCount = 0;
            if ((old ^ object.flags) & 0x0F00)
                object.pictureCount = 0;
            at_ += 5;
            break;
        }
        case 0x40:  // moved
            object.x += int32_t(uint32_t(word(at_ + 1)) << 16);
            object.y += int32_t(uint32_t(word(at_ + 3)) << 16);
            at_ += 5;
            break;
        case 0x60:  // placed
            object.x = int32_t(uint32_t(word(at_ + 1)) << 16);
            object.y = int32_t(uint32_t(word(at_ + 3)) << 16);
            at_ += 5;
            break;
        case 0x80:  // its pictures: the first and the last (0: none)
            object.first = word(at_ + 1);
            object.current = object.first;
            object.last = word(at_ + 3);
            if (object.first == 0)
                reset(object);
            at_ += 5;
            break;
        case 0xA0:  // its speed
            object.vx = longWord(at_ + 1);
            object.vy = longWord(at_ + 5);
            at_ += 9;
            break;
        case 0xC0:  // the change of its speed
            object.ax = longWord(at_ + 1);
            object.ay = longWord(at_ + 5);
            at_ += 9;
            break;
        case 0xE0: {  // stamped: on the screen and under the window (above
                      // 0), only under it (below 0), or on this frame (0)
            const int8_t where = int8_t(script_[at_ + 1]);
            if (where > 0)
                draw(object, nis_.screen(), window_.top, window_.left);
            if (where != 0) {
                Canvas under = background_;
                under.clip = window_;
                draw(object, under, window_.top, window_.left);
                background_.pixels = under.pixels;
            } else {
                draw(object, picture_, window_.top, window_.left);
            }
            at_ += 2;
            break;
        }
        default:  // not a command: the end
            return Step::End;
        }
    }
}

void Animation::frame()
{
    // ovl0 03b362: the frame is shown, then each object goes on
    lastFrame_ = nis_.now();
    if (!drawn_)
        redraw();
    drawn_ = false;
    for (Object& object : objects_) {
        if (object.current == 0)
            continue;
        if (object.first != object.last) {
            const int period = (object.flags >> 8) & 0x0F;
            if (period <= object.pictureCount++) {
                object.pictureCount = 0;
                object.current += (object.flags & 0x1000) ? -1 : 1;
                if (object.flags & 0x2000) {
                    if (object.current < object.first) {
                        object.current = object.first + 1;
                        object.flags &= uint16_t(~0x1000);
                    } else if (object.current > object.last) {
                        object.current = object.last - 1;
                        object.flags |= 0x1000;
                    }
                } else if (object.current < object.first) {
                    object.current = object.last;
                } else if (object.current > object.last) {
                    object.current = object.first;
                }
            }
        }
        const int period = (object.flags >> 4) & 0x0F;
        if (period <= object.moveCount++) {
            object.moveCount = 0;
            object.x += object.vx;
            object.y += object.vy;
            object.vx += object.ax;
            object.vy += object.ay;
        }
    }
}

void Animation::draw(const Object& object, Canvas& on, int top, int left)
{
    if (object.current == 0)
        return;
    drawShape(on, nis_.shape(set_, object.current), top + int16_t(object.y >> 16), left + int16_t(object.x >> 16),
              (object.flags & 0x0F) != kOpaque);
}

void Animation::keepScreen()
{
    background_.pixels = nis_.screen().pixels;
}

std::vector<int> Animation::pictures() const
{
    std::vector<int> used;
    size_t at = kHeaderSize;
    while (at < script_.size()) {
        const uint8_t command = script_[at];
        size_t size = 0;
        switch (command) {
        case 0:
            return used;
        case 1: size = 4; break;
        case 2: case 3: case 4: case 5: size = 2; break;
        case 6: size = 1; break;
        case 7: size = 0; break;
        default:
            if ((command & 0xFC) == 0x10)
                size = 2;
            else if ((command & 0xFC) == 0x14)
                size = 4;
            else if ((command & 0xE0) == 0x20 || (command & 0xE0) == 0x40 || (command & 0xE0) == 0x60)
                size = 4;
            else if ((command & 0xE0) == 0x80) {
                const int first = word(at + 1), last = word(at + 3);
                for (int i = first; first != 0 && i <= last && i < first + 512; ++i)
                    if (std::find(used.begin(), used.end(), i) == used.end())
                        used.push_back(i);
                size = 4;
            } else if ((command & 0xE0) == 0xA0 || (command & 0xE0) == 0xC0)
                size = 8;
            else if ((command & 0xE0) == 0xE0)
                size = 1;
            else
                return used;
        }
        at += 1 + size;
    }
    return used;
}

void Animation::redraw()
{
    // ovl0 03b4e0: what is under the window, the objects in their order;
    // the scene's function after them, and what it drew on the window
    copyRect(background_, picture_, window_);
    for (const Object& object : objects_)
        draw(object, picture_, window_.top, window_.left);
    copyRect(picture_, nis_.screen(), window_);
    if (frameNumber_ != 0 && call_) {
        call_(*this, frameNumber_);
        copyRect(picture_, nis_.screen(), window_);
    }
}

} // namespace pop2dos
