/**
 * hala_special_ext.h - Extended special function families
 *
 * Topic 05: Special Function Family Completion
 * Frozen objects: Function Family Catalog, Domain Branch Table,
 *                 Reference Value Archive, Error Bound Description
 *
 * Extends hala_special.h with: Airy, Zeta, exponential integrals,
 * orthogonal polynomials (Legendre, Chebyshev, Hermite, Laguerre),
 * hypergeometric, Struve, Debye, Dawson, Fresnel, Lambert W.
 *
 * C11, extern "C" wrapped, prefix: hala_sf_
 */
#pragma once
#ifndef HALA_SPECIAL_EXT_H
#define HALA_SPECIAL_EXT_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Airy functions
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_sf_airy_ai(double x);
HALA_EXPORT double hala_sf_airy_bi(double x);
HALA_EXPORT double hala_sf_airy_ai_prime(double x);
HALA_EXPORT double hala_sf_airy_bi_prime(double x);

/* ═══════════════════════════════════════════════════════════════════
 * Riemann zeta and related
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_sf_zeta(double s);
HALA_EXPORT double hala_sf_eta(double s);          /* Dirichlet eta */
HALA_EXPORT double hala_sf_hurwitz_zeta(double s, double a);

/* ═══════════════════════════════════════════════════════════════════
 * Exponential integrals and related
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_sf_expint_e1(double x);    /* E1(x) */
HALA_EXPORT double hala_sf_expint_ei(double x);    /* Ei(x) */
HALA_EXPORT double hala_sf_expint_en(int n, double x); /* En(x) */
HALA_EXPORT double hala_sf_li(double x);           /* logarithmic integral */
HALA_EXPORT double hala_sf_si(double x);           /* sine integral */
HALA_EXPORT double hala_sf_ci(double x);           /* cosine integral */
HALA_EXPORT double hala_sf_shi(double x);          /* hyperbolic sine integral */
HALA_EXPORT double hala_sf_chi(double x);          /* hyperbolic cosine integral */

/* ═══════════════════════════════════════════════════════════════════
 * Orthogonal polynomials
 * ═══════════════════════════════════════════════════════════════════ */

/* Legendre */
HALA_EXPORT double hala_sf_legendre_p(int n, double x);
HALA_EXPORT double hala_sf_legendre_q(int n, double x);
HALA_EXPORT double hala_sf_assoc_legendre(int l, int m, double x);

/* Chebyshev */
HALA_EXPORT double hala_sf_chebyshev_t(int n, double x);
HALA_EXPORT double hala_sf_chebyshev_u(int n, double x);

/* Hermite */
HALA_EXPORT double hala_sf_hermite(int n, double x);       /* physicist */
HALA_EXPORT double hala_sf_hermite_prob(int n, double x);   /* probabilist */

/* Laguerre */
HALA_EXPORT double hala_sf_laguerre(int n, double x);
HALA_EXPORT double hala_sf_assoc_laguerre(int n, double alpha, double x);

/* Struve */
HALA_EXPORT double hala_sf_struve_h0(double x);
HALA_EXPORT double hala_sf_struve_h1(double x);
HALA_EXPORT double hala_sf_struve_hn(int n, double x);
HALA_EXPORT double hala_sf_struve_l0(double x);
HALA_EXPORT double hala_sf_struve_l1(double x);

/* Incomplete elliptic and Jacobi elliptic functions */
HALA_EXPORT double hala_sf_ellipf(double phi, double m);
HALA_EXPORT double hala_sf_ellipe_inc(double phi, double m);
HALA_EXPORT void hala_sf_jacobi_elliptic(double u, double m,
                                         double* sn_out, double* cn_out, double* dn_out);

/* ═══════════════════════════════════════════════════════════════════
 * Fresnel integrals
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_sf_fresnel_s(double x);
HALA_EXPORT double hala_sf_fresnel_c(double x);

/* ═══════════════════════════════════════════════════════════════════
 * Dawson and related
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_sf_dawson(double x);

/* ═══════════════════════════════════════════════════════════════════
 * Lambert W function
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_sf_lambert_w0(double x);   /* principal branch */
HALA_EXPORT double hala_sf_lambert_wm1(double x);  /* W_{-1} branch */

/* ═══════════════════════════════════════════════════════════════════
 * Debye functions
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_sf_debye(int n, double x); /* D_n(x), n=1..6 */

/* ═══════════════════════════════════════════════════════════════════
 * Hypergeometric (confluent and Gauss)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_sf_hyp1f1(double a, double b, double x);  /* Kummer 1F1 */
HALA_EXPORT double hala_sf_hyp2f1(double a, double b, double c, double x); /* Gauss 2F1 */
HALA_EXPORT double hala_sf_hyp0f1(double b, double x);            /* 0F1 */

/* ═══════════════════════════════════════════════════════════════════
 * Pochhammer symbol and binomial
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT double hala_sf_pochhammer(double a, int n);
HALA_EXPORT double hala_sf_binomial(int n, int k);

/* ═══════════════════════════════════════════════════════════════════
 * Function family catalog entry (for introspection)
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    const char* name;           /* e.g. "airy_ai" */
    const char* family;         /* e.g. "airy" */
    const char* domain;         /* e.g. "(-inf, +inf)" */
    const char* range;          /* e.g. "(-inf, +inf)" */
    double      max_ulp_error;  /* worst-case ULP error bound */
    const char* reference;      /* e.g. "DLMF 9.2" */
} hala_sf_catalog_entry_t;

HALA_EXPORT int32_t hala_sf_catalog_count(void);
HALA_EXPORT const hala_sf_catalog_entry_t* hala_sf_catalog_get(int32_t index);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SPECIAL_EXT_H */
