#pragma once

// A function that runs a step at a time, for code that was written to wait
// in loops (a program's menus that wait for the next frame): it runs on its
// own thread, but only while the caller waits for it, so the two never run
// together. The function calls wait() where it waits for the next step;
// resume() runs it up to there. Destroying the task (or cancel()) while it
// waits ends it: wait() throws Cancelled, which the function lets pass.

#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

namespace util {

class BlockingTask {
public:
    struct Cancelled {};

    BlockingTask() = default;
    BlockingTask(const BlockingTask&) = delete;
    BlockingTask& operator=(const BlockingTask&) = delete;
    ~BlockingTask() { cancel(); }

    // Starts `body` (a running task is cancelled first); it does not run
    // until resume()
    void start(std::function<void()> body);
    // True from start() until the function has returned
    bool running() const { return running_; }
    // Runs the function until it waits or returns
    void resume();
    // From the function: back to the caller until the next resume()
    void wait();
    // Ends the function where it waits (it does not run any more)
    void cancel();

private:
    void handOver(bool toTask);

    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable turn_;
    bool taskTurn_ = false;    // whose turn it is
    bool cancelled_ = false;
    bool running_ = false;
};

} // namespace util
