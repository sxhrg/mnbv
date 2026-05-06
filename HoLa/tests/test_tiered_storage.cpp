// tests/test_tiered_storage.cpp - 冷热数据分层测试
#include "test_framework.h"
#include "hola/core/file_io.h"
#include "hola/core/tiered_storage.h"
#include "hola/core/stable_id.h"

#include <filesystem>
#include <string>
#include <thread>
#include <vector>

using namespace hola;
namespace fs = std::filesystem;

static std::string make_tiered_temp_path(const std::string& name) {
    auto dir = fs::temp_directory_path() /
        ("hola_tiered_" + name + "_" + StableId::generate().to_string());
    fs::create_directories(dir);
    return (dir / "tiered_storage.json").string();
}

static void cleanup_tiered_temp_path(const std::string& file) {
    std::error_code ec;
    fs::remove_all(fs::path(file).parent_path(), ec);
}

// ============================================================
// 基本 put/get
// ============================================================

TEST(tiered_put_get_basic) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024;
    policy.warm_max_bytes = 1024;
    TieredStorage ts(policy);

    StableId id = StableId::generate();
    std::vector<u8> data = {1, 2, 3, 4, 5};

    auto st = ts.put(id, data);
    ASSERT_TRUE(st.ok());
    ASSERT_TRUE(ts.contains(id));
    ASSERT_EQ(ts.size(), size_t(1));

    auto res = ts.get(id);
    ASSERT_TRUE(res.ok());
    ASSERT_EQ(res.value(), data);

    return true;
}

TEST(tiered_get_not_found) {
    TierPolicy policy;
    TieredStorage ts(policy);

    StableId id = StableId::generate();
    auto res = ts.get(id);
    ASSERT_TRUE(!res.ok());
    ASSERT_EQ(res.error().code(), StatusCode::NotFound);

    return true;
}

// ============================================================
// 数据自动放入热层
// ============================================================

TEST(tiered_put_enters_hot) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    StableId id = StableId::generate();
    std::vector<u8> data(100, 0xAA);
    ts.put(id, data);

    ASSERT_EQ(ts.get_tier(id), DataTier::Hot);

    return true;
}

// ============================================================
// get 时自动提升到热层
// ============================================================

TEST(tiered_get_promotes_to_hot) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    policy.warm_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    StableId id = StableId::generate();
    std::vector<u8> data(64, 0xBB);
    ts.put(id, data);

    // 手动降级到 Warm
    auto ds = ts.demote(id);
    ASSERT_TRUE(ds.ok());
    ASSERT_EQ(ts.get_tier(id), DataTier::Warm);

    // get 应自动提升回 Hot
    auto res = ts.get(id);
    ASSERT_TRUE(res.ok());
    ASSERT_EQ(ts.get_tier(id), DataTier::Hot);

    return true;
}

TEST(tiered_get_promotes_cold_to_hot) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    policy.warm_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    StableId id = StableId::generate();
    std::vector<u8> data(64, 0xCC);
    ts.put(id, data);

    // 降两次: Hot -> Warm -> Cold
    ts.demote(id);
    ts.demote(id);
    ASSERT_EQ(ts.get_tier(id), DataTier::Cold);

    // get 直接提升到 Hot
    auto res = ts.get(id);
    ASSERT_TRUE(res.ok());
    ASSERT_EQ(ts.get_tier(id), DataTier::Hot);

    return true;
}

// ============================================================
// 手动 promote / demote
// ============================================================

TEST(tiered_manual_promote) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    policy.warm_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    StableId id = StableId::generate();
    std::vector<u8> data(32, 0xDD);
    ts.put(id, data);

    // Hot -> Warm -> Cold
    ts.demote(id);
    ts.demote(id);
    ASSERT_EQ(ts.get_tier(id), DataTier::Cold);

    // Cold -> Warm
    auto s1 = ts.promote(id);
    ASSERT_TRUE(s1.ok());
    ASSERT_EQ(ts.get_tier(id), DataTier::Warm);

    // Warm -> Hot
    auto s2 = ts.promote(id);
    ASSERT_TRUE(s2.ok());
    ASSERT_EQ(ts.get_tier(id), DataTier::Hot);

    // Hot -> Hot (no-op)
    auto s3 = ts.promote(id);
    ASSERT_TRUE(s3.ok());
    ASSERT_EQ(ts.get_tier(id), DataTier::Hot);

    return true;
}

