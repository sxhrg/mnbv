/**
 * hala_numcore.c - Numeric & Special Function Core Implementation
 *
 * Document: HaLa-PLAN-02, Topic 06
 */
#define HALA_BUILDING
#include "hala_numcore.h"
#include "hala_memory.h"
#include "hala_error_macros.h"

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <float.h>

/* ================================================================
 *  1. Function Family Registry
 * ================================================================ */

static const char* g_family_names[HALA_FUNC_FAM_COUNT] = {
    "elementary", "gamma", "error", "bessel", "elliptic",
    "hypergeometric", "airy", "zeta", "orthopoly", "combinatorial",
    "integral", "rootfind", "interp", "diff", "poly", "constant"
};

HALA_EXPORT const char* hala_func_family_name(hala_func_family_t family) {
    if ((int)family >= 0 && (int)family < HALA_FUNC_FAM_COUNT)
        return g_family_names[(int)family];
    return "unknown";
}

/* Master function registry */
static const hala_func_entry_t g_func_registry[] = {
    /* Elementary */
    {"exp",    HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 1.0, 1.0, "(-inf,+inf)", "std math.h"},
    {"log",    HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 1.0, 1.0, "(0,+inf)", "std math.h"},
    {"log2",   HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 1.0, 1.0, "(0,+inf)", "std math.h"},
    {"log10",  HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 1.0, 1.0, "(0,+inf)", "std math.h"},
    {"sin",    HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 1.0, 1.0, "(-inf,+inf)", "std math.h"},
    {"cos",    HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 1.0, 1.0, "(-inf,+inf)", "std math.h"},
    {"tan",    HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 2.0, 2.0, "(-inf,+inf) \\ {pi/2+n*pi}", NULL},
    {"asin",   HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 2.0, 2.0, "[-1,1]", NULL},
    {"acos",   HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 2.0, 2.0, "[-1,1]", NULL},
    {"atan",   HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 1.0, 1.0, "(-inf,+inf)", NULL},
    {"sinh",   HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 2.0, 2.0, "(-inf,+inf)", NULL},
    {"cosh",   HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 2.0, 2.0, "(-inf,+inf)", NULL},
    {"tanh",   HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 2.0, 2.0, "(-inf,+inf)", NULL},
    {"sqrt",   HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 0.5, 0.5, "[0,+inf)", "correctly rounded"},
    {"cbrt",   HALA_FUNC_FAM_ELEMENTARY, HALA_PREC_F32|HALA_PREC_F64, 1.0, 1.0, "(-inf,+inf)", NULL},

    /* Gamma family */
    {"gamma",    HALA_FUNC_FAM_GAMMA, HALA_PREC_F64, 0, 4.0, "(0,+inf) and negative non-integers", "Lanczos approx"},
    {"lgamma",   HALA_FUNC_FAM_GAMMA, HALA_PREC_F64, 0, 2.0, "x != 0,-1,-2,...", "Stirling + correction"},
    {"digamma",  HALA_FUNC_FAM_GAMMA, HALA_PREC_F64, 0, 4.0, "x != 0,-1,-2,...", "asymptotic + recurrence"},
    {"beta",     HALA_FUNC_FAM_GAMMA, HALA_PREC_F64, 0, 4.0, "a,b > 0", "via lgamma"},
    {"lbeta",    HALA_FUNC_FAM_GAMMA, HALA_PREC_F64, 0, 2.0, "a,b > 0", "via lgamma"},
    {"betainc",  HALA_FUNC_FAM_GAMMA, HALA_PREC_F64, 0, 8.0, "a,b>0, x in [0,1]", "continued fraction"},
    {"gammainc", HALA_FUNC_FAM_GAMMA, HALA_PREC_F64, 0, 8.0, "a>0, x>=0", "series/CF"},
    {"gammaincc",HALA_FUNC_FAM_GAMMA, HALA_PREC_F64, 0, 8.0, "a>0, x>=0", "complement"},
    {"factorial", HALA_FUNC_FAM_COMBINAT, HALA_PREC_F64, 0, 0.5, "n >= 0, n <= 170", "lookup table + gamma"},

    /* Error function */
    {"erf",    HALA_FUNC_FAM_ERROR, HALA_PREC_F32|HALA_PREC_F64, 2.0, 2.0, "(-inf,+inf)", "rational approx"},
    {"erfc",   HALA_FUNC_FAM_ERROR, HALA_PREC_F32|HALA_PREC_F64, 4.0, 4.0, "(-inf,+inf)", "complementary"},
    {"erfinv", HALA_FUNC_FAM_ERROR, HALA_PREC_F64, 0, 4.0, "(-1,1)", "rational approx + Newton"},

    /* Bessel */
    {"j0", HALA_FUNC_FAM_BESSEL, HALA_PREC_F64, 0, 4.0, "(-inf,+inf)", "polynomial approx"},
    {"j1", HALA_FUNC_FAM_BESSEL, HALA_PREC_F64, 0, 4.0, "(-inf,+inf)", "polynomial approx"},
    {"jn", HALA_FUNC_FAM_BESSEL, HALA_PREC_F64, 0, 8.0, "(-inf,+inf)", "Miller backward recurrence"},
    {"y0", HALA_FUNC_FAM_BESSEL, HALA_PREC_F64, 0, 4.0, "(0,+inf)", "polynomial approx"},
    {"y1", HALA_FUNC_FAM_BESSEL, HALA_PREC_F64, 0, 4.0, "(0,+inf)", "polynomial approx"},
    {"yn", HALA_FUNC_FAM_BESSEL, HALA_PREC_F64, 0, 8.0, "(0,+inf)", "forward recurrence"},
    {"i0", HALA_FUNC_FAM_BESSEL, HALA_PREC_F64, 0, 4.0, "(-inf,+inf)", "Chebyshev approx"},
    {"i1", HALA_FUNC_FAM_BESSEL, HALA_PREC_F64, 0, 4.0, "(-inf,+inf)", "Chebyshev approx"},
    {"k0", HALA_FUNC_FAM_BESSEL, HALA_PREC_F64, 0, 4.0, "(0,+inf)", "polynomial approx"},
    {"k1", HALA_FUNC_FAM_BESSEL, HALA_PREC_F64, 0, 4.0, "(0,+inf)", "polynomial approx"},

    /* Elliptic */
    {"ellipk", HALA_FUNC_FAM_ELLIPTIC, HALA_PREC_F64, 0, 4.0, "[0,1)", "AGM iteration"},
    {"ellipe", HALA_FUNC_FAM_ELLIPTIC, HALA_PREC_F64, 0, 4.0, "[0,1]", "AGM iteration"},

    /* Quadrature */
    {"quad_gauss_kronrod", HALA_FUNC_FAM_INTEGRAL, HALA_PREC_F64, 0, 0, "finite [a,b]", "G7-K15 adaptive"},
    {"quad_romberg",       HALA_FUNC_FAM_INTEGRAL, HALA_PREC_F64, 0, 0, "finite [a,b]", "Richardson extrapolation"},
    {"quad_monte_carlo",   HALA_FUNC_FAM_INTEGRAL, HALA_PREC_F64, 0, 0, "n-dim box", "random sampling"},

    /* Root finding */
    {"root_brent",  HALA_FUNC_FAM_ROOTFIND, HALA_PREC_F64, 0, 0, "f(a)*f(b)<0", "Brent's method"},
    {"root_newton", HALA_FUNC_FAM_ROOTFIND, HALA_PREC_F64, 0, 0, "f differentiable", "Newton-Raphson"},

    /* Interpolation */
    {"interp_cubic_spline", HALA_FUNC_FAM_INTERP, HALA_PREC_F64, 0, 0, "sorted x[]", "natural BC"},
    {"interp_pchip",        HALA_FUNC_FAM_INTERP, HALA_PREC_F64, 0, 0, "sorted x[]", "monotone preserving"},
};

