// tests/test_eval_scheduler.cpp - 拓扑排序、parallel_levels、EvalCache
#include "test_framework.h"
#include "hola/expr/eval_scheduler.h"
#include <algorithm>

using namespace hola;
using namespace hola::expr;

// --- topological_sort ---

TEST(EvalScheduler_TopoSort_Linear) {
    // A -> B -> C (linear chain)
    std::vector<EvalNode> nodes = {
        {0, "A", {}},
        {1, "B", {0}},
        {2, "C", {1}},
    };
    auto result = topological_sort(nodes);
    ASSERT_TRUE(!result.has_cycle);
    ASSERT_EQ(static_cast<i32>(result.order.size()), 3);

    // A must come before B, B before C
    auto pos = [&](i32 id) {
        for (i32 i = 0; i < static_cast<i32>(result.order.size()); ++i)
            if (result.order[i] == id) return i;
        return -1;
    };
    ASSERT_TRUE(pos(0) < pos(1));
    ASSERT_TRUE(pos(1) < pos(2));
    return true;
}

TEST(EvalScheduler_TopoSort_Diamond) {
    //   A
    //  / \
    // B   C
    //  \ /
    //   D
    std::vector<EvalNode> nodes = {
        {0, "A", {}},
        {1, "B", {0}},
        {2, "C", {0}},
        {3, "D", {1, 2}},
    };
    auto result = topological_sort(nodes);
    ASSERT_TRUE(!result.has_cycle);
    ASSERT_EQ(static_cast<i32>(result.order.size()), 4);

    auto pos = [&](i32 id) {
        for (i32 i = 0; i < static_cast<i32>(result.order.size()); ++i)
            if (result.order[i] == id) return i;
        return -1;
    };
    ASSERT_TRUE(pos(0) < pos(1));
    ASSERT_TRUE(pos(0) < pos(2));
    ASSERT_TRUE(pos(1) < pos(3));
    ASSERT_TRUE(pos(2) < pos(3));
    return true;
}

TEST(EvalScheduler_TopoSort_Cycle) {
    // A -> B -> C -> A
    std::vector<EvalNode> nodes = {
        {0, "A", {2}},
        {1, "B", {0}},
        {2, "C", {1}},
    };
    auto result = topological_sort(nodes);
    ASSERT_TRUE(result.has_cycle);
    ASSERT_TRUE(result.order.empty());
    return true;
}

TEST(EvalScheduler_TopoSort_SingleNode) {
    std::vector<EvalNode> nodes = {
        {0, "A", {}},
    };
    auto result = topological_sort(nodes);
    ASSERT_TRUE(!result.has_cycle);
    ASSERT_EQ(static_cast<i32>(result.order.size()), 1);
    ASSERT_EQ(result.order[0], 0);
    return true;
}

TEST(EvalScheduler_TopoSort_Disconnected) {
    std::vector<EvalNode> nodes = {
        {0, "A", {}},
        {1, "B", {}},
        {2, "C", {}},
    };
    auto result = topological_sort(nodes);
    ASSERT_TRUE(!result.has_cycle);
    ASSERT_EQ(static_cast<i32>(result.order.size()), 3);
    return true;
}

// --- parallel_levels ---

TEST(EvalScheduler_ParallelLevels_Diamond) {
    //   A
    //  / \
    // B   C
    //  \ /
    //   D
    std::vector<EvalNode> nodes = {
        {0, "A", {}},
        {1, "B", {0}},
        {2, "C", {0}},
        {3, "D", {1, 2}},
    };
    auto levels = parallel_levels(nodes);
    ASSERT_EQ(static_cast<i32>(levels.size()), 3);

    // Level 0: A
    ASSERT_EQ(static_cast<i32>(levels[0].size()), 1);
    ASSERT_EQ(levels[0][0], 0);

    // Level 1: B and C (parallel)
    ASSERT_EQ(static_cast<i32>(levels[1].size()), 2);
    auto& l1 = levels[1];
    ASSERT_TRUE((l1[0] == 1 && l1[1] == 2) || (l1[0] == 2 && l1[1] == 1));

    // Level 2: D
    ASSERT_EQ(static_cast<i32>(levels[2].size()), 1);
    ASSERT_EQ(levels[2][0], 3);
    return true;
}

TEST(EvalScheduler_ParallelLevels_Linear) {
    std::vector<EvalNode> nodes = {
        {0, "A", {}},
        {1, "B", {0}},
        {2, "C", {1}},
    };
    auto levels = parallel_levels(nodes);
    ASSERT_EQ(static_cast<i32>(levels.size()), 3);
    ASSERT_EQ(levels[0][0], 0);
    ASSERT_EQ(levels[1][0], 1);
    ASSERT_EQ(levels[2][0], 2);
    return true;
}

