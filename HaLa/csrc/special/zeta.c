/**
 * zeta.c - Riemann zeta, Dirichlet eta, Hurwitz zeta
 *
 * zeta(s) for real s, using Euler-Maclaurin for s>1,
 * reflection formula for s<0, and Borwein acceleration near s=1.
 */
#define HALA_BUILDING
#include "../include/hala_special_ext.h"
#include <math.h>
#include <string.h>
#include <stdint.h>

static double s_fabs(double x)
{
    return fabs(x);
}

static double s_exp(double x)
{
    return exp(x);
}

static double s_ln(double x)
{
    return log(x);
}

static double s_pow(double a, double b)
{
    return pow(a, b);
}

static double s_sin(double x)
{
    return sin(x);
}

static int s_is_exact_even_negative_integer(double s)
{
    if (s >= 0.0) {
        return 0;
    }
    {
        long long n = (long long)(-s);
        return (s == -(double)n) && ((n & 1LL) == 0LL);
    }
}

static double s_zeta_hasse(double s)
{
    int nmax = (s_fabs(s - 1.0) < 0.25) ? 160 : 96;
    double denom = 1.0 - s_pow(2.0, 1.0 - s);
    double total = 0.0;
    double compensation = 0.0;
    double scale = 0.5;

    for (int n = 0; n < nmax; ++n) {
        double inner = 0.0;
        double binom = 1.0;

        for (int k = 0; k <= n; ++k) {
            double term = binom / s_pow((double)(k + 1), s);
            inner += (k & 1) ? -term : term;
            if (k < n) {
                binom *= (double)(n - k) / (double)(k + 1);
            }
        }

        {
            double add = inner * scale;
            double y = add - compensation;
            double t = total + y;
            compensation = (t - total) - y;
            total = t;
            if (n > 12 && s_fabs(add) < 1e-16 * (1.0 + s_fabs(total))) {
                break;
            }
        }

        scale *= 0.5;
    }

    return total / denom;
}

/* Forward declaration */
double hala_sf_zeta(double s);

/* Gamma via Lanczos (needed for reflection formula) */
static double s_gamma(double x)
{
    if (x <= 0.0) {
        int n = (int)(-x);
        if (x == (double)(-n)) return INFINITY; /* pole */
    }
    /* Lanczos g=7, n=9 */
    static const double c[9] = {
        0.99999999999980993, 676.5203681218851, -1259.1392167224028,
        771.32342877765313, -176.61502916214059, 12.507343278686905,
        -0.13857109526572012, 9.9843695780195716e-6, 1.5056327351493116e-7
    };
    if (x < 0.5) {
        double pi = 3.14159265358979323846;
        return pi / (s_sin(pi * x) * s_gamma(1.0 - x));
    }
    x -= 1.0;
    double a = c[0];
    double t = x + 7.5;
    for (int i = 1; i < 9; i++) a += c[i] / (x + i);
    double sq2pi = 2.5066282746310002;
    return sq2pi * s_pow(t, x + 0.5) * s_exp(-t) * a;
}

/* ═══════════════════════════════════════════════════════════════════
 * Riemann zeta(s)
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_zeta(double s)
{
    /* Special values */
    if (s == 1.0) return INFINITY; /* pole */
    if (s == 0.0) return -0.5;
    if (s_is_exact_even_negative_integer(s)) return 0.0;

    if (s > 0.0) {
        return s_zeta_hasse(s);
    }

    /* For s < 0: reflection formula */
    /* zeta(s) = 2^s * pi^{s-1} * sin(pi*s/2) * Gamma(1-s) * zeta(1-s) */
    {
        double pi = 3.14159265358979323846;
        double z1ms = hala_sf_zeta(1.0 - s);
        double result = s_pow(2.0, s) * s_pow(pi, s - 1.0)
                      * s_sin(pi * s / 2.0) * s_gamma(1.0 - s) * z1ms;
        return result;
    }
}

/* ═══════════════════════════════════════════════════════════════════
 * Dirichlet eta(s) = (1 - 2^{1-s}) * zeta(s)
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_eta(double s)
{
    return (1.0 - s_pow(2.0, 1.0 - s)) * hala_sf_zeta(s);
}

/* ═══════════════════════════════════════════════════════════════════
 * Hurwitz zeta(s, a) = sum_{n=0}^inf 1/(n+a)^s, s>1, a>0
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sf_hurwitz_zeta(double s, double a)
{
    if (s <= 1.0 || a <= 0.0) return NAN;

    int N = (s < 1.5) ? 4096 : ((s < 2.0) ? 2048 : 512);
    double sum = 0.0;
    for (int n = 0; n < N; n++) {
        sum += 1.0 / s_pow((double)n + a, s);
    }
    double Na = (double)N + a;
    sum += s_pow(Na, 1.0 - s) / (s - 1.0);
    sum += 0.5 * s_pow(Na, -s);
    sum += (s / 12.0) * s_pow(Na, -(s + 1.0));
    sum -= (s * (s + 1.0) * (s + 2.0) / 720.0) * s_pow(Na, -(s + 3.0));
    sum += (s * (s + 1.0) * (s + 2.0) * (s + 3.0) * (s + 4.0) / 30240.0)
        * s_pow(Na, -(s + 5.0));
    return sum;
}

/* ═══════════════════════════════════════════════════════════════════
 * Function family catalog
 * ═══════════════════════════════════════════════════════════════════ */

