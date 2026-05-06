// tests/test_feature_flags.cpp
#include "test_framework.h"

#include "hola/core/feature_flags.h"
#include "hola/core/config.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#include <vector>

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

// 每个测试前清空单例状态的辅助函数
static void reset_flags() {
    FeatureFlags::instance().clear();
}

// ============================================================
// 注册特性并查询状态
// ============================================================

TEST(feature_flags_register_and_query) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "timeline.ripple_edit";
    info.description = "Enable ripple editing on timeline";
    info.default_state = FeatureState::Enabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "timeline";

    auto st = ff.register_feature(info);
    ASSERT_TRUE(st.ok());

    ASSERT_EQ(ff.get_state("timeline.ripple_edit"), FeatureState::Enabled);
    ASSERT_EQ(ff.size(), u32{1});

    return true;
}

// ============================================================
// 默认状态生效
// ============================================================

TEST(feature_flags_default_state) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "render.gpu_accel";
    info.description = "GPU acceleration for rendering";
    info.default_state = FeatureState::Disabled;
    info.since_version = SemanticVersion{0, 2, 0};
    info.owner = "render";

    auto st = ff.register_feature(info);
    ASSERT_TRUE(st.ok());

    // 默认 Disabled
    ASSERT_EQ(ff.get_state("render.gpu_accel"), FeatureState::Disabled);
    ASSERT_TRUE(!ff.is_enabled("render.gpu_accel"));

    return true;
}

// ============================================================
// 用户覆盖优先于默认
// ============================================================

TEST(feature_flags_override_priority) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "audio.spatial";
    info.description = "Spatial audio processing";
    info.default_state = FeatureState::Disabled;
    info.since_version = SemanticVersion{0, 3, 0};
    info.owner = "audio";

    ff.register_feature(info);
    ASSERT_TRUE(!ff.is_enabled("audio.spatial"));

    auto st = ff.set_override("audio.spatial", FeatureState::Enabled);
    ASSERT_TRUE(st.ok());
    ASSERT_TRUE(ff.is_enabled("audio.spatial"));
    ASSERT_EQ(ff.get_state("audio.spatial"), FeatureState::Enabled);

    // 确认 is_overridden 标记
    const auto* fi = ff.get_info("audio.spatial");
    ASSERT_TRUE(fi != nullptr);
    ASSERT_TRUE(fi->is_overridden);

    return true;
}

// ============================================================
// 清除覆盖后恢复默认
// ============================================================

TEST(feature_flags_clear_override_restores_default) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "color.hdr";
    info.description = "HDR color pipeline";
    info.default_state = FeatureState::Disabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "color";

    ff.register_feature(info);
    ff.set_override("color.hdr", FeatureState::Enabled);
    ASSERT_TRUE(ff.is_enabled("color.hdr"));

    auto st = ff.clear_override("color.hdr");
    ASSERT_TRUE(st.ok());
    ASSERT_TRUE(!ff.is_enabled("color.hdr"));
    ASSERT_EQ(ff.get_state("color.hdr"), FeatureState::Disabled);

    const auto* fi = ff.get_info("color.hdr");
    ASSERT_TRUE(fi != nullptr);
    ASSERT_TRUE(!fi->is_overridden);

    return true;
}

// ============================================================
// 重复注册失败
// ============================================================

TEST(feature_flags_duplicate_register_fails) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "core.undo";
    info.description = "Undo system";
    info.default_state = FeatureState::Enabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "core";

    auto st1 = ff.register_feature(info);
    ASSERT_TRUE(st1.ok());

    auto st2 = ff.register_feature(info);
    ASSERT_TRUE(!st2.ok());
    ASSERT_EQ(st2.code(), StatusCode::AlreadyExists);

    return true;
}

// ============================================================
// 查询未注册特性
// ============================================================

TEST(feature_flags_query_unregistered) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    ASSERT_TRUE(!ff.is_enabled("nonexistent.feature"));
    ASSERT_TRUE(!ff.is_experimental("nonexistent.feature"));
    ASSERT_EQ(ff.get_state("nonexistent.feature"), FeatureState::Disabled);
    ASSERT_TRUE(ff.get_info("nonexistent.feature") == nullptr);

    // set_override 对未注册特性应返回 NotFound
    auto st = ff.set_override("nonexistent.feature", FeatureState::Enabled);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::NotFound);

    // clear_override 同理
    auto st2 = ff.clear_override("nonexistent.feature");
    ASSERT_TRUE(!st2.ok());
    ASSERT_EQ(st2.code(), StatusCode::NotFound);

    return true;
}

