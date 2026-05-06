/**
 * HaLa WASM - Statistical Distributions
 * 统计分布模块
 */

#include <emscripten.h>
#include <math.h>
#include <stdint.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_SQRT2
#define M_SQRT2 1.41421356237309504880
#endif

typedef enum {
    HALA_STATUS_SUCCESS = 0,
    HALA_STATUS_ERROR_NULL_POINTER = -1,
    HALA_STATUS_ERROR_INVALID_SIZE = -2
} hala_status_t;

// ============================================================================
// 正态分布
// ============================================================================

/**
 * 正态分布概率密度函数 (PDF)
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_normal_pdf(double x, double mu, double sigma) {
    if (sigma <= 0.0) return 0.0;

    double z = (x - mu) / sigma;
    return exp(-0.5 * z * z) / (sigma * sqrt(2.0 * M_PI));
}

/**
 * 标准正态分布累积分布函数 (CDF)
 * 使用误差函数近似
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_normal_cdf(double x, double mu, double sigma) {
    if (sigma <= 0.0) return 0.0;

    double z = (x - mu) / (sigma * M_SQRT2);
    return 0.5 * (1.0 + erf(z));
}

// ============================================================================
// 均匀分布
// ============================================================================

/**
 * 均匀分布 PDF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_uniform_pdf(double x, double a, double b) {
    if (b <= a) return 0.0;
    if (x < a || x > b) return 0.0;
    return 1.0 / (b - a);
}

/**
 * 均匀分布 CDF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_uniform_cdf(double x, double a, double b) {
    if (b <= a) return 0.0;
    if (x < a) return 0.0;
    if (x > b) return 1.0;
    return (x - a) / (b - a);
}

// ============================================================================
// 指数分布
// ============================================================================

/**
 * 指数分布 PDF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_exponential_pdf(double x, double lambda) {
    if (lambda <= 0.0 || x < 0.0) return 0.0;
    return lambda * exp(-lambda * x);
}

/**
 * 指数分布 CDF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_exponential_cdf(double x, double lambda) {
    if (lambda <= 0.0) return 0.0;
    if (x < 0.0) return 0.0;
    return 1.0 - exp(-lambda * x);
}

// ============================================================================
// 伽马函数和相关分布
// ============================================================================

/**
 * 对数伽马函数（Stirling近似）
 */
static double log_gamma_stirling(double x) {
    if (x <= 0.0) return INFINITY;
    return 0.5 * log(2.0 * M_PI / x) + x * (log(x) - 1.0);
}

/**
 * 伽马分布 PDF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_gamma_pdf(double x, double shape, double scale) {
    if (shape <= 0.0 || scale <= 0.0 || x < 0.0) return 0.0;

    double log_pdf = (shape - 1.0) * log(x) - x / scale
                     - shape * log(scale) - log_gamma_stirling(shape);
    return exp(log_pdf);
}

// ============================================================================
// 卡方分布
// ============================================================================

/**
 * 卡方分布 PDF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_chi2_pdf(double x, double df) {
    if (df <= 0.0 || x < 0.0) return 0.0;

    double k = df / 2.0;
    double log_pdf = (k - 1.0) * log(x) - x / 2.0
                     - k * log(2.0) - log_gamma_stirling(k);
    return exp(log_pdf);
}

// ============================================================================
// t分布
// ============================================================================

/**
 * t分布 PDF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_t_pdf(double x, double df) {
    if (df <= 0.0) return 0.0;

    double log_numerator = log_gamma_stirling((df + 1.0) / 2.0);
    double log_denominator = 0.5 * log(df * M_PI) + log_gamma_stirling(df / 2.0);
    double log_factor = log_numerator - log_denominator;
    double log_term = -(df + 1.0) / 2.0 * log(1.0 + x * x / df);

    return exp(log_factor + log_term);
}

// ============================================================================
// 泊松分布
// ============================================================================

/**
 * 泊松分布 PMF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_poisson_pmf(int k, double lambda) {
    if (lambda <= 0.0 || k < 0) return 0.0;

    // log(P(X=k)) = k*log(lambda) - lambda - log(k!)
    double log_pmf = k * log(lambda) - lambda;

    // 计算 log(k!)
    for (int i = 2; i <= k; i++) {
        log_pmf -= log((double)i);
    }

    return exp(log_pmf);
}

// ============================================================================
// 二项分布
// ============================================================================

/**
 * 对数组合数 log(C(n, k))
 */
static double log_binomial_coeff(int n, int k) {
    if (k < 0 || k > n) return -INFINITY;
    if (k == 0 || k == n) return 0.0;

    double result = 0.0;
    for (int i = 0; i < k; i++) {
        result += log((double)(n - i)) - log((double)(i + 1));
    }
    return result;
}

/**
 * 二项分布 PMF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_binomial_pmf(int k, int n, double p) {
    if (n < 0 || k < 0 || k > n || p < 0.0 || p > 1.0) return 0.0;

    double log_pmf = log_binomial_coeff(n, k)
                     + k * log(p)
                     + (n - k) * log(1.0 - p);
    return exp(log_pmf);
}

// ============================================================================
// 几何分布
// ============================================================================

/**
 * 几何分布 PMF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_geometric_pmf(int k, double p) {
    if (k < 1 || p <= 0.0 || p > 1.0) return 0.0;
    return pow(1.0 - p, k - 1) * p;
}

/**
 * 几何分布 CDF
 */
EMSCRIPTEN_KEEPALIVE
double hala_stats_geometric_cdf(int k, double p) {
    if (k < 1 || p <= 0.0 || p > 1.0) return 0.0;
    return 1.0 - pow(1.0 - p, k);
}
