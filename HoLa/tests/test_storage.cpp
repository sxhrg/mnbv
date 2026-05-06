// tests/test_storage.cpp - tests for file_io, AssetRegistry, CacheManager
#include "test_framework.h"
#include "hola/core/file_io.h"
#include "hola/core/asset_id.h"
#include "hola/core/cache_manager.h"
#include "hola/core/path_utils.h"
#include "hola/core/stable_id.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace hola;
namespace fs = std::filesystem;

static std::string make_temp_dir(const std::string& name) {
    auto p = fs::temp_directory_path() / ("hola_test_" + name);
    fs::create_directories(p);
    return p.string();
}

static void cleanup_dir(const std::string& dir) {
    std::error_code ec;
    fs::remove_all(dir, ec);
}

// ============================================================
// file_io tests
// ============================================================

TEST(file_io_text_roundtrip) {
    auto dir = make_temp_dir("fio_txt");
    auto file = path::join(dir, "test.txt");

    std::string content = "Hello, HoLa!\nLine 2\n";
    auto wr = io::write_text_file(file, content);
    ASSERT_TRUE(wr.ok());

    auto rd = io::read_text_file(file);
    ASSERT_TRUE(rd.ok());
    ASSERT_EQ(rd.value(), content);

    cleanup_dir(dir);
    return true;
}

TEST(file_io_binary_roundtrip) {
    auto dir = make_temp_dir("fio_bin");
    auto file = path::join(dir, "test.bin");

    std::vector<u8> data = {0x00, 0x01, 0xFF, 0x80, 0x7F, 0xAB};
    auto wr = io::write_binary_file(file, data.data(), data.size());
    ASSERT_TRUE(wr.ok());

    auto rd = io::read_binary_file(file);
    ASSERT_TRUE(rd.ok());
    ASSERT_EQ(rd.value(), data);

    cleanup_dir(dir);
    return true;
}

TEST(file_io_append) {
    auto dir = make_temp_dir("fio_app");
    auto file = path::join(dir, "append.txt");

    auto wr = io::write_text_file(file, "AAA");
    ASSERT_TRUE(wr.ok());
    auto ap = io::append_text_file(file, "BBB");
    ASSERT_TRUE(ap.ok());

    auto rd = io::read_text_file(file);
    ASSERT_TRUE(rd.ok());
    ASSERT_EQ(rd.value(), std::string("AAABBB"));

    cleanup_dir(dir);
    return true;
}

TEST(file_io_copy) {
    auto dir = make_temp_dir("fio_cp");
    auto src = path::join(dir, "src.txt");
    auto dst = path::join(dir, "dst.txt");

    auto wr = io::write_text_file(src, "copy me");
    ASSERT_TRUE(wr.ok());
    auto cp = io::copy_file(src, dst);
    ASSERT_TRUE(cp.ok());

    auto rd = io::read_text_file(dst);
    ASSERT_TRUE(rd.ok());
    ASSERT_EQ(rd.value(), std::string("copy me"));

    cleanup_dir(dir);
    return true;
}

TEST(file_io_move) {
    auto dir = make_temp_dir("fio_mv");
    auto src = path::join(dir, "src.txt");
    auto dst = path::join(dir, "dst.txt");

    auto wr = io::write_text_file(src, "move me");
    ASSERT_TRUE(wr.ok());
    auto mv = io::move_file(src, dst);
    ASSERT_TRUE(mv.ok());

    auto rd = io::read_text_file(dst);
    ASSERT_TRUE(rd.ok());
    ASSERT_EQ(rd.value(), std::string("move me"));

    auto rd2 = io::read_text_file(src);
    ASSERT_TRUE(!rd2.ok());

    cleanup_dir(dir);
    return true;
}

TEST(file_io_remove) {
    auto dir = make_temp_dir("fio_rm");
    auto file = path::join(dir, "rm.txt");

    auto wr = io::write_text_file(file, "delete me");
    ASSERT_TRUE(wr.ok());
    auto rm = io::remove_file(file);
    ASSERT_TRUE(rm.ok());

    auto rd = io::read_text_file(file);
    ASSERT_TRUE(!rd.ok());

    cleanup_dir(dir);
    return true;
}

TEST(file_io_read_nonexistent) {
    auto rd = io::read_text_file("/nonexistent/path/file.txt");
    ASSERT_TRUE(!rd.ok());
    ASSERT_EQ(rd.error().code(), StatusCode::IoError);
    return true;
}