// ============================================================
// is_enabled 对 Enabled/Experimental 返回 true，Disabled 返回 false
// ============================================================

TEST(feature_flags_is_enabled_semantics) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo f_disabled;
    f_disabled.name = "test.disabled";
    f_disabled.description = "disabled feature";
    f_disabled.default_state = FeatureState::Disabled;
    f_disabled.since_version = SemanticVersion{0, 1, 0};
    f_disabled.owner = "test";

    FeatureInfo f_enabled;
    f_enabled.name = "test.enabled";
    f_enabled.description = "enabled feature";
    f_enabled.default_state = FeatureState::Enabled;
    f_enabled.since_version = SemanticVersion{0, 1, 0};
    f_enabled.owner = "test";

    FeatureInfo f_experimental;
    f_experimental.name = "test.experimental";
    f_experimental.description = "experimental feature";
    f_experimental.default_state = FeatureState::Experimental;
    f_experimental.since_version = SemanticVersion{0, 1, 0};
    f_experimental.owner = "test";

    ff.register_feature(f_disabled);
    ff.register_feature(f_enabled);
    ff.register_feature(f_experimental);

    ASSERT_TRUE(!ff.is_enabled("test.disabled"));
    ASSERT_TRUE(ff.is_enabled("test.enabled"));
    ASSERT_TRUE(ff.is_enabled("test.experimental"));

    return true;
}

// ============================================================
// is_experimental 仅对 Experimental 返回 true
// ============================================================

TEST(feature_flags_is_experimental_semantics) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo f_disabled;
    f_disabled.name = "exp.disabled";
    f_disabled.description = "d";
    f_disabled.default_state = FeatureState::Disabled;
    f_disabled.since_version = SemanticVersion{0, 1, 0};
    f_disabled.owner = "test";

    FeatureInfo f_enabled;
    f_enabled.name = "exp.enabled";
    f_enabled.description = "e";
    f_enabled.default_state = FeatureState::Enabled;
    f_enabled.since_version = SemanticVersion{0, 1, 0};
    f_enabled.owner = "test";

    FeatureInfo f_experimental;
    f_experimental.name = "exp.experimental";
    f_experimental.description = "x";
    f_experimental.default_state = FeatureState::Experimental;
    f_experimental.since_version = SemanticVersion{0, 1, 0};
    f_experimental.owner = "test";

    ff.register_feature(f_disabled);
    ff.register_feature(f_enabled);
    ff.register_feature(f_experimental);

    ASSERT_TRUE(!ff.is_experimental("exp.disabled"));
    ASSERT_TRUE(!ff.is_experimental("exp.enabled"));
    ASSERT_TRUE(ff.is_experimental("exp.experimental"));

    return true;
}

// ============================================================
// enumerate 列出所有特性
// ============================================================

TEST(feature_flags_enumerate) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo a;
    a.name = "aaa.feature";
    a.description = "a";
    a.default_state = FeatureState::Enabled;
    a.since_version = SemanticVersion{0, 1, 0};
    a.owner = "a";

    FeatureInfo b;
    b.name = "bbb.feature";
    b.description = "b";
    b.default_state = FeatureState::Disabled;
    b.since_version = SemanticVersion{0, 2, 0};
    b.owner = "b";

    FeatureInfo c;
    c.name = "ccc.feature";
    c.description = "c";
    c.default_state = FeatureState::Experimental;
    c.since_version = SemanticVersion{0, 3, 0};
    c.owner = "c";

    ff.register_feature(a);
    ff.register_feature(b);
    ff.register_feature(c);

    auto list = ff.enumerate();
    ASSERT_EQ(static_cast<u32>(list.size()), u32{3});

    // enumerate 按名称排序
    ASSERT_EQ(list[0]->name, std::string("aaa.feature"));
    ASSERT_EQ(list[1]->name, std::string("bbb.feature"));
    ASSERT_EQ(list[2]->name, std::string("ccc.feature"));

    return true;
}

// ============================================================
// load_overrides / save_overrides 与 Config 交互
// ============================================================

