// tests/test_config.cpp
#include "test_framework.h"

#include "hola/core/config.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

using namespace hola;

namespace {

struct ScopedTempFile {
    explicit ScopedTempFile(std::string_view prefix) {
        static std::atomic<unsigned long long> counter{0};
        const auto unique = static_cast<unsigned long long>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        const auto index = counter.fetch_add(1, std::memory_order_relaxed);
        path = std::filesystem::temp_directory_path() /
            (std::string(prefix) + "_" + std::to_string(unique) + "_" +
             std::to_string(index) + ".json");
    }

    ~ScopedTempFile() {
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }

    std::string string() const {
        return path.string();
    }

    std::filesystem::path path;
};

} // namespace

// ============================================================
// Basic set/get for all types
// ============================================================

TEST(config_set_get_basic_types) {
    Config cfg;
    cfg.set("flag", true);
    cfg.set("count", i64{42});
    cfg.set("ratio", 3.14);
    cfg.set("name", std::string("hola"));

    auto v_bool = cfg.get("flag");
    ASSERT_TRUE(std::holds_alternative<bool>(v_bool));
    ASSERT_EQ(std::get<bool>(v_bool), true);

    auto v_i64 = cfg.get("count");
    ASSERT_TRUE(std::holds_alternative<i64>(v_i64));
    ASSERT_EQ(std::get<i64>(v_i64), i64{42});

    auto v_f64 = cfg.get("ratio");
    ASSERT_TRUE(std::holds_alternative<f64>(v_f64));
    ASSERT_NEAR(std::get<f64>(v_f64), 3.14, 1e-9);

    auto v_str = cfg.get("name");
    ASSERT_TRUE(std::holds_alternative<std::string>(v_str));
    ASSERT_EQ(std::get<std::string>(v_str), std::string("hola"));

    return true;
}

// ============================================================
// Layer priority: Project wins over Defaults
// ============================================================

TEST(config_layer_priority) {
    Config cfg;
    cfg.set("color", std::string("red"), Config::Layer::Defaults);
    cfg.set("color", std::string("blue"), Config::Layer::Project);

    ASSERT_EQ(cfg.get_string("color"), std::string("blue"));
    return true;
}

// ============================================================
// Layer fallback: remove from Project, falls back to Defaults
// ============================================================

TEST(config_layer_fallback) {
    Config cfg;
    cfg.set("color", std::string("red"), Config::Layer::Defaults);
    cfg.set("color", std::string("blue"), Config::Layer::Project);

    ASSERT_EQ(cfg.get_string("color"), std::string("blue"));

    cfg.remove("color", Config::Layer::Project);
    ASSERT_EQ(cfg.get_string("color"), std::string("red"));

    return true;
}

// ============================================================
// Typed getters return defaults when key is missing
// ============================================================

TEST(config_typed_getters_defaults) {
    Config cfg;

    ASSERT_EQ(cfg.get_bool("missing_bool", true), true);
    ASSERT_EQ(cfg.get_bool("missing_bool"), false);
    ASSERT_EQ(cfg.get_i64("missing_i64", 99), i64{99});
    ASSERT_NEAR(cfg.get_f64("missing_f64", 1.5), 1.5, 1e-9);
    ASSERT_EQ(cfg.get_string("missing_str", "fallback"), std::string("fallback"));

    return true;
}

// ============================================================
// get_f64 auto-converts from i64
// ============================================================

TEST(config_get_f64_from_i64) {
    Config cfg;
    cfg.set("val", i64{100});

    ASSERT_NEAR(cfg.get_f64("val"), 100.0, 1e-9);
    return true;
}

// ============================================================
// get_i64 auto-converts from f64 (truncation)
// ============================================================

TEST(config_get_i64_from_f64) {
    Config cfg;
    cfg.set("val", 7.9);

    ASSERT_EQ(cfg.get_i64("val"), i64{7});
    return true;
}

// ============================================================
// has() returns true/false correctly
// ============================================================

