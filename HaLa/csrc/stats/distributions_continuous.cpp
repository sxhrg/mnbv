/**
 * distributions_continuous.cpp - RNG and continuous distribution implementations
 * Topic 02: Probability Distribution Family
 */
#define HALA_BUILDING
#include "hala_distributions.h"
#include "hala_stats.h"
#include "hala_special.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>
#include <cfloat>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

/* ======================================================================
 * Internal helpers
 * ====================================================================== */

static uint64_t splitmix64(uint64_t* state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static inline uint64_t rotl64(uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

/* ======================================================================
 * RNG - Xoshiro256** implementation
 * ====================================================================== */

hala_rng_t hala_rng_create(uint64_t seed) {
    hala_rng_t rng;
    uint64_t sm = seed;
    rng.s[0] = splitmix64(&sm);
    rng.s[1] = splitmix64(&sm);
    rng.s[2] = splitmix64(&sm);
    rng.s[3] = splitmix64(&sm);
    return rng;
}

uint64_t hala_rng_next_u64(hala_rng_t* rng) {
    /* xoshiro256** */
    const uint64_t result = rotl64(rng->s[1] * 5, 7) * 9;
    const uint64_t t = rng->s[1] << 17;

    rng->s[2] ^= rng->s[0];
    rng->s[3] ^= rng->s[1];
    rng->s[1] ^= rng->s[2];
    rng->s[0] ^= rng->s[3];

    rng->s[2] ^= t;
    rng->s[3] = rotl64(rng->s[3], 45);

    return result;
}

double hala_rng_next_f64(hala_rng_t* rng) {
    return (double)(hala_rng_next_u64(rng) >> 11) * 0x1.0p-53;
}

double hala_rng_normal(hala_rng_t* rng, double mu, double sigma) {
    /* Box-Muller transform */
    double u1, u2;
    do {
        u1 = hala_rng_next_f64(rng);
    } while (u1 <= 0.0);
    u2 = hala_rng_next_f64(rng);
    double z = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
    return mu + sigma * z;
}

double hala_rng_exponential(hala_rng_t* rng, double lambda) {
    double u;
    do {
        u = hala_rng_next_f64(rng);
    } while (u <= 0.0);
    return -log(1.0 - u) / lambda;
}

double hala_rng_gamma(hala_rng_t* rng, double shape, double scale) {
    /* Marsaglia & Tsang's method for shape >= 1 */
    if (shape < 1.0) {
        /* Boost: Gamma(a) = Gamma(a+1) * U^(1/a) */
        double u = hala_rng_next_f64(rng);
        return hala_rng_gamma(rng, shape + 1.0, scale) * pow(u, 1.0 / shape);
    }

    double d = shape - 1.0 / 3.0;
    double c = 1.0 / sqrt(9.0 * d);
    for (;;) {
        double x, v;
        do {
            x = hala_rng_normal(rng, 0.0, 1.0);
            v = 1.0 + c * x;
        } while (v <= 0.0);

        v = v * v * v;
        double u = hala_rng_next_f64(rng);

        /* Squeeze test */
        if (u < 1.0 - 0.0331 * (x * x) * (x * x))
            return d * v * scale;

        if (log(u) < 0.5 * x * x + d * (1.0 - v + log(v)))
            return d * v * scale;
    }
}

int64_t hala_rng_poisson(hala_rng_t* rng, double lambda) {
    if (lambda < 30.0) {
        /* Knuth's algorithm */
        double L = exp(-lambda);
        int64_t k = 0;
        double p = 1.0;
        do {
            k++;
            p *= hala_rng_next_f64(rng);
        } while (p > L);
        return k - 1;
    } else {
        /* Normal approximation for large lambda */
        double x = hala_rng_normal(rng, lambda, sqrt(lambda));
        int64_t k = (int64_t)round(x);
        return k < 0 ? 0 : k;
    }
}

int64_t hala_rng_binomial(hala_rng_t* rng, int64_t n, double p) {
    if (n <= 0) return 0;
    if (p <= 0.0) return 0;
    if (p >= 1.0) return n;

    if (n < 25) {
        /* Direct Bernoulli trials for small n */
        int64_t k = 0;
        for (int64_t i = 0; i < n; i++) {
            if (hala_rng_next_f64(rng) < p)
                k++;
        }
        return k;
    } else {
        /* Normal approximation for large n */
        double mu = n * p;
        double sigma = sqrt(n * p * (1.0 - p));
        double x = hala_rng_normal(rng, mu, sigma);
        int64_t k = (int64_t)round(x);
        if (k < 0) k = 0;
        if (k > n) k = n;
        return k;
    }
}

void hala_rng_shuffle(hala_rng_t* rng, hala_array_t* arr) {
    if (!arr || arr->size <= 1) return;
    int64_t n = arr->size;
    int64_t elem_size = hala_dtype_size(arr->dtype);
    char* data = (char*)arr->data;

    /* Fisher-Yates shuffle */
    for (int64_t i = n - 1; i > 0; i--) {
        uint64_t j = hala_rng_next_u64(rng) % (uint64_t)(i + 1);
        /* Swap elements i and j */
        if ((int64_t)j != i) {
            char* a = data + i * elem_size;
            char* b = data + j * elem_size;
            for (int64_t k = 0; k < elem_size; k++) {
                char tmp = a[k];
                a[k] = b[k];
                b[k] = tmp;
            }
        }
    }
}

hala_array_t* hala_rng_permutation(hala_rng_t* rng, int64_t n) {
    if (n <= 0) return NULL;
    int64_t shape[] = { n };
    hala_array_t* arr = hala_array_empty(1, shape, HALA_I64);
    if (!arr) return NULL;

    int64_t* data = (int64_t*)arr->data;
    for (int64_t i = 0; i < n; i++)
        data[i] = i;

    /* Fisher-Yates shuffle */
    for (int64_t i = n - 1; i > 0; i--) {
        uint64_t j = hala_rng_next_u64(rng) % (uint64_t)(i + 1);
        if ((int64_t)j != i) {
            int64_t tmp = data[i];
            data[i] = data[j];
            data[j] = tmp;
        }
    }
    return arr;
}

hala_array_t* hala_rng_choice(hala_rng_t* rng, const hala_array_t* a,
                              int64_t n, int replace) {
    if (!a || a->size == 0 || n <= 0) return NULL;
    int64_t pop = a->size;

    int64_t shape[] = { n };
    hala_array_t* result = hala_array_empty(1, shape, a->dtype);
    if (!result) return NULL;

    int64_t elem_size = hala_dtype_size(a->dtype);
    char* src = (char*)a->data;
    char* dst = (char*)result->data;

    if (replace) {
        /* Sampling with replacement */
        for (int64_t i = 0; i < n; i++) {
            int64_t idx = (int64_t)(hala_rng_next_u64(rng) % (uint64_t)pop);
            memcpy(dst + i * elem_size, src + idx * elem_size, elem_size);
        }
    } else {
        /* Sampling without replacement via partial Fisher-Yates */
        if (n > pop) n = pop;

        /* Build index array */
        std::vector<int64_t> indices(pop);
        for (int64_t i = 0; i < pop; i++) indices[i] = i;

        for (int64_t i = 0; i < n; i++) {
            int64_t remaining = pop - i;
            uint64_t j = hala_rng_next_u64(rng) % (uint64_t)remaining;
            int64_t pick = indices[i + (int64_t)j];
            indices[i + (int64_t)j] = indices[i];
            indices[i] = pick;
            memcpy(dst + i * elem_size, src + pick * elem_size, elem_size);
        }
    }
    return result;
}

/* ======================================================================
 * Continuous distributions - Lognormal
 * ====================================================================== */

double hala_lognorm_pdf(double x, double mu, double sigma) {
    if (x <= 0.0) return 0.0;
    double lnx = log(x);
    double z = (lnx - mu) / sigma;
    return exp(-0.5 * z * z) / (x * sigma * sqrt(2.0 * M_PI));
}

double hala_lognorm_cdf(double x, double mu, double sigma) {
    if (x <= 0.0) return 0.0;
    return 0.5 * (1.0 + hala_erf((log(x) - mu) / (sigma * sqrt(2.0))));
}

double hala_lognorm_ppf(double p, double mu, double sigma) {
    if (p <= 0.0) return 0.0;
    if (p >= 1.0) return INFINITY;
    return exp(mu + sigma * sqrt(2.0) * hala_erfinv(2.0 * p - 1.0));
}

/* ======================================================================
 * Continuous distributions - Weibull
 * ====================================================================== */

double hala_weibull_pdf(double x, double shape, double scale) {
    if (x < 0.0) return 0.0;
    if (x == 0.0) {
        if (shape < 1.0) return INFINITY;
        if (shape == 1.0) return 1.0 / scale;
        return 0.0;
    }
    double k = shape, lam = scale;
    double xr = x / lam;
    return (k / lam) * pow(xr, k - 1.0) * exp(-pow(xr, k));
}

double hala_weibull_cdf(double x, double shape, double scale) {
    if (x <= 0.0) return 0.0;
    return 1.0 - exp(-pow(x / scale, shape));
}

double hala_weibull_ppf(double p, double shape, double scale) {
    if (p <= 0.0) return 0.0;
    if (p >= 1.0) return INFINITY;
    return scale * pow(-log(1.0 - p), 1.0 / shape);
}

/* ======================================================================
 * Continuous distributions - Cauchy
 * ====================================================================== */

double hala_cauchy_pdf(double x, double loc, double scale) {
    double z = (x - loc) / scale;
    return 1.0 / (M_PI * scale * (1.0 + z * z));
}

double hala_cauchy_cdf(double x, double loc, double scale) {
    return 0.5 + atan((x - loc) / scale) / M_PI;
}

double hala_cauchy_ppf(double p, double loc, double scale) {
    if (p <= 0.0) return -INFINITY;
    if (p >= 1.0) return INFINITY;
    return loc + scale * tan(M_PI * (p - 0.5));
}

/* ======================================================================
 * Continuous distributions - Laplace
 * ====================================================================== */

double hala_laplace_pdf(double x, double loc, double scale) {
    return exp(-fabs(x - loc) / scale) / (2.0 * scale);
}

double hala_laplace_cdf(double x, double loc, double scale) {
    double d = x - loc;
    if (d < 0.0)
        return 0.5 * exp(d / scale);
    else
        return 1.0 - 0.5 * exp(-d / scale);
}

double hala_laplace_ppf(double p, double loc, double scale) {
    if (p <= 0.0) return -INFINITY;
    if (p >= 1.0) return INFINITY;
    if (p < 0.5)
        return loc + scale * log(2.0 * p);
    else
        return loc - scale * log(2.0 * (1.0 - p));
}

/* ======================================================================
 * Continuous distributions - Pareto
 * ====================================================================== */

double hala_pareto_pdf(double x, double shape, double scale) {
    if (x < scale) return 0.0;
    return shape * pow(scale, shape) / pow(x, shape + 1.0);
}

double hala_pareto_cdf(double x, double shape, double scale) {
    if (x < scale) return 0.0;
    return 1.0 - pow(scale / x, shape);
}

/* ======================================================================
 * Continuous distributions - Uniform
 * ====================================================================== */

double hala_uniform_pdf(double x, double a, double b) {
    if (x < a || x > b) return 0.0;
    return 1.0 / (b - a);
}

double hala_uniform_cdf(double x, double a, double b) {
    if (x <= a) return 0.0;
    if (x >= b) return 1.0;
    return (x - a) / (b - a);
}

double hala_uniform_ppf(double p, double a, double b) {
    if (p <= 0.0) return a;
    if (p >= 1.0) return b;
    return a + p * (b - a);
}

/* ======================================================================
 * Continuous distributions - Rayleigh
 * ====================================================================== */

double hala_rayleigh_pdf(double x, double sigma) {
    if (x < 0.0) return 0.0;
    double s2 = sigma * sigma;
    return (x / s2) * exp(-x * x / (2.0 * s2));
}

double hala_rayleigh_cdf(double x, double sigma) {
    if (x < 0.0) return 0.0;
    return 1.0 - exp(-x * x / (2.0 * sigma * sigma));
}

/* ======================================================================
 * Continuous distributions - Logistic
 * ====================================================================== */

double hala_logistic_pdf(double x, double loc, double scale) {
    double z = (x - loc) / scale;
    double ez = exp(-z);
    double denom = 1.0 + ez;
    return ez / (scale * denom * denom);
}

double hala_logistic_cdf(double x, double loc, double scale) {
    double z = (x - loc) / scale;
    return 1.0 / (1.0 + exp(-z));
}

double hala_logistic_ppf(double p, double loc, double scale) {
    if (p <= 0.0) return -INFINITY;
    if (p >= 1.0) return INFINITY;
    return loc + scale * log(p / (1.0 - p));
}

/* ======================================================================
 * Continuous distributions - Gumbel (Type I extreme value)
 * ====================================================================== */

double hala_gumbel_pdf(double x, double loc, double scale) {
    double z = (x - loc) / scale;
    return exp(-(z + exp(-z))) / scale;
}

double hala_gumbel_cdf(double x, double loc, double scale) {
    double z = (x - loc) / scale;
    return exp(-exp(-z));
}

double hala_gumbel_ppf(double p, double loc, double scale) {
    if (p <= 0.0) return -INFINITY;
    if (p >= 1.0) return INFINITY;
    return loc - scale * log(-log(p));
}

/* ======================================================================
 * Continuous distributions - GEV (Generalized Extreme Value)
 * ====================================================================== */

double hala_gev_pdf(double x, double xi, double mu, double sigma) {
    if (sigma <= 0.0) return 0.0;
    double z = (x - mu) / sigma;

    if (fabs(xi) < 1e-12) {
        /* xi -> 0: Gumbel case */
        double t = exp(-z);
        return t * exp(-t) / sigma;
    }

    double w = 1.0 + xi * z;
    if (w <= 0.0) return 0.0;

    double t = pow(w, -1.0 / xi);
    return t * pow(w, -1.0) * exp(-t) / sigma;
    /* Equivalent: (1/sigma) * t^(xi+1) * exp(-t) */
}

double hala_gev_cdf(double x, double xi, double mu, double sigma) {
    if (sigma <= 0.0) return 0.0;
    double z = (x - mu) / sigma;

    if (fabs(xi) < 1e-12) {
        /* Gumbel case */
        return exp(-exp(-z));
    }

    double w = 1.0 + xi * z;
    if (w <= 0.0) {
        return (xi > 0.0) ? 0.0 : 1.0;
    }

    double t = pow(w, -1.0 / xi);
    return exp(-t);
}

/* ======================================================================
 * Continuous distributions - GPD (Generalized Pareto)
 * ====================================================================== */

double hala_gpd_pdf(double x, double xi, double mu, double sigma) {
    if (sigma <= 0.0) return 0.0;
    double z = (x - mu) / sigma;
    if (z < 0.0) return 0.0;

    if (fabs(xi) < 1e-12) {
        /* Exponential case */
        return exp(-z) / sigma;
    }

    double w = 1.0 + xi * z;
    if (w <= 0.0) return 0.0;

    return pow(w, -1.0 / xi - 1.0) / sigma;
}

double hala_gpd_cdf(double x, double xi, double mu, double sigma) {
    if (sigma <= 0.0) return 0.0;
    double z = (x - mu) / sigma;
    if (z < 0.0) return 0.0;

    if (fabs(xi) < 1e-12) {
        /* Exponential case */
        return 1.0 - exp(-z);
    }

    double w = 1.0 + xi * z;
    if (w <= 0.0) {
        return 1.0;
    }

    return 1.0 - pow(w, -1.0 / xi);
}

/* ======================================================================
 * Continuous distributions - Inverse Gamma
 * ====================================================================== */

double hala_invgamma_pdf(double x, double a, double b) {
    if (x <= 0.0) return 0.0;
    return pow(b, a) / hala_gamma(a) * pow(x, -a - 1.0) * exp(-b / x);
}

double hala_invgamma_cdf(double x, double a, double b) {
    if (x <= 0.0) return 0.0;
    /* CDF = 1 - P(a, b/x) where P is the lower regularized gamma */
    return 1.0 - hala_gammainc(a, b / x);
}

/* ======================================================================
 * Continuous distributions - Inverse Gaussian (Wald)
 * ====================================================================== */

double hala_invgauss_pdf(double x, double mu, double lambda) {
    if (x <= 0.0) return 0.0;
    double diff = x - mu;
    return sqrt(lambda / (2.0 * M_PI * x * x * x))
         * exp(-lambda * diff * diff / (2.0 * mu * mu * x));
}

double hala_invgauss_cdf(double x, double mu, double lambda) {
    if (x <= 0.0) return 0.0;
    double sqrtlx = sqrt(lambda / x);
    double xmu = x / mu;
    /* Phi(sqrt(lam/x)*(x/mu - 1)) + exp(2*lam/mu)*Phi(-sqrt(lam/x)*(x/mu + 1)) */
    double term1 = hala_norm_cdf(sqrtlx * (xmu - 1.0), 0.0, 1.0);
    double term2 = exp(2.0 * lambda / mu)
                 * hala_norm_cdf(-sqrtlx * (xmu + 1.0), 0.0, 1.0);
    return term1 + term2;
}

/* ======================================================================
 * Continuous distributions - Triangular
 * ====================================================================== */

double hala_triangular_pdf(double x, double a, double b, double c) {
    /* a = left, b = right, c = mode; a <= c <= b */
    if (x < a || x > b) return 0.0;
    if (x <= c) {
        return 2.0 * (x - a) / ((b - a) * (c - a));
    } else {
        return 2.0 * (b - x) / ((b - a) * (b - c));
    }
}

double hala_triangular_cdf(double x, double a, double b, double c) {
    if (x <= a) return 0.0;
    if (x >= b) return 1.0;
    if (x <= c) {
        double d = x - a;
        return d * d / ((b - a) * (c - a));
    } else {
        double d = b - x;
        return 1.0 - d * d / ((b - a) * (b - c));
    }
}

/* ======================================================================
 * Continuous distributions - Von Mises
 * ====================================================================== */

/** Modified Bessel function I0 via series expansion */
static double bessel_i0(double x) {
    /* I0(x) = sum_{m=0}^{inf} (x/2)^{2m} / (m!)^2 */
    double ax = fabs(x);
    if (ax < 3.75) {
        /* Polynomial approximation for small arguments */
        double sum = 1.0;
        double term = 1.0;
        double x2_4 = (x * x) * 0.25;
        for (int m = 1; m < 30; m++) {
            term *= x2_4 / ((double)m * (double)m);
            sum += term;
            if (fabs(term) < sum * 1e-16) break;
        }
        return sum;
    } else {
        /* Asymptotic expansion for large arguments:
         * I0(x) ~ exp(x)/sqrt(2*pi*x) * (1 + 1/(8x) + ...) */
        double y = 3.75 / ax;
        double ans = 0.39894228 + y * (0.01328592 + y * (0.00225319
                   + y * (-0.00157565 + y * (0.00916281 + y * (-0.02057706
                   + y * (0.02635537 + y * (-0.01647633 + y * 0.00392377)))))));
        return (exp(ax) / sqrt(ax)) * ans;
    }
}

double hala_vonmises_pdf(double x, double mu, double kappa) {
    return exp(kappa * cos(x - mu)) / (2.0 * M_PI * bessel_i0(kappa));
}

/* ======================================================================
 * Continuous distributions - Log-logistic
 * ====================================================================== */

double hala_loglogistic_pdf(double x, double alpha, double beta) {
    if (x <= 0.0) return 0.0;
    double xa = x / alpha;
    double xab = pow(xa, beta);
    double denom = 1.0 + xab;
    return (beta / alpha) * pow(xa, beta - 1.0) / (denom * denom);
}

double hala_loglogistic_cdf(double x, double alpha, double beta) {
    if (x <= 0.0) return 0.0;
    return 1.0 / (1.0 + pow(x / alpha, -beta));
}

} /* extern "C" */
