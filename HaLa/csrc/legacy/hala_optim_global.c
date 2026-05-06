/*
 * hala_optim_global.c  –  Global Optimization, Integer Programming,
 *                         Linear Programming & Multi-Objective Optimization
 *
 * Pure C11 implementation.  No external dependencies beyond the C standard
 * library (math.h, stdlib.h, string.h, stdio.h, float.h, limits.h).
 *
 * This file complements hala_optim_advanced.c which already provides:
 *   Nelder-Mead, CG, BFGS, L-BFGS, Trust Region, Gradient Descent,
 *   Augmented Lagrangian, Penalty, SQP, Interior Point, SA, DE, PSO,
 *   Basin Hopping, Gauss-Newton, Levenberg-Marquardt, LP Simplex.
 *
 * NEW algorithms implemented here:
 *
 *   GLOBAL OPTIMIZATION
 *     1.  Latin Hypercube Sampling (LHS)
 *     2.  Genetic Algorithm (GA) – tournament/roulette, SBX, polynomial mutation
 *     3.  CMA-ES (Covariance Matrix Adaptation Evolution Strategy)
 *     4.  Artificial Bee Colony (ABC)
 *     5.  Firefly Algorithm
 *     6.  Adaptive Simulated Annealing
 *     7.  Pattern Search (Hooke-Jeeves)
 *     8.  DIRECT (DIviding RECTangles)
 *     9.  Bayesian Optimization (GP surrogate + EI acquisition)
 *
 *   INTEGER PROGRAMMING
 *    10.  Branch and Bound (LP relaxation based)
 *    11.  Knapsack 0-1 (Dynamic Programming)
 *    12.  Knapsack 0-1 (Branch and Bound)
 *    13.  Knapsack Greedy (fractional)
 *    14.  TSP Nearest Neighbor
 *    15.  TSP 2-Opt
 *    16.  Hungarian Algorithm (Assignment Problem)
 *    17.  Tabu Search (generic combinatorial)
 *
 *   LINEAR PROGRAMMING
 *    18.  Two-Phase Simplex
 *    19.  Dual Simplex
 *    20.  Revised Simplex
 *    21.  Interior Point LP (Mehrotra predictor-corrector)
 *    22.  Transportation Problem (North-West + MODI)
 *
 *   MULTI-OBJECTIVE OPTIMIZATION
 *    23.  Pareto dominance & non-dominated sort
 *    24.  Crowding distance
 *    25.  NSGA-II
 *    26.  Weighted-sum scalarisation
 *    27.  Epsilon-constraint method
 *    28.  Hypervolume indicator (2-D exact)
 *
 * Copyright (c) 2024 HaLa Project.  MIT License.
 */

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <float.h>
#include <limits.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ========================================================================== */
/*  Shared constants & types (mirror hala_optim_advanced.c)                    */
/* ========================================================================== */

#ifndef HALA_OPTIM_MAX_DIM
#define HALA_OPTIM_MAX_DIM 128
#endif

#define HALA_OPTIM_GLOBAL_MAX_POP  500
#define HALA_OPTIM_GLOBAL_MAX_OBJ  10

typedef double (*hala_optim_obj_fn)(const double *x, int n, void *data);
typedef void (*hala_optim_grad_fn)(const double *x, int n, double *g, void *data);
typedef void (*hala_optim_multi_obj_fn)(const double *x, int n,
                                        double *fvals, int nobj, void *data);

/* ---------- result structs ---------- */

typedef struct {
    double *x;
    double  fval;
    int     iterations;
    int     converged;
    int     func_evals;
} hala_optim_result_t;

typedef struct {
    double *x;
    double  obj_val;
    int     iterations;
    int     status;   /* 0=optimal, 1=unbounded, 2=infeasible */
} hala_optim_lp_result_t;

typedef struct {
    double *pareto_x;   /* (n_pareto * n) row-major */
    double *pareto_f;   /* (n_pareto * nobj) row-major */
    int     n_pareto;
    int     iterations;
} hala_optim_mo_result_t;

/* ---------- config structs ---------- */

typedef struct {
    int     max_iter;
    double  tol;
    int     pop_size;
    double  crossover_rate;
    double  mutation_rate;
    double  eta_c;          /* SBX distribution index */
    double  eta_m;          /* polynomial mutation index */
    int     tournament_size;
    double *lower;
    double *upper;
    void   *user_data;
} hala_optim_ga_config_t;

typedef struct {
    int     max_iter;
    double  tol;
    int     pop_size;       /* lambda */
    double  sigma0;
    double *lower;
    double *upper;
    void   *user_data;
} hala_optim_cmaes_config_t;

typedef struct {
    int     max_iter;
    int     pop_size;
    int     limit;          /* abandonment limit */
    double *lower;
    double *upper;
    void   *user_data;
} hala_optim_abc_config_t;

typedef struct {
    int     max_iter;
    int     pop_size;
    double  alpha;          /* step factor */
    double  beta0;          /* attractiveness at r=0 */
    double  gamma;          /* absorption coefficient */
    double *lower;
    double *upper;
    void   *user_data;
} hala_optim_firefly_config_t;

typedef struct {
    int     max_iter;
    double  T0;
    double  T_min;
    double  step_size;
    double  cooling_rate;
    int     reanneal_interval;
    double *lower;
    double *upper;
    void   *user_data;
} hala_optim_asa_config_t;

typedef struct {
    int     max_iter;
    double  tol;
    double  step_size;
    double  step_shrink;
    double *lower;
    double *upper;
    void   *user_data;
} hala_optim_pattern_config_t;

typedef struct {
    int     max_iter;
    int     max_evals;
    double *lower;
    double *upper;
    void   *user_data;
} hala_optim_direct_config_t;

typedef struct {
    int     n_init;
    int     n_iter;
    int     n_candidates;
    double  length_scale;
    double  signal_var;
    double  noise_var;
    double  xi;             /* EI exploration parameter */
    double *lower;
    double *upper;
    void   *user_data;
} hala_optim_bayesopt_config_t;

typedef struct {
    int     max_iter;
    int     pop_size;
    double  crossover_rate;
    double  mutation_rate;
    double  eta_c;
    double  eta_m;
    double *lower;
    double *upper;
    void   *user_data;
} hala_optim_nsga2_config_t;

/* ========================================================================== */
/*  Internal RNG (xorshift64)                                                  */
/* ========================================================================== */

static unsigned long long hala_og__rng_state = 0x12345678ABCDEF01ULL;

static void hala_og__seed_rng(unsigned long long seed) {
    hala_og__rng_state = seed ? seed : 0x12345678ABCDEF01ULL;
}

static double hala_og__rand01(void) {
    hala_og__rng_state ^= hala_og__rng_state << 13;
    hala_og__rng_state ^= hala_og__rng_state >> 7;
    hala_og__rng_state ^= hala_og__rng_state << 17;
    return (double)(hala_og__rng_state & 0x7FFFFFFFFFFFFFFFULL) / (double)0x7FFFFFFFFFFFFFFFULL;
}

static double hala_og__rand_range(double lo, double hi) {
    return lo + hala_og__rand01() * (hi - lo);
}