TEST(feature_flags_config_roundtrip) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo f1;
    f1.name = "cfg.alpha";
    f1.description = "alpha feature";
    f1.default_state = FeatureState::Disabled;
    f1.since_version = SemanticVersion{0, 1, 0};
    f1.owner = "cfg";

    FeatureInfo f2;
    f2.name = "cfg.beta";
    f2.description = "beta feature";
    f2.default_state = FeatureState::Enabled;
    f2.since_version = SemanticVersion{0, 1, 0};
    f2.owner = "cfg";

    FeatureInfo f3;
    f3.name = "cfg.gamma";
    f3.description = "gamma experimental";
    f3.default_state = FeatureState::Experimental;
    f3.since_version = SemanticVersion{0, 1, 0};
    f3.owner = "cfg";

    ff.register_feature(f1);
    ff.register_feature(f2);
    ff.register_feature(f3);

    // 通过 Config 覆盖: 开启 alpha，关闭 beta
    Config cfg;
    cfg.set("feature.cfg.alpha", true);
    cfg.set("feature.cfg.beta", false);
    // gamma 不在 config 中，不受影响

    auto st = ff.load_overrides(cfg);
    ASSERT_TRUE(st.ok());

    ASSERT_TRUE(ff.is_enabled("cfg.alpha"));
    ASSERT_EQ(ff.get_state("cfg.alpha"), FeatureState::Enabled);
    ASSERT_TRUE(!ff.is_enabled("cfg.beta"));
    ASSERT_EQ(ff.get_state("cfg.beta"), FeatureState::Disabled);
    // gamma 保持默认 Experimental
    ASSERT_TRUE(ff.is_experimental("cfg.gamma"));

    // save_overrides 到新 Config
    Config cfg2;
    auto st2 = ff.save_overrides(cfg2);
    ASSERT_TRUE(st2.ok());

    // alpha 和 beta 被覆盖过，应该保存
    ASSERT_TRUE(cfg2.has("feature.cfg.alpha"));
    ASSERT_TRUE(cfg2.has("feature.cfg.beta"));
    ASSERT_EQ(cfg2.get_string("feature.cfg.alpha"), std::string("enabled"));
    ASSERT_EQ(cfg2.get_string("feature.cfg.beta"), std::string("disabled"));
    // gamma 未被覆盖，不应保存
    ASSERT_TRUE(!cfg2.has("feature.cfg.gamma"));

    return true;
}

// ============================================================
// load_overrides 对 Experimental 默认特性保持 Experimental 状态
// ============================================================

TEST(feature_flags_load_override_experimental) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo f;
    f.name = "exp.load";
    f.description = "experimental load test";
    f.default_state = FeatureState::Experimental;
    f.since_version = SemanticVersion{0, 1, 0};
    f.owner = "test";

    ff.register_feature(f);

    Config cfg;
    cfg.set("feature.exp.load", true);

    auto st = ff.load_overrides(cfg);
    ASSERT_TRUE(st.ok());

    // 开启时保持 Experimental 而非变成 Enabled
    ASSERT_EQ(ff.get_state("exp.load"), FeatureState::Experimental);
    ASSERT_TRUE(ff.is_experimental("exp.load"));
    ASSERT_TRUE(ff.is_enabled("exp.load"));

    return true;
}

// ============================================================
// 线程安全：并发读取
// ============================================================

TEST(feature_flags_preserve_explicit_experimental_override_roundtrip) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "exp.roundtrip";
    info.description = "explicit experimental override";
    info.default_state = FeatureState::Disabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "test";

    ff.register_feature(info);
    auto st = ff.set_override("exp.roundtrip", FeatureState::Experimental);
    ASSERT_TRUE(st.ok());
    ASSERT_TRUE(ff.is_experimental("exp.roundtrip"));

    Config cfg;
    auto save_status = ff.save_overrides(cfg);
    ASSERT_TRUE(save_status.ok());
    ASSERT_EQ(cfg.get_string("feature.exp.roundtrip"), std::string("experimental"));

    reset_flags();
    ff.register_feature(info);
    auto load_status = ff.load_overrides(cfg);
    ASSERT_TRUE(load_status.ok());
    ASSERT_EQ(ff.get_state("exp.roundtrip"), FeatureState::Experimental);
    ASSERT_TRUE(ff.is_experimental("exp.roundtrip"));

    return true;
}

