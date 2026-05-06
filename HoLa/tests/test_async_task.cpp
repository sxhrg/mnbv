// tests/test_async_task.cpp - 协程任务与异步桥接测试
#include "test_framework.h"
#include "hola/core/async_task.h"
#include "hola/core/thread_pool.h"

#include <atomic>
#include <thread>
#include <chrono>
#include <string>
#include <stdexcept>

using namespace hola;

// ---- Task<int> 基本 co_return ----

Task<int> simple_add(int a, int b) {
    co_return a + b;
}

TEST(AsyncTask_BasicCoReturn) {
    auto task = simple_add(3, 4);
    auto result = task.get();
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), 7);
    return true;
}

// ---- Task<void> ----

Task<void> set_flag(bool& flag) {
    flag = true;
    co_return;
}

TEST(AsyncTask_VoidTask) {
    bool flag = false;
    auto task = set_flag(flag);
    auto result = task.get();
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(flag);
    return true;
}

// ---- Task 嵌套 co_await ----

Task<int> inner_task(int x) {
    co_return x * 2;
}

Task<int> outer_task(int x) {
    auto r = co_await inner_task(x + 1);
    if (!r.ok()) co_return -1;
    co_return r.value() + 10;
}

TEST(AsyncTask_NestedCoAwait) {
    auto task = outer_task(5);
    auto result = task.get();
    ASSERT_TRUE(result.ok());
    // inner: (5+1)*2 = 12, outer: 12+10 = 22
    ASSERT_EQ(result.value(), 22);
    return true;
}

// ---- Promise/Future 基本 set/get ----

TEST(AsyncTask_PromiseFutureBasic) {
    Promise<int> p;
    auto f = p.get_future();
    ASSERT_TRUE(!f.is_ready());
    p.set_value(42);
    ASSERT_TRUE(f.is_ready());
    auto result = f.get();
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), 42);
    return true;
}

TEST(AsyncTask_PromiseFutureVoid) {
    Promise<void> p;
    auto f = p.get_future();
    ASSERT_TRUE(!f.is_ready());
    p.set_value();
    ASSERT_TRUE(f.is_ready());
    auto result = f.get();
    ASSERT_TRUE(result.ok());
    return true;
}

// ---- Future 超时等待 ----

TEST(AsyncTask_FutureWaitForTimeout) {
    Promise<int> p;
    auto f = p.get_future();
    // Should timeout since nobody sets the value
    bool ready = f.wait_for(std::chrono::milliseconds(10));
    ASSERT_TRUE(!ready);
    // Now set and verify
    p.set_value(99);
    ready = f.wait_for(std::chrono::milliseconds(100));
    ASSERT_TRUE(ready);
    ASSERT_EQ(f.get().value(), 99);
    return true;
}

// ---- Future 错误传播 ----

TEST(AsyncTask_FutureErrorPropagation) {
    Promise<int> p;
    auto f = p.get_future();
    p.set_error(Status::internal("test error", "test"));
    ASSERT_TRUE(f.is_ready());
    auto result = f.get();
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::Internal);
    return true;
}

TEST(AsyncTask_FutureVoidError) {
    Promise<void> p;
    auto f = p.get_future();
    p.set_error(Status::cancelled("aborted", "test"));
    auto result = f.get();
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::Cancelled);
    return true;
}

// ---- when_all 等待多个 ----

TEST(AsyncTask_WhenAll) {
    ThreadPool pool(2);
    std::vector<Future<int>> futures;

    for (int i = 0; i < 4; ++i) {
        Promise<int> p;
        futures.push_back(p.get_future());
        auto sp = std::make_shared<Promise<int>>(std::move(p));
        int val = i * 10;
        pool.submit([sp, val]() {
            sp->set_value(val);
        });
    }

    auto results = when_all(futures);
    ASSERT_EQ(results.size(), 4u);
    for (int i = 0; i < 4; ++i) {
        ASSERT_TRUE(results[i].ok());
        ASSERT_EQ(results[i].value(), i * 10);
    }
    return true;
}