TEST(tiered_manual_demote) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    policy.warm_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    StableId id = StableId::generate();
    std::vector<u8> data(32, 0xEE);
    ts.put(id, data);

    ASSERT_EQ(ts.get_tier(id), DataTier::Hot);

    ts.demote(id);
    ASSERT_EQ(ts.get_tier(id), DataTier::Warm);

    ts.demote(id);
    ASSERT_EQ(ts.get_tier(id), DataTier::Cold);

    // Cold -> Cold (no-op)
    ts.demote(id);
    ASSERT_EQ(ts.get_tier(id), DataTier::Cold);

    return true;
}

TEST(tiered_promote_not_found) {
    TierPolicy policy;
    TieredStorage ts(policy);

    auto s = ts.promote(StableId::generate());
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::NotFound);

    return true;
}

TEST(tiered_demote_not_found) {
    TierPolicy policy;
    TieredStorage ts(policy);

    auto s = ts.demote(StableId::generate());
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::NotFound);

    return true;
}

// ============================================================
// 容量限制触发降级
// ============================================================

TEST(tiered_hot_capacity_overflow_demotes) {
    TierPolicy policy;
    policy.hot_max_bytes = 100;
    policy.warm_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    // 放入 60 字节
    StableId id1 = StableId::generate();
    std::vector<u8> d1(60, 0x01);
    ts.put(id1, d1);
    ASSERT_EQ(ts.get_tier(id1), DataTier::Hot);

    // 再放入 60 字节，热层超 100 限制，id1 应被降级
    StableId id2 = StableId::generate();
    std::vector<u8> d2(60, 0x02);
    ts.put(id2, d2);

    // id1 较早，应被降到 Warm
    ASSERT_EQ(ts.get_tier(id1), DataTier::Warm);
    // id2 留在 Hot
    ASSERT_EQ(ts.get_tier(id2), DataTier::Hot);

    return true;
}

TEST(tiered_warm_capacity_overflow_demotes) {
    TierPolicy policy;
    policy.hot_max_bytes = 50;
    policy.warm_max_bytes = 100;
    TieredStorage ts(policy);

    // 放入 3 个 40 字节条目，热层限 50，温层限 100
    StableId id1 = StableId::generate();
    StableId id2 = StableId::generate();
    StableId id3 = StableId::generate();

    ts.put(id1, std::vector<u8>(40, 0x01));
    // id1 在 Hot (40 <= 50)

    ts.put(id2, std::vector<u8>(40, 0x02));
    // 热层 80 > 50, id1 降 Warm, id2 留 Hot

    ts.put(id3, std::vector<u8>(40, 0x03));
    // 热层: id2(40)+id3(40)=80 > 50, id2 降 Warm
    // 温层: id1(40)+id2(40)=80 <= 100, OK

    // 验证: id3 在 Hot, id1/id2 在 Warm 或 Cold
    ASSERT_EQ(ts.get_tier(id3), DataTier::Hot);
    // id1 和 id2 至少在 Warm
    ASSERT_TRUE(ts.get_tier(id1) != DataTier::Hot);
    ASSERT_TRUE(ts.get_tier(id2) != DataTier::Hot);

    return true;
}

// ============================================================
// evict 淘汰逻辑
// ============================================================

TEST(tiered_evict_removes_cold) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    policy.warm_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    StableId id1 = StableId::generate();
    StableId id2 = StableId::generate();

    ts.put(id1, std::vector<u8>(100, 0x01));
    ts.put(id2, std::vector<u8>(200, 0x02));

    // 降到冷层
    ts.demote(id1); ts.demote(id1); // Cold
    ts.demote(id2); ts.demote(id2); // Cold

    ASSERT_EQ(ts.size(), size_t(2));

    i64 freed = ts.evict();
    ASSERT_EQ(freed, i64(300));
    ASSERT_EQ(ts.size(), size_t(0));

    return true;
}

