// hola/core/thread_pool.h - 渲染线程池
// 借鉴 Olive RenderManager 的多线程调度设计
#pragma once

#include "hola/core/types.h"
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <functional>
#include <future>
#include <vector>

namespace hola {

class ThreadPool {
public:
    explicit ThreadPool(i32 num_threads = 0);
    ~ThreadPool();

    // 提交任务，返回 future
    template <typename F, typename... Args>
    auto submit(F&& f, Args&&... args) -> std::future<std::invoke_result_t<F, Args...>> {
        using R = std::invoke_result_t<F, Args...>;
        auto task = std::make_shared<std::packaged_task<R()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...)
        );
        auto future = task->get_future();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopped_) return future;
            tasks_.emplace([task]() { (*task)(); });
        }
        cv_.notify_one();
        return future;
    }

    i32 thread_count() const { return static_cast<i32>(workers_.size()); }
    i32 pending_count() const;

    void wait_all();

private:
    std::vector<std::thread>          workers_;
    std::queue<std::function<void()>> tasks_;
    mutable std::mutex                mutex_;
    std::condition_variable           cv_;
    std::condition_variable           done_cv_;
    bool                              stopped_ = false;
    i32                               active_  = 0;
};

} // namespace hola