TEST(config_has) {
    Config cfg;
    ASSERT_TRUE(!cfg.has("key"));

    cfg.set("key", i64{1});
    ASSERT_TRUE(cfg.has("key"));

    cfg.remove("key");
    ASSERT_TRUE(!cfg.has("key"));

    return true;
}

// ============================================================
// keys() returns all unique keys
// ============================================================

TEST(config_keys) {
    Config cfg;
    cfg.set("a", i64{1}, Config::Layer::Defaults);
    cfg.set("b", i64{2}, Config::Layer::User);
    cfg.set("a", i64{3}, Config::Layer::Project); // duplicate key across layers
    cfg.set("c", i64{4}, Config::Layer::Project);

    auto k = cfg.keys();
    // Should have exactly 3 unique keys: a, b, c
    ASSERT_EQ(static_cast<i64>(k.size()), i64{3});

    // Check all three are present
    bool found_a = false, found_b = false, found_c = false;
    for (const auto& s : k) {
        if (s == "a") found_a = true;
        if (s == "b") found_b = true;
        if (s == "c") found_c = true;
    }
    ASSERT_TRUE(found_a);
    ASSERT_TRUE(found_b);
    ASSERT_TRUE(found_c);

    return true;
}

// ============================================================
// defined_in() returns correct layer
// ============================================================

TEST(config_defined_in) {
    Config cfg;
    cfg.set("x", i64{1}, Config::Layer::Defaults);
    cfg.set("x", i64{2}, Config::Layer::User);
    cfg.set("y", i64{3}, Config::Layer::System);

    auto layer_x = cfg.defined_in("x");
    ASSERT_TRUE(layer_x.has_value());
    ASSERT_EQ(static_cast<i32>(*layer_x), static_cast<i32>(Config::Layer::User));

    auto layer_y = cfg.defined_in("y");
    ASSERT_TRUE(layer_y.has_value());
    ASSERT_EQ(static_cast<i32>(*layer_y), static_cast<i32>(Config::Layer::System));

    auto layer_z = cfg.defined_in("z");
    ASSERT_TRUE(!layer_z.has_value());

    return true;
}

// ============================================================
// clear_layer() only clears one layer
// ============================================================

TEST(config_clear_layer) {
    Config cfg;
    cfg.set("a", i64{1}, Config::Layer::Defaults);
    cfg.set("b", i64{2}, Config::Layer::Project);

    cfg.clear_layer(Config::Layer::Project);

    ASSERT_TRUE(cfg.has("a"));
    ASSERT_TRUE(!cfg.has("b"));

    return true;
}

// ============================================================
// clear() clears everything
// ============================================================

TEST(config_clear_all) {
    Config cfg;
    cfg.set("a", i64{1}, Config::Layer::Defaults);
    cfg.set("b", i64{2}, Config::Layer::User);
    cfg.set("c", i64{3}, Config::Layer::Project);

    cfg.clear();

    ASSERT_TRUE(!cfg.has("a"));
    ASSERT_TRUE(!cfg.has("b"));
    ASSERT_TRUE(!cfg.has("c"));
    ASSERT_TRUE(cfg.keys().empty());

    return true;
}

// ============================================================
// save_file / load_file round-trip
// ============================================================

TEST(config_save_load_roundtrip) {
    const ScopedTempFile tmp_path("hola_config_roundtrip");

    // Build a config and save it
    {
        Config cfg;
        cfg.set("enabled", true);
        cfg.set("threads", i64{8});
        cfg.set("quality", 0.95);
        cfg.set("project", std::string("hola"));

        auto res = cfg.save_file(tmp_path.string());
        ASSERT_TRUE(res.ok());
    }

    // Load into a fresh config and verify
    {
        Config cfg;
        auto res = cfg.load_file(tmp_path.string(), Config::Layer::User);
        ASSERT_TRUE(res.ok());

        ASSERT_EQ(cfg.get_bool("enabled"), true);
        ASSERT_EQ(cfg.get_i64("threads"), i64{8});
        ASSERT_NEAR(cfg.get_f64("quality"), 0.95, 1e-9);
        ASSERT_EQ(cfg.get_string("project"), std::string("hola"));
    }

    return true;
}

