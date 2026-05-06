/**
 * hala_numcore.h - Numeric & Special Function Core Governance
 *
 * Document: HaLa-PLAN-02, Topic 06
 * Frozen assets: function family registry, error estimate package,
 *                precision fallback rules, domain specification,
 *                reference result table.
 *
 * Special functions, basic constants, approximation, multi-precision
 * entry points and error interpretation MUST align with direction 03.
 * No direction may privately solidify a second set of special function
 * implementations or a second error calibration standard.
 *
 * Upstream: scalar family, containers, runtime
 * Downstream: directions 03,04,05,07,08,09,10,16,17,18,27
 */
#ifndef HALA_NUMCORE_H
#define HALA_NUMCORE_H

#include "hala_platform.h"
#include "hala_scalar.h"
#include "hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Function Family Registry
 *
 *  Every special/numeric function is registered with metadata:
 *  name, domain, precision support, error bounds.
 * ════════════════════════════════════════════════════════════════════ */

/** Function family categories. */
typedef enum {
    HALA_FUNC_FAM_ELEMENTARY  = 0,  /**< exp, log, sin, cos, etc.      */
    HALA_FUNC_FAM_GAMMA       = 1,  /**< gamma, lgamma, digamma, beta  */
    HALA_FUNC_FAM_ERROR       = 2,  /**< erf, erfc, erfinv             */
    HALA_FUNC_FAM_BESSEL      = 3,  /**< J, Y, I, K Bessel functions   */
    HALA_FUNC_FAM_ELLIPTIC    = 4,  /**< ellipK, ellipE, ellipPi       */
    HALA_FUNC_FAM_HYPERGEOM   = 5,  /**< 1F1, 2F1, pFq                */
    HALA_FUNC_FAM_AIRY        = 6,  /**< Ai, Bi                        */
    HALA_FUNC_FAM_ZETA        = 7,  /**< Riemann zeta, Hurwitz zeta    */
    HALA_FUNC_FAM_ORTHOPOLY   = 8,  /**< Legendre, Chebyshev, Hermite  */
    HALA_FUNC_FAM_COMBINAT    = 9,  /**< factorial, binomial, Stirling */
    HALA_FUNC_FAM_INTEGRAL    = 10, /**< Quadrature, cubature          */
    HALA_FUNC_FAM_ROOTFIND    = 11, /**< Bisection, Brent, Newton      */
    HALA_FUNC_FAM_INTERP      = 12, /**< Spline, Lagrange, PCHIP       */
    HALA_FUNC_FAM_DIFF        = 13, /**< Numerical differentiation     */
    HALA_FUNC_FAM_POLY        = 14, /**< Polynomial operations         */
    HALA_FUNC_FAM_CONSTANT    = 15, /**< Mathematical constants        */
    HALA_FUNC_FAM_COUNT       = 16,
} hala_func_family_t;

/** Precision support flags. */
#define HALA_PREC_F32    (1u << 0)
#define HALA_PREC_F64    (1u << 1)
#define HALA_PREC_F128   (1u << 2)
#define HALA_PREC_C64    (1u << 3)
#define HALA_PREC_C128   (1u << 4)

/** Function registry entry. */
typedef struct {
    const char*         name;           /**< Canonical name               */
    hala_func_family_t  family;
    uint32_t            precision_mask; /**< HALA_PREC_* bitmask          */
    double              max_ulp_f32;    /**< Max ULP error in f32         */
    double              max_ulp_f64;    /**< Max ULP error in f64         */
    const char*         domain_desc;    /**< Domain description string    */
    const char*         notes;          /**< Implementation notes         */
} hala_func_entry_t;

/** Get the function registry. Returns array of entries. */
HALA_EXPORT const hala_func_entry_t* hala_func_registry(int* count);

/** Look up a function by name. Returns NULL if not found. */
HALA_EXPORT const hala_func_entry_t* hala_func_lookup(const char* name);

/** Get family name string. */
HALA_EXPORT const char* hala_func_family_name(hala_func_family_t family);