#define FUNC_REGISTRY_COUNT (sizeof(g_func_registry) / sizeof(g_func_registry[0]))

HALA_EXPORT const hala_func_entry_t* hala_func_registry(int* count) {
    if (count) *count = (int)FUNC_REGISTRY_COUNT;
    return g_func_registry;
}

HALA_EXPORT const hala_func_entry_t* hala_func_lookup(const char* name) {
    if (!name) return NULL;
    for (size_t i = 0; i < FUNC_REGISTRY_COUNT; i++) {
        if (strcmp(g_func_registry[i].name, name) == 0)
            return &g_func_registry[i];
    }
    return NULL;
}

/* ================================================================
 *  2. Error Estimate Package
 * ================================================================ */

HALA_EXPORT hala_err_estimate_t hala_err_est_none(void) {
    hala_err_estimate_t e;
    memset(&e, 0, sizeof(e));
    e.type = HALA_ERR_EST_NONE;
    return e;
}

HALA_EXPORT hala_err_estimate_t hala_err_est_absolute(double abs_err) {
    hala_err_estimate_t e;
    memset(&e, 0, sizeof(e));
    e.type = HALA_ERR_EST_ABSOLUTE;
    e.value = fabs(abs_err);
    e.reliable = 1;
    return e;
}

HALA_EXPORT hala_err_estimate_t hala_err_est_relative(double rel_err) {
    hala_err_estimate_t e;
    memset(&e, 0, sizeof(e));
    e.type = HALA_ERR_EST_RELATIVE;
    e.value = fabs(rel_err);
    e.reliable = 1;
    return e;
}

