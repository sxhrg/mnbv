// hola/core/async_task.h - 协程任务与异步桥接
// C++20 coroutine Task<T>, 轻量 Promise/Future, when_all/when_any
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/thread_pool.h"

#include <coroutine>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <variant>
#include <exception>
#include <chrono>
#include <vector>
#include <tuple>
#include <type_traits>

namespace hola {

// ============================================================================
// Forward declarations
// ============================================================================
template <typename T = void> class Task;
template <typename T> class Promise;
template <typename T> class Future;

// ============================================================================
// detail: shared state for Promise/Future pair
// ============================================================================
namespace detail {

template <typename T>
struct SharedState {
    std::mutex mutex;
    std::condition_variable cv;
    std::variant<std::monostate, T, Status> storage;  // empty | value | error
    std::atomic<bool> ready{false};
    std::coroutine_handle<> waiter{nullptr};  // coroutine waiting on this future

    void notify() {
        std::coroutine_handle<> h = nullptr;
        {
            std::lock_guard<std::mutex> lk(mutex);
            ready.store(true, std::memory_order_release);
            h = waiter;
            waiter = nullptr;
        }
        cv.notify_all();
        if (h) h.resume();
    }
};

template <>
struct SharedState<void> {
    std::mutex mutex;
    std::condition_variable cv;
    std::variant<std::monostate, Status> storage;  // empty=ok | error
    std::atomic<bool> ready{false};
    bool has_value{false};  // distinguish ok from empty
    std::coroutine_handle<> waiter{nullptr};

    void notify() {
        std::coroutine_handle<> h = nullptr;
        {
            std::lock_guard<std::mutex> lk(mutex);
            ready.store(true, std::memory_order_release);
            h = waiter;
            waiter = nullptr;
        }
        cv.notify_all();
        if (h) h.resume();
    }
};

// ============================================================================
// Task promise_type & coroutine machinery
// ============================================================================
template <typename T>
struct TaskPromise {
    std::variant<std::monostate, T, Status> result;
    std::coroutine_handle<> continuation{nullptr};
    std::exception_ptr exception{nullptr};
    std::mutex completion_mutex;
    std::condition_variable completion_cv;
    std::atomic<bool> completed{false};
    std::atomic<bool> started{false};

    Task<T> get_return_object();

    void signal_completion() {
        {
            std::lock_guard<std::mutex> lock(completion_mutex);
            completed.store(true, std::memory_order_release);
        }
        completion_cv.notify_all();
    }

    std::suspend_always initial_suspend() noexcept { return {}; }

    struct FinalAwaiter {
        bool await_ready() noexcept { return false; }
        std::coroutine_handle<> await_suspend(std::coroutine_handle<TaskPromise<T>> h) noexcept {
            auto& promise = h.promise();
            promise.signal_completion();
            if (promise.continuation)
                return promise.continuation;
            return std::noop_coroutine();
        }
        void await_resume() noexcept {}
    };

    FinalAwaiter final_suspend() noexcept { return {}; }

    void return_value(T value) {
        result.template emplace<1>(std::move(value));
    }

    void unhandled_exception() {
        exception = std::current_exception();
    }

    Result<T> get_result() {
        if (exception) {
            try { std::rethrow_exception(exception); }
            catch (const std::exception& e) {
                return Status::internal(std::string("exception: ") + e.what(), "async_task");
            }
            catch (...) {
                return Status::internal("unknown exception", "async_task");
            }
        }
        if (std::holds_alternative<Status>(result))
            return std::get<Status>(result);
        return std::get<1>(result);
    }
};

template <>
struct TaskPromise<void> {
    Status error;
    bool has_error{false};
    std::coroutine_handle<> continuation{nullptr};
    std::exception_ptr exception{nullptr};
    std::mutex completion_mutex;
    std::condition_variable completion_cv;
    std::atomic<bool> completed{false};
    std::atomic<bool> started{false};

    Task<void> get_return_object();

    void signal_completion() {
        {
            std::lock_guard<std::mutex> lock(completion_mutex);
            completed.store(true, std::memory_order_release);
        }
        completion_cv.notify_all();
    }