/* ════════════════════════════════════════════════════════════════════
 *  2. Error Estimate Package
 *
 *  Every numeric computation can return an error estimate alongside
 *  the result.  This is the unified format.
 * ════════════════════════════════════════════════════════════════════ */

/** Error estimate types. */
typedef enum {
    HALA_ERR_EST_NONE       = 0,  /**< No estimate available           */
    HALA_ERR_EST_ABSOLUTE   = 1,  /**< Absolute error bound            */
    HALA_ERR_EST_RELATIVE   = 2,  /**< Relative error bound            */
    HALA_ERR_EST_ULP        = 3,  /**< Error in ULPs                   */
    HALA_ERR_EST_INTERVAL   = 4,  /**< Interval enclosure [lo, hi]     */
} hala_err_est_type_t;

/** Error estimate package. */
typedef struct {
    hala_err_est_type_t type;
    double              value;      /**< Error bound value              */
    double              lo;         /**< Interval lower (if type=INTERVAL) */
    double              hi;         /**< Interval upper (if type=INTERVAL) */
    int32_t             reliable;   /**< 1 if estimate is trustworthy   */
    int32_t             eval_count; /**< Function evaluations used      */
} hala_err_estimate_t;

/** Create a "no estimate" package. */
HALA_EXPORT hala_err_estimate_t hala_err_est_none(void);

/** Create an absolute error estimate. */
HALA_EXPORT hala_err_estimate_t hala_err_est_absolute(double abs_err);

/** Create a relative error estimate. */
HALA_EXPORT hala_err_estimate_t hala_err_est_relative(double rel_err);

/** Create a ULP error estimate. */
HALA_EXPORT hala_err_estimate_t hala_err_est_ulp(double ulps);

/** Compute ULP distance between two doubles. */
HALA_EXPORT double hala_ulp_distance(double a, double b);

/** Compute machine epsilon for a scalar type. */
HALA_EXPORT double hala_machine_epsilon(hala_scalar_type_t type);

/* ════════════════════════════════════════════════════════════════════
 *  3. Precision Fallback Rules
 *
 *  When a function is not available in the requested precision,
 *  the fallback system determines what to do.
 * ════════════════════════════════════════════════════════════════════ */

/** Fallback strategy. */
typedef enum {
    HALA_FALLBACK_PROMOTE   = 0,  /**< Compute in higher precision     */
    HALA_FALLBACK_DEMOTE    = 1,  /**< Compute in lower, cast back     */
    HALA_FALLBACK_ERROR     = 2,  /**< Return error, don't compute     */
    HALA_FALLBACK_SOFTWARE  = 3,  /**< Use software emulation          */
} hala_fallback_strategy_t;

/** Precision fallback rule. */
typedef struct {
    hala_scalar_type_t      requested;
    hala_scalar_type_t      actual;
    hala_fallback_strategy_t strategy;
    double                  max_error_ratio; /**< Acceptable error inflation */
} hala_precision_fallback_t;

/**
 * Determine the fallback for a function at a given precision.
 * Returns the actual precision to use and the strategy.
 */
HALA_EXPORT hala_precision_fallback_t hala_precision_resolve(
    const char*        func_name,
    hala_scalar_type_t requested);

/* ════════════════════════════════════════════════════════════════════
 *  4. Domain Specification
 *
 *  Each function has a well-defined domain.  Out-of-domain inputs
 *  produce NaN + a warning, not silent garbage.
 * ════════════════════════════════════════════════════════════════════ */

/** Domain constraint types. */
typedef enum {
    HALA_DOM_ALL_REAL     = 0,  /**< (-inf, +inf)                    */
    HALA_DOM_POSITIVE     = 1,  /**< (0, +inf)                       */
    HALA_DOM_NON_NEGATIVE = 2,  /**< [0, +inf)                       */
    HALA_DOM_UNIT         = 3,  /**< [0, 1]                          */
    HALA_DOM_OPEN_UNIT    = 4,  /**< (0, 1)                          */
    HALA_DOM_MINUS_ONE    = 5,  /**< [-1, 1]                         */
    HALA_DOM_CUSTOM       = 6,  /**< Custom bounds                   */
} hala_domain_type_t;

