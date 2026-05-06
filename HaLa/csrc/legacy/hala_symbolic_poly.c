/******************************************************************************
 * hala_symbolic_poly.c - Polynomial, Solver & Algebra Module
 *
 * Implements:
 *   - Extended polynomial operations (Horner, composition, from_roots)
 *   - Polynomial GCD chain, LCM, Extended GCD
 *   - Square-free factorisation (Yun's algorithm)
 *   - Sylvester matrix, resultant, discriminant
 *   - Sturm sequences and real root isolation via bisection
 *   - Rational root theorem
 *   - Quadratic / Cubic (Cardano) / Quartic (Ferrari) formulas
 *   - Durand-Kerner simultaneous root refinement
 *   - Lagrange / Newton / Chebyshev interpolation
 *   - Orthogonal polynomials (Chebyshev, Legendre, Hermite, Laguerre)
 *   - Sparse multivariate polynomial (dictionary representation)
 *   - Groebner basis (Buchberger's algorithm)
 *   - Rational function field with partial fraction decomposition
 *   - Gaussian elimination with partial pivoting
 *   - Newton's method (single variable and systems)
 *   - Bisection method
 *   - Expression expansion, collection, substitution helpers
 *   - Pattern matching for trig / log identities
 *
 * Pure C11, no external dependencies beyond math.h / stdlib.h / string.h / stdio.h.
 ******************************************************************************/

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef HALA_SYM_POLY_MAX_DEGREE
#define HALA_SYM_POLY_MAX_DEGREE 128
#endif
#ifndef HALA_SYM_EPSILON
#define HALA_SYM_EPSILON 1e-12
#endif
#ifndef HALA_SYM_DK_MAX_ITER
#define HALA_SYM_DK_MAX_ITER 2000
#endif
#ifndef HALA_SYM_DK_TOL
#define HALA_SYM_DK_TOL 1e-10
#endif
#ifndef HALA_SYM_NEWTON_MAX_ITER
#define HALA_SYM_NEWTON_MAX_ITER 1000
#endif
#ifndef HALA_SYM_NEWTON_TOL
#define HALA_SYM_NEWTON_TOL 1e-10
#endif
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_POLY_MAX_TERMS    512
#define HALA_POLY_MAX_VARS     8
#define HALA_POLY_MAX_ROOTS    128
#define HALA_POLY_MAX_FACTORS  64
#define HALA_POLY_MAX_BASIS    64
#define HALA_POLY_MAX_INTERP   256
#define HALA_POLY_MAX_SYSTEM   32
#define HALA_POLY_BISECT_MAX   200
#define HALA_POLY_STURM_MAX    130

/* ========================================================================== */
/*  SECTION 1: Dense Univariate Polynomial (coeffs[i] = coeff of x^i)        */
/* ========================================================================== */

typedef struct {
    double coeffs[HALA_SYM_POLY_MAX_DEGREE + 1];
    int degree;
} HalaPolyD;

typedef struct {
    double re, im;
} HalaComplexD;

/* ---------- Complex helpers ---------- */

static HalaComplexD hpd_c(double re, double im) {
    HalaComplexD z; z.re = re; z.im = im; return z;
}
static HalaComplexD hpd_cadd(HalaComplexD a, HalaComplexD b) {
    return hpd_c(a.re + b.re, a.im + b.im);
}
static HalaComplexD hpd_csub(HalaComplexD a, HalaComplexD b) {
    return hpd_c(a.re - b.re, a.im - b.im);
}
static HalaComplexD hpd_cmul(HalaComplexD a, HalaComplexD b) {
    return hpd_c(a.re*b.re - a.im*b.im, a.re*b.im + a.im*b.re);
}
static HalaComplexD hpd_cdiv(HalaComplexD a, HalaComplexD b) {
    double d = b.re*b.re + b.im*b.im;
    if (d < 1e-30) return hpd_c(0, 0);
    return hpd_c((a.re*b.re + a.im*b.im)/d, (a.im*b.re - a.re*b.im)/d);
}
static double hpd_cabs(HalaComplexD a) {
    return sqrt(a.re*a.re + a.im*a.im);
}
static HalaComplexD hpd_csqrt(HalaComplexD z) {
    double r = hpd_cabs(z);
    if (r < 1e-30) return hpd_c(0, 0);
    double a = sqrt((r + z.re) * 0.5);
    double b = (z.im >= 0 ? 1.0 : -1.0) * sqrt(fabs((r - z.re) * 0.5));
    return hpd_c(a, b);
}
static HalaComplexD hpd_cpow_real(HalaComplexD z, double n) {
    double r = hpd_cabs(z);
    if (r < 1e-30) return hpd_c(0, 0);
    double theta = atan2(z.im, z.re);
    double rn = pow(r, n);
    return hpd_c(rn * cos(n * theta), rn * sin(n * theta));
}
static HalaComplexD hpd_cexp(HalaComplexD z) {
    double er = exp(z.re);
    return hpd_c(er * cos(z.im), er * sin(z.im));
}

/* ---------- Polynomial init / trim ---------- */

static void hpd_init(HalaPolyD *p) {
    memset(p, 0, sizeof(HalaPolyD));
}

static void hpd_set(HalaPolyD *p, int deg, const double *c) {
    int i;
    hpd_init(p);
    p->degree = deg;
    for (i = 0; i <= deg; i++) p->coeffs[i] = c[i];
}

static void hpd_trim(HalaPolyD *p) {
    while (p->degree > 0 && fabs(p->coeffs[p->degree]) < HALA_SYM_EPSILON) {
        p->coeffs[p->degree] = 0.0;
        p->degree--;
    }
}

static int hpd_is_zero(const HalaPolyD *p) {
    return p->degree == 0 && fabs(p->coeffs[0]) < HALA_SYM_EPSILON;
}

static double hpd_leading(const HalaPolyD *p) {
    return p->coeffs[p->degree];
}

/* ---------- Horner evaluation ---------- */

static double hpd_eval(const HalaPolyD *p, double x) {
    double r = 0.0;
    int i;
    for (i = p->degree; i >= 0; i--) r = r * x + p->coeffs[i];
    return r;
}

static HalaComplexD hpd_eval_complex(const HalaPolyD *p, HalaComplexD z) {
    HalaComplexD r = hpd_c(0, 0);
    int i;
    for (i = p->degree; i >= 0; i--)
        r = hpd_cadd(hpd_cmul(r, z), hpd_c(p->coeffs[i], 0));
    return r;
}
/* ---------- Arithmetic ---------- */

static void hpd_add(const HalaPolyD *a, const HalaPolyD *b, HalaPolyD *r) {
    int mx = a->degree > b->degree ? a->degree : b->degree;
    int i;
    hpd_init(r);
    r->degree = mx;
    for (i = 0; i <= mx; i++) {
        double ca = (i <= a->degree) ? a->coeffs[i] : 0.0;
        double cb = (i <= b->degree) ? b->coeffs[i] : 0.0;
        r->coeffs[i] = ca + cb;
    }
    hpd_trim(r);
}

static void hpd_sub(const HalaPolyD *a, const HalaPolyD *b, HalaPolyD *r) {
    int mx = a->degree > b->degree ? a->degree : b->degree;
    int i;
    hpd_init(r);
    r->degree = mx;
    for (i = 0; i <= mx; i++) {
        double ca = (i <= a->degree) ? a->coeffs[i] : 0.0;
        double cb = (i <= b->degree) ? b->coeffs[i] : 0.0;
        r->coeffs[i] = ca - cb;
    }
    hpd_trim(r);
}

static void hpd_mul(const HalaPolyD *a, const HalaPolyD *b, HalaPolyD *r) {
    int i, j, nd;
    hpd_init(r);
    nd = a->degree + b->degree;
    if (nd > HALA_SYM_POLY_MAX_DEGREE) return;
    r->degree = nd;
    for (i = 0; i <= a->degree; i++)
        for (j = 0; j <= b->degree; j++)
            r->coeffs[i + j] += a->coeffs[i] * b->coeffs[j];
    hpd_trim(r);
}