// ============================================================
// AssetRegistry tests
// ============================================================

TEST(asset_registry_register_find) {
    AssetRegistry reg;

    AssetInfo info;
    info.name = "clip01.mp4";
    info.source_path = "/media/clip01.mp4";
    info.checksum = "abc123";
    info.media_type = "video";
    info.width = 1920;
    info.height = 1080;

    StableId id = reg.register_asset(info);
    ASSERT_TRUE(!id.is_nil());
    ASSERT_EQ(reg.size(), size_t(1));

    const AssetInfo* found = reg.find(id);
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name, std::string("clip01.mp4"));
    ASSERT_EQ(found->width, 1920);

    return true;
}

TEST(asset_registry_find_by_path) {
    AssetRegistry reg;

    AssetInfo info;
    info.name = "clip02.mp4";
    info.source_path = "/media/clip02.mp4";
    reg.register_asset(info);

    const AssetInfo* found = reg.find_by_path("/media/clip02.mp4");
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name, std::string("clip02.mp4"));
    ASSERT_TRUE(reg.find_by_path("/nonexistent") == nullptr);

    return true;
}

TEST(asset_registry_find_by_checksum) {
    AssetRegistry reg;

    AssetInfo info;
    info.name = "clip03.mp4";
    info.checksum = "sha256_deadbeef";
    reg.register_asset(info);

    const AssetInfo* found = reg.find_by_checksum("sha256_deadbeef");
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name, std::string("clip03.mp4"));
    ASSERT_TRUE(reg.find_by_checksum("nonexistent") == nullptr);

    return true;
}

TEST(asset_registry_update) {
    AssetRegistry reg;

    AssetInfo info;
    info.name = "original";
    StableId id = reg.register_asset(info);

    AssetInfo updated;
    updated.name = "updated";
    auto res = reg.update(id, updated);
    ASSERT_TRUE(res.ok());

    const AssetInfo* found = reg.find(id);
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name, std::string("updated"));
    ASSERT_EQ(found->id, id);

    auto res2 = reg.update(StableId::generate(), updated);
    ASSERT_TRUE(!res2.ok());

    return true;
}

TEST(asset_registry_remove) {
    AssetRegistry reg;

    AssetInfo info;
    info.name = "to_remove";
    StableId id = reg.register_asset(info);
    ASSERT_EQ(reg.size(), size_t(1));

    reg.remove(id);
    ASSERT_EQ(reg.size(), size_t(0));
    ASSERT_TRUE(reg.find(id) == nullptr);

    return true;
}

TEST(asset_registry_json_roundtrip) {
    auto dir = make_temp_dir("asset_json");
    auto file = path::join(dir, "assets.json");

    AssetRegistry reg;
    AssetInfo a;
    a.name = "video1.mp4";
    a.source_path = "/media/video1.mp4";
    a.checksum = "hash1";
    a.file_size = 1024000;
    a.media_type = "video";
    a.width = 3840;
    a.height = 2160;
    a.duration_seconds = 120.5;
    a.frame_rate = 23.976;
    a.codec = "h264";
    a.pixel_format = "yuv420p";
    StableId id1 = reg.register_asset(a);

    AssetInfo b;
    b.name = "audio1.wav";
    b.source_path = "/media/audio1.wav";
    b.checksum = "hash2";
    b.media_type = "audio";
    b.sample_rate = 48000;
    b.channels = 2;
    b.codec = "pcm_s16le";
    StableId id2 = reg.register_asset(b);

    auto save_res = reg.save_to_json(file);
    ASSERT_TRUE(save_res.ok());

    AssetRegistry reg2;
    auto load_res = reg2.load_from_json(file);
    ASSERT_TRUE(load_res.ok());
    ASSERT_EQ(reg2.size(), size_t(2));

    const AssetInfo* fa = reg2.find(id1);
    ASSERT_TRUE(fa != nullptr);
    ASSERT_EQ(fa->name, std::string("video1.mp4"));
    ASSERT_EQ(fa->width, 3840);
    ASSERT_EQ(fa->codec, std::string("h264"));

    const AssetInfo* fb = reg2.find(id2);
    ASSERT_TRUE(fb != nullptr);
    ASSERT_EQ(fb->name, std::string("audio1.wav"));
    ASSERT_EQ(fb->sample_rate, 48000);

    cleanup_dir(dir);
    return true;
}

