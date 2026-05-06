/**
 * float_utils.c - IEEE 754 bit-level utilities for HaLa
 *
 * Implements float classification, bit decomposition/recomposition,
 * ULP distance, next_up/next_down, software rounding, and safe comparison.
 * Pure C11, no external library dependencies beyond stdint/string.
 *
 * All public functions match the signatures in hala_float_model.h.
 */
#define HALA_BUILDING
#include "../include/hala_float_model.h"
#include <string.h>
#include <stdint.h>
#include <limits.h>

/* ── Bit-cast helpers (strict-alias safe via memcpy) ────────────── */
static inline uint32_t f32_to_bits(float x) {
    uint32_t b; memcpy(&b, &x, 4); return b;
}
static inline float bits_to_f32(uint32_t b) {
    float x; memcpy(&x, &b, 4); return x;
}
static inline uint64_t f64_to_bits(double x) {
    uint64_t b; memcpy(&b, &x, 8); return b;
}
static inline double bits_to_f64(uint64_t b) {
    double x; memcpy(&x, &b, 8); return x;
}

/* ═══════════════════════════════════════════════════════════════════
 * Float classification
 * ═══════════════════════════════════════════════════════════════════ */

hala_fp_class_t hala_fp_classify_f32(float x)
{
    uint32_t u    = f32_to_bits(x);
    uint32_t sign = u >> 31;
    uint32_t exp  = (u >> 23) & 0xFFu;
    uint32_t mant = u & 0x7FFFFFu;

    if (exp == 0xFFu) {
        if (mant == 0)
            return sign ? HALA_FP_NEGATIVE_INFINITE : HALA_FP_INFINITE;
        if (mant & 0x400000u) return HALA_FP_QUIET_NAN;
        return HALA_FP_SIGNALING_NAN;
    }
    if (exp == 0) {
        if (mant == 0)
            return sign ? HALA_FP_NEGATIVE_ZERO : HALA_FP_ZERO;
        return sign ? HALA_FP_NEGATIVE_SUBNORMAL : HALA_FP_SUBNORMAL;
    }
    return sign ? HALA_FP_NEGATIVE_NORMAL : HALA_FP_NORMAL;
}

hala_fp_class_t hala_fp_classify_f64(double x)
{
    uint64_t u    = f64_to_bits(x);
    uint32_t sign = (uint32_t)(u >> 63);
    uint32_t exp  = (uint32_t)((u >> 52) & 0x7FFu);
    uint64_t mant = u & UINT64_C(0x000FFFFFFFFFFFFF);

    if (exp == 0x7FFu) {
        if (mant == 0)
            return sign ? HALA_FP_NEGATIVE_INFINITE : HALA_FP_INFINITE;
        if (mant & UINT64_C(0x0008000000000000)) return HALA_FP_QUIET_NAN;
        return HALA_FP_SIGNALING_NAN;
    }
    if (exp == 0) {
        if (mant == 0)
            return sign ? HALA_FP_NEGATIVE_ZERO : HALA_FP_ZERO;
        return sign ? HALA_FP_NEGATIVE_SUBNORMAL : HALA_FP_SUBNORMAL;
    }
    return sign ? HALA_FP_NEGATIVE_NORMAL : HALA_FP_NORMAL;
}

/* ── Internal NaN/Inf predicates (used below) ───────────────────── */

static inline int s_is_nan_f32(float x) {
    hala_fp_class_t c = hala_fp_classify_f32(x);
    return c == HALA_FP_QUIET_NAN || c == HALA_FP_SIGNALING_NAN;
}
static inline int s_is_nan_f64(double x) {
    hala_fp_class_t c = hala_fp_classify_f64(x);
    return c == HALA_FP_QUIET_NAN || c == HALA_FP_SIGNALING_NAN;
}
static inline int s_is_inf_f64(double x) {
    hala_fp_class_t c = hala_fp_classify_f64(x);
    return c == HALA_FP_INFINITE || c == HALA_FP_NEGATIVE_INFINITE;
}
static inline int s_is_finite_f64(double x) {
    uint32_t exp = (uint32_t)((f64_to_bits(x) >> 52) & 0x7FFu);
    return exp != 0x7FFu;
}
static inline double s_abs_f64(double x) {
    return bits_to_f64(f64_to_bits(x) & UINT64_C(0x7FFFFFFFFFFFFFFF));
}
static int s_is_even_integer_f64(double x) {
    double ax = s_abs_f64(x);
    if (ax < 1.0 || ax >= 9007199254740992.0) {
        return 1;
    }
    return ((((int64_t)x) & 1LL) == 0LL) ? 1 : 0;
}

/* ================================================================
 * Bit decomposition / composition
 * ================================================================ */