static void hpd_scale(const HalaPolyD *p, double s, HalaPolyD *r) {
    int i; hpd_init(r); r->degree = p->degree;
    for (i = 0; i <= p->degree; i++) r->coeffs[i] = p->coeffs[i] * s;
    hpd_trim(r);
}

static void hpd_neg(const HalaPolyD *p, HalaPolyD *r) { hpd_scale(p, -1.0, r); }

static void hpd_divmod(const HalaPolyD *a, const HalaPolyD *b, HalaPolyD *q, HalaPolyD *rem) {
    int i, j;
    hpd_init(q); *rem = *a;
    if (hpd_is_zero(b)) return;
    if (a->degree < b->degree) return;
    q->degree = a->degree - b->degree;
    for (i = q->degree; i >= 0; i--) {
        if (fabs(b->coeffs[b->degree]) < HALA_SYM_EPSILON) break;
        q->coeffs[i] = rem->coeffs[i + b->degree] / b->coeffs[b->degree];
        for (j = 0; j <= b->degree; j++)
            rem->coeffs[i + j] -= q->coeffs[i] * b->coeffs[j];
    }
    rem->degree = b->degree > 0 ? b->degree - 1 : 0;
    hpd_trim(rem); hpd_trim(q);
}

static void hpd_pow(const HalaPolyD *base, int n, HalaPolyD *r) {
    HalaPolyD tmp, b; hpd_init(r);
    if (n == 0) { r->coeffs[0] = 1.0; return; }
    r->coeffs[0] = 1.0; b = *base;
    while (n > 0) {
        if (n & 1) { hpd_mul(r, &b, &tmp); *r = tmp; }
        hpd_mul(&b, &b, &tmp); b = tmp;
        n >>= 1;
    }
}

static void hpd_monic(const HalaPolyD *p, HalaPolyD *r) {
    double lc = hpd_leading(p);
    if (fabs(lc) < HALA_SYM_EPSILON) { *r = *p; return; }
    hpd_scale(p, 1.0 / lc, r);
}

static void hpd_derivative(const HalaPolyD *p, HalaPolyD *r) {
    int i; hpd_init(r);
    if (p->degree == 0) return;
    r->degree = p->degree - 1;
    for (i = 1; i <= p->degree; i++) r->coeffs[i - 1] = p->coeffs[i] * i;
    hpd_trim(r);
}

static void hpd_integral(const HalaPolyD *p, double C, HalaPolyD *r) {
    int i; hpd_init(r);
    if (p->degree + 1 > HALA_SYM_POLY_MAX_DEGREE) return;
    r->degree = p->degree + 1; r->coeffs[0] = C;
    for (i = 0; i <= p->degree; i++) r->coeffs[i + 1] = p->coeffs[i] / (double)(i + 1);
    hpd_trim(r);
}

static void hpd_compose(const HalaPolyD *p, const HalaPolyD *q, HalaPolyD *r) {
    HalaPolyD tmp; int i; hpd_init(r);
    for (i = p->degree; i >= 0; i--) {
        hpd_mul(r, q, &tmp); tmp.coeffs[0] += p->coeffs[i];
        hpd_trim(&tmp); *r = tmp;
    }
}

static void hpd_from_roots(const double *roots, int n, HalaPolyD *r) {
    HalaPolyD fac, tmp; int i; hpd_init(r); r->coeffs[0] = 1.0;
    for (i = 0; i < n; i++) {
        hpd_init(&fac); fac.degree = 1; fac.coeffs[0] = -roots[i]; fac.coeffs[1] = 1.0;
        hpd_mul(r, &fac, &tmp); *r = tmp;
    }
}

/* ========================================================================== */
/*  SECTION 2: GCD, LCM, Extended GCD, Square-free Factorisation             */
/* ========================================================================== */

static void hpd_gcd(const HalaPolyD *a, const HalaPolyD *b, HalaPolyD *g) {
    HalaPolyD r1 = *a, r2 = *b, q, rem;
    hpd_trim(&r1); hpd_trim(&r2);
    while (!hpd_is_zero(&r2)) {
        hpd_divmod(&r1, &r2, &q, &rem);
        r1 = r2; r2 = rem;
    }
    hpd_monic(&r1, g);
}

static void hpd_lcm(const HalaPolyD *a, const HalaPolyD *b, HalaPolyD *l) {
    HalaPolyD g, prod, q, rem;
    hpd_gcd(a, b, &g);
    if (hpd_is_zero(&g)) { hpd_init(l); return; }
    hpd_mul(a, b, &prod);
    hpd_divmod(&prod, &g, &q, &rem);
    hpd_monic(&q, l);
}

static void hpd_extended_gcd(const HalaPolyD *a, const HalaPolyD *b,
                              HalaPolyD *g, HalaPolyD *s, HalaPolyD *t) {
    HalaPolyD old_r, r, old_s, ss, old_t, tt, q, rem, tmp, tmp2;
    double lc;
    if (hpd_is_zero(b)) {
        lc = hpd_leading(a);
        hpd_monic(a, g);
        hpd_init(s); s->coeffs[0] = (fabs(lc) > HALA_SYM_EPSILON) ? 1.0/lc : 1.0;
        hpd_init(t); return;
    }
    old_r = *a; r = *b;
    hpd_init(&old_s); old_s.coeffs[0] = 1.0;
    hpd_init(&ss);
    hpd_init(&old_t);
    hpd_init(&tt); tt.coeffs[0] = 1.0;
    while (!hpd_is_zero(&r)) {
        hpd_divmod(&old_r, &r, &q, &rem);
        old_r = r; r = rem;
        hpd_mul(&q, &ss, &tmp); hpd_sub(&old_s, &tmp, &tmp2);
        old_s = ss; ss = tmp2;
        hpd_mul(&q, &tt, &tmp); hpd_sub(&old_t, &tmp, &tmp2);
        old_t = tt; tt = tmp2;
    }
    lc = hpd_leading(&old_r);
    if (fabs(lc) > HALA_SYM_EPSILON) {
        hpd_scale(&old_r, 1.0/lc, g);
        hpd_scale(&old_s, 1.0/lc, s);
        hpd_scale(&old_t, 1.0/lc, t);
    } else { *g = old_r; *s = old_s; *t = old_t; }
}

static void hpd_gcd_chain(const HalaPolyD *polys, int n, HalaPolyD *g) {
    int i;
    if (n <= 0) { hpd_init(g); return; }
    *g = polys[0];
    for (i = 1; i < n; i++) { HalaPolyD tmp; hpd_gcd(g, &polys[i], &tmp); *g = tmp; }
}

/* Yun square-free factorisation */
static int hpd_sqfree(const HalaPolyD *f, HalaPolyD *factors, int *mults, int max_factors) {
    HalaPolyD fp, g, w_poly, y, z, q, rem, tmp;
    int i = 1, count = 0;
    hpd_derivative(f, &fp);
    hpd_gcd(f, &fp, &g);
    hpd_divmod(f, &g, &w_poly, &rem);
    while (!hpd_is_zero(&g) && w_poly.degree > 0 && count < max_factors) {
        hpd_divmod(&g, &w_poly, &q, &rem);
        g = q;
        hpd_gcd(&w_poly, &g, &y);
        hpd_divmod(&w_poly, &y, &z, &rem);
        if (z.degree > 0) {
            factors[count] = z;
            mults[count] = i;
            count++;
        }
        w_poly = y;
        i++;
    }
    if (w_poly.degree > 0 && count < max_factors) {
        factors[count] = w_poly;
        mults[count] = i;
        count++;
    }
    return count;
}

/* ========================================================================== */
/*  SECTION 3: Sylvester Matrix, Resultant, Discriminant                      */
/* ========================================================================== */

/* Build Sylvester matrix for resultant computation */
static void hpd_sylvester(const HalaPolyD *p, const HalaPolyD *q,
                           double mat[], int *dim) {
    int n = p->degree, m = q->degree;
    int sz = n + m, i, j;
    *dim = sz;
    memset(mat, 0, sizeof(double) * sz * sz);
    for (i = 0; i < m; i++)
        for (j = 0; j <= n; j++)
            mat[i * sz + (i + j)] = p->coeffs[n - j];
    for (i = 0; i < n; i++)
        for (j = 0; j <= m; j++)
            mat[(m + i) * sz + (i + j)] = q->coeffs[m - j];
}