TEST(feature_flags_load_overrides_clears_stale_state) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "stale.override";
    info.description = "stale override reset";
    info.default_state = FeatureState::Disabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "test";

    ff.register_feature(info);

    Config cfg_with_override;
    cfg_with_override.set("feature.stale.override", true);
    ASSERT_TRUE(ff.load_overrides(cfg_with_override).ok());
    ASSERT_EQ(ff.get_state("stale.override"), FeatureState::Enabled);

    Config empty_cfg;
    ASSERT_TRUE(ff.load_overrides(empty_cfg).ok());
    ASSERT_EQ(ff.get_state("stale.override"), FeatureState::Disabled);

    const auto* loaded_info = ff.get_info("stale.override");
    ASSERT_TRUE(loaded_info != nullptr);
    ASSERT_TRUE(!loaded_info->is_overridden);
    return true;
}

TEST(feature_flags_load_overrides_accepts_string_states) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo enabled;
    enabled.name = "string.enabled";
    enabled.description = "string enabled";
    enabled.default_state = FeatureState::Disabled;
    enabled.since_version = SemanticVersion{0, 1, 0};
    enabled.owner = "test";

    FeatureInfo experimental;
    experimental.name = "string.experimental";
    experimental.description = "string experimental";
    experimental.default_state = FeatureState::Disabled;
    experimental.since_version = SemanticVersion{0, 1, 0};
    experimental.owner = "test";

    ff.register_feature(enabled);
    ff.register_feature(experimental);

    Config cfg;
    cfg.set("feature.string.enabled", std::string("enabled"));
    cfg.set("feature.string.experimental", std::string("experimental"));

    auto st = ff.load_overrides(cfg);
    ASSERT_TRUE(st.ok());
    ASSERT_EQ(ff.get_state("string.enabled"), FeatureState::Enabled);
    ASSERT_EQ(ff.get_state("string.experimental"), FeatureState::Experimental);
    return true;
}

TEST(feature_flags_save_overrides_removes_stale_config_keys) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "cleanup.test";
    info.description = "cleanup";
    info.default_state = FeatureState::Disabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "test";

    ff.register_feature(info);

    Config cfg;
    cfg.set("feature.cleanup.test", std::string("enabled"));
    ASSERT_TRUE(cfg.has("feature.cleanup.test"));

    auto save_default = ff.save_overrides(cfg);
    ASSERT_TRUE(save_default.ok());
    ASSERT_TRUE(!cfg.has("feature.cleanup.test"));

    ASSERT_TRUE(ff.set_override("cleanup.test", FeatureState::Enabled).ok());
    auto save_override = ff.save_overrides(cfg);
    ASSERT_TRUE(save_override.ok());
    ASSERT_EQ(cfg.get_string("feature.cleanup.test"), std::string("enabled"));

    ASSERT_TRUE(ff.clear_override("cleanup.test").ok());
    auto save_cleared = ff.save_overrides(cfg);
    ASSERT_TRUE(save_cleared.ok());
    ASSERT_TRUE(!cfg.has("feature.cleanup.test"));
    return true;
}

TEST(feature_flags_load_overrides_rejects_invalid_string_state) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "bad.state";
    info.description = "bad state";
    info.default_state = FeatureState::Disabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "test";

    ff.register_feature(info);

    Config cfg;
    cfg.set("feature.bad.state", std::string("surprise"));
    auto st = ff.load_overrides(cfg);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::ParseError);
    return true;
}

TEST(feature_flags_load_overrides_rejects_numeric_values) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "bad.numeric";
    info.description = "bad numeric";
    info.default_state = FeatureState::Disabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "test";

    ff.register_feature(info);

    Config cfg;
    cfg.set("feature.bad.numeric", i64{1});
    const auto st = ff.load_overrides(cfg);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);
    ASSERT_EQ(ff.get_state("bad.numeric"), FeatureState::Disabled);
    return true;
}

