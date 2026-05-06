// tests/test_sparse_set.cpp - tests for SparseSet and SlotMap
#include "test_framework.h"
#include "hola/core/sparse_set.h"
#include <string>
#include <algorithm>
#include <numeric>

// ============================================================
// SparseSet tests
// ============================================================

TEST(sparse_set_insert_and_get) {
    hola::SparseSet<int> set;
    set.insert(5, 100);
    set.insert(10, 200);
    set.insert(3, 300);

    ASSERT_EQ(set.size(), 3);
    ASSERT_TRUE(set.contains(5));
    ASSERT_TRUE(set.contains(10));
    ASSERT_TRUE(set.contains(3));

    ASSERT_EQ(*set.get(5), 100);
    ASSERT_EQ(*set.get(10), 200);
    ASSERT_EQ(*set.get(3), 300);
    return true;
}

TEST(sparse_set_contains) {
    hola::SparseSet<int> set;
    ASSERT_TRUE(!set.contains(0));
    ASSERT_TRUE(!set.contains(999));

    set.insert(7, 42);
    ASSERT_TRUE(set.contains(7));
    ASSERT_TRUE(!set.contains(6));
    ASSERT_TRUE(!set.contains(8));
    return true;
}

TEST(sparse_set_get_nullptr_on_missing) {
    hola::SparseSet<int> set;
    ASSERT_TRUE(set.get(0) == nullptr);
    ASSERT_TRUE(set.get(100) == nullptr);

    set.insert(5, 10);
    ASSERT_TRUE(set.get(4) == nullptr);
    ASSERT_TRUE(set.get(6) == nullptr);
    ASSERT_TRUE(set.get(5) != nullptr);
    return true;
}

TEST(sparse_set_overwrite_existing) {
    hola::SparseSet<int> set;
    set.insert(3, 100);
    ASSERT_EQ(*set.get(3), 100);

    // 重复插入同一id应覆盖
    set.insert(3, 999);
    ASSERT_EQ(*set.get(3), 999);
    ASSERT_EQ(set.size(), 1); // 不应增长
    return true;
}

TEST(sparse_set_remove_basic) {
    hola::SparseSet<int> set;
    set.insert(1, 10);
    set.insert(2, 20);
    set.insert(3, 30);
    ASSERT_EQ(set.size(), 3);

    set.remove(2);
    ASSERT_EQ(set.size(), 2);
    ASSERT_TRUE(!set.contains(2));
    ASSERT_TRUE(set.get(2) == nullptr);

    // 其他元素仍在
    ASSERT_EQ(*set.get(1), 10);
    ASSERT_EQ(*set.get(3), 30);
    return true;
}

TEST(sparse_set_remove_swap_and_pop) {
    hola::SparseSet<int> set;
    set.insert(0, 100);
    set.insert(1, 200);
    set.insert(2, 300);

    // 删除第一个，最后一个应swap到位置0
    set.remove(0);
    ASSERT_EQ(set.size(), 2);
    ASSERT_TRUE(!set.contains(0));
    ASSERT_EQ(*set.get(1), 200);
    ASSERT_EQ(*set.get(2), 300);

    // 遍历稠密数组应该是连续的
    int sum = 0;
    for (auto& v : set) sum += v;
    ASSERT_EQ(sum, 500);
    return true;
}

TEST(sparse_set_remove_last_element) {
    hola::SparseSet<int> set;
    set.insert(5, 50);
    set.insert(10, 100);

    // 删除最后插入的（稠密数组末尾），不需要swap
    set.remove(10);
    ASSERT_EQ(set.size(), 1);
    ASSERT_EQ(*set.get(5), 50);
    ASSERT_TRUE(!set.contains(10));
    return true;
}

TEST(sparse_set_remove_nonexistent) {
    hola::SparseSet<int> set;
    // 空集合删除不应崩溃
    set.remove(0);
    set.remove(999);
    ASSERT_EQ(set.size(), 0);

    set.insert(1, 10);
    set.remove(2); // 不存在的id
    ASSERT_EQ(set.size(), 1);
    ASSERT_EQ(*set.get(1), 10);
    return true;
}

TEST(sparse_set_iterate_dense) {
    hola::SparseSet<int> set;
    set.insert(100, 1);
    set.insert(200, 2);
    set.insert(300, 3);
    set.insert(400, 4);

    // 遍历稠密数组，顺序应为插入顺序
    int expected = 1;
    for (auto& v : set) {
        ASSERT_EQ(v, expected);
        ++expected;
    }
    ASSERT_EQ(expected, 5);
    return true;
}