/* Determinant via Gaussian elimination with partial pivoting */
static double hpd_det(double mat[], int n) {
    double det = 1.0;
    int i, j, k, pivot;
    for (i = 0; i < n; i++) {
        pivot = i;
        for (j = i + 1; j < n; j++)
            if (fabs(mat[j*n+i]) > fabs(mat[pivot*n+i])) pivot = j;
        if (pivot != i) {
            for (k = 0; k < n; k++) {
                double tmp = mat[i*n+k]; mat[i*n+k] = mat[pivot*n+k]; mat[pivot*n+k] = tmp;
            }
            det = -det;
        }
        if (fabs(mat[i*n+i]) < HALA_SYM_EPSILON) return 0.0;
        det *= mat[i*n+i];
        for (j = i + 1; j < n; j++) {
            double factor = mat[j*n+i] / mat[i*n+i];
            for (k = i; k < n; k++) mat[j*n+k] -= factor * mat[i*n+k];
        }
    }
    return det;
}

static double hpd_resultant(const HalaPolyD *p, const HalaPolyD *q) {
    double mat[HALA_SYM_POLY_MAX_DEGREE * HALA_SYM_POLY_MAX_DEGREE];
    int dim;
    hpd_sylvester(p, q, mat, &dim);
    return hpd_det(mat, dim);
}

static double hpd_discriminant(const HalaPolyD *p) {
    HalaPolyD dp;
    double res, sign;
    int n = p->degree;
    hpd_derivative(p, &dp);
    res = hpd_resultant(p, &dp);
    sign = ((n * (n - 1) / 2) % 2 == 0) ? 1.0 : -1.0;
    return sign * res / hpd_leading(p);
}

/* ========================================================================== */
/*  SECTION 4: Sturm Sequences and Real Root Isolation                        */
/* ========================================================================== */

static int hpd_sturm_chain(const HalaPolyD *p, HalaPolyD chain[], int max_len) {
    HalaPolyD q, rem;
    int len = 0;
    chain[len++] = *p;
    hpd_derivative(p, &chain[len++]);
    while (len < max_len) {
        hpd_divmod(&chain[len-2], &chain[len-1], &q, &rem);
        hpd_neg(&rem, &rem);
        if (hpd_is_zero(&rem)) break;
        chain[len++] = rem;
    }
    return len;
}

static int hpd_sturm_count(const HalaPolyD chain[], int len, double x) {
    int changes = 0, i;
    double prev = hpd_eval(&chain[0], x);
    for (i = 1; i < len; i++) {
        double val = hpd_eval(&chain[i], x);
        if (fabs(val) < HALA_SYM_EPSILON) continue;
        if (prev * val < 0) changes++;
        prev = val;
    }
    return changes;
}

static int hpd_sturm_isolate(const HalaPolyD *p, double lo, double hi,
                              double roots[], int max_roots) {
    HalaPolyD chain[HALA_POLY_STURM_MAX];
    int len = hpd_sturm_chain(p, chain, HALA_POLY_STURM_MAX);
    int n_roots = hpd_sturm_count(chain, len, lo) - hpd_sturm_count(chain, len, hi);
    int found = 0, iter;
    if (n_roots < 0) n_roots = -n_roots;
    if (n_roots == 0) return 0;
    if (n_roots == 1) {
        double a = lo, b = hi, mid;
        for (iter = 0; iter < HALA_POLY_BISECT_MAX; iter++) {
            mid = (a + b) * 0.5;
            if (fabs(b - a) < HALA_SYM_EPSILON) break;
            if (hpd_eval(p, a) * hpd_eval(p, mid) <= 0) b = mid; else a = mid;
        }
        if (found < max_roots) roots[found++] = (a + b) * 0.5;
        return found;
    }
    /* Subdivide */
    {
        double mid = (lo + hi) * 0.5;
        found += hpd_sturm_isolate(p, lo, mid, roots + found, max_roots - found);
        found += hpd_sturm_isolate(p, mid, hi, roots + found, max_roots - found);
    }
    return found;
}

/* ========================================================================== */
/*  SECTION 5: Rational Root Theorem                                          */
/* ========================================================================== */

static int hpd_rational_roots(const HalaPolyD *p, double roots[], int max_roots) {
    int a0 = (int)(fabs(p->coeffs[0]) + 0.5);
    int an = (int)(fabs(p->coeffs[p->degree]) + 0.5);
    int found = 0, ip, iq;
    if (a0 == 0) { if (found < max_roots) roots[found++] = 0.0; a0 = 1; }
    for (ip = 1; ip <= a0 && found < max_roots; ip++) {
        if (a0 % ip != 0) continue;
        for (iq = 1; iq <= an && found < max_roots; iq++) {
            if (an % iq != 0) continue;
            double r = (double)ip / (double)iq;
            if (fabs(hpd_eval(p, r)) < HALA_SYM_EPSILON) roots[found++] = r;
            if (found < max_roots && fabs(hpd_eval(p, -r)) < HALA_SYM_EPSILON) roots[found++] = -r;
        }
    }
    return found;
}

/* ========================================================================== */
/*  SECTION 6: Closed-form Solvers (Quadratic, Cubic, Quartic)                */
/* ========================================================================== */

static int hpd_solve_quadratic(double a, double b, double c, HalaComplexD roots[2]) {
    double disc = b*b - 4*a*c;
    if (fabs(a) < HALA_SYM_EPSILON) {
        if (fabs(b) < HALA_SYM_EPSILON) return 0;
        roots[0] = hpd_c(-c/b, 0); return 1;
    }
    if (disc >= 0) {
        double sd = sqrt(disc);
        roots[0] = hpd_c((-b + sd)/(2*a), 0);
        roots[1] = hpd_c((-b - sd)/(2*a), 0);
    } else {
        double sd = sqrt(-disc);
        roots[0] = hpd_c(-b/(2*a), sd/(2*a));
        roots[1] = hpd_c(-b/(2*a), -sd/(2*a));
    }
    return 2;
}

static double hpd_cbrt(double x) {
    return (x >= 0) ? pow(x, 1.0/3.0) : -pow(-x, 1.0/3.0);
}

/* Cardano formula for depressed cubic t^3 + pt + q = 0 */
static int hpd_solve_cubic(double a, double b, double c, double d, HalaComplexD roots[3]) {
    double p, q, disc, A, B, t;
    int i;
    if (fabs(a) < HALA_SYM_EPSILON) return hpd_solve_quadratic(b, c, d, roots);
    b /= a; c /= a; d /= a;
    p = c - b*b/3.0;
    q = d - b*c/3.0 + 2.0*b*b*b/27.0;
    disc = q*q/4.0 + p*p*p/27.0;
    if (disc > HALA_SYM_EPSILON) {
        A = hpd_cbrt(-q/2.0 + sqrt(disc));
        B = hpd_cbrt(-q/2.0 - sqrt(disc));
        t = A + B;
        roots[0] = hpd_c(t - b/3.0, 0);
        roots[1] = hpd_c(-(A+B)/2.0 - b/3.0, sqrt(3.0)*(A-B)/2.0);
        roots[2] = hpd_c(-(A+B)/2.0 - b/3.0, -sqrt(3.0)*(A-B)/2.0);
    } else if (fabs(disc) <= HALA_SYM_EPSILON) {
        A = hpd_cbrt(-q/2.0);
        roots[0] = hpd_c(2*A - b/3.0, 0);
        roots[1] = hpd_c(-A - b/3.0, 0);
        roots[2] = hpd_c(-A - b/3.0, 0);
    } else {
        double r = sqrt(-p*p*p/27.0);
        double theta = acos(-q/(2.0*r));
        double m = 2.0 * hpd_cbrt(r);
        roots[0] = hpd_c(m*cos(theta/3.0) - b/3.0, 0);
        roots[1] = hpd_c(m*cos((theta + 2*M_PI)/3.0) - b/3.0, 0);
        roots[2] = hpd_c(m*cos((theta + 4*M_PI)/3.0) - b/3.0, 0);
    }
    return 3;
}

