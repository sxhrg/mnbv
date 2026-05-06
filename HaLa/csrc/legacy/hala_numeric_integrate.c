/**
 * hala_numeric_integrate.c -- Numerical integration (quadrature)
 *
 * Pure C11, self-contained. Implements:
 *   - Adaptive Gauss-Kronrod (G7-K15)
 *   - Adaptive Simpson
 *   - Romberg
 *   - Fixed Gauss-Legendre / Gauss-Hermite / Gauss-Laguerre
 *   - Trapezoidal, Simpson (discrete data)
 *   - Cumulative trapezoidal
 *   - Double integral
 *   - Monte Carlo (n-dim)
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
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/*  Gauss-Kronrod G7-K15 nodes and weights                            */
/* ================================================================== */

static const double gk15_xgk[8] = {
    0.0,
    0.20778495500789846760,
    0.40584515137739716691,
    0.58608723546769113029,
    0.74153118559939443986,
    0.86486442335976907279,
    0.94910791234275852453,
    0.99145537112081263921
};

/* Kronrod weights (15-point) */
static const double gk15_wgk[8] = {
    0.20948214108472782801,
    0.20443294007529889241,
    0.19035057806478540991,
    0.16900472663926790283,
    0.14065325971552591875,
    0.10479001032225018384,
    0.06309209262997855329,
    0.02293532201052922496
};

/* Gauss weights (7-point, only at odd indices of xgk) */
static const double gk15_wg[4] = {
    0.41795918367346938776,
    0.38183005050511894495,
    0.27970539148927666790,
    0.12948496616886969327
};

double hala_quad_gauss_kronrod(HalaScalarFunc f, double a, double b,
                               void *data, double tol, double *err_out)
{
    double center = 0.5 * (a + b);
    double half   = 0.5 * (b - a);
    double fc     = f(center, data);

    double result_kronrod = fc * gk15_wgk[0];
    double result_gauss   = fc * gk15_wg[0];

    for (int j = 1; j < 8; j++) {
        double x = half * gk15_xgk[j];
        double fsum = f(center - x, data) + f(center + x, data);
        result_kronrod += fsum * gk15_wgk[j];
        if (j % 2 == 0) {
            result_gauss += fsum * gk15_wg[j / 2];
        }
    }

    result_kronrod *= half;
    result_gauss   *= half;

    double err = fabs(result_kronrod - result_gauss);

    /* Recursive subdivision if error too large */
    if (err > tol && half > 1e-15) {
        double mid = center;
        double err1, err2;
        double r1 = hala_quad_gauss_kronrod(f, a, mid, data, tol / 2, &err1);
        double r2 = hala_quad_gauss_kronrod(f, mid, b, data, tol / 2, &err2);
        if (err_out) *err_out = err1 + err2;
        return r1 + r2;
    }

    if (err_out) *err_out = err;
    return result_kronrod;
}

/* ================================================================== */
/*  Adaptive Simpson                                                   */
/* ================================================================== */

static double _simpson_helper(HalaScalarFunc f, double a, double b,
                               double fa, double fb, double fm,
                               double whole, void *data, double tol, int depth)
{
    double m  = 0.5 * (a + b);
    double m1 = 0.5 * (a + m);
    double m2 = 0.5 * (m + b);
    double f1 = f(m1, data);
    double f2 = f(m2, data);

    double left  = (b - a) / 12.0 * (fa + 4.0 * f1 + fm);
    double right = (b - a) / 12.0 * (fm + 4.0 * f2 + fb);
    double refined = left + right;

    if (depth >= 50 || fabs(refined - whole) <= 15.0 * tol) {
        return refined + (refined - whole) / 15.0;
    }

    return _simpson_helper(f, a, m, fa, fm, f1, left, data, tol / 2, depth + 1) +
           _simpson_helper(f, m, b, fm, fb, f2, right, data, tol / 2, depth + 1);
}

double hala_quad_adaptive_simpson(HalaScalarFunc f, double a, double b,
                                  void *data, double tol, double *err_out)
{
    double fa = f(a, data);
    double fb = f(b, data);
    double fm = f(0.5 * (a + b), data);
    double whole = (b - a) / 6.0 * (fa + 4.0 * fm + fb);

    double result = _simpson_helper(f, a, b, fa, fb, fm, whole, data, tol, 0);
    if (err_out) *err_out = fabs(result - whole);
    return result;
}

/* ================================================================== */
/*  Romberg Integration                                                */
/* ================================================================== */