hala_status_t hala_fp_decompose_f32(float x, hala_fp_bits_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    uint32_t u = f32_to_bits(x);
    out->raw_bits     = (uint64_t)u;
    out->sign         = (int32_t)(u >> 31);
    out->exponent_raw = (int32_t)((u >> 23) & 0xFFu);
    out->exponent     = out->exponent_raw - 127;
    out->mantissa     = (uint64_t)(u & 0x7FFFFFu);
    out->is_normal    = (out->exponent_raw != 0 && out->exponent_raw != 0xFF) ? 1 : 0;
    return HALA_OK;
}

hala_status_t hala_fp_decompose_f64(double x, hala_fp_bits_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    uint64_t u = f64_to_bits(x);
    out->raw_bits     = u;
    out->sign         = (int32_t)(u >> 63);
    out->exponent_raw = (int32_t)((u >> 52) & 0x7FFu);
    out->exponent     = out->exponent_raw - 1023;
    out->mantissa     = u & UINT64_C(0x000FFFFFFFFFFFFF);
    out->is_normal    = (out->exponent_raw != 0 && out->exponent_raw != 0x7FF) ? 1 : 0;
    return HALA_OK;
}

hala_status_t hala_fp_compose_f32(const hala_fp_bits_t* bits, float* out)
{
    if (!bits || !out) return HALA_ERR_NULL_PTR;
    uint32_t u = ((uint32_t)(bits->sign & 1) << 31)
               | ((uint32_t)(bits->exponent_raw & 0xFF) << 23)
               | ((uint32_t)(bits->mantissa & 0x7FFFFFu));
    *out = bits_to_f32(u);
    return HALA_OK;
}

hala_status_t hala_fp_compose_f64(const hala_fp_bits_t* bits, double* out)
{
    if (!bits || !out) return HALA_ERR_NULL_PTR;
    uint64_t u = ((uint64_t)(bits->sign & 1) << 63)
               | ((uint64_t)(bits->exponent_raw & 0x7FFu) << 52)
               | (bits->mantissa & UINT64_C(0x000FFFFFFFFFFFFF));
    *out = bits_to_f64(u);
    return HALA_OK;
}

/* ================================================================
 * ULP distance
 * ================================================================ */

static inline int32_t s_f32_ordered(uint32_t u) {
    if (u & 0x80000000u) return (int32_t)(~u + 1u);
    return (int32_t)u;
}
static inline int64_t s_f64_ordered(uint64_t u) {
    if (u & UINT64_C(0x8000000000000000)) return (int64_t)(~u + UINT64_C(1));
    return (int64_t)u;
}

hala_status_t hala_fp_ulp_distance_f32(float a, float b, int64_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    if (s_is_nan_f32(a) || s_is_nan_f32(b)) { *out = INT64_MAX; return HALA_OK; }
    uint32_t ba = f32_to_bits(a), bb = f32_to_bits(b);
    if ((ba & 0x7FFFFFFFu) == 0) ba = 0;
    if ((bb & 0x7FFFFFFFu) == 0) bb = 0;
    *out = (int64_t)s_f32_ordered(bb) - (int64_t)s_f32_ordered(ba);
    return HALA_OK;
}

hala_status_t hala_fp_ulp_distance_f64(double a, double b, int64_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    if (s_is_nan_f64(a) || s_is_nan_f64(b)) { *out = INT64_MAX; return HALA_OK; }
    uint64_t ba = f64_to_bits(a), bb = f64_to_bits(b);
    if ((ba & UINT64_C(0x7FFFFFFFFFFFFFFF)) == 0) ba = 0;
    if ((bb & UINT64_C(0x7FFFFFFFFFFFFFFF)) == 0) bb = 0;
    *out = s_f64_ordered(bb) - s_f64_ordered(ba);
    return HALA_OK;
}

/* Internal linkage used by float_model.c */
int64_t hala_fp_ulp_dist_f64(double a, double b)
{
    int64_t d = 0;
    hala_fp_ulp_distance_f64(a, b, &d);
    return d;
}

/* ================================================================
 * ULP size at x
 * ================================================================ */

hala_status_t hala_fp_ulp_of_f32(float x, float* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    hala_fp_class_t c = hala_fp_classify_f32(x);
    if (c == HALA_FP_QUIET_NAN || c == HALA_FP_SIGNALING_NAN) {
        *out = bits_to_f32(0x7FC00000u); return HALA_OK;
    }
    if (c == HALA_FP_INFINITE || c == HALA_FP_NEGATIVE_INFINITE) {
        *out = bits_to_f32(0x7F800000u); return HALA_OK;
    }
    uint32_t u  = f32_to_bits(x) & 0x7FFFFFFFu;
    float    hi = bits_to_f32(u + 1u);
    float    lo = bits_to_f32(u);
    float    d  = hi - lo;
    *out = d < 0.0f ? -d : d;
    return HALA_OK;
}

