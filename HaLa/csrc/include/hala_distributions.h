/**
 * hala_distributions.h - Probability Distribution Family
 *
 * Topic 02: Complete probability distribution system with unified interface.
 * Covers 37 distribution families, RNG, fitting, and goodness-of-fit.
 */
#ifndef HALA_DISTRIBUTIONS_H
#define HALA_DISTRIBUTIONS_H

#include "hala_ops.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ======================================================================
 * Distribution family enumeration
 * ====================================================================== */
typedef enum {
    HALA_DFAM_NORMAL = 0,
    HALA_DFAM_UNIFORM,
    HALA_DFAM_EXPONENTIAL,
    HALA_DFAM_GAMMA,
    HALA_DFAM_BETA,
    HALA_DFAM_CHI2,
    HALA_DFAM_STUDENT_T,
    HALA_DFAM_F,
    HALA_DFAM_POISSON,
    HALA_DFAM_BINOMIAL,
    HALA_DFAM_LOGNORMAL,
    HALA_DFAM_WEIBULL,
    HALA_DFAM_CAUCHY,
    HALA_DFAM_LAPLACE,
    HALA_DFAM_PARETO,
    HALA_DFAM_RAYLEIGH,
    HALA_DFAM_LOGISTIC,
    HALA_DFAM_GUMBEL,
    HALA_DFAM_FRECHET,
    HALA_DFAM_GEV,
    HALA_DFAM_GPD,
    HALA_DFAM_INVERSE_GAMMA,
    HALA_DFAM_INVERSE_GAUSSIAN,
    HALA_DFAM_LOG_LOGISTIC,
    HALA_DFAM_TRIANGULAR,
    HALA_DFAM_VONMISES,
    HALA_DFAM_NEGATIVE_BINOMIAL,
    HALA_DFAM_GEOMETRIC,
    HALA_DFAM_HYPERGEOMETRIC,
    HALA_DFAM_ZIPF,
    HALA_DFAM_BERNOULLI,
    HALA_DFAM_BETA_BINOMIAL,
    HALA_DFAM_RICE,
    HALA_DFAM_NAKAGAMI,
    HALA_DFAM_MIXTURE,
    HALA_DFAM_KDE,
    HALA_DFAM_EMPIRICAL,
    HALA_DFAM_COUNT
} hala_dist_family_t;

/* ======================================================================
 * Core objects (Topic 02 frozen objects)
 * ====================================================================== */

/** Distribution object - unified representation */
typedef struct hala_distribution {
    hala_dist_family_t family;
    double  params[8];
    int     n_params;
    int     is_discrete;
    int     is_multivariate;
    double  support_lo;
    double  support_hi;
    void*   extra;
} hala_distribution_t;

/** Parameter domain descriptor */
typedef struct {
    const char* name;
    double lo;
    double hi;
    int    lo_inclusive;
    int    hi_inclusive;
} hala_param_domain_t;

/** Tail behavior record */
typedef struct {
    double left_tail_index;
    double right_tail_index;
    int    left_bounded;
    int    right_bounded;
    int    symmetric;
    int    hazard_type;     /* 0=increasing, 1=decreasing, 2=constant, 3=bathtub */
} hala_tail_behavior_t;

/** Sampling method info */
typedef struct {
    int    method;          /* 0=invcdf, 1=rejection, 2=ziggurat, 3=ratio_uniforms, 4=special */
    double acceptance_rate;
    int    requires_setup;
} hala_sampling_info_t;

/* ======================================================================
 * RNG (Xoshiro256** based)
 * ====================================================================== */
typedef struct {
    uint64_t s[4];
} hala_rng_t;