HALA_EXPORT hala_err_estimate_t hala_err_est_ulp(double ulps) {
    hala_err_estimate_t e;
    memset(&e, 0, sizeof(e));
    e.type = HALA_ERR_EST_ULP;
    e.value = fabs(ulps);
    e.reliable = 1;
    return e;
}

HALA_EXPORT double hala_ulp_distance(double a, double b) {
    if (a == b) return 0.0;
    if (isnan(a) || isnan(b)) return INFINITY;

    /* Reinterpret as int64 for ULP counting */
    int64_t ia, ib;
    memcpy(&ia, &a, sizeof(double));
    memcpy(&ib, &b, sizeof(double));

    /* Handle sign difference */
    if ((ia < 0) != (ib < 0)) {
        /* Different signs: count through zero */
        if (ia < 0) ia = (int64_t)0x8000000000000000LL - ia;
        if (ib < 0) ib = (int64_t)0x8000000000000000LL - ib;
    }

    int64_t diff = ia - ib;
    if (diff < 0) diff = -diff;
    return (double)diff;
}

HALA_EXPORT double hala_machine_epsilon(hala_scalar_type_t type) {
    switch (type) {
        case HALA_SCALAR_F16:  return 9.77e-4;       /* 2^-10 */
        case HALA_SCALAR_BF16: return 3.91e-3;       /* 2^-8  */
        case HALA_SCALAR_F32:  return (double)FLT_EPSILON;
        case HALA_SCALAR_F64:  return DBL_EPSILON;
        case HALA_SCALAR_F128: return 1.93e-34;      /* 2^-112 approx */
        default:               return DBL_EPSILON;
    }
}

/* ================================================================
 *  3. Precision Fallback Rules
 * ================================================================ */

HALA_EXPORT hala_precision_fallback_t hala_precision_resolve(
    const char* func_name, hala_scalar_type_t requested)
{
    hala_precision_fallback_t fb;
    fb.requested = requested;
    fb.actual = requested;
    fb.strategy = HALA_FALLBACK_PROMOTE;
    fb.max_error_ratio = 1.0;

    const hala_func_entry_t* entry = hala_func_lookup(func_name);
    if (!entry) {
        /* Unknown function: default to f64 */
        fb.actual = HALA_SCALAR_F64;
        fb.strategy = HALA_FALLBACK_PROMOTE;
        return fb;
    }

    /* Check if requested precision is directly supported */
    uint32_t req_flag = 0;
    switch (requested) {
        case HALA_SCALAR_F32: req_flag = HALA_PREC_F32; break;
        case HALA_SCALAR_F64: req_flag = HALA_PREC_F64; break;
        case HALA_SCALAR_F128: req_flag = HALA_PREC_F128; break;
        case HALA_SCALAR_C64: req_flag = HALA_PREC_C64; break;
        case HALA_SCALAR_C128: req_flag = HALA_PREC_C128; break;
        default: break;
    }

    if (entry->precision_mask & req_flag) {
        /* Directly supported */
        fb.strategy = HALA_FALLBACK_PROMOTE; /* no fallback needed */
        return fb;
    }

    /* Fallback: promote to next available precision */
    if (requested == HALA_SCALAR_F16 || requested == HALA_SCALAR_BF16) {
        if (entry->precision_mask & HALA_PREC_F32) {
            fb.actual = HALA_SCALAR_F32;
            fb.strategy = HALA_FALLBACK_PROMOTE;
            fb.max_error_ratio = 2.0;
        } else {
            fb.actual = HALA_SCALAR_F64;
            fb.strategy = HALA_FALLBACK_PROMOTE;
            fb.max_error_ratio = 4.0;
        }
    } else if (requested == HALA_SCALAR_F32) {
        fb.actual = HALA_SCALAR_F64;
        fb.strategy = HALA_FALLBACK_PROMOTE;
        fb.max_error_ratio = 1.0;
    } else if (requested == HALA_SCALAR_F128) {
        /* f128 not available: use software emulation or f64 */
        if (entry->precision_mask & HALA_PREC_F64) {
            fb.actual = HALA_SCALAR_F64;
            fb.strategy = HALA_FALLBACK_DEMOTE;
            fb.max_error_ratio = 1e12; /* significant precision loss */
        } else {
            fb.strategy = HALA_FALLBACK_ERROR;
        }
    } else {
        /* Default: try f64 */
        fb.actual = HALA_SCALAR_F64;
        fb.strategy = HALA_FALLBACK_PROMOTE;
    }

    return fb;
}

