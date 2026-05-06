/**
 * hala_numeric_poly.c -- Polynomial operations
 *
 * Pure C11, self-contained. Implements:
 *   - Horner evaluation (single & batch)
 *   - Polynomial fit (least squares via normal equations)
 *   - Derivative & integral of polynomial
 *   - Polynomial multiplication & addition
 *   - Root finding (companion matrix eigenvalue via QR iteration)
 *   - Chebyshev nodes
 *
 * Copyright (c) HaLa Project
 */

#include "hala_numeric.h"
#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ================================================================== */
/*  Polynomial Evaluation (Horner's method)                            */
/*  coeffs[0]*x^(n-1) + coeffs[1]*x^(n-2) + ... + coeffs[n-1]       */
/* ================================================================== */

double hala_poly_eval(const double *coeffs, int n, double x)
{
    if (n <= 0) return 0.0;
    double result = coeffs[0];
    for (int i = 1; i < n; i++)
        result = result * x + coeffs[i];
    return result;
}

void hala_poly_eval_batch(const double *coeffs, int n,
                           const double *x, double *y, int nx)
{
    for (int k = 0; k < nx; k++)
        y[k] = hala_poly_eval(coeffs, n, x[k]);
}

/* ================================================================== */
/*  Polynomial Fit (Least Squares via Normal Equations)                */
/*  Fits p(x) = c[0]*x^d + c[1]*x^(d-1) + ... + c[d]               */
/* ================================================================== */

void hala_poly_fit(const double *x, const double *y, int n,
                    int degree, double *coeffs)
{
    int p = degree + 1;

    /* Build Vandermonde-like system: A^T A c = A^T y */
    double *ATA = (double *)calloc(p * p, sizeof(double));
    double *ATy = (double *)calloc(p, sizeof(double));
    if (!ATA || !ATy) { free(ATA); free(ATy); return; }

    /* Precompute x powers */
    for (int i = 0; i < n; i++) {
        double *xpow = (double *)malloc(p * sizeof(double));
        if (!xpow) { free(ATA); free(ATy); return; }
        xpow[degree] = 1.0;
        for (int j = degree - 1; j >= 0; j--)
            xpow[j] = xpow[j + 1] * x[i];

        for (int r = 0; r < p; r++) {
            for (int c = 0; c < p; c++)
                ATA[r * p + c] += xpow[r] * xpow[c];
            ATy[r] += xpow[r] * y[i];
        }
        free(xpow);
    }

    /* Solve via Gaussian elimination */
    double *aug = (double *)malloc(p * (p + 1) * sizeof(double));
    if (!aug) { free(ATA); free(ATy); return; }

    for (int i = 0; i < p; i++) {
        memcpy(aug + i * (p + 1), ATA + i * p, p * sizeof(double));
        aug[i * (p + 1) + p] = ATy[i];
    }

    for (int col = 0; col < p; col++) {
        int max_row = col;
        double max_val = fabs(aug[col * (p + 1) + col]);
        for (int row = col + 1; row < p; row++) {
            double v = fabs(aug[row * (p + 1) + col]);
            if (v > max_val) { max_val = v; max_row = row; }
        }
        if (max_row != col) {
            for (int j = 0; j <= p; j++) {
                double tmp = aug[col * (p + 1) + j];
                aug[col * (p + 1) + j] = aug[max_row * (p + 1) + j];
                aug[max_row * (p + 1) + j] = tmp;
            }
        }
        if (fabs(aug[col * (p + 1) + col]) < 1e-14) continue;
        for (int row = col + 1; row < p; row++) {
            double factor = aug[row * (p + 1) + col] / aug[col * (p + 1) + col];
            for (int j = col; j <= p; j++)
                aug[row * (p + 1) + j] -= factor * aug[col * (p + 1) + j];
        }
    }

    for (int i = p - 1; i >= 0; i--) {
        coeffs[i] = aug[i * (p + 1) + p];
        for (int j = i + 1; j < p; j++)
            coeffs[i] -= aug[i * (p + 1) + j] * coeffs[j];
        if (fabs(aug[i * (p + 1) + i]) > 1e-14)
            coeffs[i] /= aug[i * (p + 1) + i];
    }

    free(ATA); free(ATy); free(aug);
}

/* ================================================================== */
/*  Polynomial Derivative                                              */
/*  Input:  c[0]*x^(n-1) + ... + c[n-1]                              */
/*  Output: (n-1)*c[0]*x^(n-2) + ... + c[n-2]  (n-1 coefficients)   */
/* ================================================================== */

