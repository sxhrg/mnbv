/**
 * erf.cpp - Error function family
 *
 * Implements: erf, erfc, erfinv, erf_arr, erfc_arr
 */
#include "hala_special.h"

#include <cmath>
#include <cfloat>

/* ── Constants ─────────────────────────────────────────────────── */

static const double HALA_SQRT_PI_INV = 0.5641895835477562869; /* 1/sqrt(pi) */

/* ── erf(x): Abramowitz & Stegun 7.1.26 rational approximation ── */

/*
 * For |x| <= 0.5: use the Taylor/Maclaurin series
 *   erf(x) = (2/sqrt(pi)) * (x - x^3/3 + x^5/10 - x^7/42 + ...)
 *
 * For 0.5 < |x| < 4.0: Abramowitz & Stegun 7.1.26
 *   erf(x) ~ 1 - (a1*t + a2*t^2 + a3*t^3 + a4*t^4 + a5*t^5) * exp(-x^2)
 *   where t = 1/(1 + p*x), p = 0.3275911
 *
 * For |x| >= 4.0: erf(x) is essentially +/-1
 */

static double erf_impl(double x) {
    return std::erf(x);
}

/* ── erfc(x): complementary error function ────────────────────── */

/*
 * For small |x|: erfc(x) = 1 - erf(x)
 * For large x > 4: use asymptotic expansion
 *   erfc(x) ~ exp(-x^2)/(x*sqrt(pi)) * (1 - 1/(2x^2) + 3/(4x^4) - ...)
 */
static double erfc_impl(double x) {
    return std::erfc(x);
}

/* ── erfinv(x): inverse error function ────────────────────────── */

/*
 * Rational approximation for erfinv.
 * Split into regions for accuracy:
 *   |x| <= 0.7: central region, direct rational approx
 *   0.7 < |x| < 1: tail region, use w = sqrt(-ln((1-|x|)/2))
 */
static double erfinv_impl(double x) {
    if (x == 0.0) return 0.0;
    if (x > 1.0 || x < -1.0) return NAN;
    if (x == 1.0) return HUGE_VAL;
    if (x == -1.0) return -HUGE_VAL;
    if (std::isnan(x)) return NAN;

    const double a = 0.147;
    const double ln1mp2 = std::log(1.0 - x * x);
    const double s = (x < 0.0) ? -1.0 : 1.0;
    const double t1 = 2.0 / (M_PI * a) + 0.5 * ln1mp2;
    const double t2 = ln1mp2 / a;
    double result = s * std::sqrt(std::sqrt(t1 * t1 - t2) - t1);

    for (int i = 0; i < 6; ++i) {
        const double err = std::erf(result) - x;
        const double deriv = 2.0 * HALA_SQRT_PI_INV * std::exp(-(result * result));
        if (std::fabs(deriv) < 1e-16) break;
        const double step = err / deriv;
        result -= step;
        if (std::fabs(step) < 1e-14 * (1.0 + std::fabs(result))) break;
    }

    return result;
}

/* ── Exported functions ───────────────────────────────────────── */

extern "C" {

HALA_EXPORT double hala_erf(double x) {
    if (std::isnan(x)) return NAN;
    if (std::isinf(x)) return (x > 0.0) ? 1.0 : -1.0;
    return erf_impl(x);
}

HALA_EXPORT double hala_erfc(double x) {
    if (std::isnan(x)) return NAN;
    if (std::isinf(x)) return (x > 0.0) ? 0.0 : 2.0;
    return erfc_impl(x);
}

HALA_EXPORT double hala_erfinv(double x) {
    return erfinv_impl(x);
}

/* ── Array versions ────────────────────────────────────────────── */

/*
 * Helper: apply a scalar double->double function element-wise
 * to an array, producing an f64 output array.
 */
static hala_array_t* apply_f64_unary(const hala_array_t* x,
                                     double (*fn)(double)) {
    if (!x) return NULL;

    hala_array_t* out = hala_array_empty(x->ndim, x->shape, HALA_F64);
    if (!out) return NULL;

    const hala_array_t* src = x;
    hala_array_t* tmp = NULL;
    if (x->dtype != HALA_F64) {
        tmp = hala_array_astype(x, HALA_F64);
        if (!tmp) { hala_array_decref(out); return NULL; }
        src = tmp;
    }

    if (hala_array_is_contiguous(src)) {
        const double* sp = (const double*)src->data;
        double* dp = (double*)out->data;
        for (int64_t i = 0; i < out->size; i++) {
            dp[i] = fn(sp[i]);
        }
    } else {
        for (int64_t i = 0; i < out->size; i++) {
            double v = hala_array_get_f64(src, i);
            hala_array_set_f64(out, i, fn(v));
        }
    }

    if (tmp) hala_array_decref(tmp);
    return out;
}

HALA_EXPORT hala_array_t* hala_erf_arr(const hala_array_t* x) {
    return apply_f64_unary(x, hala_erf);
}

HALA_EXPORT hala_array_t* hala_erfc_arr(const hala_array_t* x) {
    return apply_f64_unary(x, hala_erfc);
}

} /* extern "C" */
