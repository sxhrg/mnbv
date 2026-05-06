// hola/core/thread_pool.cpp
#include "hola/core/thread_pool.h"

namespace hola {

ThreadPool::ThreadPool(i32 num_threads) {
    if (num_threads <= 0) {
        num_threads = static_cast<i32>(std::thread::hardware_concurrency());
        if (num_threads <= 0) num_threads = 4;
    }

    workers_.reserve(num_threads);
    for (i32 i = 0; i < num_threads; ++i) {
        workers_.emplace_back([this] {
            for (;;) {
                std::function<void()> task;
                {
                    std::unique_lock<std::mutex> lock(mutex_);
                    cv_.wait(lock, [this] { return stopped_ || !tasks_.empty(); });
                    if (stopped_ && tasks_.empty()) return;
                    task = std::move(tasks_.front());
                    tasks_.pop();
                    ++active_;
                }
                task();
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    --active_;
                }
                done_cv_.notify_all();
            }
        });
    }
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopped_ = true;
    }
    cv_.notify_all();
    for (auto& w : workers_) {
        if (w.joinable()) w.join();
    }
}

i32 ThreadPool::pending_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(tasks_.size()) + active_;
}

void ThreadPool::wait_all() {
    std::unique_lock<std::mutex> lock(mutex_);
    done_cv_.wait(lock, [this] { return tasks_.empty() && active_ == 0; });
}

} // namespace hola