void hala_poly_deriv(const double *coeffs, int n, double *dcoeffs)
{
    for (int i = 0; i < n - 1; i++)
        dcoeffs[i] = coeffs[i] * (n - 1 - i);
}

/* ================================================================== */
/*  Polynomial Integral                                                */
/*  Output has n+1 coefficients, constant term = 0                    */
/* ================================================================== */

void hala_poly_integ(const double *coeffs, int n, double *icoeffs)
{
    for (int i = 0; i < n; i++)
        icoeffs[i] = coeffs[i] / (n - i);
    icoeffs[n] = 0.0;
}

/* ================================================================== */
/*  Polynomial Multiplication                                          */
/*  c = a * b, where len(c) = na + nb - 1                            */
/* ================================================================== */

void hala_poly_mul(const double *a, int na, const double *b, int nb,
                    double *c)
{
    int nc = na + nb - 1;
    memset(c, 0, nc * sizeof(double));
    for (int i = 0; i < na; i++)
        for (int j = 0; j < nb; j++)
            c[i + j] += a[i] * b[j];
}

/* ================================================================== */
/*  Polynomial Addition                                                */
/* ================================================================== */

void hala_poly_add(const double *a, int na, const double *b, int nb,
                    double *c, int *nc)
{
    int max_n = na > nb ? na : nb;
    *nc = max_n;
    memset(c, 0, max_n * sizeof(double));

    /* Align to the right (lower-order terms) */
    for (int i = 0; i < na; i++)
        c[max_n - na + i] += a[i];
    for (int i = 0; i < nb; i++)
        c[max_n - nb + i] += b[i];
}

/* ================================================================== */
/*  Polynomial Roots (Companion Matrix + QR Iteration)                 */
/*  Returns number of roots found. roots_re/roots_im have n-1 entries */
/* ================================================================== */

