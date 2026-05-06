// tests/test_simd.cpp - SIMD library tests
#include "test_framework.h"

#include "hola/simd/cpu_info.h"
#include "hola/simd/dispatch.h"
#include "hola/simd/batch_ops.h"

#include <cmath>
#include <cstring>
#include <vector>

using namespace hola;
using namespace hola::simd;

// ============================================================
// CpuInfo tests
// ============================================================

TEST(simd_cpu_detect_returns_valid) {
    const auto& cpu = detect_cpu();
    ASSERT_TRUE(cpu.logical_cores > 0);
    ASSERT_TRUE(!cpu.vendor.empty());
    return true;
}

TEST(simd_cpu_has_sse2_on_x86) {
    // Any modern x86-64 CPU must have SSE2
#if defined(_M_X64) || defined(__x86_64__)
    ASSERT_TRUE(has_sse2());
#endif
    return true;
}

TEST(simd_cpu_summary_nonempty) {
    std::string s = cpu_summary();
    ASSERT_TRUE(!s.empty());
    ASSERT_TRUE(s.find("CPU:") != std::string::npos);
    return true;
}

TEST(simd_cpu_cache_line_positive) {
    const auto& cpu = detect_cpu();
    ASSERT_TRUE(cpu.cache_line_size > 0);
    return true;
}

// ============================================================
// Dispatch tests
// ============================================================

TEST(simd_dispatch_best_available_valid) {
    IsaLevel level = best_available();
    ASSERT_TRUE(static_cast<int>(level) >= 0);
    ASSERT_TRUE(static_cast<int>(level) <= 4);
    return true;
}

TEST(simd_dispatch_isa_name) {
    ASSERT_TRUE(std::strcmp(isa_name(IsaLevel::Scalar), "Scalar") == 0);
    ASSERT_TRUE(std::strcmp(isa_name(IsaLevel::SSE2), "SSE2") == 0);
    ASSERT_TRUE(std::strcmp(isa_name(IsaLevel::AVX2), "AVX2") == 0);
    return true;
}

TEST(simd_dispatch_table_resolve) {
    using FnType = void(*)(f32*, i32);

    auto scalar_fn = [](f32*, i32) {};
    auto sse2_fn   = [](f32*, i32) {};

    DispatchTable<FnType> table;
    table.register_impl(IsaLevel::Scalar, +scalar_fn);
    table.register_impl(IsaLevel::SSE2,   +sse2_fn);

    FnType resolved = table.resolve();
    ASSERT_TRUE(resolved != nullptr);

    // On any modern x86, should resolve to at least SSE2
#if defined(_M_X64) || defined(__x86_64__)
    if (best_available() >= IsaLevel::SSE2) {
        ASSERT_TRUE(resolved == +sse2_fn);
    }
#endif
    return true;
}

TEST(simd_dispatch_get_fill_zero) {
    ProcessFunc fn = get_fill_zero();
    ASSERT_TRUE(fn != nullptr);
    f32 data[16];
    for (int i = 0; i < 16; ++i) data[i] = 42.0f;
    fn(data, 16);
    for (int i = 0; i < 16; ++i) {
        ASSERT_NEAR(data[i], 0.0f, 1e-6f);
    }
    return true;
}

TEST(simd_dispatch_get_abs_f32) {
    ProcessFunc fn = get_abs_f32();
    ASSERT_TRUE(fn != nullptr);
    f32 data[] = {-1.0f, 2.0f, -3.0f, 0.0f, -5.5f};
    fn(data, 5);
    ASSERT_NEAR(data[0], 1.0f, 1e-6f);
    ASSERT_NEAR(data[1], 2.0f, 1e-6f);
    ASSERT_NEAR(data[2], 3.0f, 1e-6f);
    ASSERT_NEAR(data[3], 0.0f, 1e-6f);
    ASSERT_NEAR(data[4], 5.5f, 1e-6f);
    return true;
}

