/**
 * hala_matfunc.h - Matrix functions and operator calculus
 *
 * Frozen objects: matrix function request record, spectral decomposition cache,
 * operator approximation log, error evidence packet.
 */
#pragma once
#ifndef HALA_MATFUNC_H
#define HALA_MATFUNC_H

#include "hala_platform.h"
#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Constraints ────────────────────────────────────────────────── */
#define HALA_MATFUNC_SMALL_N      8   /* direct path threshold (no malloc) */
#define HALA_MATFUNC_PADE_ORDER  13   /* Pade approximant order for expm   */

/* ── Request / evidence types ───────────────────────────────────── */

/** Matrix function request record (frozen object). */
typedef struct {
    const hala_array_t* A;      /* Input matrix                  */
    int32_t             func;   /* HALA_MFUNC_* tag              */
    double              param;  /* Extra parameter (e.g. power p) */
    int32_t             flags;  /* Reserved                       */
} hala_matfunc_req_t;

#define HALA_MFUNC_EXP   0
#define HALA_MFUNC_LOG   1
#define HALA_MFUNC_SQRT  2
#define HALA_MFUNC_POW   3
#define HALA_MFUNC_SIN   4
#define HALA_MFUNC_COS   5

/** Error evidence packet returned alongside results. */
typedef struct {
    double  frobenius_residual;  /* ||f(A)*A - A*f(A)|| / ||A||  */
    double  spectral_norm_est;   /* Estimated spectral norm of result */
    int32_t scaling_squarings;   /* Squarings used in expm scaling    */
    int32_t pade_order;          /* Actual Pade order used            */
} hala_matfunc_evidence_t;

/** Combined result: matrix + evidence. */
typedef struct {
    hala_array_t*          result;
    hala_matfunc_evidence_t evidence;
    int32_t                 status;  /* 0 = ok */
} hala_matfunc_result_t;

/* ── Matrix exponential ─────────────────────────────────────────── */

/** expm(A) via Pade approximation + scaling-and-squaring.
 *  For n <= HALA_MATFUNC_SMALL_N uses stack-allocated fixed arrays. */
HALA_EXPORT hala_matfunc_result_t hala_expm(const hala_array_t* A);

/** expm for small dense matrix stored in row-major flat array (n <= 8). */
HALA_EXPORT int hala_expm_small(const double* A, int n, double* out);

/* ── Matrix logarithm ───────────────────────────────────────────── */

/** logm(A) — principal matrix logarithm via inverse scaling-squaring + Pade. */
HALA_EXPORT hala_matfunc_result_t hala_logm(const hala_array_t* A);

/* ── Matrix square root ─────────────────────────────────────────── */

/** sqrtm(A) — principal square root via Schur decomposition. */
HALA_EXPORT hala_matfunc_result_t hala_sqrtm(const hala_array_t* A);

/* ── Matrix power ───────────────────────────────────────────────── */

/** powm(A, p) — A^p for real scalar p via expm(p * logm(A)). */
HALA_EXPORT hala_matfunc_result_t hala_powm(const hala_array_t* A, double p);

/* ── Matrix trigonometric functions ─────────────────────────────── */

/** sinm(A) — matrix sine via expm identity: sin(A) = (e^{iA} - e^{-iA})/(2i). */
HALA_EXPORT hala_matfunc_result_t hala_sinm(const hala_array_t* A);

/** cosm(A) — matrix cosine. */
HALA_EXPORT hala_matfunc_result_t hala_cosm(const hala_array_t* A);

/* ── Norms ──────────────────────────────────────────────────────── */

/** Frobenius norm: sqrt(sum |a_ij|^2). */
HALA_EXPORT double hala_norm_frobenius(const hala_array_t* A);

/** Spectral norm estimate (largest singular value) via power iteration. */
HALA_EXPORT double hala_norm_spectral(const hala_array_t* A, int max_iter, double tol);

/* ── Generic dispatch ───────────────────────────────────────────── */

/** Dispatch via request record. */
HALA_EXPORT hala_matfunc_result_t hala_matfunc(const hala_matfunc_req_t* req);

HALA_EXPORT void hala_matfunc_result_free(hala_matfunc_result_t* r);

#ifdef __cplusplus
}
#endif

#endif /* HALA_MATFUNC_H */
