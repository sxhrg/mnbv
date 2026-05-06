// tests/test_task_graph.cpp - Tests for TaskGraph and enhanced CancelToken
#include "test_framework.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/task_graph.h"
#include "hola/core/cancel_token.h"
#include "hola/core/thread_pool.h"

#include <atomic>
#include <thread>
#include <chrono>
#include <vector>

using namespace hola;

// ---- TaskGraph tests ----

TEST(TaskGraph_SingleTask) {
    TaskGraph graph;
    bool ran = false;
    graph.add_task("A", [&]() { ran = true; });
    auto result = graph.execute();
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(ran);
    return true;
}

TEST(TaskGraph_LinearChain) {
    TaskGraph graph;
    std::vector<int> order;

    auto a = graph.add_task("A", [&]() { order.push_back(0); });
    auto b = graph.add_task("B", [&]() { order.push_back(1); });
    auto c = graph.add_task("C", [&]() { order.push_back(2); });

    graph.add_dependency(b, a); // B depends on A
    graph.add_dependency(c, b); // C depends on B

    auto result = graph.execute();
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(order.size(), 3u);
    ASSERT_EQ(order[0], 0);
    ASSERT_EQ(order[1], 1);
    ASSERT_EQ(order[2], 2);
    return true;
}

TEST(TaskGraph_DiamondDependency) {
    TaskGraph graph;
    std::atomic<int> count{0};
    std::atomic<bool> a_done{false};
    std::atomic<bool> b_done{false};
    std::atomic<bool> c_done{false};
    std::atomic<bool> d_done{false};
    std::atomic<bool> order_ok{true};

    auto a = graph.add_task("A", [&]() { count++; a_done = true; });
    auto b = graph.add_task("B", [&]() {
        if (!a_done.load()) {
            order_ok.store(false, std::memory_order_release);
        }
        count++;
        b_done = true;
    });
    auto c = graph.add_task("C", [&]() {
        if (!a_done.load()) {
            order_ok.store(false, std::memory_order_release);
        }
        count++;
        c_done = true;
    });
    auto d = graph.add_task("D", [&]() {
        if (!b_done.load() || !c_done.load()) {
            order_ok.store(false, std::memory_order_release);
        }
        count++;
        d_done = true;
    });

    graph.add_dependency(b, a); // B depends on A
    graph.add_dependency(c, a); // C depends on A
    graph.add_dependency(d, b); // D depends on B
    graph.add_dependency(d, c); // D depends on C

    auto result = graph.execute();
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(count.load(), 4);
    ASSERT_TRUE(order_ok.load(std::memory_order_acquire));
    ASSERT_TRUE(d_done.load());
    return true;
}

TEST(TaskGraph_CycleDetection) {
    TaskGraph graph;
    auto a = graph.add_task("A", []() {});
    auto b = graph.add_task("B", []() {});
    auto c = graph.add_task("C", []() {});

    graph.add_dependency(b, a);
    graph.add_dependency(c, b);
    graph.add_dependency(a, c); // creates cycle

    ASSERT_TRUE(graph.has_cycle());

    auto result = graph.execute();
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::FailedPrecondition);
    return true;
}

TEST(TaskGraph_CancellationMidExecution) {
    TaskGraph graph;
    auto cancel = std::make_shared<CancelToken>();
    std::atomic<int> executed{0};

    graph.add_task("A", [&]() { executed++; cancel->cancel(); });
    graph.add_task("B", [&]() { executed++; });
    graph.add_task("C", [&]() { executed++; });

    // No dependencies, sequential: A runs first, cancels, B and C should be skipped
    auto result = graph.execute(cancel);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::Cancelled);
    ASSERT_EQ(executed.load(), 1);
    return true;
}

TEST(TaskGraph_ParallelExecution) {
    ThreadPool pool(2);
    TaskGraph graph(&pool);
    std::atomic<int> count{0};
    std::atomic<bool> a_done{false};
    std::atomic<bool> b_done{false};
    std::atomic<bool> c_done{false};
    std::atomic<bool> dependency_ok{true};

    auto a = graph.add_task("A", [&]() {
        count++;
        a_done.store(true, std::memory_order_release);
    });
    auto b = graph.add_task("B", [&]() {
        // B depends on A, so A must be done
        if (!a_done.load(std::memory_order_acquire)) {
            dependency_ok.store(false, std::memory_order_release);
        }
        count++;
        b_done.store(true, std::memory_order_release);
    });
    auto c = graph.add_task("C", [&]() {
        if (!a_done.load(std::memory_order_acquire)) {
            dependency_ok.store(false, std::memory_order_release);
        }
        count++;
        c_done.store(true, std::memory_order_release);
    });

    graph.add_dependency(b, a);
    graph.add_dependency(c, a);

    auto result = graph.execute();
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(count.load(), 3);
    ASSERT_TRUE(dependency_ok.load(std::memory_order_acquire));
    ASSERT_TRUE(b_done.load());
    ASSERT_TRUE(c_done.load());
    return true;
}

