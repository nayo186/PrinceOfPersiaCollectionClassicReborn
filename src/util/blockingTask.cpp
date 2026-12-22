// A function that runs a step at a time (see blockingTask.h)

#include "util/blockingTask.h"

namespace util {

void BlockingTask::start(std::function<void()> body)
{
    cancel();
    cancelled_ = false;
    taskTurn_ = false;
    running_ = true;
    thread_ = std::thread([this, body = std::move(body)]() {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            turn_.wait(lock, [this] { return taskTurn_; });
        }
        if (!cancelled_) {
            try {
                body();
            } catch (const Cancelled&) {
            }
        }
        std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
        taskTurn_ = false;
        turn_.notify_all();
    });
}

void BlockingTask::handOver(bool toTask)
{
    std::unique_lock<std::mutex> lock(mutex_);
    taskTurn_ = toTask;
    turn_.notify_all();
    turn_.wait(lock, [this, toTask] { return taskTurn_ != toTask || (toTask && !running_); });
}

void BlockingTask::resume()
{
    if (running_)
        handOver(true);
}

void BlockingTask::wait()
{
    handOver(false);
    if (cancelled_)
        throw Cancelled{};
}

void BlockingTask::cancel()
{
    if (!thread_.joinable())
        return;
    if (running_) {
        cancelled_ = true;
        handOver(true);
    }
    thread_.join();
    running_ = false;
}

} // namespace util
