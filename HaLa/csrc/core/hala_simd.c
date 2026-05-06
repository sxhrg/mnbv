/**
 * hala_simd.c - SIMD runtime detection and dispatch
 */
#define HALA_BUILDING
#include "hala_simd.h"
#include <string.h>
#include <math.h>

/* ── Global dispatch table ──────────────────────────────────────── */
hala_simd_ops_t hala_simd;

static hala_simd_flags_t g_simd_flags = HALA_SIMD_NONE;
static const char* g_simd_name = "scalar";
static int g_simd_initialized = 0;

/* ══════════════════════════════════════════════════════════════════
 *  Scalar (fallback) implementations
 * ══════════════════════════════════════════════════════════════════ */

static void scalar_vadd_f32(const float* a, const float* b, float* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] + b[i];
}
static void scalar_vadd_f64(const double* a, const double* b, double* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] + b[i];
}
static void scalar_vsub_f32(const float* a, const float* b, float* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] - b[i];
}
static void scalar_vsub_f64(const double* a, const double* b, double* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] - b[i];
}
static void scalar_vmul_f32(const float* a, const float* b, float* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] * b[i];
}
static void scalar_vmul_f64(const double* a, const double* b, double* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] * b[i];
}
static void scalar_vdiv_f32(const float* a, const float* b, float* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] / b[i];
}
static void scalar_vdiv_f64(const double* a, const double* b, double* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] / b[i];
}
static void scalar_vfma_f32(const float* a, const float* b, const float* c, float* d, int64_t n) {
    for (int64_t i = 0; i < n; i++) d[i] = a[i] * b[i] + c[i];
}
static void scalar_vfma_f64(const double* a, const double* b, const double* c, double* d, int64_t n) {
    for (int64_t i = 0; i < n; i++) d[i] = a[i] * b[i] + c[i];
}
static float scalar_vdot_f32(const float* a, const float* b, int64_t n) {
    float s = 0.0f;
    for (int64_t i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}
static double scalar_vdot_f64(const double* a, const double* b, int64_t n) {
    double s = 0.0;
    for (int64_t i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}
static float scalar_vsum_f32(const float* a, int64_t n) {
    float s = 0.0f;
    for (int64_t i = 0; i < n; i++) s += a[i];
    return s;
}
static double scalar_vsum_f64(const double* a, int64_t n) {
    double s = 0.0;
    for (int64_t i = 0; i < n; i++) s += a[i];
    return s;
}
static float scalar_vmax_f32(const float* a, int64_t n) {
    float m = a[0];
    for (int64_t i = 1; i < n; i++) if (a[i] > m) m = a[i];
    return m;
}
static double scalar_vmax_f64(const double* a, int64_t n) {
    double m = a[0];
    for (int64_t i = 1; i < n; i++) if (a[i] > m) m = a[i];
    return m;
}
static float scalar_vmin_f32(const float* a, int64_t n) {
    float m = a[0];
    for (int64_t i = 1; i < n; i++) if (a[i] < m) m = a[i];
    return m;
}
static double scalar_vmin_f64(const double* a, int64_t n) {
    double m = a[0];
    for (int64_t i = 1; i < n; i++) if (a[i] < m) m = a[i];
    return m;
}
static void scalar_vsqrt_f32(const float* a, float* b, int64_t n) {
    for (int64_t i = 0; i < n; i++) b[i] = sqrtf(a[i]);
}
static void scalar_vsqrt_f64(const double* a, double* b, int64_t n) {
    for (int64_t i = 0; i < n; i++) b[i] = sqrt(a[i]);
}
static void scalar_vabs_f32(const float* a, float* b, int64_t n) {
    for (int64_t i = 0; i < n; i++) b[i] = fabsf(a[i]);
}
static void scalar_vabs_f64(const double* a, double* b, int64_t n) {
    for (int64_t i = 0; i < n; i++) b[i] = fabs(a[i]);
}
static void scalar_vscale_f32(const float* a, float s, float* b, int64_t n) {
    for (int64_t i = 0; i < n; i++) b[i] = a[i] * s;
}
static void scalar_vscale_f64(const double* a, double s, double* b, int64_t n) {
    for (int64_t i = 0; i < n; i++) b[i] = a[i] * s;
}

/* ══════════════════════════════════════════════════════════════════
 *  SSE2 implementations
 * ══════════════════════════════════════════════════════════════════ */
#if defined(HALA_X86_64) || defined(HALA_X86)
#include <immintrin.h>

#ifdef __SSE2__
static void sse2_vadd_f64(const double* a, const double* b, double* c, int64_t n) {
    int64_t i = 0;
    for (; i + 2 <= n; i += 2) {
        __m128d va = _mm_loadu_pd(a + i);
        __m128d vb = _mm_loadu_pd(b + i);
        _mm_storeu_pd(c + i, _mm_add_pd(va, vb));
    }
    for (; i < n; i++) c[i] = a[i] + b[i];
}
static void sse2_vsub_f64(const double* a, const double* b, double* c, int64_t n) {
    int64_t i = 0;
    for (; i + 2 <= n; i += 2) {
        __m128d va = _mm_loadu_pd(a + i);
        __m128d vb = _mm_loadu_pd(b + i);
        _mm_storeu_pd(c + i, _mm_sub_pd(va, vb));
    }
    for (; i < n; i++) c[i] = a[i] - b[i];
}
static void sse2_vmul_f64(const double* a, const double* b, double* c, int64_t n) {
    int64_t i = 0;
    for (; i + 2 <= n; i += 2) {
        __m128d va = _mm_loadu_pd(a + i);
        __m128d vb = _mm_loadu_pd(b + i);
        _mm_storeu_pd(c + i, _mm_mul_pd(va, vb));
    }
    for (; i < n; i++) c[i] = a[i] * b[i];
}
static double sse2_vdot_f64(const double* a, const double* b, int64_t n) {
    __m128d vsum = _mm_setzero_pd();
    int64_t i = 0;
    for (; i + 2 <= n; i += 2) {
        __m128d va = _mm_loadu_pd(a + i);
        __m128d vb = _mm_loadu_pd(b + i);
        vsum = _mm_add_pd(vsum, _mm_mul_pd(va, vb));
    }
    double tmp[2];
    _mm_storeu_pd(tmp, vsum);
    double s = tmp[0] + tmp[1];
    for (; i < n; i++) s += a[i] * b[i];
    return s;
}
static double sse2_vsum_f64(const double* a, int64_t n) {
    __m128d vsum = _mm_setzero_pd();
    int64_t i = 0;
    for (; i + 2 <= n; i += 2) {
        vsum = _mm_add_pd(vsum, _mm_loadu_pd(a + i));
    }
    double tmp[2];
    _mm_storeu_pd(tmp, vsum);
    double s = tmp[0] + tmp[1];
    for (; i < n; i++) s += a[i];
    return s;
}
#endif /* __SSE2__ */

/* ══════════════════════════════════════════════════════════════════
 *  AVX2 implementations
 * ══════════════════════════════════════════════════════════════════ */
#ifdef __AVX2__
static void avx2_vadd_f32(const float* a, const float* b, float* c, int64_t n) {
    int64_t i = 0;
    for (; i + 8 <= n; i += 8) {
        __m256 va = _mm256_loadu_ps(a + i);
        __m256 vb = _mm256_loadu_ps(b + i);
        _mm256_storeu_ps(c + i, _mm256_add_ps(va, vb));
    }
    for (; i < n; i++) c[i] = a[i] + b[i];
}
static void avx2_vadd_f64(const double* a, const double* b, double* c, int64_t n) {
    int64_t i = 0;
    for (; i + 4 <= n; i += 4) {
        __m256d va = _mm256_loadu_pd(a + i);
        __m256d vb = _mm256_loadu_pd(b + i);
        _mm256_storeu_pd(c + i, _mm256_add_pd(va, vb));
    }
    for (; i < n; i++) c[i] = a[i] + b[i];
}
static void avx2_vmul_f32(const float* a, const float* b, float* c, int64_t n) {
    int64_t i = 0;
    for (; i + 8 <= n; i += 8) {
        __m256 va = _mm256_loadu_ps(a + i);
        __m256 vb = _mm256_loadu_ps(b + i);
        _mm256_storeu_ps(c + i, _mm256_mul_ps(va, vb));
    }
    for (; i < n; i++) c[i] = a[i] * b[i];
}
static void avx2_vmul_f64(const double* a, const double* b, double* c, int64_t n) {
    int64_t i = 0;
    for (; i + 4 <= n; i += 4) {
        __m256d va = _mm256_loadu_pd(a + i);
        __m256d vb = _mm256_loadu_pd(b + i);
        _mm256_storeu_pd(c + i, _mm256_mul_pd(va, vb));
    }
    for (; i < n; i++) c[i] = a[i] * b[i];
}
static double avx2_vdot_f64(const double* a, const double* b, int64_t n) {
    __m256d vsum = _mm256_setzero_pd();
    int64_t i = 0;
    for (; i + 4 <= n; i += 4) {
        __m256d va = _mm256_loadu_pd(a + i);
        __m256d vb = _mm256_loadu_pd(b + i);
        vsum = _mm256_add_pd(vsum, _mm256_mul_pd(va, vb));
    }
    double tmp[4];
    _mm256_storeu_pd(tmp, vsum);
    double s = tmp[0] + tmp[1] + tmp[2] + tmp[3];
    for (; i < n; i++) s += a[i] * b[i];
    return s;
}
static double avx2_vsum_f64(const double* a, int64_t n) {
    __m256d vsum = _mm256_setzero_pd();
    int64_t i = 0;
    for (; i + 4 <= n; i += 4) {
        vsum = _mm256_add_pd(vsum, _mm256_loadu_pd(a + i));
    }
    double tmp[4];
    _mm256_storeu_pd(tmp, vsum);
    double s = tmp[0] + tmp[1] + tmp[2] + tmp[3];
    for (; i < n; i++) s += a[i];
    return s;
}
#endif /* __AVX2__ */

#endif /* x86 */

/* ══════════════════════════════════════════════════════════════════
 *  NEON implementations (ARM)
 * ══════════════════════════════════════════════════════════════════ */
#if defined(HALA_ARM64) || defined(HALA_ARM32)
#include <arm_neon.h>

static void neon_vadd_f32(const float* a, const float* b, float* c, int64_t n) {
    int64_t i = 0;
    for (; i + 4 <= n; i += 4) {
        float32x4_t va = vld1q_f32(a + i);
        float32x4_t vb = vld1q_f32(b + i);
        vst1q_f32(c + i, vaddq_f32(va, vb));
    }
    for (; i < n; i++) c[i] = a[i] + b[i];
}
static void neon_vmul_f32(const float* a, const float* b, float* c, int64_t n) {
    int64_t i = 0;
    for (; i + 4 <= n; i += 4) {
        float32x4_t va = vld1q_f32(a + i);
        float32x4_t vb = vld1q_f32(b + i);
        vst1q_f32(c + i, vmulq_f32(va, vb));
    }
    for (; i < n; i++) c[i] = a[i] * b[i];
}
#ifdef HALA_ARM64
static void neon_vadd_f64(const double* a, const double* b, double* c, int64_t n) {
    int64_t i = 0;
    for (; i + 2 <= n; i += 2) {
        float64x2_t va = vld1q_f64(a + i);
        float64x2_t vb = vld1q_f64(b + i);
        vst1q_f64(c + i, vaddq_f64(va, vb));
    }
    for (; i < n; i++) c[i] = a[i] + b[i];
}
#endif
#endif /* ARM */

/* ══════════════════════════════════════════════════════════════════
 *  CPU feature detection
 * ══════════════════════════════════════════════════════════════════ */
#if defined(HALA_X86_64) || defined(HALA_X86)
#ifdef HALA_MSVC
#include <intrin.h>
static void cpuid(int info[4], int leaf) { __cpuid(info, leaf); }
static void cpuidex(int info[4], int leaf, int sub) { __cpuidex(info, leaf, sub); }
#else
#include <cpuid.h>
static void cpuid(int info[4], int leaf) {
    __cpuid(leaf, info[0], info[1], info[2], info[3]);
}
static void cpuidex(int info[4], int leaf, int sub) {
    __cpuid_count(leaf, sub, info[0], info[1], info[2], info[3]);
}
#endif
#endif

hala_simd_flags_t hala_simd_detect(void) {
    hala_simd_flags_t flags = HALA_SIMD_NONE;

#if defined(HALA_X86_64) || defined(HALA_X86)
    int info[4];
    cpuid(info, 1);

    if (info[3] & (1 << 26)) flags |= HALA_SIMD_SSE2;
    if (info[2] & (1 << 19)) flags |= HALA_SIMD_SSE41;
    if (info[2] & (1 << 28)) flags |= HALA_SIMD_AVX;
    if (info[2] & (1 << 12)) flags |= HALA_SIMD_FMA;

    cpuidex(info, 7, 0);
    if (info[1] & (1 << 5))  flags |= HALA_SIMD_AVX2;
    if (info[1] & (1 << 16)) flags |= HALA_SIMD_AVX512F;

#elif defined(HALA_ARM64) || defined(HALA_ARM32)
    flags |= HALA_SIMD_NEON;
#endif

    return flags;
}

/* ══════════════════════════════════════════════════════════════════
 *  Dispatch initialization
 * ══════════════════════════════════════════════════════════════════ */
void hala_simd_init(void) {
    if (g_simd_initialized) return;

    /* Start with scalar fallbacks */
    hala_simd.vadd_f32  = scalar_vadd_f32;
    hala_simd.vadd_f64  = scalar_vadd_f64;
    hala_simd.vsub_f32  = scalar_vsub_f32;
    hala_simd.vsub_f64  = scalar_vsub_f64;
    hala_simd.vmul_f32  = scalar_vmul_f32;
    hala_simd.vmul_f64  = scalar_vmul_f64;
    hala_simd.vdiv_f32  = scalar_vdiv_f32;
    hala_simd.vdiv_f64  = scalar_vdiv_f64;
    hala_simd.vfma_f32  = scalar_vfma_f32;
    hala_simd.vfma_f64  = scalar_vfma_f64;
    hala_simd.vdot_f32  = scalar_vdot_f32;
    hala_simd.vdot_f64  = scalar_vdot_f64;
    hala_simd.vsum_f32  = scalar_vsum_f32;
    hala_simd.vsum_f64  = scalar_vsum_f64;
    hala_simd.vmax_f32  = scalar_vmax_f32;
    hala_simd.vmax_f64  = scalar_vmax_f64;
    hala_simd.vmin_f32  = scalar_vmin_f32;
    hala_simd.vmin_f64  = scalar_vmin_f64;
    hala_simd.vsqrt_f32 = scalar_vsqrt_f32;
    hala_simd.vsqrt_f64 = scalar_vsqrt_f64;
    hala_simd.vabs_f32  = scalar_vabs_f32;
    hala_simd.vabs_f64  = scalar_vabs_f64;
    hala_simd.vscale_f32 = scalar_vscale_f32;
    hala_simd.vscale_f64 = scalar_vscale_f64;

    g_simd_flags = hala_simd_detect();

    /* Upgrade dispatch based on detected features */
#if defined(HALA_X86_64) || defined(HALA_X86)
#ifdef __SSE2__
    if (g_simd_flags & HALA_SIMD_SSE2) {
        hala_simd.vadd_f64 = sse2_vadd_f64;
        hala_simd.vsub_f64 = sse2_vsub_f64;
        hala_simd.vmul_f64 = sse2_vmul_f64;
        hala_simd.vdot_f64 = sse2_vdot_f64;
        hala_simd.vsum_f64 = sse2_vsum_f64;
        g_simd_name = "SSE2";
    }
#endif
#ifdef __AVX2__
    if (g_simd_flags & HALA_SIMD_AVX2) {
        hala_simd.vadd_f32 = avx2_vadd_f32;
        hala_simd.vadd_f64 = avx2_vadd_f64;
        hala_simd.vmul_f32 = avx2_vmul_f32;
        hala_simd.vmul_f64 = avx2_vmul_f64;
        hala_simd.vdot_f64 = avx2_vdot_f64;
        hala_simd.vsum_f64 = avx2_vsum_f64;
        g_simd_name = "AVX2";
    }
#endif
#endif /* x86 */

#if defined(HALA_ARM64) || defined(HALA_ARM32)
    if (g_simd_flags & HALA_SIMD_NEON) {
        hala_simd.vadd_f32 = neon_vadd_f32;
        hala_simd.vmul_f32 = neon_vmul_f32;
#ifdef HALA_ARM64
        hala_simd.vadd_f64 = neon_vadd_f64;
#endif
        g_simd_name = "NEON";
    }
#endif

    g_simd_initialized = 1;
}

const char* hala_simd_name(void) {
    return g_simd_name;
}