TEST(feature_flags_load_overrides_is_atomic_on_invalid_input) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo good;
    good.name = "atomic.good";
    good.description = "good";
    good.default_state = FeatureState::Disabled;
    good.since_version = SemanticVersion{0, 1, 0};
    good.owner = "test";

    FeatureInfo bad;
    bad.name = "atomic.bad";
    bad.description = "bad";
    bad.default_state = FeatureState::Disabled;
    bad.since_version = SemanticVersion{0, 1, 0};
    bad.owner = "test";

    ff.register_feature(good);
    ff.register_feature(bad);
    ASSERT_TRUE(ff.set_override("atomic.good", FeatureState::Enabled).ok());
    ASSERT_TRUE(ff.set_override("atomic.bad", FeatureState::Experimental).ok());

    Config cfg;
    cfg.set("feature.atomic.good", std::string("disabled"));
    cfg.set("feature.atomic.bad", std::string("surprise"));

    const auto load = ff.load_overrides(cfg);
    ASSERT_TRUE(!load.ok());
    ASSERT_EQ(load.code(), StatusCode::ParseError);
    ASSERT_EQ(ff.get_state("atomic.good"), FeatureState::Enabled);
    ASSERT_EQ(ff.get_state("atomic.bad"), FeatureState::Experimental);
    ASSERT_TRUE(ff.get_info("atomic.good")->is_overridden);
    ASSERT_TRUE(ff.get_info("atomic.bad")->is_overridden);
    return true;
}

TEST(feature_flags_save_overrides_writes_project_layer) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "layer.write_target";
    info.description = "write target";
    info.default_state = FeatureState::Disabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "test";

    ff.register_feature(info);
    ASSERT_TRUE(ff.set_override("layer.write_target", FeatureState::Enabled).ok());

    Config cfg;
    const auto save = ff.save_overrides(cfg);
    ASSERT_TRUE(save.ok());
    const auto layer = cfg.defined_in("feature.layer.write_target");
    ASSERT_TRUE(layer.has_value());
    ASSERT_EQ(static_cast<i32>(*layer), static_cast<i32>(Config::Layer::Project));
    ASSERT_EQ(cfg.get_string("feature.layer.write_target"), std::string("enabled"));
    return true;
}

TEST(feature_flags_roundtrip_through_config_file) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo alpha;
    alpha.name = "file.alpha";
    alpha.description = "alpha";
    alpha.default_state = FeatureState::Disabled;
    alpha.since_version = SemanticVersion{0, 1, 0};
    alpha.owner = "test";

    FeatureInfo experimental;
    experimental.name = "file.experimental";
    experimental.description = "experimental";
    experimental.default_state = FeatureState::Disabled;
    experimental.since_version = SemanticVersion{0, 1, 0};
    experimental.owner = "test";

    FeatureInfo untouched;
    untouched.name = "file.untouched";
    untouched.description = "untouched";
    untouched.default_state = FeatureState::Enabled;
    untouched.since_version = SemanticVersion{0, 1, 0};
    untouched.owner = "test";

    ff.register_feature(alpha);
    ff.register_feature(experimental);
    ff.register_feature(untouched);

    ASSERT_TRUE(ff.set_override("file.alpha", FeatureState::Enabled).ok());
    ASSERT_TRUE(ff.set_override("file.experimental", FeatureState::Experimental).ok());

    Config saved_cfg;
    ASSERT_TRUE(ff.save_overrides(saved_cfg).ok());
    ASSERT_TRUE(!saved_cfg.has("feature.file.untouched"));

    const ScopedTempFile tmp_path("hola_feature_flags_roundtrip");
    ASSERT_TRUE(saved_cfg.save_file(tmp_path.string()).ok());

    std::ifstream in(tmp_path.string(), std::ios::binary);
    ASSERT_TRUE(in.is_open());
    std::string json((std::istreambuf_iterator<char>(in)),
                     std::istreambuf_iterator<char>());
    ASSERT_TRUE(json.find("\"schema_version\":1") != std::string::npos);
    ASSERT_TRUE(json.find("\"values\"") != std::string::npos);
    ASSERT_TRUE(json.find("\"alpha\":\"enabled\"") != std::string::npos);
    ASSERT_TRUE(json.find("\"experimental\":\"experimental\"") != std::string::npos);
    ASSERT_TRUE(json.find("untouched") == std::string::npos);

    Config loaded_cfg;
    ASSERT_TRUE(loaded_cfg.load_file(tmp_path.string(), Config::Layer::User).ok());
    ASSERT_EQ(loaded_cfg.get_string("feature.file.alpha"), std::string("enabled"));
    ASSERT_EQ(loaded_cfg.get_string("feature.file.experimental"), std::string("experimental"));
    ASSERT_TRUE(!loaded_cfg.has("feature.file.untouched"));

    reset_flags();
    ff.register_feature(alpha);
    ff.register_feature(experimental);
    ff.register_feature(untouched);
    ASSERT_TRUE(ff.load_overrides(loaded_cfg).ok());
    ASSERT_EQ(ff.get_state("file.alpha"), FeatureState::Enabled);
    ASSERT_EQ(ff.get_state("file.experimental"), FeatureState::Experimental);
    ASSERT_EQ(ff.get_state("file.untouched"), FeatureState::Enabled);
    ASSERT_TRUE(ff.get_info("file.alpha")->is_overridden);
    ASSERT_TRUE(ff.get_info("file.experimental")->is_overridden);
    ASSERT_TRUE(!ff.get_info("file.untouched")->is_overridden);
    return true;
}