TEST(simd_dispatch_get_clamp_01) {
    ProcessFunc fn = get_clamp_01();
    ASSERT_TRUE(fn != nullptr);
    f32 data[] = {-0.5f, 0.0f, 0.5f, 1.0f, 1.5f};
    fn(data, 5);
    ASSERT_NEAR(data[0], 0.0f, 1e-6f);
    ASSERT_NEAR(data[1], 0.0f, 1e-6f);
    ASSERT_NEAR(data[2], 0.5f, 1e-6f);
    ASSERT_NEAR(data[3], 1.0f, 1e-6f);
    ASSERT_NEAR(data[4], 1.0f, 1e-6f);
    return true;
}

// ============================================================
// BatchOps tests - aligned size (multiple of 8)
// ============================================================

TEST(simd_batch_fill_aligned) {
    constexpr i32 N = 16;
    f32 dst[N];
    batch_fill(dst, 3.14f, N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], 3.14f, 1e-6f);
    }
    return true;
}

TEST(simd_batch_copy_aligned) {
    constexpr i32 N = 16;
    f32 src[N], dst[N];
    for (i32 i = 0; i < N; ++i) src[i] = static_cast<f32>(i);
    batch_copy(dst, src, N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], static_cast<f32>(i), 1e-6f);
    }
    return true;
}

TEST(simd_batch_add_aligned) {
    constexpr i32 N = 16;
    f32 a[N], b[N], dst[N];
    for (i32 i = 0; i < N; ++i) {
        a[i] = static_cast<f32>(i);
        b[i] = static_cast<f32>(i * 2);
    }
    batch_add(dst, a, b, N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], static_cast<f32>(i * 3), 1e-6f);
    }
    return true;
}

TEST(simd_batch_mul_aligned) {
    constexpr i32 N = 16;
    f32 a[N], b[N], dst[N];
    for (i32 i = 0; i < N; ++i) {
        a[i] = static_cast<f32>(i);
        b[i] = 2.0f;
    }
    batch_mul(dst, a, b, N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], static_cast<f32>(i * 2), 1e-6f);
    }
    return true;
}

TEST(simd_batch_scale_aligned) {
    constexpr i32 N = 16;
    f32 src[N], dst[N];
    for (i32 i = 0; i < N; ++i) src[i] = static_cast<f32>(i);
    batch_scale(dst, src, 0.5f, N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], static_cast<f32>(i) * 0.5f, 1e-6f);
    }
    return true;
}

TEST(simd_batch_fma_aligned) {
    constexpr i32 N = 16;
    f32 a[N], b[N], c[N], dst[N];
    for (i32 i = 0; i < N; ++i) {
        a[i] = 2.0f;
        b[i] = 3.0f;
        c[i] = 1.0f;
    }
    batch_fma(dst, a, b, c, N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], 7.0f, 1e-5f);
    }
    return true;
}

TEST(simd_batch_dot_known) {
    // dot([1,2,3,4], [2,3,4,5]) = 2+6+12+20 = 40
    f32 a[] = {1.0f, 2.0f, 3.0f, 4.0f};
    f32 b[] = {2.0f, 3.0f, 4.0f, 5.0f};
    f32 result = batch_dot(a, b, 4);
    ASSERT_NEAR(result, 40.0f, 1e-5f);
    return true;
}

TEST(simd_batch_sum_aligned) {
    constexpr i32 N = 16;
    f32 data[N];
    for (i32 i = 0; i < N; ++i) data[i] = 1.0f;
    f32 result = batch_sum(data, N);
    ASSERT_NEAR(result, 16.0f, 1e-5f);
    return true;
}

TEST(simd_batch_min_max_aligned) {
    constexpr i32 N = 16;
    f32 data[N];
    for (i32 i = 0; i < N; ++i) data[i] = static_cast<f32>(i) - 5.0f;
    ASSERT_NEAR(batch_min(data, N), -5.0f, 1e-6f);
    ASSERT_NEAR(batch_max(data, N), 10.0f, 1e-6f);
    return true;
}