TEST(tiered_evict_keeps_hot_warm) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    policy.warm_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    StableId hot_id = StableId::generate();
    StableId warm_id = StableId::generate();
    StableId cold_id = StableId::generate();

    ts.put(hot_id, std::vector<u8>(50, 0x01));
    ts.put(warm_id, std::vector<u8>(50, 0x02));
    ts.put(cold_id, std::vector<u8>(50, 0x03));

    ts.demote(warm_id); // Warm
    ts.demote(cold_id); ts.demote(cold_id); // Cold

    i64 freed = ts.evict();
    ASSERT_EQ(freed, i64(50));
    ASSERT_TRUE(ts.contains(hot_id));
    ASSERT_TRUE(ts.contains(warm_id));
    ASSERT_TRUE(!ts.contains(cold_id));

    return true;
}

TEST(tiered_evict_empty) {
    TierPolicy policy;
    TieredStorage ts(policy);

    i64 freed = ts.evict();
    ASSERT_EQ(freed, i64(0));

    return true;
}

// ============================================================
// stats 统计
// ============================================================

TEST(tiered_stats_correct) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    policy.warm_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    StableId id1 = StableId::generate();
    StableId id2 = StableId::generate();
    StableId id3 = StableId::generate();

    ts.put(id1, std::vector<u8>(100, 0x01));
    ts.put(id2, std::vector<u8>(200, 0x02));
    ts.put(id3, std::vector<u8>(300, 0x03));

    ts.demote(id2); // Warm
    ts.demote(id3); ts.demote(id3); // Cold

    auto s = ts.stats();
    ASSERT_EQ(s.hot_count, i64(1));
    ASSERT_EQ(s.hot_bytes, i64(100));
    ASSERT_EQ(s.warm_count, i64(1));
    ASSERT_EQ(s.warm_bytes, i64(200));
    ASSERT_EQ(s.cold_count, i64(1));
    ASSERT_EQ(s.cold_bytes, i64(300));
    ASSERT_EQ(s.total_count, i64(3));
    ASSERT_EQ(s.total_bytes, i64(600));

    return true;
}

TEST(tiered_stats_empty) {
    TierPolicy policy;
    TieredStorage ts(policy);

    auto s = ts.stats();
    ASSERT_EQ(s.total_count, i64(0));
    ASSERT_EQ(s.total_bytes, i64(0));

    return true;
}

// ============================================================
// snapshot / persistence
// ============================================================

TEST(tiered_json_roundtrip_preserves_entries_and_tiers) {
    TierPolicy policy;
    policy.hot_max_bytes = 256;
    policy.warm_max_bytes = 512;
    policy.hot_to_warm_idle_ms = 10;
    policy.warm_to_cold_idle_ms = 20;
    TieredStorage original(policy);

    const StableId hot_id = StableId::generate();
    const StableId warm_id = StableId::generate();
    const StableId cold_id = StableId::generate();

    std::vector<u8> hot_data = {1, 2, 3, 4};
    std::vector<u8> warm_data = {5, 6, 7};
    std::vector<u8> cold_data = {8, 9};

    ASSERT_TRUE(original.put(hot_id, hot_data).ok());
    ASSERT_TRUE(original.put(warm_id, warm_data).ok());
    ASSERT_TRUE(original.put(cold_id, cold_data).ok());

    ASSERT_TRUE(original.demote(warm_id).ok());
    ASSERT_TRUE(original.demote(cold_id).ok());
    ASSERT_TRUE(original.demote(cold_id).ok());

    const auto file = make_tiered_temp_path("roundtrip");
    ASSERT_TRUE(original.save_to_json(file).ok());

    auto saved = io::read_text_file(file);
    ASSERT_TRUE(saved.ok());
    ASSERT_TRUE(saved.value().find("\"schema_version\":1") != std::string::npos);
    ASSERT_TRUE(saved.value().find("\"access_order\"") != std::string::npos);

    TieredStorage restored(TierPolicy{});
    ASSERT_TRUE(restored.load_from_json(file).ok());

    ASSERT_EQ(restored.size(), size_t(3));
    ASSERT_EQ(restored.get_tier(hot_id), DataTier::Hot);
    ASSERT_EQ(restored.get_tier(warm_id), DataTier::Warm);
    ASSERT_EQ(restored.get_tier(cold_id), DataTier::Cold);

    auto hot = restored.get(hot_id);
    auto warm = restored.get(warm_id);
    auto cold = restored.get(cold_id);
    ASSERT_TRUE(hot.ok());
    ASSERT_TRUE(warm.ok());
    ASSERT_TRUE(cold.ok());
    ASSERT_EQ(hot.value(), hot_data);
    ASSERT_EQ(warm.value(), warm_data);
    ASSERT_EQ(cold.value(), cold_data);

    fs::remove_all(fs::path(file).parent_path());
    return true;
}

