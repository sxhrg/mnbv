// tests/test_exchange_package.cpp
#include "test_framework.h"

#include "hola/core/exchange_package.h"
#include "hola/core/stable_id.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

using namespace hola;
using namespace hola::media;

// Helper: generate a temp file path
static std::string temp_path(const char* name) {
    // Use current directory for temp files
    return std::string("_test_exchange_") + name + ".hpkg";
}

// Helper: cleanup temp file
static void cleanup(const std::string& path) {
    std::remove(path.c_str());
}

static void write_legacy_v1_package(const std::string& path,
                                    const StableId& id,
                                    std::string_view name,
                                    const std::vector<u8>& data) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    const char magic[4] = {'H', 'P', 'K', 'G'};
    const u32 version = 1;
    const u32 metadata_count = 0;
    const u32 asset_count = 1;
    out.write(magic, sizeof(magic));
    out.write(reinterpret_cast<const char*>(&version), sizeof(version));
    out.write(reinterpret_cast<const char*>(&metadata_count), sizeof(metadata_count));
    out.write(reinterpret_cast<const char*>(&asset_count), sizeof(asset_count));

    const auto high = id.high();
    const auto low = id.low();
    out.write(reinterpret_cast<const char*>(&high), sizeof(high));
    out.write(reinterpret_cast<const char*>(&low), sizeof(low));

    const auto name_size = static_cast<u32>(name.size());
    out.write(reinterpret_cast<const char*>(&name_size), sizeof(name_size));
    if (name_size > 0) {
        out.write(name.data(), static_cast<std::streamsize>(name_size));
    }

    const auto data_size = static_cast<u64>(data.size());
    out.write(reinterpret_cast<const char*>(&data_size), sizeof(data_size));
    if (data_size > 0) {
        out.write(reinterpret_cast<const char*>(data.data()),
                  static_cast<std::streamsize>(data_size));
    }
}

// ============================================================
// Basic add/get/list
// ============================================================

TEST(exchange_package_add_get) {
    ExchangePackage pkg;
    auto id = StableId::generate();
    std::vector<u8> data = {0x01, 0x02, 0x03, 0x04};
    auto s = pkg.add_asset(id, "test.bin", data);
    ASSERT_TRUE(s.ok());
    ASSERT_EQ(pkg.asset_count(), 1);

    auto result = pkg.get_asset(id);
    ASSERT_TRUE(result.ok());
    auto sp = result.value();
    ASSERT_EQ(sp.size(), size_t(4));
    ASSERT_EQ(sp[0], u8(0x01));
    ASSERT_EQ(sp[3], u8(0x04));
    return true;
}

TEST(exchange_package_list_assets) {
    ExchangePackage pkg;
    auto id1 = StableId::generate();
    auto id2 = StableId::generate();
    pkg.add_asset(id1, "first.dat", {0xAA});
    pkg.add_asset(id2, "second.dat", {0xBB});

    auto list = pkg.list_assets();
    ASSERT_EQ(list.size(), size_t(2));
    ASSERT_EQ(list[0].first, id1);
    ASSERT_EQ(list[0].second, std::string("first.dat"));
    ASSERT_EQ(list[1].first, id2);
    ASSERT_EQ(list[1].second, std::string("second.dat"));
    return true;
}

