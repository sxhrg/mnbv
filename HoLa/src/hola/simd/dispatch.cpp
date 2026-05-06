#include "hola/simd/dispatch.h"

#include <cmath>
#include <cstring>

#if defined(_MSC_VER)
    #include <intrin.h>
#endif

#if defined(__SSE2__) || defined(_M_X64) || defined(_M_IX86_FP)
    #include <emmintrin.h>
    #define HOLA_HAS_SSE2 1
#else
    #define HOLA_HAS_SSE2 0
#endif

#if defined(__AVX2__)
    #include <immintrin.h>
    #define HOLA_HAS_AVX2 1
#else
    #define HOLA_HAS_AVX2 0
#endif

namespace hola::simd {

const char* isa_name(IsaLevel level) {
    switch (level) {
        case IsaLevel::Scalar: return "Scalar";
        case IsaLevel::SSE2:   return "SSE2";
        case IsaLevel::SSE41:  return "SSE4.1";
        case IsaLevel::AVX2:   return "AVX2";
        case IsaLevel::AVX512: return "AVX-512";
    }
    return "Unknown";
}

IsaLevel best_available() {
    const auto& cpu = detect_cpu();
    if (cpu.avx512f)  return IsaLevel::AVX512;
    if (cpu.avx2)     return IsaLevel::AVX2;
    if (cpu.sse41)    return IsaLevel::SSE41;
    if (cpu.sse2)     return IsaLevel::SSE2;
    return IsaLevel::Scalar;
}

// ---- fill_zero implementations ----

namespace {

void fill_zero_scalar(f32* data, i32 count) {
    std::memset(data, 0, static_cast<size_t>(count) * sizeof(f32));
}

#if HOLA_HAS_SSE2
void fill_zero_sse2(f32* data, i32 count) {
    __m128 zero = _mm_setzero_ps();
    i32 i = 0;
    for (; i + 4 <= count; i += 4) {
        _mm_storeu_ps(data + i, zero);
    }
    for (; i < count; ++i) {
        data[i] = 0.0f;
    }
}
#endif

#if HOLA_HAS_AVX2
void fill_zero_avx2(f32* data, i32 count) {
    __m256 zero = _mm256_setzero_ps();
    i32 i = 0;
    for (; i + 8 <= count; i += 8) {
        _mm256_storeu_ps(data + i, zero);
    }
    for (; i < count; ++i) {
        data[i] = 0.0f;
    }
}
#endif

// ---- abs_f32 implementations ----

void abs_f32_scalar(f32* data, i32 count) {
    for (i32 i = 0; i < count; ++i) {
        data[i] = std::fabs(data[i]);
    }
}

#if HOLA_HAS_SSE2
void abs_f32_sse2(f32* data, i32 count) {
    // Sign bit mask: clear the sign bit
    __m128 sign_mask = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
    i32 i = 0;
    for (; i + 4 <= count; i += 4) {
        __m128 v = _mm_loadu_ps(data + i);
        _mm_storeu_ps(data + i, _mm_and_ps(v, sign_mask));
    }
    for (; i < count; ++i) {
        data[i] = std::fabs(data[i]);
    }
}
#endif

#if HOLA_HAS_AVX2
void abs_f32_avx2(f32* data, i32 count) {
    __m256 sign_mask = _mm256_castsi256_ps(_mm256_set1_epi32(0x7FFFFFFF));
    i32 i = 0;
    for (; i + 8 <= count; i += 8) {
        __m256 v = _mm256_loadu_ps(data + i);
        _mm256_storeu_ps(data + i, _mm256_and_ps(v, sign_mask));
    }
    for (; i < count; ++i) {
        data[i] = std::fabs(data[i]);
    }
}
#endif

// ---- clamp_01 implementations ----

void clamp_01_scalar(f32* data, i32 count) {
    for (i32 i = 0; i < count; ++i) {
        if (data[i] < 0.0f) data[i] = 0.0f;
        else if (data[i] > 1.0f) data[i] = 1.0f;
    }
}

#if HOLA_HAS_SSE2
void clamp_01_sse2(f32* data, i32 count) {
    __m128 lo = _mm_setzero_ps();
    __m128 hi = _mm_set1_ps(1.0f);
    i32 i = 0;
    for (; i + 4 <= count; i += 4) {
        __m128 v = _mm_loadu_ps(data + i);
        v = _mm_max_ps(v, lo);
        v = _mm_min_ps(v, hi);
        _mm_storeu_ps(data + i, v);
    }
    for (; i < count; ++i) {
        if (data[i] < 0.0f) data[i] = 0.0f;
        else if (data[i] > 1.0f) data[i] = 1.0f;
    }
}
#endif

#if HOLA_HAS_AVX2
void clamp_01_avx2(f32* data, i32 count) {
    __m256 lo = _mm256_setzero_ps();
    __m256 hi = _mm256_set1_ps(1.0f);
    i32 i = 0;
    for (; i + 8 <= count; i += 8) {
        __m256 v = _mm256_loadu_ps(data + i);
        v = _mm256_max_ps(v, lo);
        v = _mm256_min_ps(v, hi);
        _mm256_storeu_ps(data + i, v);
    }
    for (; i < count; ++i) {
        if (data[i] < 0.0f) data[i] = 0.0f;
        else if (data[i] > 1.0f) data[i] = 1.0f;
    }
}
#endif

ProcessFunc select_impl(
    ProcessFunc scalar,
    [[maybe_unused]] ProcessFunc sse2_fn,
    [[maybe_unused]] ProcessFunc avx2_fn,
    IsaLevel level)
{
#if HOLA_HAS_AVX2
    if (level >= IsaLevel::AVX2 && avx2_fn) return avx2_fn;
#endif
#if HOLA_HAS_SSE2
    if (level >= IsaLevel::SSE2 && sse2_fn) return sse2_fn;
#endif
    return scalar;
}

} // anonymous namespace

ProcessFunc get_fill_zero(IsaLevel level) {
    return select_impl(
        fill_zero_scalar,
#if HOLA_HAS_SSE2
        fill_zero_sse2,
#else
        nullptr,
#endif
#if HOLA_HAS_AVX2
        fill_zero_avx2,
#else
        nullptr,
#endif
        level);
}

ProcessFunc get_abs_f32(IsaLevel level) {
    return select_impl(
        abs_f32_scalar,
#if HOLA_HAS_SSE2
        abs_f32_sse2,
#else
        nullptr,
#endif
#if HOLA_HAS_AVX2
        abs_f32_avx2,
#else
        nullptr,
#endif
        level);
}

ProcessFunc get_clamp_01(IsaLevel level) {
    return select_impl(
        clamp_01_scalar,
#if HOLA_HAS_SSE2
        clamp_01_sse2,
#else
        nullptr,
#endif
#if HOLA_HAS_AVX2
        clamp_01_avx2,
#else
        nullptr,
#endif
        level);
}

} // namespace hola::simd