TEST(simd_batch_clamp_aligned) {
    constexpr i32 N = 16;
    f32 data[N];
    for (i32 i = 0; i < N; ++i) data[i] = static_cast<f32>(i) - 5.0f;
    batch_clamp(data, N, 0.0f, 5.0f);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_TRUE(data[i] >= 0.0f);
        ASSERT_TRUE(data[i] <= 5.0f);
    }
    return true;
}

// ============================================================
// BatchOps tests - unaligned size (13 elements)
// ============================================================

TEST(simd_batch_fill_unaligned) {
    constexpr i32 N = 13;
    f32 dst[N];
    batch_fill(dst, 2.5f, N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], 2.5f, 1e-6f);
    }
    return true;
}

TEST(simd_batch_add_unaligned) {
    constexpr i32 N = 13;
    f32 a[N], b[N], dst[N];
    for (i32 i = 0; i < N; ++i) {
        a[i] = static_cast<f32>(i);
        b[i] = 10.0f;
    }
    batch_add(dst, a, b, N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], static_cast<f32>(i) + 10.0f, 1e-6f);
    }
    return true;
}

TEST(simd_batch_dot_unaligned) {
    constexpr i32 N = 13;
    f32 a[N], b[N];
    f32 expected = 0.0f;
    for (i32 i = 0; i < N; ++i) {
        a[i] = static_cast<f32>(i + 1);
        b[i] = 1.0f;
        expected += a[i];
    }
    f32 result = batch_dot(a, b, N);
    ASSERT_NEAR(result, expected, 1e-4f);
    return true;
}

TEST(simd_batch_sum_unaligned) {
    constexpr i32 N = 13;
    f32 data[N];
    for (i32 i = 0; i < N; ++i) data[i] = 2.0f;
    f32 result = batch_sum(data, N);
    ASSERT_NEAR(result, 26.0f, 1e-5f);
    return true;
}

TEST(simd_batch_min_max_unaligned) {
    constexpr i32 N = 13;
    f32 data[N];
    for (i32 i = 0; i < N; ++i) data[i] = static_cast<f32>(i) * 0.5f;
    data[7] = -100.0f;
    data[12] = 999.0f;
    ASSERT_NEAR(batch_min(data, N), -100.0f, 1e-6f);
    ASSERT_NEAR(batch_max(data, N), 999.0f, 1e-6f);
    return true;
}

// ============================================================
// BatchOps tests - large array (10000 elements)
// ============================================================

TEST(simd_batch_add_large) {
    constexpr i32 N = 10000;
    std::vector<f32> a(N), b(N), dst(N);
    for (i32 i = 0; i < N; ++i) {
        a[i] = static_cast<f32>(i);
        b[i] = static_cast<f32>(N - i);
    }
    batch_add(dst.data(), a.data(), b.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], static_cast<f32>(N), 1e-4f);
    }
    return true;
}

TEST(simd_batch_dot_large) {
    constexpr i32 N = 10000;
    std::vector<f32> a(N, 1.0f), b(N, 1.0f);
    f32 result = batch_dot(a.data(), b.data(), N);
    ASSERT_NEAR(result, static_cast<f32>(N), 1.0f);
    return true;
}

TEST(simd_batch_sum_large) {
    constexpr i32 N = 10000;
    std::vector<f32> data(N, 0.1f);
    f32 result = batch_sum(data.data(), N);
    ASSERT_NEAR(result, 1000.0f, 1.0f);
    return true;
}

TEST(simd_batch_scale_large) {
    constexpr i32 N = 10000;
    std::vector<f32> src(N), dst(N);
    for (i32 i = 0; i < N; ++i) src[i] = static_cast<f32>(i);
    batch_scale(dst.data(), src.data(), 2.0f, N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], static_cast<f32>(i) * 2.0f, 1e-3f);
    }
    return true;
}