TEST(asset_registry_json_writes_schema_version) {
    auto dir = make_temp_dir("asset_schema");
    auto file = path::join(dir, "assets.json");

    AssetRegistry reg;
    AssetInfo info;
    info.name = "schema.mp4";
    info.source_path = "/media/schema.mp4";
    info.checksum = "schema_hash";
    reg.register_asset(info);

    auto save_res = reg.save_to_json(file);
    ASSERT_TRUE(save_res.ok());

    auto text = io::read_text_file(file);
    ASSERT_TRUE(text.ok());
    ASSERT_TRUE(text.value().find("\"schema_version\":1") != std::string::npos);

    cleanup_dir(dir);
    return true;
}

TEST(asset_registry_load_rejects_future_schema_and_preserves_state) {
    auto dir = make_temp_dir("asset_bad_schema");
    auto file = path::join(dir, "assets.json");

    const std::string bad_json = R"({
        "schema_version":99,
        "assets":[]
    })";
    ASSERT_TRUE(io::write_text_file(file, bad_json).ok());

    AssetRegistry reg;
    AssetInfo existing;
    existing.name = "keep_me";
    existing.source_path = "/media/keep_me.mov";
    existing.checksum = "keep_hash";
    const StableId existing_id = reg.register_asset(existing);

    auto load_res = reg.load_from_json(file);
    ASSERT_TRUE(!load_res.ok());
    ASSERT_EQ(load_res.error().code(), StatusCode::Unsupported);
    ASSERT_EQ(reg.size(), size_t(1));
    ASSERT_TRUE(reg.find(existing_id) != nullptr);

    cleanup_dir(dir);
    return true;
}

TEST(asset_registry_load_rejects_duplicate_source_path) {
    auto dir = make_temp_dir("asset_dup_path");
    auto file = path::join(dir, "assets.json");

    const std::string bad_json = R"({
        "schema_version":1,
        "assets":[
            {
                "id":"11111111-1111-1111-1111-111111111111",
                "name":"a.mov",
                "source_path":"/media/shared.mov",
                "checksum":"hash_a"
            },
            {
                "id":"22222222-2222-2222-2222-222222222222",
                "name":"b.mov",
                "source_path":"/media/shared.mov",
                "checksum":"hash_b"
            }
        ]
    })";
    ASSERT_TRUE(io::write_text_file(file, bad_json).ok());

    AssetRegistry reg;
    auto load_res = reg.load_from_json(file);
    ASSERT_TRUE(!load_res.ok());
    ASSERT_EQ(load_res.error().code(), StatusCode::DataLoss);
    ASSERT_EQ(reg.size(), size_t(0));

    cleanup_dir(dir);
    return true;
}

TEST(asset_registry_load_rejects_duplicate_checksum) {
    auto dir = make_temp_dir("asset_dup_checksum");
    auto file = path::join(dir, "assets.json");

    const std::string bad_json = R"({
        "schema_version":1,
        "assets":[
            {
                "id":"33333333-3333-3333-3333-333333333333",
                "name":"a.mov",
                "source_path":"/media/a.mov",
                "checksum":"dup_hash"
            },
            {
                "id":"44444444-4444-4444-4444-444444444444",
                "name":"b.mov",
                "source_path":"/media/b.mov",
                "checksum":"dup_hash"
            }
        ]
    })";
    ASSERT_TRUE(io::write_text_file(file, bad_json).ok());

    AssetRegistry reg;
    auto load_res = reg.load_from_json(file);
    ASSERT_TRUE(!load_res.ok());
    ASSERT_EQ(load_res.error().code(), StatusCode::DataLoss);
    ASSERT_EQ(reg.size(), size_t(0));

    cleanup_dir(dir);
    return true;
}

TEST(asset_registry_load_rejects_invalid_or_missing_id) {
    auto dir = make_temp_dir("asset_bad_id");
    auto bad_file = path::join(dir, "assets_bad_id.json");
    auto missing_file = path::join(dir, "assets_missing_id.json");

    const std::string bad_id_json = R"({
        "schema_version":1,
        "assets":[
            {
                "id":"not-a-valid-id",
                "name":"bad.mov",
                "source_path":"/media/bad.mov",
                "checksum":"bad_hash"
            }
        ]
    })";
    const std::string missing_id_json = R"({
        "schema_version":1,
        "assets":[
            {
                "name":"missing.mov",
                "source_path":"/media/missing.mov",
                "checksum":"missing_hash"
            }
        ]
    })";

    ASSERT_TRUE(io::write_text_file(bad_file, bad_id_json).ok());
    ASSERT_TRUE(io::write_text_file(missing_file, missing_id_json).ok());

    AssetRegistry reg;
    auto bad_res = reg.load_from_json(bad_file);
    ASSERT_TRUE(!bad_res.ok());
    ASSERT_EQ(bad_res.error().code(), StatusCode::ParseError);

    auto missing_res = reg.load_from_json(missing_file);
    ASSERT_TRUE(!missing_res.ok());
    ASSERT_EQ(missing_res.error().code(), StatusCode::ParseError);
    ASSERT_EQ(reg.size(), size_t(0));

    cleanup_dir(dir);
    return true;
}