TEST(sparse_set_iterate_after_remove) {
    hola::SparseSet<int> set;
    set.insert(0, 10);
    set.insert(1, 20);
    set.insert(2, 30);
    set.insert(3, 40);

    set.remove(1); // swap最后一个(40)到位置1

    // 遍历应得到3个元素，总和 = 10 + 40 + 30 = 80
    int sum = 0;
    int count = 0;
    for (auto& v : set) {
        sum += v;
        ++count;
    }
    ASSERT_EQ(count, 3);
    ASSERT_EQ(sum, 80);
    return true;
}

TEST(sparse_set_clear) {
    hola::SparseSet<int> set;
    set.insert(1, 10);
    set.insert(2, 20);
    set.insert(3, 30);

    set.clear();
    ASSERT_EQ(set.size(), 0);
    ASSERT_TRUE(set.empty());
    ASSERT_TRUE(!set.contains(1));
    ASSERT_TRUE(!set.contains(2));
    ASSERT_TRUE(!set.contains(3));

    // 清空后可以继续使用
    set.insert(5, 50);
    ASSERT_EQ(set.size(), 1);
    ASSERT_EQ(*set.get(5), 50);
    return true;
}

TEST(sparse_set_empty_operations) {
    hola::SparseSet<int> set;
    ASSERT_EQ(set.size(), 0);
    ASSERT_TRUE(set.empty());
    ASSERT_EQ(set.capacity(), 0);
    ASSERT_TRUE(set.begin() == set.end());
    ASSERT_TRUE(set.get(0) == nullptr);
    ASSERT_TRUE(!set.contains(0));
    return true;
}

TEST(sparse_set_large_ids) {
    hola::SparseSet<int> set;
    set.insert(10000, 1);
    set.insert(50000, 2);

    ASSERT_EQ(set.size(), 2);
    ASSERT_EQ(*set.get(10000), 1);
    ASSERT_EQ(*set.get(50000), 2);
    ASSERT_TRUE(set.capacity() > 50000);
    return true;
}

TEST(sparse_set_stress_insert_remove) {
    hola::SparseSet<int> set;

    // 插入1000个元素
    for (int i = 0; i < 1000; ++i) {
        set.insert(static_cast<hola::u32>(i), i * 10);
    }
    ASSERT_EQ(set.size(), 1000);

    // 删除偶数id
    for (int i = 0; i < 1000; i += 2) {
        set.remove(static_cast<hola::u32>(i));
    }
    ASSERT_EQ(set.size(), 500);

    // 验证奇数id仍在
    for (int i = 1; i < 1000; i += 2) {
        ASSERT_TRUE(set.contains(static_cast<hola::u32>(i)));
        ASSERT_EQ(*set.get(static_cast<hola::u32>(i)), i * 10);
    }

    // 验证偶数id已删除
    for (int i = 0; i < 1000; i += 2) {
        ASSERT_TRUE(!set.contains(static_cast<hola::u32>(i)));
    }

    // 遍历稠密数组应恰好500个元素
    int count = 0;
    for (auto& v : set) {
        (void)v;
        ++count;
    }
    ASSERT_EQ(count, 500);
    return true;
}

TEST(sparse_set_reinsert_after_remove) {
    hola::SparseSet<int> set;
    set.insert(5, 100);
    set.remove(5);
    ASSERT_TRUE(!set.contains(5));

    set.insert(5, 200);
    ASSERT_TRUE(set.contains(5));
    ASSERT_EQ(*set.get(5), 200);
    ASSERT_EQ(set.size(), 1);
    return true;
}

TEST(sparse_set_with_strings) {
    hola::SparseSet<std::string> set;
    set.insert(0, "hello");
    set.insert(1, "world");
    set.insert(2, "foo");

    ASSERT_EQ(*set.get(0), std::string("hello"));
    ASSERT_EQ(*set.get(1), std::string("world"));

    set.remove(0);
    ASSERT_EQ(set.size(), 2);
    ASSERT_EQ(*set.get(1), std::string("world"));
    ASSERT_EQ(*set.get(2), std::string("foo"));
    return true;
}

TEST(sparse_set_dense_index_and_id_at) {
    hola::SparseSet<int> set;
    set.insert(10, 100);
    set.insert(20, 200);
    set.insert(30, 300);

    hola::u32 di = set.dense_index(20);
    ASSERT_TRUE(di != hola::SparseSet<int>::null_index_);
    ASSERT_EQ(set.id_at(di), hola::u32(20));

    ASSERT_EQ(set.dense_index(999), hola::SparseSet<int>::null_index_);
    return true;
}

