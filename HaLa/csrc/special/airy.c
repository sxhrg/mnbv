/**
 * airy.c - Airy functions Ai(x), Bi(x) and derivatives
 *
 * Ai(x): for x<0 oscillatory via asymptotic, for x>0 exponentially decaying
 * Bi(x): for x<0 oscillatory, for x>0 exponentially growing
 *
 * Small |x|: Taylor series around 0
 * Large x>0: asymptotic expansion
 * Large x<0: asymptotic oscillatory form
 */
#define HALA_BUILDING
#include "../include/hala_special_ext.h"
#include <string.h>
#include <stdint.h>

static double s_fabs(double x)
{
    uint64_t b; memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r; memcpy(&r, &b, 8);
    return r;
}

/* sqrt via Newton (no libm) */
static double s_sqrt(double x)
{
    if (x <= 0.0) return 0.0;
    uint64_t bits; memcpy(&bits, &x, 8);
    bits = (bits >> 1) + UINT64_C(0x1FF8000000000000);
    double g; memcpy(&g, &bits, 8);
    for (int i = 0; i < 6; i++) g = 0.5 * (g + x / g);
    return g;
}

/* exp via Taylor (no libm) - reasonable for |x| < 700 */
static double s_exp(double x)
{
    if (x > 709.0) return INFINITY;
    if (x < -745.0) return 0.0;
    /* Range reduction: x = k*ln2 + r, |r| <= ln2/2 */
    double ln2 = 0.6931471805599453;
    int k = (int)(x / ln2 + (x >= 0 ? 0.5 : -0.5));
    double r = x - k * ln2;
    /* Taylor: exp(r) = 1 + r + r^2/2 + ... */
    double term = 1.0, sum = 1.0;
    for (int i = 1; i <= 25; i++) {
        term *= r / i;
        sum += term;
        if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
    }
    /* Multiply by 2^k */
    if (k >= 0) {
        for (int i = 0; i < k; i++) sum *= 2.0;
    } else {
        for (int i = 0; i < -k; i++) sum *= 0.5;
    }
    return sum;
}

/* sin/cos via Taylor */
static double s_sin(double x)
{
    double pi = 3.14159265358979323846;
    /* Range reduce to [-pi, pi] */
    double y = x - ((int)(x / (2.0 * pi))) * 2.0 * pi;
    if (y > pi) y -= 2.0 * pi;
    if (y < -pi) y += 2.0 * pi;
    double term = y, sum = y;
    double y2 = y * y;
    for (int i = 1; i <= 20; i++) {
        term *= -y2 / ((2*i) * (2*i + 1));
        sum += term;
        if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
    }
    return sum;
}

static double s_cos(double x)
{
    double pi = 3.14159265358979323846;
    double y = x - ((int)(x / (2.0 * pi))) * 2.0 * pi;
    if (y > pi) y -= 2.0 * pi;
    if (y < -pi) y += 2.0 * pi;
    double term = 1.0, sum = 1.0;
    double y2 = y * y;
    for (int i = 1; i <= 20; i++) {
        term *= -y2 / ((2*i - 1) * (2*i));
        sum += term;
        if (s_fabs(term) < 1e-17 * s_fabs(sum)) break;
    }
    return sum;
}

/* pow via exp(b*ln(a)) - for positive a */
static double s_ln(double x)
{
    if (x <= 0.0) return -INFINITY;
    /* Decompose: x = m * 2^e, 0.5 <= m < 1 */
    uint64_t bits; memcpy(&bits, &x, 8);
    int32_t exp_raw = (int32_t)((bits >> 52) & 0x7FF) - 1023;
    /* Set exponent to 0 (bias 1023) -> range [1,2) */
    uint64_t m_bits = (bits & UINT64_C(0x000FFFFFFFFFFFFF)) | UINT64_C(0x3FF0000000000000);
    double m; memcpy(&m, &m_bits, 8);
    /* ln(x) = exp_raw * ln(2) + ln(m), m in [1,2) */
    /* ln(m) via series: ln(1+t) = t - t^2/2 + t^3/3 - ... for t = m-1 */
    double t = m - 1.0;
    double sum = 0.0, term = t;
    for (int i = 1; i <= 40; i++) {
        sum += term / i;
        term *= -t;
        if (s_fabs(term / i) < 1e-17) break;
    }
    return sum + exp_raw * 0.6931471805599453;
}

