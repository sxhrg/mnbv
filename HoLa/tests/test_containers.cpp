// tests/test_containers.cpp - tests for Arena, SmallVector, Handle/HandlePool
#include "test_framework.h"
#include "hola/core/arena.h"
#include "hola/core/small_vector.h"
#include "hola/core/handle.h"
#include <cstdint>
#include <string>

// ============================================================
// Arena tests
// ============================================================

TEST(arena_basic_allocate) {
    hola::Arena arena(1024);
    void* p1 = arena.allocate(64);
    ASSERT_TRUE(p1 != nullptr);
    void* p2 = arena.allocate(128);
    ASSERT_TRUE(p2 != nullptr);
    ASSERT_TRUE(p1 != p2);
    ASSERT_TRUE(arena.used() >= 192);
    return true;
}

TEST(arena_reset_and_reuse) {
    hola::Arena arena(1024);
    void* p1 = arena.allocate(256);
    ASSERT_TRUE(p1 != nullptr);
    size_t used_before = arena.used();
    ASSERT_TRUE(used_before >= 256);

    arena.reset();
    ASSERT_EQ(arena.used(), size_t(0));

    // After reset, allocations reuse existing blocks
    void* p2 = arena.allocate(256);
    ASSERT_TRUE(p2 != nullptr);
    ASSERT_EQ(arena.block_count(), size_t(1));
    return true;
}

TEST(arena_alignment) {
    hola::Arena arena(4096);
    // Allocate 1 byte to misalign
    arena.allocate(1);

    // Allocate with double alignment
    void* p = arena.allocate(sizeof(double), alignof(double));
    ASSERT_TRUE(p != nullptr);
    auto addr = reinterpret_cast<uintptr_t>(p);
    ASSERT_EQ(addr % alignof(double), uintptr_t(0));

    // Allocate with 64-byte alignment
    void* p2 = arena.allocate(64, 64);
    ASSERT_TRUE(p2 != nullptr);
    auto addr2 = reinterpret_cast<uintptr_t>(p2);
    ASSERT_EQ(addr2 % 64, uintptr_t(0));
    return true;
}

TEST(arena_multi_block_growth) {
    hola::Arena arena(128);
    ASSERT_EQ(arena.block_count(), size_t(1));

    // Allocate more than one block can hold
    arena.allocate(64);
    arena.allocate(64);
    arena.allocate(64); // should trigger new block
    ASSERT_TRUE(arena.block_count() >= 2);
    ASSERT_TRUE(arena.used() >= 192);
    return true;
}

