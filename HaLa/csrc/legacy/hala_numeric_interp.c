/**
 * hala_numeric_interp.c -- Interpolation algorithms
 *
 * Pure C11, self-contained. Implements:
 *   - Cubic spline (natural boundary)
 *   - Lagrange interpolation
 *   - Newton divided-difference
 *   - Hermite interpolation
 *   - Barycentric interpolation
 *   - PCHIP (monotone piecewise cubic)
 *   - Akima interpolation
 *   - Linear interpolation
 *   - Bilinear interpolation (2D)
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
/*  Binary search helper: find i such that x[i] <= xi < x[i+1]       */
/* ================================================================== */

static int _bsearch_interval(const double *x, int n, double xi)
{
    int lo = 0, hi = n - 2;
    if (xi <= x[0]) return 0;
    if (xi >= x[n - 1]) return n - 2;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (x[mid + 1] <= xi) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

/* ================================================================== */
/*  Cubic Spline (natural boundary: S''(a) = S''(b) = 0)             */
/* ================================================================== */

int hala_interp_cubic_spline_build(const double *x, const double *y, int n,
                                    HalaCubicSpline *spline)
{
    if (n < 2) return -1;

    spline->n = n;
    spline->x = (double *)malloc(n * sizeof(double));
    spline->a = (double *)malloc((n - 1) * sizeof(double));
    spline->b = (double *)malloc((n - 1) * sizeof(double));
    spline->c = (double *)malloc((n - 1) * sizeof(double));
    spline->d = (double *)malloc((n - 1) * sizeof(double));

    if (!spline->x || !spline->a || !spline->b || !spline->c || !spline->d)
        return -1;

    memcpy(spline->x, x, n * sizeof(double));

    int m = n - 1;
    double *h   = (double *)malloc(m * sizeof(double));
    double *alpha = (double *)malloc(n * sizeof(double));
    double *l   = (double *)malloc(n * sizeof(double));
    double *mu  = (double *)malloc(n * sizeof(double));
    double *z   = (double *)malloc(n * sizeof(double));
    double *c_  = (double *)malloc(n * sizeof(double));

    if (!h || !alpha || !l || !mu || !z || !c_) {
        free(h); free(alpha); free(l); free(mu); free(z); free(c_);
        return -1;
    }

    for (int i = 0; i < m; i++)
        h[i] = x[i + 1] - x[i];

    /* Right-hand side */
    alpha[0] = 0.0;
    for (int i = 1; i < m; i++)
        alpha[i] = 3.0 / h[i] * (y[i + 1] - y[i]) -
                   3.0 / h[i - 1] * (y[i] - y[i - 1]);

    /* Tridiagonal solve */
    l[0] = 1.0; mu[0] = 0.0; z[0] = 0.0;
    for (int i = 1; i < m; i++) {
        l[i] = 2.0 * (x[i + 1] - x[i - 1]) - h[i - 1] * mu[i - 1];
        mu[i] = h[i] / l[i];
        z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
    }
    l[m] = 1.0; z[m] = 0.0; c_[m] = 0.0;

    for (int j = m - 1; j >= 0; j--) {
        c_[j] = z[j] - mu[j] * c_[j + 1];
    }

    /* Compute coefficients: S_i(x) = a_i + b_i*(x-x_i) + c_i*(x-x_i)^2 + d_i*(x-x_i)^3 */
    for (int i = 0; i < m; i++) {
        spline->a[i] = y[i];
        spline->c[i] = c_[i];
        spline->b[i] = (y[i + 1] - y[i]) / h[i] - h[i] * (c_[i + 1] + 2.0 * c_[i]) / 3.0;
        spline->d[i] = (c_[i + 1] - c_[i]) / (3.0 * h[i]);
    }

    free(h); free(alpha); free(l); free(mu); free(z); free(c_);
    return 0;
}

double hala_interp_cubic_spline_eval(const HalaCubicSpline *spline, double xi)
{
    int i = _bsearch_interval(spline->x, spline->n, xi);
    double dx = xi - spline->x[i];
    return spline->a[i] + dx * (spline->b[i] + dx * (spline->c[i] + dx * spline->d[i]));
}

void hala_interp_cubic_spline_eval_batch(const HalaCubicSpline *spline,
                                          const double *xi, double *yi, int ni)
{
    for (int k = 0; k < ni; k++)
        yi[k] = hala_interp_cubic_spline_eval(spline, xi[k]);
}

void hala_interp_cubic_spline_free(HalaCubicSpline *spline)
{
    free(spline->x); spline->x = NULL;
    free(spline->a); spline->a = NULL;
    free(spline->b); spline->b = NULL;
    free(spline->c); spline->c = NULL;
    free(spline->d); spline->d = NULL;
    spline->n = 0;
}

/* ================================================================== */
/*  Lagrange Interpolation                                             */
/* ================================================================== */

void hala_interp_lagrange(const double *x, const double *y, int n,
                           const double *xi, double *yi, int ni)
{
    for (int k = 0; k < ni; k++) {
        double val = 0.0;
        for (int i = 0; i < n; i++) {
            double basis = 1.0;
            for (int j = 0; j < n; j++) {
                if (j != i) basis *= (xi[k] - x[j]) / (x[i] - x[j]);
            }
            val += y[i] * basis;
        }
        yi[k] = val;
    }
}

/* ================================================================== */
/*  Newton Divided-Difference Interpolation                            */
/* ================================================================== */

void hala_interp_newton(const double *x, const double *y, int n,
                         const double *xi, double *yi, int ni)
{
    /* Build divided difference table */
    double *dd = (double *)malloc(n * sizeof(double));
    if (!dd) return;
    memcpy(dd, y, n * sizeof(double));

    double *coeffs = (double *)malloc(n * sizeof(double));
    if (!coeffs) { free(dd); return; }
    coeffs[0] = dd[0];

    for (int j = 1; j < n; j++) {
        for (int i = n - 1; i >= j; i--) {
            dd[i] = (dd[i] - dd[i - 1]) / (x[i] - x[i - j]);
        }
        coeffs[j] = dd[j];
    }

    /* Evaluate using Horner-like scheme */
    for (int k = 0; k < ni; k++) {
        double val = coeffs[n - 1];
        for (int j = n - 2; j >= 0; j--) {
            val = val * (xi[k] - x[j]) + coeffs[j];
        }
        yi[k] = val;
    }

    free(dd);
    free(coeffs);
}

/* ================================================================== */
/*  Hermite Interpolation (with derivatives)                           */
/* ================================================================== */

void hala_interp_hermite(const double *x, const double *y, const double *dy,
                          int n, const double *xi, double *yi, int ni)
{
    /* 2n-point Hermite using divided differences on doubled nodes */
    int m = 2 * n;
    double *z  = (double *)malloc(m * sizeof(double));
    double *Q  = (double *)calloc((size_t)m * m, sizeof(double));
    if (!z || !Q) { free(z); free(Q); return; }

    for (int i = 0; i < n; i++) {
        z[2 * i] = x[i];
        z[2 * i + 1] = x[i];
        Q[2 * i * m + 0] = y[i];
        Q[(2 * i + 1) * m + 0] = y[i];
        Q[(2 * i + 1) * m + 1] = dy[i];
        if (i > 0) {
            Q[2 * i * m + 1] = (Q[2 * i * m + 0] - Q[(2 * i - 1) * m + 0]) /
                                (z[2 * i] - z[2 * i - 1]);
        }
    }

    /* Fill divided difference table */
    for (int j = 2; j < m; j++) {
        for (int i = j; i < m; i++) {
            Q[i * m + j] = (Q[i * m + j - 1] - Q[(i - 1) * m + j - 1]) /
                            (z[i] - z[i - j]);
        }
    }

    /* Evaluate */
    for (int k = 0; k < ni; k++) {
        double val = Q[0];
        double prod = 1.0;
        for (int j = 1; j < m; j++) {
            prod *= (xi[k] - z[j - 1]);
            val += Q[j * m + j] * prod;
        }
        yi[k] = val;
    }

    free(z);
    free(Q);
}

/* ================================================================== */
/*  Barycentric Interpolation                                          */
/* ================================================================== */

void hala_interp_barycentric(const double *x, const double *y, int n,
                              const double *xi, double *yi, int ni)
{
    /* Compute barycentric weights */
    double *w = (double *)malloc(n * sizeof(double));
    if (!w) return;

    for (int j = 0; j < n; j++) {
        w[j] = 1.0;
        for (int i = 0; i < n; i++) {
            if (i != j) w[j] /= (x[j] - x[i]);
        }
    }

    for (int k = 0; k < ni; k++) {
        /* Check if xi[k] coincides with a node */
        int exact = -1;
        for (int j = 0; j < n; j++) {
            if (fabs(xi[k] - x[j]) < 1e-15) { exact = j; break; }
        }
        if (exact >= 0) {
            yi[k] = y[exact];
            continue;
        }

        double num = 0.0, den = 0.0;
        for (int j = 0; j < n; j++) {
            double t = w[j] / (xi[k] - x[j]);
            num += t * y[j];
            den += t;
        }
        yi[k] = num / den;
    }

    free(w);
}

/* ================================================================== */
/*  PCHIP (Piecewise Cubic Hermite Interpolating Polynomial)           */
/* ================================================================== */

static double _pchip_sign(double x) { return x > 0 ? 1.0 : (x < 0 ? -1.0 : 0.0); }

void hala_interp_pchip(const double *x, const double *y, int n,
                        const double *xi, double *yi, int ni)
{
    if (n < 2) return;

    double *h  = (double *)malloc((n - 1) * sizeof(double));
    double *dk = (double *)malloc((n - 1) * sizeof(double));
    double *d  = (double *)malloc(n * sizeof(double));
    if (!h || !dk || !d) { free(h); free(dk); free(d); return; }

    for (int i = 0; i < n - 1; i++) {
        h[i] = x[i + 1] - x[i];
        dk[i] = (y[i + 1] - y[i]) / h[i];
    }

    /* Compute slopes using Fritsch-Carlson method */
    d[0] = dk[0];
    d[n - 1] = dk[n - 2];
    for (int i = 1; i < n - 1; i++) {
        if (_pchip_sign(dk[i - 1]) != _pchip_sign(dk[i]) ||
            dk[i - 1] == 0.0 || dk[i] == 0.0) {
            d[i] = 0.0;
        } else {
            double w1 = 2.0 * h[i] + h[i - 1];
            double w2 = h[i] + 2.0 * h[i - 1];
            d[i] = (w1 + w2) / (w1 / dk[i - 1] + w2 / dk[i]);
        }
    }

    /* Evaluate using cubic Hermite basis */
    for (int k = 0; k < ni; k++) {
        int i = _bsearch_interval(x, n, xi[k]);
        double t = (xi[k] - x[i]) / h[i];
        double t2 = t * t;
        double t3 = t2 * t;

        double h00 = 2 * t3 - 3 * t2 + 1;
        double h10 = t3 - 2 * t2 + t;
        double h01 = -2 * t3 + 3 * t2;
        double h11 = t3 - t2;

        yi[k] = h00 * y[i] + h10 * h[i] * d[i] +
                h01 * y[i + 1] + h11 * h[i] * d[i + 1];
    }

    free(h); free(dk); free(d);
}

/* ================================================================== */
/*  Akima Interpolation                                                */
/* ================================================================== */

void hala_interp_akima(const double *x, const double *y, int n,
                        const double *xi, double *yi, int ni)
{
    if (n < 3) {
        hala_interp_linear(x, y, n, xi, yi, ni);
        return;
    }

    double *m = (double *)malloc((n + 3) * sizeof(double));
    double *s = (double *)malloc(n * sizeof(double));
    if (!m || !s) { free(m); free(s); return; }

    /* Slopes of segments (shifted by 2 for boundary padding) */
    for (int i = 0; i < n - 1; i++)
        m[i + 2] = (y[i + 1] - y[i]) / (x[i + 1] - x[i]);

    /* Extrapolate boundary slopes */
    m[1] = 2.0 * m[2] - m[3];
    m[0] = 2.0 * m[1] - m[2];
    m[n + 1] = 2.0 * m[n] - m[n - 1];
    m[n + 2] = 2.0 * m[n + 1] - m[n];

    /* Compute Akima slopes */
    for (int i = 0; i < n; i++) {
        double w1 = fabs(m[i + 3] - m[i + 2]);
        double w2 = fabs(m[i + 1] - m[i]);
        if (w1 + w2 < 1e-30) {
            s[i] = 0.5 * (m[i + 1] + m[i + 2]);
        } else {
            s[i] = (w1 * m[i + 1] + w2 * m[i + 2]) / (w1 + w2);
        }
    }

    /* Evaluate using cubic Hermite */
    for (int k = 0; k < ni; k++) {
        int i = _bsearch_interval(x, n, xi[k]);
        double h = x[i + 1] - x[i];
        double t = (xi[k] - x[i]) / h;
        double t2 = t * t;
        double t3 = t2 * t;

        double h00 = 2 * t3 - 3 * t2 + 1;
        double h10 = t3 - 2 * t2 + t;
        double h01 = -2 * t3 + 3 * t2;
        double h11 = t3 - t2;

        yi[k] = h00 * y[i] + h10 * h * s[i] +
                h01 * y[i + 1] + h11 * h * s[i + 1];
    }

    free(m); free(s);
}

/* ================================================================== */
/*  Linear Interpolation                                               */
/* ================================================================== */

void hala_interp_linear(const double *x, const double *y, int n,
                         const double *xi, double *yi, int ni)
{
    for (int k = 0; k < ni; k++) {
        int i = _bsearch_interval(x, n, xi[k]);
        double t = (xi[k] - x[i]) / (x[i + 1] - x[i]);
        yi[k] = y[i] + t * (y[i + 1] - y[i]);
    }
}

/* ================================================================== */
/*  Bilinear Interpolation (2D regular grid)                           */
/* ================================================================== */

void hala_interp_bilinear(const double *x, int nx, const double *y, int ny,
                           const double *z, /* nx*ny row-major */
                           const double *xi, const double *yi, double *zi, int ni)
{
    for (int k = 0; k < ni; k++) {
        /* Find x interval */
        int ix = 0;
        for (int i = 0; i < nx - 2; i++) {
            if (xi[k] >= x[i]) ix = i;
        }
        /* Find y interval */
        int iy = 0;
        for (int i = 0; i < ny - 2; i++) {
            if (yi[k] >= y[i]) iy = i;
        }

        double tx = (xi[k] - x[ix]) / (x[ix + 1] - x[ix]);
        double ty = (yi[k] - y[iy]) / (y[iy + 1] - y[iy]);

        /* Clamp */
        if (tx < 0) tx = 0; if (tx > 1) tx = 1;
        if (ty < 0) ty = 0; if (ty > 1) ty = 1;

        double z00 = z[iy * nx + ix];
        double z10 = z[iy * nx + ix + 1];
        double z01 = z[(iy + 1) * nx + ix];
        double z11 = z[(iy + 1) * nx + ix + 1];

        zi[k] = z00 * (1 - tx) * (1 - ty) + z10 * tx * (1 - ty) +
                z01 * (1 - tx) * ty + z11 * tx * ty;
    }
}
