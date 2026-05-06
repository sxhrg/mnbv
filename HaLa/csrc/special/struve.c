/**
 * struve.c - Struve functions H_n(x) and L_n(x)
 *
 * H_0(x) = (2/pi) * integral_0^{pi/2} sin(x*cos(t)) dt
 * H_1(x) = (2/pi) * integral_0^{pi/2} sin^2(t)*sin(x*cos(t)) dt
 * L_n(x) = modified Struve function
 *
 * Small x: power series
 * Large x: asymptotic expansion
 * Pure C11, no external dependencies.
 */
#define HALA_BUILDING
#include "../include/hala_special_ext.h"
#include <string.h>
#include <stdint.h>

static double s_fabs(double x) {
    uint64_t b; memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r; memcpy(&r, &b, 8); return r;
}

static const double PI = 3.14159265358979323846;

/* Gamma function (simplified Lanczos for positive half-integers) */
static double s_gamma(double x) {
    if (x <= 0.0) return INFINITY;
    /* Use recurrence to reduce to [1,2] */
    double result = 1.0;
    double z = x;
    while (z > 2.0) { z -= 1.0; result *= z; }
    while (z < 1.0) { result /= z; z += 1.0; }
    /* Pade approximation for Gamma on [1,2] */
    double t = z - 1.0;
    double g = 1.0 - 0.5748646 * t + 0.9512363 * t * t - 0.6998588 * t * t * t
             + 0.4245549 * t * t * t * t - 0.1010678 * t * t * t * t * t;
    return result / g;
}

/* ═══════════════════════════════════════════════════════════════════
 * Struve H_0(x) via power series
 * H_0(x) = (2/pi) * sum_{k=0}^inf (-1)^k * (x/2)^{2k+1} / (Gamma(k+3/2))^2 * pi
 * Simplified: H_0(x) = (2x/pi) * sum_{k=0}^inf (-x^2/4)^k / ((1*3)*(3*5)*...*(2k+1)^2)
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_struve_h0(double x)
{
    double ax = s_fabs(x);
    if (ax < 20.0) {
        /* Power series */
        double x2 = x * x;
        double sum = 0.0;
        double term = 2.0 * x / PI;
        for (int k = 0; k <= 40; k++) {
            sum += term;
            double denom = (double)((2*k + 1) * (2*k + 3));
            term *= -x2 / denom;
            if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
        }
        return sum;
    }
    /* Asymptotic: H_0(x) ~ Y_0(x) + (2/pi) * (1/x - 1/x^3 + ...) */
    /* For large x, use first few terms of asymptotic */
    double inv_x = 1.0 / x;
    double inv_x2 = inv_x * inv_x;
    double asym = (2.0 / PI) * inv_x * (1.0 - inv_x2 * (1.0 - 9.0 * inv_x2));
    return asym;
}

/* ═══════════════════════════════════════════════════════════════════
 * Struve H_1(x)
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_struve_h1(double x)
{
    double ax = s_fabs(x);
    if (ax < 20.0) {
        double x2 = x * x;
        double sum = 0.0;
        double term = 2.0 * x2 / (3.0 * PI);
        for (int k = 0; k <= 40; k++) {
            sum += term;
            double denom = (double)((2*k + 3) * (2*k + 5));
            term *= -x2 / denom;
            if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
        }
        return sum;
    }
    /* Asymptotic */
    double inv_x = 1.0 / x;
    double inv_x2 = inv_x * inv_x;
    return (2.0 / PI) * (1.0 - inv_x2 * (3.0 - 45.0 * inv_x2));
}

/* ═══════════════════════════════════════════════════════════════════
 * Struve H_n(x) for integer order n >= 0
 * Power series: H_n(x) = sum_{k=0}^inf (-1)^k * (x/2)^{n+2k+1}
 *                         / (Gamma(k+3/2) * Gamma(k+n+3/2))
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_struve_hn(int n, double x)
{
    if (n == 0) return hala_sf_struve_h0(x);
    if (n == 1) return hala_sf_struve_h1(x);
    if (n < 0) return NAN;

    double x_half = x * 0.5;
    double x2_4 = -x * x * 0.25;
    double sum = 0.0;

    /* First term: (x/2)^{n+1} / (Gamma(3/2) * Gamma(n+3/2)) */
    double pow_x = 1.0;
    for (int i = 0; i < n + 1; i++) pow_x *= x_half;

    double g32 = s_gamma(1.5);
    double gn32 = s_gamma((double)n + 1.5);
    double term = pow_x / (g32 * gn32);

    for (int k = 0; k <= 50; k++) {
        sum += term;
        if (s_fabs(term) < 1e-17 * s_fabs(sum) && k > 0) break;
        double gk = s_gamma((double)k + 2.5);
        double gnk = s_gamma((double)(k + n) + 2.5);
        pow_x *= x2_4;
        term = pow_x / (gk * gnk);
    }

    return sum;
}

/* ═══════════════════════════════════════════════════════════════════
 * Modified Struve L_0(x) = -i * H_0(ix)
 * L_0(x) = (2/pi) * sum_{k=0}^inf (x/2)^{2k+1} / ((2k+1)!!)^2
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_struve_l0(double x)
{
    double x2 = x * x;
    double sum = 0.0;
    double term = 2.0 * x / PI;
    for (int k = 0; k <= 50; k++) {
        sum += term;
        double denom = (double)((2*k + 1) * (2*k + 3));
        term *= x2 / denom;  /* no minus sign for modified */
        if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
    }
    return sum;
}

double hala_sf_struve_l1(double x)
{
    double x2 = x * x;
    double sum = 0.0;
    double term = 2.0 * x2 / (3.0 * PI);
    for (int k = 0; k <= 50; k++) {
        sum += term;
        double denom = (double)((2*k + 3) * (2*k + 5));
        term *= x2 / denom;
        if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
    }
    return sum;
}
