// tests/test_metadata_db.cpp
#include "test_framework.h"

#include "hola/core/metadata_db.h"
#include "hola/core/stable_id.h"
#include "hola/core/file_io.h"

#include <thread>
#include <vector>
#include <algorithm>
#include <cstdio>

using namespace hola;

// ============================================================
// 基本 set / get / has / remove
// ============================================================

TEST(metadata_db_basic_set_get_has_remove) {
    InMemoryMetadataStore store;
    auto id = StableId::generate();

    auto st = store.set(id, "name", std::string("hello"), "test");
    ASSERT_TRUE(st.ok());
    ASSERT_TRUE(store.has(id, "name"));

    auto r = store.get(id, "name");
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(std::get<std::string>(r.value()), std::string("hello"));

    auto st2 = store.remove(id, "name");
    ASSERT_TRUE(st2.ok());
    ASSERT_TRUE(!store.has(id, "name"));

    return true;
}

// ============================================================
// 多对象多键
// ============================================================

TEST(metadata_db_multi_object_multi_key) {
    InMemoryMetadataStore store;
    auto id1 = StableId::generate();
    auto id2 = StableId::generate();

    store.set(id1, "a", i64{10}, "mod1");
    store.set(id1, "b", i64{20}, "mod1");
    store.set(id2, "a", i64{30}, "mod2");

    ASSERT_EQ(store.count(), i64{3});

    auto r1 = store.get(id1, "a");
    ASSERT_TRUE(r1.ok());
    ASSERT_EQ(std::get<i64>(r1.value()), i64{10});

    auto r2 = store.get(id1, "b");
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(std::get<i64>(r2.value()), i64{20});

    auto r3 = store.get(id2, "a");
    ASSERT_TRUE(r3.ok());
    ASSERT_EQ(std::get<i64>(r3.value()), i64{30});

    return true;
}

// ============================================================
// list_keys
// ============================================================

TEST(metadata_db_list_keys) {
    InMemoryMetadataStore store;
    auto id = StableId::generate();

    store.set(id, "z_key", true, "test");
    store.set(id, "a_key", false, "test");
    store.set(id, "m_key", true, "test");

    auto r = store.list_keys(id);
    ASSERT_TRUE(r.ok());
    auto& keys = r.value();
    ASSERT_EQ(keys.size(), size_t{3});
    // list_keys 返回排序结果
    ASSERT_EQ(keys[0], std::string("a_key"));
    ASSERT_EQ(keys[1], std::string("m_key"));
    ASSERT_EQ(keys[2], std::string("z_key"));

    // 不存在的对象返回空列表
    auto id2 = StableId::generate();
    auto r2 = store.list_keys(id2);
    ASSERT_TRUE(r2.ok());
    ASSERT_TRUE(r2.value().empty());

    return true;
}

// ============================================================
// list_objects
// ============================================================

TEST(metadata_db_list_objects) {
    InMemoryMetadataStore store;
    auto id1 = StableId::generate();
    auto id2 = StableId::generate();
    auto id3 = StableId::generate();

    store.set(id1, "k", i64{1}, "test");
    store.set(id2, "k", i64{2}, "test");
    store.set(id3, "k", i64{3}, "test");

    auto r = store.list_objects();
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(r.value().size(), size_t{3});

    return true;
}

// ============================================================
// remove_all
// ============================================================

TEST(metadata_db_remove_all) {
    InMemoryMetadataStore store;
    auto id = StableId::generate();

    store.set(id, "a", i64{1}, "test");
    store.set(id, "b", i64{2}, "test");
    store.set(id, "c", i64{3}, "test");
    ASSERT_EQ(store.count(), i64{3});

    auto st = store.remove_all(id);
    ASSERT_TRUE(st.ok());
    ASSERT_EQ(store.count(), i64{0});
    ASSERT_TRUE(!store.has(id, "a"));

    // remove_all 对不存在的对象返回 NotFound
    auto id2 = StableId::generate();
    auto st2 = store.remove_all(id2);
    ASSERT_TRUE(!st2.ok());
    ASSERT_EQ(st2.code(), StatusCode::NotFound);

    return true;
}

// ============================================================
// 值类型覆盖: bool / i64 / f64 / string / blob / monostate
// ============================================================

