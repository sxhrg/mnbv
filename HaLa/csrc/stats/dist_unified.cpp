/**
 * dist_unified.cpp - Unified distribution interface
 * Topic 02: Probability Distribution Family
 *
 * Provides constructors, unified PDF/CDF/PPF dispatch, distribution properties,
 * parameter queries, MLE fitting, and goodness-of-fit tests.
 */
#define HALA_BUILDING
#include "hala_distributions.h"
#include "hala_stats.h"
#include "hala_special.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cfloat>
#include <vector>
#include <algorithm>
#include <random>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif
#ifndef M_EULER
#define M_EULER 0.5772156649015328606
#endif

/* ======================================================================
 * Thread-local RNG for rvs functions
 * ====================================================================== */
static hala_rng_t make_tl_rng() {
    std::random_device rd;
    return hala_rng_create((uint64_t)rd() | ((uint64_t)rd() << 32));
}
static thread_local hala_rng_t s_tl_rng = make_tl_rng();

static double tl_uniform() { return hala_rng_next_f64(&s_tl_rng); }
static double tl_normal()  { return hala_rng_normal(&s_tl_rng, 0.0, 1.0); }

/* ======================================================================
 * Internal: numerical bisection for inverse CDF
 * ====================================================================== */
static double bisect_ppf(const hala_distribution_t* d, double p,
                         double lo, double hi, int max_iter = 100) {
    if (!std::isfinite(lo)) lo = -1e12;
    if (!std::isfinite(hi)) hi =  1e12;
    while (hala_dist_cdf(d, lo) > p && lo > -1e15) lo *= 2.0;
    while (hala_dist_cdf(d, hi) < p && hi <  1e15) hi *= 2.0;
    for (int i = 0; i < max_iter; i++) {
        double mid = 0.5 * (lo + hi);
        if (hi - lo < 1e-14 * (1.0 + fabs(mid))) return mid;
        if (hala_dist_cdf(d, mid) < p) lo = mid; else hi = mid;
    }
    return 0.5 * (lo + hi);
}

static int bisect_ppf_discrete(const hala_distribution_t* d, double p,
                               int lo, int hi) {
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (hala_dist_cdf(d, (double)mid) < p) lo = mid + 1; else hi = mid;
    }
    return lo;
}

/* Frechet PDF/CDF helpers (not in standalone files) */
static double frechet_pdf(double x, double a, double m, double s) {
    if (x <= m) return 0.0;
    double z = (x - m) / s;
    return (a / s) * pow(z, -1.0 - a) * exp(-pow(z, -a));
}
static double frechet_cdf(double x, double a, double m, double s) {
    if (x <= m) return 0.0;
    return exp(-pow((x - m) / s, -a));
}

static double log_binom_coeff_u(int n, int k) {
    if (k < 0 || k > n) return -INFINITY;
    if (k == 0 || k == n) return 0.0;
    return hala_lgamma(n + 1.0) - hala_lgamma(k + 1.0) - hala_lgamma(n - k + 1.0);
}