static const hala_sf_catalog_entry_t s_catalog[] = {
    { "gamma",       "gamma",    "(0,+inf) \\ Z-", "(0,+inf)", 2.0, "DLMF 5.2" },
    { "lgamma",      "gamma",    "x != 0,-1,-2,...", "R", 2.0, "DLMF 5.2" },
    { "digamma",     "gamma",    "x != 0,-1,-2,...", "R", 3.0, "DLMF 5.2" },
    { "beta",        "gamma",    "a,b > 0", "(0,+inf)", 2.0, "DLMF 5.12" },
    { "betainc",     "gamma",    "a,b>0, x in [0,1]", "[0,1]", 5.0, "DLMF 8.17" },
    { "gammainc",    "gamma",    "a>0, x>=0", "[0,1]", 5.0, "DLMF 8.2" },
    { "erf",         "error",    "R", "(-1,1)", 2.0, "DLMF 7.2" },
    { "erfc",        "error",    "R", "(0,2)", 3.0, "DLMF 7.2" },
    { "erfinv",      "error",    "(-1,1)", "R", 4.0, "DLMF 7.17" },
    { "j0",          "bessel",   "R", "[-1,1]", 2.0, "DLMF 10.2" },
    { "j1",          "bessel",   "R", "[-1,1]", 2.0, "DLMF 10.2" },
    { "y0",          "bessel",   "(0,+inf)", "R", 3.0, "DLMF 10.2" },
    { "y1",          "bessel",   "(0,+inf)", "R", 3.0, "DLMF 10.2" },
    { "i0",          "bessel",   "R", "[1,+inf)", 2.0, "DLMF 10.25" },
    { "k0",          "bessel",   "(0,+inf)", "(0,+inf)", 2.0, "DLMF 10.25" },
    { "ellipk",      "elliptic", "[0,1)", "(pi/2,+inf)", 2.0, "DLMF 19.2" },
    { "ellipe",      "elliptic", "[0,1]", "[1,pi/2]", 2.0, "DLMF 19.2" },
    { "airy_ai",     "airy",     "R", "R", 3.0, "DLMF 9.2" },
    { "airy_bi",     "airy",     "R", "R", 3.0, "DLMF 9.2" },
    { "zeta",        "zeta",     "R \\ {1}", "R", 3.0, "DLMF 25.2" },
    { "eta",         "zeta",     "R", "R", 3.0, "DLMF 25.2" },
    { "expint_e1",   "expint",   "(0,+inf)", "(0,+inf)", 3.0, "DLMF 6.2" },
    { "expint_ei",   "expint",   "R \\ {0}", "R", 3.0, "DLMF 6.2" },
    { "si",          "expint",   "R", "R", 2.0, "DLMF 6.2" },
    { "ci",          "expint",   "(0,+inf)", "R", 3.0, "DLMF 6.2" },
    { "legendre_p",  "orthopoly","[-1,1]", "[-1,1]", 1.0, "DLMF 14.2" },
    { "chebyshev_t", "orthopoly","[-1,1]", "[-1,1]", 1.0, "DLMF 18.3" },
    { "hermite",     "orthopoly","R", "R", 1.0, "DLMF 18.3" },
    { "laguerre",    "orthopoly","[0,+inf)", "R", 1.0, "DLMF 18.3" },
    { "struve_h0",   "struve",   "R", "R", 6.0, "DLMF 11.2" },
    { "struve_h1",   "struve",   "R", "R", 6.0, "DLMF 11.2" },
    { "struve_l0",   "struve",   "R", "R", 6.0, "DLMF 11.2" },
    { "struve_l1",   "struve",   "R", "R", 6.0, "DLMF 11.2" },
    { "ellipf",      "elliptic", "phi in R, m in [0,1]", "R", 5.0, "DLMF 19.2" },
    { "ellipe_inc",  "elliptic", "phi in R, m in [0,1]", "R", 5.0, "DLMF 19.2" },
    { "jacobi_elliptic", "elliptic", "u in R, m in [0,1]", "[-1,1]^3", 6.0, "DLMF 22.2" },
    { "fresnel_s",   "fresnel",  "R", "R", 5.0, "DLMF 7.2" },
    { "fresnel_c",   "fresnel",  "R", "R", 5.0, "DLMF 7.2" },
    { "dawson",      "dawson",   "R", "R", 3.0, "DLMF 7.2" },
    { "lambert_w0",  "lambert",  "[-1/e,+inf)", "[-1,+inf)", 2.0, "DLMF -" },
    { "debye",       "debye",    "(0,+inf)", "(0,1]", 3.0, "DLMF 27.1" },
    { "hyp1f1",      "hypergeom","R", "R", 5.0, "DLMF 13.2" },
    { "hyp2f1",      "hypergeom","|x|<1", "R", 5.0, "DLMF 15.2" },
};

int32_t hala_sf_catalog_count(void)
{
    return (int32_t)(sizeof(s_catalog) / sizeof(s_catalog[0]));
}

const hala_sf_catalog_entry_t* hala_sf_catalog_get(int32_t index)
{
    if (index < 0 || index >= hala_sf_catalog_count()) return (void*)0;
    return &s_catalog[index];
}