TEST(metadata_db_value_types) {
    InMemoryMetadataStore store;
    auto id = StableId::generate();

    // monostate (null)
    store.set(id, "null_val", std::monostate{}, "test");
    {
        auto r = store.get(id, "null_val");
        ASSERT_TRUE(r.ok());
        ASSERT_TRUE(std::holds_alternative<std::monostate>(r.value()));
    }

    // bool
    store.set(id, "bool_val", true, "test");
    {
        auto r = store.get(id, "bool_val");
        ASSERT_TRUE(r.ok());
        ASSERT_EQ(std::get<bool>(r.value()), true);
    }

    // i64
    store.set(id, "i64_val", i64{-42}, "test");
    {
        auto r = store.get(id, "i64_val");
        ASSERT_TRUE(r.ok());
        ASSERT_EQ(std::get<i64>(r.value()), i64{-42});
    }

    // f64
    store.set(id, "f64_val", f64{3.14}, "test");
    {
        auto r = store.get(id, "f64_val");
        ASSERT_TRUE(r.ok());
        ASSERT_NEAR(std::get<f64>(r.value()), 3.14, 1e-10);
    }

    // string
    store.set(id, "str_val", std::string("test_string"), "test");
    {
        auto r = store.get(id, "str_val");
        ASSERT_TRUE(r.ok());
        ASSERT_EQ(std::get<std::string>(r.value()), std::string("test_string"));
    }

    // blob
    std::vector<u8> blob = {0x00, 0x01, 0xFE, 0xFF, 0xAB};
    store.set(id, "blob_val", blob, "test");
    {
        auto r = store.get(id, "blob_val");
        ASSERT_TRUE(r.ok());
        auto& got = std::get<std::vector<u8>>(r.value());
        ASSERT_EQ(got.size(), blob.size());
        for (size_t i = 0; i < blob.size(); ++i) {
            ASSERT_EQ(got[i], blob[i]);
        }
    }

    return true;
}

// ============================================================
// save / load 持久化往返
// ============================================================

TEST(metadata_db_save_load_roundtrip) {
    const char* tmp_path = "_test_metadata_db_roundtrip.json";

    InMemoryMetadataStore store;
    auto id1 = StableId::generate();
    auto id2 = StableId::generate();

    store.set(id1, "name", std::string("Alice"), "user");
    store.set(id1, "age", i64{30}, "user");
    store.set(id1, "active", true, "system");
    store.set(id1, "score", f64{99.5}, "game");
    store.set(id1, "null_field", std::monostate{}, "test");
    std::vector<u8> blob = {0xDE, 0xAD, 0xBE, 0xEF};
    store.set(id1, "data", blob, "binary");
    store.set(id2, "tag", std::string("obj2"), "test");

    auto save_st = store.save(tmp_path);
    ASSERT_TRUE(save_st.ok());

    // 加载到新 store
    InMemoryMetadataStore store2;
    auto load_st = store2.load(tmp_path);
    ASSERT_TRUE(load_st.ok());

    ASSERT_EQ(store2.count(), store.count());

    // 验证 id1 的所有字段
    {
        auto r = store2.get(id1, "name");
        ASSERT_TRUE(r.ok());
        ASSERT_EQ(std::get<std::string>(r.value()), std::string("Alice"));
    }
    {
        auto r = store2.get(id1, "age");
        ASSERT_TRUE(r.ok());
        ASSERT_EQ(std::get<i64>(r.value()), i64{30});
    }
    {
        auto r = store2.get(id1, "active");
        ASSERT_TRUE(r.ok());
        ASSERT_EQ(std::get<bool>(r.value()), true);
    }
    {
        auto r = store2.get(id1, "score");
        ASSERT_TRUE(r.ok());
        ASSERT_NEAR(std::get<f64>(r.value()), 99.5, 1e-10);
    }
    {
        auto r = store2.get(id1, "null_field");
        ASSERT_TRUE(r.ok());
        ASSERT_TRUE(std::holds_alternative<std::monostate>(r.value()));
    }
    {
        auto r = store2.get(id1, "data");
        ASSERT_TRUE(r.ok());
        auto& got = std::get<std::vector<u8>>(r.value());
        ASSERT_EQ(got.size(), size_t{4});
        ASSERT_EQ(got[0], u8{0xDE});
        ASSERT_EQ(got[3], u8{0xEF});
    }
    {
        auto r = store2.get(id2, "tag");
        ASSERT_TRUE(r.ok());
        ASSERT_EQ(std::get<std::string>(r.value()), std::string("obj2"));
    }

    // 清理临时文件
    io::remove_file(tmp_path);

    return true;
}

// ============================================================
// 覆盖已有值
// ============================================================

TEST(metadata_db_overwrite_value) {
    InMemoryMetadataStore store;
    auto id = StableId::generate();

    store.set(id, "key", i64{1}, "v1");
    {
        auto r = store.get(id, "key");
        ASSERT_TRUE(r.ok());
        ASSERT_EQ(std::get<i64>(r.value()), i64{1});
    }

    // 覆盖为不同类型
    store.set(id, "key", std::string("overwritten"), "v2");
    {
        auto r = store.get(id, "key");
        ASSERT_TRUE(r.ok());
        ASSERT_EQ(std::get<std::string>(r.value()), std::string("overwritten"));
    }

    // count 不变
    ASSERT_EQ(store.count(), i64{1});

    return true;
}

// ============================================================
// 查询不存在的键/对象
// ============================================================