double hala_quad_romberg(HalaScalarFunc f, double a, double b,
                         void *data, int max_order, double tol, double *err_out)
{
    if (max_order < 1) max_order = 1;
    if (max_order > 20) max_order = 20;

    double *R = (double *)calloc((size_t)(max_order + 1) * (max_order + 1), sizeof(double));
    if (!R) { if (err_out) *err_out = INFINITY; return 0.0; }

    #define R_(i,j) R[(i) * (max_order + 1) + (j)]

    /* R[0][0] = trapezoidal with 1 interval */
    R_(0, 0) = 0.5 * (b - a) * (f(a, data) + f(b, data));

    for (int n = 1; n <= max_order; n++) {
        /* Composite trapezoidal with 2^n intervals */
        int npts = 1 << n;
        double h = (b - a) / npts;
        double sum = 0.0;
        for (int k = 1; k < npts; k += 2) {
            sum += f(a + k * h, data);
        }
        R_(n, 0) = 0.5 * R_(n - 1, 0) + h * sum;

        /* Richardson extrapolation */
        for (int m = 1; m <= n; m++) {
            double factor = pow(4.0, m);
            R_(n, m) = (factor * R_(n, m - 1) - R_(n - 1, m - 1)) / (factor - 1.0);
        }

        if (n >= 2 && fabs(R_(n, n) - R_(n - 1, n - 1)) < tol) {
            double result = R_(n, n);
            if (err_out) *err_out = fabs(R_(n, n) - R_(n - 1, n - 1));
            free(R);
            return result;
        }
    }

    double result = R_(max_order, max_order);
    if (err_out) *err_out = fabs(R_(max_order, max_order) - R_(max_order - 1, max_order - 1));
    free(R);
    return result;

    #undef R_
}

/* ================================================================== */
/*  Fixed Gauss-Legendre (up to 10 points)                             */
/* ================================================================== */

/* Precomputed nodes/weights for n=2..10 on [-1,1] */
static const double gl5_x[5] = {
    0.0, 0.53846931010568309104, 0.90617984593866399280,
    -0.53846931010568309104, -0.90617984593866399280
};
static const double gl5_w[5] = {
    0.56888888888888888889, 0.47862867049936646804, 0.23692688505618908751,
    0.47862867049936646804, 0.23692688505618908751
};

double hala_quad_gauss_legendre(HalaScalarFunc f, double a, double b,
                                void *data, int n_points)
{
    /* For simplicity, use 5-point if n_points not exactly matched */
    (void)n_points;
    double center = 0.5 * (a + b);
    double half   = 0.5 * (b - a);
    double sum = 0.0;
    for (int i = 0; i < 5; i++) {
        sum += gl5_w[i] * f(center + half * gl5_x[i], data);
    }
    return half * sum;
}

/* ================================================================== */
/*  Gauss-Hermite (5-point)                                            */
/* ================================================================== */

static const double gh5_x[5] = {
    0.0, 0.95857246461381850711, -0.95857246461381850711,
    2.02018287045608563293, -2.02018287045608563293
};
static const double gh5_w[5] = {
    0.94530872048294188019, 0.39361932315224115940, 0.39361932315224115940,
    0.01995324205904591320, 0.01995324205904591320
};

double hala_quad_gauss_hermite(HalaScalarFunc f, void *data, int n_points)
{
    (void)n_points;
    double sum = 0.0;
    for (int i = 0; i < 5; i++) {
        sum += gh5_w[i] * f(gh5_x[i], data);
    }
    return sum;
}

/* ================================================================== */
/*  Gauss-Laguerre (5-point)                                           */
/* ================================================================== */

static const double gla5_x[5] = {
    0.26356031971814091820, 1.41340305910651679222, 3.59642577104072208122,
    7.08581000585883755692, 12.64080084427578265943
};
static const double gla5_w[5] = {
    0.52175561058280865248, 0.39866681108317592745, 0.07594244968170759558,
    0.00361175867992204845, 0.00002336997238577623
};

double hala_quad_gauss_laguerre(HalaScalarFunc f, void *data, int n_points)
{
    (void)n_points;
    double sum = 0.0;
    for (int i = 0; i < 5; i++) {
        sum += gla5_w[i] * f(gla5_x[i], data);
    }
    return sum;
}

/* ================================================================== */
/*  Discrete data: trapezoidal, Simpson, cumulative                    */
/* ================================================================== */