/* Ferrari method for quartic */
static int hpd_solve_quartic(double a, double b, double c, double d, double e,
                              HalaComplexD roots[4]) {
    HalaComplexD cubic_roots[3], tmp[2];
    double p, q, r, y, sq, D1, D2;
    if (fabs(a) < HALA_SYM_EPSILON) return hpd_solve_cubic(b, c, d, e, roots);
    b /= a; c /= a; d /= a; e /= a;
    p = c - 3.0*b*b/8.0;
    q = d - b*c/2.0 + b*b*b/8.0;
    r = e - b*d/4.0 + b*b*c/16.0 - 3.0*b*b*b*b/256.0;
    if (fabs(q) < HALA_SYM_EPSILON) {
        HalaComplexD qr[2];
        hpd_solve_quadratic(1, p, r, qr);
        roots[0] = hpd_c(hpd_csqrt(qr[0]).re - b/4.0, hpd_csqrt(qr[0]).im);
        roots[1] = hpd_c(-hpd_csqrt(qr[0]).re - b/4.0, -hpd_csqrt(qr[0]).im);
        roots[2] = hpd_c(hpd_csqrt(qr[1]).re - b/4.0, hpd_csqrt(qr[1]).im);
        roots[3] = hpd_c(-hpd_csqrt(qr[1]).re - b/4.0, -hpd_csqrt(qr[1]).im);
        return 4;
    }
    hpd_solve_cubic(1.0, -p/2.0, -r, (p*r - q*q/4.0)/2.0, cubic_roots);
    y = cubic_roots[0].re;
    sq = sqrt(fabs(2*y - p));
    if (sq < HALA_SYM_EPSILON) sq = HALA_SYM_EPSILON;
    D1 = -(2*y - p) - 2*q/sq;
    D2 = -(2*y - p) + 2*q/sq;
    hpd_solve_quadratic(1, sq, (D1 < 0 ? 0 : D1)/2.0 + y - p/2.0, tmp);
    roots[0] = hpd_c(tmp[0].re - b/4.0, tmp[0].im);
    roots[1] = hpd_c(tmp[1].re - b/4.0, tmp[1].im);
    hpd_solve_quadratic(1, -sq, (D2 < 0 ? 0 : D2)/2.0 + y - p/2.0, tmp);
    roots[2] = hpd_c(tmp[0].re - b/4.0, tmp[0].im);
    roots[3] = hpd_c(tmp[1].re - b/4.0, tmp[1].im);
    return 4;
}

/* ========================================================================== */
/*  SECTION 7: Durand-Kerner Simultaneous Root Refinement                     */
/* ========================================================================== */

static int hpd_durand_kerner(const HalaPolyD *p, HalaComplexD roots[], int n) {
    int i, j, iter;
    double lc = p->coeffs[p->degree];
    if (n <= 0 || n > p->degree) return 0;
    /* Initial guesses on a circle */
    for (i = 0; i < n; i++) {
        double angle = 2.0 * M_PI * i / n + 0.4;
        double radius = 1.0 + pow(fabs(p->coeffs[0] / lc), 1.0 / n);
        roots[i] = hpd_c(radius * cos(angle), radius * sin(angle));
    }
    for (iter = 0; iter < HALA_SYM_DK_MAX_ITER; iter++) {
        double max_delta = 0.0;
        for (i = 0; i < n; i++) {
            HalaComplexD num = hpd_eval_complex(p, roots[i]);
            HalaComplexD den = hpd_c(lc, 0);
            for (j = 0; j < n; j++) {
                if (j == i) continue;
                den = hpd_cmul(den, hpd_csub(roots[i], roots[j]));
            }
            HalaComplexD delta = hpd_cdiv(num, den);
            roots[i] = hpd_csub(roots[i], delta);
            double d = hpd_cabs(delta);
            if (d > max_delta) max_delta = d;
        }
        if (max_delta < HALA_SYM_DK_TOL) return iter + 1;
    }
    return HALA_SYM_DK_MAX_ITER;
}

/* ========================================================================== */
/*  SECTION 8: Interpolation (Lagrange, Newton, Chebyshev)                    */
/* ========================================================================== */

static void hpd_lagrange_interp(const double *xs, const double *ys, int n, HalaPolyD *r) {
    HalaPolyD basis, tmp, term;
    int i, j;
    hpd_init(r);
    for (i = 0; i < n; i++) {
        hpd_init(&basis); basis.coeffs[0] = 1.0;
        double denom = 1.0;
        for (j = 0; j < n; j++) {
            if (j == i) continue;
            denom *= (xs[i] - xs[j]);
            HalaPolyD lin; hpd_init(&lin);
            lin.degree = 1; lin.coeffs[0] = -xs[j]; lin.coeffs[1] = 1.0;
            hpd_mul(&basis, &lin, &tmp); basis = tmp;
        }
        hpd_scale(&basis, ys[i] / denom, &term);
        hpd_add(r, &term, &tmp); *r = tmp;
    }
    hpd_trim(r);
}

/* Newton divided differences interpolation */
static void hpd_newton_interp(const double *xs, const double *ys, int n, HalaPolyD *r) {
    double dd[HALA_POLY_MAX_INTERP];
    HalaPolyD basis, lin, tmp, term;
    int i, j;
    if (n > HALA_POLY_MAX_INTERP) n = HALA_POLY_MAX_INTERP;
    for (i = 0; i < n; i++) dd[i] = ys[i];
    hpd_init(r);
    hpd_init(&basis); basis.coeffs[0] = 1.0;
    hpd_scale(&basis, dd[0], &term);
    hpd_add(r, &term, &tmp); *r = tmp;
    for (i = 1; i < n; i++) {
        for (j = n - 1; j >= i; j--)
            dd[j] = (dd[j] - dd[j-1]) / (xs[j] - xs[j-i]);
        hpd_init(&lin); lin.degree = 1;
        lin.coeffs[0] = -xs[i-1]; lin.coeffs[1] = 1.0;
        hpd_mul(&basis, &lin, &tmp); basis = tmp;
        hpd_scale(&basis, dd[i], &term);
        hpd_add(r, &term, &tmp); *r = tmp;
    }
    hpd_trim(r);
}

/* Chebyshev nodes on [a,b] */
static void hpd_chebyshev_nodes(double a, double b, int n, double *nodes) {
    int i;
    for (i = 0; i < n; i++)
        nodes[i] = 0.5*(a+b) + 0.5*(b-a)*cos(M_PI*(2*i+1)/(2.0*n));
}

/* Chebyshev interpolation: sample f at Chebyshev nodes, then Lagrange */
static void hpd_chebyshev_interp(double (*func)(double), double a, double b,
                                  int n, HalaPolyD *r) {
    double nodes[HALA_POLY_MAX_INTERP], vals[HALA_POLY_MAX_INTERP];
    int i;
    if (n > HALA_POLY_MAX_INTERP) n = HALA_POLY_MAX_INTERP;
    hpd_chebyshev_nodes(a, b, n, nodes);
    for (i = 0; i < n; i++) vals[i] = func(nodes[i]);
    hpd_lagrange_interp(nodes, vals, n, r);
}

/* ========================================================================== */
/*  SECTION 9: Orthogonal Polynomials (Chebyshev, Legendre, Hermite, Laguerre)*/
/* ========================================================================== */

static void hpd_chebyshev_T(int n, HalaPolyD *r) {
    HalaPolyD t0, t1, x2, tmp, tmp2;
    int i;
    if (n == 0) { hpd_init(r); r->coeffs[0] = 1.0; return; }
    if (n == 1) { hpd_init(r); r->degree = 1; r->coeffs[1] = 1.0; return; }
    hpd_init(&t0); t0.coeffs[0] = 1.0;
    hpd_init(&t1); t1.degree = 1; t1.coeffs[1] = 1.0;
    hpd_init(&x2); x2.degree = 1; x2.coeffs[1] = 2.0;
    for (i = 2; i <= n; i++) {
        hpd_mul(&x2, &t1, &tmp);
        hpd_sub(&tmp, &t0, &tmp2);
        t0 = t1; t1 = tmp2;
    }
    *r = t1;
}