// ============================================================
// SlotMap tests
// ============================================================

TEST(slotmap_insert_and_get) {
    hola::SlotMap<int> map;
    auto k1 = map.insert(42);
    auto k2 = map.insert(99);

    ASSERT_TRUE(k1.is_valid());
    ASSERT_TRUE(k2.is_valid());
    ASSERT_EQ(map.size(), 2);

    ASSERT_EQ(*map.get(k1), 42);
    ASSERT_EQ(*map.get(k2), 99);
    return true;
}

TEST(slotmap_remove) {
    hola::SlotMap<int> map;
    auto k1 = map.insert(10);
    auto k2 = map.insert(20);
    auto k3 = map.insert(30);

    ASSERT_TRUE(map.remove(k2));
    ASSERT_EQ(map.size(), 2);
    ASSERT_TRUE(!map.is_valid(k2));
    ASSERT_TRUE(map.get(k2) == nullptr);

    ASSERT_EQ(*map.get(k1), 10);
    ASSERT_EQ(*map.get(k3), 30);
    return true;
}

TEST(slotmap_remove_returns_false_on_invalid) {
    hola::SlotMap<int> map;
    hola::SlotKey invalid_key{0, 0};
    ASSERT_TRUE(!map.remove(invalid_key));

    auto k = map.insert(10);
    map.remove(k);
    // 二次删除应返回false
    ASSERT_TRUE(!map.remove(k));
    return true;
}

TEST(slotmap_generation_prevents_stale_access) {
    hola::SlotMap<int> map;
    auto k1 = map.insert(100);
    hola::u32 old_idx = k1.index;
    hola::u32 old_gen = k1.generation;

    map.remove(k1);

    // 插入新值，应复用同一槽位
    auto k2 = map.insert(200);
    ASSERT_EQ(k2.index, old_idx);                // 同一槽位
    ASSERT_TRUE(k2.generation != old_gen);        // 不同generation

    // 旧key不能访问新数据
    ASSERT_TRUE(!map.is_valid(k1));
    ASSERT_TRUE(map.get(k1) == nullptr);

    // 新key正常工作
    ASSERT_TRUE(map.is_valid(k2));
    ASSERT_EQ(*map.get(k2), 200);
    return true;
}

TEST(slotmap_slot_reuse) {
    hola::SlotMap<int> map;

    // 插入3个，删除全部
    auto k1 = map.insert(1);
    auto k2 = map.insert(2);
    auto k3 = map.insert(3);
    map.remove(k1);
    map.remove(k2);
    map.remove(k3);
    ASSERT_EQ(map.size(), 0);

    // 重新插入，应复用槽位
    auto k4 = map.insert(10);
    auto k5 = map.insert(20);
    auto k6 = map.insert(30);

    // 槽位应被复用（capacity不增长）
    ASSERT_EQ(map.capacity(), 3);
    ASSERT_EQ(map.size(), 3);

    ASSERT_EQ(*map.get(k4), 10);
    ASSERT_EQ(*map.get(k5), 20);
    ASSERT_EQ(*map.get(k6), 30);

    // 旧key全部失效
    ASSERT_TRUE(!map.is_valid(k1));
    ASSERT_TRUE(!map.is_valid(k2));
    ASSERT_TRUE(!map.is_valid(k3));
    return true;
}

TEST(slotmap_iterate_all_active) {
    hola::SlotMap<int> map;
    map.insert(10);
    map.insert(20);
    map.insert(30);
    map.insert(40);

    int sum = 0;
    int count = 0;
    for (auto& v : map) {
        sum += v;
        ++count;
    }
    ASSERT_EQ(count, 4);
    ASSERT_EQ(sum, 100);
    return true;
}

TEST(slotmap_iterate_after_remove) {
    hola::SlotMap<int> map;
    auto k1 = map.insert(10);
    map.insert(20);
    auto k3 = map.insert(30);
    map.insert(40);

    map.remove(k1);
    map.remove(k3);

    int sum = 0;
    int count = 0;
    for (auto& v : map) {
        sum += v;
        ++count;
    }
    ASSERT_EQ(count, 2);
    ASSERT_EQ(sum, 60); // 20 + 40
    return true;
}

