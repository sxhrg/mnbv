// tests/test_cpu_detect.cpp - cpu_detect组件测试
#include "test_framework.h"

#include "hola/simd/cpu_detect.h"

#include <cstring>

using namespace hola;
using namespace hola::simd;

// ============================================================
// detect_cpu_info 返回有效信息
// ============================================================

TEST(cpu_detect_returns_valid_info) {
    const auto& info = detect_cpu_info();
    ASSERT_TRUE(!info.vendor.empty());
    ASSERT_TRUE(!info.brand.empty());
    ASSERT_TRUE(info.logical_cores > 0);
    ASSERT_TRUE(info.physical_cores > 0);
    ASSERT_TRUE(info.cache_line_size > 0);
    return true;
}

TEST(cpu_detect_vendor_known) {
    const auto& info = detect_cpu_info();
    // x86-64上应该是Intel或AMD
#if defined(_M_X64) || defined(__x86_64__)
    bool known = (info.vendor == "GenuineIntel" || info.vendor == "AuthenticAMD");
    ASSERT_TRUE(known);
#endif
    return true;
}

TEST(cpu_detect_family_model_valid) {
    const auto& info = detect_cpu_info();
#if defined(_M_X64) || defined(__x86_64__)
    ASSERT_TRUE(info.family > 0);
    ASSERT_TRUE(info.model >= 0);
    ASSERT_TRUE(info.stepping >= 0);
#endif
    return true;
}

TEST(cpu_detect_features_nonempty) {
    const auto& info = detect_cpu_info();
#if defined(_M_X64) || defined(__x86_64__)
    // 任何现代x86-64至少有SSE2
    ASSERT_TRUE(!info.features.empty());
#endif
    return true;
}

TEST(cpu_detect_cached_same_pointer) {
    const auto& a = detect_cpu_info();
    const auto& b = detect_cpu_info();
    ASSERT_TRUE(&a == &b);
    return true;
}

// ============================================================
// has_feature
// ============================================================

TEST(cpu_detect_has_feature_sse2) {
#if defined(_M_X64) || defined(__x86_64__)
    ASSERT_TRUE(has_feature(CpuFeature::SSE2));
#endif
    return true;
}

TEST(cpu_detect_has_feature_matches_info) {
    const auto& info = detect_cpu_info();
    // has_feature应该和CpuInfo::has一致
    for (auto f : info.features) {
        ASSERT_TRUE(has_feature(f));
    }
    return true;
}

TEST(cpu_detect_cpuinfo_has_method) {
    const auto& info = detect_cpu_info();
#if defined(_M_X64) || defined(__x86_64__)
    ASSERT_TRUE(info.has(CpuFeature::SSE2));
#endif
    return true;
}

// ============================================================
// best_simd_level
// ============================================================

TEST(cpu_detect_best_simd_level_valid) {
    CpuFeature best = best_simd_level();
    // 至少是SSE2
#if defined(_M_X64) || defined(__x86_64__)
    ASSERT_TRUE(static_cast<i32>(best) >= static_cast<i32>(CpuFeature::SSE2));
#endif
    return true;
}

TEST(cpu_detect_best_simd_level_is_supported) {
    CpuFeature best = best_simd_level();
    ASSERT_TRUE(has_feature(best));
    return true;
}

// ============================================================
// cpu_feature_name
// ============================================================

TEST(cpu_detect_feature_name_sse2) {
    ASSERT_TRUE(std::strcmp(cpu_feature_name(CpuFeature::SSE2), "SSE2") == 0);
    return true;
}

TEST(cpu_detect_feature_name_avx2) {
    ASSERT_TRUE(std::strcmp(cpu_feature_name(CpuFeature::AVX2), "AVX2") == 0);
    return true;
}

TEST(cpu_detect_feature_name_avx512f) {
    ASSERT_TRUE(std::strcmp(cpu_feature_name(CpuFeature::AVX512F), "AVX512F") == 0);
    return true;
}

TEST(cpu_detect_feature_name_aes_ni) {
    ASSERT_TRUE(std::strcmp(cpu_feature_name(CpuFeature::AES_NI), "AES-NI") == 0);
    return true;
}
