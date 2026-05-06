/**
 * hala_descriptive_stats.h - Descriptive & Robust Statistics
 *
 * Topic 01: Descriptive Statistics and Robust Statistics
 */
#ifndef HALA_DESCRIPTIVE_STATS_H
#define HALA_DESCRIPTIVE_STATS_H

#include "hala_ops.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Statistical Summary ─────────────────────────────────────────── */
typedef struct {
    int64_t count;
    int64_t missing_count;
    double  mean;
    double  variance;
    double  std_dev;
    double  std_err;
    double  min;
    double  max;
    double  range;
    double  median;
    double  q1;              /* 25th percentile */
    double  q3;              /* 75th percentile */
    double  iqr;             /* interquartile range */
    double  skewness;
    double  kurtosis;        /* excess kurtosis */
    double  cv;              /* coefficient of variation */
    double  geometric_mean;
    double  harmonic_mean;
    double  trimmed_mean;    /* 5% trimmed */
    double  winsorized_mean; /* 5% winsorized */
    double  mad;             /* median absolute deviation */
    double  aad;             /* average absolute deviation */
} hala_stat_summary_t;

/* ── Robust Metrics ──────────────────────────────────────────────── */
typedef struct {
    double median;
    double mad;              /* median absolute deviation */
    double biweight_midvar;  /* biweight midvariance */
    double qn_scale;         /* Qn scale estimator (Rousseeuw & Croux) */
    double sn_scale;         /* Sn scale estimator */
    double huber_location;   /* Huber M-estimator of location */
    double huber_scale;      /* Huber M-estimator of scale */
    double trimmed_mean_10;  /* 10% trimmed mean */
    double trimmed_mean_20;  /* 20% trimmed mean */
    double winsorized_var;   /* 20% winsorized variance */
    double hodges_lehmann;   /* Hodges-Lehmann estimator */
    double tau_scale;        /* Tau scale estimator */
} hala_robust_metrics_t;

/* ── Distribution Compare Card ───────────────────────────────────── */
typedef struct {
    double ks_statistic;       /* KS test statistic vs normal */
    double ks_pvalue;
    double sw_statistic;       /* Shapiro-Wilk statistic */
    double sw_pvalue;
    double ad_statistic;       /* Anderson-Darling statistic */
    double jb_statistic;       /* Jarque-Bera statistic */
    double jb_pvalue;
    double lilliefors_stat;    /* Lilliefors test statistic */
    double lilliefors_pvalue;
    int    is_normal_5pct;     /* 1 if passes normality at 5% significance */
} hala_dist_compare_card_t;

/* ── Outlier Record ──────────────────────────────────────────────── */
typedef struct {
    int64_t* indices;      /* indices of outliers in original array */
    double*  values;       /* values of outliers */
    double*  scores;       /* outlier scores (z-scores, modified z-scores, etc.) */
    int64_t  count;        /* number of outliers found */
    double   lower_fence;  /* lower fence / threshold */
    double   upper_fence;  /* upper fence / threshold */
    int      method;       /* 0=IQR, 1=zscore, 2=modified_zscore, 3=grubbs */
} hala_outlier_record_t;

/* ── Huber M-estimator result ────────────────────────────────────── */
typedef struct {
    double location;
    double scale;
} hala_huber_result_t;

/* ═══════════════════════════════════════════════════════════════════
 * Summary functions
 * ═══════════════════════════════════════════════════════════════════ */

/** Compute full statistical summary for a 1-D array */
HALA_EXPORT hala_stat_summary_t hala_stat_summary_compute(const hala_array_t* x);

/** Compute weighted statistical summary */
HALA_EXPORT hala_stat_summary_t hala_stat_summary_weighted(
    const hala_array_t* x, const hala_array_t* weights);

/** Compute all robust metrics for a 1-D array */
HALA_EXPORT hala_robust_metrics_t hala_robust_metrics_compute(const hala_array_t* x);

/** Compute normality test card */
HALA_EXPORT hala_dist_compare_card_t hala_dist_compare_card_compute(const hala_array_t* x);

/* ═══════════════════════════════════════════════════════════════════
 * Outlier detection
 * ═══════════════════════════════════════════════════════════════════ */

/** IQR fence method: outliers outside [Q1 - k*IQR, Q3 + k*IQR] (k=1.5 typical) */
HALA_EXPORT hala_outlier_record_t hala_outlier_detect_iqr(
    const hala_array_t* x, double k);

/** Z-score method: |z| > threshold */
HALA_EXPORT hala_outlier_record_t hala_outlier_detect_zscore(
    const hala_array_t* x, double threshold);

/** Modified Z-score using MAD: |0.6745*(x-median)/MAD| > threshold */
HALA_EXPORT hala_outlier_record_t hala_outlier_detect_modified_zscore(
    const hala_array_t* x, double threshold);

/** Grubbs test (iterative, alpha = significance level e.g. 0.05) */
HALA_EXPORT hala_outlier_record_t hala_outlier_detect_grubbs(
    const hala_array_t* x, double alpha);

/** Free memory owned by an outlier record */
HALA_EXPORT void hala_outlier_record_free(hala_outlier_record_t* r);

/* ═══════════════════════════════════════════════════════════════════
 * Descriptive statistics — individual functions
 * ═══════════════════════════════════════════════════════════════════ */

/** Geometric mean: exp(mean(log(x))), requires all x > 0 */
HALA_EXPORT double hala_geometric_mean(const hala_array_t* x);

