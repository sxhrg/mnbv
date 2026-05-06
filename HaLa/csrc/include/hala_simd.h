/**
 * hala_simd.h - SIMD abstraction layer
 *
 * Compile-time detection + runtime dispatch for SSE2/AVX2/AVX-512/NEON.
 */
#ifndef HALA_SIMD_H
#define HALA_SIMD_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── SIMD feature flags ─────────────────────────────────────────── */
typedef enum {
    HALA_SIMD_NONE    = 0,
    HALA_SIMD_SSE2    = (1 << 0),
    HALA_SIMD_SSE41   = (1 << 1),
    HALA_SIMD_AVX     = (1 << 2),
    HALA_SIMD_AVX2    = (1 << 3),
    HALA_SIMD_FMA     = (1 << 4),
    HALA_SIMD_AVX512F = (1 << 5),
    HALA_SIMD_NEON    = (1 << 6),
} hala_simd_flags_t;

/* ── SIMD dispatch table ────────────────────────────────────────── */
typedef struct {
    /* Vector add */
    void (*vadd_f32)(const float*, const float*, float*, int64_t);
    void (*vadd_f64)(const double*, const double*, double*, int64_t);

    /* Vector subtract */
    void (*vsub_f32)(const float*, const float*, float*, int64_t);
    void (*vsub_f64)(const double*, const double*, double*, int64_t);

    /* Vector multiply */
    void (*vmul_f32)(const float*, const float*, float*, int64_t);
    void (*vmul_f64)(const double*, const double*, double*, int64_t);

    /* Vector divide */
    void (*vdiv_f32)(const float*, const float*, float*, int64_t);
    void (*vdiv_f64)(const double*, const double*, double*, int64_t);

    /* Fused multiply-add: dst = a * b + c */
    void (*vfma_f32)(const float*, const float*, const float*, float*, int64_t);
    void (*vfma_f64)(const double*, const double*, const double*, double*, int64_t);

    /* Dot product */
    float  (*vdot_f32)(const float*, const float*, int64_t);
    double (*vdot_f64)(const double*, const double*, int64_t);

    /* Sum reduction */
    float  (*vsum_f32)(const float*, int64_t);
    double (*vsum_f64)(const double*, int64_t);

    /* Max/Min reduction */
    float  (*vmax_f32)(const float*, int64_t);
    double (*vmax_f64)(const double*, int64_t);
    float  (*vmin_f32)(const float*, int64_t);
    double (*vmin_f64)(const double*, int64_t);

    /* Unary: sqrt, abs */
    void (*vsqrt_f32)(const float*, float*, int64_t);
    void (*vsqrt_f64)(const double*, double*, int64_t);
    void (*vabs_f32)(const float*, float*, int64_t);
    void (*vabs_f64)(const double*, double*, int64_t);

    /* Scale: dst = a * scalar */
    void (*vscale_f32)(const float*, float, float*, int64_t);
    void (*vscale_f64)(const double*, double, double*, int64_t);

} hala_simd_ops_t;

/* ── Global dispatch table (set at init) ────────────────────────── */
extern HALA_EXPORT hala_simd_ops_t hala_simd;

/* ── Init / query ───────────────────────────────────────────────── */
HALA_EXPORT void              hala_simd_init(void);
HALA_EXPORT hala_simd_flags_t hala_simd_detect(void);
HALA_EXPORT const char*       hala_simd_name(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SIMD_H */