TEST(AsyncTask_WhenAllVoid) {
    ThreadPool pool(2);
    std::vector<Future<void>> futures;
    std::atomic<int> counter{0};

    for (int i = 0; i < 3; ++i) {
        Promise<void> p;
        futures.push_back(p.get_future());
        auto sp = std::make_shared<Promise<void>>(std::move(p));
        pool.submit([sp, &counter]() {
            counter.fetch_add(1);
            sp->set_value();
        });
    }

    auto results = when_all(futures);
    ASSERT_EQ(results.size(), 3u);
    for (auto& r : results) {
        ASSERT_TRUE(r.ok());
    }
    ASSERT_EQ(counter.load(), 3);
    return true;
}

// ---- when_any 等待任一 ----

TEST(AsyncTask_WhenAny) {
    Promise<int> p0, p1, p2;
    auto f0 = p0.get_future();
    auto f1 = p1.get_future();
    auto f2 = p2.get_future();

    std::vector<Future<int>> futures;
    futures.push_back(std::move(f0));
    futures.push_back(std::move(f1));
    futures.push_back(std::move(f2));

    // Complete the middle one first
    p1.set_value(77);

    auto [idx, result] = when_any(futures);
    ASSERT_EQ(idx, 1);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), 77);

    // Clean up remaining promises
    p0.set_value(0);
    p2.set_value(0);
    return true;
}

// ---- 与 ThreadPool 集成 ----

Task<int> compute_task(int x) {
    co_return x * x + 1;
}

TEST(AsyncTask_SubmitToThreadPool) {
    ThreadPool pool(2);
    auto future = submit_task(pool, compute_task(7));
    auto result = future.get();
    ASSERT_TRUE(result.ok());
    // 7*7+1 = 50
    ASSERT_EQ(result.value(), 50);
    return true;
}

Task<void> void_compute_task(std::atomic<int>& out) {
    out.store(123);
    co_return;
}

TEST(AsyncTask_SubmitVoidToThreadPool) {
    ThreadPool pool(2);
    std::atomic<int> val{0};
    auto future = submit_task(pool, void_compute_task(val));
    auto result = future.get();
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(val.load(), 123);
    return true;
}

// ---- 异常转 Status ----

Task<int> throwing_task() {
    throw std::runtime_error("boom");
    co_return 0;
}

TEST(AsyncTask_ExceptionToStatus) {
    auto task = throwing_task();
    auto result = task.get();
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::Internal);
    // Message should contain "boom"
    ASSERT_TRUE(result.error().message().find("boom") != std::string::npos);
    return true;
}

Task<void> void_throwing_task() {
    throw std::runtime_error("void boom");
    co_return;
}

TEST(AsyncTask_VoidExceptionToStatus) {
    auto task = void_throwing_task();
    auto result = task.get();
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::Internal);
    ASSERT_TRUE(result.error().message().find("void boom") != std::string::npos);
    return true;
}

// ---- co_await Future from coroutine ----

Task<int> await_future_task(Future<int> f) {
    auto r = co_await f;
    if (!r.ok()) co_return -1;
    co_return r.value() + 100;
}

TEST(AsyncTask_CoAwaitFuture) {
    Promise<int> p;
    auto f = p.get_future();

    // Start coroutine that awaits the future
    ThreadPool pool(2);
    auto result_future = submit_task(pool, await_future_task(std::move(f)));

    // Give the coroutine time to start and suspend on the future
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    // Now fulfill the promise
    p.set_value(5);

    auto result = result_future.get();
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), 105);
    return true;
}

// ---- make_promise_future convenience ----

TEST(AsyncTask_MakePromiseFuture) {
    auto [p, f] = make_promise_future<std::string>();
    p.set_value("hello");
    auto result = f.get();
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), std::string("hello"));
    return true;
}
