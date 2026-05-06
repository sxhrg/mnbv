/**
 * distributions_discrete.cpp - Discrete distribution implementations
 * Topic 02: Probability Distribution Family
 */
#define HALA_BUILDING
#include "hala_distributions.h"
#include "hala_special.h"
#include <cmath>
#include <cfloat>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Helper: log of binomial coefficient C(n,k) */
static double log_binom_coeff(int n, int k) {
    if (k < 0 || k > n) return -INFINITY;
    if (k == 0 || k == n) return 0.0;
    return hala_lgamma(n + 1.0) - hala_lgamma(k + 1.0) - hala_lgamma(n - k + 1.0);
}

extern "C" {

/* ======================================================================
 * Poisson distribution
 * ====================================================================== */

double hala_poisson_pmf(int k, double lambda) {
    if (k < 0 || lambda < 0.0) return 0.0;
    if (lambda == 0.0) return (k == 0) ? 1.0 : 0.0;
    return exp((double)k * log(lambda) - lambda - hala_lgamma(k + 1.0));
}

double hala_poisson_cdf(int k, double lambda) {
    if (lambda < 0.0) return 0.0;
    if (lambda == 0.0) return (k >= 0) ? 1.0 : 0.0;
    if (k < 0) return 0.0;
    /* CDF = 1 - P(k+1, lambda) where P is lower regularized gamma */
    /* hala_gammainc returns lower regularized gamma P(a,x) */
    return 1.0 - hala_gammainc((double)(k + 1), lambda);
}

/* ======================================================================
 * Binomial distribution
 * ====================================================================== */

double hala_binomial_pmf(int k, int n, double p) {
    if (k < 0 || k > n || n < 0) return 0.0;
    if (p < 0.0 || p > 1.0) return 0.0;
    if (p == 0.0) return (k == 0) ? 1.0 : 0.0;
    if (p == 1.0) return (k == n) ? 1.0 : 0.0;
    double log_pmf = log_binom_coeff(n, k) + (double)k * log(p) + (double)(n - k) * log(1.0 - p);
    return exp(log_pmf);
}

double hala_binomial_cdf(int k, int n, double p) {
    if (k < 0) return 0.0;
    if (k >= n) return 1.0;
    if (n < 0 || p < 0.0 || p > 1.0) return 0.0;
    if (p == 0.0) return 1.0;
    if (p == 1.0) return (k >= n) ? 1.0 : 0.0;
    /* CDF = I_{1-p}(n-k, k+1) using regularized incomplete beta */
    /* = 1 - I_p(k+1, n-k) */
    return 1.0 - hala_betainc((double)(k + 1), (double)(n - k), p);
}

/* ======================================================================
 * Negative Binomial distribution
 * PMF: C(k+r-1, k) * p^r * (1-p)^k, k = 0,1,2,...
 * ====================================================================== */

double hala_nbinom_pmf(int k, int r, double p) {
    if (k < 0 || r <= 0 || p <= 0.0 || p > 1.0) return 0.0;
    if (p == 1.0) return (k == 0) ? 1.0 : 0.0;
    double log_pmf = hala_lgamma(k + (double)r) - hala_lgamma((double)r) - hala_lgamma(k + 1.0)
                     + (double)r * log(p) + (double)k * log(1.0 - p);
    return exp(log_pmf);
}

double hala_nbinom_cdf(int k, int r, double p) {
    if (k < 0) return 0.0;
    if (r <= 0 || p <= 0.0 || p > 1.0) return 0.0;
    if (p == 1.0) return 1.0;
    /* CDF = I_p(r, k+1) */
    return hala_betainc((double)r, (double)(k + 1), p);
}

/* ======================================================================
 * Geometric distribution
 * PMF: p * (1-p)^k, k = 0,1,2,... (number of failures before first success)
 * ====================================================================== */

double hala_geom_pmf(int k, double p) {
    if (k < 0 || p <= 0.0 || p > 1.0) return 0.0;
    if (p == 1.0) return (k == 0) ? 1.0 : 0.0;
    return p * pow(1.0 - p, (double)k);
}

double hala_geom_cdf(int k, double p) {
    if (k < 0) return 0.0;
    if (p <= 0.0 || p > 1.0) return 0.0;
    if (p == 1.0) return 1.0;
    return 1.0 - pow(1.0 - p, (double)(k + 1));
}

/* ======================================================================
 * Hypergeometric distribution
 * PMF: C(K,k) * C(N-K, n-k) / C(N, n)
 * N = population, K = success states, n = draws, k = observed successes
 * ====================================================================== */

double hala_hypergeom_pmf(int k, int N, int K, int n) {
    if (N < 0 || K < 0 || n < 0 || K > N || n > N) return 0.0;
    int lo = (n + K - N > 0) ? n + K - N : 0;
    int hi = (K < n) ? K : n;
    if (k < lo || k > hi) return 0.0;
    double log_pmf = log_binom_coeff(K, k) + log_binom_coeff(N - K, n - k) - log_binom_coeff(N, n);
    return exp(log_pmf);
}

double hala_hypergeom_cdf(int k, int N, int K, int n) {
    if (N < 0 || K < 0 || n < 0 || K > N || n > N) return 0.0;
    int lo = (n + K - N > 0) ? n + K - N : 0;
    int hi = (K < n) ? K : n;
    if (k < lo) return 0.0;
    if (k >= hi) return 1.0;
    /* Accumulate PMF from lo to k */
    double cdf = 0.0;
    for (int i = lo; i <= k; i++) {
        cdf += hala_hypergeom_pmf(i, N, K, n);
    }
    if (cdf > 1.0) cdf = 1.0;
    return cdf;
}

/* ======================================================================
 * Zipf distribution
 * PMF: (1/k^s) / H(N,s) where H(N,s) = sum_{i=1}^{N} 1/i^s
 * ====================================================================== */

double hala_zipf_pmf(int k, double s, int N) {
    if (k < 1 || k > N || s <= 0.0 || N < 1) return 0.0;
    /* Compute generalized harmonic number H(N,s) */
    double H = 0.0;
    for (int i = 1; i <= N; i++) {
        H += pow((double)i, -s);
    }
    if (H < 1e-300) return 0.0;
    return pow((double)k, -s) / H;
}

/* ======================================================================
 * Bernoulli distribution
 * ====================================================================== */

double hala_bernoulli_pmf(int k, double p) {
    if (p < 0.0 || p > 1.0) return 0.0;
    if (k == 0) return 1.0 - p;
    if (k == 1) return p;
    return 0.0;
}

/* ======================================================================
 * Beta-Binomial distribution
 * PMF: C(n,k) * B(k+a, n-k+b) / B(a, b)
 * ====================================================================== */

double hala_betabinom_pmf(int k, int n, double a, double b) {
    if (k < 0 || k > n || n < 0 || a <= 0.0 || b <= 0.0) return 0.0;
    double log_pmf = log_binom_coeff(n, k)
                     + hala_lgamma(k + a) + hala_lgamma(n - k + b) - hala_lgamma(n + a + b)
                     - hala_lgamma(a) - hala_lgamma(b) + hala_lgamma(a + b);
    return exp(log_pmf);
}

} /* extern "C" */