static double s_pow(double a, double b)
{
    if (a <= 0.0) return 0.0;
    return s_exp(b * s_ln(a));
}

/* Ai(0) = 1/(3^{2/3} * Gamma(2/3)) ≈ 0.35502805388781724 */
/* Bi(0) = 1/(3^{1/6} * Gamma(2/3)) ≈ 0.61492662744600074 */

static const double AI_0 = 0.35502805388781723926;
static const double BI_0 = 0.61492662744600073515;
static const double AI_PRIME_0 = -0.25881940379280679840;
static const double BI_PRIME_0 = 0.44828835735382635791;

static void airy_series_eval(double x, double a0, double a1, double* y, double* dy)
{
    long double coeffs[160];
    long double value = 0.0L;
    long double deriv = 0.0L;
    long double x_ld = (long double)x;
    long double x_pow = 1.0L;
    long double x_pow_prev = 1.0L;

    memset(coeffs, 0, sizeof(coeffs));
    coeffs[0] = (long double)a0;
    coeffs[1] = (long double)a1;
    coeffs[2] = 0.0L;
    for (int n = 1; n <= 150; ++n) {
        coeffs[n + 2] = coeffs[n - 1] / ((long double)(n + 2) * (long double)(n + 1));
    }

    for (int n = 0; n < 153; ++n) {
        long double term = coeffs[n] * x_pow;
        value += term;
        if (n > 0) {
            deriv += (long double)n * coeffs[n] * x_pow_prev;
        }
        if (fabsl(term) < 1e-24L && n > 12) {
            break;
        }
        x_pow_prev = x_pow;
        x_pow *= x_ld;
    }

    if (x == 0.0) {
        deriv = (long double)a1;
    }
    if (y) *y = (double)value;
    if (dy) *dy = (double)deriv;
}

static double airy_ai_taylor(double x)
{
    double y = 0.0;
    airy_series_eval(x, AI_0, AI_PRIME_0, &y, NULL);
    return y;
}

static double airy_bi_taylor(double x)
{
    double y = 0.0;
    airy_series_eval(x, BI_0, BI_PRIME_0, &y, NULL);
    return y;
}

static double airy_ai_prime_taylor(double x)
{
    double dy = 0.0;
    airy_series_eval(x, AI_0, AI_PRIME_0, NULL, &dy);
    return dy;
}

static double airy_bi_prime_taylor(double x)
{
    double dy = 0.0;
    airy_series_eval(x, BI_0, BI_PRIME_0, NULL, &dy);
    return dy;
}

static void airy_asymptotic_corrections(double zeta, double* u_ai, double* u_bi,
                                        double* u_aip, double* u_bip)
{
    double inv = (zeta > 1e-12) ? (1.0 / zeta) : 0.0;
    double inv2 = inv * inv;

    if (u_ai) {
        *u_ai = 1.0 - (5.0 / 48.0) * inv + (385.0 / 4608.0) * inv2;
    }
    if (u_bi) {
        *u_bi = 1.0 + (5.0 / 48.0) * inv + (385.0 / 4608.0) * inv2;
    }
    if (u_aip) {
        *u_aip = 1.0 + (7.0 / 48.0) * inv - (455.0 / 4608.0) * inv2;
    }
    if (u_bip) {
        *u_bip = 1.0 - (7.0 / 48.0) * inv - (455.0 / 4608.0) * inv2;
    }
}