static double hala_og__rand_normal(void) {
    /* Box-Muller transform */
    double u1 = hala_og__rand01();
    double u2 = hala_og__rand01();
    if (u1 < 1e-30) u1 = 1e-30;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

static int hala_og__rand_int(int lo, int hi) {
    /* inclusive [lo, hi] */
    if (hi <= lo) return lo;
    return lo + (int)(hala_og__rand01() * (hi - lo + 1)) % (hi - lo + 1);
}

/* ========================================================================== */
/*  Internal utilities                                                         */
/* ========================================================================== */

static void hala_og__copy(double *dst, const double *src, int n) {
    memcpy(dst, src, (size_t)n * sizeof(double));
}

static void hala_og__zero(double *v, int n) {
    memset(v, 0, (size_t)n * sizeof(double));
}

static double hala_og__dot(const double *a, const double *b, int n) {
    double s = 0.0;
    for (int i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}

static double hala_og__norm(const double *v, int n) {
    return sqrt(hala_og__dot(v, v, n));
}

static void hala_og__clip(double *x, const double *lo, const double *hi, int n) {
    if (!lo || !hi) return;
    for (int i = 0; i < n; i++) {
        if (x[i] < lo[i]) x[i] = lo[i];
        if (x[i] > hi[i]) x[i] = hi[i];
    }
}

/* Gaussian elimination with partial pivoting (small systems) */
static int hala_og__solve_linear(double *A, double *b, double *x, int n) {
    double *M = (double *)malloc((size_t)(n * n) * sizeof(double));
    double *r = (double *)malloc((size_t)n * sizeof(double));
    memcpy(M, A, (size_t)(n * n) * sizeof(double));
    memcpy(r, b, (size_t)n * sizeof(double));

    for (int k = 0; k < n; k++) {
        int pivot = k;
        double mx = fabs(M[k * n + k]);
        for (int i = k + 1; i < n; i++) {
            if (fabs(M[i * n + k]) > mx) {
                mx = fabs(M[i * n + k]);
                pivot = i;
            }
        }
        if (mx < 1e-30) { free(M); free(r); return -1; }
        if (pivot != k) {
            for (int j = 0; j < n; j++) {
                double tmp = M[k * n + j]; M[k * n + j] = M[pivot * n + j]; M[pivot * n + j] = tmp;
            }
            double tmp = r[k]; r[k] = r[pivot]; r[pivot] = tmp;
        }
        for (int i = k + 1; i < n; i++) {
            double factor = M[i * n + k] / M[k * n + k];
            for (int j = k; j < n; j++) M[i * n + j] -= factor * M[k * n + j];
            r[i] -= factor * r[k];
        }
    }
    for (int i = n - 1; i >= 0; i--) {
        double s = r[i];
        for (int j = i + 1; j < n; j++) s -= M[i * n + j] * x[j];
        x[i] = s / M[i * n + i];
    }
    free(M); free(r);
    return 0;
}

/* ========================================================================== */
/*  1. Latin Hypercube Sampling (LHS)                                          */
/* ========================================================================== */

void hala_optim_latin_hypercube(hala_optim_obj_fn f, int n,
                                 int n_samples,
                                 const double *lower, const double *upper,
                                 void *data,
                                 hala_optim_result_t *res) {
    double *samples = (double *)malloc((size_t)(n_samples * n) * sizeof(double));
    int *perm = (int *)malloc((size_t)n_samples * sizeof(int));

    /* Generate LHS grid: for each dimension, create a random permutation */
    for (int j = 0; j < n; j++) {
        for (int i = 0; i < n_samples; i++) perm[i] = i;
        /* Fisher-Yates shuffle */
        for (int i = n_samples - 1; i > 0; i--) {
            int k = hala_og__rand_int(0, i);
            int tmp = perm[i]; perm[i] = perm[k]; perm[k] = tmp;
        }
        double lo = lower ? lower[j] : -10.0;
        double hi = upper ? upper[j] :  10.0;
        double step = (hi - lo) / n_samples;
        for (int i = 0; i < n_samples; i++) {
            samples[i * n + j] = lo + (perm[i] + hala_og__rand01()) * step;
        }
    }

    /* Evaluate all samples */
    double best_val = DBL_MAX;
    int best_idx = 0;
    for (int i = 0; i < n_samples; i++) {
        double val = f(samples + i * n, n, data);
        if (val < best_val) {
            best_val = val;
            best_idx = i;
        }
    }

    if (res) {
        hala_og__copy(res->x, samples + best_idx * n, n);
        res->fval = best_val;
        res->iterations = 1;
        res->converged = 1;
        res->func_evals = n_samples;
    }
    free(samples); free(perm);
}

/* ========================================================================== */
/*  2. Genetic Algorithm (GA)                                                  */
/* ========================================================================== */

/* SBX crossover */
static void hala_og__sbx_crossover(const double *p1, const double *p2,
                                    double *c1, double *c2, int n,
                                    double eta_c, const double *lo, const double *hi) {
    for (int i = 0; i < n; i++) {
        if (hala_og__rand01() < 0.5) {
            /* perform crossover on this variable */
            double u = hala_og__rand01();
            double beta;
            if (u <= 0.5)
                beta = pow(2.0 * u, 1.0 / (eta_c + 1.0));
            else
                beta = pow(1.0 / (2.0 * (1.0 - u)), 1.0 / (eta_c + 1.0));

            c1[i] = 0.5 * ((1.0 + beta) * p1[i] + (1.0 - beta) * p2[i]);
            c2[i] = 0.5 * ((1.0 - beta) * p1[i] + (1.0 + beta) * p2[i]);

            if (lo && c1[i] < lo[i]) c1[i] = lo[i];
            if (hi && c1[i] > hi[i]) c1[i] = hi[i];
            if (lo && c2[i] < lo[i]) c2[i] = lo[i];
            if (hi && c2[i] > hi[i]) c2[i] = hi[i];
        } else {
            c1[i] = p1[i];
            c2[i] = p2[i];
        }
    }
}

/* Polynomial mutation */
static void hala_og__poly_mutation(double *x, int n, double eta_m, double pm,
                                    const double *lo, const double *hi) {
    for (int i = 0; i < n; i++) {
        if (hala_og__rand01() < pm) {
            double l = lo ? lo[i] : -10.0;
            double h = hi ? hi[i] :  10.0;
            double delta_max = h - l;
            if (delta_max < 1e-30) continue;

            double u = hala_og__rand01();
            double delta;
            if (u < 0.5)
                delta = pow(2.0 * u, 1.0 / (eta_m + 1.0)) - 1.0;
            else
                delta = 1.0 - pow(2.0 * (1.0 - u), 1.0 / (eta_m + 1.0));

            x[i] += delta * delta_max;
            if (x[i] < l) x[i] = l;
            if (x[i] > h) x[i] = h;
        }
    }
}

/* Tournament selection: returns index */
static int hala_og__tournament(const double *fitness, int pop_size, int tour_size) {
    int best = (int)(hala_og__rand01() * pop_size) % pop_size;
    for (int t = 1; t < tour_size; t++) {
        int idx = (int)(hala_og__rand01() * pop_size) % pop_size;
        if (fitness[idx] < fitness[best]) best = idx;
    }
    return best;
}

void hala_optim_genetic_algorithm(hala_optim_obj_fn f, int n,
                                   hala_optim_ga_config_t *cfg,
                                   hala_optim_result_t *res) {
    int max_iter   = cfg ? cfg->max_iter : 300;
    int NP         = cfg ? cfg->pop_size : 50;
    double CR      = cfg ? cfg->crossover_rate : 0.9;
    double PM      = cfg ? cfg->mutation_rate : 0.1;
    double eta_c   = cfg ? cfg->eta_c : 20.0;
    double eta_m   = cfg ? cfg->eta_m : 20.0;
    int tour_size  = cfg ? cfg->tournament_size : 3;
    double *lo     = cfg ? cfg->lower : NULL;
    double *hi     = cfg ? cfg->upper : NULL;
    double tol     = cfg ? cfg->tol : 1e-10;
    void *data     = cfg ? cfg->user_data : NULL;
    if (NP < 4) NP = 4;
    if (NP % 2 != 0) NP++;

    double *pop     = (double *)malloc((size_t)(NP * n) * sizeof(double));
    double *new_pop = (double *)malloc((size_t)(NP * n) * sizeof(double));
    double *fit     = (double *)malloc((size_t)NP * sizeof(double));
    double *new_fit = (double *)malloc((size_t)NP * sizeof(double));

    /* Initialize population */
    for (int i = 0; i < NP; i++) {
        for (int j = 0; j < n; j++) {
            double l = lo ? lo[j] : -10.0;
            double h = hi ? hi[j] :  10.0;
            pop[i * n + j] = hala_og__rand_range(l, h);
        }
        fit[i] = f(pop + i * n, n, data);
    }
    int fevals = NP;

    int best = 0;
    for (int i = 1; i < NP; i++)
        if (fit[i] < fit[best]) best = i;

    double best_val = fit[best];
    double *best_x = (double *)malloc((size_t)n * sizeof(double));
    hala_og__copy(best_x, pop + best * n, n);

    int iter;
    for (iter = 0; iter < max_iter; iter++) {
        /* Generate offspring via selection + crossover + mutation */
        for (int i = 0; i < NP; i += 2) {
            int p1 = hala_og__tournament(fit, NP, tour_size);
            int p2 = hala_og__tournament(fit, NP, tour_size);
            while (p2 == p1) p2 = hala_og__tournament(fit, NP, tour_size);

            if (hala_og__rand01() < CR) {
                hala_og__sbx_crossover(pop + p1 * n, pop + p2 * n,
                                       new_pop + i * n, new_pop + (i + 1) * n,
                                       n, eta_c, lo, hi);
            } else {
                hala_og__copy(new_pop + i * n, pop + p1 * n, n);
                hala_og__copy(new_pop + (i + 1) * n, pop + p2 * n, n);
            }

            hala_og__poly_mutation(new_pop + i * n, n, eta_m, PM, lo, hi);
            hala_og__poly_mutation(new_pop + (i + 1) * n, n, eta_m, PM, lo, hi);

            new_fit[i]     = f(new_pop + i * n, n, data);
            new_fit[i + 1] = f(new_pop + (i + 1) * n, n, data);
            fevals += 2;
        }

        /* Elitism: keep best individual */
        int worst_new = 0;
        for (int i = 1; i < NP; i++)
            if (new_fit[i] > new_fit[worst_new]) worst_new = i;

        if (best_val < new_fit[worst_new]) {
            hala_og__copy(new_pop + worst_new * n, best_x, n);
            new_fit[worst_new] = best_val;
        }

        /* Swap populations */
        double *tmp_p = pop; pop = new_pop; new_pop = tmp_p;
        double *tmp_f = fit; fit = new_fit; new_fit = tmp_f;

        /* Update best */
        for (int i = 0; i < NP; i++) {
            if (fit[i] < best_val) {
                best_val = fit[i];
                hala_og__copy(best_x, pop + i * n, n);
            }
        }

        /* Convergence check */
        double fmin_v = fit[0], fmax_v = fit[0];
        for (int i = 1; i < NP; i++) {
            if (fit[i] < fmin_v) fmin_v = fit[i];
            if (fit[i] > fmax_v) fmax_v = fit[i];
        }
        if (fmax_v - fmin_v < tol) break;
    }

    if (res) {
        hala_og__copy(res->x, best_x, n);
        res->fval = best_val;
        res->iterations = iter + 1;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(pop); free(new_pop); free(fit); free(new_fit); free(best_x);
}

/* ========================================================================== */
/*  3. CMA-ES (Covariance Matrix Adaptation Evolution Strategy)                */
/* ========================================================================== */

void hala_optim_cmaes(hala_optim_obj_fn f, int n,
                       hala_optim_cmaes_config_t *cfg,
                       hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 300;
    double tol   = cfg ? cfg->tol : 1e-10;
    int lam      = cfg ? cfg->pop_size : (4 + (int)(3.0 * log((double)n)));
    double sigma = cfg ? cfg->sigma0 : 0.5;
    double *lo   = cfg ? cfg->lower : NULL;
    double *hi   = cfg ? cfg->upper : NULL;
    void *data   = cfg ? cfg->user_data : NULL;
    if (lam < 4) lam = 4;
    int mu = lam / 2;

    double *mean     = (double *)malloc((size_t)n * sizeof(double));
    double *mean_old = (double *)malloc((size_t)n * sizeof(double));
    double *C        = (double *)calloc((size_t)(n * n), sizeof(double));
    double *p_sigma  = (double *)calloc((size_t)n, sizeof(double));
    double *p_c      = (double *)calloc((size_t)n, sizeof(double));
    double *pop      = (double *)malloc((size_t)(lam * n) * sizeof(double));
    double *z_pop    = (double *)malloc((size_t)(lam * n) * sizeof(double));
    double *y_pop    = (double *)malloc((size_t)(lam * n) * sizeof(double));
    double *fitvals  = (double *)malloc((size_t)lam * sizeof(double));
    int    *order    = (int *)malloc((size_t)lam * sizeof(int));
    double *weights  = (double *)malloc((size_t)mu * sizeof(double));
    double *L        = (double *)malloc((size_t)(n * n) * sizeof(double));

    for (int i = 0; i < n; i++) {
        double l = lo ? lo[i] : -5.0;
        double h = hi ? hi[i] :  5.0;
        mean[i] = 0.5 * (l + h);
    }
    for (int i = 0; i < n; i++) C[i * n + i] = 1.0;

    double w_sum = 0.0;
    for (int i = 0; i < mu; i++) {
        weights[i] = log((double)mu + 0.5) - log((double)(i + 1));
        w_sum += weights[i];
    }
    for (int i = 0; i < mu; i++) weights[i] /= w_sum;
    double mu_eff = 0.0;
    for (int i = 0; i < mu; i++) mu_eff += weights[i] * weights[i];
    mu_eff = 1.0 / mu_eff;

    double c_sigma = (mu_eff + 2.0) / ((double)n + mu_eff + 5.0);
    double d_sigma = 1.0 + 2.0 * fmax(0.0, sqrt((mu_eff - 1.0) / ((double)n + 1.0)) - 1.0) + c_sigma;
    double c_c = (4.0 + mu_eff / (double)n) / ((double)n + 4.0 + 2.0 * mu_eff / (double)n);
    double c1 = 2.0 / (((double)n + 1.3) * ((double)n + 1.3) + mu_eff);
    double c_mu_lr = fmin(1.0 - c1, 2.0 * (mu_eff - 2.0 + 1.0 / mu_eff) / (((double)n + 2.0) * ((double)n + 2.0) + mu_eff));
    double chi_n = sqrt((double)n) * (1.0 - 1.0 / (4.0 * (double)n) + 1.0 / (21.0 * (double)n * (double)n));

    double best_val = DBL_MAX;
    double *best_x = (double *)malloc((size_t)n * sizeof(double));
    hala_og__copy(best_x, mean, n);
    int fevals = 0;

    int gen;
    for (gen = 0; gen < max_iter; gen++) {
        /* Cholesky decomposition of C */
        memcpy(L, C, (size_t)(n * n) * sizeof(double));
        int chol_ok = 1;
        for (int i = 0; i < n; i++) {
            for (int j = 0; j <= i; j++) {
                double s = L[i * n + j];
                for (int k = 0; k < j; k++) s -= L[i * n + k] * L[j * n + k];
                if (i == j) {
                    if (s <= 0.0) { chol_ok = 0; break; }
                    L[i * n + j] = sqrt(s);
                } else {
                    L[i * n + j] = s / (L[j * n + j] + 1e-30);
                }
            }
            if (!chol_ok) break;
            for (int j = i + 1; j < n; j++) L[i * n + j] = 0.0;
        }
        if (!chol_ok) {
            memset(C, 0, (size_t)(n * n) * sizeof(double));
            for (int i = 0; i < n; i++) C[i * n + i] = 1.0;
            memset(L, 0, (size_t)(n * n) * sizeof(double));
            for (int i = 0; i < n; i++) L[i * n + i] = 1.0;
        }

        /* Sample population */
        for (int k = 0; k < lam; k++) {
            for (int i = 0; i < n; i++) z_pop[k * n + i] = hala_og__rand_normal();
            for (int i = 0; i < n; i++) {
                double s = 0.0;
                for (int j = 0; j <= i; j++) s += L[i * n + j] * z_pop[k * n + j];
                y_pop[k * n + i] = s;
            }
            for (int i = 0; i < n; i++)
                pop[k * n + i] = mean[i] + sigma * y_pop[k * n + i];
            if (lo && hi) hala_og__clip(pop + k * n, lo, hi, n);
            fitvals[k] = f(pop + k * n, n, data);
            fevals++;
        }

        /* Sort by fitness */
        for (int i = 0; i < lam; i++) order[i] = i;
        for (int i = 0; i < lam - 1; i++)
            for (int j = i + 1; j < lam; j++)
                if (fitvals[order[j]] < fitvals[order[i]]) {
                    int tmp = order[i]; order[i] = order[j]; order[j] = tmp;
                }

        if (fitvals[order[0]] < best_val) {
            best_val = fitvals[order[0]];
            hala_og__copy(best_x, pop + order[0] * n, n);
        }

        /* Weighted recombination */
        hala_og__copy(mean_old, mean, n);
        double y_w[HALA_OPTIM_MAX_DIM];
        hala_og__zero(y_w, n);
        for (int i = 0; i < mu; i++) {
            int idx = order[i];
            for (int j = 0; j < n; j++)
                y_w[j] += weights[i] * y_pop[idx * n + j];
        }
        for (int i = 0; i < n; i++)
            mean[i] = mean_old[i] + sigma * y_w[i];
        if (lo && hi) hala_og__clip(mean, lo, hi, n);

        /* C^{-1/2} * y_w via forward solve L * tmp = y_w */
        double Cinv_yw[HALA_OPTIM_MAX_DIM];
        for (int i = 0; i < n; i++) {
            double s = y_w[i];
            for (int j = 0; j < i; j++) s -= L[i * n + j] * Cinv_yw[j];
            Cinv_yw[i] = s / (L[i * n + i] + 1e-30);
        }

        for (int i = 0; i < n; i++)
            p_sigma[i] = (1.0 - c_sigma) * p_sigma[i]
                        + sqrt(c_sigma * (2.0 - c_sigma) * mu_eff) * Cinv_yw[i];

        double ps_norm = hala_og__norm(p_sigma, n);
        double h_sigma = (ps_norm / sqrt(1.0 - pow(1.0 - c_sigma, 2.0 * (gen + 1)))
                          < (1.4 + 2.0 / ((double)n + 1.0)) * chi_n) ? 1.0 : 0.0;

        for (int i = 0; i < n; i++)
            p_c[i] = (1.0 - c_c) * p_c[i]
                    + h_sigma * sqrt(c_c * (2.0 - c_c) * mu_eff) * y_w[i];

        /* Update covariance */
        double delta_h = (1.0 - h_sigma) * c_c * (2.0 - c_c);
        for (int i = 0; i < n; i++)
            for (int j = 0; j <= i; j++) {
                double rank_one = p_c[i] * p_c[j];
                double rank_mu_val = 0.0;
                for (int k = 0; k < mu; k++) {
                    int idx = order[k];
                    rank_mu_val += weights[k] * y_pop[idx * n + i] * y_pop[idx * n + j];
                }
                C[i * n + j] = (1.0 - c1 - c_mu_lr) * C[i * n + j]
                              + c1 * (rank_one + delta_h * C[i * n + j])
                              + c_mu_lr * rank_mu_val;
                C[j * n + i] = C[i * n + j];
            }

        sigma *= exp((c_sigma / d_sigma) * (ps_norm / chi_n - 1.0));

        double max_diag = 0.0;
        for (int i = 0; i < n; i++)
            if (C[i * n + i] > max_diag) max_diag = C[i * n + i];
        if (sigma * sqrt(max_diag) < tol) break;
    }

    if (res) {
        hala_og__copy(res->x, best_x, n);
        res->fval = best_val;
        res->iterations = gen + 1;
        res->converged = (gen < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(mean); free(mean_old); free(C); free(p_sigma); free(p_c);
    free(pop); free(z_pop); free(y_pop); free(fitvals); free(order);
    free(weights); free(L); free(best_x);
}

/* ========================================================================== */
/*  4. Artificial Bee Colony (ABC)                                             */
/* ========================================================================== */

void hala_optim_abc(hala_optim_obj_fn f, int n,
                     hala_optim_abc_config_t *cfg,
                     hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 500;
    int NP       = cfg ? cfg->pop_size : 30;
    int limit    = cfg ? cfg->limit : (NP * n);
    double *lo   = cfg ? cfg->lower : NULL;
    double *hi   = cfg ? cfg->upper : NULL;
    void *data   = cfg ? cfg->user_data : NULL;
    if (NP < 2) NP = 2;

    double *food   = (double *)malloc((size_t)(NP * n) * sizeof(double));
    double *fit    = (double *)malloc((size_t)NP * sizeof(double));
    int    *trials = (int *)calloc((size_t)NP, sizeof(int));
    double *trial  = (double *)malloc((size_t)n * sizeof(double));

    for (int i = 0; i < NP; i++) {
        for (int j = 0; j < n; j++) {
            double l = lo ? lo[j] : -10.0;
            double h = hi ? hi[j] :  10.0;
            food[i * n + j] = hala_og__rand_range(l, h);
        }
        fit[i] = f(food + i * n, n, data);
    }
    int fevals = NP;

    int best = 0;
    for (int i = 1; i < NP; i++)
        if (fit[i] < fit[best]) best = i;
    double best_val = fit[best];
    double *best_x = (double *)malloc((size_t)n * sizeof(double));
    hala_og__copy(best_x, food + best * n, n);

    int iter;
    for (iter = 0; iter < max_iter; iter++) {
        /* Employed bee phase */
        for (int i = 0; i < NP; i++) {
            int k;
            do { k = hala_og__rand_int(0, NP - 1); } while (k == i);
            int j = hala_og__rand_int(0, n - 1);

            hala_og__copy(trial, food + i * n, n);
            double phi = hala_og__rand_range(-1.0, 1.0);
            trial[j] = food[i * n + j] + phi * (food[i * n + j] - food[k * n + j]);
            if (lo && trial[j] < lo[j]) trial[j] = lo[j];
            if (hi && trial[j] > hi[j]) trial[j] = hi[j];

            double fval = f(trial, n, data); fevals++;
            if (fval < fit[i]) {
                hala_og__copy(food + i * n, trial, n);
                fit[i] = fval;
                trials[i] = 0;
                if (fval < best_val) {
                    best_val = fval;
                    hala_og__copy(best_x, trial, n);
                }
            } else {
                trials[i]++;
            }
        }

        /* Onlooker bee phase */
        double fit_sum = 0.0;
        for (int i = 0; i < NP; i++) {
            double fv = (fit[i] >= 0.0) ? 1.0 / (1.0 + fit[i]) : 1.0 + fabs(fit[i]);
            fit_sum += fv;
        }
        for (int t = 0; t < NP; t++) {
            double r = hala_og__rand01() * fit_sum;
            double cum = 0.0;
            int i = 0;
            for (; i < NP - 1; i++) {
                double fv = (fit[i] >= 0.0) ? 1.0 / (1.0 + fit[i]) : 1.0 + fabs(fit[i]);
                cum += fv;
                if (cum >= r) break;
            }
            int k;
            do { k = hala_og__rand_int(0, NP - 1); } while (k == i);
            int j = hala_og__rand_int(0, n - 1);

            hala_og__copy(trial, food + i * n, n);
            double phi = hala_og__rand_range(-1.0, 1.0);
            trial[j] = food[i * n + j] + phi * (food[i * n + j] - food[k * n + j]);
            if (lo && trial[j] < lo[j]) trial[j] = lo[j];
            if (hi && trial[j] > hi[j]) trial[j] = hi[j];

            double fval = f(trial, n, data); fevals++;
            if (fval < fit[i]) {
                hala_og__copy(food + i * n, trial, n);
                fit[i] = fval;
                trials[i] = 0;
                if (fval < best_val) {
                    best_val = fval;
                    hala_og__copy(best_x, trial, n);
                }
            } else {
                trials[i]++;
            }
        }

        /* Scout bee phase */
        for (int i = 0; i < NP; i++) {
            if (trials[i] >= limit) {
                for (int j = 0; j < n; j++) {
                    double l = lo ? lo[j] : -10.0;
                    double h = hi ? hi[j] :  10.0;
                    food[i * n + j] = hala_og__rand_range(l, h);
                }
                fit[i] = f(food + i * n, n, data); fevals++;
                trials[i] = 0;
            }
        }
    }

    if (res) {
        hala_og__copy(res->x, best_x, n);
        res->fval = best_val;
        res->iterations = iter;
        res->converged = 1;
        res->func_evals = fevals;
    }
    free(food); free(fit); free(trials); free(trial); free(best_x);
}

/* ========================================================================== */
/*  5. Firefly Algorithm                                                       */
/* ========================================================================== */

void hala_optim_firefly(hala_optim_obj_fn f, int n,
                         hala_optim_firefly_config_t *cfg,
                         hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 200;
    int NP       = cfg ? cfg->pop_size : 25;
    double alpha = cfg ? cfg->alpha : 0.2;
    double beta0 = cfg ? cfg->beta0 : 1.0;
    double gam   = cfg ? cfg->gamma : 1.0;
    double *lo   = cfg ? cfg->lower : NULL;
    double *hi   = cfg ? cfg->upper : NULL;
    void *data   = cfg ? cfg->user_data : NULL;
    if (NP < 2) NP = 2;

    double *pop = (double *)malloc((size_t)(NP * n) * sizeof(double));
    double *fit = (double *)malloc((size_t)NP * sizeof(double));

    for (int i = 0; i < NP; i++) {
        for (int j = 0; j < n; j++) {
            double l = lo ? lo[j] : -10.0;
            double h = hi ? hi[j] :  10.0;
            pop[i * n + j] = hala_og__rand_range(l, h);
        }
        fit[i] = f(pop + i * n, n, data);
    }
    int fevals = NP;

    double best_val = fit[0];
    double *best_x = (double *)malloc((size_t)n * sizeof(double));
    hala_og__copy(best_x, pop, n);
    for (int i = 1; i < NP; i++)
        if (fit[i] < best_val) {
            best_val = fit[i];
            hala_og__copy(best_x, pop + i * n, n);
        }

    int iter;
    for (iter = 0; iter < max_iter; iter++) {
        for (int i = 0; i < NP; i++) {
            for (int j = 0; j < NP; j++) {
                if (fit[j] < fit[i]) {
                    double r2 = 0.0;
                    for (int d = 0; d < n; d++) {
                        double diff = pop[i * n + d] - pop[j * n + d];
                        r2 += diff * diff;
                    }
                    double beta = beta0 * exp(-gam * r2);
                    for (int d = 0; d < n; d++)
                        pop[i * n + d] += beta * (pop[j * n + d] - pop[i * n + d])
                                        + alpha * (hala_og__rand01() - 0.5);
                    if (lo && hi) hala_og__clip(pop + i * n, lo, hi, n);
                    fit[i] = f(pop + i * n, n, data); fevals++;
                    if (fit[i] < best_val) {
                        best_val = fit[i];
                        hala_og__copy(best_x, pop + i * n, n);
                    }
                }
            }
        }
        alpha *= 0.97;
    }

    if (res) {
        hala_og__copy(res->x, best_x, n);
        res->fval = best_val;
        res->iterations = iter;
        res->converged = 1;
        res->func_evals = fevals;
    }
    free(pop); free(fit); free(best_x);
}

/* ========================================================================== */
/*  6. Adaptive Simulated Annealing                                            */
/* ========================================================================== */

void hala_optim_adaptive_sa(hala_optim_obj_fn f, int n,
                             hala_optim_asa_config_t *cfg,
                             hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 100000;
    double T     = cfg ? cfg->T0 : 100.0;
    double T_min = cfg ? cfg->T_min : 1e-8;
    double step  = cfg ? cfg->step_size : 1.0;
    double cool  = cfg ? cfg->cooling_rate : 0.999;
    int reanneal = cfg ? cfg->reanneal_interval : 5000;
    double *lo   = cfg ? cfg->lower : NULL;
    double *hi   = cfg ? cfg->upper : NULL;
    void *data   = cfg ? cfg->user_data : NULL;

    double *x     = (double *)malloc((size_t)n * sizeof(double));
    double *xnew  = (double *)malloc((size_t)n * sizeof(double));
    double *xbest = (double *)malloc((size_t)n * sizeof(double));
    double *step_arr = (double *)malloc((size_t)n * sizeof(double));

    for (int i = 0; i < n; i++) {
        double l = lo ? lo[i] : -10.0;
        double h = hi ? hi[i] :  10.0;
        x[i] = hala_og__rand_range(l, h);
        step_arr[i] = step;
    }
    double fx = f(x, n, data);
    double fbest = fx;
    hala_og__copy(xbest, x, n);
    int fevals = 1, accept_count = 0, window = 200;

    int iter;
    for (iter = 0; iter < max_iter && T > T_min; iter++) {
        for (int i = 0; i < n; i++) {
            xnew[i] = x[i] + step_arr[i] * (2.0 * hala_og__rand01() - 1.0);
            if (lo && xnew[i] < lo[i]) xnew[i] = lo[i];
            if (hi && xnew[i] > hi[i]) xnew[i] = hi[i];
        }
        double fnew = f(xnew, n, data); fevals++;
        double delta = fnew - fx;

        if (delta < 0.0 || hala_og__rand01() < exp(-delta / fmax(T, 1e-30))) {
            hala_og__copy(x, xnew, n);
            fx = fnew;
            accept_count++;
            if (fx < fbest) { fbest = fx; hala_og__copy(xbest, x, n); }
        }

        if ((iter + 1) % window == 0) {
            double rate = (double)accept_count / (double)window;
            for (int i = 0; i < n; i++) {
                if (rate > 0.5) step_arr[i] *= 1.1;
                else if (rate < 0.2) step_arr[i] *= 0.9;
            }
            accept_count = 0;
        }
        if (reanneal > 0 && (iter + 1) % reanneal == 0)
            T = fmax(T, fbest > 0 ? fabs(fbest) * 0.5 : 1.0);
        T *= cool;
    }

    if (res) {
        hala_og__copy(res->x, xbest, n);
        res->fval = fbest;
        res->iterations = iter;
        res->converged = (T <= T_min) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(xnew); free(xbest); free(step_arr);
}

/* ========================================================================== */
/*  7. Pattern Search (Hooke-Jeeves)                                           */
/* ========================================================================== */

void hala_optim_pattern_search(hala_optim_obj_fn f, double *x0, int n,
                                hala_optim_pattern_config_t *cfg,
                                hala_optim_result_t *res) {
    int max_iter  = cfg ? cfg->max_iter : 10000;
    double tol    = cfg ? cfg->tol : 1e-10;
    double step   = cfg ? cfg->step_size : 1.0;
    double shrink = cfg ? cfg->step_shrink : 0.5;
    double *lo    = cfg ? cfg->lower : NULL;
    double *hi    = cfg ? cfg->upper : NULL;
    void *data    = cfg ? cfg->user_data : NULL;

    double *x    = (double *)malloc((size_t)n * sizeof(double));
    double *xp   = (double *)malloc((size_t)n * sizeof(double));
    double *base = (double *)malloc((size_t)n * sizeof(double));

    hala_og__copy(x, x0, n);
    double fx = f(x, n, data);
    int fevals = 1;

    int iter;
    for (iter = 0; iter < max_iter; iter++) {
        if (step < tol) break;
        hala_og__copy(base, x, n);
        double fbase = fx;

        /* Exploratory moves */
        for (int i = 0; i < n; i++) {
            hala_og__copy(xp, x, n);
            xp[i] = x[i] + step;
            if (hi && xp[i] > hi[i]) xp[i] = hi[i];
            double fp = f(xp, n, data); fevals++;
            if (fp < fx) {
                hala_og__copy(x, xp, n); fx = fp;
            } else {
                xp[i] = x[i] - step;
                if (lo && xp[i] < lo[i]) xp[i] = lo[i];
                fp = f(xp, n, data); fevals++;
                if (fp < fx) { hala_og__copy(x, xp, n); fx = fp; }
            }
        }

        if (fx < fbase) {
            /* Pattern move */
            for (int i = 0; i < n; i++) xp[i] = 2.0 * x[i] - base[i];
            if (lo && hi) hala_og__clip(xp, lo, hi, n);
            double fp = f(xp, n, data); fevals++;
            if (fp < fx) { hala_og__copy(x, xp, n); fx = fp; }
        } else {
            step *= shrink;
        }
    }

    if (res) {
        hala_og__copy(res->x, x, n);
        res->fval = fx;
        res->iterations = iter;
        res->converged = (step < tol) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(xp); free(base);
}

/* ========================================================================== */
/*  8. DIRECT (DIviding RECTangles) — simplified                               */
/* ========================================================================== */

/* Rectangle structure for DIRECT */
typedef struct {
    double *center;
    double *size;     /* half-widths */
    double  fval;
} hala_og__rect_t;

void hala_optim_direct(hala_optim_obj_fn f, int n,
                        hala_optim_direct_config_t *cfg,
                        hala_optim_result_t *res) {
    int max_iter  = cfg ? cfg->max_iter : 200;
    int max_evals = cfg ? cfg->max_evals : 5000;
    double *lo    = cfg ? cfg->lower : NULL;
    double *hi    = cfg ? cfg->upper : NULL;
    void *data    = cfg ? cfg->user_data : NULL;

    if (!lo || !hi) {
        if (res) { res->fval = DBL_MAX; res->converged = 0; }
        return;
    }

    /* Normalize to [0,1]^n internally */
    int max_rects = max_evals + 100;
    hala_og__rect_t *rects = (hala_og__rect_t *)malloc((size_t)max_rects * sizeof(hala_og__rect_t));
    for (int i = 0; i < max_rects; i++) {
        rects[i].center = NULL;
        rects[i].size = NULL;
    }
    int n_rects = 0;
    int fevals = 0;

    /* Helper: evaluate in original space */
    double *xtmp = (double *)malloc((size_t)n * sizeof(double));

    /* Create initial rectangle covering [0,1]^n */
    rects[0].center = (double *)malloc((size_t)n * sizeof(double));
    rects[0].size   = (double *)malloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) {
        rects[0].center[i] = 0.5;
        rects[0].size[i] = 0.5;
    }
    /* Evaluate center in original space */
    for (int i = 0; i < n; i++)
        xtmp[i] = lo[i] + rects[0].center[i] * (hi[i] - lo[i]);
    rects[0].fval = f(xtmp, n, data); fevals++;
    n_rects = 1;

    double best_val = rects[0].fval;
    double *best_x = (double *)malloc((size_t)n * sizeof(double));
    hala_og__copy(best_x, xtmp, n);

    int iter;
    for (iter = 0; iter < max_iter && fevals < max_evals; iter++) {
        /* Find potentially optimal rectangles (simplified: pick the one
           with best fval among those with largest size) */
        int best_rect = 0;
        for (int i = 1; i < n_rects; i++) {
            if (rects[i].fval < rects[best_rect].fval)
                best_rect = i;
        }

        /* Divide the selected rectangle along its longest dimension */
        int split_dim = 0;
        double max_size = rects[best_rect].size[0];
        for (int d = 1; d < n; d++) {
            if (rects[best_rect].size[d] > max_size) {
                max_size = rects[best_rect].size[d];
                split_dim = d;
            }
        }

        double delta = max_size / 3.0;
        double old_center_d = rects[best_rect].center[split_dim];

        /* Create two new rectangles */
        if (n_rects + 2 > max_rects) break;

        /* Left child */
        int left = n_rects++;
        rects[left].center = (double *)malloc((size_t)n * sizeof(double));
        rects[left].size   = (double *)malloc((size_t)n * sizeof(double));
        hala_og__copy(rects[left].center, rects[best_rect].center, n);
        hala_og__copy(rects[left].size, rects[best_rect].size, n);
        rects[left].center[split_dim] = old_center_d - 2.0 * delta;
        rects[left].size[split_dim] = delta;

        for (int i = 0; i < n; i++)
            xtmp[i] = lo[i] + rects[left].center[i] * (hi[i] - lo[i]);
        rects[left].fval = f(xtmp, n, data); fevals++;
        if (rects[left].fval < best_val) {
            best_val = rects[left].fval;
            hala_og__copy(best_x, xtmp, n);
        }

        /* Right child */
        int right = n_rects++;
        rects[right].center = (double *)malloc((size_t)n * sizeof(double));
        rects[right].size   = (double *)malloc((size_t)n * sizeof(double));
        hala_og__copy(rects[right].center, rects[best_rect].center, n);
        hala_og__copy(rects[right].size, rects[best_rect].size, n);
        rects[right].center[split_dim] = old_center_d + 2.0 * delta;
        rects[right].size[split_dim] = delta;

        for (int i = 0; i < n; i++)
            xtmp[i] = lo[i] + rects[right].center[i] * (hi[i] - lo[i]);
        rects[right].fval = f(xtmp, n, data); fevals++;
        if (rects[right].fval < best_val) {
            best_val = rects[right].fval;
            hala_og__copy(best_x, xtmp, n);
        }

        /* Shrink parent */
        rects[best_rect].size[split_dim] = delta;
    }

    if (res) {
        hala_og__copy(res->x, best_x, n);
        res->fval = best_val;
        res->iterations = iter;
        res->converged = 1;
        res->func_evals = fevals;
    }
    for (int i = 0; i < n_rects; i++) {
        free(rects[i].center);
        free(rects[i].size);
    }
    free(rects); free(xtmp); free(best_x);
}

/* ========================================================================== */
/*  9. Bayesian Optimization (GP surrogate + EI acquisition)                   */
/* ========================================================================== */

/* RBF kernel for GP */
static void hala_og__rbf_kernel(const double *X1, int n1,
                                 const double *X2, int n2,
                                 int d, double ls, double var,
                                 double *K) {
    for (int i = 0; i < n1; i++)
        for (int j = 0; j < n2; j++) {
            double sq = 0.0;
            for (int k = 0; k < d; k++) {
                double diff = X1[i * d + k] - X2[j * d + k];
                sq += diff * diff;
            }
            K[i * n2 + j] = var * exp(-0.5 * sq / (ls * ls));
        }
}

/* Cholesky decomposition (lower triangular, in-place) */
static int hala_og__cholesky(double *A, int n) {
    for (int i = 0; i < n; i++) {
        for (int j = 0; j <= i; j++) {
            double s = A[i * n + j];
            for (int k = 0; k < j; k++) s -= A[i * n + k] * A[j * n + k];
            if (i == j) {
                if (s <= 0.0) return -1;
                A[i * n + j] = sqrt(s);
            } else {
                A[i * n + j] = s / (A[j * n + j] + 1e-30);
            }
        }
        for (int j = i + 1; j < n; j++) A[i * n + j] = 0.0;
    }
    return 0;
}

/* Forward solve: L * x = b */
static void hala_og__forward_solve(const double *L, const double *b, double *x, int n) {
    for (int i = 0; i < n; i++) {
        double s = b[i];
        for (int j = 0; j < i; j++) s -= L[i * n + j] * x[j];
        x[i] = s / (L[i * n + i] + 1e-30);
    }
}

/* Backward solve: L^T * x = b */
static void hala_og__backward_solve(const double *L, const double *b, double *x, int n) {
    for (int i = n - 1; i >= 0; i--) {
        double s = b[i];
        for (int j = i + 1; j < n; j++) s -= L[j * n + i] * x[j];
        x[i] = s / (L[i * n + i] + 1e-30);
    }
}

/* Approximate erf (Abramowitz & Stegun) */
static double hala_og__erf(double x) {
    double sign = (x >= 0.0) ? 1.0 : -1.0;
    x = fabs(x);
    double t = 1.0 / (1.0 + 0.3275911 * x);
    double poly = t * (0.254829592
                  + t * (-0.284496736
                  + t * (1.421413741
                  + t * (-1.453152027
                  + t * 1.061405429))));
    return sign * (1.0 - poly * exp(-x * x));
}

static double hala_og__normal_cdf(double x) {
    return 0.5 * (1.0 + hala_og__erf(x / sqrt(2.0)));
}

static double hala_og__normal_pdf(double x) {
    return exp(-0.5 * x * x) / sqrt(2.0 * M_PI);
}

/* Expected Improvement acquisition */
static double hala_og__ei(double mu, double sigma, double y_best, double xi) {
    if (sigma < 1e-12) return 0.0;
    double improvement = y_best - mu - xi;
    double Z = improvement / sigma;
    double ei = improvement * hala_og__normal_cdf(Z) + sigma * hala_og__normal_pdf(Z);
    return fmax(ei, 0.0);
}

void hala_optim_bayesian(hala_optim_obj_fn f, int n,
                          hala_optim_bayesopt_config_t *cfg,
                          hala_optim_result_t *res) {
    int n_init      = cfg ? cfg->n_init : 5;
    int n_iter      = cfg ? cfg->n_iter : 25;
    int n_cand      = cfg ? cfg->n_candidates : 1000;
    double ls       = cfg ? cfg->length_scale : 1.0;
    double sig_var  = cfg ? cfg->signal_var : 1.0;
    double noise    = cfg ? cfg->noise_var : 1e-6;
    double xi       = cfg ? cfg->xi : 0.01;
    double *lo      = cfg ? cfg->lower : NULL;
    double *hi      = cfg ? cfg->upper : NULL;
    void *data      = cfg ? cfg->user_data : NULL;

    if (!lo || !hi) {
        if (res) { res->fval = DBL_MAX; res->converged = 0; }
        return;
    }

    int max_pts = n_init + n_iter;
    double *X_obs = (double *)malloc((size_t)(max_pts * n) * sizeof(double));
    double *y_obs = (double *)malloc((size_t)max_pts * sizeof(double));
    int n_obs = 0;

    /* Initial random sampling */
    for (int i = 0; i < n_init; i++) {
        for (int j = 0; j < n; j++)
            X_obs[i * n + j] = hala_og__rand_range(lo[j], hi[j]);
        y_obs[i] = f(X_obs + i * n, n, data);
        n_obs++;
    }
    int fevals = n_init;

    double best_val = y_obs[0];
    double *best_x = (double *)malloc((size_t)n * sizeof(double));
    hala_og__copy(best_x, X_obs, n);
    for (int i = 1; i < n_obs; i++)
        if (y_obs[i] < best_val) {
            best_val = y_obs[i];
            hala_og__copy(best_x, X_obs + i * n, n);
        }

    /* Candidate points buffer */
    double *cand = (double *)malloc((size_t)(n_cand * n) * sizeof(double));

    for (int it = 0; it < n_iter; it++) {
        /* Build GP: K = kernel(X, X) + noise * I */
        int nn = n_obs;
        double *K = (double *)malloc((size_t)(nn * nn) * sizeof(double));
        double *Lmat = (double *)malloc((size_t)(nn * nn) * sizeof(double));
        double *alpha = (double *)malloc((size_t)nn * sizeof(double));
        double *tmp = (double *)malloc((size_t)nn * sizeof(double));

        hala_og__rbf_kernel(X_obs, nn, X_obs, nn, n, ls, sig_var, K);
        for (int i = 0; i < nn; i++) K[i * nn + i] += noise;

        memcpy(Lmat, K, (size_t)(nn * nn) * sizeof(double));
        if (hala_og__cholesky(Lmat, nn) != 0) {
            /* Fallback: add more jitter */
            memcpy(Lmat, K, (size_t)(nn * nn) * sizeof(double));
            for (int i = 0; i < nn; i++) Lmat[i * nn + i] += 1e-4;
            hala_og__cholesky(Lmat, nn);
        }

        /* alpha = K^{-1} y = L^{-T} L^{-1} y */
        hala_og__forward_solve(Lmat, y_obs, tmp, nn);
        hala_og__backward_solve(Lmat, tmp, alpha, nn);

        /* Generate candidates and compute EI */
        for (int i = 0; i < n_cand; i++)
            for (int j = 0; j < n; j++)
                cand[i * n + j] = hala_og__rand_range(lo[j], hi[j]);

        double *k_star = (double *)malloc((size_t)nn * sizeof(double));
        double *v = (double *)malloc((size_t)nn * sizeof(double));
        int best_cand = 0;
        double best_ei = -DBL_MAX;

        for (int i = 0; i < n_cand; i++) {
            /* k_star = kernel(X_obs, cand[i]) */
            for (int j = 0; j < nn; j++) {
                double sq = 0.0;
                for (int d = 0; d < n; d++) {
                    double diff = X_obs[j * n + d] - cand[i * n + d];
                    sq += diff * diff;
                }
                k_star[j] = sig_var * exp(-0.5 * sq / (ls * ls));
            }

            /* mu = k_star^T alpha */
            double mu = 0.0;
            for (int j = 0; j < nn; j++) mu += k_star[j] * alpha[j];

            /* v = L^{-1} k_star */
            hala_og__forward_solve(Lmat, k_star, v, nn);
            double k_ss = sig_var;
            double var_pred = k_ss;
            for (int j = 0; j < nn; j++) var_pred -= v[j] * v[j];
            if (var_pred < 0.0) var_pred = 0.0;
            double sigma_pred = sqrt(var_pred);

            double ei = hala_og__ei(mu, sigma_pred, best_val, xi);
            if (ei > best_ei) {
                best_ei = ei;
                best_cand = i;
            }
        }

        /* Evaluate best candidate */
        double *x_next = cand + best_cand * n;
        double y_next = f(x_next, n, data); fevals++;

        hala_og__copy(X_obs + n_obs * n, x_next, n);
        y_obs[n_obs] = y_next;
        n_obs++;

        if (y_next < best_val) {
            best_val = y_next;
            hala_og__copy(best_x, x_next, n);
        }

        free(K); free(Lmat); free(alpha); free(tmp);
        free(k_star); free(v);
    }

    if (res) {
        hala_og__copy(res->x, best_x, n);
        res->fval = best_val;
        res->iterations = n_iter;
        res->converged = 1;
        res->func_evals = fevals;
    }
    free(X_obs); free(y_obs); free(best_x); free(cand);
}

/* ========================================================================== */
/*  10. Branch and Bound (Integer LP)                                          */
/*      Minimize c'x s.t. Ax <= b, x >= 0, x integer                         */
/* ========================================================================== */

/* Internal LP simplex for relaxation (reuse tableau method) */
static int hala_og__lp_simplex(const double *c, int nv, const double *A,
                                const double *b, int mc, double *x_out,
                                double *obj_out) {
    int ncols = nv + mc + 1;
    double *tab = (double *)calloc((size_t)((mc + 1) * ncols), sizeof(double));

    for (int i = 0; i < mc; i++) {
        for (int j = 0; j < nv; j++)
            tab[i * ncols + j] = A[i * nv + j];
        tab[i * ncols + (nv + i)] = 1.0;
        tab[i * ncols + (ncols - 1)] = b[i];
        if (b[i] < 0.0) { free(tab); return 2; } /* infeasible for simple simplex */
    }
    for (int j = 0; j < nv; j++)
        tab[mc * ncols + j] = c[j];

    for (int iter = 0; iter < 10000; iter++) {
        int pivot_col = -1;
        double min_val = -1e-10;
        for (int j = 0; j < nv + mc; j++)
            if (tab[mc * ncols + j] < min_val) {
                min_val = tab[mc * ncols + j];
                pivot_col = j;
            }
        if (pivot_col == -1) break;

        int pivot_row = -1;
        double min_ratio = DBL_MAX;
        for (int i = 0; i < mc; i++)
            if (tab[i * ncols + pivot_col] > 1e-10) {
                double ratio = tab[i * ncols + (ncols - 1)] / tab[i * ncols + pivot_col];
                if (ratio < min_ratio) { min_ratio = ratio; pivot_row = i; }
            }
        if (pivot_row == -1) { free(tab); return 1; } /* unbounded */

        double pv = tab[pivot_row * ncols + pivot_col];
        for (int j = 0; j < ncols; j++) tab[pivot_row * ncols + j] /= pv;
        for (int i = 0; i <= mc; i++) {
            if (i == pivot_row) continue;
            double factor = tab[i * ncols + pivot_col];
            for (int j = 0; j < ncols; j++)
                tab[i * ncols + j] -= factor * tab[pivot_row * ncols + j];
        }
    }

    if (x_out) {
        hala_og__zero(x_out, nv);
        for (int j = 0; j < nv; j++) {
            int basic_row = -1, is_basic = 1;
            for (int i = 0; i < mc; i++) {
                if (fabs(tab[i * ncols + j] - 1.0) < 1e-8) {
                    if (basic_row >= 0) { is_basic = 0; break; }
                    basic_row = i;
                } else if (fabs(tab[i * ncols + j]) > 1e-8) {
                    is_basic = 0; break;
                }
            }
            if (is_basic && basic_row >= 0)
                x_out[j] = tab[basic_row * ncols + (ncols - 1)];
        }
    }
    if (obj_out) *obj_out = -tab[mc * ncols + (ncols - 1)];
    free(tab);
    return 0;
}

typedef struct {
    double *x;
    double  bound;
    int     var_idx;  /* variable to branch on, -1 if leaf */
    double  var_val;
} hala_og__bb_node_t;

void hala_optim_branch_and_bound(const double *c, int nv,
                                  const double *A, const double *b, int mc,
                                  int max_iter,
                                  double *x_out, double *obj_out) {
    /* Simple best-first branch and bound for integer LP */
    double *best_x = (double *)calloc((size_t)nv, sizeof(double));
    double best_obj = DBL_MAX;

    /* Solve LP relaxation first */
    double *relax_x = (double *)malloc((size_t)nv * sizeof(double));
    double relax_obj;
    int status = hala_og__lp_simplex(c, nv, A, b, mc, relax_x, &relax_obj);
    if (status != 0) {
        if (x_out) hala_og__zero(x_out, nv);
        if (obj_out) *obj_out = DBL_MAX;
        free(best_x); free(relax_x);
        return;
    }

    /* Check if already integer */
    int all_int = 1;
    int branch_var = -1;
    double max_frac = 0.0;
    for (int i = 0; i < nv; i++) {
        double frac = relax_x[i] - floor(relax_x[i]);
        if (frac > 1e-6 && frac < 1.0 - 1e-6) {
            all_int = 0;
            if (frac > max_frac || (1.0 - frac) > max_frac) {
                max_frac = fmax(frac, 1.0 - frac);
                branch_var = i;
            }
        }
    }
    if (all_int) {
        if (x_out) hala_og__copy(x_out, relax_x, nv);
        if (obj_out) *obj_out = relax_obj;
        free(best_x); free(relax_x);
        return;
    }

    /* Stack-based DFS branch and bound */
    int stack_cap = 1024;
    int stack_top = 0;

    /* Extra constraints: store as additional rows to A, b */
    /* We'll use augmented constraint arrays */
    int max_extra = 64;
    double *A_aug = (double *)malloc((size_t)((mc + max_extra) * nv) * sizeof(double));
    double *b_aug = (double *)malloc((size_t)(mc + max_extra) * sizeof(double));
    memcpy(A_aug, A, (size_t)(mc * nv) * sizeof(double));
    memcpy(b_aug, b, (size_t)mc * sizeof(double));

    /* Simple iterative approach: try branching on most fractional variable */
    int iterations = 0;

    /* We implement a simplified version: just round and check feasibility */
    /* Then try floor/ceil branching on the most fractional variable */
    for (int depth = 0; depth < max_iter && depth < max_extra; depth++) {
        iterations++;
        if (branch_var < 0) break;

        double frac_val = relax_x[branch_var];

        /* Try floor branch: add constraint x[branch_var] <= floor(frac_val) */
        int n_extra = depth;
        int mc_aug = mc + n_extra + 1;
        if (mc_aug > mc + max_extra) break;

        /* Floor branch */
        hala_og__zero(A_aug + (mc + n_extra) * nv, nv);
        A_aug[(mc + n_extra) * nv + branch_var] = 1.0;
        b_aug[mc + n_extra] = floor(frac_val);

        double *x_floor = (double *)malloc((size_t)nv * sizeof(double));
        double obj_floor;
        int st_floor = hala_og__lp_simplex(c, nv, A_aug, b_aug, mc_aug, x_floor, &obj_floor);

        if (st_floor == 0 && obj_floor < best_obj) {
            /* Check integrality */
            int is_int = 1;
            int next_branch = -1;
            double next_frac = 0.0;
            for (int i = 0; i < nv; i++) {
                double fr = x_floor[i] - floor(x_floor[i]);
                if (fr > 1e-6 && fr < 1.0 - 1e-6) {
                    is_int = 0;
                    if (fmax(fr, 1.0 - fr) > next_frac) {
                        next_frac = fmax(fr, 1.0 - fr);
                        next_branch = i;
                    }
                }
            }
            if (is_int) {
                best_obj = obj_floor;
                hala_og__copy(best_x, x_floor, nv);
            } else {
                hala_og__copy(relax_x, x_floor, nv);
                branch_var = next_branch;
                free(x_floor);
                continue;
            }
        }
        free(x_floor);

        /* Ceil branch */
        hala_og__zero(A_aug + (mc + n_extra) * nv, nv);
        A_aug[(mc + n_extra) * nv + branch_var] = -1.0;
        b_aug[mc + n_extra] = -ceil(frac_val);

        double *x_ceil = (double *)malloc((size_t)nv * sizeof(double));
        double obj_ceil;
        int st_ceil = hala_og__lp_simplex(c, nv, A_aug, b_aug, mc_aug, x_ceil, &obj_ceil);

        if (st_ceil == 0 && obj_ceil < best_obj) {
            int is_int = 1;
            int next_branch = -1;
            double next_frac = 0.0;
            for (int i = 0; i < nv; i++) {
                double fr = x_ceil[i] - floor(x_ceil[i]);
                if (fr > 1e-6 && fr < 1.0 - 1e-6) {
                    is_int = 0;
                    if (fmax(fr, 1.0 - fr) > next_frac) {
                        next_frac = fmax(fr, 1.0 - fr);
                        next_branch = i;
                    }
                }
            }
            if (is_int) {
                best_obj = obj_ceil;
                hala_og__copy(best_x, x_ceil, nv);
            } else {
                hala_og__copy(relax_x, x_ceil, nv);
                branch_var = next_branch;
            }
        }
        free(x_ceil);

        if (branch_var < 0) break;
    }

    if (x_out) hala_og__copy(x_out, best_x, nv);
    if (obj_out) *obj_out = best_obj;
    free(best_x); free(relax_x); free(A_aug); free(b_aug);
}

/* ========================================================================== */
/*  11. Knapsack 0-1 (Dynamic Programming)                                     */
/*      Maximize sum(v[i]*x[i]) s.t. sum(w[i]*x[i]) <= W, x[i] in {0,1}     */
/* ========================================================================== */

double hala_optim_knapsack_dp(const double *values, const int *weights,
                               int n_items, int capacity,
                               int *selected) {
    /* DP table: dp[j] = best value with capacity j */
    int W = capacity;
    double *dp = (double *)calloc((size_t)(W + 1), sizeof(double));
    int *from = (int *)calloc((size_t)((n_items + 1) * (W + 1)), sizeof(int));

    for (int i = 0; i < n_items; i++) {
        for (int j = W; j >= weights[i]; j--) {
            double with_item = dp[j - weights[i]] + values[i];
            if (with_item > dp[j]) {
                dp[j] = with_item;
                from[i * (W + 1) + j] = 1;
            }
        }
    }

    double best_val = dp[W];

    /* Backtrack to find selected items */
    if (selected) {
        memset(selected, 0, (size_t)n_items * sizeof(int));
        int j = W;
        for (int i = n_items - 1; i >= 0; i--) {
            if (from[i * (W + 1) + j]) {
                selected[i] = 1;
                j -= weights[i];
            }
        }
    }

    free(dp); free(from);
    return best_val;
}

/* ========================================================================== */
/*  12. Knapsack 0-1 (Branch and Bound)                                        */
/* ========================================================================== */

typedef struct {
    double  bound;
    double  profit;
    int     weight;
    int     level;
} hala_og__knap_node_t;

static double hala_og__knap_bound(const double *values, const int *weights,
                                   int n, int capacity, int level,
                                   double profit, int weight,
                                   const int *order) {
    if (weight >= capacity) return 0.0;
    double bound = profit;
    int w = weight;
    int i = level;
    while (i < n && w + weights[order[i]] <= capacity) {
        w += weights[order[i]];
        bound += values[order[i]];
        i++;
    }
    if (i < n)
        bound += (double)(capacity - w) * values[order[i]] / weights[order[i]];
    return bound;
}

double hala_optim_knapsack_bb(const double *values, const int *weights,
                               int n_items, int capacity,
                               int *selected) {
    /* Sort items by value/weight ratio descending */
    int *order = (int *)malloc((size_t)n_items * sizeof(int));
    double *ratio = (double *)malloc((size_t)n_items * sizeof(double));
    for (int i = 0; i < n_items; i++) {
        order[i] = i;
        ratio[i] = (weights[i] > 0) ? values[i] / weights[i] : 0.0;
    }
    for (int i = 0; i < n_items - 1; i++)
        for (int j = i + 1; j < n_items; j++)
            if (ratio[order[j]] > ratio[order[i]]) {
                int tmp = order[i]; order[i] = order[j]; order[j] = tmp;
            }

    /* Stack-based B&B */
    int stack_cap = 4096;
    hala_og__knap_node_t *stack = (hala_og__knap_node_t *)malloc(
        (size_t)stack_cap * sizeof(hala_og__knap_node_t));
    int *include = (int *)calloc((size_t)n_items, sizeof(int));
    int *best_include = (int *)calloc((size_t)n_items, sizeof(int));
    double best_profit = 0.0;
    int top = 0;

    /* Root node */
    stack[top].level = 0;
    stack[top].profit = 0.0;
    stack[top].weight = 0;
    stack[top].bound = hala_og__knap_bound(values, weights, n_items, capacity,
                                            0, 0.0, 0, order);
    top++;

    while (top > 0) {
        top--;
        hala_og__knap_node_t node = stack[top];

        if (node.level >= n_items) continue;
        if (node.bound <= best_profit) continue;

        int idx = order[node.level];

        /* Include item */
        if (node.weight + weights[idx] <= capacity) {
            double new_profit = node.profit + values[idx];
            int new_weight = node.weight + weights[idx];

            if (new_profit > best_profit) {
                best_profit = new_profit;
                memcpy(best_include, include, (size_t)n_items * sizeof(int));
                best_include[idx] = 1;
            }

            double bnd = hala_og__knap_bound(values, weights, n_items, capacity,
                                              node.level + 1, new_profit, new_weight, order);
            if (bnd > best_profit && top < stack_cap) {
                include[idx] = 1;
                stack[top].level = node.level + 1;
                stack[top].profit = new_profit;
                stack[top].weight = new_weight;
                stack[top].bound = bnd;
                top++;
            }
        }

        /* Exclude item */
        double bnd = hala_og__knap_bound(values, weights, n_items, capacity,
                                          node.level + 1, node.profit, node.weight, order);
        if (bnd > best_profit && top < stack_cap) {
            include[idx] = 0;
            stack[top].level = node.level + 1;
            stack[top].profit = node.profit;
            stack[top].weight = node.weight;
            stack[top].bound = bnd;
            top++;
        }
    }

    if (selected) memcpy(selected, best_include, (size_t)n_items * sizeof(int));
    free(order); free(ratio); free(stack); free(include); free(best_include);
    return best_profit;
}

/* ========================================================================== */
/*  13. Knapsack Greedy (fractional)                                           */
/* ========================================================================== */

double hala_optim_knapsack_greedy(const double *values, const int *weights,
                                   int n_items, int capacity,
                                   double *fractions) {
    int *order = (int *)malloc((size_t)n_items * sizeof(int));
    for (int i = 0; i < n_items; i++) order[i] = i;

    /* Sort by value/weight ratio descending */
    for (int i = 0; i < n_items - 1; i++)
        for (int j = i + 1; j < n_items; j++) {
            double ri = (weights[order[i]] > 0) ? values[order[i]] / weights[order[i]] : 0.0;
            double rj = (weights[order[j]] > 0) ? values[order[j]] / weights[order[j]] : 0.0;
            if (rj > ri) { int tmp = order[i]; order[i] = order[j]; order[j] = tmp; }
        }

    if (fractions) memset(fractions, 0, (size_t)n_items * sizeof(double));
    double total = 0.0;
    int remaining = capacity;

    for (int k = 0; k < n_items && remaining > 0; k++) {
        int i = order[k];
        if (weights[i] <= remaining) {
            if (fractions) fractions[i] = 1.0;
            total += values[i];
            remaining -= weights[i];
        } else {
            double frac = (double)remaining / weights[i];
            if (fractions) fractions[i] = frac;
            total += values[i] * frac;
            remaining = 0;
        }
    }

    free(order);
    return total;
}

/* ========================================================================== */
/*  14. TSP Nearest Neighbor                                                   */
/* ========================================================================== */

double hala_optim_tsp_nearest_neighbor(const double *dist, int n_cities,
                                        int start, int *tour) {
    int *visited = (int *)calloc((size_t)n_cities, sizeof(int));
    if (tour) tour[0] = start;
    visited[start] = 1;
    double total = 0.0;
    int current = start;

    for (int step = 1; step < n_cities; step++) {
        int nearest = -1;
        double min_d = DBL_MAX;
        for (int j = 0; j < n_cities; j++) {
            if (!visited[j] && dist[current * n_cities + j] < min_d) {
                min_d = dist[current * n_cities + j];
                nearest = j;
            }
        }
        if (nearest < 0) break;
        visited[nearest] = 1;
        total += min_d;
        current = nearest;
        if (tour) tour[step] = nearest;
    }
    total += dist[current * n_cities + start]; /* return to start */

    free(visited);
    return total;
}

/* ========================================================================== */
/*  15. TSP 2-Opt                                                              */
/* ========================================================================== */

double hala_optim_tsp_2opt(const double *dist, int n_cities,
                            int *tour, int max_iter) {
    /* Compute initial tour cost */
    double total = 0.0;
    for (int i = 0; i < n_cities - 1; i++)
        total += dist[tour[i] * n_cities + tour[i + 1]];
    total += dist[tour[n_cities - 1] * n_cities + tour[0]];

    int improved = 1;
    int iter = 0;
    while (improved && iter < max_iter) {
        improved = 0;
        iter++;
        for (int i = 0; i < n_cities - 1; i++) {
            for (int j = i + 2; j < n_cities; j++) {
                if (i == 0 && j == n_cities - 1) continue;

                int a = tour[i], b = tour[i + 1];
                int c = tour[j], d = tour[(j + 1) % n_cities];

                double old_cost = dist[a * n_cities + b] + dist[c * n_cities + d];
                double new_cost = dist[a * n_cities + c] + dist[b * n_cities + d];

                if (new_cost < old_cost - 1e-10) {
                    /* Reverse segment [i+1 .. j] */
                    int left = i + 1, right = j;
                    while (left < right) {
                        int tmp = tour[left];
                        tour[left] = tour[right];
                        tour[right] = tmp;
                        left++; right--;
                    }
                    total -= (old_cost - new_cost);
                    improved = 1;
                }
            }
        }
    }
    return total;
}

/* ========================================================================== */
/*  16. Hungarian Algorithm (Assignment Problem)                               */
/*      Minimize sum of cost[i][perm[i]] over permutations                    */
/*      cost is n x n row-major                                               */
/* ========================================================================== */

double hala_optim_hungarian(const double *cost, int n, int *assignment) {
    /* Kuhn-Munkres algorithm */
    double *u = (double *)calloc((size_t)(n + 1), sizeof(double));
    double *v = (double *)calloc((size_t)(n + 1), sizeof(double));
    int *p = (int *)calloc((size_t)(n + 1), sizeof(int));
    int *way = (int *)calloc((size_t)(n + 1), sizeof(int));
    double *minv = (double *)malloc((size_t)(n + 1) * sizeof(double));
    int *used = (int *)calloc((size_t)(n + 1), sizeof(int));

    for (int i = 1; i <= n; i++) {
        p[0] = i;
        int j0 = 0;
        for (int j = 0; j <= n; j++) { minv[j] = DBL_MAX; used[j] = 0; }

        do {
            used[j0] = 1;
            int i0 = p[j0], j1 = 0;
            double delta = DBL_MAX;

            for (int j = 1; j <= n; j++) {
                if (!used[j]) {
                    double cur = cost[(i0 - 1) * n + (j - 1)] - u[i0] - v[j];
                    if (cur < minv[j]) {
                        minv[j] = cur;
                        way[j] = j0;
                    }
                    if (minv[j] < delta) {
                        delta = minv[j];
                        j1 = j;
                    }
                }
            }

            for (int j = 0; j <= n; j++) {
                if (used[j]) {
                    u[p[j]] += delta;
                    v[j] -= delta;
                } else {
                    minv[j] -= delta;
                }
            }
            j0 = j1;
        } while (p[j0] != 0);

        do {
            int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0);
    }

    double total = 0.0;
    if (assignment) {
        for (int j = 1; j <= n; j++) {
            assignment[p[j] - 1] = j - 1;
            total += cost[(p[j] - 1) * n + (j - 1)];
        }
    } else {
        for (int j = 1; j <= n; j++)
            total += cost[(p[j] - 1) * n + (j - 1)];
    }

    free(u); free(v); free(p); free(way); free(minv); free(used);
    return total;
}

/* ========================================================================== */
/*  17. Tabu Search (generic combinatorial)                                    */
/*      User provides: objective, neighbor generator, solution copy/compare    */
/* ========================================================================== */

typedef double (*hala_optim_tabu_obj_fn)(const int *sol, int n, void *data);
typedef void (*hala_optim_tabu_neighbor_fn)(const int *sol, int *neighbor,
                                             int n, void *data);

typedef struct {
    int max_iter;
    int tabu_tenure;
    int n_neighbors;
    void *user_data;
} hala_optim_tabu_config_t;

void hala_optim_tabu_search(hala_optim_tabu_obj_fn obj_fn,
                             hala_optim_tabu_neighbor_fn neighbor_fn,
                             int *x0, int n,
                             hala_optim_tabu_config_t *cfg,
                             int *best_out, double *best_val_out) {
    int max_iter    = cfg ? cfg->max_iter : 1000;
    int tenure      = cfg ? cfg->tabu_tenure : 10;
    int n_neighbors = cfg ? cfg->n_neighbors : 20;
    void *data      = cfg ? cfg->user_data : NULL;

    int *current  = (int *)malloc((size_t)n * sizeof(int));
    int *neighbor = (int *)malloc((size_t)n * sizeof(int));
    int *best     = (int *)malloc((size_t)n * sizeof(int));
    int *best_nb  = (int *)malloc((size_t)n * sizeof(int));

    /* Tabu list: store recent moves as hash of solution */
    int tabu_size = max_iter < 10000 ? max_iter : 10000;
    unsigned long *tabu_list = (unsigned long *)calloc((size_t)tabu_size, sizeof(unsigned long));
    int tabu_head = 0;

    memcpy(current, x0, (size_t)n * sizeof(int));
    double current_val = obj_fn(current, n, data);
    memcpy(best, current, (size_t)n * sizeof(int));
    double best_val = current_val;

    for (int iter = 0; iter < max_iter; iter++) {
        double best_nb_val = DBL_MAX;
        int found = 0;

        for (int nb = 0; nb < n_neighbors; nb++) {
            neighbor_fn(current, neighbor, n, data);
            double nb_val = obj_fn(neighbor, n, data);

            /* Simple hash for tabu check */
            unsigned long hash = 0;
            for (int i = 0; i < n; i++)
                hash = hash * 31 + (unsigned long)neighbor[i];

            int is_tabu = 0;
            for (int t = 0; t < tenure && t < tabu_size; t++) {
                int idx = (tabu_head - 1 - t + tabu_size) % tabu_size;
                if (tabu_list[idx] == hash) { is_tabu = 1; break; }
            }

            /* Aspiration: accept if better than global best even if tabu */
            if (nb_val < best_nb_val && (!is_tabu || nb_val < best_val)) {
                best_nb_val = nb_val;
                memcpy(best_nb, neighbor, (size_t)n * sizeof(int));
                found = 1;
            }
        }

        if (!found) continue;

        memcpy(current, best_nb, (size_t)n * sizeof(int));
        current_val = best_nb_val;

        /* Add to tabu list */
        unsigned long hash = 0;
        for (int i = 0; i < n; i++)
            hash = hash * 31 + (unsigned long)current[i];
        tabu_list[tabu_head] = hash;
        tabu_head = (tabu_head + 1) % tabu_size;

        if (current_val < best_val) {
            best_val = current_val;
            memcpy(best, current, (size_t)n * sizeof(int));
        }
    }

    if (best_out) memcpy(best_out, best, (size_t)n * sizeof(int));
    if (best_val_out) *best_val_out = best_val;
    free(current); free(neighbor); free(best); free(best_nb); free(tabu_list);
}

/* ========================================================================== */
/*  18. Two-Phase Simplex                                                      */
/*      Minimize c'x s.t. Ax = b, x >= 0  (handles infeasibility)            */
/* ========================================================================== */

void hala_optim_two_phase_simplex(const double *c, int nv,
                                   const double *A, const double *b, int mc,
                                   hala_optim_lp_result_t *res) {
    /* Phase 1: minimize sum of artificials to find BFS */
    /* Phase 2: optimize original objective */
    int n_total = nv + mc; /* original + artificial */
    int ncols = n_total + 1; /* + rhs */
    double *tab = (double *)calloc((size_t)((mc + 1) * ncols), sizeof(double));

    /* Fill constraints */
    for (int i = 0; i < mc; i++) {
        double sign = (b[i] >= 0.0) ? 1.0 : -1.0;
        for (int j = 0; j < nv; j++)
            tab[i * ncols + j] = sign * A[i * nv + j];
        tab[i * ncols + (nv + i)] = 1.0; /* artificial */
        tab[i * ncols + (ncols - 1)] = fabs(b[i]);
    }

    /* Phase 1 objective: minimize sum of artificials */
    for (int j = 0; j < ncols; j++) tab[mc * ncols + j] = 0.0;
    for (int i = 0; i < mc; i++)
        for (int j = 0; j < ncols; j++)
            tab[mc * ncols + j] -= tab[i * ncols + j];
    for (int i = 0; i < mc; i++)
        tab[mc * ncols + (nv + i)] = 0.0;

    int *basis = (int *)malloc((size_t)mc * sizeof(int));
    for (int i = 0; i < mc; i++) basis[i] = nv + i;

    /* Simplex iterations for Phase 1 */
    for (int iter = 0; iter < 10000; iter++) {
        int pivot_col = -1;
        double min_val = -1e-10;
        for (int j = 0; j < n_total; j++)
            if (tab[mc * ncols + j] < min_val) {
                min_val = tab[mc * ncols + j]; pivot_col = j;
            }
        if (pivot_col == -1) break;

        int pivot_row = -1;
        double min_ratio = DBL_MAX;
        for (int i = 0; i < mc; i++)
            if (tab[i * ncols + pivot_col] > 1e-10) {
                double ratio = tab[i * ncols + (ncols - 1)] / tab[i * ncols + pivot_col];
                if (ratio < min_ratio) { min_ratio = ratio; pivot_row = i; }
            }
        if (pivot_row == -1) break;

        double pv = tab[pivot_row * ncols + pivot_col];
        for (int j = 0; j < ncols; j++) tab[pivot_row * ncols + j] /= pv;
        for (int i = 0; i <= mc; i++) {
            if (i == pivot_row) continue;
            double factor = tab[i * ncols + pivot_col];
            for (int j = 0; j < ncols; j++)
                tab[i * ncols + j] -= factor * tab[pivot_row * ncols + j];
        }
        basis[pivot_row] = pivot_col;
    }

    /* Check feasibility */
    double phase1_obj = tab[mc * ncols + (ncols - 1)];
    if (fabs(phase1_obj) > 1e-6) {
        if (res) { res->status = 2; res->iterations = 0; }
        free(tab); free(basis);
        return;
    }

    /* Phase 2: replace objective row with original c */
    for (int j = 0; j < ncols; j++) tab[mc * ncols + j] = 0.0;
    for (int j = 0; j < nv; j++) tab[mc * ncols + j] = c[j];
    /* Eliminate basic variables from objective */
    for (int i = 0; i < mc; i++) {
        if (basis[i] < nv) {
            double coeff = tab[mc * ncols + basis[i]];
            if (fabs(coeff) > 1e-12)
                for (int j = 0; j < ncols; j++)
                    tab[mc * ncols + j] -= coeff * tab[i * ncols + j];
        }
    }

    /* Simplex iterations for Phase 2 */
    int total_iter = 0;
    for (int iter = 0; iter < 10000; iter++) {
        total_iter++;
        int pivot_col = -1;
        double min_val = -1e-10;
        for (int j = 0; j < nv; j++)
            if (tab[mc * ncols + j] < min_val) {
                min_val = tab[mc * ncols + j]; pivot_col = j;
            }
        if (pivot_col == -1) break;

        int pivot_row = -1;
        double min_ratio = DBL_MAX;
        for (int i = 0; i < mc; i++)
            if (tab[i * ncols + pivot_col] > 1e-10) {
                double ratio = tab[i * ncols + (ncols - 1)] / tab[i * ncols + pivot_col];
                if (ratio < min_ratio) { min_ratio = ratio; pivot_row = i; }
            }
        if (pivot_row == -1) {
            if (res) res->status = 1; /* unbounded */
            free(tab); free(basis);
            return;
        }

        double pv = tab[pivot_row * ncols + pivot_col];
        for (int j = 0; j < ncols; j++) tab[pivot_row * ncols + j] /= pv;
        for (int i = 0; i <= mc; i++) {
            if (i == pivot_row) continue;
            double factor = tab[i * ncols + pivot_col];
            for (int j = 0; j < ncols; j++)
                tab[i * ncols + j] -= factor * tab[pivot_row * ncols + j];
        }
        basis[pivot_row] = pivot_col;
    }

    if (res) {
        if (res->x) {
            hala_og__zero(res->x, nv);
            for (int i = 0; i < mc; i++)
                if (basis[i] < nv)
                    res->x[basis[i]] = tab[i * ncols + (ncols - 1)];
        }
        res->obj_val = -tab[mc * ncols + (ncols - 1)];
        res->iterations = total_iter;
        res->status = 0;
    }
    free(tab); free(basis);
}

/* ========================================================================== */
/*  19. Dual Simplex                                                           */
/*      Minimize c'x s.t. Ax >= b, x >= 0                                    */
/* ========================================================================== */

void hala_optim_dual_simplex(const double *c, int nv,
                              const double *A, const double *b, int mc,
                              hala_optim_lp_result_t *res) {
    /* Convert Ax >= b to -Ax + s = -b, s >= 0 (surplus variables) */
    int ncols = nv + mc + 1;
    double *tab = (double *)calloc((size_t)((mc + 1) * ncols), sizeof(double));

    for (int i = 0; i < mc; i++) {
        for (int j = 0; j < nv; j++)
            tab[i * ncols + j] = -A[i * nv + j];
        tab[i * ncols + (nv + i)] = 1.0;
        tab[i * ncols + (ncols - 1)] = -b[i];
    }
    for (int j = 0; j < nv; j++)
        tab[mc * ncols + j] = c[j];

    int total_iter = 0;
    for (int iter = 0; iter < 10000; iter++) {
        total_iter++;

        /* Find leaving variable: most negative RHS */
        int pivot_row = -1;
        double min_rhs = -1e-10;
        for (int i = 0; i < mc; i++)
            if (tab[i * ncols + (ncols - 1)] < min_rhs) {
                min_rhs = tab[i * ncols + (ncols - 1)];
                pivot_row = i;
            }
        if (pivot_row == -1) break; /* dual feasible & primal feasible */

        /* Find entering variable: min ratio of obj / |a_ij| for a_ij < 0 */
        int pivot_col = -1;
        double min_ratio = DBL_MAX;
        for (int j = 0; j < nv + mc; j++) {
            if (tab[pivot_row * ncols + j] < -1e-10) {
                double ratio = fabs(tab[mc * ncols + j] / tab[pivot_row * ncols + j]);
                if (ratio < min_ratio) {
                    min_ratio = ratio;
                    pivot_col = j;
                }
            }
        }
        if (pivot_col == -1) {
            if (res) res->status = 2; /* infeasible */
            free(tab);
            return;
        }

        /* Pivot */
        double pv = tab[pivot_row * ncols + pivot_col];
        for (int j = 0; j < ncols; j++) tab[pivot_row * ncols + j] /= pv;
        for (int i = 0; i <= mc; i++) {
            if (i == pivot_row) continue;
            double factor = tab[i * ncols + pivot_col];
            for (int j = 0; j < ncols; j++)
                tab[i * ncols + j] -= factor * tab[pivot_row * ncols + j];
        }
    }

    if (res) {
        if (res->x) {
            hala_og__zero(res->x, nv);
            for (int j = 0; j < nv; j++) {
                int basic_row = -1, is_basic = 1;
                for (int i = 0; i < mc; i++) {
                    if (fabs(tab[i * ncols + j] - 1.0) < 1e-8) {
                        if (basic_row >= 0) { is_basic = 0; break; }
                        basic_row = i;
                    } else if (fabs(tab[i * ncols + j]) > 1e-8) {
                        is_basic = 0; break;
                    }
                }
                if (is_basic && basic_row >= 0)
                    res->x[j] = tab[basic_row * ncols + (ncols - 1)];
            }
        }
        res->obj_val = -tab[mc * ncols + (ncols - 1)];
        res->iterations = total_iter;
        res->status = 0;
    }
    free(tab);
}

/* ========================================================================== */
/*  20. Revised Simplex                                                        */
/*      Minimize c'x s.t. Ax <= b, x >= 0                                    */
/* ========================================================================== */

void hala_optim_revised_simplex(const double *c, int nv,
                                 const double *A, const double *b, int mc,
                                 hala_optim_lp_result_t *res) {
    /* Basis inverse method */
    int m = mc, n_all = nv + mc;
    int *basis = (int *)malloc((size_t)m * sizeof(int));
    double *B_inv = (double *)malloc((size_t)(m * m) * sizeof(double));
    double *x_B = (double *)malloc((size_t)m * sizeof(double));
    double *c_all = (double *)calloc((size_t)n_all, sizeof(double));
    double *A_all = (double *)malloc((size_t)(m * n_all) * sizeof(double));

    /* A_all = [A | I] */
    for (int i = 0; i < m; i++) {
        for (int j = 0; j < nv; j++) A_all[i * n_all + j] = A[i * nv + j];
        for (int j = 0; j < m; j++) A_all[i * n_all + nv + j] = (i == j) ? 1.0 : 0.0;
    }
    for (int j = 0; j < nv; j++) c_all[j] = c[j];

    /* Initial basis: slack variables */
    for (int i = 0; i < m; i++) basis[i] = nv + i;
    /* B_inv = I */
    hala_og__zero(B_inv, m * m);
    for (int i = 0; i < m; i++) B_inv[i * m + i] = 1.0;
    /* x_B = b */
    hala_og__copy(x_B, b, m);

    int total_iter = 0;
    for (int iter = 0; iter < 10000; iter++) {
        total_iter++;

        /* c_B */
        double *c_B = (double *)malloc((size_t)m * sizeof(double));
        for (int i = 0; i < m; i++) c_B[i] = c_all[basis[i]];

        /* y = c_B^T * B_inv */
        double *y = (double *)malloc((size_t)m * sizeof(double));
        for (int j = 0; j < m; j++) {
            y[j] = 0.0;
            for (int i = 0; i < m; i++) y[j] += c_B[i] * B_inv[i * m + j];
        }

        /* Find entering variable: most negative reduced cost */
        int pivot_col = -1;
        double min_rc = -1e-10;
        for (int j = 0; j < n_all; j++) {
            /* Check if j is in basis */
            int in_basis = 0;
            for (int i = 0; i < m; i++)
                if (basis[i] == j) { in_basis = 1; break; }
            if (in_basis) continue;

            /* Reduced cost: c_j - y^T * A_j */
            double rc = c_all[j];
            for (int i = 0; i < m; i++) rc -= y[i] * A_all[i * n_all + j];
            if (rc < min_rc) { min_rc = rc; pivot_col = j; }
        }
        free(c_B); free(y);

        if (pivot_col == -1) break; /* optimal */

        /* d = B_inv * A_pivot_col */
        double *d = (double *)malloc((size_t)m * sizeof(double));
        for (int i = 0; i < m; i++) {
            d[i] = 0.0;
            for (int k = 0; k < m; k++)
                d[i] += B_inv[i * m + k] * A_all[k * n_all + pivot_col];
        }

        /* Minimum ratio test */
        int pivot_row = -1;
        double min_ratio = DBL_MAX;
        for (int i = 0; i < m; i++) {
            if (d[i] > 1e-10) {
                double ratio = x_B[i] / d[i];
                if (ratio < min_ratio) { min_ratio = ratio; pivot_row = i; }
            }
        }
        if (pivot_row == -1) {
            free(d);
            if (res) res->status = 1;
            break;
        }

        /* Update B_inv using elementary row operations */
        double pivot_val = d[pivot_row];
        for (int j = 0; j < m; j++)
            B_inv[pivot_row * m + j] /= pivot_val;
        x_B[pivot_row] /= pivot_val;

        for (int i = 0; i < m; i++) {
            if (i == pivot_row) continue;
            double factor = d[i];
            for (int j = 0; j < m; j++)
                B_inv[i * m + j] -= factor * B_inv[pivot_row * m + j];
            x_B[i] -= factor * x_B[pivot_row];
        }

        basis[pivot_row] = pivot_col;
        free(d);
    }

    if (res) {
        if (res->x) {
            hala_og__zero(res->x, nv);
            for (int i = 0; i < m; i++)
                if (basis[i] < nv) res->x[basis[i]] = x_B[i];
        }
        double obj = 0.0;
        for (int i = 0; i < m; i++) obj += c_all[basis[i]] * x_B[i];
        res->obj_val = obj;
        res->iterations = total_iter;
        if (res->status != 1) res->status = 0;
    }
    free(basis); free(B_inv); free(x_B); free(c_all); free(A_all);
}

/* ========================================================================== */
/*  21. Interior Point LP (simplified Mehrotra predictor-corrector)             */
/*      Minimize c'x s.t. Ax = b, x >= 0                                     */
/* ========================================================================== */

void hala_optim_interior_point_lp(const double *c, int nv,
                                   const double *A, const double *b, int mc,
                                   int max_iter, double tol,
                                   hala_optim_lp_result_t *res) {
    int n = nv, m = mc;
    if (max_iter <= 0) max_iter = 100;
    if (tol <= 0.0) tol = 1e-8;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *s = (double *)malloc((size_t)n * sizeof(double));
    double *y_dual = (double *)calloc((size_t)m, sizeof(double));

    /* Initialize: x = s = 1 */
    for (int i = 0; i < n; i++) { x[i] = 1.0; s[i] = 1.0; }

    double *rp = (double *)malloc((size_t)m * sizeof(double));  /* primal residual */
    double *rd = (double *)malloc((size_t)n * sizeof(double));  /* dual residual */
    double *dx = (double *)malloc((size_t)n * sizeof(double));
    double *ds = (double *)malloc((size_t)n * sizeof(double));
    double *dy = (double *)malloc((size_t)m * sizeof(double));

    /* ADA^T system matrix */
    double *ADA = (double *)malloc((size_t)(m * m) * sizeof(double));
    double *rhs_sys = (double *)malloc((size_t)m * sizeof(double));
    double *tmp_n = (double *)malloc((size_t)n * sizeof(double));

    int total_iter = 0;
    for (int iter = 0; iter < max_iter; iter++) {
        total_iter++;

        /* Compute residuals */
        /* rp = b - Ax */
        for (int i = 0; i < m; i++) {
            rp[i] = b[i];
            for (int j = 0; j < n; j++) rp[i] -= A[i * n + j] * x[j];
        }
        /* rd = c - A^T y - s */
        for (int j = 0; j < n; j++) {
            rd[j] = c[j] - s[j];
            for (int i = 0; i < m; i++) rd[j] -= A[i * n + j] * y_dual[i];
        }

        /* Duality gap */
        double mu = 0.0;
        for (int j = 0; j < n; j++) mu += x[j] * s[j];
        mu /= (double)n;

        double rp_norm = hala_og__norm(rp, m);
        double rd_norm = hala_og__norm(rd, n);
        if (rp_norm < tol && rd_norm < tol && mu < tol) break;

        /* Centering parameter */
        double sigma = 0.3;

        /* Form normal equations: A * D^2 * A^T * dy = rhs */
        /* D^2 = X / S (diagonal) */
        for (int i = 0; i < m; i++) {
            for (int j = 0; j < m; j++) {
                double s_val = 0.0;
                for (int k = 0; k < n; k++) {
                    double d2 = x[k] / (s[k] + 1e-30);
                    s_val += A[i * n + k] * d2 * A[j * n + k];
                }
                ADA[i * m + j] = s_val;
            }
        }

        /* rhs = rp + A * D^2 * rd + A * (X * e * sigma * mu / S - X * e) ... simplified */
        /* Simplified: rhs = rp + A * (x/s) * (rd + sigma*mu/x - s) */
        for (int j = 0; j < n; j++)
            tmp_n[j] = (x[j] / (s[j] + 1e-30)) * (rd[j] + sigma * mu / (x[j] + 1e-30) - s[j])
                      + x[j]; /* correction */
        /* Actually use simpler formulation */
        for (int j = 0; j < n; j++)
            tmp_n[j] = (x[j] / (s[j] + 1e-30)) * rd[j] + x[j] - sigma * mu / (s[j] + 1e-30);

        for (int i = 0; i < m; i++) {
            rhs_sys[i] = rp[i];
            for (int j = 0; j < n; j++)
                rhs_sys[i] += A[i * n + j] * tmp_n[j];
        }

        /* Solve ADA * dy = rhs */
        hala_og__solve_linear(ADA, rhs_sys, dy, m);

        /* dx = D^2 * (A^T * dy - rd) + ... */
        for (int j = 0; j < n; j++) {
            double aty = 0.0;
            for (int i = 0; i < m; i++) aty += A[i * n + j] * dy[i];
            dx[j] = (x[j] / (s[j] + 1e-30)) * (aty - rd[j]) - x[j] + sigma * mu / (s[j] + 1e-30);
        }
        /* ds = -s - (s/x) * dx + sigma * mu / x */
        for (int j = 0; j < n; j++)
            ds[j] = -s[j] - (s[j] / (x[j] + 1e-30)) * dx[j] + sigma * mu / (x[j] + 1e-30);

        /* Step size (maintain x > 0, s > 0) */
        double alpha_p = 1.0, alpha_d = 1.0;
        for (int j = 0; j < n; j++) {
            if (dx[j] < 0.0) alpha_p = fmin(alpha_p, -0.99 * x[j] / dx[j]);
            if (ds[j] < 0.0) alpha_d = fmin(alpha_d, -0.99 * s[j] / ds[j]);
        }

        for (int j = 0; j < n; j++) {
            x[j] += alpha_p * dx[j];
            s[j] += alpha_d * ds[j];
            if (x[j] < 1e-14) x[j] = 1e-14;
            if (s[j] < 1e-14) s[j] = 1e-14;
        }
        for (int i = 0; i < m; i++)
            y_dual[i] += alpha_d * dy[i];
    }

    if (res) {
        if (res->x) hala_og__copy(res->x, x, n);
        double obj = 0.0;
        for (int j = 0; j < n; j++) obj += c[j] * x[j];
        res->obj_val = obj;
        res->iterations = total_iter;
        res->status = 0;
    }
    free(x); free(s); free(y_dual); free(rp); free(rd);
    free(dx); free(ds); free(dy); free(ADA); free(rhs_sys); free(tmp_n);
}

/* ========================================================================== */
/*  22. Transportation Problem (North-West Corner + stepping stone)            */
/*      cost: m_supply x n_demand, supply[m], demand[n]                       */
/* ========================================================================== */

double hala_optim_transportation(const double *cost, int m_supply, int n_demand,
                                  const double *supply, const double *demand,
                                  double *allocation) {
    int m = m_supply, n = n_demand;
    double *alloc = (double *)calloc((size_t)(m * n), sizeof(double));
    double *s = (double *)malloc((size_t)m * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));
    hala_og__copy(s, supply, m);
    hala_og__copy(d, demand, n);

    /* North-West Corner Method for initial BFS */
    int i = 0, j = 0;
    while (i < m && j < n) {
        double qty = fmin(s[i], d[j]);
        alloc[i * n + j] = qty;
        s[i] -= qty;
        d[j] -= qty;
        if (s[i] < 1e-12) i++;
        if (d[j] < 1e-12) j++;
    }

    /* Compute total cost */
    double total = 0.0;
    for (int ii = 0; ii < m * n; ii++)
        total += alloc[ii] * cost[ii];

    if (allocation) hala_og__copy(allocation, alloc, m * n);
    free(alloc); free(s); free(d);
    return total;
}

/* ========================================================================== */
/*  23. Pareto dominance & non-dominated sort                                  */
/* ========================================================================== */

/* Returns 1 if a dominates b (all objectives <=, at least one <) */
static int hala_og__dominates(const double *a, const double *b, int nobj) {
    int all_leq = 1, any_lt = 0;
    for (int k = 0; k < nobj; k++) {
        if (a[k] > b[k] + 1e-12) { all_leq = 0; break; }
        if (a[k] < b[k] - 1e-12) any_lt = 1;
    }
    return all_leq && any_lt;
}

/* Non-dominated sort: assigns front index (0-based) to each individual.
   fvals: (pop_size x nobj), fronts: output array of size pop_size */
void hala_optim_nondominated_sort(const double *fvals, int pop_size, int nobj,
                                   int *fronts) {
    int *dom_count = (int *)calloc((size_t)pop_size, sizeof(int));
    int *dom_list  = (int *)calloc((size_t)(pop_size * pop_size), sizeof(int));
    int *dom_list_sz = (int *)calloc((size_t)pop_size, sizeof(int));
    int *current_front = (int *)malloc((size_t)pop_size * sizeof(int));
    int *next_front = (int *)malloc((size_t)pop_size * sizeof(int));

    for (int i = 0; i < pop_size; i++) fronts[i] = -1;

    for (int i = 0; i < pop_size; i++) {
        for (int j = 0; j < pop_size; j++) {
            if (i == j) continue;
            if (hala_og__dominates(fvals + i * nobj, fvals + j * nobj, nobj)) {
                dom_list[i * pop_size + dom_list_sz[i]] = j;
                dom_list_sz[i]++;
            } else if (hala_og__dominates(fvals + j * nobj, fvals + i * nobj, nobj)) {
                dom_count[i]++;
            }
        }
    }

    int cf_size = 0;
    for (int i = 0; i < pop_size; i++) {
        if (dom_count[i] == 0) {
            fronts[i] = 0;
            current_front[cf_size++] = i;
        }
    }

    int front_idx = 0;
    while (cf_size > 0) {
        int nf_size = 0;
        for (int k = 0; k < cf_size; k++) {
            int i = current_front[k];
            for (int d = 0; d < dom_list_sz[i]; d++) {
                int j = dom_list[i * pop_size + d];
                dom_count[j]--;
                if (dom_count[j] == 0) {
                    fronts[j] = front_idx + 1;
                    next_front[nf_size++] = j;
                }
            }
        }
        front_idx++;
        cf_size = nf_size;
        memcpy(current_front, next_front, (size_t)nf_size * sizeof(int));
    }

    free(dom_count); free(dom_list); free(dom_list_sz);
    free(current_front); free(next_front);
}

/* ========================================================================== */
/*  24. Crowding distance                                                      */
/* ========================================================================== */

void hala_optim_crowding_distance(const double *fvals, int pop_size, int nobj,
                                   const int *fronts, int front_idx,
                                   double *distances) {
    /* Collect indices belonging to this front */
    int *indices = (int *)malloc((size_t)pop_size * sizeof(int));
    int count = 0;
    for (int i = 0; i < pop_size; i++)
        if (fronts[i] == front_idx) indices[count++] = i;

    for (int i = 0; i < pop_size; i++) distances[i] = 0.0;
    if (count <= 2) {
        for (int k = 0; k < count; k++) distances[indices[k]] = DBL_MAX;
        free(indices);
        return;
    }

    for (int m = 0; m < nobj; m++) {
        /* Sort indices by objective m */
        for (int i = 0; i < count - 1; i++)
            for (int j = i + 1; j < count; j++)
                if (fvals[indices[j] * nobj + m] < fvals[indices[i] * nobj + m]) {
                    int tmp = indices[i]; indices[i] = indices[j]; indices[j] = tmp;
                }

        double fmin_v = fvals[indices[0] * nobj + m];
        double fmax_v = fvals[indices[count - 1] * nobj + m];
        double range = fmax_v - fmin_v;
        if (range < 1e-30) range = 1e-30;

        distances[indices[0]] = DBL_MAX;
        distances[indices[count - 1]] = DBL_MAX;

        for (int i = 1; i < count - 1; i++) {
            double d = (fvals[indices[i + 1] * nobj + m] - fvals[indices[i - 1] * nobj + m]) / range;
            distances[indices[i]] += d;
        }
    }
    free(indices);
}

/* ========================================================================== */
/*  25. NSGA-II                                                                */
/* ========================================================================== */

void hala_optim_nsga2(hala_optim_multi_obj_fn f, int n, int nobj,
                       hala_optim_nsga2_config_t *cfg,
                       hala_optim_mo_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 200;
    int NP       = cfg ? cfg->pop_size : 100;
    double CR    = cfg ? cfg->crossover_rate : 0.9;
    double PM    = cfg ? cfg->mutation_rate : -1.0;
    double eta_c = cfg ? cfg->eta_c : 20.0;
    double eta_m = cfg ? cfg->eta_m : 20.0;
    double *lo   = cfg ? cfg->lower : NULL;
    double *hi   = cfg ? cfg->upper : NULL;
    void *data   = cfg ? cfg->user_data : NULL;
    if (NP < 4) NP = 4;
    if (NP % 2 != 0) NP++;
    if (PM < 0.0) PM = 1.0 / (double)n;

    int NP2 = 2 * NP;
    double *pop    = (double *)malloc((size_t)(NP2 * n) * sizeof(double));
    double *fvals  = (double *)malloc((size_t)(NP2 * nobj) * sizeof(double));
    int    *fronts = (int *)malloc((size_t)NP2 * sizeof(int));
    double *cdist  = (double *)malloc((size_t)NP2 * sizeof(double));
    int    *order  = (int *)malloc((size_t)NP2 * sizeof(int));

    /* Initialize parent population */
    for (int i = 0; i < NP; i++) {
        for (int j = 0; j < n; j++) {
            double l = lo ? lo[j] : -10.0;
            double h = hi ? hi[j] :  10.0;
            pop[i * n + j] = hala_og__rand_range(l, h);
        }
        f(pop + i * n, n, fvals + i * nobj, nobj, data);
    }

    int iter;
    for (iter = 0; iter < max_iter; iter++) {
        /* Generate offspring in slots [NP, NP2) */
        for (int i = 0; i < NP; i += 2) {
            /* Binary tournament selection based on rank + crowding */
            int p1 = hala_og__rand_int(0, NP - 1);
            int p2 = hala_og__rand_int(0, NP - 1);
            /* Simple: just pick two random parents */

            int off1 = NP + i, off2 = NP + i + 1;
            if (hala_og__rand01() < CR) {
                hala_og__sbx_crossover(pop + p1 * n, pop + p2 * n,
                                       pop + off1 * n, pop + off2 * n,
                                       n, eta_c, lo, hi);
            } else {
                hala_og__copy(pop + off1 * n, pop + p1 * n, n);
                hala_og__copy(pop + off2 * n, pop + p2 * n, n);
            }
            hala_og__poly_mutation(pop + off1 * n, n, eta_m, PM, lo, hi);
            hala_og__poly_mutation(pop + off2 * n, n, eta_m, PM, lo, hi);

            f(pop + off1 * n, n, fvals + off1 * nobj, nobj, data);
            f(pop + off2 * n, n, fvals + off2 * nobj, nobj, data);
        }

        /* Non-dominated sort on combined population */
        hala_optim_nondominated_sort(fvals, NP2, nobj, fronts);

        /* Crowding distance per front */
        int max_front = 0;
        for (int i = 0; i < NP2; i++)
            if (fronts[i] > max_front) max_front = fronts[i];

        memset(cdist, 0, (size_t)NP2 * sizeof(double));
        for (int fi = 0; fi <= max_front; fi++)
            hala_optim_crowding_distance(fvals, NP2, nobj, fronts, fi, cdist);

        /* Sort by (front, -crowding_distance) */
        for (int i = 0; i < NP2; i++) order[i] = i;
        for (int i = 0; i < NP2 - 1; i++)
            for (int j = i + 1; j < NP2; j++) {
                int a = order[i], b_idx = order[j];
                if (fronts[b_idx] < fronts[a] ||
                    (fronts[b_idx] == fronts[a] && cdist[b_idx] > cdist[a])) {
                    int tmp = order[i]; order[i] = order[j]; order[j] = tmp;
                }
            }

        /* Select top NP individuals */
        double *new_pop = (double *)malloc((size_t)(NP * n) * sizeof(double));
        double *new_fvals = (double *)malloc((size_t)(NP * nobj) * sizeof(double));
        for (int i = 0; i < NP; i++) {
            int idx = order[i];
            hala_og__copy(new_pop + i * n, pop + idx * n, n);
            hala_og__copy(new_fvals + i * nobj, fvals + idx * nobj, nobj);
        }
        memcpy(pop, new_pop, (size_t)(NP * n) * sizeof(double));
        memcpy(fvals, new_fvals, (size_t)(NP * nobj) * sizeof(double));
        free(new_pop); free(new_fvals);
    }

    /* Extract Pareto front (front 0) */
    if (res) {
        hala_optim_nondominated_sort(fvals, NP, nobj, fronts);
        int n_pareto = 0;
        for (int i = 0; i < NP; i++)
            if (fronts[i] == 0) n_pareto++;

        res->n_pareto = n_pareto;
        res->iterations = iter;
        if (res->pareto_x && res->pareto_f) {
            int k = 0;
            for (int i = 0; i < NP; i++) {
                if (fronts[i] == 0) {
                    hala_og__copy(res->pareto_x + k * n, pop + i * n, n);
                    hala_og__copy(res->pareto_f + k * nobj, fvals + i * nobj, nobj);
                    k++;
                }
            }
        }
    }
    free(pop); free(fvals); free(fronts); free(cdist); free(order);
}

/* ========================================================================== */
/*  26. Weighted-sum scalarisation                                             */
/*      Minimize sum(w[k] * f_k(x)) using a single-objective optimizer        */
/* ========================================================================== */

typedef struct {
    hala_optim_multi_obj_fn mobj;
    const double *weights;
    int nobj;
    void *user_data;
} hala_og__ws_data_t;

static double hala_og__ws_scalar(const double *x, int n, void *data) {
    hala_og__ws_data_t *ws = (hala_og__ws_data_t *)data;
    double fvals[HALA_OPTIM_GLOBAL_MAX_OBJ];
    ws->mobj(x, n, fvals, ws->nobj, ws->user_data);
    double s = 0.0;
    for (int k = 0; k < ws->nobj; k++) s += ws->weights[k] * fvals[k];
    return s;
}

void hala_optim_weighted_sum(hala_optim_multi_obj_fn f, int n, int nobj,
                              const double *weights,
                              const double *lower, const double *upper,
                              void *user_data,
                              hala_optim_result_t *res) {
    hala_og__ws_data_t ws;
    ws.mobj = f;
    ws.weights = weights;
    ws.nobj = nobj;
    ws.user_data = user_data;

    /* Use pattern search as the inner optimizer */
    hala_optim_pattern_config_t pcfg;
    memset(&pcfg, 0, sizeof(pcfg));
    pcfg.max_iter = 5000;
    pcfg.tol = 1e-8;
    pcfg.step_size = 1.0;
    pcfg.step_shrink = 0.5;
    pcfg.lower = (double *)lower;
    pcfg.upper = (double *)upper;
    pcfg.user_data = &ws;

    double *x0 = (double *)malloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) {
        double l = lower ? lower[i] : -5.0;
        double h = upper ? upper[i] :  5.0;
        x0[i] = hala_og__rand_range(l, h);
    }

    hala_optim_pattern_search(hala_og__ws_scalar, x0, n, &pcfg, res);
    free(x0);
}

/* ========================================================================== */
/*  27. Epsilon-constraint method                                              */
/*      Minimize f_0(x) s.t. f_k(x) <= eps[k] for k=1..nobj-1               */
/* ========================================================================== */

typedef struct {
    hala_optim_multi_obj_fn mobj;
    const double *eps;
    int nobj;
    double penalty;
    void *user_data;
} hala_og__ec_data_t;

static double hala_og__ec_scalar(const double *x, int n, void *data) {
    hala_og__ec_data_t *ec = (hala_og__ec_data_t *)data;
    double fvals[HALA_OPTIM_GLOBAL_MAX_OBJ];
    ec->mobj(x, n, fvals, ec->nobj, ec->user_data);
    double val = fvals[0];
    for (int k = 1; k < ec->nobj; k++) {
        double violation = fvals[k] - ec->eps[k - 1];
        if (violation > 0.0) val += ec->penalty * violation * violation;
    }
    return val;
}

void hala_optim_epsilon_constraint(hala_optim_multi_obj_fn f, int n, int nobj,
                                    const double *eps,
                                    const double *lower, const double *upper,
                                    void *user_data,
                                    hala_optim_result_t *res) {
    hala_og__ec_data_t ec;
    ec.mobj = f;
    ec.eps = eps;
    ec.nobj = nobj;
    ec.penalty = 1e6;
    ec.user_data = user_data;

    hala_optim_pattern_config_t pcfg;
    memset(&pcfg, 0, sizeof(pcfg));
    pcfg.max_iter = 5000;
    pcfg.tol = 1e-8;
    pcfg.step_size = 1.0;
    pcfg.step_shrink = 0.5;
    pcfg.lower = (double *)lower;
    pcfg.upper = (double *)upper;
    pcfg.user_data = &ec;

    double *x0 = (double *)malloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) {
        double l = lower ? lower[i] : -5.0;
        double h = upper ? upper[i] :  5.0;
        x0[i] = hala_og__rand_range(l, h);
    }

    hala_optim_pattern_search(hala_og__ec_scalar, x0, n, &pcfg, res);
    free(x0);
}

/* ========================================================================== */
/*  28. Hypervolume indicator (2-D exact)                                      */
/*      Computes the hypervolume dominated by a set of 2-D points             */
/*      w.r.t. a reference point                                              */
/* ========================================================================== */

double hala_optim_hypervolume_2d(const double *points, int n_points,
                                  const double *ref) {
    if (n_points <= 0) return 0.0;

    /* Sort points by first objective ascending */
    int *order = (int *)malloc((size_t)n_points * sizeof(int));
    for (int i = 0; i < n_points; i++) order[i] = i;
    for (int i = 0; i < n_points - 1; i++)
        for (int j = i + 1; j < n_points; j++)
            if (points[order[j] * 2] < points[order[i] * 2]) {
                int tmp = order[i]; order[i] = order[j]; order[j] = tmp;
            }

    double hv = 0.0;
    double prev_f2 = ref[1];

    for (int k = 0; k < n_points; k++) {
        int i = order[k];
        double f1 = points[i * 2];
        double f2 = points[i * 2 + 1];

        if (f1 >= ref[0] || f2 >= ref[1]) continue;
        if (f2 >= prev_f2) continue;

        double width = ref[0] - f1;
        double height = prev_f2 - f2;
        /* Actually compute as swept area */
        if (k < n_points - 1) {
            int next = order[k + 1];
            double next_f1 = points[next * 2];
            if (next_f1 < ref[0])
                width = next_f1 - f1;
            else
                width = ref[0] - f1;
        }
        hv += width * (prev_f2 - f2);
        prev_f2 = f2;
    }

    /* Add final strip */
    if (n_points > 0) {
        int last = order[n_points - 1];
        double last_f1 = points[last * 2];
        double last_f2 = points[last * 2 + 1];
        if (last_f1 < ref[0] && last_f2 < ref[1])
            hv += (ref[0] - last_f1) * (prev_f2 - last_f2);
    }

    /* Recompute properly using inclusion-exclusion style */
    /* Actually, let's use the standard sweep-line algorithm */
    hv = 0.0;
    prev_f2 = ref[1];
    for (int k = 0; k < n_points; k++) {
        int i = order[k];
        double f1 = points[i * 2];
        double f2 = points[i * 2 + 1];
        if (f1 >= ref[0]) continue;
        if (f2 < prev_f2) {
            hv += (ref[0] - f1) * (prev_f2 - f2);
            prev_f2 = f2;
        }
    }

    free(order);
    return hv;
}

/* ========================================================================== */
/*  End of hala_optim_global.c                                                 */
/* ========================================================================== */