static void hpd_legendre(int n, HalaPolyD *r) {
    HalaPolyD p0, p1, x_poly, tmp, tmp2, tmp3;
    int i;
    if (n == 0) { hpd_init(r); r->coeffs[0] = 1.0; return; }
    if (n == 1) { hpd_init(r); r->degree = 1; r->coeffs[1] = 1.0; return; }
    hpd_init(&p0); p0.coeffs[0] = 1.0;
    hpd_init(&p1); p1.degree = 1; p1.coeffs[1] = 1.0;
    hpd_init(&x_poly); x_poly.degree = 1; x_poly.coeffs[1] = 1.0;
    for (i = 2; i <= n; i++) {
        hpd_mul(&x_poly, &p1, &tmp);
        hpd_scale(&tmp, (2.0*i - 1.0)/i, &tmp2);
        hpd_scale(&p0, (double)(i - 1)/i, &tmp3);
        hpd_sub(&tmp2, &tmp3, &tmp);
        p0 = p1; p1 = tmp;
    }
    *r = p1;
}

static void hpd_hermite(int n, HalaPolyD *r) {
    HalaPolyD h0, h1, x2, tmp, tmp2, tmp3;
    int i;
    if (n == 0) { hpd_init(r); r->coeffs[0] = 1.0; return; }
    if (n == 1) { hpd_init(r); r->degree = 1; r->coeffs[1] = 2.0; return; }
    hpd_init(&h0); h0.coeffs[0] = 1.0;
    hpd_init(&h1); h1.degree = 1; h1.coeffs[1] = 2.0;
    hpd_init(&x2); x2.degree = 1; x2.coeffs[1] = 2.0;
    for (i = 2; i <= n; i++) {
        hpd_mul(&x2, &h1, &tmp);
        hpd_scale(&h0, 2.0*(i-1), &tmp2);
        hpd_sub(&tmp, &tmp2, &tmp3);
        h0 = h1; h1 = tmp3;
    }
    *r = h1;
}

static void hpd_laguerre(int n, HalaPolyD *r) {
    HalaPolyD l0, l1, tmp, tmp2, tmp3, tmp4, lin;
    int i;
    if (n == 0) { hpd_init(r); r->coeffs[0] = 1.0; return; }
    if (n == 1) { hpd_init(r); r->degree = 1; r->coeffs[0] = 1.0; r->coeffs[1] = -1.0; return; }
    hpd_init(&l0); l0.coeffs[0] = 1.0;
    hpd_init(&l1); l1.degree = 1; l1.coeffs[0] = 1.0; l1.coeffs[1] = -1.0;
    for (i = 2; i <= n; i++) {
        hpd_init(&lin); lin.degree = 1;
        lin.coeffs[0] = (2.0*i - 1.0)/i; lin.coeffs[1] = -1.0/i;
        hpd_mul(&lin, &l1, &tmp);
        hpd_scale(&l0, (double)(i-1)/i, &tmp2);
        hpd_sub(&tmp, &tmp2, &tmp3);
        l0 = l1; l1 = tmp3;
    }
    *r = l1;
}

/* ========================================================================== */
/*  SECTION 10: Sparse Multivariate Polynomial                                */
/* ========================================================================== */

typedef struct {
    int exponents[HALA_POLY_MAX_VARS];
    double coeff;
} HalaMultiTerm;

typedef struct {
    HalaMultiTerm terms[HALA_POLY_MAX_TERMS];
    int n_terms, n_vars;
} HalaMultiPoly;

static void hmp_init(HalaMultiPoly *p, int n_vars) {
    memset(p, 0, sizeof(HalaMultiPoly));
    p->n_vars = n_vars;
}

static int hmp_exp_cmp(const int *a, const int *b, int n_vars) {
    int i;
    for (i = 0; i < n_vars; i++) {
        if (a[i] != b[i]) return a[i] - b[i];
    }
    return 0;
}

/* Graded reverse lexicographic order */
static int hmp_grevlex_cmp(const int *a, const int *b, int n_vars) {
    int sa = 0, sb = 0, i;
    for (i = 0; i < n_vars; i++) { sa += a[i]; sb += b[i]; }
    if (sa != sb) return sa - sb;
    for (i = n_vars - 1; i >= 0; i--) {
        if (a[i] != b[i]) return b[i] - a[i];
    }
    return 0;
}

static void hmp_add_term(HalaMultiPoly *p, const int *exp, double coeff) {
    int i;
    if (fabs(coeff) < HALA_SYM_EPSILON) return;
    for (i = 0; i < p->n_terms; i++) {
        if (hmp_exp_cmp(p->terms[i].exponents, exp, p->n_vars) == 0) {
            p->terms[i].coeff += coeff;
            if (fabs(p->terms[i].coeff) < HALA_SYM_EPSILON) {
                p->terms[i] = p->terms[--p->n_terms];
            }
            return;
        }
    }
    if (p->n_terms < HALA_POLY_MAX_TERMS) {
        memcpy(p->terms[p->n_terms].exponents, exp, sizeof(int) * p->n_vars);
        p->terms[p->n_terms].coeff = coeff;
        p->n_terms++;
    }
}

static void hmp_add(const HalaMultiPoly *a, const HalaMultiPoly *b, HalaMultiPoly *r) {
    int i;
    *r = *a;
    for (i = 0; i < b->n_terms; i++)
        hmp_add_term(r, b->terms[i].exponents, b->terms[i].coeff);
}

static void hmp_sub(const HalaMultiPoly *a, const HalaMultiPoly *b, HalaMultiPoly *r) {
    int i;
    *r = *a;
    for (i = 0; i < b->n_terms; i++)
        hmp_add_term(r, b->terms[i].exponents, -b->terms[i].coeff);
}

static void hmp_mul(const HalaMultiPoly *a, const HalaMultiPoly *b, HalaMultiPoly *r) {
    int i, j, k, exp[HALA_POLY_MAX_VARS];
    hmp_init(r, a->n_vars);
    for (i = 0; i < a->n_terms; i++) {
        for (j = 0; j < b->n_terms; j++) {
            for (k = 0; k < a->n_vars; k++)
                exp[k] = a->terms[i].exponents[k] + b->terms[j].exponents[k];
            hmp_add_term(r, exp, a->terms[i].coeff * b->terms[j].coeff);
        }
    }
}

static double hmp_eval(const HalaMultiPoly *p, const double *vals) {
    double result = 0.0;
    int i, j;
    for (i = 0; i < p->n_terms; i++) {
        double term = p->terms[i].coeff;
        for (j = 0; j < p->n_vars; j++)
            term *= pow(vals[j], p->terms[i].exponents[j]);
        result += term;
    }
    return result;
}

/* Sort terms by grevlex order */
static void hmp_sort(HalaMultiPoly *p) {
    int i, j;
    for (i = 0; i < p->n_terms - 1; i++) {
        for (j = i + 1; j < p->n_terms; j++) {
            if (hmp_grevlex_cmp(p->terms[j].exponents, p->terms[i].exponents, p->n_vars) > 0) {
                HalaMultiTerm tmp = p->terms[i];
                p->terms[i] = p->terms[j];
                p->terms[j] = tmp;
            }
        }
    }
}

/* Leading term (after sorting) */
static HalaMultiTerm hmp_leading_term(const HalaMultiPoly *p) {
    HalaMultiPoly sorted = *p;
    hmp_sort(&sorted);
    return sorted.terms[0];
}

/* ========================================================================== */
/*  SECTION 11: Groebner Basis (Buchberger Algorithm)                         */
/* ========================================================================== */