hala_status_t hala_fp_ulp_of_f64(double x, double* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    hala_fp_class_t c = hala_fp_classify_f64(x);
    if (c == HALA_FP_QUIET_NAN || c == HALA_FP_SIGNALING_NAN) {
        *out = bits_to_f64(UINT64_C(0x7FF8000000000000)); return HALA_OK;
    }
    if (c == HALA_FP_INFINITE || c == HALA_FP_NEGATIVE_INFINITE) {
        *out = bits_to_f64(UINT64_C(0x7FF0000000000000)); return HALA_OK;
    }
    uint64_t u  = f64_to_bits(x) & UINT64_C(0x7FFFFFFFFFFFFFFF);
    double   hi = bits_to_f64(u + UINT64_C(1));
    double   lo = bits_to_f64(u);
    double   d  = hi - lo;
    *out = d < 0.0 ? -d : d;
    return HALA_OK;
}

/* ================================================================
 * next_up / next_down  (no math.h nextafter)
 * ================================================================ */

hala_status_t hala_fp_next_up_f32(float x, float* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    uint32_t u   = f32_to_bits(x);
    uint32_t exp = (u >> 23) & 0xFFu;
    uint32_t man = u & 0x7FFFFFu;
    if (exp == 0xFFu && man != 0)   { *out = x; return HALA_OK; } /* NaN */
    if (exp == 0xFFu && !(u >> 31)) { *out = x; return HALA_OK; } /* +Inf */
    if (u == 0x80000000u) { *out = bits_to_f32(0x00000001u); return HALA_OK; } /* -0 */
    *out = (u >> 31) ? bits_to_f32(u - 1u) : bits_to_f32(u + 1u);
    return HALA_OK;
}

hala_status_t hala_fp_next_down_f32(float x, float* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    uint32_t u   = f32_to_bits(x);
    uint32_t exp = (u >> 23) & 0xFFu;
    uint32_t man = u & 0x7FFFFFu;
    if (exp == 0xFFu && man != 0)  { *out = x; return HALA_OK; } /* NaN */
    if (exp == 0xFFu && (u >> 31)) { *out = x; return HALA_OK; } /* -Inf */
    if (u == 0x00000000u) { *out = bits_to_f32(0x80000001u); return HALA_OK; } /* +0 */
    *out = (u >> 31) ? bits_to_f32(u + 1u) : bits_to_f32(u - 1u);
    return HALA_OK;
}

hala_status_t hala_fp_next_up_f64(double x, double* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    uint64_t u   = f64_to_bits(x);
    uint32_t exp = (uint32_t)((u >> 52) & 0x7FFu);
    uint64_t man = u & UINT64_C(0x000FFFFFFFFFFFFF);
    if (exp == 0x7FFu && man != 0)   { *out = x; return HALA_OK; }
    if (exp == 0x7FFu && !(u >> 63)) { *out = x; return HALA_OK; }
    if (u == UINT64_C(0x8000000000000000)) {
        *out = bits_to_f64(UINT64_C(0x0000000000000001)); return HALA_OK;
    }
    *out = (u >> 63) ? bits_to_f64(u - UINT64_C(1))
                     : bits_to_f64(u + UINT64_C(1));
    return HALA_OK;
}

hala_status_t hala_fp_next_down_f64(double x, double* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    uint64_t u   = f64_to_bits(x);
    uint32_t exp = (uint32_t)((u >> 52) & 0x7FFu);
    uint64_t man = u & UINT64_C(0x000FFFFFFFFFFFFF);
    if (exp == 0x7FFu && man != 0)  { *out = x; return HALA_OK; }
    if (exp == 0x7FFu && (u >> 63)) { *out = x; return HALA_OK; }
    if (u == UINT64_C(0x0000000000000000)) {
        *out = bits_to_f64(UINT64_C(0x8000000000000001)); return HALA_OK;
    }
    *out = (u >> 63) ? bits_to_f64(u + UINT64_C(1))
                     : bits_to_f64(u - UINT64_C(1));
    return HALA_OK;
}

/* ================================================================
 * Software rounding (independent of FPU state)
 * ================================================================ */

static double s_trunc_f64(double x)
{
    uint64_t u   = f64_to_bits(x);
    int32_t  exp = (int32_t)((u >> 52) & 0x7FFu) - 1023;
    if (exp < 0)   return bits_to_f64(u & UINT64_C(0x8000000000000000));
    if (exp >= 52) return x;
    uint64_t mask = ~((UINT64_C(1) << (52 - exp)) - UINT64_C(1));
    return bits_to_f64(u & mask);
}

double hala_fp_round_toward_zero_f64(double x)
{
    if (!s_is_finite_f64(x)) {
        return x;
    }
    return s_trunc_f64(x);
}