TEST(TaskGraph_ParallelPreCancelledChainDrainsCleanly) {
    ThreadPool pool(1);
    TaskGraph graph(&pool);
    auto cancel = std::make_shared<CancelToken>();
    std::atomic<int> executed{0};

    auto a = graph.add_task("A", [&]() { executed++; });
    auto b = graph.add_task("B", [&]() { executed++; });
    auto c = graph.add_task("C", [&]() { executed++; });

    graph.add_dependency(c, b);

    cancel->cancel_with_reason("pre-cancelled");

    const auto start = std::chrono::steady_clock::now();
    auto result = graph.execute(cancel);
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start);

    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::Cancelled);
    ASSERT_EQ(executed.load(), 0);
    ASSERT_TRUE(elapsed.count() < 500);
    (void)a;
    return true;
}

// ---- CancelToken tests ----

TEST(CancelToken_BasicCancel) {
    CancelToken token;
    ASSERT_TRUE(!token.is_cancelled());
    token.cancel();
    ASSERT_TRUE(token.is_cancelled());
    // Double cancel is safe
    token.cancel();
    ASSERT_TRUE(token.is_cancelled());
    return true;
}

TEST(CancelToken_CancelWithReason) {
    CancelToken token;
    token.cancel_with_reason("user requested");
    ASSERT_TRUE(token.is_cancelled());
    ASSERT_EQ(token.cancel_reason(), std::string("user requested"));
    return true;
}

TEST(CancelToken_ProgressReporting) {
    CancelToken token;
    ASSERT_NEAR(token.progress(), 0.0f, 0.001f);

    token.report_progress(0.5f);
    ASSERT_NEAR(token.progress(), 0.5f, 0.001f);

    token.report_progress(1.0f);
    ASSERT_NEAR(token.progress(), 1.0f, 0.001f);

    // Clamping
    token.report_progress(2.0f);
    ASSERT_NEAR(token.progress(), 1.0f, 0.001f);

    token.report_progress(-1.0f);
    ASSERT_NEAR(token.progress(), 0.0f, 0.001f);
    return true;
}

TEST(CancelToken_RecoveryTokenRoundTrip) {
    CancelToken token;
    token.report_progress(0.375f);
    token.set_recovery_point("decode.frame", "phase_a");
    token.cancel_with_reason("user requested");

    auto recovery = token.recovery_token();
    ASSERT_TRUE(recovery.has_value());
    ASSERT_EQ(recovery->checkpoint_key, std::string("decode.frame"));
    ASSERT_EQ(recovery->detail, std::string("phase_a"));
    ASSERT_EQ(recovery->cancel_reason, std::string("user requested"));
    ASSERT_NEAR(recovery->progress, 0.375f, 0.001f);
    ASSERT_TRUE(recovery->sequence > 0);

    CancelToken restored;
    ASSERT_TRUE(restored.restore_from_recovery_token(*recovery).ok());

    ASSERT_TRUE(!restored.is_cancelled());
    ASSERT_EQ(restored.cancel_reason(), std::string());
    ASSERT_NEAR(restored.progress(), 0.375f, 0.001f);

    auto restored_recovery = restored.recovery_token();
    ASSERT_TRUE(restored_recovery.has_value());
    ASSERT_EQ(restored_recovery->checkpoint_key, std::string("decode.frame"));
    ASSERT_EQ(restored_recovery->detail, std::string("phase_a"));
    ASSERT_EQ(restored_recovery->cancel_reason, std::string());
    ASSERT_EQ(restored_recovery->sequence, recovery->sequence);
    return true;
}

TEST(CancelToken_RecoveryTokenJsonRoundTrip) {
    CancelToken token;
    token.report_progress(0.875f);
    token.set_recovery_point("render.export", "frame_128");
    token.cancel_with_reason("user_cancelled");

    auto recovery = token.recovery_token();
    ASSERT_TRUE(recovery.has_value());

    JsonWriter writer;
    ASSERT_TRUE(recovery->serialize(writer).ok());

    const std::string json = writer.to_string();
    JsonReader reader(json);
    auto parsed = CancelToken::RecoveryToken::deserialize(reader);
    ASSERT_TRUE(parsed.ok());
    ASSERT_EQ(parsed.value().version, SemanticVersion(1, 0, 0));
    ASSERT_EQ(parsed.value().checkpoint_key, std::string("render.export"));
    ASSERT_EQ(parsed.value().detail, std::string("frame_128"));
    ASSERT_EQ(parsed.value().cancel_reason, std::string("user_cancelled"));
    ASSERT_NEAR(parsed.value().progress, 0.875f, 0.001f);
    ASSERT_EQ(parsed.value().sequence, recovery->sequence);
    return true;
}

TEST(CancelToken_RecoveryTokenJsonRejectsInvalidProgress) {
    JsonReader reader(R"({
        "version":"1.0.0",
        "checkpoint_key":"render.export",
        "detail":"frame_128",
        "cancel_reason":"",
        "progress":1.5,
        "sequence":1
    })");
    auto parsed = CancelToken::RecoveryToken::deserialize(reader);
    ASSERT_TRUE(!parsed.ok());
    ASSERT_EQ(parsed.error().code(), StatusCode::InvalidArgument);
    ASSERT_TRUE(parsed.error().message().find("progress") != std::string::npos);
    return true;
}