/* S-polynomial of two multivariate polynomials */
static void hmp_spoly(const HalaMultiPoly *f, const HalaMultiPoly *g,
                       HalaMultiPoly *s) {
    HalaMultiTerm ltf = hmp_leading_term(f);
    HalaMultiTerm ltg = hmp_leading_term(g);
    int lcm_exp[HALA_POLY_MAX_VARS], ef[HALA_POLY_MAX_VARS], eg[HALA_POLY_MAX_VARS];
    HalaMultiPoly mf, mg, tf, tg, tmp1, tmp2;
    int i;
    for (i = 0; i < f->n_vars; i++) {
        lcm_exp[i] = ltf.exponents[i] > ltg.exponents[i] ? ltf.exponents[i] : ltg.exponents[i];
        ef[i] = lcm_exp[i] - ltf.exponents[i];
        eg[i] = lcm_exp[i] - ltg.exponents[i];
    }
    hmp_init(&mf, f->n_vars);
    hmp_add_term(&mf, ef, 1.0 / ltf.coeff);
    hmp_init(&mg, g->n_vars);
    hmp_add_term(&mg, eg, 1.0 / ltg.coeff);
    hmp_mul(&mf, f, &tf);
    hmp_mul(&mg, g, &tg);
    hmp_sub(&tf, &tg, s);
}

/* Multivariate polynomial division: reduce p by divisor, return remainder */
static void hmp_reduce(const HalaMultiPoly *p, const HalaMultiPoly *divisor,
                        HalaMultiPoly *remainder) {
    HalaMultiPoly r = *p;
    HalaMultiTerm lt_div = hmp_leading_term(divisor);
    int changed = 1;
    while (changed) {
        changed = 0;
        hmp_sort(&r);
        int i, j;
        for (i = 0; i < r.n_terms; i++) {
            int divides = 1;
            for (j = 0; j < r.n_vars; j++) {
                if (r.terms[i].exponents[j] < lt_div.exponents[j]) { divides = 0; break; }
            }
            if (divides) {
                int qexp[HALA_POLY_MAX_VARS];
                HalaMultiPoly mono, prod;
                for (j = 0; j < r.n_vars; j++)
                    qexp[j] = r.terms[i].exponents[j] - lt_div.exponents[j];
                hmp_init(&mono, r.n_vars);
                hmp_add_term(&mono, qexp, r.terms[i].coeff / lt_div.coeff);
                hmp_mul(&mono, divisor, &prod);
                hmp_sub(&r, &prod, &r);
                changed = 1;
                break;
            }
        }
    }
    *remainder = r;
}

/* Reduce by a set of polynomials */
static void hmp_reduce_by_set(const HalaMultiPoly *p, const HalaMultiPoly *basis,
                               int n_basis, HalaMultiPoly *remainder) {
    HalaMultiPoly r = *p;
    int changed = 1;
    while (changed) {
        changed = 0;
        int k;
        for (k = 0; k < n_basis; k++) {
            HalaMultiPoly prev = r;
            hmp_reduce(&r, &basis[k], &r);
            if (r.n_terms != prev.n_terms) { changed = 1; break; }
        }
    }
    *remainder = r;
}

/* Buchberger algorithm for Groebner basis */
static int hmp_groebner(HalaMultiPoly *basis, int n, int max_basis) {
    int i, j, pairs[HALA_POLY_MAX_BASIS * HALA_POLY_MAX_BASIS][2];
    int n_pairs = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            pairs[n_pairs][0] = i; pairs[n_pairs][1] = j; n_pairs++;
        }
    while (n_pairs > 0 && n < max_basis) {
        n_pairs--;
        i = pairs[n_pairs][0]; j = pairs[n_pairs][1];
        if (i >= n || j >= n) continue;
        HalaMultiPoly sp, rem;
        hmp_spoly(&basis[i], &basis[j], &sp);
        hmp_reduce_by_set(&sp, basis, n, &rem);
        if (rem.n_terms > 0) {
            basis[n] = rem;
            for (i = 0; i < n; i++) {
                pairs[n_pairs][0] = i; pairs[n_pairs][1] = n; n_pairs++;
            }
            n++;
        }
    }
    return n;
}

/* ========================================================================== */
/*  SECTION 12: Rational Function Field                                       */
/* ========================================================================== */

typedef struct { HalaPolyD num, den; } HalaRatFunc;

static void hrf_init(HalaRatFunc *r) {
    hpd_init(&r->num); hpd_init(&r->den);
    r->den.coeffs[0] = 1.0;
}

static void hrf_simplify(HalaRatFunc *r) {
    HalaPolyD g, q1, q2, rem;
    hpd_gcd(&r->num, &r->den, &g);
    if (!hpd_is_zero(&g) && g.degree > 0) {
        hpd_divmod(&r->num, &g, &q1, &rem); r->num = q1;
        hpd_divmod(&r->den, &g, &q2, &rem); r->den = q2;
    }
    if (hpd_leading(&r->den) < 0) {
        hpd_neg(&r->num, &r->num);
        hpd_neg(&r->den, &r->den);
    }
}

static void hrf_add(const HalaRatFunc *a, const HalaRatFunc *b, HalaRatFunc *r) {
    HalaPolyD t1, t2;
    hpd_mul(&a->num, &b->den, &t1);
    hpd_mul(&b->num, &a->den, &t2);
    hpd_add(&t1, &t2, &r->num);
    hpd_mul(&a->den, &b->den, &r->den);
    hrf_simplify(r);
}

static void hrf_sub(const HalaRatFunc *a, const HalaRatFunc *b, HalaRatFunc *r) {
    HalaPolyD t1, t2;
    hpd_mul(&a->num, &b->den, &t1);
    hpd_mul(&b->num, &a->den, &t2);
    hpd_sub(&t1, &t2, &r->num);
    hpd_mul(&a->den, &b->den, &r->den);
    hrf_simplify(r);
}

static void hrf_mul(const HalaRatFunc *a, const HalaRatFunc *b, HalaRatFunc *r) {
    hpd_mul(&a->num, &b->num, &r->num);
    hpd_mul(&a->den, &b->den, &r->den);
    hrf_simplify(r);
}

static void hrf_div(const HalaRatFunc *a, const HalaRatFunc *b, HalaRatFunc *r) {
    hpd_mul(&a->num, &b->den, &r->num);
    hpd_mul(&a->den, &b->num, &r->den);
    hrf_simplify(r);
}

static double hrf_eval(const HalaRatFunc *r, double x) {
    double d = hpd_eval(&r->den, x);
    if (fabs(d) < HALA_SYM_EPSILON) return 0.0;
    return hpd_eval(&r->num, x) / d;
}

/* Partial fraction decomposition (simple poles only) */
/* Given p(x)/q(x) where deg(p) < deg(q) and poles[] are roots of q */
static int hrf_partial_fractions(const HalaRatFunc *rf, const HalaComplexD *poles,
                                  int n_poles, HalaComplexD *residues) {
    int i;
    for (i = 0; i < n_poles; i++) {
        /* Residue = p(pole_i) / q_prime(pole_i) */
        HalaPolyD dp;
        hpd_derivative(&rf->den, &dp);
        HalaComplexD num_val = hpd_eval_complex(&rf->num, poles[i]);
        HalaComplexD den_val = hpd_eval_complex(&dp, poles[i]);
        residues[i] = hpd_cdiv(num_val, den_val);
    }
    return n_poles;
}

/* ========================================================================== */
/*  SECTION 13: Gaussian Elimination with Partial Pivoting                    */
/* ========================================================================== */

/* Solve Ax = b, n x n system. Returns 0 on success, -1 on singular. */
static int hpd_gauss_solve(double A[], double b[], double x[], int n) {
    int i, j, k, pivot;
    double factor;
    /* Forward elimination */
    for (i = 0; i < n; i++) {
        pivot = i;
        for (j = i + 1; j < n; j++)
            if (fabs(A[j*n+i]) > fabs(A[pivot*n+i])) pivot = j;
        if (fabs(A[pivot*n+i]) < HALA_SYM_EPSILON) return -1;
        if (pivot != i) {
            for (k = 0; k < n; k++) {
                double tmp = A[i*n+k]; A[i*n+k] = A[pivot*n+k]; A[pivot*n+k] = tmp;
            }
            { double tmp = b[i]; b[i] = b[pivot]; b[pivot] = tmp; }
        }
        for (j = i + 1; j < n; j++) {
            factor = A[j*n+i] / A[i*n+i];
            for (k = i; k < n; k++) A[j*n+k] -= factor * A[i*n+k];
            b[j] -= factor * b[i];
        }
    }
    /* Back substitution */
    for (i = n - 1; i >= 0; i--) {
        x[i] = b[i];
        for (j = i + 1; j < n; j++) x[i] -= A[i*n+j] * x[j];
        x[i] /= A[i*n+i];
    }
    return 0;
}

