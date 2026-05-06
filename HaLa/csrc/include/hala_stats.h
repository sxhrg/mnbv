/**
 * hala_stats.h - Statistics library
 */
#ifndef HALA_STATS_H
#define HALA_STATS_H

#include "hala_ops.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Distribution types ─────────────────────────────────────────── */
typedef enum {
    HALA_DIST_NORMAL, HALA_DIST_UNIFORM, HALA_DIST_EXPONENTIAL,
    HALA_DIST_GAMMA, HALA_DIST_BETA, HALA_DIST_CHI2,
    HALA_DIST_STUDENT_T, HALA_DIST_F, HALA_DIST_POISSON,
    HALA_DIST_BINOMIAL, HALA_DIST_LOGNORMAL, HALA_DIST_WEIBULL,
    HALA_DIST_CAUCHY, HALA_DIST_LAPLACE
} hala_dist_type_t;

/* ── Continuous distributions ───────────────────────────────────── */
HALA_EXPORT double hala_norm_pdf(double x, double mu, double sigma);
HALA_EXPORT double hala_norm_cdf(double x, double mu, double sigma);
HALA_EXPORT double hala_norm_ppf(double p, double mu, double sigma);
HALA_EXPORT double hala_norm_rvs(double mu, double sigma);

HALA_EXPORT double hala_t_pdf(double x, double df);
HALA_EXPORT double hala_t_cdf(double x, double df);
HALA_EXPORT double hala_chi2_pdf(double x, double df);
HALA_EXPORT double hala_chi2_cdf(double x, double df);
HALA_EXPORT double hala_f_pdf(double x, double df1, double df2);
HALA_EXPORT double hala_f_cdf(double x, double df1, double df2);

HALA_EXPORT double hala_gamma_pdf(double x, double a, double scale);
HALA_EXPORT double hala_gamma_cdf(double x, double a, double scale);
HALA_EXPORT double hala_beta_pdf(double x, double a, double b);
HALA_EXPORT double hala_beta_cdf(double x, double a, double b);
HALA_EXPORT double hala_exp_pdf(double x, double lambda);
HALA_EXPORT double hala_exp_cdf(double x, double lambda);

/* ── Hypothesis tests ───────────────────────────────────────────── */
typedef struct {
    double statistic;
    double pvalue;
} hala_test_result_t;

HALA_EXPORT hala_test_result_t hala_ttest_1samp(const hala_array_t* x, double popmean);
HALA_EXPORT hala_test_result_t hala_ttest_ind(const hala_array_t* x, const hala_array_t* y);
HALA_EXPORT hala_test_result_t hala_chi2_test(const hala_array_t* observed, const hala_array_t* expected);
HALA_EXPORT hala_test_result_t hala_ks_test(const hala_array_t* x);

/* ── Regression ─────────────────────────────────────────────────── */
typedef struct {
    hala_array_t* coeffs;   /* Regression coefficients */
    double        r_squared;
    double        mse;
} hala_regression_result_t;

HALA_EXPORT hala_regression_result_t hala_ols(const hala_array_t* X, const hala_array_t* y);
HALA_EXPORT void hala_regression_result_free(hala_regression_result_t* r);

/* ── Descriptive stats ──────────────────────────────────────────── */
HALA_EXPORT double hala_median(const hala_array_t* x);
HALA_EXPORT double hala_percentile(const hala_array_t* x, double q);
HALA_EXPORT double hala_skewness(const hala_array_t* x);
HALA_EXPORT double hala_kurtosis(const hala_array_t* x);
HALA_EXPORT hala_array_t* hala_cov(const hala_array_t* X);
HALA_EXPORT hala_array_t* hala_corrcoef(const hala_array_t* X);

#ifdef __cplusplus
}
#endif

#endif /* HALA_STATS_H */