/** Harmonic mean: n / sum(1/x), requires all x != 0 */
HALA_EXPORT double hala_harmonic_mean(const hala_array_t* x);

/**
 * Trimmed mean: discard `trim` fraction from each tail (0 < trim < 0.5).
 * E.g. trim=0.05 gives 5% trimmed mean.
 */
HALA_EXPORT double hala_trimmed_mean(const hala_array_t* x, double trim);

/**
 * Winsorized mean: replace values beyond `trim` fraction tails with fence values.
 * E.g. trim=0.05 gives 5% winsorized mean.
 */
HALA_EXPORT double hala_winsorized_mean(const hala_array_t* x, double trim);

/** Weighted mean: sum(w*x) / sum(w) */
HALA_EXPORT double hala_weighted_mean(const hala_array_t* x, const hala_array_t* weights);

/** Weighted variance (ddof=1 by default) */
HALA_EXPORT double hala_weighted_var(
    const hala_array_t* x, const hala_array_t* weights, int ddof);

/**
 * Mode: most frequent value (for continuous data uses histogram binning).
 * Returns NaN if array is empty.
 */
HALA_EXPORT double hala_mode(const hala_array_t* x);

/**
 * Shannon entropy: -sum(p * log(p)), treats x as probability distribution.
 * Values are normalized to sum to 1 if they don't already.
 * base: 0=nats (natural log), 2=bits, 10=hartleys
 */
HALA_EXPORT double hala_entropy(const hala_array_t* x, int base);

/**
 * Cross-entropy: -sum(p * log(q))
 * p and q must have the same length.
 */
HALA_EXPORT double hala_cross_entropy(
    const hala_array_t* p, const hala_array_t* q, int base);

/**
 * KL divergence: sum(p * log(p/q))
 * p and q must have the same length.
 */
HALA_EXPORT double hala_kl_divergence(
    const hala_array_t* p, const hala_array_t* q, int base);

/**
 * Mutual information between two discrete distributions represented as
 * a joint probability matrix (2-D array, shape [m, n]).
 */
HALA_EXPORT double hala_mutual_information(const hala_array_t* joint_prob, int base);

/* ═══════════════════════════════════════════════════════════════════
 * Robust statistics — individual functions
 * ═══════════════════════════════════════════════════════════════════ */

/** Median absolute deviation: median(|x - median(x)|) */
HALA_EXPORT double hala_mad(const hala_array_t* x);

/** Biweight midvariance (robust variance estimator) */
HALA_EXPORT double hala_biweight_midvariance(const hala_array_t* x);

/**
 * Qn scale estimator (Rousseeuw & Croux 1993):
 * 2.2219 * {|x_i - x_j|; i<j}_(h-th order statistic)
 * where h = C(floor(n/2)+1, 2)
 */
HALA_EXPORT double hala_qn_scale(const hala_array_t* x);

/**
 * Sn scale estimator (Rousseeuw & Croux 1993):
 * 1.1926 * median_i( median_j(|x_i - x_j|) )
 */
HALA_EXPORT double hala_sn_scale(const hala_array_t* x);

/**
 * Huber M-estimator of location and scale (IRLS).
 * k: tuning constant (default 1.345 for 95% efficiency under normality).
 * Returns both location and scale estimates.
 */
HALA_EXPORT hala_huber_result_t hala_huber_m_estimate(const hala_array_t* x, double k);

/**
 * Hodges-Lehmann estimator: median of all pairwise averages (x_i + x_j)/2, i<=j.
 */
HALA_EXPORT double hala_hodges_lehmann(const hala_array_t* x);

/**
 * Tau scale estimator (Yohai & Zamar 1988):
 * robust scale combining M-scale and biweight.
 */
HALA_EXPORT double hala_tau_scale(const hala_array_t* x);

/* ═══════════════════════════════════════════════════════════════════
 * Normality tests
 * ═══════════════════════════════════════════════════════════════════ */

/** Shapiro-Wilk test for normality (n <= 5000 recommended) */
HALA_EXPORT hala_test_result_t hala_shapiro_wilk(const hala_array_t* x);

/** Anderson-Darling test for normality */
HALA_EXPORT hala_test_result_t hala_anderson_darling(const hala_array_t* x);

/** Jarque-Bera test based on skewness and kurtosis */
HALA_EXPORT hala_test_result_t hala_jarque_bera(const hala_array_t* x);

/** Lilliefors test (KS test with estimated parameters) */
HALA_EXPORT hala_test_result_t hala_lilliefors(const hala_array_t* x);

/* ═══════════════════════════════════════════════════════════════════
 * Order statistics
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Return the k-th order statistic (0-based, k=0 is minimum).
 * Uses partial sort (O(n) average via nth_element).
 */
HALA_EXPORT double hala_order_statistics(const hala_array_t* x, int64_t k);

/**
 * Compute ranks of elements (1-based).
 * method: 0=average (ties get mean rank), 1=min, 2=max, 3=dense, 4=ordinal
 * Returns a new HALA_F64 array of ranks.
 */
HALA_EXPORT hala_array_t* hala_rank(const hala_array_t* x, int method);

/**
 * Compute quantile(s) at probability p in [0,1].
 * interp: 0=linear, 1=lower, 2=higher, 3=midpoint, 4=nearest
 * Returns scalar double.
 */
HALA_EXPORT double hala_quantile(const hala_array_t* x, double p, int interp);

#ifdef __cplusplus
}
#endif

#endif /* HALA_DESCRIPTIVE_STATS_H */