/* Matrix inverse via Gauss-Jordan. Returns 0 on success. */
static int hpd_matrix_inverse(const double A[], double inv[], int n) {
    double aug[HALA_POLY_MAX_SYSTEM * HALA_POLY_MAX_SYSTEM * 2];
    int i, j, k, pivot;
    if (n > HALA_POLY_MAX_SYSTEM) return -1;
    for (i = 0; i < n; i++) {
        for (j = 0; j < n; j++) aug[i*(2*n)+j] = A[i*n+j];
        for (j = 0; j < n; j++) aug[i*(2*n)+n+j] = (i == j) ? 1.0 : 0.0;
    }
    for (i = 0; i < n; i++) {
        pivot = i;
        for (j = i+1; j < n; j++)
            if (fabs(aug[j*(2*n)+i]) > fabs(aug[pivot*(2*n)+i])) pivot = j;
        if (fabs(aug[pivot*(2*n)+i]) < HALA_SYM_EPSILON) return -1;
        if (pivot != i)
            for (k = 0; k < 2*n; k++) {
                double tmp = aug[i*(2*n)+k]; aug[i*(2*n)+k] = aug[pivot*(2*n)+k]; aug[pivot*(2*n)+k] = tmp;
            }
        double diag = aug[i*(2*n)+i];
        for (k = 0; k < 2*n; k++) aug[i*(2*n)+k] /= diag;
        for (j = 0; j < n; j++) {
            if (j == i) continue;
            double factor = aug[j*(2*n)+i];
            for (k = 0; k < 2*n; k++) aug[j*(2*n)+k] -= factor * aug[i*(2*n)+k];
        }
    }
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++) inv[i*n+j] = aug[i*(2*n)+n+j];
    return 0;
}

/* LU decomposition with partial pivoting */
static int hpd_lu_decompose(const double A[], double L[], double U[], int perm[], int n) {
    int i, j, k, pivot;
    double temp[HALA_POLY_MAX_SYSTEM * HALA_POLY_MAX_SYSTEM];
    if (n > HALA_POLY_MAX_SYSTEM) return -1;
    memcpy(temp, A, sizeof(double)*n*n);
    for (i = 0; i < n; i++) perm[i] = i;
    memset(L, 0, sizeof(double)*n*n);
    memset(U, 0, sizeof(double)*n*n);
    for (i = 0; i < n; i++) {
        pivot = i;
        for (j = i+1; j < n; j++)
            if (fabs(temp[j*n+i]) > fabs(temp[pivot*n+i])) pivot = j;
        if (fabs(temp[pivot*n+i]) < HALA_SYM_EPSILON) return -1;
        if (pivot != i) {
            int tp = perm[i]; perm[i] = perm[pivot]; perm[pivot] = tp;
            for (k = 0; k < n; k++) {
                double t = temp[i*n+k]; temp[i*n+k] = temp[pivot*n+k]; temp[pivot*n+k] = t;
            }
        }
        L[i*n+i] = 1.0;
        for (j = i; j < n; j++) U[i*n+j] = temp[i*n+j];
        for (j = i+1; j < n; j++) {
            L[j*n+i] = temp[j*n+i] / U[i*n+i];
            for (k = i; k < n; k++)
                temp[j*n+k] -= L[j*n+i] * U[i*n+k];
        }
    }
    return 0;
}

/* ========================================================================== */
/*  SECTION 14: Newton Method and Bisection                                   */
/* ========================================================================== */

/* Newton method for single polynomial root near x0 */
static double hpd_newton(const HalaPolyD *p, double x0) {
    HalaPolyD dp;
    double x = x0;
    int i;
    hpd_derivative(p, &dp);
    for (i = 0; i < HALA_SYM_NEWTON_MAX_ITER; i++) {
        double fx = hpd_eval(p, x);
        double dfx = hpd_eval(&dp, x);
        if (fabs(dfx) < HALA_SYM_EPSILON) break;
        double dx = fx / dfx;
        x -= dx;
        if (fabs(dx) < HALA_SYM_NEWTON_TOL) break;
    }
    return x;
}

/* Newton method for general function */
static double hpd_newton_func(double (*f)(double), double (*df)(double), double x0) {
    double x = x0;
    int i;
    for (i = 0; i < HALA_SYM_NEWTON_MAX_ITER; i++) {
        double fx = f(x);
        double dfx = df(x);
        if (fabs(dfx) < HALA_SYM_EPSILON) break;
        double dx = fx / dfx;
        x -= dx;
        if (fabs(dx) < HALA_SYM_NEWTON_TOL) break;
    }
    return x;
}

/* Newton method for n-dimensional system F(x) = 0 */
/* F: R^n -> R^n, J: Jacobian n x n */
static int hpd_newton_system(void (*F)(const double*, double*, int),
                              void (*J)(const double*, double*, int),
                              double x[], int n, int max_iter, double tol) {
    double fx[HALA_POLY_MAX_SYSTEM], jac[HALA_POLY_MAX_SYSTEM * HALA_POLY_MAX_SYSTEM];
    double dx[HALA_POLY_MAX_SYSTEM], neg_fx[HALA_POLY_MAX_SYSTEM];
    int i, iter;
    if (n > HALA_POLY_MAX_SYSTEM) return -1;
    for (iter = 0; iter < max_iter; iter++) {
        F(x, fx, n);
        J(x, jac, n);
        for (i = 0; i < n; i++) neg_fx[i] = -fx[i];
        if (hpd_gauss_solve(jac, neg_fx, dx, n) != 0) return -1;
        double norm = 0.0;
        for (i = 0; i < n; i++) { x[i] += dx[i]; norm += dx[i]*dx[i]; }
        if (sqrt(norm) < tol) return iter + 1;
    }
    return max_iter;
}

/* Bisection method */
static double hpd_bisect(double (*f)(double), double a, double b, double tol) {
    double fa = f(a), mid, fm;
    int i;
    for (i = 0; i < HALA_POLY_BISECT_MAX; i++) {
        mid = (a + b) * 0.5;
        if (fabs(b - a) < tol) return mid;
        fm = f(mid);
        if (fabs(fm) < HALA_SYM_EPSILON) return mid;
        if (fa * fm < 0) b = mid; else { a = mid; fa = fm; }
    }
    return (a + b) * 0.5;
}

/* Bisection for polynomial */
static double hpd_bisect_poly(const HalaPolyD *p, double a, double b, double tol) {
    double fa = hpd_eval(p, a), mid, fm;
    int i;
    for (i = 0; i < HALA_POLY_BISECT_MAX; i++) {
        mid = (a + b) * 0.5;
        if (fabs(b - a) < tol) return mid;
        fm = hpd_eval(p, mid);
        if (fabs(fm) < HALA_SYM_EPSILON) return mid;
        if (fa * fm < 0) b = mid; else { a = mid; fa = fm; }
    }
    return (a + b) * 0.5;
}

/* Secant method */
static double hpd_secant(double (*f)(double), double x0, double x1, double tol) {
    double f0 = f(x0), f1 = f(x1), x2;
    int i;
    for (i = 0; i < HALA_SYM_NEWTON_MAX_ITER; i++) {
        if (fabs(f1 - f0) < HALA_SYM_EPSILON) break;
        x2 = x1 - f1 * (x1 - x0) / (f1 - f0);
        if (fabs(x2 - x1) < tol) return x2;
        x0 = x1; f0 = f1;
        x1 = x2; f1 = f(x2);
    }
    return x1;
}

/* ========================================================================== */
/*  SECTION 15: Symbolic Expression Helpers                                   */
/* ========================================================================== */

/* Expand (x + a)^n into polynomial */
static void hpd_expand_binomial(double a, int n, HalaPolyD *r) {
    HalaPolyD base;
    hpd_init(&base); base.degree = 1;
    base.coeffs[0] = a; base.coeffs[1] = 1.0;
    hpd_pow(&base, n, r);
}