TEST(config_load_file_flattens_nested_objects) {
    const ScopedTempFile tmp_path("hola_config_nested");
    const std::string json = R"({
        "runtime": {
            "restore_previous_session": false,
            "session": {
                "checkpoint_interval_ms": 1500
            }
        },
        "feature": {
            "timeline": {
                "ripple_edit": "enabled"
            }
        }
    })";

    {
        std::ofstream out(tmp_path.string(), std::ios::binary);
        out << json;
    }

    Config cfg;
    auto res = cfg.load_file(tmp_path.string(), Config::Layer::User);
    ASSERT_TRUE(res.ok());
    ASSERT_EQ(cfg.get_bool("runtime.restore_previous_session", true), false);
    ASSERT_EQ(cfg.get_i64("runtime.session.checkpoint_interval_ms", 0), i64{1500});
    ASSERT_EQ(cfg.get_string("feature.timeline.ripple_edit"), std::string("enabled"));

    return true;
}

TEST(config_load_file_skips_arrays_but_keeps_nested_scalars) {
    const ScopedTempFile tmp_path("hola_config_arrays");
    const std::string json = R"({
        "runtime": {
            "recent_projects": ["a.hola", "b.hola"],
            "autosave": {
                "enabled": true
            }
        }
    })";

    {
        std::ofstream out(tmp_path.string(), std::ios::binary);
        out << json;
    }

    Config cfg;
    auto res = cfg.load_file(tmp_path.string(), Config::Layer::User);
    ASSERT_TRUE(res.ok());
    ASSERT_TRUE(!cfg.has("runtime.recent_projects"));
    ASSERT_EQ(cfg.get_bool("runtime.autosave.enabled", false), true);

    return true;
}

TEST(config_save_file_writes_schema_version_and_values_object) {
    const ScopedTempFile tmp_path("hola_config_schema_save");

    Config cfg;
    cfg.set("runtime.session.checkpoint_interval_ms", i64{1500});
    cfg.set("runtime.restore_previous_session", false);

    const auto save = cfg.save_file(tmp_path.string());
    ASSERT_TRUE(save.ok());

    std::ifstream in(tmp_path.string(), std::ios::binary);
    ASSERT_TRUE(in.is_open());
    std::string saved_json((std::istreambuf_iterator<char>(in)),
                           std::istreambuf_iterator<char>());
    ASSERT_TRUE(saved_json.find("\"schema_version\":1") != std::string::npos);
    ASSERT_TRUE(saved_json.find("\"values\"") != std::string::npos);
    ASSERT_TRUE(saved_json.find("\"runtime\"") != std::string::npos);
    ASSERT_TRUE(saved_json.find("\"session\"") != std::string::npos);
    ASSERT_TRUE(saved_json.find("\"checkpoint_interval_ms\":1500") != std::string::npos);

    Config restored;
    const auto load = restored.load_file(tmp_path.string(), Config::Layer::User);
    ASSERT_TRUE(load.ok());
    ASSERT_EQ(restored.get_i64("runtime.session.checkpoint_interval_ms"), i64{1500});
    ASSERT_EQ(restored.get_bool("runtime.restore_previous_session", true), false);
    return true;
}

TEST(config_load_file_accepts_versioned_document) {
    const ScopedTempFile tmp_path("hola_config_schema_load");
    const std::string json = R"({
        "schema_version": 1,
        "values": {
            "runtime": {
                "keep_recent_projects": 24
            },
            "feature": {
                "timeline": {
                    "ripple_edit": "experimental"
                }
            }
        }
    })";

    {
        std::ofstream out(tmp_path.string(), std::ios::binary);
        out << json;
    }

    Config cfg;
    const auto load = cfg.load_file(tmp_path.string(), Config::Layer::User);
    ASSERT_TRUE(load.ok());
    ASSERT_EQ(cfg.get_i64("runtime.keep_recent_projects"), i64{24});
    ASSERT_EQ(cfg.get_string("feature.timeline.ripple_edit"), std::string("experimental"));
    return true;
}