/* ================================================================
 *  4. Domain Specification
 * ================================================================ */

HALA_EXPORT bool hala_domain_check(const hala_domain_spec_t* spec, double value) {
    if (!spec) return true;
    if (isnan(value)) return false;

    switch (spec->type) {
        case HALA_DOM_ALL_REAL:     return true;
        case HALA_DOM_POSITIVE:     return value > 0.0;
        case HALA_DOM_NON_NEGATIVE: return value >= 0.0;
        case HALA_DOM_UNIT:         return value >= 0.0 && value <= 1.0;
        case HALA_DOM_OPEN_UNIT:    return value > 0.0 && value < 1.0;
        case HALA_DOM_MINUS_ONE:    return value >= -1.0 && value <= 1.0;
        case HALA_DOM_CUSTOM: {
            bool lo_ok = spec->lo_open ? (value > spec->lo) : (value >= spec->lo);
            bool hi_ok = spec->hi_open ? (value < spec->hi) : (value <= spec->hi);
            return lo_ok && hi_ok;
        }
        default: return true;
    }
}

HALA_EXPORT int64_t hala_domain_check_array(
    const hala_domain_spec_t* spec, const double* values, int64_t count)
{
    if (!spec || !values) return 0;
    int64_t violations = 0;
    for (int64_t i = 0; i < count; i++) {
        if (!hala_domain_check(spec, values[i])) violations++;
    }
    return violations;
}

HALA_EXPORT hala_domain_spec_t hala_func_domain(const char* func_name) {
    hala_domain_spec_t d;
    memset(&d, 0, sizeof(d));
    d.type = HALA_DOM_ALL_REAL;

    if (!func_name) return d;

    /* Look up known domains */
    if (strcmp(func_name, "log") == 0 || strcmp(func_name, "log2") == 0 ||
        strcmp(func_name, "log10") == 0) {
        d.type = HALA_DOM_POSITIVE;
    } else if (strcmp(func_name, "sqrt") == 0) {
        d.type = HALA_DOM_NON_NEGATIVE;
    } else if (strcmp(func_name, "asin") == 0 || strcmp(func_name, "acos") == 0) {
        d.type = HALA_DOM_MINUS_ONE;
    } else if (strcmp(func_name, "erfinv") == 0) {
        d.type = HALA_DOM_CUSTOM;
        d.lo = -1.0; d.hi = 1.0;
        d.lo_open = true; d.hi_open = true;
    } else if (strcmp(func_name, "gamma") == 0) {
        d.type = HALA_DOM_POSITIVE; /* simplified; actually excludes negative integers */
    } else if (strcmp(func_name, "betainc") == 0) {
        d.type = HALA_DOM_UNIT;
    } else if (strcmp(func_name, "ellipk") == 0) {
        d.type = HALA_DOM_CUSTOM;
        d.lo = 0.0; d.hi = 1.0;
        d.lo_open = false; d.hi_open = true;
    } else if (strcmp(func_name, "ellipe") == 0) {
        d.type = HALA_DOM_UNIT;
    } else if (strcmp(func_name, "y0") == 0 || strcmp(func_name, "y1") == 0 ||
               strcmp(func_name, "yn") == 0 || strcmp(func_name, "k0") == 0 ||
               strcmp(func_name, "k1") == 0) {
        d.type = HALA_DOM_POSITIVE;
    }

    return d;
}