TEST(EvalScheduler_ParallelLevels_AllParallel) {
    std::vector<EvalNode> nodes = {
        {0, "A", {}},
        {1, "B", {}},
        {2, "C", {}},
    };
    auto levels = parallel_levels(nodes);
    ASSERT_EQ(static_cast<i32>(levels.size()), 1);
    ASSERT_EQ(static_cast<i32>(levels[0].size()), 3);
    return true;
}

// --- find_cycle ---

TEST(EvalScheduler_FindCycle_NoCycle) {
    std::vector<EvalNode> nodes = {
        {0, "A", {}},
        {1, "B", {0}},
        {2, "C", {1}},
    };
    auto cycle = find_cycle(nodes);
    ASSERT_TRUE(cycle.empty());
    return true;
}

TEST(EvalScheduler_FindCycle_SimpleCycle) {
    // A -> B -> C -> A
    std::vector<EvalNode> nodes = {
        {0, "A", {2}},
        {1, "B", {0}},
        {2, "C", {1}},
    };
    auto cycle = find_cycle(nodes);
    ASSERT_TRUE(!cycle.empty());
    // Cycle should contain at least 2 nodes
    ASSERT_TRUE(cycle.size() >= 2u);
    return true;
}

TEST(EvalScheduler_FindCycle_SelfLoop) {
    std::vector<EvalNode> nodes = {
        {0, "A", {0}},
    };
    auto cycle = find_cycle(nodes);
    ASSERT_TRUE(!cycle.empty());
    return true;
}

// --- EvalCache ---

TEST(EvalCache_SetAndGet) {
    EvalCache cache;
    cache.set(1, "hash", 12345);
    cache.set(1, "version", 3);
    cache.set(2, "hash", 99999);

    auto v1 = cache.get(1, "hash");
    ASSERT_TRUE(v1.has_value());
    ASSERT_EQ(v1.value(), 12345);

    auto v2 = cache.get(1, "version");
    ASSERT_TRUE(v2.has_value());
    ASSERT_EQ(v2.value(), 3);

    auto v3 = cache.get(2, "hash");
    ASSERT_TRUE(v3.has_value());
    ASSERT_EQ(v3.value(), 99999);

    ASSERT_TRUE(!cache.get(3, "hash").has_value());
    ASSERT_TRUE(!cache.get(1, "missing").has_value());
    return true;
}

TEST(EvalCache_Invalidate) {
    EvalCache cache;
    cache.set(1, "a", 10);
    cache.set(1, "b", 20);
    cache.set(2, "a", 30);

    cache.invalidate(1);
    ASSERT_TRUE(!cache.get(1, "a").has_value());
    ASSERT_TRUE(!cache.get(1, "b").has_value());
    ASSERT_TRUE(cache.get(2, "a").has_value());
    return true;
}

TEST(EvalCache_InvalidateDownstream) {
    // A -> B -> C
    std::vector<EvalNode> nodes = {
        {0, "A", {}},
        {1, "B", {0}},
        {2, "C", {1}},
    };

    EvalCache cache;
    cache.set(0, "v", 100);
    cache.set(1, "v", 200);
    cache.set(2, "v", 300);

    // Invalidate from A: should clear A, B, C
    cache.invalidate_downstream(0, nodes);
    ASSERT_TRUE(!cache.get(0, "v").has_value());
    ASSERT_TRUE(!cache.get(1, "v").has_value());
    ASSERT_TRUE(!cache.get(2, "v").has_value());
    return true;
}

TEST(EvalCache_InvalidateDownstream_Partial) {
    //   A
    //  / \
    // B   C
    std::vector<EvalNode> nodes = {
        {0, "A", {}},
        {1, "B", {0}},
        {2, "C", {0}},
        {3, "D", {}},
    };

    EvalCache cache;
    cache.set(0, "v", 1);
    cache.set(1, "v", 2);
    cache.set(2, "v", 3);
    cache.set(3, "v", 4);

    cache.invalidate_downstream(0, nodes);
    ASSERT_TRUE(!cache.get(0, "v").has_value());
    ASSERT_TRUE(!cache.get(1, "v").has_value());
    ASSERT_TRUE(!cache.get(2, "v").has_value());
    // D is independent, should remain
    ASSERT_TRUE(cache.get(3, "v").has_value());
    ASSERT_EQ(cache.get(3, "v").value(), 4);
    return true;
}

TEST(EvalCache_Clear) {
    EvalCache cache;
    cache.set(0, "a", 1);
    cache.set(1, "b", 2);
    cache.clear();
    ASSERT_TRUE(!cache.get(0, "a").has_value());
    ASSERT_TRUE(!cache.get(1, "b").has_value());
    return true;
}
