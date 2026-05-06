// tests/test_memory_planner.cpp - MemoryPlanner 测试
#include "test_framework.h"
#include "hola/ml/memory_planner.h"

using namespace hola;
using namespace hola::ml;

TEST(memory_planner_single_request) {
    MemoryPlanner mp;
    auto s = mp.request(0, 1024);
    ASSERT_TRUE(s.ok());
    auto r = mp.plan();
    ASSERT_TRUE(r.ok());
    auto& plan = r.value();
    ASSERT_EQ(static_cast<i32>(plan.blocks.size()), 1);
    ASSERT_EQ(plan.blocks[0].tensor_id, 0);
    ASSERT_EQ(plan.blocks[0].size, 1024);
    ASSERT_EQ(plan.blocks[0].offset, 0);
    ASSERT_EQ(plan.total_bytes, 1024);
    ASSERT_EQ(plan.peak_bytes, 1024);
    return true;
}

TEST(memory_planner_two_sequential) {
    MemoryPlanner mp;
    mp.request(0, 1024);
    mp.release(0);
    mp.request(1, 512);

    auto r = mp.plan();
    ASSERT_TRUE(r.ok());
    auto& plan = r.value();
    ASSERT_EQ(static_cast<i32>(plan.blocks.size()), 2);
    // tensor 1 应该复用 tensor 0 释放的空间
    ASSERT_EQ(plan.blocks[1].offset, 0);
    ASSERT_EQ(plan.blocks[1].size, 512);
    // 峰值应该是 1024（只有 tensor 0 活跃时）
    ASSERT_EQ(plan.peak_bytes, 1024);
    return true;
}

TEST(memory_planner_two_concurrent) {
    MemoryPlanner mp;
    mp.request(0, 1024);
    mp.request(1, 2048);

    auto r = mp.plan();
    ASSERT_TRUE(r.ok());
    auto& plan = r.value();
    ASSERT_EQ(static_cast<i32>(plan.blocks.size()), 2);
    // 两个同时活跃，不能复用
    ASSERT_EQ(plan.total_bytes, 1024 + 2048);
    ASSERT_EQ(plan.peak_bytes, 1024 + 2048);
    return true;
}

TEST(memory_planner_reuse_after_free) {
    MemoryPlanner mp;
    // 分配 A(1024), B(2048), 释放 A, 分配 C(512)
    mp.request(0, 1024);
    mp.request(1, 2048);
    mp.release(0);
    mp.request(2, 512);

    auto r = mp.plan();
    ASSERT_TRUE(r.ok());
    auto& plan = r.value();
    ASSERT_EQ(static_cast<i32>(plan.blocks.size()), 3);

    // C 应该复用 A 释放的空间 (offset=0, size=512)
    // 找到 tensor_id=2 的 block
    const MemoryBlock* c_block = nullptr;
    for (auto& b : plan.blocks) {
        if (b.tensor_id == 2) { c_block = &b; break; }
    }
    ASSERT_TRUE(c_block != nullptr);
    ASSERT_EQ(c_block->offset, 0);
    ASSERT_EQ(c_block->size, 512);

    // 峰值 = A + B = 3072
    ASSERT_EQ(plan.peak_bytes, 3072);
    return true;
}

TEST(memory_planner_complex_lifecycle) {
    MemoryPlanner mp;
    // A(100), B(200), release A, C(80), release B, D(300)
    mp.request(0, 100);
    mp.request(1, 200);
    mp.release(0);
    mp.request(2, 80);
    mp.release(1);
    mp.request(3, 300);

    auto r = mp.plan();
    ASSERT_TRUE(r.ok());
    auto& plan = r.value();
    ASSERT_EQ(static_cast<i32>(plan.blocks.size()), 4);

    // 峰值应该是 A+B = 300 时刻
    ASSERT_TRUE(plan.peak_bytes >= 300);
    return true;
}

TEST(memory_planner_request_invalid_size) {
    MemoryPlanner mp;
    auto s = mp.request(0, 0);
    ASSERT_TRUE(!s.ok());
    s = mp.request(1, -100);
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(memory_planner_duplicate_request) {
    MemoryPlanner mp;
    mp.request(0, 1024);
    auto s = mp.request(0, 512);
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(memory_planner_release_not_found) {
    MemoryPlanner mp;
    auto s = mp.release(99);
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(memory_planner_double_release) {
    MemoryPlanner mp;
    mp.request(0, 1024);
    mp.release(0);
    auto s = mp.release(0);
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(memory_planner_plan_empty) {
    MemoryPlanner mp;
    auto r = mp.plan();
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(memory_planner_reset) {
    MemoryPlanner mp;
    mp.request(0, 1024);
    mp.reset();
    auto r = mp.plan();
    ASSERT_TRUE(!r.ok()); // 重置后无请求
    // 重置后可以重新使用相同 id
    auto s = mp.request(0, 512);
    ASSERT_TRUE(s.ok());
    return true;
}

TEST(memory_planner_peak_calculation) {
    MemoryPlanner mp;
    // A(100), B(200), C(300) 全部同时活跃
    mp.request(0, 100);
    mp.request(1, 200);
    mp.request(2, 300);
    // 释放全部
    mp.release(0);
    mp.release(1);
    mp.release(2);
    // D(50)
    mp.request(3, 50);

    auto r = mp.plan();
    ASSERT_TRUE(r.ok());
    auto& plan = r.value();
    // 峰值 = 100 + 200 + 300 = 600
    ASSERT_EQ(plan.peak_bytes, 600);
    // total_bytes = 600 (水位线)
    ASSERT_EQ(plan.total_bytes, 600);
    // D 应该复用释放的空间
    const MemoryBlock* d_block = nullptr;
    for (auto& b : plan.blocks) {
        if (b.tensor_id == 3) { d_block = &b; break; }
    }
    ASSERT_TRUE(d_block != nullptr);
    ASSERT_EQ(d_block->offset, 0);
    return true;
}
