#ifndef HALA_ACCEL_SIMD_INTRINSICS_H
#define HALA_ACCEL_SIMD_INTRINSICS_H

#include "../include/hala_platform.h"
#include "cpu_isa.h"

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
    #define HALA_SIMD_X86 1
    #ifdef __AVX512F__
        #define HALA_SIMD_AVX512 1
        #include <immintrin.h>
    #elif __AVX2__
        #define HALA_SIMD_AVX2 1
        #include <immintrin.h>
    #elif __SSE2__
        #define HALA_SIMD_SSE2 1
        #include <emmintrin.h>
    #endif
#elif defined(__aarch64__) || defined(_M_ARM64)
    #define HALA_SIMD_NEON 1
    #include <arm_neon.h>
#endif

typedef struct hala_simd_capabilities {
    bool has_sse2;
    bool has_sse3;
    bool has_ssse3;
    bool has_sse41;
    bool has_sse42;
    bool has_avx;
    bool has_avx2;
    bool has_avx512f;
    bool has_avx512dq;
    bool has_avx512bw;
    bool has_fma;
    bool has_neon;
    hala_accel_cpu_isa_t best_isa;
} hala_simd_capabilities_t;

HALA_EXPORT hala_simd_capabilities_t hala_simd_detect_capabilities(void);
HALA_EXPORT const char* hala_simd_capabilities_string(void);

#ifdef HALA_SIMD_AVX2

static inline void hala_simd_add_f32_avx2(const float* a, const float* b, float* c, size_t n) {
    size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        __m256 va = _mm256_loadu_ps(a + i);
        __m256 vb = _mm256_loadu_ps(b + i);
        __m256 vc = _mm256_add_ps(va, vb);
        _mm256_storeu_ps(c + i, vc);
    }
    for (; i < n; ++i) {
        c[i] = a[i] + b[i];
    }
}

static inline void hala_simd_mul_f32_avx2(const float* a, const float* b, float* c, size_t n) {
    size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        __m256 va = _mm256_loadu_ps(a + i);
        __m256 vb = _mm256_loadu_ps(b + i);
        __m256 vc = _mm256_mul_ps(va, vb);
        _mm256_storeu_ps(c + i, vc);
    }
    for (; i < n; ++i) {
        c[i] = a[i] * b[i];
    }
}

static inline float hala_simd_dot_f32_avx2(const float* a, const float* b, size_t n) {
    __m256 sum = _mm256_setzero_ps();
    size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        __m256 va = _mm256_loadu_ps(a + i);
        __m256 vb = _mm256_loadu_ps(b + i);
        sum = _mm256_fmadd_ps(va, vb, sum);
    }

    float result[8];
    _mm256_storeu_ps(result, sum);
    float total = result[0] + result[1] + result[2] + result[3] +
                  result[4] + result[5] + result[6] + result[7];

    for (; i < n; ++i) {
        total += a[i] * b[i];
    }
    return total;
}

#endif

#ifdef HALA_SIMD_AVX512

static inline void hala_simd_add_f32_avx512(const float* a, const float* b, float* c, size_t n) {
    size_t i = 0;
    for (; i + 16 <= n; i += 16) {
        __m512 va = _mm512_loadu_ps(a + i);
        __m512 vb = _mm512_loadu_ps(b + i);
        __m512 vc = _mm512_add_ps(va, vb);
        _mm512_storeu_ps(c + i, vc);
    }
    for (; i < n; ++i) {
        c[i] = a[i] + b[i];
    }
}

static inline void hala_simd_mul_f32_avx512(const float* a, const float* b, float* c, size_t n) {
    size_t i = 0;
    for (; i + 16 <= n; i += 16) {
        __m512 va = _mm512_loadu_ps(a + i);
        __m512 vb = _mm512_loadu_ps(b + i);
        __m512 vc = _mm512_mul_ps(va, vb);
        _mm512_storeu_ps(c + i, vc);
    }
    for (; i < n; ++i) {
        c[i] = a[i] * b[i];
    }
}

static inline float hala_simd_dot_f32_avx512(const float* a, const float* b, size_t n) {
    __m512 sum = _mm512_setzero_ps();
    size_t i = 0;
    for (; i + 16 <= n; i += 16) {
        __m512 va = _mm512_loadu_ps(a + i);
        __m512 vb = _mm512_loadu_ps(b + i);
        sum = _mm512_fmadd_ps(va, vb, sum);
    }

    float total = _mm512_reduce_add_ps(sum);

    for (; i < n; ++i) {
        total += a[i] * b[i];
    }
    return total;
}

#endif

#ifdef HALA_SIMD_NEON

static inline void hala_simd_add_f32_neon(const float* a, const float* b, float* c, size_t n) {
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        float32x4_t va = vld1q_f32(a + i);
        float32x4_t vb = vld1q_f32(b + i);
        float32x4_t vc = vaddq_f32(va, vb);
        vst1q_f32(c + i, vc);
    }
    for (; i < n; ++i) {
        c[i] = a[i] + b[i];
    }
}

static inline void hala_simd_mul_f32_neon(const float* a, const float* b, float* c, size_t n) {
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        float32x4_t va = vld1q_f32(a + i);
        float32x4_t vb = vld1q_f32(b + i);
        float32x4_t vc = vmulq_f32(va, vb);
        vst1q_f32(c + i, vc);
    }
    for (; i < n; ++i) {
        c[i] = a[i] * b[i];
    }
}

static inline float hala_simd_dot_f32_neon(const float* a, const float* b, size_t n) {
    float32x4_t sum = vdupq_n_f32(0.0f);
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        float32x4_t va = vld1q_f32(a + i);
        float32x4_t vb = vld1q_f32(b + i);
        sum = vmlaq_f32(sum, va, vb);
    }

    float result[4];
    vst1q_f32(result, sum);
    float total = result[0] + result[1] + result[2] + result[3];

    for (; i < n; ++i) {
        total += a[i] * b[i];
    }
    return total;
}

#endif

HALA_EXPORT void hala_simd_add_f32(const float* a, const float* b, float* c, size_t n);
HALA_EXPORT void hala_simd_mul_f32(const float* a, const float* b, float* c, size_t n);
HALA_EXPORT float hala_simd_dot_f32(const float* a, const float* b, size_t n);
HALA_EXPORT void hala_simd_add_f64(const double* a, const double* b, double* c, size_t n);
HALA_EXPORT void hala_simd_mul_f64(const double* a, const double* b, double* c, size_t n);
HALA_EXPORT double hala_simd_dot_f64(const double* a, const double* b, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ACCEL_SIMD_INTRINSICS_H */