extern "C" {

/* ======================================================================
 * Part 1: Distribution constructors (32)
 * ====================================================================== */

hala_distribution_t hala_dist_normal(double mu, double sigma) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_NORMAL;
    d.params[0] = mu; d.params[1] = sigma;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = -INFINITY; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_uniform(double a, double b) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_UNIFORM;
    d.params[0] = a; d.params[1] = b;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = a; d.support_hi = b;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_exponential(double lambda) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_EXPONENTIAL;
    d.params[0] = lambda;
    d.n_params = 1; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_gamma_dist(double shape, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_GAMMA;
    d.params[0] = shape; d.params[1] = scale;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_beta_dist(double a, double b) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_BETA;
    d.params[0] = a; d.params[1] = b;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = 1.0;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_chi2_dist(double df) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_CHI2;
    d.params[0] = df;
    d.n_params = 1; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_t_dist(double df) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_STUDENT_T;
    d.params[0] = df;
    d.n_params = 1; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = -INFINITY; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_f_dist(double df1, double df2) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_F;
    d.params[0] = df1; d.params[1] = df2;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_poisson(double lambda) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_POISSON;
    d.params[0] = lambda;
    d.n_params = 1; d.is_discrete = 1; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_binomial(int n, double p) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_BINOMIAL;
    d.params[0] = (double)n; d.params[1] = p;
    d.n_params = 2; d.is_discrete = 1; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = (double)n;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_lognormal(double mu, double sigma) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_LOGNORMAL;
    d.params[0] = mu; d.params[1] = sigma;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_weibull(double shape, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_WEIBULL;
    d.params[0] = shape; d.params[1] = scale;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_cauchy_dist(double loc, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_CAUCHY;
    d.params[0] = loc; d.params[1] = scale;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = -INFINITY; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_laplace(double loc, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_LAPLACE;
    d.params[0] = loc; d.params[1] = scale;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = -INFINITY; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_pareto(double shape, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_PARETO;
    d.params[0] = shape; d.params[1] = scale;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = scale; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_rayleigh(double sigma) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_RAYLEIGH;
    d.params[0] = sigma;
    d.n_params = 1; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_logistic(double loc, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_LOGISTIC;
    d.params[0] = loc; d.params[1] = scale;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = -INFINITY; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_gumbel(double loc, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_GUMBEL;
    d.params[0] = loc; d.params[1] = scale;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = -INFINITY; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_frechet(double shape, double loc, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_FRECHET;
    d.params[0] = shape; d.params[1] = loc; d.params[2] = scale;
    d.n_params = 3; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = loc; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_inverse_gamma(double shape, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_INVERSE_GAMMA;
    d.params[0] = shape; d.params[1] = scale;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_inverse_gaussian(double mu, double lambda) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_INVERSE_GAUSSIAN;
    d.params[0] = mu; d.params[1] = lambda;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_log_logistic(double alpha, double beta) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_LOG_LOGISTIC;
    d.params[0] = alpha; d.params[1] = beta;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_triangular(double a, double b, double c) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_TRIANGULAR;
    d.params[0] = a; d.params[1] = b; d.params[2] = c;
    d.n_params = 3; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = a; d.support_hi = b;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_vonmises(double mu, double kappa) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_VONMISES;
    d.params[0] = mu; d.params[1] = kappa;
    d.n_params = 2; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = -M_PI; d.support_hi = M_PI;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_negative_binomial(int r, double p) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_NEGATIVE_BINOMIAL;
    d.params[0] = (double)r; d.params[1] = p;
    d.n_params = 2; d.is_discrete = 1; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_geometric_dist(double p) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_GEOMETRIC;
    d.params[0] = p;
    d.n_params = 1; d.is_discrete = 1; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_zipf(double s, int N) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_ZIPF;
    d.params[0] = s; d.params[1] = (double)N;
    d.n_params = 2; d.is_discrete = 1; d.is_multivariate = 0;
    d.support_lo = 1.0; d.support_hi = (double)N;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_bernoulli(double p) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_BERNOULLI;
    d.params[0] = p;
    d.n_params = 1; d.is_discrete = 1; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = 1.0;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_beta_binomial(int n, double a, double b) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_BETA_BINOMIAL;
    d.params[0] = (double)n; d.params[1] = a; d.params[2] = b;
    d.n_params = 3; d.is_discrete = 1; d.is_multivariate = 0;
    d.support_lo = 0.0; d.support_hi = (double)n;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_gev(double shape, double loc, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_GEV;
    d.params[0] = shape; d.params[1] = loc; d.params[2] = scale;
    d.n_params = 3; d.is_discrete = 0; d.is_multivariate = 0;
    if (shape > 0.0)      { d.support_lo = loc - scale/shape; d.support_hi = INFINITY; }
    else if (shape < 0.0) { d.support_lo = -INFINITY; d.support_hi = loc - scale/shape; }
    else                  { d.support_lo = -INFINITY; d.support_hi = INFINITY; }
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_gpd(double shape, double loc, double scale) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_GPD;
    d.params[0] = shape; d.params[1] = loc; d.params[2] = scale;
    d.n_params = 3; d.is_discrete = 0; d.is_multivariate = 0;
    d.support_lo = loc;
    d.support_hi = (shape < 0.0) ? (loc - scale/shape) : INFINITY;
    d.extra = NULL; return d;
}

hala_distribution_t hala_dist_hypergeometric(int N, int K, int n) {
    hala_distribution_t d = {};
    d.family = HALA_DFAM_HYPERGEOMETRIC;
    d.params[0] = (double)N; d.params[1] = (double)K; d.params[2] = (double)n;
    d.n_params = 3; d.is_discrete = 1; d.is_multivariate = 0;
    int lo = (n+K-N > 0) ? n+K-N : 0;
    int hi = (K < n) ? K : n;
    d.support_lo = (double)lo; d.support_hi = (double)hi;
    d.extra = NULL; return d;
}

/* ======================================================================
 * Part 2: Unified distribution interface (switch dispatch)
 * ====================================================================== */

double hala_dist_pdf(const hala_distribution_t* d, double x) {
    if (!d) return 0.0;
    switch (d->family) {
    case HALA_DFAM_NORMAL:      return hala_norm_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_UNIFORM:     return hala_uniform_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_EXPONENTIAL: return hala_exp_pdf(x, d->params[0]);
    case HALA_DFAM_GAMMA:       return hala_gamma_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_BETA:        return hala_beta_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_CHI2:        return hala_chi2_pdf(x, d->params[0]);
    case HALA_DFAM_STUDENT_T:   return hala_t_pdf(x, d->params[0]);
    case HALA_DFAM_F:           return hala_f_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_LOGNORMAL:   return hala_lognorm_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_WEIBULL:     return hala_weibull_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_CAUCHY:      return hala_cauchy_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_LAPLACE:     return hala_laplace_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_PARETO:      return hala_pareto_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_RAYLEIGH:    return hala_rayleigh_pdf(x, d->params[0]);
    case HALA_DFAM_LOGISTIC:    return hala_logistic_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_GUMBEL:      return hala_gumbel_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_FRECHET:     return frechet_pdf(x, d->params[0], d->params[1], d->params[2]);
    case HALA_DFAM_GEV:         return hala_gev_pdf(x, d->params[0], d->params[1], d->params[2]);
    case HALA_DFAM_GPD:         return hala_gpd_pdf(x, d->params[0], d->params[1], d->params[2]);
    case HALA_DFAM_INVERSE_GAMMA:   return hala_invgamma_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_INVERSE_GAUSSIAN: return hala_invgauss_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_LOG_LOGISTIC: return hala_loglogistic_pdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_TRIANGULAR:  return hala_triangular_pdf(x, d->params[0], d->params[1], d->params[2]);
    case HALA_DFAM_VONMISES:    return hala_vonmises_pdf(x, d->params[0], d->params[1]);
    /* Discrete distributions: pdf returns pmf at floor(x) */
    case HALA_DFAM_POISSON:     return hala_poisson_pmf((int)x, d->params[0]);
    case HALA_DFAM_BINOMIAL:    return hala_binomial_pmf((int)x, (int)d->params[0], d->params[1]);
    case HALA_DFAM_NEGATIVE_BINOMIAL: return hala_nbinom_pmf((int)x, (int)d->params[0], d->params[1]);
    case HALA_DFAM_GEOMETRIC:   return hala_geom_pmf((int)x, d->params[0]);
    case HALA_DFAM_HYPERGEOMETRIC: return hala_hypergeom_pmf((int)x, (int)d->params[0], (int)d->params[1], (int)d->params[2]);
    case HALA_DFAM_ZIPF:        return hala_zipf_pmf((int)x, d->params[0], (int)d->params[1]);
    case HALA_DFAM_BERNOULLI:   return hala_bernoulli_pmf((int)x, d->params[0]);
    case HALA_DFAM_BETA_BINOMIAL: return hala_betabinom_pmf((int)x, (int)d->params[0], d->params[1], d->params[2]);
    default: return 0.0;
    }
}

double hala_dist_logpdf(const hala_distribution_t* d, double x) {
    if (!d) return -INFINITY;
    /* For some distributions, compute log directly for precision */
    switch (d->family) {
    case HALA_DFAM_NORMAL: {
        double z = (x - d->params[0]) / d->params[1];
        return -0.5 * z * z - log(d->params[1]) - 0.5 * log(2.0 * M_PI);
    }
    case HALA_DFAM_EXPONENTIAL: {
        if (x < 0.0) return -INFINITY;
        return log(d->params[0]) - d->params[0] * x;
    }
    case HALA_DFAM_GAMMA: {
        if (x <= 0.0) return -INFINITY;
        double a = d->params[0], b = d->params[1];
        return (a - 1.0) * log(x) - x / b - a * log(b) - hala_lgamma(a);
    }
    case HALA_DFAM_BETA: {
        if (x <= 0.0 || x >= 1.0) return -INFINITY;
        double a = d->params[0], b = d->params[1];
        return (a - 1.0) * log(x) + (b - 1.0) * log(1.0 - x) - hala_lbeta(a, b);
    }
    case HALA_DFAM_LOGNORMAL: {
        if (x <= 0.0) return -INFINITY;
        double lnx = log(x), mu = d->params[0], s = d->params[1];
        double z = (lnx - mu) / s;
        return -0.5 * z * z - log(x * s * sqrt(2.0 * M_PI));
    }
    case HALA_DFAM_POISSON: {
        int k = (int)x;
        if (k < 0) return -INFINITY;
        double lam = d->params[0];
        return (double)k * log(lam) - lam - hala_lgamma(k + 1.0);
    }
    default: {
        double p = hala_dist_pdf(d, x);
        return (p > 0.0) ? log(p) : -INFINITY;
    }
    }
}

double hala_dist_cdf(const hala_distribution_t* d, double x) {
    if (!d) return 0.0;
    switch (d->family) {
    case HALA_DFAM_NORMAL:      return hala_norm_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_UNIFORM:     return hala_uniform_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_EXPONENTIAL: return hala_exp_cdf(x, d->params[0]);
    case HALA_DFAM_GAMMA:       return hala_gamma_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_BETA:        return hala_beta_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_CHI2:        return hala_chi2_cdf(x, d->params[0]);
    case HALA_DFAM_STUDENT_T:   return hala_t_cdf(x, d->params[0]);
    case HALA_DFAM_F:           return hala_f_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_LOGNORMAL:   return hala_lognorm_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_WEIBULL:     return hala_weibull_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_CAUCHY:      return hala_cauchy_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_LAPLACE:     return hala_laplace_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_PARETO:      return hala_pareto_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_RAYLEIGH:    return hala_rayleigh_cdf(x, d->params[0]);
    case HALA_DFAM_LOGISTIC:    return hala_logistic_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_GUMBEL:      return hala_gumbel_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_FRECHET:     return frechet_cdf(x, d->params[0], d->params[1], d->params[2]);
    case HALA_DFAM_GEV:         return hala_gev_cdf(x, d->params[0], d->params[1], d->params[2]);
    case HALA_DFAM_GPD:         return hala_gpd_cdf(x, d->params[0], d->params[1], d->params[2]);
    case HALA_DFAM_INVERSE_GAMMA:   return hala_invgamma_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_INVERSE_GAUSSIAN: return hala_invgauss_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_LOG_LOGISTIC: return hala_loglogistic_cdf(x, d->params[0], d->params[1]);
    case HALA_DFAM_TRIANGULAR:  return hala_triangular_cdf(x, d->params[0], d->params[1], d->params[2]);
    /* Discrete */
    case HALA_DFAM_POISSON:     return hala_poisson_cdf((int)floor(x), d->params[0]);
    case HALA_DFAM_BINOMIAL:    return hala_binomial_cdf((int)floor(x), (int)d->params[0], d->params[1]);
    case HALA_DFAM_NEGATIVE_BINOMIAL: return hala_nbinom_cdf((int)floor(x), (int)d->params[0], d->params[1]);
    case HALA_DFAM_GEOMETRIC:   return hala_geom_cdf((int)floor(x), d->params[0]);
    case HALA_DFAM_HYPERGEOMETRIC: return hala_hypergeom_cdf((int)floor(x), (int)d->params[0], (int)d->params[1], (int)d->params[2]);
    case HALA_DFAM_BERNOULLI: {
        if (x < 0.0) return 0.0;
        if (x < 1.0) return 1.0 - d->params[0];
        return 1.0;
    }
    case HALA_DFAM_BETA_BINOMIAL: {
        int k = (int)floor(x);
        int n = (int)d->params[0];
        if (k < 0) return 0.0;
        if (k >= n) return 1.0;
        double cdf = 0.0;
        for (int i = 0; i <= k; i++)
            cdf += hala_betabinom_pmf(i, n, d->params[1], d->params[2]);
        return (cdf > 1.0) ? 1.0 : cdf;
    }
    case HALA_DFAM_ZIPF: {
        int k = (int)floor(x);
        int N = (int)d->params[1];
        if (k < 1) return 0.0;
        if (k >= N) return 1.0;
        double cdf = 0.0;
        for (int i = 1; i <= k; i++)
            cdf += hala_zipf_pmf(i, d->params[0], N);
        return (cdf > 1.0) ? 1.0 : cdf;
    }
    default: return 0.0;
    }
}

double hala_dist_sf(const hala_distribution_t* d, double x) {
    return 1.0 - hala_dist_cdf(d, x);
}

double hala_dist_ppf(const hala_distribution_t* d, double p) {
    if (!d) return 0.0;
    if (p <= 0.0) return d->support_lo;
    if (p >= 1.0) return d->support_hi;
    switch (d->family) {
    case HALA_DFAM_NORMAL:      return hala_norm_ppf(p, d->params[0], d->params[1]);
    case HALA_DFAM_UNIFORM:     return hala_uniform_ppf(p, d->params[0], d->params[1]);
    case HALA_DFAM_EXPONENTIAL: return -log(1.0 - p) / d->params[0];
    case HALA_DFAM_LOGNORMAL:   return hala_lognorm_ppf(p, d->params[0], d->params[1]);
    case HALA_DFAM_WEIBULL:     return hala_weibull_ppf(p, d->params[0], d->params[1]);
    case HALA_DFAM_CAUCHY:      return hala_cauchy_ppf(p, d->params[0], d->params[1]);
    case HALA_DFAM_LAPLACE:     return hala_laplace_ppf(p, d->params[0], d->params[1]);
    case HALA_DFAM_LOGISTIC:    return hala_logistic_ppf(p, d->params[0], d->params[1]);
    case HALA_DFAM_GUMBEL:      return hala_gumbel_ppf(p, d->params[0], d->params[1]);
    /* Distributions without closed-form ppf: use bisection */
    case HALA_DFAM_GAMMA:
    case HALA_DFAM_BETA:
    case HALA_DFAM_CHI2:
    case HALA_DFAM_STUDENT_T:
    case HALA_DFAM_F:
    case HALA_DFAM_PARETO:
    case HALA_DFAM_RAYLEIGH:
    case HALA_DFAM_FRECHET:
    case HALA_DFAM_GEV:
    case HALA_DFAM_GPD:
    case HALA_DFAM_INVERSE_GAMMA:
    case HALA_DFAM_INVERSE_GAUSSIAN:
    case HALA_DFAM_LOG_LOGISTIC:
    case HALA_DFAM_VONMISES:
        return bisect_ppf(d, p, d->support_lo, d->support_hi);
    case HALA_DFAM_TRIANGULAR: {
        double a = d->params[0], b = d->params[1], c = d->params[2];
        double fc = (c - a) / (b - a);
        if (p <= fc)
            return a + sqrt(p * (b - a) * (c - a));
        else
            return b - sqrt((1.0 - p) * (b - a) * (b - c));
    }
    /* Discrete distributions: bisection on integers */
    case HALA_DFAM_POISSON:
        return (double)bisect_ppf_discrete(d, p, 0, (int)(d->params[0] + 20.0 * sqrt(d->params[0]) + 100));
    case HALA_DFAM_BINOMIAL:
        return (double)bisect_ppf_discrete(d, p, 0, (int)d->params[0]);
    case HALA_DFAM_NEGATIVE_BINOMIAL:
        return (double)bisect_ppf_discrete(d, p, 0, (int)(d->params[0] / d->params[1] * 10 + 200));
    case HALA_DFAM_GEOMETRIC:
        return floor(log(1.0 - p) / log(1.0 - d->params[0]));
    case HALA_DFAM_HYPERGEOMETRIC:
        return (double)bisect_ppf_discrete(d, p, (int)d->support_lo, (int)d->support_hi);
    case HALA_DFAM_BERNOULLI:
        return (p <= 1.0 - d->params[0]) ? 0.0 : 1.0;
    case HALA_DFAM_ZIPF:
        return (double)bisect_ppf_discrete(d, p, 1, (int)d->params[1]);
    case HALA_DFAM_BETA_BINOMIAL:
        return (double)bisect_ppf_discrete(d, p, 0, (int)d->params[0]);
    default:
        return bisect_ppf(d, p, d->support_lo, d->support_hi);
    }
}

double hala_dist_isf(const hala_distribution_t* d, double p) {
    return hala_dist_ppf(d, 1.0 - p);
}

double hala_dist_pmf(const hala_distribution_t* d, int k) {
    if (!d || !d->is_discrete) return 0.0;
    switch (d->family) {
    case HALA_DFAM_POISSON:     return hala_poisson_pmf(k, d->params[0]);
    case HALA_DFAM_BINOMIAL:    return hala_binomial_pmf(k, (int)d->params[0], d->params[1]);
    case HALA_DFAM_NEGATIVE_BINOMIAL: return hala_nbinom_pmf(k, (int)d->params[0], d->params[1]);
    case HALA_DFAM_GEOMETRIC:   return hala_geom_pmf(k, d->params[0]);
    case HALA_DFAM_HYPERGEOMETRIC: return hala_hypergeom_pmf(k, (int)d->params[0], (int)d->params[1], (int)d->params[2]);
    case HALA_DFAM_ZIPF:        return hala_zipf_pmf(k, d->params[0], (int)d->params[1]);
    case HALA_DFAM_BERNOULLI:   return hala_bernoulli_pmf(k, d->params[0]);
    case HALA_DFAM_BETA_BINOMIAL: return hala_betabinom_pmf(k, (int)d->params[0], d->params[1], d->params[2]);
    default: return 0.0;
    }
}

double hala_dist_logpmf(const hala_distribution_t* d, int k) {
    double p = hala_dist_pmf(d, k);
    return (p > 0.0) ? log(p) : -INFINITY;
}

double hala_dist_rvs(const hala_distribution_t* d) {
    if (!d) return 0.0;
    double u = tl_uniform();
    switch (d->family) {
    case HALA_DFAM_NORMAL:
        return d->params[0] + d->params[1] * tl_normal();
    case HALA_DFAM_UNIFORM:
        return d->params[0] + u * (d->params[1] - d->params[0]);
    case HALA_DFAM_EXPONENTIAL: {
        double v = tl_uniform();
        while (v <= 0.0) v = tl_uniform();
        return -log(v) / d->params[0];
    }
    case HALA_DFAM_GAMMA:
        return hala_rng_gamma(&s_tl_rng, d->params[0], d->params[1]);
    case HALA_DFAM_BETA: {
        double x1 = hala_rng_gamma(&s_tl_rng, d->params[0], 1.0);
        double x2 = hala_rng_gamma(&s_tl_rng, d->params[1], 1.0);
        return x1 / (x1 + x2);
    }
    case HALA_DFAM_CHI2:
        return hala_rng_gamma(&s_tl_rng, d->params[0] / 2.0, 2.0);
    case HALA_DFAM_STUDENT_T: {
        double z = tl_normal();
        double v = hala_rng_gamma(&s_tl_rng, d->params[0] / 2.0, 2.0);
        return z / sqrt(v / d->params[0]);
    }
    case HALA_DFAM_F: {
        double x1 = hala_rng_gamma(&s_tl_rng, d->params[0] / 2.0, 2.0);
        double x2 = hala_rng_gamma(&s_tl_rng, d->params[1] / 2.0, 2.0);
        return (x1 / d->params[0]) / (x2 / d->params[1]);
    }
    case HALA_DFAM_LOGNORMAL:
        return exp(d->params[0] + d->params[1] * tl_normal());
    case HALA_DFAM_WEIBULL:
        return hala_weibull_ppf(tl_uniform(), d->params[0], d->params[1]);
    case HALA_DFAM_CAUCHY:
        return hala_cauchy_ppf(tl_uniform(), d->params[0], d->params[1]);
    case HALA_DFAM_LAPLACE:
        return hala_laplace_ppf(tl_uniform(), d->params[0], d->params[1]);
    case HALA_DFAM_PARETO: {
        double v = tl_uniform();
        while (v <= 0.0) v = tl_uniform();
        return d->params[1] / pow(v, 1.0 / d->params[0]);
    }
    case HALA_DFAM_RAYLEIGH: {
        double v = tl_uniform();
        while (v <= 0.0) v = tl_uniform();
        return d->params[0] * sqrt(-2.0 * log(v));
    }
    case HALA_DFAM_LOGISTIC:
        return hala_logistic_ppf(tl_uniform(), d->params[0], d->params[1]);
    case HALA_DFAM_GUMBEL:
        return hala_gumbel_ppf(tl_uniform(), d->params[0], d->params[1]);
    case HALA_DFAM_POISSON:
        return (double)hala_rng_poisson(&s_tl_rng, d->params[0]);
    case HALA_DFAM_BINOMIAL:
        return (double)hala_rng_binomial(&s_tl_rng, (int64_t)d->params[0], d->params[1]);
    case HALA_DFAM_GEOMETRIC: {
        double v = tl_uniform();
        while (v <= 0.0) v = tl_uniform();
        return floor(log(v) / log(1.0 - d->params[0]));
    }
    case HALA_DFAM_BERNOULLI:
        return (tl_uniform() < d->params[0]) ? 1.0 : 0.0;
    default:
        /* Fallback: inverse CDF method */
        return hala_dist_ppf(d, tl_uniform());
    }
}

hala_array_t* hala_dist_rvs_array(const hala_distribution_t* d, int64_t n) {
    if (!d || n <= 0) return NULL;
    int64_t shape[] = { n };
    hala_array_t* arr = hala_array_empty(1, shape, HALA_F64);
    if (!arr) return NULL;
    double* data = (double*)arr->data;
    for (int64_t i = 0; i < n; i++)
        data[i] = hala_dist_rvs(d);
    return arr;
}

/* ======================================================================
 * Part 3: Distribution properties (mean, var, std, skew, kurt, entropy, median, mode)
 * ====================================================================== */

double hala_dist_mean_val(const hala_distribution_t* d) {
    if (!d) return 0.0;
    switch (d->family) {
    case HALA_DFAM_NORMAL:      return d->params[0];
    case HALA_DFAM_UNIFORM:     return 0.5 * (d->params[0] + d->params[1]);
    case HALA_DFAM_EXPONENTIAL: return 1.0 / d->params[0];
    case HALA_DFAM_GAMMA:       return d->params[0] * d->params[1];
    case HALA_DFAM_BETA:        return d->params[0] / (d->params[0] + d->params[1]);
    case HALA_DFAM_CHI2:        return d->params[0];
    case HALA_DFAM_STUDENT_T:   return (d->params[0] > 1.0) ? 0.0 : NAN;
    case HALA_DFAM_F:           return (d->params[1] > 2.0) ? d->params[1] / (d->params[1] - 2.0) : NAN;
    case HALA_DFAM_POISSON:     return d->params[0];
    case HALA_DFAM_BINOMIAL:    return d->params[0] * d->params[1];
    case HALA_DFAM_LOGNORMAL:   return exp(d->params[0] + 0.5 * d->params[1] * d->params[1]);
    case HALA_DFAM_WEIBULL:     return d->params[1] * hala_gamma(1.0 + 1.0 / d->params[0]);
    case HALA_DFAM_CAUCHY:      return NAN; /* undefined */
    case HALA_DFAM_LAPLACE:     return d->params[0];
    case HALA_DFAM_PARETO: {
        double a = d->params[0], xm = d->params[1];
        return (a > 1.0) ? a * xm / (a - 1.0) : INFINITY;
    }
    case HALA_DFAM_RAYLEIGH:    return d->params[0] * sqrt(M_PI / 2.0);
    case HALA_DFAM_LOGISTIC:    return d->params[0];
    case HALA_DFAM_GUMBEL:      return d->params[0] + d->params[1] * M_EULER;
    case HALA_DFAM_FRECHET: {
        double a = d->params[0], m = d->params[1], s = d->params[2];
        return (a > 1.0) ? m + s * hala_gamma(1.0 - 1.0 / a) : INFINITY;
    }
    case HALA_DFAM_INVERSE_GAMMA: {
        double a = d->params[0], b = d->params[1];
        return (a > 1.0) ? b / (a - 1.0) : INFINITY;
    }
    case HALA_DFAM_INVERSE_GAUSSIAN: return d->params[0];
    case HALA_DFAM_LOG_LOGISTIC: {
        double al = d->params[0], be = d->params[1];
        if (be <= 1.0) return INFINITY;
        double b = M_PI / be;
        return al * b / sin(b);
    }
    case HALA_DFAM_TRIANGULAR:  return (d->params[0] + d->params[1] + d->params[2]) / 3.0;
    case HALA_DFAM_VONMISES:    return d->params[0];
    case HALA_DFAM_NEGATIVE_BINOMIAL: {
        double r = d->params[0], p = d->params[1];
        return r * (1.0 - p) / p;
    }
    case HALA_DFAM_GEOMETRIC:   return (1.0 - d->params[0]) / d->params[0];
    case HALA_DFAM_HYPERGEOMETRIC: {
        double N = d->params[0], K = d->params[1], n = d->params[2];
        return n * K / N;
    }
    case HALA_DFAM_BERNOULLI:   return d->params[0];
    case HALA_DFAM_BETA_BINOMIAL: {
        double n = d->params[0], a = d->params[1], b = d->params[2];
        return n * a / (a + b);
    }
    default: return NAN;
    }
}

double hala_dist_var_val(const hala_distribution_t* d) {
    if (!d) return 0.0;
    switch (d->family) {
    case HALA_DFAM_NORMAL:      { double s = d->params[1]; return s * s; }
    case HALA_DFAM_UNIFORM:     { double w = d->params[1] - d->params[0]; return w * w / 12.0; }
    case HALA_DFAM_EXPONENTIAL: { double l = d->params[0]; return 1.0 / (l * l); }
    case HALA_DFAM_GAMMA:       { double a = d->params[0], b = d->params[1]; return a * b * b; }
    case HALA_DFAM_BETA: {
        double a = d->params[0], b = d->params[1], s = a + b;
        return a * b / (s * s * (s + 1.0));
    }
    case HALA_DFAM_CHI2:        return 2.0 * d->params[0];
    case HALA_DFAM_STUDENT_T: {
        double v = d->params[0];
        if (v > 2.0) return v / (v - 2.0);
        if (v > 1.0) return INFINITY;
        return NAN;
    }
    case HALA_DFAM_F: {
        double d1 = d->params[0], d2 = d->params[1];
        if (d2 <= 4.0) return (d2 > 2.0) ? INFINITY : NAN;
        return 2.0 * d2 * d2 * (d1 + d2 - 2.0) / (d1 * (d2 - 2.0) * (d2 - 2.0) * (d2 - 4.0));
    }
    case HALA_DFAM_POISSON:     return d->params[0];
    case HALA_DFAM_BINOMIAL:    { double n = d->params[0], p = d->params[1]; return n * p * (1.0 - p); }
    case HALA_DFAM_LOGNORMAL: {
        double mu = d->params[0], s = d->params[1];
        return (exp(s * s) - 1.0) * exp(2.0 * mu + s * s);
    }
    case HALA_DFAM_WEIBULL: {
        double k = d->params[0], lam = d->params[1];
        double g1 = hala_gamma(1.0 + 1.0 / k), g2 = hala_gamma(1.0 + 2.0 / k);
        return lam * lam * (g2 - g1 * g1);
    }
    case HALA_DFAM_CAUCHY:      return NAN;
    case HALA_DFAM_LAPLACE:     { double b = d->params[1]; return 2.0 * b * b; }
    case HALA_DFAM_PARETO: {
        double a = d->params[0], xm = d->params[1];
        if (a <= 2.0) return INFINITY;
        return xm * xm * a / ((a - 1.0) * (a - 1.0) * (a - 2.0));
    }
    case HALA_DFAM_RAYLEIGH:    { double s = d->params[0]; return (4.0 - M_PI) / 2.0 * s * s; }
    case HALA_DFAM_LOGISTIC:    { double s = d->params[1]; return s * s * M_PI * M_PI / 3.0; }
    case HALA_DFAM_GUMBEL:      { double b = d->params[1]; return M_PI * M_PI * b * b / 6.0; }
    case HALA_DFAM_INVERSE_GAMMA: {
        double a = d->params[0], b = d->params[1];
        return (a > 2.0) ? b * b / ((a - 1.0) * (a - 1.0) * (a - 2.0)) : INFINITY;
    }
    case HALA_DFAM_INVERSE_GAUSSIAN: {
        double mu = d->params[0], lam = d->params[1];
        return mu * mu * mu / lam;
    }
    case HALA_DFAM_TRIANGULAR: {
        double a = d->params[0], b = d->params[1], c = d->params[2];
        return (a*a + b*b + c*c - a*b - a*c - b*c) / 18.0;
    }
    case HALA_DFAM_NEGATIVE_BINOMIAL: {
        double r = d->params[0], p = d->params[1];
        return r * (1.0 - p) / (p * p);
    }
    case HALA_DFAM_GEOMETRIC:   { double p = d->params[0]; return (1.0 - p) / (p * p); }
    case HALA_DFAM_HYPERGEOMETRIC: {
        double N = d->params[0], K = d->params[1], n = d->params[2];
        return n * K / N * (1.0 - K / N) * (N - n) / (N - 1.0);
    }
    case HALA_DFAM_BERNOULLI:   { double p = d->params[0]; return p * (1.0 - p); }
    case HALA_DFAM_BETA_BINOMIAL: {
        double n = d->params[0], a = d->params[1], b = d->params[2];
        double s = a + b;
        return n * a * b * (s + n) / (s * s * (s + 1.0));
    }
    default: return NAN;
    }
}

double hala_dist_std_val(const hala_distribution_t* d) {
    double v = hala_dist_var_val(d);
    return (v >= 0.0) ? sqrt(v) : NAN;
}

double hala_dist_skewness_val(const hala_distribution_t* d) {
    if (!d) return NAN;
    switch (d->family) {
    case HALA_DFAM_NORMAL:      return 0.0;
    case HALA_DFAM_UNIFORM:     return 0.0;
    case HALA_DFAM_EXPONENTIAL: return 2.0;
    case HALA_DFAM_GAMMA:       return 2.0 / sqrt(d->params[0]);
    case HALA_DFAM_BETA: {
        double a = d->params[0], b = d->params[1];
        return 2.0 * (b - a) * sqrt(a + b + 1.0) / ((a + b + 2.0) * sqrt(a * b));
    }
    case HALA_DFAM_CHI2:        return sqrt(8.0 / d->params[0]);
    case HALA_DFAM_STUDENT_T:   return (d->params[0] > 3.0) ? 0.0 : NAN;
    case HALA_DFAM_POISSON:     return 1.0 / sqrt(d->params[0]);
    case HALA_DFAM_BINOMIAL: {
        double n = d->params[0], p = d->params[1];
        return (1.0 - 2.0 * p) / sqrt(n * p * (1.0 - p));
    }
    case HALA_DFAM_LOGNORMAL: {
        double s2 = d->params[1] * d->params[1];
        double es2 = exp(s2);
        return (es2 + 2.0) * sqrt(es2 - 1.0);
    }
    case HALA_DFAM_CAUCHY:      return NAN;
    case HALA_DFAM_LAPLACE:     return 0.0;
    case HALA_DFAM_PARETO: {
        double a = d->params[0];
        if (a <= 3.0) return NAN;
        return 2.0 * (1.0 + a) / (a - 3.0) * sqrt((a - 2.0) / a);
    }
    case HALA_DFAM_RAYLEIGH:    return 2.0 * (M_PI - 3.0) * sqrt(M_PI) / pow(4.0 - M_PI, 1.5);
    case HALA_DFAM_LOGISTIC:    return 0.0;
    case HALA_DFAM_GUMBEL:      return 1.14;  /* 12*sqrt(6)*zeta(3)/pi^3 approx */
    case HALA_DFAM_INVERSE_GAMMA: {
        double a = d->params[0];
        return (a > 3.0) ? 4.0 * sqrt(a - 2.0) / (a - 3.0) : NAN;
    }
    case HALA_DFAM_INVERSE_GAUSSIAN: {
        double mu = d->params[0], lam = d->params[1];
        return 3.0 * sqrt(mu / lam);
    }
    case HALA_DFAM_NEGATIVE_BINOMIAL: {
        double r = d->params[0], p = d->params[1];
        return (2.0 - p) / sqrt(r * (1.0 - p));
    }
    case HALA_DFAM_GEOMETRIC:   { double p = d->params[0]; return (2.0 - p) / sqrt(1.0 - p); }
    case HALA_DFAM_BERNOULLI:   { double p = d->params[0]; return (1.0 - 2.0*p) / sqrt(p*(1.0-p)); }
    default: return NAN;
    }
}

double hala_dist_kurtosis_val(const hala_distribution_t* d) {
    if (!d) return NAN;
    switch (d->family) {
    case HALA_DFAM_NORMAL:      return 0.0;
    case HALA_DFAM_UNIFORM:     return -1.2;
    case HALA_DFAM_EXPONENTIAL: return 6.0;
    case HALA_DFAM_GAMMA:       return 6.0 / d->params[0];
    case HALA_DFAM_BETA: {
        double a = d->params[0], b = d->params[1], s = a + b;
        return 6.0 * (a*a*a - a*a*(2.0*b-1.0) + b*b*(b+1.0) - 2.0*a*b*(b+2.0)) / (a*b*(s+2.0)*(s+3.0));
    }
    case HALA_DFAM_CHI2:        return 12.0 / d->params[0];
    case HALA_DFAM_STUDENT_T: {
        double v = d->params[0];
        return (v > 4.0) ? 6.0 / (v - 4.0) : NAN;
    }
    case HALA_DFAM_POISSON:     return 1.0 / d->params[0];
    case HALA_DFAM_BINOMIAL: {
        double n = d->params[0], p = d->params[1];
        return (1.0 - 6.0*p*(1.0-p)) / (n*p*(1.0-p));
    }
    case HALA_DFAM_LOGNORMAL: {
        double s2 = d->params[1] * d->params[1];
        double e = exp(s2);
        return e*e*e*e + 2.0*e*e*e + 3.0*e*e - 6.0;
    }
    case HALA_DFAM_CAUCHY:      return NAN;
    case HALA_DFAM_LAPLACE:     return 3.0;
    case HALA_DFAM_PARETO: {
        double a = d->params[0];
        if (a <= 4.0) return NAN;
        return 6.0*(a*a*a + a*a - 6.0*a - 2.0) / (a*(a-3.0)*(a-4.0));
    }
    case HALA_DFAM_RAYLEIGH:    return -(6.0*M_PI*M_PI - 24.0*M_PI + 16.0) / ((4.0 - M_PI)*(4.0 - M_PI));
    case HALA_DFAM_LOGISTIC:    return 1.2;
    case HALA_DFAM_GUMBEL:      return 2.4;  /* 12/5 */
    case HALA_DFAM_INVERSE_GAMMA: {
        double a = d->params[0];
        return (a > 4.0) ? (30.0*a - 66.0) / ((a-3.0)*(a-4.0)) : NAN;
    }
    case HALA_DFAM_INVERSE_GAUSSIAN: {
        double mu = d->params[0], lam = d->params[1];
        return 15.0 * mu / lam;
    }
    case HALA_DFAM_NEGATIVE_BINOMIAL: {
        double r = d->params[0], p = d->params[1];
        return (6.0 / r) + (p * p) / (r * (1.0 - p));
    }
    case HALA_DFAM_GEOMETRIC:   { double p = d->params[0]; return 6.0 + p*p/(1.0-p); }
    case HALA_DFAM_BERNOULLI:   { double p = d->params[0]; return (1.0-6.0*p*(1.0-p))/(p*(1.0-p)); }
    default: return NAN;
    }
}

double hala_dist_entropy_val(const hala_distribution_t* d) {
    if (!d) return NAN;
    switch (d->family) {
    case HALA_DFAM_NORMAL:      return 0.5 * log(2.0 * M_PI * M_E * d->params[1] * d->params[1]);
    case HALA_DFAM_UNIFORM:     return log(d->params[1] - d->params[0]);
    case HALA_DFAM_EXPONENTIAL: return 1.0 - log(d->params[0]);
    case HALA_DFAM_GAMMA: {
        double a = d->params[0], b = d->params[1];
        return a + log(b) + hala_lgamma(a) + (1.0 - a) * hala_digamma(a);
    }
    case HALA_DFAM_BETA: {
        double a = d->params[0], b = d->params[1];
        return hala_lbeta(a, b) - (a-1.0)*hala_digamma(a) - (b-1.0)*hala_digamma(b) + (a+b-2.0)*hala_digamma(a+b);
    }
    case HALA_DFAM_CAUCHY:      return log(4.0 * M_PI * d->params[1]);
    case HALA_DFAM_LAPLACE:     return 1.0 + log(2.0 * d->params[1]);
    case HALA_DFAM_LOGISTIC:    return log(d->params[1]) + 2.0;
    case HALA_DFAM_GUMBEL:      return log(d->params[1]) + M_EULER + 1.0;
    case HALA_DFAM_RAYLEIGH:    return 1.0 + log(d->params[0] / sqrt(2.0)) + M_EULER / 2.0;
    case HALA_DFAM_BERNOULLI: {
        double p = d->params[0];
        if (p <= 0.0 || p >= 1.0) return 0.0;
        return -p * log(p) - (1.0 - p) * log(1.0 - p);
    }
    default: return NAN;
    }
}

double hala_dist_median_val(const hala_distribution_t* d) {
    return hala_dist_ppf(d, 0.5);
}

double hala_dist_mode_val(const hala_distribution_t* d) {
    if (!d) return NAN;
    switch (d->family) {
    case HALA_DFAM_NORMAL:      return d->params[0];
    case HALA_DFAM_UNIFORM:     return NAN; /* any value in [a,b] */
    case HALA_DFAM_EXPONENTIAL: return 0.0;
    case HALA_DFAM_GAMMA: {
        double a = d->params[0], b = d->params[1];
        return (a >= 1.0) ? (a - 1.0) * b : 0.0;
    }
    case HALA_DFAM_BETA: {
        double a = d->params[0], b = d->params[1];
        if (a > 1.0 && b > 1.0) return (a - 1.0) / (a + b - 2.0);
        if (a <= 1.0 && b > 1.0) return 0.0;
        if (a > 1.0 && b <= 1.0) return 1.0;
        return NAN;
    }
    case HALA_DFAM_CHI2:        return (d->params[0] >= 2.0) ? d->params[0] - 2.0 : 0.0;
    case HALA_DFAM_STUDENT_T:   return 0.0;
    case HALA_DFAM_F: {
        double d1 = d->params[0], d2 = d->params[1];
        return (d1 > 2.0) ? (d1 - 2.0) / d1 * d2 / (d2 + 2.0) : 0.0;
    }
    case HALA_DFAM_POISSON: return floor(d->params[0]);
    case HALA_DFAM_BINOMIAL: return floor((d->params[0] + 1.0) * d->params[1]);
    case HALA_DFAM_LOGNORMAL: {
        double mu = d->params[0], s = d->params[1];
        return exp(mu - s * s);
    }
    case HALA_DFAM_WEIBULL: {
        double k = d->params[0], lam = d->params[1];
        return (k > 1.0) ? lam * pow((k - 1.0) / k, 1.0 / k) : 0.0;
    }
    case HALA_DFAM_CAUCHY:      return d->params[0];
    case HALA_DFAM_LAPLACE:     return d->params[0];
    case HALA_DFAM_PARETO:      return d->params[1]; /* xm */
    case HALA_DFAM_RAYLEIGH:    return d->params[0];
    case HALA_DFAM_LOGISTIC:    return d->params[0];
    case HALA_DFAM_GUMBEL:      return d->params[0];
    case HALA_DFAM_INVERSE_GAMMA: {
        double a = d->params[0], b = d->params[1];
        return b / (a + 1.0);
    }
    case HALA_DFAM_INVERSE_GAUSSIAN: {
        double mu = d->params[0], lam = d->params[1];
        return mu * (sqrt(1.0 + 9.0*mu*mu/(4.0*lam*lam)) - 3.0*mu/(2.0*lam));
    }
    case HALA_DFAM_TRIANGULAR:  return d->params[2]; /* c = mode */
    case HALA_DFAM_GEOMETRIC:   return 0.0;
    case HALA_DFAM_BERNOULLI:   return (d->params[0] > 0.5) ? 1.0 : 0.0;
    default: return NAN;
    }
}

/* ======================================================================
 * Part 4: Parameter domain queries
 * ====================================================================== */

int hala_dist_param_count(hala_dist_family_t family) {
    switch (family) {
    case HALA_DFAM_NORMAL:      return 2;
    case HALA_DFAM_UNIFORM:     return 2;
    case HALA_DFAM_EXPONENTIAL: return 1;
    case HALA_DFAM_GAMMA:       return 2;
    case HALA_DFAM_BETA:        return 2;
    case HALA_DFAM_CHI2:        return 1;
    case HALA_DFAM_STUDENT_T:   return 1;
    case HALA_DFAM_F:           return 2;
    case HALA_DFAM_POISSON:     return 1;
    case HALA_DFAM_BINOMIAL:    return 2;
    case HALA_DFAM_LOGNORMAL:   return 2;
    case HALA_DFAM_WEIBULL:     return 2;
    case HALA_DFAM_CAUCHY:      return 2;
    case HALA_DFAM_LAPLACE:     return 2;
    case HALA_DFAM_PARETO:      return 2;
    case HALA_DFAM_RAYLEIGH:    return 1;
    case HALA_DFAM_LOGISTIC:    return 2;
    case HALA_DFAM_GUMBEL:      return 2;
    case HALA_DFAM_FRECHET:     return 3;
    case HALA_DFAM_GEV:         return 3;
    case HALA_DFAM_GPD:         return 3;
    case HALA_DFAM_INVERSE_GAMMA:    return 2;
    case HALA_DFAM_INVERSE_GAUSSIAN: return 2;
    case HALA_DFAM_LOG_LOGISTIC:     return 2;
    case HALA_DFAM_TRIANGULAR:  return 3;
    case HALA_DFAM_VONMISES:    return 2;
    case HALA_DFAM_NEGATIVE_BINOMIAL: return 2;
    case HALA_DFAM_GEOMETRIC:   return 1;
    case HALA_DFAM_HYPERGEOMETRIC: return 3;
    case HALA_DFAM_ZIPF:        return 2;
    case HALA_DFAM_BERNOULLI:   return 1;
    case HALA_DFAM_BETA_BINOMIAL: return 3;
    default: return 0;
    }
}

hala_param_domain_t hala_dist_param_domain(hala_dist_family_t family, int idx) {
    hala_param_domain_t dom = {"unknown", -INFINITY, INFINITY, 0, 0};
    switch (family) {
    case HALA_DFAM_NORMAL:
        if (idx == 0) { dom.name = "mu";    dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "sigma"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_UNIFORM:
        if (idx == 0) { dom.name = "a"; dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "b"; dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_EXPONENTIAL:
        if (idx == 0) { dom.name = "lambda"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_GAMMA:
        if (idx == 0) { dom.name = "shape"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_BETA:
        if (idx == 0) { dom.name = "a"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "b"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_CHI2:
        if (idx == 0) { dom.name = "df"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_STUDENT_T:
        if (idx == 0) { dom.name = "df"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_F:
        if (idx == 0) { dom.name = "df1"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "df2"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_POISSON:
        if (idx == 0) { dom.name = "lambda"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 1; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_BINOMIAL:
        if (idx == 0) { dom.name = "n"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 1; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "p"; dom.lo = 0; dom.hi = 1; dom.lo_inclusive = 1; dom.hi_inclusive = 1; }
        break;
    case HALA_DFAM_LOGNORMAL:
        if (idx == 0) { dom.name = "mu";    dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "sigma"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_WEIBULL:
        if (idx == 0) { dom.name = "shape"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_CAUCHY:
        if (idx == 0) { dom.name = "loc";   dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_LAPLACE:
        if (idx == 0) { dom.name = "loc";   dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_PARETO:
        if (idx == 0) { dom.name = "shape"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_RAYLEIGH:
        if (idx == 0) { dom.name = "sigma"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_LOGISTIC:
        if (idx == 0) { dom.name = "loc";   dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_GUMBEL:
        if (idx == 0) { dom.name = "loc";   dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_FRECHET:
        if (idx == 0) { dom.name = "shape"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "loc";   dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 2) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_GEV:
        if (idx == 0) { dom.name = "shape"; dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "loc";   dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 2) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_GPD:
        if (idx == 0) { dom.name = "shape"; dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "loc";   dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 2) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_INVERSE_GAMMA:
        if (idx == 0) { dom.name = "shape"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "scale"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_INVERSE_GAUSSIAN:
        if (idx == 0) { dom.name = "mu";     dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "lambda"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_LOG_LOGISTIC:
        if (idx == 0) { dom.name = "alpha"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "beta";  dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_TRIANGULAR:
        if (idx == 0) { dom.name = "a"; dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "b"; dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 2) { dom.name = "c"; dom.lo = -INFINITY; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_VONMISES:
        if (idx == 0) { dom.name = "mu";    dom.lo = -M_PI; dom.hi = M_PI; dom.lo_inclusive = 1; dom.hi_inclusive = 1; }
        if (idx == 1) { dom.name = "kappa"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 1; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_NEGATIVE_BINOMIAL:
        if (idx == 0) { dom.name = "r"; dom.lo = 1; dom.hi = INFINITY; dom.lo_inclusive = 1; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "p"; dom.lo = 0; dom.hi = 1; dom.lo_inclusive = 0; dom.hi_inclusive = 1; }
        break;
    case HALA_DFAM_GEOMETRIC:
        if (idx == 0) { dom.name = "p"; dom.lo = 0; dom.hi = 1; dom.lo_inclusive = 0; dom.hi_inclusive = 1; }
        break;
    case HALA_DFAM_HYPERGEOMETRIC:
        if (idx == 0) { dom.name = "N"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 1; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "K"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 1; dom.hi_inclusive = 0; }
        if (idx == 2) { dom.name = "n"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 1; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_ZIPF:
        if (idx == 0) { dom.name = "s"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "N"; dom.lo = 1; dom.hi = INFINITY; dom.lo_inclusive = 1; dom.hi_inclusive = 0; }
        break;
    case HALA_DFAM_BERNOULLI:
        if (idx == 0) { dom.name = "p"; dom.lo = 0; dom.hi = 1; dom.lo_inclusive = 1; dom.hi_inclusive = 1; }
        break;
    case HALA_DFAM_BETA_BINOMIAL:
        if (idx == 0) { dom.name = "n"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 1; dom.hi_inclusive = 0; }
        if (idx == 1) { dom.name = "a"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        if (idx == 2) { dom.name = "b"; dom.lo = 0; dom.hi = INFINITY; dom.lo_inclusive = 0; dom.hi_inclusive = 0; }
        break;
    default: break;
    }
    return dom;
}

hala_tail_behavior_t hala_dist_tail_behavior(const hala_distribution_t* d) {
    hala_tail_behavior_t t = {0.0, 0.0, 0, 0, 0, 0};
    if (!d) return t;
    switch (d->family) {
    case HALA_DFAM_NORMAL:
        t.left_tail_index = 0; t.right_tail_index = 0;
        t.symmetric = 1; t.hazard_type = 0; break;
    case HALA_DFAM_EXPONENTIAL:
        t.left_bounded = 1; t.right_tail_index = 0;
        t.hazard_type = 2; break;
    case HALA_DFAM_CAUCHY:
        t.left_tail_index = 1; t.right_tail_index = 1;
        t.symmetric = 1; t.hazard_type = 1; break;
    case HALA_DFAM_PARETO:
        t.left_bounded = 1; t.right_tail_index = d->params[0];
        t.hazard_type = 1; break;
    case HALA_DFAM_WEIBULL:
        t.left_bounded = 1;
        t.hazard_type = (d->params[0] < 1.0) ? 1 : (d->params[0] == 1.0) ? 2 : 0;
        break;
    case HALA_DFAM_UNIFORM:
        t.left_bounded = 1; t.right_bounded = 1; t.hazard_type = 0; break;
    case HALA_DFAM_BETA:
        t.left_bounded = 1; t.right_bounded = 1; break;
    case HALA_DFAM_LAPLACE:
        t.symmetric = 1; t.hazard_type = 0; break;
    case HALA_DFAM_LOGISTIC:
        t.symmetric = 1; t.hazard_type = 0; break;
    case HALA_DFAM_STUDENT_T:
        t.left_tail_index = d->params[0]; t.right_tail_index = d->params[0];
        t.symmetric = 1; break;
    case HALA_DFAM_GAMMA:
        t.left_bounded = 1; t.hazard_type = 0; break;
    case HALA_DFAM_LOGNORMAL:
        t.left_bounded = 1; t.hazard_type = 3; break;
    case HALA_DFAM_GUMBEL:
        t.hazard_type = 0; break;
    case HALA_DFAM_FRECHET:
        t.left_bounded = 1; t.right_tail_index = d->params[0]; t.hazard_type = 1; break;
    default: break;
    }
    return t;
}

hala_sampling_info_t hala_dist_sampling_info(const hala_distribution_t* d) {
    hala_sampling_info_t info = {0, 1.0, 0};
    if (!d) return info;
    switch (d->family) {
    case HALA_DFAM_NORMAL:      info.method = 4; info.acceptance_rate = 1.0; break; /* Box-Muller */
    case HALA_DFAM_UNIFORM:     info.method = 0; break;
    case HALA_DFAM_EXPONENTIAL: info.method = 0; break;
    case HALA_DFAM_GAMMA:       info.method = 1; info.acceptance_rate = 0.95; break; /* Marsaglia-Tsang */
    case HALA_DFAM_BETA:        info.method = 4; break; /* via gamma */
    case HALA_DFAM_CHI2:        info.method = 4; break; /* via gamma */
    case HALA_DFAM_STUDENT_T:   info.method = 4; break; /* normal/chi2 ratio */
    case HALA_DFAM_F:           info.method = 4; break; /* chi2 ratio */
    case HALA_DFAM_POISSON:     info.method = 4; break; /* Knuth / normal approx */
    case HALA_DFAM_BINOMIAL:    info.method = 4; break; /* Bernoulli trials / normal */
    case HALA_DFAM_LOGNORMAL:   info.method = 4; break; /* exp(normal) */
    case HALA_DFAM_WEIBULL:     info.method = 0; break;
    case HALA_DFAM_CAUCHY:      info.method = 0; break;
    case HALA_DFAM_LAPLACE:     info.method = 0; break;
    case HALA_DFAM_LOGISTIC:    info.method = 0; break;
    case HALA_DFAM_GUMBEL:      info.method = 0; break;
    case HALA_DFAM_PARETO:      info.method = 0; break;
    case HALA_DFAM_RAYLEIGH:    info.method = 0; break;
    case HALA_DFAM_GEOMETRIC:   info.method = 0; break;
    case HALA_DFAM_BERNOULLI:   info.method = 4; break;
    default:                    info.method = 0; break; /* fallback: invcdf */
    }
    return info;
}

/* ======================================================================
 * Part 5: Fitting and model selection
 * ====================================================================== */

hala_distribution_t hala_dist_fit(hala_dist_family_t family,
                                  const hala_array_t* data) {
    hala_distribution_t d = {};
    d.family = family;
    if (!data || data->size < 2) return d;

    int64_t n = data->size;
    double* x = (double*)data->data;

    /* Compute basic statistics */
    double sum = 0.0, sum2 = 0.0, sum_log = 0.0;
    double xmin = x[0], xmax = x[0];
    int all_positive = 1;
    for (int64_t i = 0; i < n; i++) {
        sum += x[i];
        sum2 += x[i] * x[i];
        if (x[i] > 0.0) sum_log += log(x[i]);
        else all_positive = 0;
        if (x[i] < xmin) xmin = x[i];
        if (x[i] > xmax) xmax = x[i];
    }
    double mean = sum / n;
    double var = sum2 / n - mean * mean;
    if (var < 1e-30) var = 1e-30;
    double stddev = sqrt(var);
    double mean_log = sum_log / n;

    switch (family) {
    case HALA_DFAM_NORMAL:
        d = hala_dist_normal(mean, stddev);
        break;
    case HALA_DFAM_UNIFORM:
        d = hala_dist_uniform(xmin, xmax);
        break;
    case HALA_DFAM_EXPONENTIAL:
        d = hala_dist_exponential((mean > 0.0) ? 1.0 / mean : 1.0);
        break;
    case HALA_DFAM_GAMMA: {
        if (!all_positive || mean <= 0.0) { d = hala_dist_gamma_dist(1.0, 1.0); break; }
        double s = log(mean) - mean_log;
        /* Initial estimate: Choi-Wette approximation */
        double a = (s > 0.0) ? (3.0 - s + sqrt((s - 3.0)*(s - 3.0) + 24.0*s)) / (12.0 * s) : 1.0;
        /* Newton iterations on digamma(a) - log(a) + s = 0 */
        for (int iter = 0; iter < 50; iter++) {
            double da = hala_digamma(a);
            double f = da - log(a) + s;
            /* Approximate trigamma: 1/a + 1/(2*a^2) */
            double fp = 1.0/(a*a) * (0.5 + 1.0/a) > 0 ? 1.0/a + 1.0/(2.0*a*a) - 1.0/a : 1e-6;
            /* trigamma(a) - 1/a */
            fp = 1.0/a - 1.0/(2.0*a*a) + 1.0/(6.0*a*a*a);  /* approx trigamma */
            double step = f / fp;
            a -= step;
            if (a <= 0.0) a = 0.01;
            if (fabs(step) < 1e-10 * a) break;
        }
        double b = mean / a;
        d = hala_dist_gamma_dist(a, b);
        break;
    }
    case HALA_DFAM_BETA: {
        double m = mean, v = var;
        if (m <= 0.0 || m >= 1.0) { d = hala_dist_beta_dist(1.0, 1.0); break; }
        double t = m * (1.0 - m) / v - 1.0;
        if (t <= 0.0) t = 1.0;
        d = hala_dist_beta_dist(m * t, (1.0 - m) * t);
        break;
    }
    case HALA_DFAM_CHI2:
        d = hala_dist_chi2_dist((mean > 0.0) ? mean : 1.0);
        break;
    case HALA_DFAM_STUDENT_T: {
        /* Estimate df from excess kurtosis: kurt = 6/(df-4) => df = 6/kurt + 4 */
        double m4 = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double di = (x[i] - mean) / stddev;
            m4 += di * di * di * di;
        }
        double kurt = m4 / n - 3.0;
        double df = (kurt > 0.1) ? 6.0 / kurt + 4.0 : 30.0;
        if (df < 2.1) df = 2.1;
        d = hala_dist_t_dist(df);
        break;
    }
    case HALA_DFAM_POISSON:
        d = hala_dist_poisson((mean > 0.0) ? mean : 1.0);
        break;
    case HALA_DFAM_BINOMIAL: {
        double p_est = 1.0 - var / mean;
        if (p_est <= 0.0) p_est = 0.5;
        if (p_est >= 1.0) p_est = 0.5;
        int n_est = (int)(mean / p_est + 0.5);
        if (n_est < 1) n_est = 1;
        d = hala_dist_binomial(n_est, p_est);
        break;
    }
    case HALA_DFAM_LOGNORMAL: {
        if (!all_positive) { d = hala_dist_lognormal(0.0, 1.0); break; }
        double var_log = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double dl = log(x[i]) - mean_log;
            var_log += dl * dl;
        }
        var_log /= n;
        d = hala_dist_lognormal(mean_log, sqrt(var_log));
        break;
    }
    case HALA_DFAM_WEIBULL: {
        if (!all_positive) { d = hala_dist_weibull(1.0, 1.0); break; }
        /* Initial estimate from coefficient of variation */
        double cv = stddev / mean;
        double k = 1.0 / cv;  /* rough initial */
        if (k < 0.1) k = 0.1;
        /* Newton iterations */
        double sum_xk, sum_xk_lnx, sum_lnx;
        for (int iter = 0; iter < 50; iter++) {
            sum_xk = 0; sum_xk_lnx = 0; sum_lnx = 0;
            for (int64_t i = 0; i < n; i++) {
                double lnxi = log(x[i]);
                double xk = pow(x[i], k);
                sum_xk += xk;
                sum_xk_lnx += xk * lnxi;
                sum_lnx += lnxi;
            }
            double f = sum_xk_lnx / sum_xk - 1.0 / k - sum_lnx / n;
            /* Approximate derivative */
            double dk = 0.001 * k;
            double sum_xk2 = 0, sum_xk_lnx2 = 0;
            for (int64_t i = 0; i < n; i++) {
                double xk2 = pow(x[i], k + dk);
                sum_xk2 += xk2;
                sum_xk_lnx2 += xk2 * log(x[i]);
            }
            double f2 = sum_xk_lnx2 / sum_xk2 - 1.0 / (k + dk) - sum_lnx / n;
            double fp = (f2 - f) / dk;
            if (fabs(fp) < 1e-30) break;
            double step = f / fp;
            k -= step;
            if (k <= 0.01) k = 0.01;
            if (fabs(step) < 1e-10 * k) break;
        }
        sum_xk = 0;
        for (int64_t i = 0; i < n; i++) sum_xk += pow(x[i], k);
        double lam = pow(sum_xk / n, 1.0 / k);
        d = hala_dist_weibull(k, lam);
        break;
    }
    case HALA_DFAM_CAUCHY: {
        std::vector<double> sorted(x, x + n);
        std::sort(sorted.begin(), sorted.end());
        double med = sorted[n / 2];
        double q1 = sorted[n / 4];
        double q3 = sorted[3 * n / 4];
        double scale = (q3 - q1) / 2.0;
        if (scale <= 0.0) scale = 1.0;
        d = hala_dist_cauchy_dist(med, scale);
        break;
    }
    case HALA_DFAM_LAPLACE: {
        std::vector<double> sorted(x, x + n);
        std::sort(sorted.begin(), sorted.end());
        double med = sorted[n / 2];
        double mad = 0.0;
        for (int64_t i = 0; i < n; i++) mad += fabs(x[i] - med);
        mad /= n;
        if (mad <= 0.0) mad = 1.0;
        d = hala_dist_laplace(med, mad);
        break;
    }
    case HALA_DFAM_PARETO: {
        if (xmin <= 0.0) { d = hala_dist_pareto(1.0, 1.0); break; }
        double log_xm = log(xmin);
        double sum_log_ratio = 0.0;
        for (int64_t i = 0; i < n; i++) sum_log_ratio += log(x[i]) - log_xm;
        double a = (double)n / sum_log_ratio;
        if (a <= 0.0) a = 1.0;
        d = hala_dist_pareto(a, xmin);
        break;
    }
    case HALA_DFAM_RAYLEIGH: {
        double sum_sq = 0.0;
        for (int64_t i = 0; i < n; i++) sum_sq += x[i] * x[i];
        double sigma = sqrt(sum_sq / (2.0 * n));
        if (sigma <= 0.0) sigma = 1.0;
        d = hala_dist_rayleigh(sigma);
        break;
    }
    case HALA_DFAM_LOGISTIC:
        d = hala_dist_logistic(mean, stddev * sqrt(3.0) / M_PI);
        break;
    case HALA_DFAM_GUMBEL: {
        double beta = stddev * sqrt(6.0) / M_PI;
        double mu = mean - M_EULER * beta;
        d = hala_dist_gumbel(mu, beta);
        break;
    }
    case HALA_DFAM_GEOMETRIC: {
        double p_est = 1.0 / (1.0 + mean);
        if (p_est <= 0.0) p_est = 0.01;
        if (p_est > 1.0) p_est = 1.0;
        d = hala_dist_geometric_dist(p_est);
        break;
    }
    case HALA_DFAM_NEGATIVE_BINOMIAL: {
        double p_est = mean / var;
        if (p_est <= 0.0) p_est = 0.5;
        if (p_est >= 1.0) p_est = 0.5;
        int r_est = (int)(mean * p_est / (1.0 - p_est) + 0.5);
        if (r_est < 1) r_est = 1;
        d = hala_dist_negative_binomial(r_est, p_est);
        break;
    }
    case HALA_DFAM_BERNOULLI: {
        double p_est = mean;
        if (p_est < 0.0) p_est = 0.0;
        if (p_est > 1.0) p_est = 1.0;
        d = hala_dist_bernoulli(p_est);
        break;
    }
    case HALA_DFAM_INVERSE_GAMMA: {
        if (mean <= 0.0 || var <= 0.0) { d = hala_dist_inverse_gamma(2.0, 1.0); break; }
        double a = mean * mean / var + 2.0;
        double b = mean * (a - 1.0);
        d = hala_dist_inverse_gamma(a, b);
        break;
    }
    case HALA_DFAM_INVERSE_GAUSSIAN: {
        if (mean <= 0.0) { d = hala_dist_inverse_gaussian(1.0, 1.0); break; }
        double sum_inv = 0.0;
        for (int64_t i = 0; i < n; i++) {
            if (x[i] > 0.0) sum_inv += 1.0 / x[i] - 1.0 / mean;
        }
        double lam = (double)n / sum_inv;
        if (lam <= 0.0) lam = 1.0;
        d = hala_dist_inverse_gaussian(mean, lam);
        break;
    }
    default:
        d = hala_dist_normal(mean, stddev);
        break;
    }
    return d;
}

double hala_dist_loglikelihood(const hala_distribution_t* d,
                               const hala_array_t* data) {
    if (!d || !data || data->size == 0) return -INFINITY;
    double* x = (double*)data->data;
    int64_t n = data->size;
    double ll = 0.0;
    if (d->is_discrete) {
        for (int64_t i = 0; i < n; i++)
            ll += hala_dist_logpmf(d, (int)x[i]);
    } else {
        for (int64_t i = 0; i < n; i++)
            ll += hala_dist_logpdf(d, x[i]);
    }
    return ll;
}

double hala_dist_aic(const hala_distribution_t* d, const hala_array_t* data) {
    double ll = hala_dist_loglikelihood(d, data);
    int k = d ? d->n_params : 0;
    return 2.0 * k - 2.0 * ll;
}

double hala_dist_bic(const hala_distribution_t* d, const hala_array_t* data) {
    if (!data || data->size == 0) return INFINITY;
    double ll = hala_dist_loglikelihood(d, data);
    int k = d ? d->n_params : 0;
    double n = (double)data->size;
    return (double)k * log(n) - 2.0 * ll;
}

/* ======================================================================
 * Part 6: Goodness-of-fit tests
 * ====================================================================== */

hala_gof_result_t hala_dist_ks_gof(const hala_distribution_t* d,
                                    const hala_array_t* data) {
    hala_gof_result_t r = {0.0, 1.0};
    if (!d || !data || data->size == 0) return r;

    int64_t n = data->size;
    double* x = (double*)data->data;

    /* Sort data */
    std::vector<double> sorted(x, x + n);
    std::sort(sorted.begin(), sorted.end());

    /* Compute KS statistic: D = max|F_n(x) - F(x)| */
    double D = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double Fn_upper = (double)(i + 1) / n;
        double Fn_lower = (double)i / n;
        double Fx = hala_dist_cdf(d, sorted[i]);
        double d1 = fabs(Fn_upper - Fx);
        double d2 = fabs(Fn_lower - Fx);
        double dm = (d1 > d2) ? d1 : d2;
        if (dm > D) D = dm;
    }
    r.statistic = D;

    /* Approximate p-value using Kolmogorov distribution */
    /* Marsaglia et al. approximation for large n */
    double sqn = sqrt((double)n);
    double z = (sqn + 0.12 + 0.11 / sqn) * D;
    if (z < 0.27) {
        r.pvalue = 1.0;
    } else if (z < 1.0) {
        double t = exp(-1.233701 * M_PI * M_PI / (z * z));
        r.pvalue = 1.0 - sqrt(2.0 * M_PI) / z * (t + pow(t, 9) + pow(t, 25));
        if (r.pvalue < 0.0) r.pvalue = 0.0;
    } else {
        double t = exp(-2.0 * z * z);
        r.pvalue = 2.0 * (t - pow(t, 4) + pow(t, 9) - pow(t, 16));
        if (r.pvalue < 0.0) r.pvalue = 0.0;
    }
    return r;
}

hala_gof_result_t hala_dist_ad_gof(const hala_distribution_t* d,
                                    const hala_array_t* data) {
    hala_gof_result_t r = {0.0, 1.0};
    if (!d || !data || data->size == 0) return r;

    int64_t n = data->size;
    double* x = (double*)data->data;

    std::vector<double> sorted(x, x + n);
    std::sort(sorted.begin(), sorted.end());

    /* Compute A^2 = -n - S */
    /* S = sum_{i=1}^{n} (2i-1)/n * [ln(F(x_i)) + ln(1-F(x_{n+1-i}))] */
    double S = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double Fi = hala_dist_cdf(d, sorted[i]);
        double Fni = hala_dist_cdf(d, sorted[n - 1 - i]);
        /* Clamp to avoid log(0) */
        if (Fi < 1e-15) Fi = 1e-15;
        if (Fi > 1.0 - 1e-15) Fi = 1.0 - 1e-15;
        if (Fni < 1e-15) Fni = 1e-15;
        if (Fni > 1.0 - 1e-15) Fni = 1.0 - 1e-15;
        double w = (2.0 * (i + 1) - 1.0) / (double)n;
        S += w * (log(Fi) + log(1.0 - Fni));
    }
    double A2 = -(double)n - S;
    r.statistic = A2;

    /* Approximate p-value for case 0 (parameters known) */
    /* Modified A2 for estimated parameters */
    double A2star = A2 * (1.0 + 0.75 / n + 2.25 / (n * n));
    if (A2star < 0.2) {
        r.pvalue = 1.0 - exp(-13.436 + 101.14 * A2star - 223.73 * A2star * A2star);
    } else if (A2star < 0.34) {
        r.pvalue = 1.0 - exp(-8.318 + 42.796 * A2star - 59.938 * A2star * A2star);
    } else if (A2star < 0.6) {
        r.pvalue = exp(0.9177 - 4.279 * A2star - 1.38 * A2star * A2star);
    } else if (A2star < 10.0) {
        r.pvalue = exp(1.2937 - 5.709 * A2star + 0.0186 * A2star * A2star);
    } else {
        r.pvalue = 0.0;
    }
    if (r.pvalue < 0.0) r.pvalue = 0.0;
    if (r.pvalue > 1.0) r.pvalue = 1.0;
    return r;
}

hala_gof_result_t hala_dist_chi2_gof(const hala_distribution_t* d,
                                      const hala_array_t* data, int n_bins) {
    hala_gof_result_t r = {0.0, 1.0};
    if (!d || !data || data->size == 0 || n_bins < 2) return r;

    int64_t n = data->size;
    double* x = (double*)data->data;

    /* Find data range */
    double lo = x[0], hi = x[0];
    for (int64_t i = 1; i < n; i++) {
        if (x[i] < lo) lo = x[i];
        if (x[i] > hi) hi = x[i];
    }
    if (hi <= lo) { hi = lo + 1.0; }

    /* Create bins with equal probability under the fitted distribution */
    std::vector<double> edges(n_bins + 1);
    edges[0] = lo - 1e-10;
    edges[n_bins] = hi + 1e-10;
    for (int b = 1; b < n_bins; b++) {
        double p = (double)b / n_bins;
        edges[b] = hala_dist_ppf(d, p);
    }

    /* Count observed frequencies */
    std::vector<int> observed(n_bins, 0);
    for (int64_t i = 0; i < n; i++) {
        for (int b = 0; b < n_bins; b++) {
            if (x[i] >= edges[b] && x[i] < edges[b + 1]) {
                observed[b]++;
                break;
            }
        }
        /* Handle x[i] == edges[n_bins] */
        if (x[i] >= edges[n_bins]) observed[n_bins - 1]++;
    }

    /* Expected frequency per bin */
    double expected = (double)n / n_bins;

    /* Chi-squared statistic */
    double chi2 = 0.0;
    for (int b = 0; b < n_bins; b++) {
        double diff = (double)observed[b] - expected;
        chi2 += diff * diff / expected;
    }
    r.statistic = chi2;

    /* p-value from chi2 distribution with (n_bins - 1 - n_params) df */
    int df = n_bins - 1 - (d ? d->n_params : 0);
    if (df < 1) df = 1;
    r.pvalue = 1.0 - hala_chi2_cdf(chi2, (double)df);
    return r;
}

/* ======================================================================
 * Part 7: Cleanup
 * ====================================================================== */

void hala_dist_free(hala_distribution_t* d) {
    if (!d) return;
    if (d->extra) {
        free(d->extra);
        d->extra = NULL;
    }
    d->family = HALA_DFAM_NORMAL;
    d->n_params = 0;
}

} /* extern "C" */
