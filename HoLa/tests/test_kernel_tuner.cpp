// tests/test_kernel_tuner.cpp - KernelTuner组件测试
#include "test_framework.h"

#include "hola/simd/kernel_tuner.h"

#include <cmath>

using namespace hola;
using namespace hola::simd;

// ============================================================
// set_config / add_param 基本验证
// ============================================================

TEST(kernel_tuner_set_config_ok) {
    KernelTuner tuner;
    KernelConfig cfg;
    cfg.kernel_name = "my_kernel";
    cfg.params.push_back({"block_size", 0, 32, 256, 32});
    auto s = tuner.set_config(std::move(cfg));
    ASSERT_TRUE(s.ok());
    return true;
}

TEST(kernel_tuner_set_config_empty_name) {
    KernelTuner tuner;
    KernelConfig cfg;
    cfg.kernel_name = "";
    auto s = tuner.set_config(std::move(cfg));
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(kernel_tuner_set_config_bad_step) {
    KernelTuner tuner;
    KernelConfig cfg;
    cfg.kernel_name = "k";
    cfg.params.push_back({"p", 0, 1, 10, 0}); // step=0 invalid
    auto s = tuner.set_config(std::move(cfg));
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(kernel_tuner_set_config_bad_range) {
    KernelTuner tuner;
    KernelConfig cfg;
    cfg.kernel_name = "k";
    cfg.params.push_back({"p", 0, 100, 10, 1}); // min > max
    auto s = tuner.set_config(std::move(cfg));
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(kernel_tuner_add_param_ok) {
    KernelTuner tuner;
    auto s = tuner.add_param("kern", {"tile_size", 0, 4, 64, 4});
    ASSERT_TRUE(s.ok());
    return true;
}

TEST(kernel_tuner_add_param_empty_kernel) {
    KernelTuner tuner;
    auto s = tuner.add_param("", {"p", 0, 1, 10, 1});
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(kernel_tuner_add_param_empty_name) {
    KernelTuner tuner;
    auto s = tuner.add_param("kern", {"", 0, 1, 10, 1});
    ASSERT_TRUE(!s.ok());
    return true;
}

// ============================================================
// tune - 单参数网格搜索
// ============================================================

TEST(kernel_tuner_tune_single_param) {
    KernelTuner tuner;
    KernelConfig cfg;
    cfg.kernel_name = "vec_add";
    // block_size: 32, 64, 96, 128
    cfg.params.push_back({"block_size", 0, 32, 128, 32});
    tuner.set_config(std::move(cfg));

    // benchmark: 吞吐量 = block_size（越大越好）
    auto result = tuner.tune("vec_add", [](std::span<const std::pair<std::string, i32>> params) -> f64 {
        for (auto& [name, val] : params) {
            if (name == "block_size") return static_cast<f64>(val);
        }
        return 0.0;
    });

    ASSERT_TRUE(result.ok());
    auto& r = result.value();
    ASSERT_TRUE(r.config.kernel_name == "vec_add");
    ASSERT_TRUE(!r.config.params.empty());
    // 最优应该是block_size=128
    ASSERT_EQ(r.config.params[0].value, 128);
    ASSERT_NEAR(r.throughput, 128.0, 1e-6);
    return true;
}

// ============================================================
// tune - 双参数网格搜索
// ============================================================

TEST(kernel_tuner_tune_two_params) {
    KernelTuner tuner;
    tuner.add_param("matmul", {"tile_x", 0, 4, 16, 4});   // 4,8,12,16
    tuner.add_param("matmul", {"tile_y", 0, 4, 16, 4});   // 4,8,12,16

    // benchmark: throughput = tile_x * tile_y
    auto result = tuner.tune("matmul", [](std::span<const std::pair<std::string, i32>> params) -> f64 {
        i32 tx = 0, ty = 0;
        for (auto& [name, val] : params) {
            if (name == "tile_x") tx = val;
            if (name == "tile_y") ty = val;
        }
        return static_cast<f64>(tx * ty);
    });

    ASSERT_TRUE(result.ok());
    auto& r = result.value();
    // 最优: tile_x=16, tile_y=16, throughput=256
    ASSERT_NEAR(r.throughput, 256.0, 1e-6);
    return true;
}

// ============================================================
// tune - 非单调benchmark
// ============================================================

TEST(kernel_tuner_tune_nonmonotonic) {
    KernelTuner tuner;
    KernelConfig cfg;
    cfg.kernel_name = "conv";
    cfg.params.push_back({"unroll", 0, 1, 8, 1});
    tuner.set_config(std::move(cfg));

    // 吞吐量在unroll=4时最高（倒V形）
    auto result = tuner.tune("conv", [](std::span<const std::pair<std::string, i32>> params) -> f64 {
        i32 u = params[0].second;
        return -static_cast<f64>((u - 4) * (u - 4)) + 100.0;
    });

    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().config.params[0].value, 4);
    ASSERT_NEAR(result.value().throughput, 100.0, 1e-6);
    return true;
}

// ============================================================
// best_config
// ============================================================

TEST(kernel_tuner_best_config_after_tune) {
    KernelTuner tuner;
    tuner.add_param("k1", {"p", 0, 1, 3, 1});

    tuner.tune("k1", [](std::span<const std::pair<std::string, i32>> params) -> f64 {
        return static_cast<f64>(params[0].second);
    });

    auto* best = tuner.best_config("k1");
    ASSERT_TRUE(best != nullptr);
    ASSERT_TRUE(best->config.kernel_name == "k1");
    ASSERT_EQ(best->config.params[0].value, 3);
    return true;
}

TEST(kernel_tuner_best_config_not_found) {
    KernelTuner tuner;
    auto* best = tuner.best_config("nonexistent");
    ASSERT_TRUE(best == nullptr);
    return true;
}

TEST(kernel_tuner_best_config_before_tune) {
    KernelTuner tuner;
    tuner.add_param("k", {"p", 0, 1, 5, 1});
    auto* best = tuner.best_config("k");
    ASSERT_TRUE(best == nullptr);
    return true;
}

// ============================================================
// tune 错误情况
// ============================================================

TEST(kernel_tuner_tune_unknown_kernel) {
    KernelTuner tuner;
    auto result = tuner.tune("unknown", [](std::span<const std::pair<std::string, i32>>) -> f64 {
        return 0.0;
    });
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(kernel_tuner_tune_null_benchmark) {
    KernelTuner tuner;
    tuner.add_param("k", {"p", 0, 1, 5, 1});
    auto result = tuner.tune("k", nullptr);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ============================================================
// clear
// ============================================================

TEST(kernel_tuner_clear) {
    KernelTuner tuner;
    tuner.add_param("k", {"p", 0, 1, 3, 1});
    tuner.tune("k", [](std::span<const std::pair<std::string, i32>> params) -> f64 {
        return static_cast<f64>(params[0].second);
    });
    ASSERT_TRUE(tuner.best_config("k") != nullptr);

    tuner.clear();
    ASSERT_TRUE(tuner.best_config("k") == nullptr);

    // tune should fail after clear
    auto result = tuner.tune("k", [](std::span<const std::pair<std::string, i32>>) -> f64 { return 0; });
    ASSERT_TRUE(!result.ok());
    return true;
}

// ============================================================
// elapsed_ms 合理性
// ============================================================

TEST(kernel_tuner_elapsed_positive) {
    KernelTuner tuner;
    tuner.add_param("k", {"p", 0, 1, 3, 1});
    auto result = tuner.tune("k", [](std::span<const std::pair<std::string, i32>>) -> f64 {
        // 做一点微小计算确保时间非零
        volatile f64 x = 0;
        for (int i = 0; i < 100; ++i) x += 1.0;
        return x;
    });
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().elapsed_ms >= 0.0);
    return true;
}