/* ================================================================
 *  5. Reference Result Table
 * ================================================================ */

static const hala_ref_result_t g_ref_results[] = {
    /* Elementary */
    {"exp",   0.0,    1.0,                    0.5},
    {"exp",   1.0,    2.718281828459045,       1.0},
    {"exp",  -1.0,    0.36787944117144233,     1.0},
    {"log",   1.0,    0.0,                    0.5},
    {"log",   2.718281828459045, 1.0,          1.0},
    {"sin",   0.0,    0.0,                    0.5},
    {"sin",   1.5707963267948966, 1.0,         1.0},
    {"cos",   0.0,    1.0,                    0.5},
    {"cos",   3.141592653589793, -1.0,         1.0},
    {"sqrt",  4.0,    2.0,                    0.5},
    {"sqrt",  2.0,    1.4142135623730951,      0.5},

    /* Gamma family */
    {"gamma",  1.0,   1.0,                    1.0},
    {"gamma",  5.0,   24.0,                   2.0},
    {"gamma",  0.5,   1.7724538509055159,      4.0},
    {"lgamma", 1.0,   0.0,                    1.0},
    {"lgamma", 10.0,  12.801827480081469,      2.0},

    /* Error function */
    {"erf",    0.0,   0.0,                    0.5},
    {"erf",    1.0,   0.8427007929497149,      2.0},
    {"erfc",   0.0,   1.0,                    0.5},
    {"erfc",   1.0,   0.15729920705028513,     4.0},

    /* Bessel */
    {"j0",     0.0,   1.0,                    1.0},
    {"j0",     1.0,   0.7651976865579666,      4.0},
    {"j1",     0.0,   0.0,                    0.5},
    {"j1",     1.0,   0.44005058574493355,     4.0},

    /* Elliptic */
    {"ellipk", 0.0,   1.5707963267948966,      2.0},
    {"ellipe", 0.0,   1.5707963267948966,      2.0},
};

#define REF_RESULT_COUNT (sizeof(g_ref_results) / sizeof(g_ref_results[0]))

HALA_EXPORT const hala_ref_result_t* hala_ref_results(int* count) {
    if (count) *count = (int)REF_RESULT_COUNT;
    return g_ref_results;
}

HALA_EXPORT int hala_ref_validate(const char* func_name, double (*func)(double)) {
    if (!func_name || !func) return -1;

    int failures = 0;
    for (size_t i = 0; i < REF_RESULT_COUNT; i++) {
        if (strcmp(g_ref_results[i].func_name, func_name) != 0) continue;

        double result = func(g_ref_results[i].input);
        double ulps = hala_ulp_distance(result, g_ref_results[i].expected);

        if (ulps > g_ref_results[i].ulp_tol) {
            fprintf(stderr, "[FAIL] %s(%g): got %.17g, expected %.17g (%.1f ULPs > %.1f)\n",
                    func_name, g_ref_results[i].input,
                    result, g_ref_results[i].expected,
                    ulps, g_ref_results[i].ulp_tol);
            failures++;
        }
    }
    return failures;
}

HALA_EXPORT int hala_ref_validate_all(void) {
    int total_failures = 0;

    /* Validate elementary functions against stdlib */
    total_failures += hala_ref_validate("exp", exp);
    total_failures += hala_ref_validate("log", log);
    total_failures += hala_ref_validate("sin", sin);
    total_failures += hala_ref_validate("cos", cos);
    total_failures += hala_ref_validate("sqrt", sqrt);

    if (total_failures == 0) {
        fprintf(stderr, "[HaLa numcore] All reference validations passed.\n");
    } else {
        fprintf(stderr, "[HaLa numcore] %d reference validation failures.\n",
                total_failures);
    }

    return total_failures;
}