double hala_sf_airy_ai(double x)
{
    if (s_fabs(x) < 5.0) return airy_ai_taylor(x);

    if (x > 0.0) {
        /* Asymptotic for large positive x: Ai(x) ~ exp(-zeta)/(2*sqrt(pi)*x^{1/4}) */
        double zeta = (2.0 / 3.0) * s_pow(x, 1.5);
        double pi = 3.14159265358979323846;
        double prefactor = 1.0 / (2.0 * s_sqrt(pi) * s_pow(x, 0.25));
        double corr = 1.0;
        airy_asymptotic_corrections(zeta, &corr, NULL, NULL, NULL);
        return prefactor * corr * s_exp(-zeta);
    } else {
        /* Asymptotic for large negative x: oscillatory */
        double ax = -x;
        double zeta = (2.0 / 3.0) * s_pow(ax, 1.5);
        double pi = 3.14159265358979323846;
        double prefactor = 1.0 / (s_sqrt(pi) * s_pow(ax, 0.25));
        double phase = zeta + pi / 4.0;
        double corr = (zeta > 1e-12) ? (5.0 / (48.0 * zeta)) : 0.0;
        return prefactor * (s_sin(phase) - corr * s_cos(phase));
    }
}

double hala_sf_airy_bi(double x)
{
    if (s_fabs(x) < 5.0) return airy_bi_taylor(x);

    if (x > 0.0) {
        double zeta = (2.0 / 3.0) * s_pow(x, 1.5);
        double pi = 3.14159265358979323846;
        double prefactor = 1.0 / (s_sqrt(pi) * s_pow(x, 0.25));
        double corr = 1.0;
        airy_asymptotic_corrections(zeta, NULL, &corr, NULL, NULL);
        return prefactor * corr * s_exp(zeta);
    } else {
        double ax = -x;
        double zeta = (2.0 / 3.0) * s_pow(ax, 1.5);
        double pi = 3.14159265358979323846;
        double prefactor = 1.0 / (s_sqrt(pi) * s_pow(ax, 0.25));
        double phase = zeta + pi / 4.0;
        double corr = (zeta > 1e-12) ? (5.0 / (48.0 * zeta)) : 0.0;
        return prefactor * (s_cos(phase) + corr * s_sin(phase));
    }
}

double hala_sf_airy_ai_prime(double x)
{
    if (s_fabs(x) < 5.0) return airy_ai_prime_taylor(x);

    if (x > 0.0) {
        double zeta = (2.0 / 3.0) * s_pow(x, 1.5);
        double pi = 3.14159265358979323846;
        double prefactor = s_pow(x, 0.25) / (2.0 * s_sqrt(pi));
        double corr = 1.0;
        airy_asymptotic_corrections(zeta, NULL, NULL, &corr, NULL);
        return -prefactor * corr * s_exp(-zeta);
    } else {
        double ax = -x;
        double zeta = (2.0 / 3.0) * s_pow(ax, 1.5);
        double pi = 3.14159265358979323846;
        double prefactor = s_pow(ax, 0.25) / s_sqrt(pi);
        double phase = zeta + pi / 4.0;
        double corr = (zeta > 1e-12) ? (7.0 / (48.0 * zeta)) : 0.0;
        return -prefactor * (s_cos(phase) + corr * s_sin(phase));
    }
}

double hala_sf_airy_bi_prime(double x)
{
    if (s_fabs(x) < 5.0) return airy_bi_prime_taylor(x);

    if (x > 0.0) {
        double zeta = (2.0 / 3.0) * s_pow(x, 1.5);
        double pi = 3.14159265358979323846;
        double prefactor = s_pow(x, 0.25) / s_sqrt(pi);
        double corr = 1.0;
        airy_asymptotic_corrections(zeta, NULL, NULL, NULL, &corr);
        return prefactor * corr * s_exp(zeta);
    } else {
        double ax = -x;
        double zeta = (2.0 / 3.0) * s_pow(ax, 1.5);
        double pi = 3.14159265358979323846;
        double prefactor = s_pow(ax, 0.25) / s_sqrt(pi);
        double phase = zeta + pi / 4.0;
        double corr = (zeta > 1e-12) ? (7.0 / (48.0 * zeta)) : 0.0;
        return prefactor * (s_sin(phase) - corr * s_cos(phase));
    }
}