/* Collect like terms: just trim (already handled by representation) */
static void hpd_collect(HalaPolyD *p) { hpd_trim(p); }

/* Substitute x = val into polynomial, return scalar */
static double hpd_substitute(const HalaPolyD *p, double val) {
    return hpd_eval(p, val);
}

/* Substitute x = q(x) into p(x), return composition */
static void hpd_substitute_poly(const HalaPolyD *p, const HalaPolyD *q, HalaPolyD *r) {
    hpd_compose(p, q, r);
}

/* Definite integral of p from a to b */
static double hpd_definite_integral(const HalaPolyD *p, double a, double b) {
    HalaPolyD integ;
    hpd_integral(p, 0.0, &integ);
    return hpd_eval(&integ, b) - hpd_eval(&integ, a);
}

/* Nth derivative */
static void hpd_nth_derivative(const HalaPolyD *p, int n, HalaPolyD *r) {
    int i;
    *r = *p;
    for (i = 0; i < n; i++) {
        HalaPolyD tmp;
        hpd_derivative(r, &tmp);
        *r = tmp;
    }
}

/* Taylor expansion of polynomial p around point a, up to degree n */
static void hpd_taylor(const HalaPolyD *p, double a, int n, HalaPolyD *r) {
    HalaPolyD dk;
    double factorial = 1.0;
    int k;
    hpd_init(r);
    dk = *p;
    for (k = 0; k <= n && k <= p->degree; k++) {
        if (k > 0) factorial *= k;
        r->coeffs[k] = hpd_eval(&dk, a) / factorial;
        if (k <= p->degree) {
            HalaPolyD tmp;
            hpd_derivative(&dk, &tmp);
            dk = tmp;
        }
    }
    r->degree = (n < p->degree) ? n : p->degree;
    hpd_trim(r);
}

/* ========================================================================== */
/*  SECTION 16: Pattern Matching for Trig / Log Identities                    */
/* ========================================================================== */

typedef enum {
    HALA_IDENT_NONE = 0,
    HALA_IDENT_SIN2_COS2,     /* sin^2 + cos^2 = 1 */
    HALA_IDENT_DOUBLE_ANGLE,  /* sin(2x) = 2 sin(x) cos(x) */
    HALA_IDENT_LOG_PRODUCT,   /* log(ab) = log(a) + log(b) */
    HALA_IDENT_LOG_POWER,     /* log(a^n) = n log(a) */
    HALA_IDENT_EXP_SUM,       /* e^(a+b) = e^a * e^b */
    HALA_IDENT_EULER,         /* e^(ix) = cos(x) + i sin(x) */
} HalaIdentityType;

typedef struct {
    HalaIdentityType type;
    double params[4];
    int matched;
} HalaIdentityMatch;

/* Check if polynomial coefficients match sin^2 + cos^2 pattern */
/* This is a simplified pattern matcher for demonstration */
static int hpd_match_pythagorean(const double *vals, int n, HalaIdentityMatch *m) {
    /* Check if two values sum to 1.0 (potential sin^2 + cos^2) */
    int i, j;
    for (i = 0; i < n; i++) {
        for (j = i + 1; j < n; j++) {
            if (fabs(vals[i] + vals[j] - 1.0) < HALA_SYM_EPSILON) {
                m->type = HALA_IDENT_SIN2_COS2;
                m->params[0] = vals[i];
                m->params[1] = vals[j];
                m->matched = 1;
                return 1;
            }
        }
    }
    m->matched = 0;
    return 0;
}

/* Numerical identity verification */
static int hpd_verify_identity(double (*lhs)(double), double (*rhs)(double),
                                double a, double b, int n_samples, double tol) {
    int i;
    for (i = 0; i < n_samples; i++) {
        double x = a + (b - a) * i / (double)(n_samples - 1);
        if (fabs(lhs(x) - rhs(x)) > tol) return 0;
    }
    return 1;
}

/* ========================================================================== */
/*  SECTION 17: Polynomial I/O and Formatting                                 */
/* ========================================================================== */

static int hpd_sprint(const HalaPolyD *p, char *buf, int bufsize) {
    int i, pos = 0, first = 1;
    if (hpd_is_zero(p)) { pos += snprintf(buf + pos, bufsize - pos, "0"); return pos; }
    for (i = p->degree; i >= 0; i--) {
        double c = p->coeffs[i];
        if (fabs(c) < HALA_SYM_EPSILON) continue;
        if (!first && c > 0) pos += snprintf(buf + pos, bufsize - pos, " + ");
        else if (!first && c < 0) { pos += snprintf(buf + pos, bufsize - pos, " - "); c = -c; }
        else if (first && c < 0) { pos += snprintf(buf + pos, bufsize - pos, "-"); c = -c; }
        if (i == 0 || fabs(c - 1.0) > HALA_SYM_EPSILON)
            pos += snprintf(buf + pos, bufsize - pos, "%g", c);
        if (i == 1) pos += snprintf(buf + pos, bufsize - pos, "x");
        else if (i > 1) pos += snprintf(buf + pos, bufsize - pos, "x^%d", i);
        first = 0;
    }
    return pos;
}

static void hpd_print(const HalaPolyD *p) {
    char buf[2048];
    hpd_sprint(p, buf, sizeof(buf));
    printf("%s\n", buf);
}

/* ========================================================================== */
/*  SECTION 18: Comprehensive Root Finder Dispatcher                          */
/* ========================================================================== */

static int hpd_find_all_roots(const HalaPolyD *p, HalaComplexD roots[]) {
    int n = p->degree;
    if (n <= 0) return 0;
    if (n == 1) {
        roots[0] = hpd_c(-p->coeffs[0] / p->coeffs[1], 0);
        return 1;
    }
    if (n == 2)
        return hpd_solve_quadratic(p->coeffs[2], p->coeffs[1], p->coeffs[0], roots);
    if (n == 3)
        return hpd_solve_cubic(p->coeffs[3], p->coeffs[2], p->coeffs[1], p->coeffs[0], roots);
    if (n == 4)
        return hpd_solve_quartic(p->coeffs[4], p->coeffs[3], p->coeffs[2],
                                 p->coeffs[1], p->coeffs[0], roots);
    hpd_durand_kerner(p, roots, n);
    return n;
}

static int hpd_find_real_roots(const HalaPolyD *p, double real_roots[], double tol) {
    HalaComplexD croots[HALA_SYM_POLY_MAX_DEGREE];
    int n = hpd_find_all_roots(p, croots);
    int count = 0, i;
    for (i = 0; i < n; i++) {
        if (fabs(croots[i].im) < tol)
            real_roots[count++] = croots[i].re;
    }
    return count;
}

/* ========================================================================== */
/*  SECTION 19: Polynomial Norms and Distance                                 */
/* ========================================================================== */

static double hpd_norm_l2(const HalaPolyD *p) {
    double s = 0.0; int i;
    for (i = 0; i <= p->degree; i++) s += p->coeffs[i] * p->coeffs[i];
    return sqrt(s);
}

static double hpd_norm_linf(const HalaPolyD *p) {
    double mx = 0.0; int i;
    for (i = 0; i <= p->degree; i++)
        if (fabs(p->coeffs[i]) > mx) mx = fabs(p->coeffs[i]);
    return mx;
}

static double hpd_distance(const HalaPolyD *a, const HalaPolyD *b) {
    HalaPolyD diff;
    hpd_sub(a, b, &diff);
    return hpd_norm_l2(&diff);
}

/* ========================================================================== */
/*  SECTION 20: Polynomial Shift, Reverse, Bounds                             */
/* ========================================================================== */

static void hpd_shift(const HalaPolyD *p, double h, HalaPolyD *r) {
    HalaPolyD xph;
    hpd_init(&xph); xph.degree = 1;
    xph.coeffs[0] = h; xph.coeffs[1] = 1.0;
    hpd_compose(p, &xph, r);
}

/* ========================================================================== */
/*  END OF hala_symbolic_poly.c                                               */
/* ========================================================================== */