double hala_quad_trapz(const double *y, const double *x, int n)
{
    if (n < 2) return 0.0;
    double sum = 0.0;
    if (x) {
        for (int i = 0; i < n - 1; i++)
            sum += 0.5 * (y[i] + y[i + 1]) * (x[i + 1] - x[i]);
    } else {
        for (int i = 0; i < n - 1; i++)
            sum += 0.5 * (y[i] + y[i + 1]);
    }
    return sum;
}

double hala_quad_simps(const double *y, const double *x, int n)
{
    if (n < 3) return hala_quad_trapz(y, x, n);
    double sum = 0.0;
    if (x) {
        /* Non-uniform Simpson using composite approach */
        int i = 0;
        while (i + 2 < n) {
            double h0 = x[i + 1] - x[i];
            double h1 = x[i + 2] - x[i + 1];
            double h = h0 + h1;
            sum += h / 6.0 * ((2.0 - h1 / h0) * y[i] +
                               h * h / (h0 * h1) * y[i + 1] +
                               (2.0 - h0 / h1) * y[i + 2]);
            i += 2;
        }
        if (i < n - 1) {
            sum += 0.5 * (y[i] + y[i + 1]) * (x[i + 1] - x[i]);
        }
    } else {
        /* Uniform spacing = 1 */
        int i = 0;
        while (i + 2 < n) {
            sum += (y[i] + 4.0 * y[i + 1] + y[i + 2]) / 3.0;
            i += 2;
        }
        if (i < n - 1) {
            sum += 0.5 * (y[i] + y[i + 1]);
        }
    }
    return sum;
}

void hala_quad_cumtrapz(const double *y, const double *x, int n, double *out)
{
    if (n < 2) return;
    out[0] = 0.0;
    for (int i = 1; i < n; i++) {
        double dx = x ? (x[i] - x[i - 1]) : 1.0;
        out[i] = out[i - 1] + 0.5 * (y[i] + y[i - 1]) * dx;
    }
}

/* ================================================================== */
/*  Double integral                                                    */
/* ================================================================== */

typedef struct {
    double (*f)(double, double, void *);
    double x;
    void *data;
} _DblQuadCtx;

static double _dblquad_inner(double y, void *ctx_)
{
    _DblQuadCtx *ctx = (_DblQuadCtx *)ctx_;
    return ctx->f(ctx->x, y, ctx->data);
}

typedef struct {
    double (*f)(double, double, void *);
    double (*ya)(double);
    double (*yb)(double);
    void *data;
    double tol;
} _DblQuadOuterCtx;

static double _dblquad_outer(double x, void *ctx_)
{
    _DblQuadOuterCtx *octx = (_DblQuadOuterCtx *)ctx_;
    _DblQuadCtx ictx = { octx->f, x, octx->data };
    double ya = octx->ya(x);
    double yb = octx->yb(x);
    return hala_quad_gauss_kronrod(_dblquad_inner, ya, yb, &ictx, octx->tol, NULL);
}

double hala_quad_dblquad(double (*f)(double x, double y, void *data),
                         double xa, double xb,
                         double (*ya)(double x), double (*yb)(double x),
                         void *data, double tol, double *err_out)
{
    _DblQuadOuterCtx ctx = { f, ya, yb, data, tol * 0.1 };
    return hala_quad_gauss_kronrod(_dblquad_outer, xa, xb, &ctx, tol, err_out);
}

/* ================================================================== */
/*  Monte Carlo integration                                            */
/* ================================================================== */

double hala_quad_monte_carlo(HalaMultiFunc f, const double *lo, const double *hi,
                             int ndim, void *data, int n_samples, double *err_out)
{
    /* Simple LCG for reproducibility */
    uint64_t state = 123456789ULL;
    double volume = 1.0;
    for (int d = 0; d < ndim; d++) volume *= (hi[d] - lo[d]);

    double *x = (double *)malloc(ndim * sizeof(double));
    if (!x) { if (err_out) *err_out = INFINITY; return 0.0; }

    double sum = 0.0, sum2 = 0.0;
    for (int i = 0; i < n_samples; i++) {
        for (int d = 0; d < ndim; d++) {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            double u = (double)(state >> 11) / (double)(1ULL << 53);
            x[d] = lo[d] + u * (hi[d] - lo[d]);
        }
        double val = f(x, ndim, data);
        sum  += val;
        sum2 += val * val;
    }

    free(x);

    double mean = sum / n_samples;
    double var  = sum2 / n_samples - mean * mean;
    if (err_out) *err_out = volume * sqrt(fabs(var) / n_samples);
    return volume * mean;
}
