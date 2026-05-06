/**
 * hala_random.h - Random sampling and Monte Carlo foundations
 *
 * Topic 11: Random Sampling & Monte Carlo Basics
 * Frozen objects: Random Stream Object, Sampling Plan Table,
 *                 Variance Convergence Curve, Reproducibility Credential
 *
 * Xoshiro256** PRNG, distributions, quasi-random sequences.
 * C11, extern "C" wrapped, prefix: hala_rng_
 */
#pragma once
#ifndef HALA_RANDOM_H
#define HALA_RANDOM_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── PRNG state (Xoshiro256**) ──────────────────────────────────── */
typedef struct {
    uint64_t s[4];
} hala_rng_state_t;

/* ── Monte Carlo result ─────────────────────────────────────────── */
typedef struct {
    double   mean;
    double   variance;
    double   std_error;
    uint64_t n_samples;
    int32_t  converged;
} hala_rng_mc_result_t;

/* ── Quasi-random sequence type ─────────────────────────────────── */
typedef enum {
    HALA_RNG_QUASI_HALTON  = 0,
    HALA_RNG_QUASI_SOBOL   = 1,
    HALA_RNG_QUASI_HAMMERSLEY = 2,
} hala_rng_quasi_type_t;

typedef struct {
    hala_rng_quasi_type_t type;
    int32_t  dimension;
    uint64_t index;
} hala_rng_quasi_state_t;

/* ═══════════════════════════════════════════════════════════════════
 * API - PRNG lifecycle
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_rng_seed(hala_rng_state_t* state, uint64_t seed);
HALA_EXPORT hala_status_t hala_rng_seed_array(hala_rng_state_t* state, const uint64_t* seeds, int32_t n);
HALA_EXPORT uint64_t      hala_rng_next_u64(hala_rng_state_t* state);
HALA_EXPORT double        hala_rng_next_f64(hala_rng_state_t* state);

/* ═══════════════════════════════════════════════════════════════════
 * API - Distributions
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_rng_uniform(hala_rng_state_t* state, double a, double b);
HALA_EXPORT double hala_rng_normal(hala_rng_state_t* state, double mu, double sigma);
HALA_EXPORT double hala_rng_exponential(hala_rng_state_t* state, double lambda);
HALA_EXPORT int32_t hala_rng_poisson(hala_rng_state_t* state, double lambda);
HALA_EXPORT double hala_rng_gamma_dist(hala_rng_state_t* state, double alpha, double beta);
HALA_EXPORT double hala_rng_beta_dist(hala_rng_state_t* state, double a, double b);
HALA_EXPORT double hala_rng_cauchy(hala_rng_state_t* state, double x0, double gamma);
HALA_EXPORT double hala_rng_lognormal(hala_rng_state_t* state, double mu, double sigma);

/* ═══════════════════════════════════════════════════════════════════
 * API - Sampling utilities
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_rng_shuffle(hala_rng_state_t* state, double* arr, int32_t n);
HALA_EXPORT hala_status_t hala_rng_choice(hala_rng_state_t* state, const double* arr, int32_t n,
                                            double* out, int32_t k, int32_t replace);
HALA_EXPORT hala_status_t hala_rng_fill_uniform(hala_rng_state_t* state, double* out, int32_t n,
                                                  double a, double b);
HALA_EXPORT hala_status_t hala_rng_fill_normal(hala_rng_state_t* state, double* out, int32_t n,
                                                 double mu, double sigma);

/* ═══════════════════════════════════════════════════════════════════
 * API - Monte Carlo integration
 * ═══════════════════════════════════════════════════════════════════ */

typedef double (*hala_rng_mc_func_t)(const double* x, int32_t dim, void* ctx);

HALA_EXPORT hala_status_t hala_rng_monte_carlo(hala_rng_mc_func_t f, void* ctx,
                                                 int32_t dim, uint64_t n_samples,
                                                 const double* lo, const double* hi,
                                                 hala_rng_state_t* state,
                                                 hala_rng_mc_result_t* result);

/* ═══════════════════════════════════════════════════════════════════
 * API - Quasi-random sequences
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_rng_quasi_init(hala_rng_quasi_state_t* qs,
                                                hala_rng_quasi_type_t type, int32_t dim);
HALA_EXPORT hala_status_t hala_rng_quasi_next(hala_rng_quasi_state_t* qs, double* out);
HALA_EXPORT hala_status_t hala_rng_halton(int32_t index, int32_t dim, double* out);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RANDOM_H */