TEST(feature_flags_concurrent_reads) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "thread.safe";
    info.description = "thread safety test";
    info.default_state = FeatureState::Enabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "core";

    ff.register_feature(info);

    constexpr i32 num_threads = 8;
    constexpr i32 iterations = 10000;
    std::vector<std::thread> threads;
    std::atomic<i32> success_count{0};

    for (i32 t = 0; t < num_threads; ++t) {
        threads.emplace_back([&]() {
            for (i32 i = 0; i < iterations; ++i) {
                if (ff.is_enabled("thread.safe")) {
                    success_count.fetch_add(1, std::memory_order_relaxed);
                }
            }
        });
    }

    for (auto& th : threads) {
        th.join();
    }

    ASSERT_EQ(success_count.load(), i32{num_threads * iterations});

    return true;
}

// ============================================================
// clear 清空所有注册
// ============================================================

TEST(feature_flags_clear) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "clear.test";
    info.description = "clear test";
    info.default_state = FeatureState::Enabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "test";

    ff.register_feature(info);
    ASSERT_EQ(ff.size(), u32{1});
    ASSERT_TRUE(ff.is_enabled("clear.test"));

    ff.clear();
    ASSERT_EQ(ff.size(), u32{0});
    ASSERT_TRUE(!ff.is_enabled("clear.test"));
    ASSERT_TRUE(ff.get_info("clear.test") == nullptr);
    ASSERT_TRUE(ff.enumerate().empty());

    return true;
}

// ============================================================
// HOLA_FEATURE_ENABLED 宏
// ============================================================

TEST(feature_flags_macro) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "macro.test";
    info.description = "macro test";
    info.default_state = FeatureState::Enabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "test";

    ff.register_feature(info);

    ASSERT_TRUE(HOLA_FEATURE_ENABLED("macro.test"));
    ASSERT_TRUE(!HOLA_FEATURE_ENABLED("macro.nonexistent"));

    return true;
}

// ============================================================
// 注册空名称失败
// ============================================================

TEST(feature_flags_empty_name_fails) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "";
    info.description = "empty name";
    info.default_state = FeatureState::Enabled;
    info.since_version = SemanticVersion{0, 1, 0};
    info.owner = "test";

    auto st = ff.register_feature(info);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);

    return true;
}

// ============================================================
// get_info 返回正确的完整信息
// ============================================================

TEST(feature_flags_get_info_complete) {
    reset_flags();
    auto& ff = FeatureFlags::instance();

    FeatureInfo info;
    info.name = "info.complete";
    info.description = "complete info test";
    info.default_state = FeatureState::Experimental;
    info.since_version = SemanticVersion{1, 2, 3};
    info.owner = "timeline";

    ff.register_feature(info);

    const auto* fi = ff.get_info("info.complete");
    ASSERT_TRUE(fi != nullptr);
    ASSERT_EQ(fi->name, std::string("info.complete"));
    ASSERT_EQ(fi->description, std::string("complete info test"));
    ASSERT_EQ(fi->state, FeatureState::Experimental);
    ASSERT_EQ(fi->default_state, FeatureState::Experimental);
    ASSERT_EQ(fi->since_version, (SemanticVersion{1, 2, 3}));
    ASSERT_EQ(fi->owner, std::string("timeline"));
    ASSERT_TRUE(!fi->is_overridden);

    return true;
}