TEST(tiered_load_rejects_future_schema_and_preserves_state) {
    TierPolicy policy;
    TieredStorage storage(policy);

    const StableId id = StableId::generate();
    const std::vector<u8> data = {0xAA, 0xBB, 0xCC};
    ASSERT_TRUE(storage.put(id, data).ok());

    const auto file = make_tiered_temp_path("future_schema");
    const std::string bad_json = R"({
        "schema_version":99,
        "policy":{
            "hot_max_bytes":256,
            "warm_max_bytes":512,
            "hot_to_warm_idle_ms":10,
            "warm_to_cold_idle_ms":20
        },
        "entries":[]
    })";
    ASSERT_TRUE(io::write_text_file(file, bad_json).ok());

    auto load = storage.load_from_json(file);
    ASSERT_TRUE(!load.ok());
    ASSERT_EQ(load.error().code(), StatusCode::Unsupported);

    ASSERT_EQ(storage.size(), size_t(1));
    auto roundtrip = storage.get(id);
    ASSERT_TRUE(roundtrip.ok());
    ASSERT_EQ(roundtrip.value(), data);

    fs::remove_all(fs::path(file).parent_path());
    return true;
}

TEST(tiered_load_rejects_invalid_hex_payload) {
    TierPolicy policy;
    TieredStorage storage(policy);

    const auto file = make_tiered_temp_path("invalid_hex");
    const std::string bad_json = R"({
        "schema_version":1,
        "policy":{
            "hot_max_bytes":256,
            "warm_max_bytes":512,
            "hot_to_warm_idle_ms":10,
            "warm_to_cold_idle_ms":20
        },
        "entries":[
            {
                "id":"11111111-1111-1111-1111-111111111111",
                "tier":0,
                "last_access_ms":1,
                "created_ms":1,
                "access_order":1,
                "data_hex":"0g"
            }
        ]
    })";
    ASSERT_TRUE(io::write_text_file(file, bad_json).ok());

    auto load = storage.load_from_json(file);
    ASSERT_TRUE(!load.ok());
    ASSERT_EQ(load.error().code(), StatusCode::ParseError);
    ASSERT_EQ(storage.size(), size_t(0));

    fs::remove_all(fs::path(file).parent_path());
    return true;
}

// ============================================================
// remove / contains / clear
// ============================================================

TEST(tiered_remove) {
    TierPolicy policy;
    TieredStorage ts(policy);

    StableId id = StableId::generate();
    ts.put(id, std::vector<u8>(10, 0xFF));
    ASSERT_TRUE(ts.contains(id));

    auto st = ts.remove(id);
    ASSERT_TRUE(st.ok());
    ASSERT_TRUE(!ts.contains(id));
    ASSERT_EQ(ts.size(), size_t(0));

    return true;
}

TEST(tiered_remove_not_found) {
    TierPolicy policy;
    TieredStorage ts(policy);

    auto st = ts.remove(StableId::generate());
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::NotFound);

    return true;
}