int hala_poly_roots(const double *coeffs, int n, double *roots_re, double *roots_im)
{
    if (n <= 1) return 0;
    int deg = n - 1;

    /* Normalize: leading coefficient = 1 */
    if (fabs(coeffs[0]) < 1e-30) return 0;

    /* Build companion matrix (deg x deg) */
    double *C = (double *)calloc(deg * deg, sizeof(double));
    if (!C) return 0;

    for (int i = 0; i < deg; i++)
        C[0 * deg + i] = -coeffs[i + 1] / coeffs[0];
    for (int i = 1; i < deg; i++)
        C[i * deg + i - 1] = 1.0;

    /* QR iteration (Francis double-shift for real Schur form) */
    /* Simplified: use basic QR iteration with shifts */
    double *H = (double *)malloc(deg * deg * sizeof(double));
    double *Q = (double *)malloc(deg * deg * sizeof(double));
    double *R = (double *)malloc(deg * deg * sizeof(double));
    if (!H || !Q || !R) { free(C); free(H); free(Q); free(R); return 0; }

    memcpy(H, C, deg * deg * sizeof(double));

    /* Hessenberg reduction first (Householder) */
    for (int k = 0; k < deg - 2; k++) {
        /* Compute Householder vector for column k below diagonal */
        double norm = 0.0;
        for (int i = k + 1; i < deg; i++)
            norm += H[i * deg + k] * H[i * deg + k];
        norm = sqrt(norm);

        if (norm < 1e-15) continue;

        double sign = H[(k + 1) * deg + k] >= 0 ? 1.0 : -1.0;
        double alpha = -sign * norm;
        double *v = (double *)calloc(deg, sizeof(double));
        if (!v) continue;

        v[k + 1] = H[(k + 1) * deg + k] - alpha;
        for (int i = k + 2; i < deg; i++) v[i] = H[i * deg + k];

        double vnorm = 0.0;
        for (int i = k + 1; i < deg; i++) vnorm += v[i] * v[i];
        if (vnorm < 1e-30) { free(v); continue; }

        double beta = 2.0 / vnorm;

        /* H = (I - beta*v*v^T) * H */
        for (int j = k; j < deg; j++) {
            double dot = 0.0;
            for (int i = k + 1; i < deg; i++) dot += v[i] * H[i * deg + j];
            for (int i = k + 1; i < deg; i++) H[i * deg + j] -= beta * v[i] * dot;
        }
        /* H = H * (I - beta*v*v^T) */
        for (int i = 0; i < deg; i++) {
            double dot = 0.0;
            for (int j = k + 1; j < deg; j++) dot += H[i * deg + j] * v[j];
            for (int j = k + 1; j < deg; j++) H[i * deg + j] -= beta * dot * v[j];
        }
        free(v);
    }

    /* QR iteration on upper Hessenberg matrix */
    int max_qr_iter = 200 * deg;
    int nn = deg;

    for (int iter = 0; iter < max_qr_iter && nn > 0; iter++) {
        /* Check for convergence of last subdiagonal element */
        if (nn >= 2 && fabs(H[(nn - 1) * deg + nn - 2]) <
            1e-14 * (fabs(H[(nn - 2) * deg + nn - 2]) + fabs(H[(nn - 1) * deg + nn - 1]))) {
            /* 1x1 block converged */
            roots_re[nn - 1] = H[(nn - 1) * deg + nn - 1];
            roots_im[nn - 1] = 0.0;
            nn--;
            continue;
        }

        if (nn >= 3 && fabs(H[(nn - 2) * deg + nn - 3]) <
            1e-14 * (fabs(H[(nn - 3) * deg + nn - 3]) + fabs(H[(nn - 2) * deg + nn - 2]))) {
            /* 2x2 block: extract eigenvalues */
            double a11 = H[(nn - 2) * deg + nn - 2];
            double a12 = H[(nn - 2) * deg + nn - 1];
            double a21 = H[(nn - 1) * deg + nn - 2];
            double a22 = H[(nn - 1) * deg + nn - 1];
            double tr = a11 + a22;
            double det = a11 * a22 - a12 * a21;
            double disc = tr * tr - 4.0 * det;
            if (disc >= 0) {
                double sq = sqrt(disc);
                roots_re[nn - 1] = 0.5 * (tr + sq); roots_im[nn - 1] = 0.0;
                roots_re[nn - 2] = 0.5 * (tr - sq); roots_im[nn - 2] = 0.0;
            } else {
                double sq = sqrt(-disc);
                roots_re[nn - 1] = 0.5 * tr; roots_im[nn - 1] =  0.5 * sq;
                roots_re[nn - 2] = 0.5 * tr; roots_im[nn - 2] = -0.5 * sq;
            }
            nn -= 2;
            continue;
        }

        /* Wilkinson shift */
        double shift;
        if (nn >= 2) {
            double a = H[(nn - 2) * deg + nn - 2];
            double b = H[(nn - 2) * deg + nn - 1];
            double c = H[(nn - 1) * deg + nn - 2];
            double d = H[(nn - 1) * deg + nn - 1];
            double tr = a + d;
            double det = a * d - b * c;
            double disc = tr * tr - 4.0 * det;
            if (disc >= 0) {
                double s1 = 0.5 * (tr + sqrt(disc));
                double s2 = 0.5 * (tr - sqrt(disc));
                shift = fabs(s1 - d) < fabs(s2 - d) ? s1 : s2;
            } else {
                shift = d;
            }
        } else {
            shift = H[0];
        }

        /* Apply shift */
        for (int i = 0; i < nn; i++) H[i * deg + i] -= shift;

        /* QR step via Givens rotations on upper Hessenberg */
        for (int i = 0; i < nn - 1; i++) {
            double a = H[i * deg + i];
            double b = H[(i + 1) * deg + i];
            double r = sqrt(a * a + b * b);
            if (r < 1e-30) continue;
            double cs = a / r, sn = b / r;

            /* Apply G^T * H (rows i, i+1) */
            for (int j = 0; j < nn; j++) {
                double t1 = H[i * deg + j];
                double t2 = H[(i + 1) * deg + j];
                H[i * deg + j]       =  cs * t1 + sn * t2;
                H[(i + 1) * deg + j] = -sn * t1 + cs * t2;
            }
            /* Apply H * G (cols i, i+1) */
            int lim = (i + 3 < nn) ? i + 3 : nn;
            for (int j = 0; j < lim; j++) {
                double t1 = H[j * deg + i];
                double t2 = H[j * deg + i + 1];
                H[j * deg + i]     =  cs * t1 + sn * t2;
                H[j * deg + i + 1] = -sn * t1 + cs * t2;
            }
        }

        /* Remove shift */
        for (int i = 0; i < nn; i++) H[i * deg + i] += shift;
    }

    /* Handle remaining 1x1 block */
    if (nn == 1) {
        roots_re[0] = H[0];
        roots_im[0] = 0.0;
    }

    free(C); free(H); free(Q); free(R);
    return deg;
}

/* ================================================================== */
/*  Chebyshev Nodes                                                    */
/* ================================================================== */

void hala_poly_chebyshev_nodes(double a, double b, int n, double *nodes)
{
    for (int i = 0; i < n; i++) {
        double theta = M_PI * (2.0 * i + 1.0) / (2.0 * n);
        nodes[i] = 0.5 * (a + b) + 0.5 * (b - a) * cos(theta);
    }
}

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
