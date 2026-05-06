/**
 * hala_estimation.h - Parameter Estimation
 *
 * Topic 03: MLE, MAP, Method of Moments, Interval Estimation,
 *           Robust Estimation, EM Algorithm, Bootstrap.
 */
#ifndef HALA_ESTIMATION_H
#define HALA_ESTIMATION_H

#include "hala_ops.h"
#include "hala_distributions.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ======================================================================
 * Frozen Object 1: Estimation Task (EstimationTask)
 * ====================================================================== */
typedef enum {
    HALA_EST_MLE = 0,        /* Maximum Likelihood Estimation */
    HALA_EST_MAP,            /* Maximum A Posteriori */
    HALA_EST_MOM,            /* Method of Moments */
    HALA_EST_GMM,            /* Generalized Method of Moments */
    HALA_EST_LMOM,           /* L-Moments */
    HALA_EST_ROBUST_M,       /* M-estimation */
    HALA_EST_ROBUST_S,       /* S-estimation */
    HALA_EST_ROBUST_MM,      /* MM-estimation */
    HALA_EST_EM,             /* Expectation-Maximization */
    HALA_EST_BOOTSTRAP,      /* Bootstrap estimation */
    HALA_EST_JACKKNIFE,      /* Jackknife estimation */
    HALA_EST_BAYES_MEAN,     /* Bayesian posterior mean */
    HALA_EST_BAYES_MAP,      /* Bayesian MAP */
    HALA_EST_COUNT
} hala_est_method_t;

typedef struct {
    hala_est_method_t method;
    hala_dist_family_t target_family;  /* distribution to fit */
    int    n_params;                   /* number of parameters to estimate */
    double initial_guess[8];           /* starting values */
    int    has_initial;                /* 1 if initial_guess is set */
    double tol;                        /* convergence tolerance */
    int    max_iter;                   /* max iterations */
    int    verbose;                    /* 0=silent, 1=summary, 2=per-iter */
} hala_est_task_t;

/* ======================================================================
 * Frozen Object 2: Estimate Record (EstimateRecord)
 * ====================================================================== */
typedef struct {
    double  estimates[8];       /* point estimates */
    double  std_errors[8];      /* standard errors */
    int     n_params;
    double  loglikelihood;      /* log-likelihood at estimates */
    double  aic;
    double  bic;
    int     converged;          /* 1 if converged */
    int     iterations;         /* iterations used */
    double  gradient_norm;      /* final gradient norm */
    hala_est_method_t method;
} hala_estimate_record_t;

/* ======================================================================
 * Frozen Object 3: Interval Card (ConfidenceInterval)
 * ====================================================================== */
typedef enum {
    HALA_CI_WALD = 0,        /* Wald (normal approximation) */
    HALA_CI_PROFILE,         /* Profile likelihood */
    HALA_CI_BOOTSTRAP_PERC,  /* Bootstrap percentile */
    HALA_CI_BOOTSTRAP_BCa,   /* Bootstrap BCa */
    HALA_CI_EXACT,           /* Exact (for special cases) */
    HALA_CI_WILSON,          /* Wilson score (for proportions) */
    HALA_CI_CLOPPER_PEARSON, /* Clopper-Pearson exact (for proportions) */
    HALA_CI_JEFFREYS         /* Jeffreys prior (for proportions) */
} hala_ci_method_t;

typedef struct {
    double lower;
    double upper;
    double confidence;       /* e.g. 0.95 */
    double point_estimate;
    hala_ci_method_t method;
    int    param_index;      /* which parameter */
} hala_ci_t;

/* ======================================================================
 * Frozen Object 4: Convergence Report
 * ====================================================================== */
typedef struct {
    int     converged;
    int     iterations;
    double  final_loglik;
    double  gradient_norm;
    double  param_change;       /* max |theta_new - theta_old| */
    double  loglik_change;      /* |loglik_new - loglik_old| */
    double* loglik_trace;       /* per-iteration log-likelihood (malloc) */
    int     trace_len;
    const char* stop_reason;    /* "converged", "max_iter", "no_improvement" */
} hala_convergence_report_t;

