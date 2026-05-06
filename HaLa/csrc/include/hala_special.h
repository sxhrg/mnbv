/**
 * hala_special.h - Special mathematical functions
 */
#ifndef HALA_SPECIAL_H
#define HALA_SPECIAL_H

#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Gamma family ───────────────────────────────────────────────── */
HALA_EXPORT double hala_gamma(double x);
HALA_EXPORT double hala_lgamma(double x);
HALA_EXPORT double hala_digamma(double x);
HALA_EXPORT double hala_beta(double a, double b);
HALA_EXPORT double hala_lbeta(double a, double b);
HALA_EXPORT double hala_betainc(double a, double b, double x);  /* Regularized */
HALA_EXPORT double hala_gammainc(double a, double x);           /* Lower regularized */
HALA_EXPORT double hala_gammaincc(double a, double x);          /* Upper regularized */
HALA_EXPORT double hala_factorial(int n);

/* ── Error function ─────────────────────────────────────────────── */
HALA_EXPORT double hala_erf(double x);
HALA_EXPORT double hala_erfc(double x);
HALA_EXPORT double hala_erfinv(double x);

/* ── Bessel functions ───────────────────────────────────────────── */
HALA_EXPORT double hala_j0(double x);   /* Bessel J0 */
HALA_EXPORT double hala_j1(double x);   /* Bessel J1 */
HALA_EXPORT double hala_jn(int n, double x);
HALA_EXPORT double hala_y0(double x);   /* Bessel Y0 */
HALA_EXPORT double hala_y1(double x);   /* Bessel Y1 */
HALA_EXPORT double hala_yn(int n, double x);
HALA_EXPORT double hala_i0(double x);   /* Modified Bessel I0 */
HALA_EXPORT double hala_i1(double x);   /* Modified Bessel I1 */
HALA_EXPORT double hala_k0(double x);   /* Modified Bessel K0 */
HALA_EXPORT double hala_k1(double x);   /* Modified Bessel K1 */

/* ── Elliptic integrals ─────────────────────────────────────────── */
HALA_EXPORT double hala_ellipk(double m);   /* Complete K */
HALA_EXPORT double hala_ellipe(double m);   /* Complete E */

/* ── Array versions ─────────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_gamma_arr(const hala_array_t* x);
HALA_EXPORT hala_array_t* hala_erf_arr(const hala_array_t* x);
HALA_EXPORT hala_array_t* hala_erfc_arr(const hala_array_t* x);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SPECIAL_H */