double hala_fp_round_toward_pos_inf_f64(double x)
{
    double t;

    if (!s_is_finite_f64(x)) {
        return x;
    }
    t = s_trunc_f64(x);
    if (x > 0.0 && t != x) {
        t += 1.0;
    }
    return t;
}

double hala_fp_round_toward_neg_inf_f64(double x)
{
    double t;

    if (!s_is_finite_f64(x)) {
        return x;
    }
    t = s_trunc_f64(x);
    if (x < 0.0 && t != x) {
        t -= 1.0;
    }
    return t;
}

double hala_fp_round_nearest_even_f64(double x)
{
    double t;
    double frac;
    double abs_frac;

    if (!s_is_finite_f64(x)) {
        return x;
    }

    t = s_trunc_f64(x);
    frac = x - t;
    abs_frac = s_abs_f64(frac);
    if (abs_frac < 0.5) {
        return t;
    }
    if (abs_frac > 0.5) {
        return (x > 0.0) ? (t + 1.0) : (t - 1.0);
    }
    return s_is_even_integer_f64(t) ? t : ((x > 0.0) ? (t + 1.0) : (t - 1.0));
}

/* ================================================================
 * Safe comparison utilities
 * ================================================================ */

bool hala_fp_safe_eq_f64(double a, double b, double epsilon)
{
    uint64_t ba;
    uint64_t bb;

    if (epsilon < 0.0) {
        epsilon = -epsilon;
    }
    if (s_is_nan_f64(a) || s_is_nan_f64(b)) {
        return false;
    }

    ba = f64_to_bits(a);
    bb = f64_to_bits(b);
    if ((ba & UINT64_C(0x7FFFFFFFFFFFFFFF)) == 0 &&
        (bb & UINT64_C(0x7FFFFFFFFFFFFFFF)) == 0) {
        return true;
    }
    if (ba == bb) {
        return true;
    }
    if (s_is_inf_f64(a) || s_is_inf_f64(b)) {
        return false;
    }
    return s_abs_f64(a - b) <= epsilon;
}

double hala_fp_epsilon_at_f64(double x)
{
    double next = 0.0;
    hala_fp_class_t c = hala_fp_classify_f64(x);

    if (c == HALA_FP_QUIET_NAN || c == HALA_FP_SIGNALING_NAN) {
        return bits_to_f64(UINT64_C(0x7FF8000000000000));
    }
    if (c == HALA_FP_INFINITE || c == HALA_FP_NEGATIVE_INFINITE) {
        return bits_to_f64(UINT64_C(0x7FF0000000000000));
    }

    (void)hala_fp_next_up_f64(x, &next);
    return s_abs_f64(next - x);
}

/* ================================================================
 * Convenience predicates (declared in header as bool-returning)
 * ================================================================ */

bool hala_fp_is_nan_f32(float x) {
    hala_fp_class_t c = hala_fp_classify_f32(x);
    return c == HALA_FP_QUIET_NAN || c == HALA_FP_SIGNALING_NAN;
}
bool hala_fp_is_nan_f64(double x) {
    hala_fp_class_t c = hala_fp_classify_f64(x);
    return c == HALA_FP_QUIET_NAN || c == HALA_FP_SIGNALING_NAN;
}
bool hala_fp_is_inf_f32(float x) {
    hala_fp_class_t c = hala_fp_classify_f32(x);
    return c == HALA_FP_INFINITE || c == HALA_FP_NEGATIVE_INFINITE;
}
bool hala_fp_is_inf_f64(double x) {
    hala_fp_class_t c = hala_fp_classify_f64(x);
    return c == HALA_FP_INFINITE || c == HALA_FP_NEGATIVE_INFINITE;
}
bool hala_fp_is_finite_f32(float x) {
    return ((f32_to_bits(x) >> 23) & 0xFFu) != 0xFFu;
}
bool hala_fp_is_finite_f64(double x) {
    return ((uint32_t)((f64_to_bits(x) >> 52) & 0x7FFu)) != 0x7FFu;
}
bool hala_fp_is_subnormal_f32(float x) {
    return hala_fp_classify_f32(x) == HALA_FP_SUBNORMAL ||
           hala_fp_classify_f32(x) == HALA_FP_NEGATIVE_SUBNORMAL;
}
bool hala_fp_is_subnormal_f64(double x) {
    return hala_fp_classify_f64(x) == HALA_FP_SUBNORMAL ||
           hala_fp_classify_f64(x) == HALA_FP_NEGATIVE_SUBNORMAL;
}

/* ================================================================
 * ULP distance — simple value-returning variants (declared in header)
 * ================================================================ */

int64_t hala_fp_ulp_dist_f32(float a, float b)
{
    int64_t d = 0;
    hala_fp_ulp_distance_f32(a, b, &d);
    return d;
}
