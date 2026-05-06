/**
 * random.c - Random sampling and Monte Carlo foundations
 * Topic 11. Xoshiro256** PRNG, distributions, quasi-random.
 * Pure C11, no external dependencies.
 */
#define HALA_BUILDING
#include "../include/hala_random.h"
#include "../include/hala_memory.h"
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static double s_fabs(double x) {
    uint64_t b; memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r; memcpy(&r, &b, 8); return r;
}
static double s_nan(void) {
    uint64_t bits = UINT64_C(0x7FF8000000000000);
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}
static double s_sqrt(double x) {
    if (x <= 0.0) return 0.0;
    uint64_t bits; memcpy(&bits, &x, 8);
    bits = (bits >> 1) + UINT64_C(0x1FF8000000000000);
    double g; memcpy(&g, &bits, 8);
    for (int i = 0; i < 6; i++) g = 0.5 * (g + x / g);
    return g;
}
static double s_ln(double x) {
    if (x <= 0.0) return -1e308;
    uint64_t bits; memcpy(&bits, &x, 8);
    int32_t e = (int32_t)((bits >> 52) & 0x7FF) - 1023;
    uint64_t mb = (bits & UINT64_C(0x000FFFFFFFFFFFFF)) | UINT64_C(0x3FF0000000000000);
    double m; memcpy(&m, &mb, 8);
    double t = m - 1.0, sum = 0.0, term = t;
    for (int i = 1; i <= 50; i++) { sum += term / i; term *= -t; if (s_fabs(term / i) < 1e-17) break; }
    return sum + e * 0.6931471805599453;
}
static double s_exp(double x) {
    if (x > 709.0) return INFINITY;
    if (x < -745.0) return 0.0;
    double ln2 = 0.6931471805599453;
    int k = (int)(x / ln2 + (x >= 0 ? 0.5 : -0.5));
    double r = x - k * ln2;
    double t = 1.0, s = 1.0;
    for (int i = 1; i <= 25; i++) { t *= r / i; s += t; }
    if (k >= 0) { for (int i = 0; i < k; i++) s *= 2.0; }
    else { for (int i = 0; i < -k; i++) s *= 0.5; }
    return s;
}

static int s_quasi_type_is_valid(hala_rng_quasi_type_t type) {
    return type == HALA_RNG_QUASI_HALTON ||
           type == HALA_RNG_QUASI_SOBOL ||
           type == HALA_RNG_QUASI_HAMMERSLEY;
}

/* ═══════════════════════════════════════════════════════════════════
 * Xoshiro256** PRNG
 * ═══════════════════════════════════════════════════════════════════ */

static uint64_t s_rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

