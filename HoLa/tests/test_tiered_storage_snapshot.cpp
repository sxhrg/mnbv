#include "test_framework.h"

#include "hola/core/file_io.h"
#include "hola/core/stable_id.h"
#include "hola/core/tiered_storage.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace hola;
namespace fs = std::filesystem;

namespace {

std::string make_tiered_temp_path(const std::string& name) {
    auto dir = fs::temp_directory_path() /
        ("hola_tiered_" + name + "_" + StableId::generate().to_string());
    fs::create_directories(dir);
    return (dir / "tiered_storage.json").string();
}

void cleanup_tiered_temp_path(const std::string& file) {
    std::error_code ec;
    fs::remove_all(fs::path(file).parent_path(), ec);
}

} // namespace

TEST(tiered_json_roundtrip) {
    TierPolicy policy;
    policy.hot_max_bytes = 64;
    policy.warm_max_bytes = 128;
    policy.hot_to_warm_idle_ms = 10;
    policy.warm_to_cold_idle_ms = 20;

    TieredStorage ts(policy);
    const StableId hot_id = StableId::generate();
    const StableId warm_id = StableId::generate();
    const StableId cold_id = StableId::generate();

    ASSERT_TRUE(ts.put(hot_id, std::vector<u8>{1, 2, 3}).ok());
    ASSERT_TRUE(ts.put(warm_id, std::vector<u8>{4, 5, 6, 7}).ok());
    ASSERT_TRUE(ts.put(cold_id, std::vector<u8>{8, 9}).ok());

    ASSERT_TRUE(ts.demote(warm_id).ok());
    ASSERT_TRUE(ts.demote(cold_id).ok());
    ASSERT_TRUE(ts.demote(cold_id).ok());

    const std::string file = make_tiered_temp_path("roundtrip");
    ASSERT_TRUE(ts.save_to_json(file).ok());

    TieredStorage restored(TierPolicy{});
    ASSERT_TRUE(restored.load_from_json(file).ok());

    ASSERT_EQ(restored.size(), size_t(3));
    ASSERT_EQ(restored.get_tier(hot_id), DataTier::Hot);
    ASSERT_EQ(restored.get_tier(warm_id), DataTier::Warm);
    ASSERT_EQ(restored.get_tier(cold_id), DataTier::Cold);

    auto warm_data = restored.get(warm_id);
    ASSERT_TRUE(warm_data.ok());
    ASSERT_EQ(warm_data.value(), (std::vector<u8>{4, 5, 6, 7}));

    cleanup_tiered_temp_path(file);
    return true;
}

TEST(tiered_json_rejects_future_schema) {
    const std::string file = make_tiered_temp_path("future_schema");
    const std::string json = R"({
        "schema_version":99,
        "policy":{
            "hot_max_bytes":64,
            "warm_max_bytes":128,
            "hot_to_warm_idle_ms":10,
            "warm_to_cold_idle_ms":20
        },
        "entries":[]
    })";
    ASSERT_TRUE(io::write_text_file(file, json).ok());

    TieredStorage ts(TierPolicy{});
    const auto result = ts.load_from_json(file);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::Unsupported);

    cleanup_tiered_temp_path(file);
    return true;
}

TEST(tiered_json_rejects_duplicate_ids) {
    const std::string file = make_tiered_temp_path("duplicate_ids");
    const std::string json = R"({
        "schema_version":1,
        "policy":{
            "hot_max_bytes":64,
            "warm_max_bytes":128,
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
                "data_hex":"0102"
            },
            {
                "id":"11111111-1111-1111-1111-111111111111",
                "tier":1,
                "last_access_ms":2,
                "created_ms":2,
                "access_order":2,
                "data_hex":"0304"
            }
        ]
    })";
    ASSERT_TRUE(io::write_text_file(file, json).ok());

    TieredStorage ts(TierPolicy{});
    const auto result = ts.load_from_json(file);
    ASSERT_TRUE(!result.ok());
    ASSERT_TRUE(result.error().code() == StatusCode::AlreadyExists ||
                result.error().code() == StatusCode::DataLoss);

    cleanup_tiered_temp_path(file);
    return true;
}

TEST(tiered_json_rejects_invalid_hex_payload) {
    const std::string file = make_tiered_temp_path("invalid_hex");
    const std::string json = R"({
        "schema_version":1,
        "policy":{
            "hot_max_bytes":64,
            "warm_max_bytes":128,
            "hot_to_warm_idle_ms":10,
            "warm_to_cold_idle_ms":20
        },
        "entries":[
            {
                "id":"22222222-2222-2222-2222-222222222222",
                "tier":0,
                "last_access_ms":1,
                "created_ms":1,
                "access_order":1,
                "data_hex":"0xz1"
            }
        ]
    })";
    ASSERT_TRUE(io::write_text_file(file, json).ok());

    TieredStorage ts(TierPolicy{});
    const auto result = ts.load_from_json(file);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::ParseError);

    cleanup_tiered_temp_path(file);
    return true;
}