    std::suspend_always initial_suspend() noexcept { return {}; }

    struct FinalAwaiter {
        bool await_ready() noexcept { return false; }
        std::coroutine_handle<> await_suspend(std::coroutine_handle<TaskPromise<void>> h) noexcept {
            auto& promise = h.promise();
            promise.signal_completion();
            if (promise.continuation)
                return promise.continuation;
            return std::noop_coroutine();
        }
        void await_resume() noexcept {}
    };

    FinalAwaiter final_suspend() noexcept { return {}; }

    void return_void() {}

    void unhandled_exception() {
        exception = std::current_exception();
    }

    Result<void> get_result() {
        if (exception) {
            try { std::rethrow_exception(exception); }
            catch (const std::exception& e) {
                return Status::internal(std::string("exception: ") + e.what(), "async_task");
            }
            catch (...) {
                return Status::internal("unknown exception", "async_task");
            }
        }
        if (has_error)
            return error;
        return Result<void>{};
    }
};

} // namespace detail

// ============================================================================
// Task<T> — lazy coroutine task
// ============================================================================
template <typename T>
class Task {
public:
    using promise_type = detail::TaskPromise<T>;
    using handle_type = std::coroutine_handle<promise_type>;

    explicit Task(handle_type h) : handle_(h) {}

    Task(Task&& other) noexcept : handle_(other.handle_) { other.handle_ = nullptr; }
    Task& operator=(Task&& other) noexcept {
        if (this != &other) {
            if (handle_) handle_.destroy();
            handle_ = other.handle_;
            other.handle_ = nullptr;
        }
        return *this;
    }

    Task(const Task&) = delete;
    Task& operator=(const Task&) = delete;

    ~Task() { if (handle_) handle_.destroy(); }

    // Awaiter: allows co_await on Task<T>
    struct Awaiter {
        handle_type handle;
        bool await_ready() noexcept { return false; }
        std::coroutine_handle<> await_suspend(std::coroutine_handle<> caller) noexcept {
            handle.promise().continuation = caller;
            return handle;  // symmetric transfer: start the task
        }
        Result<T> await_resume() {
            return handle.promise().get_result();
        }
    };

    Awaiter operator co_await() {
        return Awaiter{handle_};
    }

    // Synchronous blocking get (runs the coroutine inline on current thread)
    Result<T> get() {
        if (!handle_) return Status::internal("null task", "async_task");
        auto& promise = handle_.promise();
        if (!promise.started.exchange(true, std::memory_order_acq_rel)) {
            handle_.resume();
        }
        if (!promise.completed.load(std::memory_order_acquire)) {
            std::unique_lock<std::mutex> lock(promise.completion_mutex);
            promise.completion_cv.wait(lock, [&promise] {
                return promise.completed.load(std::memory_order_acquire);
            });
        }
        return handle_.promise().get_result();
    }

    // Detach handle (for manual management)
    handle_type release() {
        auto h = handle_;
        handle_ = nullptr;
        return h;
    }

    handle_type handle() const { return handle_; }

private:
    handle_type handle_;
};

// get_return_object implementations
namespace detail {
    template <typename T>
    Task<T> TaskPromise<T>::get_return_object() {
        return Task<T>{std::coroutine_handle<TaskPromise<T>>::from_promise(*this)};
    }

    inline Task<void> TaskPromise<void>::get_return_object() {
        return Task<void>{std::coroutine_handle<TaskPromise<void>>::from_promise(*this)};
    }
} // namespace detail

// ============================================================================
// Promise<T> / Future<T> — lightweight promise/future pair
// ============================================================================
template <typename T>
class Future {
public:
    explicit Future(std::shared_ptr<detail::SharedState<T>> state) : state_(std::move(state)) {}

    Future(Future&&) = default;
    Future& operator=(Future&&) = default;
    Future(const Future&) = default;
    Future& operator=(const Future&) = default;

    bool is_ready() const {
        return state_->ready.load(std::memory_order_acquire);
    }