HALA_EXPORT hala_rng_t  hala_rng_create(uint64_t seed);
HALA_EXPORT uint64_t    hala_rng_next_u64(hala_rng_t* rng);
HALA_EXPORT double      hala_rng_next_f64(hala_rng_t* rng);
HALA_EXPORT double      hala_rng_normal(hala_rng_t* rng, double mu, double sigma);
HALA_EXPORT double      hala_rng_exponential(hala_rng_t* rng, double lambda);
HALA_EXPORT double      hala_rng_gamma(hala_rng_t* rng, double shape, double scale);
HALA_EXPORT int64_t     hala_rng_poisson(hala_rng_t* rng, double lambda);
HALA_EXPORT int64_t     hala_rng_binomial(hala_rng_t* rng, int64_t n, double p);
HALA_EXPORT void        hala_rng_shuffle(hala_rng_t* rng, hala_array_t* arr);
HALA_EXPORT hala_array_t* hala_rng_choice(hala_rng_t* rng, const hala_array_t* a,
                                          int64_t n, int replace);
HALA_EXPORT hala_array_t* hala_rng_permutation(hala_rng_t* rng, int64_t n);
HALA_EXPORT hala_array_t* hala_rng_multivariate_normal(
    hala_rng_t* rng, const hala_array_t* mean, const hala_array_t* cov, int64_t n);

/* ======================================================================
 * Distribution constructors
 * ====================================================================== */
HALA_EXPORT hala_distribution_t hala_dist_normal(double mu, double sigma);
HALA_EXPORT hala_distribution_t hala_dist_uniform(double a, double b);
HALA_EXPORT hala_distribution_t hala_dist_exponential(double lambda);
HALA_EXPORT hala_distribution_t hala_dist_gamma_dist(double shape, double scale);
HALA_EXPORT hala_distribution_t hala_dist_beta_dist(double a, double b);
HALA_EXPORT hala_distribution_t hala_dist_chi2_dist(double df);
HALA_EXPORT hala_distribution_t hala_dist_t_dist(double df);
HALA_EXPORT hala_distribution_t hala_dist_f_dist(double df1, double df2);
HALA_EXPORT hala_distribution_t hala_dist_poisson(double lambda);
HALA_EXPORT hala_distribution_t hala_dist_binomial(int n, double p);
HALA_EXPORT hala_distribution_t hala_dist_lognormal(double mu, double sigma);
HALA_EXPORT hala_distribution_t hala_dist_weibull(double shape, double scale);
HALA_EXPORT hala_distribution_t hala_dist_cauchy_dist(double loc, double scale);
HALA_EXPORT hala_distribution_t hala_dist_laplace(double loc, double scale);
HALA_EXPORT hala_distribution_t hala_dist_pareto(double shape, double scale);
HALA_EXPORT hala_distribution_t hala_dist_rayleigh(double sigma);
HALA_EXPORT hala_distribution_t hala_dist_logistic(double loc, double scale);
HALA_EXPORT hala_distribution_t hala_dist_gumbel(double loc, double scale);
HALA_EXPORT hala_distribution_t hala_dist_frechet(double shape, double loc, double scale);
HALA_EXPORT hala_distribution_t hala_dist_gev(double shape, double loc, double scale);
HALA_EXPORT hala_distribution_t hala_dist_gpd(double shape, double loc, double scale);
HALA_EXPORT hala_distribution_t hala_dist_inverse_gamma(double shape, double scale);
HALA_EXPORT hala_distribution_t hala_dist_inverse_gaussian(double mu, double lambda);
HALA_EXPORT hala_distribution_t hala_dist_log_logistic(double alpha, double beta);
HALA_EXPORT hala_distribution_t hala_dist_triangular(double a, double b, double c);
HALA_EXPORT hala_distribution_t hala_dist_vonmises(double mu, double kappa);
HALA_EXPORT hala_distribution_t hala_dist_negative_binomial(int r, double p);
HALA_EXPORT hala_distribution_t hala_dist_geometric_dist(double p);
HALA_EXPORT hala_distribution_t hala_dist_hypergeometric(int N, int K, int n);
HALA_EXPORT hala_distribution_t hala_dist_zipf(double s, int N);
HALA_EXPORT hala_distribution_t hala_dist_bernoulli(double p);
HALA_EXPORT hala_distribution_t hala_dist_beta_binomial(int n, double a, double b);

/* ======================================================================
 * Unified distribution interface
 * ====================================================================== */