TEST(config_load_file_rejects_unsupported_schema_and_preserves_layer) {
    const ScopedTempFile tmp_path("hola_config_future_schema");
    const std::string json = R"({
        "schema_version": 99,
        "values": {
            "runtime": {
                "threads": 16
            }
        }
    })";

    {
        std::ofstream out(tmp_path.string(), std::ios::binary);
        out << json;
    }

    Config cfg;
    cfg.set("runtime.threads", i64{4}, Config::Layer::User);
    cfg.set("runtime.project_only", std::string("alive"), Config::Layer::Project);

    const auto load = cfg.load_file(tmp_path.string(), Config::Layer::User);
    ASSERT_TRUE(!load.ok());
    ASSERT_EQ(load.error().code(), StatusCode::ParseError);
    ASSERT_EQ(cfg.get_i64("runtime.threads"), i64{4});
    ASSERT_EQ(cfg.get_string("runtime.project_only"), std::string("alive"));
    return true;
}

TEST(config_load_file_replaces_target_layer_but_preserves_other_layers) {
    const ScopedTempFile tmp_path("hola_config_replace_layer");
    const std::string json = R"({
        "runtime": {
            "threads": 12
        }
    })";

    {
        std::ofstream out(tmp_path.string(), std::ios::binary);
        out << json;
    }

    Config cfg;
    cfg.set("runtime.threads", i64{2}, Config::Layer::User);
    cfg.set("runtime.stale_key", true, Config::Layer::User);
    cfg.set("runtime.default_only", std::string("defaults"), Config::Layer::Defaults);
    cfg.set("runtime.project_only", std::string("project"), Config::Layer::Project);

    const auto load = cfg.load_file(tmp_path.string(), Config::Layer::User);
    ASSERT_TRUE(load.ok());

    ASSERT_EQ(cfg.get_i64("runtime.threads"), i64{12});
    ASSERT_TRUE(!cfg.has("runtime.stale_key"));
    ASSERT_EQ(cfg.get_string("runtime.default_only"), std::string("defaults"));
    ASSERT_EQ(cfg.get_string("runtime.project_only"), std::string("project"));
    const auto layer = cfg.defined_in("runtime.threads");
    ASSERT_TRUE(layer.has_value());
    ASSERT_EQ(static_cast<i32>(*layer), static_cast<i32>(Config::Layer::User));
    return true;
}

TEST(config_load_file_rejects_non_object_root) {
    const ScopedTempFile tmp_path("hola_config_non_object");

    {
        std::ofstream out(tmp_path.string(), std::ios::binary);
        out << R"(["bad", "root"])";
    }

    Config cfg;
    const auto load = cfg.load_file(tmp_path.string(), Config::Layer::User);
    ASSERT_TRUE(!load.ok());
    ASSERT_EQ(load.error().code(), StatusCode::ParseError);
    return true;
}

TEST(config_load_file_failure_preserves_existing_layer_state) {
    const ScopedTempFile tmp_path("hola_config_failure_preserve");

    {
        std::ofstream out(tmp_path.string(), std::ios::binary);
        out << R"({"runtime":{"threads":)";
    }

    Config cfg;
    cfg.set("runtime.threads", i64{4}, Config::Layer::User);
    cfg.set("runtime.keep_recent_projects", i64{16}, Config::Layer::User);

    const auto load = cfg.load_file(tmp_path.string(), Config::Layer::User);
    ASSERT_TRUE(!load.ok());
    ASSERT_EQ(load.error().code(), StatusCode::ParseError);
    ASSERT_EQ(cfg.get_i64("runtime.threads"), i64{4});
    ASSERT_EQ(cfg.get_i64("runtime.keep_recent_projects"), i64{16});
    return true;
}