    Result<T> get() const {
        std::unique_lock<std::mutex> lk(state_->mutex);
        state_->cv.wait(lk, [&] { return state_->ready.load(std::memory_order_acquire); });
        if (std::holds_alternative<Status>(state_->storage))
            return std::get<Status>(state_->storage);
        return std::get<1>(state_->storage);
    }

    bool wait_for(std::chrono::milliseconds duration) const {
        std::unique_lock<std::mutex> lk(state_->mutex);
        return state_->cv.wait_for(lk, duration, [&] {
            return state_->ready.load(std::memory_order_acquire);
        });
    }

    // co_await support
    struct Awaiter {
        std::shared_ptr<detail::SharedState<T>> state;

        bool await_ready() noexcept {
            return state->ready.load(std::memory_order_acquire);
        }

        bool await_suspend(std::coroutine_handle<> h) noexcept {
            std::lock_guard<std::mutex> lk(state->mutex);
            if (state->ready.load(std::memory_order_acquire))
                return false;  // already ready, don't suspend
            state->waiter = h;
            return true;
        }

        Result<T> await_resume() {
            if (std::holds_alternative<Status>(state->storage))
                return std::get<Status>(state->storage);
            return std::get<1>(state->storage);
        }
    };

    Awaiter operator co_await() const {
        return Awaiter{state_};
    }

private:
    std::shared_ptr<detail::SharedState<T>> state_;

    template <typename U> friend class Promise;
};

template <>
class Future<void> {
public:
    explicit Future(std::shared_ptr<detail::SharedState<void>> state) : state_(std::move(state)) {}

    Future(Future&&) = default;
    Future& operator=(Future&&) = default;
    Future(const Future&) = default;
    Future& operator=(const Future&) = default;

    bool is_ready() const {
        return state_->ready.load(std::memory_order_acquire);
    }

    Result<void> get() const {
        std::unique_lock<std::mutex> lk(state_->mutex);
        state_->cv.wait(lk, [&] { return state_->ready.load(std::memory_order_acquire); });
        if (std::holds_alternative<Status>(state_->storage))
            return std::get<Status>(state_->storage);
        return Result<void>{};
    }

    bool wait_for(std::chrono::milliseconds duration) const {
        std::unique_lock<std::mutex> lk(state_->mutex);
        return state_->cv.wait_for(lk, duration, [&] {
            return state_->ready.load(std::memory_order_acquire);
        });
    }

    struct Awaiter {
        std::shared_ptr<detail::SharedState<void>> state;

        bool await_ready() noexcept {
            return state->ready.load(std::memory_order_acquire);
        }

        bool await_suspend(std::coroutine_handle<> h) noexcept {
            std::lock_guard<std::mutex> lk(state->mutex);
            if (state->ready.load(std::memory_order_acquire))
                return false;
            state->waiter = h;
            return true;
        }

        Result<void> await_resume() {
            if (std::holds_alternative<Status>(state->storage))
                return std::get<Status>(state->storage);
            return Result<void>{};
        }
    };

    Awaiter operator co_await() const {
        return Awaiter{state_};
    }

private:
    std::shared_ptr<detail::SharedState<void>> state_;

    friend class Promise<void>;
};

// ============================================================================
// Promise<T>
// ============================================================================
template <typename T>
class Promise {
public:
    Promise() : state_(std::make_shared<detail::SharedState<T>>()) {}

    Promise(Promise&&) = default;
    Promise& operator=(Promise&&) = default;
    Promise(const Promise&) = delete;
    Promise& operator=(const Promise&) = delete;

    Future<T> get_future() const { return Future<T>(state_); }

    void set_value(T value) {
        {
            std::lock_guard<std::mutex> lk(state_->mutex);
            if (state_->ready.load(std::memory_order_relaxed)) return;
            state_->storage.template emplace<1>(std::move(value));
        }
        state_->notify();
    }

    void set_error(Status status) {
        {
            std::lock_guard<std::mutex> lk(state_->mutex);
            if (state_->ready.load(std::memory_order_relaxed)) return;
            state_->storage.template emplace<Status>(std::move(status));
        }
        state_->notify();
    }

private:
    std::shared_ptr<detail::SharedState<T>> state_;
};

template <>
class Promise<void> {
public:
    Promise() : state_(std::make_shared<detail::SharedState<void>>()) {}

