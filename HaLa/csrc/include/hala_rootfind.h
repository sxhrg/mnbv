/**
 * hala_rootfind.h - Root finding and zero-point analysis
 *
 * Topic 06: Root Finding & Zero-Point Analysis
 * Frozen objects: Root Candidate Set, Bracket Record,
 *                 Convergence History Card, Multiple Root Report
 *
 * C11, extern "C" wrapped, prefix: hala_rf_
 */
#pragma once
#ifndef HALA_ROOTFIND_H
#define HALA_ROOTFIND_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Solver status ──────────────────────────────────────────────── */
typedef enum {
    HALA_RF_CONVERGED     = 0,
    HALA_RF_MAX_ITER      = 1,
    HALA_RF_BRACKET_LOST  = 2,
    HALA_RF_DIVERGED      = 3,
    HALA_RF_SINGULAR      = 4
} hala_rf_status_t;

/* ── Convergence history entry ──────────────────────────────────── */
typedef struct {
    uint32_t iteration;
    double   x;
    double   fx;
    double   error_est;
    double   step_size;
} hala_rf_history_entry_t;

#define HALA_RF_MAX_HISTORY 256

/* ── Convergence history card ───────────────────────────────────── */
typedef struct {
    hala_rf_history_entry_t entries[HALA_RF_MAX_HISTORY];
    uint32_t         count;
    hala_rf_status_t status;
    double           final_x;
    double           final_fx;
    double           final_error;
    uint32_t         total_iterations;
    uint32_t         function_evals;
    double           convergence_rate;  /* estimated order */
} hala_rf_convergence_card_t;

/* ── Bracket record ─────────────────────────────────────────────── */
typedef struct {
    double  a;       /* left endpoint */
    double  b;       /* right endpoint */
    double  fa;      /* f(a) */
    double  fb;      /* f(b) */
    int32_t valid;   /* 1 if fa*fb < 0 */
} hala_rf_bracket_t;

/* ── Root candidate ─────────────────────────────────────────────── */
typedef struct {
    double   x;
    double   fx;
    double   error_bound;
    int32_t  multiplicity;   /* estimated multiplicity (1=simple) */
    int32_t  verified;       /* 1 if bracket-verified */
} hala_rf_root_t;

#define HALA_RF_MAX_ROOTS 64

/* ── Root candidate set ─────────────────────────────────────────── */
typedef struct {
    hala_rf_root_t roots[HALA_RF_MAX_ROOTS];
    uint32_t       count;
} hala_rf_root_set_t;

/* ── Multiple root report ───────────────────────────────────────── */
typedef struct {
    double   x;
    int32_t  multiplicity;
    double   f_at_root;
    double   df_at_root;
    double   d2f_at_root;
    int32_t  confirmed;
} hala_rf_multiplicity_report_t;

/* ── Solver options ─────────────────────────────────────────────── */
typedef struct {
    double   tol_abs;        /* absolute tolerance on x */
    double   tol_rel;        /* relative tolerance on x */
    double   tol_f;          /* tolerance on |f(x)| */
    uint32_t max_iter;       /* maximum iterations */
    int32_t  record_history; /* 1 to record convergence history */
} hala_rf_options_t;

/* ── Function pointer types ─────────────────────────────────────── */
typedef double (*hala_rf_func_t)(double x, void* ctx);
typedef void   (*hala_rf_func_df_t)(double x, void* ctx, double* f, double* df);

/* ═══════════════════════════════════════════════════════════════════
 * API - Options
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_rf_options_default(hala_rf_options_t* opts);

/* ═══════════════════════════════════════════════════════════════════
 * API - Bracketing methods
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_rf_bisection(hala_rf_func_t f, void* ctx,
                                             double a, double b,
                                             const hala_rf_options_t* opts,
                                             hala_rf_convergence_card_t* card);

HALA_EXPORT hala_status_t hala_rf_brent(hala_rf_func_t f, void* ctx,
                                         double a, double b,
                                         const hala_rf_options_t* opts,
                                         hala_rf_convergence_card_t* card);

HALA_EXPORT hala_status_t hala_rf_illinois(hala_rf_func_t f, void* ctx,
                                            double a, double b,
                                            const hala_rf_options_t* opts,
                                            hala_rf_convergence_card_t* card);

HALA_EXPORT hala_status_t hala_rf_ridder(hala_rf_func_t f, void* ctx,
                                          double a, double b,
                                          const hala_rf_options_t* opts,
                                          hala_rf_convergence_card_t* card);

/* ═══════════════════════════════════════════════════════════════════
 * API - Open methods (require initial guess)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_rf_newton(hala_rf_func_df_t fdf, void* ctx,
                                          double x0,
                                          const hala_rf_options_t* opts,
                                          hala_rf_convergence_card_t* card);

HALA_EXPORT hala_status_t hala_rf_secant(hala_rf_func_t f, void* ctx,
                                          double x0, double x1,
                                          const hala_rf_options_t* opts,
                                          hala_rf_convergence_card_t* card);

HALA_EXPORT hala_status_t hala_rf_halley(hala_rf_func_t f, void* ctx,
                                          double x0,
                                          const hala_rf_options_t* opts,
                                          hala_rf_convergence_card_t* card);

/* ═══════════════════════════════════════════════════════════════════
 * API - Bracket utilities
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_rf_bracket_find(hala_rf_func_t f, void* ctx,
                                                double x0, double step,
                                                uint32_t max_expand,
                                                hala_rf_bracket_t* out);

HALA_EXPORT hala_status_t hala_rf_bracket_subdivide(hala_rf_func_t f, void* ctx,
                                                      double a, double b,
                                                      uint32_t n_sub,
                                                      hala_rf_bracket_t* brackets,
                                                      uint32_t* count);

/* ═══════════════════════════════════════════════════════════════════
 * API - Multiplicity detection
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_rf_detect_multiplicity(hala_rf_func_t f, void* ctx,
                                                        double x_root,
                                                        hala_rf_multiplicity_report_t* out);

/* ═══════════════════════════════════════════════════════════════════
 * API - Polynomial roots (companion matrix eigenvalue method)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_rf_poly_roots(const double* coeffs, int32_t degree,
                                               double* roots_re, double* roots_im,
                                               int32_t* n_roots);

/* ═══════════════════════════════════════════════════════════════════
 * API - Root set management
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_rf_root_set_init(hala_rf_root_set_t* set);
HALA_EXPORT hala_status_t hala_rf_root_set_add(hala_rf_root_set_t* set,
                                                 double x, double fx,
                                                 double error_bound,
                                                 int32_t multiplicity);
HALA_EXPORT hala_status_t hala_rf_root_set_sort(hala_rf_root_set_t* set);
HALA_EXPORT hala_status_t hala_rf_root_set_dedup(hala_rf_root_set_t* set,
                                                   double tol);

/* ═══════════════════════════════════════════════════════════════════
 * API - Convergence rate estimation
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_rf_estimate_convergence_rate(
    const hala_rf_convergence_card_t* card);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ROOTFIND_H */
