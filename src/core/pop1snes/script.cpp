#include "core/pop1snes/script.h"

namespace pop1snes {

void Script::add(std::function<void()> action, int frames)
{
    steps_.push_back({std::move(action), frames});
}

void Script::addFirst(std::function<void()> action, int frames)
{
    steps_.push_front({std::move(action), frames});
}

void Script::run()
{
    while (waiting_ == 0 && !steps_.empty()) {
        Step step = std::move(steps_.front());
        steps_.pop_front();
        step.action();
        waiting_ = step.frames;
    }
    if (waiting_ > 0)
        --waiting_;
}

} // namespace pop1snes
