/**
 * elliptic.cpp - Complete elliptic integrals
 *
 * Implements: ellipk (K(m)), ellipe (E(m))
 *
 * Uses the arithmetic-geometric mean (AGM) iteration, which
 * converges quadratically and is the standard high-accuracy method.
 *
 * Parameter convention: m = k^2 (the "parameter", not the modulus k).
 *   K(m) = integral_0^{pi/2} 1/sqrt(1 - m*sin^2(t)) dt
 *   E(m) = integral_0^{pi/2} sqrt(1 - m*sin^2(t)) dt
 * Valid for 0 <= m < 1 for K, and 0 <= m <= 1 for E.
 */
#define HALA_BUILDING
#include "hala_special.h"

#include <cmath>
#include <cfloat>

/* ── Constants ─────────────────────────────────────────────────── */

static const double HALA_PI_HALF = 1.5707963267948966192;

/* ── Complete elliptic integral K(m) via AGM ──────────────────── */

/*
 * K(m) = pi / (2 * AGM(1, sqrt(1-m)))
 *
 * The AGM iteration:
 *   a_0 = 1,  b_0 = sqrt(1-m)
 *   a_{n+1} = (a_n + b_n) / 2
 *   b_{n+1} = sqrt(a_n * b_n)
 * converges to AGM(1, sqrt(1-m)).
 */
static double ellipk_impl(double m) {
    if (m < 0.0) return NAN;
    if (m >= 1.0) return HUGE_VAL; /* K diverges as m -> 1 */
    if (m == 0.0) return HALA_PI_HALF;

    double a = 1.0;
    double b = sqrt(1.0 - m);

    for (int i = 0; i < 100; i++) {
        double a_new = 0.5 * (a + b);
        double b_new = sqrt(a * b);
        if (fabs(a_new - b_new) < DBL_EPSILON * a_new) {
            a = a_new;
            break;
        }
        a = a_new;
        b = b_new;
    }

    return HALA_PI_HALF / a;
}

/* ── Complete elliptic integral E(m) via AGM ──────────────────── */

/*
 * E(m) is computed alongside K(m) using the AGM with the
 * accumulated correction:
 *
 *   a_0 = 1, b_0 = sqrt(1-m), c_0 = sqrt(m)
 *   a_{n+1} = (a_n + b_n) / 2
 *   c_{n+1} = (a_n - b_n) / 2
 *   b_{n+1} = sqrt(a_n * b_n)
 *
 *   E(m) = K(m) * (1 - sum_{n=0}^{inf} 2^{n-1} * c_n^2)
 *        = (pi / (2*AGM)) * (1 - sum_{n=0}^{inf} 2^n * c_n^2 / 2)
 *
 * More precisely:
 *   E(m) = (pi/(2*a_N)) * (1 - sum_{n=1}^{N} 2^{n-1} * c_n^2)
 * where the sum starts from n=1 (c_0^2 is not halved the same way).
 *
 * Standard formulation:
 *   E = K * (1 - (1/2)*sum_{n=0}^N 2^n * c_n^2)
 */
static double ellipe_impl(double m) {
    if (m < 0.0) return NAN;
    if (m == 0.0) return HALA_PI_HALF;
    if (m == 1.0) return 1.0;
    if (m > 1.0) return NAN;

    double a = 1.0;
    double b = sqrt(1.0 - m);
    double c = sqrt(m);

    double sum_c2 = c * c; /* 2^0 * c_0^2 */
    double pow2 = 1.0;     /* 2^n, starting at n=0 -> 1 */

    for (int n = 0; n < 100; n++) {
        double a_new = 0.5 * (a + b);
        double b_new = sqrt(a * b);
        double c_new = 0.5 * (a - b);

        pow2 *= 2.0;
        sum_c2 += pow2 * c_new * c_new;

        a = a_new;
        b = b_new;
        c = c_new;

        if (fabs(c) < DBL_EPSILON * a) break;
    }

    double K = HALA_PI_HALF / a;
    return K * (1.0 - 0.5 * sum_c2);
}

/* ── Exported functions ───────────────────────────────────────── */

extern "C" {

HALA_EXPORT double hala_ellipk(double m) {
    if (std::isnan(m)) return NAN;
    return ellipk_impl(m);
}

HALA_EXPORT double hala_ellipe(double m) {
    if (std::isnan(m)) return NAN;
    return ellipe_impl(m);
}

} /* extern "C" */