TEST(tiered_contains_false) {
    TierPolicy policy;
    TieredStorage ts(policy);

    ASSERT_TRUE(!ts.contains(StableId::generate()));

    return true;
}

TEST(tiered_clear) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    for (int i = 0; i < 10; ++i) {
        ts.put(StableId::generate(), std::vector<u8>(16, static_cast<u8>(i)));
    }
    ASSERT_EQ(ts.size(), size_t(10));

    ts.clear();
    ASSERT_EQ(ts.size(), size_t(0));

    auto s = ts.stats();
    ASSERT_EQ(s.total_count, i64(0));
    ASSERT_EQ(s.total_bytes, i64(0));

    return true;
}

// ============================================================
// put 覆盖已有条目
// ============================================================

TEST(tiered_put_overwrite) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    StableId id = StableId::generate();
    ts.put(id, std::vector<u8>(50, 0xAA));
    ts.put(id, std::vector<u8>(30, 0xBB));

    ASSERT_EQ(ts.size(), size_t(1));

    auto res = ts.get(id);
    ASSERT_TRUE(res.ok());
    ASSERT_EQ(res.value().size(), size_t(30));
    ASSERT_EQ(res.value()[0], u8(0xBB));

    auto s = ts.stats();
    ASSERT_EQ(s.total_bytes, i64(30));

    return true;
}

// ============================================================
// 线程安全并发读写
// ============================================================

TEST(tiered_concurrent_put_get) {
    TierPolicy policy;
    policy.hot_max_bytes = 1024 * 1024;
    policy.warm_max_bytes = 1024 * 1024;
    TieredStorage ts(policy);

    constexpr int N = 50;
    std::vector<StableId> ids(N);
    for (int i = 0; i < N; ++i) {
        ids[i] = StableId::generate();
    }

    // 并发写入
    std::vector<std::thread> writers;
    for (int i = 0; i < N; ++i) {
        writers.emplace_back([&ts, &ids, i]() {
            std::vector<u8> data(16, static_cast<u8>(i));
            ts.put(ids[i], data);
        });
    }
    for (auto& t : writers) t.join();

    ASSERT_EQ(ts.size(), size_t(N));

    // 并发读取
    std::vector<std::thread> readers;
    std::atomic<int> success_count{0};
    for (int i = 0; i < N; ++i) {
        readers.emplace_back([&ts, &ids, i, &success_count]() {
            auto res = ts.get(ids[i]);
            if (res.ok()) ++success_count;
        });
    }
    for (auto& t : readers) t.join();

    ASSERT_EQ(success_count.load(), N);

    return true;
}

TEST(tiered_concurrent_mixed_ops) {
    TierPolicy policy;
    policy.hot_max_bytes = 4096;
    policy.warm_max_bytes = 4096;
    TieredStorage ts(policy);

    constexpr int N = 40;
    std::vector<StableId> ids(N);
    for (int i = 0; i < N; ++i) {
        ids[i] = StableId::generate();
        ts.put(ids[i], std::vector<u8>(8, static_cast<u8>(i)));
    }

    // 混合操作：读、写、promote、demote、evict 并发
    std::vector<std::thread> threads;

    // 读线程
    for (int i = 0; i < 10; ++i) {
        threads.emplace_back([&ts, &ids, i]() {
            ts.get(ids[i % N]);
        });
    }
    // promote 线程
    for (int i = 10; i < 20; ++i) {
        threads.emplace_back([&ts, &ids, i]() {
            ts.promote(ids[i % N]);
        });
    }
    // demote 线程
    for (int i = 20; i < 30; ++i) {
        threads.emplace_back([&ts, &ids, i]() {
            ts.demote(ids[i % N]);
        });
    }
    // evict 线程
    threads.emplace_back([&ts]() {
        ts.evict();
    });
    // stats 线程
    threads.emplace_back([&ts]() {
        auto s = ts.stats();
        (void)s;
    });

    for (auto& t : threads) t.join();

    // 不崩溃即通过
    return true;
}