HALA_EXPORT void hala_convergence_report_free(hala_convergence_report_t* r);

/* ======================================================================
 * MLE Estimation
 * ====================================================================== */

/** General MLE for any distribution family */
HALA_EXPORT hala_estimate_record_t hala_mle_fit(
    hala_dist_family_t family, const hala_array_t* data,
    const double* initial, int max_iter, double tol);

/** MLE with convergence report */
HALA_EXPORT hala_estimate_record_t hala_mle_fit_verbose(
    hala_dist_family_t family, const hala_array_t* data,
    const double* initial, int max_iter, double tol,
    hala_convergence_report_t* report);

/* Analytic MLE for common distributions */
HALA_EXPORT hala_estimate_record_t hala_mle_normal(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_exponential(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_poisson(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_bernoulli(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_uniform(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_gamma(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_weibull(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_lognormal(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_beta(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_laplace(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_cauchy(const hala_array_t* data);
HALA_EXPORT hala_estimate_record_t hala_mle_pareto(const hala_array_t* data);

/* ======================================================================
 * Method of Moments
 * ====================================================================== */
HALA_EXPORT hala_estimate_record_t hala_mom_fit(
    hala_dist_family_t family, const hala_array_t* data);

/* L-Moments estimation */
HALA_EXPORT hala_estimate_record_t hala_lmom_fit(
    hala_dist_family_t family, const hala_array_t* data);

/** Compute L-moments (l1, l2, l3, l4) from data */
HALA_EXPORT void hala_lmoments(const hala_array_t* data,
    double* l1, double* l2, double* l3, double* l4);

/* ======================================================================
 * Confidence Intervals
 * ====================================================================== */

/** Wald confidence interval for a single parameter */
HALA_EXPORT hala_ci_t hala_ci_wald(
    double estimate, double std_error, double confidence);

/** Profile likelihood confidence interval */
HALA_EXPORT hala_ci_t hala_ci_profile(
    hala_dist_family_t family, const hala_array_t* data,
    const hala_estimate_record_t* est, int param_idx, double confidence);

/** Bootstrap confidence interval (percentile or BCa) */
HALA_EXPORT hala_ci_t hala_ci_bootstrap(
    hala_dist_family_t family, const hala_array_t* data,
    hala_est_method_t fit_method, int param_idx,
    double confidence, int n_bootstrap, hala_ci_method_t ci_method);

/** Wilson score interval for proportion */
HALA_EXPORT hala_ci_t hala_ci_wilson(int successes, int trials, double confidence);

/** Clopper-Pearson exact interval for proportion */
HALA_EXPORT hala_ci_t hala_ci_clopper_pearson(int successes, int trials, double confidence);

/** Jeffreys interval for proportion */
HALA_EXPORT hala_ci_t hala_ci_jeffreys(int successes, int trials, double confidence);

/** Confidence interval for mean (t-based) */
HALA_EXPORT hala_ci_t hala_ci_mean(const hala_array_t* data, double confidence);

/** Confidence interval for variance (chi2-based) */
HALA_EXPORT hala_ci_t hala_ci_variance(const hala_array_t* data, double confidence);

/** Confidence interval for difference of means */
HALA_EXPORT hala_ci_t hala_ci_mean_diff(
    const hala_array_t* x, const hala_array_t* y, double confidence);

/* ======================================================================
 * Fisher Information & Standard Errors
 * ====================================================================== */

/** Observed Fisher information matrix (n_params x n_params) */
HALA_EXPORT hala_array_t* hala_fisher_information(
    hala_dist_family_t family, const hala_array_t* data,
    const double* params, int n_params);

/** Standard errors from Fisher information */
HALA_EXPORT void hala_mle_std_errors(
    hala_dist_family_t family, const hala_array_t* data,
    const double* params, int n_params, double* std_errors);

/* ======================================================================
 * EM Algorithm
 * ====================================================================== */

/** EM for Gaussian mixture model */
typedef struct {
    int     k;               /* number of components */
    double* weights;         /* mixing weights [k] */
    double* means;           /* component means [k] */
    double* variances;       /* component variances [k] */
    double  loglikelihood;
    int     converged;
    int     iterations;
} hala_gmm_result_t;

HALA_EXPORT hala_gmm_result_t hala_em_gmm(
    const hala_array_t* data, int k, int max_iter, double tol);
HALA_EXPORT void hala_gmm_result_free(hala_gmm_result_t* r);

/** EM for mixture of arbitrary distributions */
typedef struct {
    int     k;
    double* weights;
    hala_distribution_t* components;
    double  loglikelihood;
    int     converged;
    int     iterations;
} hala_mixture_result_t;

HALA_EXPORT hala_mixture_result_t hala_em_mixture(
    const hala_array_t* data, hala_dist_family_t family,
    int k, int max_iter, double tol);
HALA_EXPORT void hala_mixture_result_free(hala_mixture_result_t* r);

/* ======================================================================
 * Bootstrap & Jackknife
 * ====================================================================== */

/** Bootstrap estimate with standard error */
typedef struct {
    double  estimate;        /* mean of bootstrap estimates */
    double  std_error;       /* std of bootstrap estimates */
    double  bias;            /* bootstrap bias estimate */
    double* samples;         /* all bootstrap estimates (malloc) */
    int     n_samples;
} hala_bootstrap_result_t;

HALA_EXPORT hala_bootstrap_result_t hala_bootstrap_mean(
    const hala_array_t* data, int n_bootstrap);
HALA_EXPORT hala_bootstrap_result_t hala_bootstrap_median(
    const hala_array_t* data, int n_bootstrap);
HALA_EXPORT hala_bootstrap_result_t hala_bootstrap_var(
    const hala_array_t* data, int n_bootstrap);
HALA_EXPORT hala_bootstrap_result_t hala_bootstrap_custom(
    const hala_array_t* data, int n_bootstrap,
    double (*statistic)(const hala_array_t*));
HALA_EXPORT void hala_bootstrap_result_free(hala_bootstrap_result_t* r);

/** Jackknife estimate */
typedef struct {
    double  estimate;
    double  std_error;
    double  bias;
} hala_jackknife_result_t;

HALA_EXPORT hala_jackknife_result_t hala_jackknife_mean(const hala_array_t* data);
HALA_EXPORT hala_jackknife_result_t hala_jackknife_var(const hala_array_t* data);
HALA_EXPORT hala_jackknife_result_t hala_jackknife_custom(
    const hala_array_t* data, double (*statistic)(const hala_array_t*));

/* ======================================================================
 * Kernel Density Estimation
 * ====================================================================== */
typedef enum {
    HALA_KDE_GAUSSIAN = 0,
    HALA_KDE_EPANECHNIKOV,
    HALA_KDE_TRIANGULAR,
    HALA_KDE_BIWEIGHT,
    HALA_KDE_COSINE,
    HALA_KDE_TOPHAT
} hala_kde_kernel_t;

typedef struct {
    const hala_array_t* data;  /* reference to original data */
    double bandwidth;
    hala_kde_kernel_t kernel;
    int64_t n;
} hala_kde_t;

/** Create KDE with automatic bandwidth (Silverman rule) */
HALA_EXPORT hala_kde_t hala_kde_create(
    const hala_array_t* data, hala_kde_kernel_t kernel, double bandwidth);

/** Silverman bandwidth selection */
HALA_EXPORT double hala_kde_bandwidth_silverman(const hala_array_t* data);

/** Scott bandwidth selection */
HALA_EXPORT double hala_kde_bandwidth_scott(const hala_array_t* data);

/** Evaluate KDE at a point */
HALA_EXPORT double hala_kde_pdf(const hala_kde_t* kde, double x);

/** Evaluate KDE at multiple points */
HALA_EXPORT hala_array_t* hala_kde_pdf_array(
    const hala_kde_t* kde, const hala_array_t* points);

/** Evaluate KDE CDF at a point (numerical integration) */
HALA_EXPORT double hala_kde_cdf(const hala_kde_t* kde, double x);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ESTIMATION_H */