TEST(CancelToken_RecoveryTokenJsonRejectsMissingCheckpointKey) {
    JsonReader reader(R"({
        "version":"1.0.0",
        "detail":"frame_128",
        "cancel_reason":"",
        "progress":0.5,
        "sequence":1
    })");
    auto parsed = CancelToken::RecoveryToken::deserialize(reader);
    ASSERT_TRUE(!parsed.ok());
    ASSERT_EQ(parsed.error().code(), StatusCode::ParseError);
    ASSERT_TRUE(parsed.error().message().find("checkpoint_key") != std::string::npos);
    return true;
}

TEST(CancelToken_RecoveryTokenJsonRejectsUnsupportedVersion) {
    JsonReader reader(R"({
        "version":"2.0.0",
        "checkpoint_key":"timeline.decode",
        "detail":"phase_b",
        "cancel_reason":"",
        "progress":0.25,
        "sequence":7
    })");
    auto parsed = CancelToken::RecoveryToken::deserialize(reader);
    ASSERT_TRUE(!parsed.ok());
    ASSERT_EQ(parsed.error().code(), StatusCode::Unsupported);
    ASSERT_TRUE(parsed.error().message().find("unsupported") != std::string::npos);
    return true;
}

TEST(CancelToken_RecoveryTokenJsonSkipsUnknownFields) {
    JsonReader reader(R"({
        "version":"1.0.0",
        "checkpoint_key":"timeline.decode",
        "detail":"phase_b",
        "cancel_reason":"",
        "progress":0.25,
        "sequence":7,
        "extra":{"nested":[1,2,3]}
    })");
    auto parsed = CancelToken::RecoveryToken::deserialize(reader);
    ASSERT_TRUE(parsed.ok());
    ASSERT_EQ(parsed.value().checkpoint_key, std::string("timeline.decode"));
    ASSERT_EQ(parsed.value().sequence, static_cast<u64>(7));
    ASSERT_NEAR(parsed.value().progress, 0.25f, 0.001f);
    return true;
}

TEST(CancelToken_RestoreRejectsEmptyRecoveryToken) {
    CancelToken token;
    CancelToken::RecoveryToken empty;
    auto status = token.restore_from_recovery_token(empty);
    ASSERT_TRUE(!status.ok());
    ASSERT_EQ(status.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(CancelToken_ClearRecoveryPoint) {
    CancelToken token;
    token.report_progress(0.5f);
    token.set_recovery_point("encode.frame", "halfway");
    ASSERT_TRUE(token.recovery_token().has_value());

    token.clear_recovery_point();
    ASSERT_TRUE(!token.recovery_token().has_value());
    ASSERT_NEAR(token.progress(), 0.5f, 0.001f);
    return true;
}

TEST(CancelToken_OnCancelCallback) {
    auto token = std::make_shared<CancelToken>();
    bool fired = false;
    token->on_cancel([&]() { fired = true; });
    ASSERT_TRUE(!fired);
    token->cancel();
    ASSERT_TRUE(fired);
    return true;
}

TEST(CancelScope_AutoCancel) {
    auto token = std::make_shared<CancelToken>();
    {
        CancelScope scope(token);
        ASSERT_TRUE(!token->is_cancelled());
    } // scope destroyed here
    ASSERT_TRUE(token->is_cancelled());
    return true;
}

TEST(CancelScope_ReleasePreventCancel) {
    auto token = std::make_shared<CancelToken>();
    {
        CancelScope scope(token);
        scope.release();
    }
    ASSERT_TRUE(!token->is_cancelled());
    return true;
}

TEST(TimeoutToken_AutoCancelsAfterTimeout) {
    auto token = std::make_shared<TimeoutToken>(std::chrono::milliseconds(50));
    ASSERT_TRUE(!token->is_cancelled());
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    ASSERT_TRUE(token->is_cancelled());
    ASSERT_EQ(token->cancel_reason(), std::string("timeout"));
    return true;
}

TEST(TaskGraph_CancellationPublishesRecoveryCheckpoint) {
    TaskGraph graph;
    auto cancel = std::make_shared<CancelToken>();
    std::atomic<int> executed{0};

    graph.add_task("A", [&]() {
        executed++;
        cancel->report_progress(0.33f);
    });
    graph.add_task("B", [&]() {
        executed++;
        cancel->report_progress(0.66f);
        cancel->cancel_with_reason("stop_after_b");
    });
    graph.add_task("C", [&]() { executed++; });

    auto result = graph.execute(cancel);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::Cancelled);
    ASSERT_EQ(executed.load(), 2);

    auto recovery = cancel->recovery_token();
    ASSERT_TRUE(recovery.has_value());
    ASSERT_EQ(recovery->checkpoint_key, std::string("B"));
    ASSERT_EQ(recovery->detail, std::string("completed"));
    ASSERT_EQ(recovery->cancel_reason, std::string("stop_after_b"));
    ASSERT_NEAR(recovery->progress, 0.66f, 0.001f);
    return true;
}