    Promise(Promise&&) = default;
    Promise& operator=(Promise&&) = default;
    Promise(const Promise&) = delete;
    Promise& operator=(const Promise&) = delete;

    Future<void> get_future() const { return Future<void>(state_); }

    void set_value() {
        {
            std::lock_guard<std::mutex> lk(state_->mutex);
            if (state_->ready.load(std::memory_order_relaxed)) return;
            state_->has_value = true;
        }
        state_->notify();
    }

    void set_error(Status status) {
        {
            std::lock_guard<std::mutex> lk(state_->mutex);
            if (state_->ready.load(std::memory_order_relaxed)) return;
            state_->storage.template emplace<Status>(std::move(status));
        }
        state_->notify();
    }

private:
    std::shared_ptr<detail::SharedState<void>> state_;
};

// ============================================================================
// make_promise_future — convenience factory
// ============================================================================
template <typename T>
std::pair<Promise<T>, Future<T>> make_promise_future() {
    Promise<T> p;
    auto f = p.get_future();
    return {std::move(p), std::move(f)};
}

// ============================================================================
// submit_task — run a Task<T> on a ThreadPool, returns Future<T>
// ============================================================================
template <typename T>
Future<T> submit_task(ThreadPool& pool, Task<T> task) {
    auto [promise, future] = make_promise_future<T>();
    auto shared_task = std::make_shared<Task<T>>(std::move(task));
    auto shared_promise = std::make_shared<Promise<T>>(std::move(promise));
    pool.submit([shared_task, shared_promise]() {
        auto result = shared_task->get();
        if (result.ok())
            shared_promise->set_value(std::move(result.value()));
        else
            shared_promise->set_error(std::move(result.error()));
    });
    return std::move(future);
}

// void specialization
inline Future<void> submit_task(ThreadPool& pool, Task<void> task) {
    auto [promise, future] = make_promise_future<void>();
    auto shared_task = std::make_shared<Task<void>>(std::move(task));
    auto shared_promise = std::make_shared<Promise<void>>(std::move(promise));
    pool.submit([shared_task, shared_promise]() {
        auto result = shared_task->get();
        if (result.ok())
            shared_promise->set_value();
        else
            shared_promise->set_error(std::move(result.error()));
    });
    return std::move(future);
}

// ============================================================================
// when_all — wait for all futures to complete
// ============================================================================
template <typename T>
std::vector<Result<T>> when_all(const std::vector<Future<T>>& futures) {
    std::vector<Result<T>> results;
    results.reserve(futures.size());
    for (auto& f : futures) {
        results.push_back(f.get());
    }
    return results;
}

inline std::vector<Result<void>> when_all(const std::vector<Future<void>>& futures) {
    std::vector<Result<void>> results;
    results.reserve(futures.size());
    for (auto& f : futures) {
        results.push_back(f.get());
    }
    return results;
}

// ============================================================================
// when_any — wait for any one future to complete, returns its index + result
// ============================================================================
template <typename T>
std::pair<i32, Result<T>> when_any(const std::vector<Future<T>>& futures) {
    if (futures.empty())
        return {-1, Status::invalid_argument("empty futures list", "async_task")};

    // Spin-poll with backoff until one is ready
    while (true) {
        for (i32 i = 0; i < static_cast<i32>(futures.size()); ++i) {
            if (futures[i].is_ready()) {
                return {i, futures[i].get()};
            }
        }
        std::this_thread::yield();
    }
}

inline std::pair<i32, Result<void>> when_any(const std::vector<Future<void>>& futures) {
    if (futures.empty())
        return {-1, Status::invalid_argument("empty futures list", "async_task")};

    while (true) {
        for (i32 i = 0; i < static_cast<i32>(futures.size()); ++i) {
            if (futures[i].is_ready()) {
                return {i, futures[i].get()};
            }
        }
        std::this_thread::yield();
    }
}

} // namespace hola