HALA_EXPORT double hala_dist_pdf(const hala_distribution_t* d, double x);
HALA_EXPORT double hala_dist_logpdf(const hala_distribution_t* d, double x);
HALA_EXPORT double hala_dist_cdf(const hala_distribution_t* d, double x);
HALA_EXPORT double hala_dist_sf(const hala_distribution_t* d, double x);
HALA_EXPORT double hala_dist_ppf(const hala_distribution_t* d, double p);
HALA_EXPORT double hala_dist_isf(const hala_distribution_t* d, double p);
HALA_EXPORT double hala_dist_rvs(const hala_distribution_t* d);
HALA_EXPORT hala_array_t* hala_dist_rvs_array(const hala_distribution_t* d, int64_t n);
HALA_EXPORT double hala_dist_pmf(const hala_distribution_t* d, int k);
HALA_EXPORT double hala_dist_logpmf(const hala_distribution_t* d, int k);

/* Distribution moments and properties */
HALA_EXPORT double hala_dist_mean_val(const hala_distribution_t* d);
HALA_EXPORT double hala_dist_var_val(const hala_distribution_t* d);
HALA_EXPORT double hala_dist_std_val(const hala_distribution_t* d);
HALA_EXPORT double hala_dist_skewness_val(const hala_distribution_t* d);
HALA_EXPORT double hala_dist_kurtosis_val(const hala_distribution_t* d);
HALA_EXPORT double hala_dist_entropy_val(const hala_distribution_t* d);
HALA_EXPORT double hala_dist_median_val(const hala_distribution_t* d);
HALA_EXPORT double hala_dist_mode_val(const hala_distribution_t* d);

/* Parameter and metadata queries */
HALA_EXPORT int    hala_dist_param_count(hala_dist_family_t family);
HALA_EXPORT hala_param_domain_t  hala_dist_param_domain(hala_dist_family_t family, int idx);
HALA_EXPORT hala_tail_behavior_t hala_dist_tail_behavior(const hala_distribution_t* d);
HALA_EXPORT hala_sampling_info_t hala_dist_sampling_info(const hala_distribution_t* d);

/* ======================================================================
 * Distribution fitting and model selection
 * ====================================================================== */
HALA_EXPORT hala_distribution_t hala_dist_fit(hala_dist_family_t family,
                                              const hala_array_t* data);
HALA_EXPORT double hala_dist_loglikelihood(const hala_distribution_t* d,
                                           const hala_array_t* data);
HALA_EXPORT double hala_dist_aic(const hala_distribution_t* d, const hala_array_t* data);
HALA_EXPORT double hala_dist_bic(const hala_distribution_t* d, const hala_array_t* data);

/* Goodness-of-fit tests */
typedef struct { double statistic; double pvalue; } hala_gof_result_t;
HALA_EXPORT hala_gof_result_t hala_dist_ks_gof(const hala_distribution_t* d,
                                                const hala_array_t* data);
HALA_EXPORT hala_gof_result_t hala_dist_ad_gof(const hala_distribution_t* d,
                                                const hala_array_t* data);
HALA_EXPORT hala_gof_result_t hala_dist_chi2_gof(const hala_distribution_t* d,
                                                  const hala_array_t* data, int n_bins);

/* Cleanup */
HALA_EXPORT void hala_dist_free(hala_distribution_t* d);

/* ======================================================================
 * Standalone continuous distribution functions
 * ====================================================================== */

/* Lognormal */
HALA_EXPORT double hala_lognorm_pdf(double x, double mu, double sigma);
HALA_EXPORT double hala_lognorm_cdf(double x, double mu, double sigma);
HALA_EXPORT double hala_lognorm_ppf(double p, double mu, double sigma);

/* Weibull */
HALA_EXPORT double hala_weibull_pdf(double x, double shape, double scale);
HALA_EXPORT double hala_weibull_cdf(double x, double shape, double scale);
HALA_EXPORT double hala_weibull_ppf(double p, double shape, double scale);

/* Cauchy */
HALA_EXPORT double hala_cauchy_pdf(double x, double loc, double scale);
HALA_EXPORT double hala_cauchy_cdf(double x, double loc, double scale);
HALA_EXPORT double hala_cauchy_ppf(double p, double loc, double scale);