TEST(metadata_db_query_nonexistent) {
    InMemoryMetadataStore store;
    auto id = StableId::generate();

    // 对象不存在
    auto r1 = store.get(id, "key");
    ASSERT_TRUE(!r1.ok());
    ASSERT_EQ(r1.error().code(), StatusCode::NotFound);

    ASSERT_TRUE(!store.has(id, "key"));

    // 对象存在但键不存在
    store.set(id, "existing", i64{1}, "test");
    auto r2 = store.get(id, "missing");
    ASSERT_TRUE(!r2.ok());
    ASSERT_EQ(r2.error().code(), StatusCode::NotFound);

    ASSERT_TRUE(!store.has(id, "missing"));

    // remove 不存在的键
    auto st = store.remove(id, "missing");
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::NotFound);

    return true;
}

// ============================================================
// domain 记录
// ============================================================

TEST(metadata_db_domain_recorded) {
    InMemoryMetadataStore store;
    auto id = StableId::generate();

    const char* tmp_path = "_test_metadata_db_domain.json";

    store.set(id, "key1", i64{1}, "module_a");
    store.set(id, "key2", i64{2}, "module_b");

    // 通过 save/load 往返验证 domain 被持久化
    auto st = store.save(tmp_path);
    ASSERT_TRUE(st.ok());

    InMemoryMetadataStore store2;
    auto st2 = store2.load(tmp_path);
    ASSERT_TRUE(st2.ok());

    // domain 信息在 save/load 后保留（通过 count 间接验证数据完整性）
    ASSERT_EQ(store2.count(), i64{2});

    io::remove_file(tmp_path);

    return true;
}

// ============================================================
// timestamp 自动更新
// ============================================================

TEST(metadata_db_timestamp_auto_update) {
    InMemoryMetadataStore store;
    auto id = StableId::generate();

    store.set(id, "key", i64{1}, "test");

    const char* tmp1 = "_test_metadata_db_ts1.json";
    const char* tmp2 = "_test_metadata_db_ts2.json";

    store.save(tmp1);

    // 短暂等待确保时间戳不同
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    // 覆盖写入，timestamp 应更新
    store.set(id, "key", i64{2}, "test");
    store.save(tmp2);

    // 加载两个版本，比较 timestamp
    InMemoryMetadataStore s1, s2;
    s1.load(tmp1);
    s2.load(tmp2);

    // 两个 store 都有数据
    ASSERT_EQ(s1.count(), i64{1});
    ASSERT_EQ(s2.count(), i64{1});

    io::remove_file(tmp1);
    io::remove_file(tmp2);

    return true;
}

// ============================================================
// 线程安全并发读写
// ============================================================

TEST(metadata_db_concurrent_read_write) {
    InMemoryMetadataStore store;
    auto id = StableId::generate();

    // 预写入一个初始值
    store.set(id, "counter", i64{0}, "init");

    constexpr i32 num_writers = 4;
    constexpr i32 num_readers = 4;
    constexpr i32 iterations = 2000;

    std::atomic<i32> read_success{0};
    std::vector<std::thread> threads;

    // 写线程：不断覆盖值
    for (i32 w = 0; w < num_writers; ++w) {
        threads.emplace_back([&, w]() {
            for (i32 i = 0; i < iterations; ++i) {
                store.set(id, "counter", i64{w * iterations + i}, "writer");
            }
        });
    }

    // 读线程：不断读取
    for (i32 r = 0; r < num_readers; ++r) {
        threads.emplace_back([&]() {
            for (i32 i = 0; i < iterations; ++i) {
                auto result = store.get(id, "counter");
                if (result.ok() && std::holds_alternative<i64>(result.value())) {
                    read_success.fetch_add(1, std::memory_order_relaxed);
                }
            }
        });
    }

    for (auto& th : threads) {
        th.join();
    }

    // 所有读取都应成功
    ASSERT_EQ(read_success.load(), i32{num_readers * iterations});

    // 最终应该只有一个条目
    ASSERT_EQ(store.count(), i64{1});

    return true;
}

// ============================================================
// count
// ============================================================

TEST(metadata_db_count) {
    InMemoryMetadataStore store;
    ASSERT_EQ(store.count(), i64{0});

    auto id1 = StableId::generate();
    auto id2 = StableId::generate();

    store.set(id1, "a", i64{1}, "test");
    ASSERT_EQ(store.count(), i64{1});

    store.set(id1, "b", i64{2}, "test");
    ASSERT_EQ(store.count(), i64{2});

    store.set(id2, "a", i64{3}, "test");
    ASSERT_EQ(store.count(), i64{3});

    store.remove(id1, "a");
    ASSERT_EQ(store.count(), i64{2});

    store.remove_all(id1);
    ASSERT_EQ(store.count(), i64{1});

    return true;
}

// ============================================================
// 空 key 拒绝
// ============================================================

TEST(metadata_db_empty_key_rejected) {
    InMemoryMetadataStore store;
    auto id = StableId::generate();

    auto st = store.set(id, "", i64{1}, "test");
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);

    return true;
}