static uint64_t s_splitmix64(uint64_t* state) {
    uint64_t z = (*state += UINT64_C(0x9E3779B97F4A7C15));
    z = (z ^ (z >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94D049BB133111EB);
    return z ^ (z >> 31);
}

hala_status_t hala_rng_seed(hala_rng_state_t* state, uint64_t seed) {
    if (!state) return HALA_ERR_NULL_PTR;
    uint64_t sm = seed;
    state->s[0] = s_splitmix64(&sm);
    state->s[1] = s_splitmix64(&sm);
    state->s[2] = s_splitmix64(&sm);
    state->s[3] = s_splitmix64(&sm);
    return HALA_OK;
}

hala_status_t hala_rng_seed_array(hala_rng_state_t* state, const uint64_t* seeds, int32_t n) {
    if (!state || !seeds) return HALA_ERR_NULL_PTR;
    if (n <= 0) return HALA_ERR_INVALID_ARG;
    uint64_t sm = seeds[0];
    for (int32_t i = 1; i < n; i++) sm ^= seeds[i] * UINT64_C(0x9E3779B97F4A7C15);
    return hala_rng_seed(state, sm);
}

uint64_t hala_rng_next_u64(hala_rng_state_t* state) {
    uint64_t result = s_rotl(state->s[1] * 5, 7) * 9;
    uint64_t t = state->s[1] << 17;
    state->s[2] ^= state->s[0];
    state->s[3] ^= state->s[1];
    state->s[1] ^= state->s[2];
    state->s[0] ^= state->s[3];
    state->s[2] ^= t;
    state->s[3] = s_rotl(state->s[3], 45);
    return result;
}

double hala_rng_next_f64(hala_rng_state_t* state) {
    return (double)(hala_rng_next_u64(state) >> 11) * 1.1102230246251565e-16;
}

/* ═══════════════════════════════════════════════════════════════════
 * Distributions
 * ═══════════════════════════════════════════════════════════════════ */

double hala_rng_uniform(hala_rng_state_t* state, double a, double b) {
    if (!state) return s_nan();
    return a + (b - a) * hala_rng_next_f64(state);
}

double hala_rng_normal(hala_rng_state_t* state, double mu, double sigma) {
    if (!state || sigma < 0.0) return s_nan();
    if (sigma == 0.0) return mu;
    /* Box-Muller transform */
    double u1 = hala_rng_next_f64(state);
    double u2 = hala_rng_next_f64(state);
    if (u1 < 1e-300) u1 = 1e-300;
    double z = s_sqrt(-2.0 * s_ln(u1));
    double pi2 = 6.28318530717958648;
    /* cos(2*pi*u2) via Taylor */
    double angle = pi2 * u2;
    double y = angle;
    double pi_val = 3.14159265358979324;
    y = y - ((int)(y / pi2)) * pi2;
    if (y > pi_val) y -= pi2;
    if (y < -pi_val) y += pi2;
    double t = 1.0, s = 1.0, y2 = y * y;
    for (int i = 1; i <= 15; i++) { t *= -y2 / ((2*i-1)*(2*i)); s += t; }
    return mu + sigma * z * s;
}

double hala_rng_exponential(hala_rng_state_t* state, double lambda) {
    if (!state || lambda <= 0.0) return s_nan();
    double u = hala_rng_next_f64(state);
    if (u < 1e-300) u = 1e-300;
    return -s_ln(u) / lambda;
}

int32_t hala_rng_poisson(hala_rng_state_t* state, double lambda) {
    if (!state || lambda < 0.0) return -1;
    if (lambda == 0.0) return 0;
    /* Knuth algorithm for small lambda */
    double L = s_exp(-lambda);
    int32_t k = 0;
    double p = 1.0;
    do { k++; p *= hala_rng_next_f64(state); } while (p > L);
    return k - 1;
}

double hala_rng_gamma_dist(hala_rng_state_t* state, double alpha, double beta) {
    if (!state || alpha <= 0.0 || beta <= 0.0) return s_nan();
    if (alpha < 1.0) {
        double u = hala_rng_next_f64(state);
        double g;
        if (u < 1e-300) u = 1e-300;
        g = hala_rng_gamma_dist(state, alpha + 1.0, beta);
        return g * s_exp(s_ln(u) / alpha);
    }
    /* Marsaglia and Tsang method for alpha >= 1 */
    double a = alpha;
    double d = a - 1.0 / 3.0;
    double c = 1.0 / s_sqrt(9.0 * d);
    double x, v;
    for (;;) {
        do { x = hala_rng_normal(state, 0.0, 1.0); v = 1.0 + c * x; } while (v <= 0.0);
        v = v * v * v;
        double u = hala_rng_next_f64(state);
        if (u < 1.0 - 0.0331 * x * x * x * x) return d * v / beta;
        if (s_ln(u) < 0.5 * x * x + d * (1.0 - v + s_ln(v))) return d * v / beta;
    }
}

double hala_rng_beta_dist(hala_rng_state_t* state, double a, double b) {
    if (!state || a <= 0.0 || b <= 0.0) return s_nan();
    double x = hala_rng_gamma_dist(state, a, 1.0);
    double y = hala_rng_gamma_dist(state, b, 1.0);
    return x / (x + y);
}

double hala_rng_cauchy(hala_rng_state_t* state, double x0, double gamma) {
    if (!state || gamma <= 0.0) return s_nan();
    double u = hala_rng_next_f64(state);
    /* tan(pi*(u - 0.5)) */
    double pi = 3.14159265358979324;
    double angle = pi * (u - 0.5);
    /* tan via sin/cos Taylor */
    double s_val = angle, c_val = 1.0;
    double a2 = angle * angle;
    double ts = angle, tc = 1.0;
    for (int i = 1; i <= 15; i++) {
        ts *= -a2 / ((2*i)*(2*i+1));
        s_val += ts;
        tc *= -a2 / ((2*i-1)*(2*i));
        c_val += tc;
    }
    return x0 + gamma * s_val / c_val;
}

double hala_rng_lognormal(hala_rng_state_t* state, double mu, double sigma) {
    if (!state || sigma < 0.0) return s_nan();
    return s_exp(hala_rng_normal(state, mu, sigma));
}

/* ═══════════════════════════════════════════════════════════════════
 * Sampling utilities
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_rng_shuffle(hala_rng_state_t* state, double* arr, int32_t n) {
    if (!state || !arr) return HALA_ERR_NULL_PTR;
    if (n < 0) return HALA_ERR_INVALID_ARG;
    for (int32_t i = n - 1; i > 0; i--) {
        uint64_t j = hala_rng_next_u64(state) % (uint64_t)(i + 1);
        double tmp = arr[i]; arr[i] = arr[j]; arr[j] = tmp;
    }
    return HALA_OK;
}

hala_status_t hala_rng_choice(hala_rng_state_t* state, const double* arr, int32_t n,
                                double* out, int32_t k, int32_t replace) {
    double* tmp = NULL;

    if (!state || !arr || !out) return HALA_ERR_NULL_PTR;
    if (n <= 0 || k < 0) return HALA_ERR_INVALID_ARG;
    if (!replace && k > n) return HALA_ERR_INVALID_ARG;
    if (k == 0) return HALA_OK;
    if (replace) {
        for (int32_t i = 0; i < k; i++)
            out[i] = arr[hala_rng_next_u64(state) % (uint64_t)n];
    } else {
        /* Fisher-Yates partial shuffle */
        tmp = (double*)hala_alloc((size_t)n * sizeof(double));
        if (!tmp) return HALA_ERR_ALLOC;
        memcpy(tmp, arr, (size_t)n * sizeof(double));
        for (int32_t i = 0; i < k; i++) {
            uint64_t j = (uint64_t)i + hala_rng_next_u64(state) % (uint64_t)(n - i);
            double t = tmp[i]; tmp[i] = tmp[(size_t)j]; tmp[(size_t)j] = t;
            out[i] = tmp[i];
        }
        hala_free(tmp);
    }
    return HALA_OK;
}