TEST(slotmap_value_at_and_key_at) {
    hola::SlotMap<int> map;
    auto k1 = map.insert(100);
    auto k2 = map.insert(200);
    auto k3 = map.insert(300);

    // value_at遍历活跃元素
    ASSERT_EQ(map.active_count(), 3);

    // key_at返回的key应该有效
    for (hola::i32 i = 0; i < map.active_count(); ++i) {
        auto key = map.key_at(i);
        ASSERT_TRUE(map.is_valid(key));
        ASSERT_EQ(*map.get(key), map.value_at(i));
    }

    (void)k1; (void)k2; (void)k3;
    return true;
}

TEST(slotmap_clear) {
    hola::SlotMap<int> map;
    auto k1 = map.insert(1);
    auto k2 = map.insert(2);

    map.clear();
    ASSERT_EQ(map.size(), 0);
    ASSERT_EQ(map.capacity(), 0);
    ASSERT_TRUE(map.empty());
    ASSERT_TRUE(!map.is_valid(k1));
    ASSERT_TRUE(!map.is_valid(k2));

    // 清空后可继续使用
    auto k3 = map.insert(99);
    ASSERT_EQ(map.size(), 1);
    ASSERT_EQ(*map.get(k3), 99);
    return true;
}

TEST(slotmap_is_valid_edge_cases) {
    hola::SlotMap<int> map;

    // 无效key
    hola::SlotKey bad1{0, 0};
    hola::SlotKey bad2{999, 1};
    ASSERT_TRUE(!map.is_valid(bad1));
    ASSERT_TRUE(!map.is_valid(bad2));

    auto k = map.insert(10);
    // 伪造的key（正确index，错误generation）
    hola::SlotKey fake{k.index, k.generation + 1};
    ASSERT_TRUE(!map.is_valid(fake));
    ASSERT_TRUE(map.get(fake) == nullptr);
    return true;
}

TEST(slotmap_with_strings) {
    hola::SlotMap<std::string> map;
    auto k1 = map.insert("alpha");
    auto k2 = map.insert("beta");
    auto k3 = map.insert("gamma");

    ASSERT_EQ(*map.get(k1), std::string("alpha"));
    ASSERT_EQ(*map.get(k2), std::string("beta"));

    map.remove(k2);
    ASSERT_EQ(map.size(), 2);
    ASSERT_EQ(*map.get(k1), std::string("alpha"));
    ASSERT_EQ(*map.get(k3), std::string("gamma"));
    return true;
}

TEST(slotmap_stress) {
    hola::SlotMap<int> map;
    std::vector<hola::SlotKey> keys;

    // 插入500个
    for (int i = 0; i < 500; ++i) {
        keys.push_back(map.insert(i));
    }
    ASSERT_EQ(map.size(), 500);

    // 删除前250个
    for (int i = 0; i < 250; ++i) {
        ASSERT_TRUE(map.remove(keys[static_cast<size_t>(i)]));
    }
    ASSERT_EQ(map.size(), 250);

    // 再插入250个（应复用槽位）
    for (int i = 0; i < 250; ++i) {
        keys.push_back(map.insert(1000 + i));
    }
    ASSERT_EQ(map.size(), 500);
    ASSERT_EQ(map.capacity(), 500); // 槽位全部复用

    // 旧key失效
    for (int i = 0; i < 250; ++i) {
        ASSERT_TRUE(!map.is_valid(keys[static_cast<size_t>(i)]));
    }

    // 后250个原始key仍有效
    for (int i = 250; i < 500; ++i) {
        ASSERT_TRUE(map.is_valid(keys[static_cast<size_t>(i)]));
        ASSERT_EQ(*map.get(keys[static_cast<size_t>(i)]), i);
    }

    // 遍历应恰好500个
    int count = 0;
    for (auto& v : map) {
        (void)v;
        ++count;
    }
    ASSERT_EQ(count, 500);
    return true;
}

TEST(slotmap_multiple_generation_increments) {
    hola::SlotMap<int> map;

    // 反复在同一槽位插入删除，generation应持续递增
    auto k1 = map.insert(1);
    hola::u32 idx = k1.index;
    ASSERT_EQ(k1.generation, hola::u32(1));

    map.remove(k1);
    auto k2 = map.insert(2);
    ASSERT_EQ(k2.index, idx);
    ASSERT_EQ(k2.generation, hola::u32(2));

    map.remove(k2);
    auto k3 = map.insert(3);
    ASSERT_EQ(k3.index, idx);
    ASSERT_EQ(k3.generation, hola::u32(3));

    // 只有最新key有效
    ASSERT_TRUE(!map.is_valid(k1));
    ASSERT_TRUE(!map.is_valid(k2));
    ASSERT_TRUE(map.is_valid(k3));
    ASSERT_EQ(*map.get(k3), 3);
    return true;
}