TEST(exchange_package_get_nonexistent) {
    ExchangePackage pkg;
    auto id = StableId::generate();
    auto result = pkg.get_asset(id);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(exchange_package_add_duplicate) {
    ExchangePackage pkg;
    auto id = StableId::generate();
    auto s1 = pkg.add_asset(id, "a.bin", {0x01});
    ASSERT_TRUE(s1.ok());
    auto s2 = pkg.add_asset(id, "b.bin", {0x02});
    ASSERT_TRUE(!s2.ok()); // duplicate
    ASSERT_EQ(pkg.asset_count(), 1);
    return true;
}

TEST(exchange_package_add_nil_id) {
    ExchangePackage pkg;
    StableId nil_id;
    auto s = pkg.add_asset(nil_id, "bad.bin", {0x01});
    ASSERT_TRUE(!s.ok());
    return true;
}

// ============================================================
// Metadata
// ============================================================

TEST(exchange_package_metadata) {
    ExchangePackage pkg;
    pkg.set_metadata("project", "MyProject");
    pkg.set_metadata("version", "1.0");

    auto v1 = pkg.get_metadata("project");
    ASSERT_TRUE(v1.has_value());
    ASSERT_EQ(v1.value(), std::string("MyProject"));

    auto v2 = pkg.get_metadata("version");
    ASSERT_TRUE(v2.has_value());
    ASSERT_EQ(v2.value(), std::string("1.0"));

    auto v3 = pkg.get_metadata("nonexistent");
    ASSERT_TRUE(!v3.has_value());
    return true;
}

TEST(exchange_package_metadata_overwrite) {
    ExchangePackage pkg;
    pkg.set_metadata("key", "old");
    pkg.set_metadata("key", "new");
    ASSERT_EQ(pkg.get_metadata("key").value(), std::string("new"));
    return true;
}

// ============================================================
// Clear
// ============================================================

TEST(exchange_package_clear) {
    ExchangePackage pkg;
    auto id = StableId::generate();
    pkg.add_asset(id, "x.bin", {0xFF});
    pkg.set_metadata("k", "v");
    ASSERT_EQ(pkg.asset_count(), 1);

    pkg.clear();
    ASSERT_EQ(pkg.asset_count(), 0);
    ASSERT_TRUE(!pkg.get_metadata("k").has_value());
    ASSERT_TRUE(!pkg.get_asset(id).ok());
    return true;
}

// ============================================================
// Save/Load roundtrip
// ============================================================

TEST(exchange_package_save_load_roundtrip) {
    std::string path = temp_path("roundtrip");

    auto id1 = StableId::generate();
    auto id2 = StableId::generate();
    std::vector<u8> data1 = {0x10, 0x20, 0x30};
    std::vector<u8> data2 = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE};

    // Save
    {
        ExchangePackage pkg;
        pkg.set_metadata("project", "TestProject");
        pkg.set_metadata("author", "HoLa");
        pkg.add_asset(id1, "clip1.mov", data1);
        pkg.add_asset(id2, "clip2.wav", data2);
        auto s = pkg.save(path);
        ASSERT_TRUE(s.ok());
    }

    // Load
    {
        ExchangePackage pkg;
        auto s = pkg.load(path);
        ASSERT_TRUE(s.ok());

        // Verify metadata
        ASSERT_EQ(pkg.get_metadata("project").value(), std::string("TestProject"));
        ASSERT_EQ(pkg.get_metadata("author").value(), std::string("HoLa"));

        // Verify assets
        ASSERT_EQ(pkg.asset_count(), 2);

        auto r1 = pkg.get_asset(id1);
        ASSERT_TRUE(r1.ok());
        auto sp1 = r1.value();
        ASSERT_EQ(sp1.size(), size_t(3));
        ASSERT_EQ(sp1[0], u8(0x10));
        ASSERT_EQ(sp1[2], u8(0x30));

        auto r2 = pkg.get_asset(id2);
        ASSERT_TRUE(r2.ok());
        auto sp2 = r2.value();
        ASSERT_EQ(sp2.size(), size_t(5));
        ASSERT_EQ(sp2[4], u8(0xEE));

        // Verify list
        auto list = pkg.list_assets();
        ASSERT_EQ(list.size(), size_t(2));
    }

    cleanup(path);
    return true;
}

TEST(exchange_package_save_load_empty) {
    std::string path = temp_path("empty");

    {
        ExchangePackage pkg;
        auto s = pkg.save(path);
        ASSERT_TRUE(s.ok());
    }

    {
        ExchangePackage pkg;
        auto s = pkg.load(path);
        ASSERT_TRUE(s.ok());
        ASSERT_EQ(pkg.asset_count(), 0);
    }

    cleanup(path);
    return true;
}

TEST(exchange_package_save_load_metadata_only) {
    std::string path = temp_path("meta_only");

    {
        ExchangePackage pkg;
        pkg.set_metadata("format", "hola_exchange");
        pkg.set_metadata("version", "1");
        auto s = pkg.save(path);
        ASSERT_TRUE(s.ok());
    }

    {
        ExchangePackage pkg;
        auto s = pkg.load(path);
        ASSERT_TRUE(s.ok());
        ASSERT_EQ(pkg.asset_count(), 0);
        ASSERT_EQ(pkg.get_metadata("format").value(), std::string("hola_exchange"));
        ASSERT_EQ(pkg.get_metadata("version").value(), std::string("1"));
    }

    cleanup(path);
    return true;
}