/* Laplace */
HALA_EXPORT double hala_laplace_pdf(double x, double loc, double scale);
HALA_EXPORT double hala_laplace_cdf(double x, double loc, double scale);
HALA_EXPORT double hala_laplace_ppf(double p, double loc, double scale);

/* Pareto */
HALA_EXPORT double hala_pareto_pdf(double x, double shape, double scale);
HALA_EXPORT double hala_pareto_cdf(double x, double shape, double scale);

/* Uniform */
HALA_EXPORT double hala_uniform_pdf(double x, double a, double b);
HALA_EXPORT double hala_uniform_cdf(double x, double a, double b);
HALA_EXPORT double hala_uniform_ppf(double p, double a, double b);

/* Rayleigh */
HALA_EXPORT double hala_rayleigh_pdf(double x, double sigma);
HALA_EXPORT double hala_rayleigh_cdf(double x, double sigma);

/* Logistic */
HALA_EXPORT double hala_logistic_pdf(double x, double loc, double scale);
HALA_EXPORT double hala_logistic_cdf(double x, double loc, double scale);
HALA_EXPORT double hala_logistic_ppf(double p, double loc, double scale);

/* Gumbel */
HALA_EXPORT double hala_gumbel_pdf(double x, double loc, double scale);
HALA_EXPORT double hala_gumbel_cdf(double x, double loc, double scale);
HALA_EXPORT double hala_gumbel_ppf(double p, double loc, double scale);

/* GEV */
HALA_EXPORT double hala_gev_pdf(double x, double xi, double mu, double sigma);
HALA_EXPORT double hala_gev_cdf(double x, double xi, double mu, double sigma);

/* GPD */
HALA_EXPORT double hala_gpd_pdf(double x, double xi, double mu, double sigma);
HALA_EXPORT double hala_gpd_cdf(double x, double xi, double mu, double sigma);

/* Inverse Gamma */
HALA_EXPORT double hala_invgamma_pdf(double x, double a, double b);
HALA_EXPORT double hala_invgamma_cdf(double x, double a, double b);

/* Inverse Gaussian (Wald) */
HALA_EXPORT double hala_invgauss_pdf(double x, double mu, double lambda);
HALA_EXPORT double hala_invgauss_cdf(double x, double mu, double lambda);

/* Triangular */
HALA_EXPORT double hala_triangular_pdf(double x, double a, double b, double c);
HALA_EXPORT double hala_triangular_cdf(double x, double a, double b, double c);

/* Von Mises */
HALA_EXPORT double hala_vonmises_pdf(double x, double mu, double kappa);

/* Log-logistic */
HALA_EXPORT double hala_loglogistic_pdf(double x, double alpha, double beta);
HALA_EXPORT double hala_loglogistic_cdf(double x, double alpha, double beta);

/* ======================================================================
 * Standalone discrete distribution functions
 * ====================================================================== */
HALA_EXPORT double hala_poisson_pmf(int k, double lambda);
HALA_EXPORT double hala_poisson_cdf(int k, double lambda);
HALA_EXPORT double hala_binomial_pmf(int k, int n, double p);
HALA_EXPORT double hala_binomial_cdf(int k, int n, double p);
HALA_EXPORT double hala_nbinom_pmf(int k, int r, double p);
HALA_EXPORT double hala_nbinom_cdf(int k, int r, double p);
HALA_EXPORT double hala_geom_pmf(int k, double p);
HALA_EXPORT double hala_geom_cdf(int k, double p);
HALA_EXPORT double hala_hypergeom_pmf(int k, int N, int K, int n);
HALA_EXPORT double hala_hypergeom_cdf(int k, int N, int K, int n);
HALA_EXPORT double hala_zipf_pmf(int k, double s, int N);
HALA_EXPORT double hala_bernoulli_pmf(int k, double p);
HALA_EXPORT double hala_betabinom_pmf(int k, int n, double a, double b);

#ifdef __cplusplus
}
#endif

#endif /* HALA_DISTRIBUTIONS_H */