/** Domain specification. */
typedef struct {
    hala_domain_type_t type;
    double             lo;      /**< Lower bound (for CUSTOM)        */
    double             hi;      /**< Upper bound (for CUSTOM)        */
    bool               lo_open; /**< true if lower bound is open     */
    bool               hi_open; /**< true if upper bound is open     */
} hala_domain_spec_t;

/** Check if a value is in the specified domain. */
HALA_EXPORT bool hala_domain_check(
    const hala_domain_spec_t* spec,
    double                    value);

/** Check an array of values; returns count of out-of-domain values. */
HALA_EXPORT int64_t hala_domain_check_array(
    const hala_domain_spec_t* spec,
    const double*             values,
    int64_t                   count);

/** Get domain spec for a named function. */
HALA_EXPORT hala_domain_spec_t hala_func_domain(const char* func_name);

/* ════════════════════════════════════════════════════════════════════
 *  5. Reference Result Table
 *
 *  Golden reference values for validation and regression testing.
 *  Each entry: (function_name, input, expected_output, ulp_tolerance).
 * ════════════════════════════════════════════════════════════════════ */

/** Reference result entry. */
typedef struct {
    const char* func_name;
    double      input;
    double      expected;
    double      ulp_tol;        /**< Acceptable ULP deviation         */
} hala_ref_result_t;

/** Get the reference result table. Returns array of entries. */
HALA_EXPORT const hala_ref_result_t* hala_ref_results(int* count);

/**
 * Validate a function against its reference results.
 * Returns number of failures (0 = all pass).
 */
HALA_EXPORT int hala_ref_validate(
    const char* func_name,
    double (*func)(double));

/**
 * Validate all registered functions.
 * Prints results to stderr.  Returns total failure count.
 */
HALA_EXPORT int hala_ref_validate_all(void);

/* ════════════════════════════════════════════════════════════════════
 *  6. Mathematical Constants (high-precision)
 * ════════════════════════════════════════════════════════════════════ */

/** Pi and related constants. */
#define HALA_CONST_PI          3.14159265358979323846264338327950288
#define HALA_CONST_PI_2        1.57079632679489661923132169163975144
#define HALA_CONST_PI_4        0.78539816339744830961566084581987572
#define HALA_CONST_TAU         6.28318530717958647692528676655900577
#define HALA_CONST_1_PI        0.31830988618379067153776752674502872
#define HALA_CONST_2_PI        0.63661977236758134307553505349005745
#define HALA_CONST_SQRTPI      1.77245385090551602729816748334114518
#define HALA_CONST_2_SQRTPI    1.12837916709551257389615890312154517

/** Euler's number and logarithms. */
#define HALA_CONST_E           2.71828182845904523536028747135266250
#define HALA_CONST_LN2         0.69314718055994530941723212145817657
#define HALA_CONST_LN10        2.30258509299404568401799145468436421
#define HALA_CONST_LOG2E       1.44269504088896340735992468100189214
#define HALA_CONST_LOG10E      0.43429448190325182765112891891660508

/** Square roots. */
#define HALA_CONST_SQRT2       1.41421356237309504880168872420969808
#define HALA_CONST_SQRT3       1.73205080756887729352744634150587237
#define HALA_CONST_1_SQRT2     0.70710678118654752440084436210484904

/** Euler-Mascheroni constant. */
#define HALA_CONST_EULER       0.57721566490153286060651209008240243

/** Golden ratio. */
#define HALA_CONST_PHI         1.61803398874989484820458683436563812

/** Catalan's constant. */
#define HALA_CONST_CATALAN     0.91596559417721901505460351493238411

/** Apery's constant (zeta(3)). */
#define HALA_CONST_APERY       1.20205690315959428539973816151144999

#ifdef __cplusplus
}
#endif

#endif /* HALA_NUMCORE_H */