hala_status_t hala_rng_fill_uniform(hala_rng_state_t* state, double* out, int32_t n,
                                      double a, double b) {
    if (!state || !out) return HALA_ERR_NULL_PTR;
    if (n < 0) return HALA_ERR_INVALID_ARG;
    for (int32_t i = 0; i < n; i++) out[i] = hala_rng_uniform(state, a, b);
    return HALA_OK;
}

hala_status_t hala_rng_fill_normal(hala_rng_state_t* state, double* out, int32_t n,
                                     double mu, double sigma) {
    if (!state || !out) return HALA_ERR_NULL_PTR;
    if (n < 0) return HALA_ERR_INVALID_ARG;
    for (int32_t i = 0; i < n; i++) out[i] = hala_rng_normal(state, mu, sigma);
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Monte Carlo integration
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_rng_monte_carlo(hala_rng_mc_func_t f, void* ctx,
                                     int32_t dim, uint64_t n_samples,
                                     const double* lo, const double* hi,
                                     hala_rng_state_t* state,
                                     hala_rng_mc_result_t* result) {
    if (!f || !lo || !hi || !state || !result) return HALA_ERR_NULL_PTR;
    if (dim <= 0 || dim > 64 || n_samples == 0u) return HALA_ERR_INVALID_ARG;
    memset(result, 0, sizeof(*result));

    double volume = 1.0;
    for (int32_t d = 0; d < dim; d++) {
        if (hi[d] < lo[d]) return HALA_ERR_INVALID_ARG;
        volume *= (hi[d] - lo[d]);
    }

    double sum = 0.0, sum_sq = 0.0;
    double x[64];

    for (uint64_t i = 0; i < n_samples; i++) {
        for (int32_t d = 0; d < dim; d++)
            x[d] = hala_rng_uniform(state, lo[d], hi[d]);
        double val = f(x, dim, ctx);
        sum += val;
        sum_sq += val * val;
    }

    double n = (double)n_samples;
    result->mean = sum / n * volume;
    result->variance = (sum_sq / n - (sum / n) * (sum / n)) * volume * volume;
    result->std_error = s_sqrt(result->variance / n);
    result->n_samples = n_samples;
    result->converged = 1;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Quasi-random: Halton sequence
 * ═══════════════════════════════════════════════════════════════════ */

static const int32_t s_primes[] = {2,3,5,7,11,13,17,19,23,29,31,37,41,43,47,53,59,61,67,71};

hala_status_t hala_rng_halton(int32_t index, int32_t dim, double* out) {
    if (!out) return HALA_ERR_NULL_PTR;
    if (index < 0 || dim <= 0 || dim > 20) return HALA_ERR_INVALID_ARG;
    for (int32_t d = 0; d < dim; d++) {
        int32_t base = s_primes[d];
        double f = 1.0, r = 0.0;
        int32_t i = index;
        while (i > 0) {
            f /= base;
            r += f * (i % base);
            i /= base;
        }
        out[d] = r;
    }
    return HALA_OK;
}

hala_status_t hala_rng_quasi_init(hala_rng_quasi_state_t* qs,
                                    hala_rng_quasi_type_t type, int32_t dim) {
    if (!qs) return HALA_ERR_NULL_PTR;
    if (!s_quasi_type_is_valid(type) || dim <= 0 || dim > 20) return HALA_ERR_INVALID_ARG;
    qs->type = type;
    qs->dimension = dim;
    qs->index = 0;
    return HALA_OK;
}

hala_status_t hala_rng_quasi_next(hala_rng_quasi_state_t* qs, double* out) {
    if (!qs || !out) return HALA_ERR_NULL_PTR;
    if (!s_quasi_type_is_valid(qs->type) || qs->dimension <= 0 || qs->dimension > 20) {
        return HALA_ERR_INVALID_ARG;
    }
    if (qs->index >= (uint64_t)INT_MAX) return HALA_ERR_INVALID_ARG;
    qs->index++;
    return hala_rng_halton((int32_t)qs->index, qs->dimension, out);
}

/* ═══════════════════════════════════════════════════════════════════
 * Latin Hypercube Sampling (LHS)
 * Stratified sampling: divide each dimension into n equal strata,
 * place exactly one sample per stratum, then shuffle.
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_rng_latin_hypercube(hala_rng_state_t* state,
                                        int32_t n_samples, int32_t dim,
                                        const double* lo, const double* hi,
                                        double* out)
{
    if (!state || !lo || !hi || !out) return HALA_ERR_NULL_PTR;
    if (n_samples < 1 || dim < 1) return HALA_ERR_INVALID_ARG;
    for (int32_t d = 0; d < dim; d++) {
        if (hi[d] < lo[d]) return HALA_ERR_INVALID_ARG;
    }

    /* For each dimension, create stratified samples then shuffle */
    for (int32_t d = 0; d < dim; d++) {
        double range = hi[d] - lo[d];
        double stratum_size = range / n_samples;

        /* Place one random sample in each stratum */
        for (int32_t i = 0; i < n_samples; i++) {
            double u = hala_rng_next_f64(state);
            out[i * dim + d] = lo[d] + (i + u) * stratum_size;
        }

        /* Fisher-Yates shuffle within this dimension */
        for (int32_t i = n_samples - 1; i > 0; i--) {
            int32_t j = (int32_t)(hala_rng_next_u64(state) % (uint64_t)(i + 1));
            double tmp = out[i * dim + d];
            out[i * dim + d] = out[j * dim + d];
            out[j * dim + d] = tmp;
        }
    }

    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Stratified sampling (regular grid + jitter)
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_rng_stratified_1d(hala_rng_state_t* state,
                                       int32_t n_strata,
                                       double lo, double hi,
                                       double* out)
{
    if (!state || !out) return HALA_ERR_NULL_PTR;
    if (n_strata <= 0 || hi < lo) return HALA_ERR_INVALID_ARG;
    double h = (hi - lo) / n_strata;
    for (int32_t i = 0; i < n_strata; i++) {
        double u = hala_rng_next_f64(state);
        out[i] = lo + (i + u) * h;
    }
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Importance sampling helper: weighted resampling
 * Given weights w[i], resample indices proportional to weights.
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_rng_importance_resample(hala_rng_state_t* state,
                                             const double* weights, int32_t n,
                                             int32_t* indices, int32_t n_resample)
{
    if (!state || !weights || !indices) return HALA_ERR_NULL_PTR;
    if (n <= 0 || n_resample <= 0) return HALA_ERR_INVALID_ARG;

    /* Compute cumulative weights */
    double* cum = NULL;
    int32_t m = n;
    if (n > 4096) return HALA_ERR_INVALID_ARG;
    cum = (double*)hala_alloc((size_t)m * sizeof(double));
    if (!cum) return HALA_ERR_ALLOC;
    cum[0] = weights[0];
    for (int32_t i = 1; i < m; i++) cum[i] = cum[i-1] + weights[i];
    double total = cum[m-1];
    if (total <= 0.0) {
        hala_free(cum);
        return HALA_ERR_INVALID_ARG;
    }

    /* Systematic resampling */
    double u0 = hala_rng_next_f64(state) / n_resample;
    int32_t j = 0;
    for (int32_t i = 0; i < n_resample; i++) {
        double u = u0 + (double)i / n_resample;
        double target = u * total;
        while (j < m - 1 && cum[j] < target) j++;
        indices[i] = j;
    }

    hala_free(cum);
    return HALA_OK;
}