TEST(exchange_package_large_asset) {
    std::string path = temp_path("large");

    auto id = StableId::generate();
    // 64KB asset
    std::vector<u8> big_data(65536);
    for (size_t i = 0; i < big_data.size(); ++i) {
        big_data[i] = static_cast<u8>(i & 0xFF);
    }

    {
        ExchangePackage pkg;
        pkg.add_asset(id, "big.raw", big_data);
        auto s = pkg.save(path);
        ASSERT_TRUE(s.ok());
    }

    {
        ExchangePackage pkg;
        auto s = pkg.load(path);
        ASSERT_TRUE(s.ok());
        ASSERT_EQ(pkg.asset_count(), 1);

        auto r = pkg.get_asset(id);
        ASSERT_TRUE(r.ok());
        auto sp = r.value();
        ASSERT_EQ(sp.size(), size_t(65536));
        // Spot check
        ASSERT_EQ(sp[0], u8(0x00));
        ASSERT_EQ(sp[255], u8(0xFF));
        ASSERT_EQ(sp[256], u8(0x00));
        ASSERT_EQ(sp[65535], u8(0xFF));
    }

    cleanup(path);
    return true;
}

TEST(exchange_package_load_bad_magic) {
    std::string path = temp_path("bad_magic");

    // Write garbage
    {
        std::vector<u8> garbage = {0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00};
        FILE* f = std::fopen(path.c_str(), "wb");
        if (f) {
            std::fwrite(garbage.data(), 1, garbage.size(), f);
            std::fclose(f);
        }
    }

    ExchangePackage pkg;
    auto s = pkg.load(path);
    ASSERT_TRUE(!s.ok());

    cleanup(path);
    return true;
}

TEST(exchange_package_load_nonexistent) {
    ExchangePackage pkg;
    auto s = pkg.load("_nonexistent_file_that_does_not_exist_.hpkg");
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(exchange_package_load_legacy_v1_package) {
    std::string path = temp_path("legacy_v1");
    auto id = StableId::generate();
    std::vector<u8> data = {0x10, 0x20, 0x30, 0x40};

    write_legacy_v1_package(path, id, "legacy.bin", data);

    ExchangePackage pkg;
    auto s = pkg.load(path);
    ASSERT_TRUE(s.ok());
    ASSERT_EQ(pkg.asset_count(), size_t(1));

    auto asset = pkg.get_asset(id);
    ASSERT_TRUE(asset.ok());
    ASSERT_EQ(asset.value().size(), data.size());
    ASSERT_EQ(asset.value()[0], u8(0x10));
    ASSERT_EQ(asset.value()[3], u8(0x40));

    cleanup(path);
    return true;
}

TEST(exchange_package_detects_checksum_mismatch) {
    std::string path = temp_path("checksum_mismatch");
    auto id = StableId::generate();

    {
        ExchangePackage pkg;
        pkg.add_asset(id, "corrupt.bin", {0xAA, 0xBB, 0xCC, 0xDD});
        auto s = pkg.save(path);
        ASSERT_TRUE(s.ok());
    }

    {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
        ASSERT_TRUE(file.is_open());
        file.seekp(-1, std::ios::end);
        char patched = '\0';
        file.write(&patched, 1);
    }

    ExchangePackage pkg;
    auto s = pkg.load(path);
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.error().code(), StatusCode::DataLoss);

    cleanup(path);
    return true;
}

TEST(exchange_package_load_clears_previous) {
    std::string path = temp_path("clears");

    auto id1 = StableId::generate();
    auto id2 = StableId::generate();

    // Save package with id2
    {
        ExchangePackage pkg;
        pkg.add_asset(id2, "new.bin", {0xCC});
        pkg.set_metadata("source", "new");
        pkg.save(path);
    }

    // Load into package that already has id1
    {
        ExchangePackage pkg;
        pkg.add_asset(id1, "old.bin", {0xAA});
        pkg.set_metadata("source", "old");

        auto s = pkg.load(path);
        ASSERT_TRUE(s.ok());

        // Old data should be gone
        ASSERT_TRUE(!pkg.get_asset(id1).ok());
        ASSERT_TRUE(!pkg.get_metadata("source").has_value() ||
                     pkg.get_metadata("source").value() == std::string("new"));

        // New data should be present
        ASSERT_TRUE(pkg.get_asset(id2).ok());
        ASSERT_EQ(pkg.asset_count(), 1);
    }

    cleanup(path);
    return true;
}
