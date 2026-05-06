/**
 * orthopoly.c - Orthogonal polynomials
 *
 * Legendre P_n, Q_n, associated P_l^m
 * Chebyshev T_n, U_n
 * Hermite H_n (physicist), He_n (probabilist)
 * Laguerre L_n, associated L_n^alpha
 *
 * All via stable three-term recurrence.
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

/* ═══════════════════════════════════════════════════════════════════
 * Legendre polynomials
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_legendre_p(int n, double x)
{
    if (n < 0) return 0.0;
    if (n == 0) return 1.0;
    if (n == 1) return x;

    double p0 = 1.0, p1 = x, p2;
    for (int k = 2; k <= n; k++) {
        p2 = ((2*k - 1) * x * p1 - (k - 1) * p0) / k;
        p0 = p1;
        p1 = p2;
    }
    return p1;
}

double hala_sf_legendre_q(int n, double x)
{
    if (s_fabs(x) >= 1.0) return NAN; /* NaN outside (-1,1) */
    if (n < 0) return 0.0;

    /* Q_0(x) = 0.5 * ln((1+x)/(1-x)) */
    /* Use series: ln((1+x)/(1-x)) = 2*(x + x^3/3 + x^5/5 + ...) */
    double lnarg = 0.0;
    double xpow = x, x2 = x * x;
    for (int k = 0; k < 30; k++) {
        lnarg += xpow / (2*k + 1);
        xpow *= x2;
    }
    lnarg *= 2.0;

    double q0 = 0.5 * lnarg;
    if (n == 0) return q0;

    double q1 = x * q0 - 1.0;
    if (n == 1) return q1;

    double q2;
    for (int k = 2; k <= n; k++) {
        q2 = ((2*k - 1) * x * q1 - (k - 1) * q0) / k;
        q0 = q1;
        q1 = q2;
    }
    return q1;
}

double hala_sf_assoc_legendre(int l, int m, double x)
{
    if (m < 0 || m > l) return 0.0;
    if (s_fabs(x) > 1.0) return NAN;

    /* P_m^m(x) = (-1)^m * (2m-1)!! * (1-x^2)^{m/2} */
    double pmm = 1.0;
    if (m > 0) {
        double somx2 = 1.0 - x * x;
        if (somx2 < 0.0) somx2 = 0.0;
        /* sqrt via Newton */
        double sq = somx2;
        if (somx2 > 0.0) {
            double g = somx2;
            for (int i = 0; i < 6; i++) g = 0.5 * (g + somx2 / g);
            sq = g;
        }
        double fact = 1.0;
        for (int i = 1; i <= m; i++) {
            pmm *= -fact * sq;
            fact += 2.0;
        }
    }
    if (l == m) return pmm;

    /* P_{m+1}^m(x) = x * (2m+1) * P_m^m(x) */
    double pmm1 = x * (2*m + 1) * pmm;
    if (l == m + 1) return pmm1;

    /* Recurrence */
    double pll;
    for (int ll = m + 2; ll <= l; ll++) {
        pll = (x * (2*ll - 1) * pmm1 - (ll + m - 1) * pmm) / (ll - m);
        pmm = pmm1;
        pmm1 = pll;
    }
    return pmm1;
}

/* ═══════════════════════════════════════════════════════════════════
 * Chebyshev polynomials
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_chebyshev_t(int n, double x)
{
    if (n < 0) n = -n;
    if (n == 0) return 1.0;
    if (n == 1) return x;

    double t0 = 1.0, t1 = x, t2;
    for (int k = 2; k <= n; k++) {
        t2 = 2.0 * x * t1 - t0;
        t0 = t1;
        t1 = t2;
    }
    return t1;
}

double hala_sf_chebyshev_u(int n, double x)
{
    if (n < 0) return 0.0;
    if (n == 0) return 1.0;
    if (n == 1) return 2.0 * x;

    double u0 = 1.0, u1 = 2.0 * x, u2;
    for (int k = 2; k <= n; k++) {
        u2 = 2.0 * x * u1 - u0;
        u0 = u1;
        u1 = u2;
    }
    return u1;
}

/* ═══════════════════════════════════════════════════════════════════
 * Hermite polynomials
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_hermite(int n, double x)
{
    /* Physicist: H_0=1, H_1=2x, H_{n+1}=2x*H_n - 2n*H_{n-1} */
    if (n < 0) return 0.0;
    if (n == 0) return 1.0;
    if (n == 1) return 2.0 * x;

    double h0 = 1.0, h1 = 2.0 * x, h2;
    for (int k = 2; k <= n; k++) {
        h2 = 2.0 * x * h1 - 2.0 * (k - 1) * h0;
        h0 = h1;
        h1 = h2;
    }
    return h1;
}

double hala_sf_hermite_prob(int n, double x)
{
    /* Probabilist: He_0=1, He_1=x, He_{n+1}=x*He_n - n*He_{n-1} */
    if (n < 0) return 0.0;
    if (n == 0) return 1.0;
    if (n == 1) return x;

    double h0 = 1.0, h1 = x, h2;
    for (int k = 2; k <= n; k++) {
        h2 = x * h1 - (k - 1) * h0;
        h0 = h1;
        h1 = h2;
    }
    return h1;
}

/* ═══════════════════════════════════════════════════════════════════
 * Laguerre polynomials
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_laguerre(int n, double x)
{
    if (n < 0) return 0.0;
    if (n == 0) return 1.0;
    if (n == 1) return 1.0 - x;

    double l0 = 1.0, l1 = 1.0 - x, l2;
    for (int k = 2; k <= n; k++) {
        l2 = ((2*k - 1 - x) * l1 - (k - 1) * l0) / k;
        l0 = l1;
        l1 = l2;
    }
    return l1;
}

double hala_sf_assoc_laguerre(int n, double alpha, double x)
{
    if (n < 0) return 0.0;
    if (n == 0) return 1.0;
    if (n == 1) return 1.0 + alpha - x;

    double l0 = 1.0, l1 = 1.0 + alpha - x, l2;
    for (int k = 2; k <= n; k++) {
        l2 = ((2*k - 1 + alpha - x) * l1 - (k - 1 + alpha) * l0) / k;
        l0 = l1;
        l1 = l2;
    }
    return l1;
}

/* ═══════════════════════════════════════════════════════════════════
 * Pochhammer and binomial
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_pochhammer(double a, int n)
{
    if (n <= 0) return 1.0;
    double result = 1.0;
    for (int i = 0; i < n; i++) {
        result *= (a + i);
    }
    return result;
}

double hala_sf_binomial(int n, int k)
{
    if (k < 0 || k > n) return 0.0;
    if (k == 0 || k == n) return 1.0;
    if (k > n - k) k = n - k;

    double result = 1.0;
    for (int i = 0; i < k; i++) {
        result *= (double)(n - i) / (double)(i + 1);
    }
    return result;
}