// ============================================================
// CacheManager tests
// ============================================================

TEST(cache_put_get) {
    auto dir = make_temp_dir("cache_pg");
    CacheManager cache(dir, 1024 * 1024);

    std::vector<u8> data = {1, 2, 3, 4, 5};
    auto pr = cache.put("key1", data.data(), data.size(), "render");
    ASSERT_TRUE(pr.ok());
    ASSERT_TRUE(cache.contains("key1"));

    auto gr = cache.get("key1");
    ASSERT_TRUE(gr.ok());
    ASSERT_EQ(gr.value(), data);

    cleanup_dir(dir);
    return true;
}

TEST(cache_contains_remove) {
    auto dir = make_temp_dir("cache_cr");
    CacheManager cache(dir, 1024 * 1024);

    std::vector<u8> data = {10, 20};
    cache.put("k", data.data(), data.size());
    ASSERT_TRUE(cache.contains("k"));

    cache.remove("k");
    ASSERT_TRUE(!cache.contains("k"));

    auto gr = cache.get("k");
    ASSERT_TRUE(!gr.ok());

    cleanup_dir(dir);
    return true;
}

TEST(cache_eviction) {
    auto dir = make_temp_dir("cache_evict");
    CacheManager cache(dir, 100);

    std::vector<u8> d50(50, 0xAA);
    std::vector<u8> d40(40, 0xBB);
    std::vector<u8> d30(30, 0xCC);

    auto r1 = cache.put("oldest", d50.data(), d50.size(), "render");
    ASSERT_TRUE(r1.ok());
    auto r2 = cache.put("middle", d40.data(), d40.size(), "render");
    ASSERT_TRUE(r2.ok());

    ASSERT_EQ(cache.entry_count(), 2);

    // Pushes total to 120, should evict oldest
    auto r3 = cache.put("newest", d30.data(), d30.size(), "render");
    ASSERT_TRUE(r3.ok());

    ASSERT_TRUE(cache.current_size() <= 100);
    ASSERT_TRUE(!cache.contains("oldest"));
    ASSERT_TRUE(cache.contains("middle"));
    ASSERT_TRUE(cache.contains("newest"));

    cleanup_dir(dir);
    return true;
}

TEST(cache_hits_misses) {
    auto dir = make_temp_dir("cache_hm");
    CacheManager cache(dir, 1024 * 1024);

    std::vector<u8> data = {1};
    cache.put("a", data.data(), data.size());

    cache.get("a");       // hit
    cache.get("a");       // hit
    cache.get("missing"); // miss

    ASSERT_EQ(cache.hits(), i64(2));
    ASSERT_EQ(cache.misses(), i64(1));

    cleanup_dir(dir);
    return true;
}

TEST(cache_save_load_index) {
    auto dir = make_temp_dir("cache_idx");

    {
        CacheManager cache(dir, 1024 * 1024);
        std::vector<u8> d1 = {1, 2, 3};
        std::vector<u8> d2 = {4, 5, 6, 7};
        cache.put("alpha", d1.data(), d1.size(), "thumbnail");
        cache.put("beta", d2.data(), d2.size(), "waveform");
        auto sr = cache.save_index();
        ASSERT_TRUE(sr.ok());
    }

    {
        CacheManager cache2(dir, 1024 * 1024);
        auto lr = cache2.load_index();
        ASSERT_TRUE(lr.ok());
        ASSERT_EQ(cache2.entry_count(), 2);
        ASSERT_TRUE(cache2.contains("alpha"));
        ASSERT_TRUE(cache2.contains("beta"));

        auto gr = cache2.get("alpha");
        ASSERT_TRUE(gr.ok());
        std::vector<u8> expected = {1, 2, 3};
        ASSERT_EQ(gr.value(), expected);
    }

    cleanup_dir(dir);
    return true;
}