TEST(simd_batch_fma_large) {
    constexpr i32 N = 10000;
    std::vector<f32> a(N, 3.0f), b(N, 4.0f), c(N, 5.0f), dst(N);
    batch_fma(dst.data(), a.data(), b.data(), c.data(), N);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(dst[i], 17.0f, 1e-4f);
    }
    return true;
}

// ============================================================
// Conversion tests
// ============================================================

TEST(simd_batch_f32_to_u8_basic) {
    f32 src[] = {0.0f, 127.5f, 255.0f, 0.5f, 128.0f};
    u8 dst[5] = {};
    batch_f32_to_u8(dst, src, 5);
    ASSERT_EQ(dst[0], 0);
    ASSERT_EQ(dst[1], 128);
    ASSERT_EQ(dst[2], 255);
    ASSERT_EQ(dst[3], 1);
    ASSERT_EQ(dst[4], 128);
    return true;
}

TEST(simd_batch_f32_to_u8_clamp) {
    f32 src[] = {-10.0f, 300.0f};
    u8 dst[2] = {};
    batch_f32_to_u8(dst, src, 2);
    ASSERT_EQ(dst[0], 0);
    ASSERT_EQ(dst[1], 255);
    return true;
}

TEST(simd_batch_u8_to_f32_basic) {
    u8 src[] = {0, 128, 255};
    f32 dst[3] = {};
    batch_u8_to_f32(dst, src, 3);
    ASSERT_NEAR(dst[0], 0.0f, 1e-6f);
    ASSERT_NEAR(dst[1], 128.0f / 255.0f, 1e-5f);
    ASSERT_NEAR(dst[2], 1.0f, 1e-6f);
    return true;
}

TEST(simd_batch_f32_to_u8_large) {
    constexpr i32 N = 10000;
    std::vector<f32> src(N);
    std::vector<u8> dst(N);
    for (i32 i = 0; i < N; ++i)
        src[i] = static_cast<f32>(i % 256);
    batch_f32_to_u8(dst.data(), src.data(), N);
    for (i32 i = 0; i < N; ++i) {
        u8 expected = static_cast<u8>(i % 256);
        ASSERT_EQ(dst[i], expected);
    }
    return true;
}

TEST(simd_batch_u8_to_f32_large) {
    constexpr i32 N = 10000;
    std::vector<u8> src(N);
    std::vector<f32> dst(N);
    for (i32 i = 0; i < N; ++i)
        src[i] = static_cast<u8>(i % 256);
    batch_u8_to_f32(dst.data(), src.data(), N);
    for (i32 i = 0; i < N; ++i) {
        f32 expected = static_cast<f32>(i % 256) / 255.0f;
        ASSERT_NEAR(dst[i], expected, 1e-5f);
    }
    return true;
}

// ============================================================
// Edge cases
// ============================================================

TEST(simd_batch_zero_count) {
    f32 data[] = {42.0f};
    batch_fill(data, 0.0f, 0);
    ASSERT_NEAR(data[0], 42.0f, 1e-6f); // unchanged

    ASSERT_NEAR(batch_sum(nullptr, 0), 0.0f, 1e-6f);
    ASSERT_NEAR(batch_dot(nullptr, nullptr, 0), 0.0f, 1e-6f);
    return true;
}

TEST(simd_batch_single_element) {
    f32 a[] = {3.0f};
    f32 b[] = {4.0f};
    f32 dst[1];
    batch_add(dst, a, b, 1);
    ASSERT_NEAR(dst[0], 7.0f, 1e-6f);

    ASSERT_NEAR(batch_dot(a, b, 1), 12.0f, 1e-6f);
    ASSERT_NEAR(batch_sum(a, 1), 3.0f, 1e-6f);
    ASSERT_NEAR(batch_min(a, 1), 3.0f, 1e-6f);
    ASSERT_NEAR(batch_max(a, 1), 3.0f, 1e-6f);
    return true;
}
