/**
 * hala_constants.h - Numerical constants and standard tables
 *
 * Frozen objects: constant registry, source annotation archive,
 * version signature, precision release note.
 */
#pragma once
#ifndef HALA_CONSTANTS_H
#define HALA_CONSTANTS_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── DoubleDouble: unevaluated sum hi + lo for ~31 decimal digits ── */

typedef struct {
    double hi;
    double lo;
} hala_dd_t;

/* ── Mathematical constants (f64) ───────────────────────────────── */

#define HALA_PI            3.141592653589793238462643383279502884197
#define HALA_E             2.718281828459045235360287471352662497757
#define HALA_SQRT2         1.414213562373095048801688724209698078570
#define HALA_LN2           0.693147180559945309417232121458176568076
#define HALA_LN10          2.302585092994045684017991454684364207601
#define HALA_EULER_GAMMA   0.577215664901532860606512090082402431042
#define HALA_GOLDEN_RATIO  1.618033988749894848204586834365638117720
#define HALA_CATALAN       0.915965594177219015054603514932384110774

/* ── Physical constants (f64, SI units) ─────────────────────────── */

/** Speed of light in vacuum [m/s] — exact by SI 2019 */
#define HALA_C          299792458.0
/** Planck constant [J·s] — exact by SI 2019 */
#define HALA_H_PLANCK   6.62607015e-34
/** Reduced Planck constant [J·s] */
#define HALA_HBAR       1.054571817e-34
/** Boltzmann constant [J/K] — exact by SI 2019 */
#define HALA_K_B        1.380649e-23
/** Avogadro constant [1/mol] — exact by SI 2019 */
#define HALA_N_A        6.02214076e23
/** Elementary charge [C] — exact by SI 2019 */
#define HALA_E_CHARGE   1.602176634e-19
/** Vacuum permittivity [F/m] */
#define HALA_EPSILON_0  8.8541878128e-12
/** Vacuum permeability [H/m] */
#define HALA_MU_0       1.25663706212e-6
/** Gravitational constant [m³/(kg·s²)] */
#define HALA_G_GRAV     6.67430e-11
/** Standard gravity [m/s²] — exact */
#define HALA_G_STD      9.80665

/* ── DoubleDouble precision accessors ───────────────────────────── */

HALA_EXPORT hala_dd_t hala_const_pi_dd(void);
HALA_EXPORT hala_dd_t hala_const_e_dd(void);
HALA_EXPORT hala_dd_t hala_const_sqrt2_dd(void);
HALA_EXPORT hala_dd_t hala_const_ln2_dd(void);
HALA_EXPORT hala_dd_t hala_const_ln10_dd(void);
HALA_EXPORT hala_dd_t hala_const_euler_gamma_dd(void);
HALA_EXPORT hala_dd_t hala_const_golden_ratio_dd(void);
HALA_EXPORT hala_dd_t hala_const_catalan_dd(void);

HALA_EXPORT hala_dd_t hala_const_c_dd(void);
HALA_EXPORT hala_dd_t hala_const_h_planck_dd(void);
HALA_EXPORT hala_dd_t hala_const_k_b_dd(void);
HALA_EXPORT hala_dd_t hala_const_n_a_dd(void);
HALA_EXPORT hala_dd_t hala_const_e_charge_dd(void);
HALA_EXPORT hala_dd_t hala_const_epsilon_0_dd(void);
HALA_EXPORT hala_dd_t hala_const_mu_0_dd(void);

/* ── Constant registry ──────────────────────────────────────────── */

/** Registry entry: name -> value + source + precision note. */
typedef struct {
    const char* name;       /* e.g. "pi", "c", "k_B"          */
    const char* symbol;     /* LaTeX-style symbol              */
    double      value_f64;
    hala_dd_t   value_dd;
    const char* unit;       /* SI unit string, "" if dimensionless */
    const char* source;     /* e.g. "CODATA 2018", "SI 2019"   */
    const char* precision;  /* e.g. "exact", "1e-10 rel"       */
} hala_const_entry_t;

/** Look up a constant by name. Returns NULL if not found. */
HALA_EXPORT const hala_const_entry_t* hala_const_lookup(const char* name);

/** Total number of registered constants. */
HALA_EXPORT int hala_const_count(void);

/** Get entry by index (0 .. hala_const_count()-1). */
HALA_EXPORT const hala_const_entry_t* hala_const_get(int index);

/* ── Registry metadata ──────────────────────────────────────────── */

/** Stable source archive note for the frozen constant registry. */
HALA_EXPORT const char* hala_const_source_archive(void);

/** Stable version signature for the frozen constant registry. */
HALA_EXPORT const char* hala_const_version_signature(void);

/** Precision publication note for f64 + double-double values. */
HALA_EXPORT const char* hala_const_precision_release_note(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_CONSTANTS_H */