TEST(arena_create_object) {
    struct Point {
        float x, y, z;
        Point(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    };

    hola::Arena arena(4096);
    Point* p = arena.create<Point>(1.0f, 2.0f, 3.0f);
    ASSERT_TRUE(p != nullptr);
    ASSERT_NEAR(p->x, 1.0f, 0.001f);
    ASSERT_NEAR(p->y, 2.0f, 0.001f);
    ASSERT_NEAR(p->z, 3.0f, 0.001f);
    return true;
}

TEST(arena_move) {
    hola::Arena arena1(1024);
    arena1.allocate(128);
    size_t used = arena1.used();
    size_t blocks = arena1.block_count();

    hola::Arena arena2(std::move(arena1));
    ASSERT_EQ(arena2.used(), used);
    ASSERT_EQ(arena2.block_count(), blocks);
    return true;
}

// ============================================================
// SmallVector tests
// ============================================================

TEST(smallvec_inline_path) {
    hola::SmallVector<int, 4> v;
    v.push_back(1);
    v.push_back(2);
    v.push_back(3);
    v.push_back(4);
    ASSERT_EQ(v.size(), 4);
    ASSERT_EQ(v.capacity(), 4);
    ASSERT_EQ(v[0], 1);
    ASSERT_EQ(v[3], 4);
    return true;
}

TEST(smallvec_heap_fallback) {
    hola::SmallVector<int, 4> v;
    for (int i = 0; i < 5; ++i) v.push_back(i * 10);
    ASSERT_EQ(v.size(), 5);
    ASSERT_TRUE(v.capacity() > 4);
    for (int i = 0; i < 5; ++i) {
        ASSERT_EQ(v[i], i * 10);
    }
    return true;
}

TEST(smallvec_move_semantics) {
    hola::SmallVector<int, 4> v1;
    v1.push_back(10);
    v1.push_back(20);

    hola::SmallVector<int, 4> v2(std::move(v1));
    ASSERT_EQ(v2.size(), 2);
    ASSERT_EQ(v2[0], 10);
    ASSERT_EQ(v2[1], 20);

    // Move with heap storage
    hola::SmallVector<int, 2> v3;
    v3.push_back(1);
    v3.push_back(2);
    v3.push_back(3); // triggers heap
    hola::SmallVector<int, 2> v4(std::move(v3));
    ASSERT_EQ(v4.size(), 3);
    ASSERT_EQ(v4[2], 3);
    return true;
}

TEST(smallvec_copy) {
    hola::SmallVector<int, 4> v1;
    v1.push_back(1);
    v1.push_back(2);
    v1.push_back(3);

    hola::SmallVector<int, 4> v2(v1);
    ASSERT_EQ(v2.size(), 3);
    ASSERT_EQ(v2[0], 1);
    ASSERT_EQ(v2[2], 3);

    // Modify original, copy should be independent
    v1.push_back(4);
    ASSERT_EQ(v2.size(), 3);
    return true;
}

TEST(smallvec_initializer_list) {
    hola::SmallVector<int, 4> v = {10, 20, 30};
    ASSERT_EQ(v.size(), 3);
    ASSERT_EQ(v[0], 10);
    ASSERT_EQ(v[1], 20);
    ASSERT_EQ(v[2], 30);
    return true;
}

TEST(smallvec_pop_back) {
    hola::SmallVector<int, 4> v = {1, 2, 3};
    v.pop_back();
    ASSERT_EQ(v.size(), 2);
    ASSERT_EQ(v.back(), 2);
    v.pop_back();
    ASSERT_EQ(v.size(), 1);
    ASSERT_EQ(v.back(), 1);
    return true;
}

TEST(smallvec_clear) {
    hola::SmallVector<int, 4> v = {1, 2, 3, 4};
    ASSERT_EQ(v.size(), 4);
    v.clear();
    ASSERT_EQ(v.size(), 0);
    ASSERT_TRUE(v.empty());
    // Can still push after clear
    v.push_back(99);
    ASSERT_EQ(v.size(), 1);
    ASSERT_EQ(v[0], 99);
    return true;
}

TEST(smallvec_reserve) {
    hola::SmallVector<int, 4> v;
    v.reserve(100);
    ASSERT_TRUE(v.capacity() >= 100);
    ASSERT_EQ(v.size(), 0);
    // Push should still work
    for (int i = 0; i < 50; ++i) v.push_back(i);
    ASSERT_EQ(v.size(), 50);
    return true;
}

TEST(smallvec_emplace_back) {
    struct Pair {
        int a;
        float b;
        Pair(int a_, float b_) : a(a_), b(b_) {}
    };

    hola::SmallVector<Pair, 4> v;
    auto& ref = v.emplace_back(42, 3.14f);
    ASSERT_EQ(ref.a, 42);
    ASSERT_NEAR(ref.b, 3.14f, 0.001f);
    ASSERT_EQ(v.size(), 1);
    return true;
}

// ============================================================
// Handle / HandlePool tests
// ============================================================

struct TestTag {};

TEST(handle_insert_and_get) {
    hola::HandlePool<TestTag, int> pool;
    auto h = pool.insert(42);
    ASSERT_TRUE(h.is_valid());
    ASSERT_TRUE(pool.is_valid(h));

    int* val = pool.get(h);
    ASSERT_TRUE(val != nullptr);
    ASSERT_EQ(*val, 42);
    return true;
}

TEST(handle_remove) {
    hola::HandlePool<TestTag, int> pool;
    auto h = pool.insert(100);
    ASSERT_EQ(pool.size(), size_t(1));

    pool.remove(h);
    ASSERT_EQ(pool.size(), size_t(0));

    // get after remove returns nullptr
    int* val = pool.get(h);
    ASSERT_TRUE(val == nullptr);
    ASSERT_TRUE(!pool.is_valid(h));
    return true;
}

TEST(handle_generation_prevents_stale_access) {
    hola::HandlePool<TestTag, int> pool;
    auto h1 = pool.insert(10);
    pool.remove(h1);

    // Insert a new value into the recycled slot
    auto h2 = pool.insert(20);
    ASSERT_EQ(h2.index, h1.index); // same slot reused
    ASSERT_TRUE(h2.generation != h1.generation); // different generation

    // Stale handle should not access new data
    ASSERT_TRUE(pool.get(h1) == nullptr);
    ASSERT_TRUE(!pool.is_valid(h1));

    // New handle works fine
    int* val = pool.get(h2);
    ASSERT_TRUE(val != nullptr);
    ASSERT_EQ(*val, 20);
    return true;
}

TEST(handle_pool_size_and_clear) {
    hola::HandlePool<TestTag, int> pool;
    auto h1 = pool.insert(1);
    auto h2 = pool.insert(2);
    auto h3 = pool.insert(3);
    ASSERT_EQ(pool.size(), size_t(3));
    ASSERT_EQ(pool.capacity(), size_t(3));

    pool.remove(h2);
    ASSERT_EQ(pool.size(), size_t(2));

    pool.clear();
    ASSERT_EQ(pool.size(), size_t(0));
    ASSERT_EQ(pool.capacity(), size_t(0));

    // Handles are invalid after clear
    ASSERT_TRUE(!pool.is_valid(h1));
    ASSERT_TRUE(!pool.is_valid(h3));
    return true;
}

TEST(handle_multiple_insert_remove_cycles) {
    hola::HandlePool<TestTag, std::string> pool;
    auto h1 = pool.insert("hello");
    auto h2 = pool.insert("world");
    pool.remove(h1);
    auto h3 = pool.insert("foo");

    ASSERT_TRUE(pool.get(h1) == nullptr);
    ASSERT_EQ(*pool.get(h2), std::string("world"));
    ASSERT_EQ(*pool.get(h3), std::string("foo"));
    ASSERT_EQ(pool.size(), size_t(2));
    return true;
}
