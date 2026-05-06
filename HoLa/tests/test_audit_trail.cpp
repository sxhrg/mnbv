// test_audit_trail.cpp - AuditTrail 单元测试
#include "test_framework.h"
#include "hola/workflow/audit_trail.h"

#include <thread>

using namespace hola;
using namespace hola::workflow;

TEST(AuditTrail_record_and_entries) {
    AuditTrail trail;
    auto st = trail.record(AuditLevel::Info, "user1", "open", "project.hola");
    ASSERT_TRUE(st.ok());
    ASSERT_EQ(trail.count(), 1);

    auto all = trail.entries();
    ASSERT_EQ(static_cast<i32>(all.size()), 1);
    ASSERT_EQ(all[0].actor, std::string("user1"));
    ASSERT_EQ(all[0].action, std::string("open"));
    ASSERT_EQ(all[0].target, std::string("project.hola"));
    ASSERT_TRUE(all[0].level == AuditLevel::Info);
    return true;
}

TEST(AuditTrail_record_with_detail) {
    AuditTrail trail;
    trail.record(AuditLevel::Warning, "plugin_x", "modify", "clip_01", "trimmed 5 frames");
    auto all = trail.entries();
    ASSERT_EQ(static_cast<i32>(all.size()), 1);
    ASSERT_EQ(all[0].detail, std::string("trimmed 5 frames"));
    return true;
}

TEST(AuditTrail_entries_by_level) {
    AuditTrail trail;
    trail.record(AuditLevel::Info, "sys", "start", "engine");
    trail.record(AuditLevel::Error, "sys", "crash", "renderer");
    trail.record(AuditLevel::Info, "sys", "stop", "engine");
    trail.record(AuditLevel::Critical, "sys", "data_loss", "project");

    auto infos = trail.entries_by_level(AuditLevel::Info);
    ASSERT_EQ(static_cast<i32>(infos.size()), 2);

    auto errors = trail.entries_by_level(AuditLevel::Error);
    ASSERT_EQ(static_cast<i32>(errors.size()), 1);
    ASSERT_EQ(errors[0].action, std::string("crash"));

    auto crits = trail.entries_by_level(AuditLevel::Critical);
    ASSERT_EQ(static_cast<i32>(crits.size()), 1);
    return true;
}

TEST(AuditTrail_entries_by_actor) {
    AuditTrail trail;
    trail.record(AuditLevel::Info, "alice", "edit", "clip_01");
    trail.record(AuditLevel::Info, "bob", "edit", "clip_02");
    trail.record(AuditLevel::Info, "alice", "save", "project");

    auto alice = trail.entries_by_actor("alice");
    ASSERT_EQ(static_cast<i32>(alice.size()), 2);

    auto bob = trail.entries_by_actor("bob");
    ASSERT_EQ(static_cast<i32>(bob.size()), 1);

    auto nobody = trail.entries_by_actor("charlie");
    ASSERT_EQ(static_cast<i32>(nobody.size()), 0);
    return true;
}

TEST(AuditTrail_entries_since) {
    AuditTrail trail;
    trail.record(AuditLevel::Info, "sys", "a", "t1");
    auto all1 = trail.entries();
    i64 ts_after_first = all1[0].timestamp_ms + 1;

    // 短暂等待确保时间戳不同
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    trail.record(AuditLevel::Info, "sys", "b", "t2");
    trail.record(AuditLevel::Info, "sys", "c", "t3");

    auto recent = trail.entries_since(ts_after_first);
    ASSERT_EQ(static_cast<i32>(recent.size()), 2);
    ASSERT_EQ(recent[0].action, std::string("b"));
    ASSERT_EQ(recent[1].action, std::string("c"));
    return true;
}

TEST(AuditTrail_max_entries_overflow) {
    AuditTrail trail;
    trail.max_entries = 5;

    for (int i = 0; i < 10; ++i) {
        trail.record(AuditLevel::Info, "sys", "action_" + std::to_string(i), "target");
    }

    ASSERT_EQ(trail.count(), 5);

    auto all = trail.entries();
    // 最旧的5条被丢弃，保留 action_5 ~ action_9
    ASSERT_EQ(all[0].action, std::string("action_5"));
    ASSERT_EQ(all[4].action, std::string("action_9"));
    return true;
}

TEST(AuditTrail_clear) {
    AuditTrail trail;
    trail.record(AuditLevel::Info, "sys", "a", "t");
    trail.record(AuditLevel::Info, "sys", "b", "t");
    ASSERT_EQ(trail.count(), 2);

    trail.clear();
    ASSERT_EQ(trail.count(), 0);
    ASSERT_EQ(static_cast<i32>(trail.entries().size()), 0);
    return true;
}

TEST(AuditTrail_empty_actor_rejected) {
    AuditTrail trail;
    auto st = trail.record(AuditLevel::Info, "", "action", "target");
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);
    ASSERT_EQ(trail.count(), 0);
    return true;
}

TEST(AuditTrail_empty_action_rejected) {
    AuditTrail trail;
    auto st = trail.record(AuditLevel::Info, "sys", "", "target");
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(AuditTrail_concurrent_writes) {
    AuditTrail trail;
    trail.max_entries = 10000;
    constexpr int per_thread = 200;
    constexpr int num_threads = 4;

    auto writer = [&](int id) {
        for (int i = 0; i < per_thread; ++i) {
            trail.record(AuditLevel::Info,
                         "thread_" + std::to_string(id),
                         "write_" + std::to_string(i),
                         "target");
        }
    };

    std::vector<std::thread> threads;
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back(writer, t);
    }
    for (auto& th : threads) th.join();

    ASSERT_EQ(trail.count(), per_thread * num_threads);
    return true;
}
