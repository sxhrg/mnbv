/**
 * hala_numeric_diff_root.c -- Differentiation & Root-finding
 *
 * Pure C11, self-contained. Implements:
 *   - Central difference (1st & 2nd order)
 *   - Richardson extrapolation
 *   - Gradient of discrete data
 *   - Numerical Jacobian & Hessian
 *   - Bisection, Brent, Newton, Secant, Illinois
 *   - Multi-dim Newton, Broyden
 *
 * Copyright (c) HaLa Project
 */

#include "hala_numeric.h"
#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ================================================================== */
/*  Numerical Differentiation                                          */
/* ================================================================== */

double hala_diff_central(HalaScalarFunc f, double x, void *data, double h)
{
    return (f(x + h, data) - f(x - h, data)) / (2.0 * h);
}

double hala_diff_central2(HalaScalarFunc f, double x, void *data, double h)
{
    return (f(x + h, data) - 2.0 * f(x, data) + f(x - h, data)) / (h * h);
}

double hala_diff_richardson(HalaScalarFunc f, double x, void *data,
                             double h0, int order)
{
    if (order < 1) order = 1;
    if (order > 10) order = 10;

    double *D = (double *)calloc((size_t)(order + 1) * (order + 1), sizeof(double));
    if (!D) return hala_diff_central(f, x, data, h0);

    #define D_(i,j) D[(i) * (order + 1) + (j)]

    double h = h0;
    D_(0, 0) = (f(x + h, data) - f(x - h, data)) / (2.0 * h);

    for (int i = 1; i <= order; i++) {
        h *= 0.5;
        D_(i, 0) = (f(x + h, data) - f(x - h, data)) / (2.0 * h);

        for (int j = 1; j <= i; j++) {
            double factor = pow(4.0, j);
            D_(i, j) = (factor * D_(i, j - 1) - D_(i - 1, j - 1)) / (factor - 1.0);
        }
    }

    double result = D_(order, order);
    free(D);
    return result;

    #undef D_
}

void hala_diff_gradient(const double *y, const double *x, int n, double *dy)
{
    if (n < 2) return;

    if (x) {
        /* Non-uniform spacing */
        dy[0] = (y[1] - y[0]) / (x[1] - x[0]);
        dy[n - 1] = (y[n - 1] - y[n - 2]) / (x[n - 1] - x[n - 2]);
        for (int i = 1; i < n - 1; i++) {
            double h1 = x[i] - x[i - 1];
            double h2 = x[i + 1] - x[i];
            dy[i] = (y[i + 1] * h1 * h1 + y[i] * (h2 * h2 - h1 * h1) - y[i - 1] * h2 * h2) /
                     (h1 * h2 * (h1 + h2));
        }
    } else {
        /* Uniform spacing = 1 */
        dy[0] = y[1] - y[0];
        dy[n - 1] = y[n - 1] - y[n - 2];
        for (int i = 1; i < n - 1; i++) {
            dy[i] = 0.5 * (y[i + 1] - y[i - 1]);
        }
    }
}

void hala_diff_jacobian(void (*f)(const double *x, double *fx, int n, void *data),
                         const double *x, double *J, int n, void *data, double h)
{
    double *x_plus  = (double *)malloc(n * sizeof(double));
    double *x_minus = (double *)malloc(n * sizeof(double));
    double *f_plus  = (double *)malloc(n * sizeof(double));
    double *f_minus = (double *)malloc(n * sizeof(double));
    if (!x_plus || !x_minus || !f_plus || !f_minus) {
        free(x_plus); free(x_minus); free(f_plus); free(f_minus);
        return;
    }

    for (int j = 0; j < n; j++) {
        memcpy(x_plus, x, n * sizeof(double));
        memcpy(x_minus, x, n * sizeof(double));
        x_plus[j]  += h;
        x_minus[j] -= h;

        f(x_plus, f_plus, n, data);
        f(x_minus, f_minus, n, data);

        for (int i = 0; i < n; i++) {
            J[i * n + j] = (f_plus[i] - f_minus[i]) / (2.0 * h);
        }
    }

    free(x_plus); free(x_minus); free(f_plus); free(f_minus);
}

void hala_diff_hessian(HalaMultiFunc f, const double *x, double *H,
                        int n, void *data, double h)
{
    double *xp = (double *)malloc(n * sizeof(double));
    if (!xp) return;

    double f0 = f(x, n, data);

    for (int i = 0; i < n; i++) {
        for (int j = i; j < n; j++) {
            memcpy(xp, x, n * sizeof(double));

            if (i == j) {
                /* Diagonal: (f(x+h) - 2f(x) + f(x-h)) / h^2 */
                xp[i] = x[i] + h;
                double fp = f(xp, n, data);
                xp[i] = x[i] - h;
                double fm = f(xp, n, data);
                H[i * n + j] = (fp - 2.0 * f0 + fm) / (h * h);
            } else {
                /* Off-diagonal: (f(x+ei+ej) - f(x+ei-ej) - f(x-ei+ej) + f(x-ei-ej)) / (4h^2) */
                double fpp, fpm, fmp, fmm;
                memcpy(xp, x, n * sizeof(double));
                xp[i] += h; xp[j] += h; fpp = f(xp, n, data);
                memcpy(xp, x, n * sizeof(double));
                xp[i] += h; xp[j] -= h; fpm = f(xp, n, data);
                memcpy(xp, x, n * sizeof(double));
                xp[i] -= h; xp[j] += h; fmp = f(xp, n, data);
                memcpy(xp, x, n * sizeof(double));
                xp[i] -= h; xp[j] -= h; fmm = f(xp, n, data);
                H[i * n + j] = (fpp - fpm - fmp + fmm) / (4.0 * h * h);
                H[j * n + i] = H[i * n + j];
            }
        }
    }

    free(xp);
}

/* ================================================================== */
/*  Root Finding: Bisection                                            */
/* ================================================================== */

double hala_root_bisect(HalaScalarFunc f, double a, double b,
                         void *data, double tol, int max_iter)
{
    double fa = f(a, data), fb = f(b, data);
    if (fa * fb > 0) return 0.5 * (a + b); /* No sign change */

    for (int i = 0; i < max_iter; i++) {
        double c = 0.5 * (a + b);
        if (b - a < tol) return c;
        double fc = f(c, data);
        if (fabs(fc) < 1e-15) return c;
        if (fa * fc < 0) { b = c; fb = fc; }
        else { a = c; fa = fc; }
    }
    return 0.5 * (a + b);
}

/* ================================================================== */
/*  Root Finding: Brent's Method                                       */
/* ================================================================== */

double hala_root_brent(HalaScalarFunc f, double a, double b,
                        void *data, double tol, int max_iter)
{
    double fa = f(a, data), fb = f(b, data);
    if (fa * fb > 0) return 0.5 * (a + b);

    double c = a, fc = fa;
    double d = b - a, e = d;
    int mflag = 1;

    if (fabs(fa) < fabs(fb)) {
        double tmp;
        tmp = a; a = b; b = tmp;
        tmp = fa; fa = fb; fb = tmp;
    }
    c = a; fc = fa;

    for (int i = 0; i < max_iter; i++) {
        if (fabs(fb) < tol) return b;
        if (fabs(b - a) < tol) return b;

        double s;
        if (fabs(fa - fc) > 1e-15 && fabs(fb - fc) > 1e-15) {
            /* Inverse quadratic interpolation */
            s = a * fb * fc / ((fa - fb) * (fa - fc)) +
                b * fa * fc / ((fb - fa) * (fb - fc)) +
                c * fa * fb / ((fc - fa) * (fc - fb));
        } else {
            /* Secant */
            s = b - fb * (b - a) / (fb - fa);
        }

        /* Conditions for bisection */
        double cond1_lo = (3.0 * a + b) / 4.0;
        double cond1_hi = b;
        if (cond1_lo > cond1_hi) { double t = cond1_lo; cond1_lo = cond1_hi; cond1_hi = t; }

        if (s < cond1_lo || s > cond1_hi ||
            (mflag && fabs(s - b) >= fabs(b - c) * 0.5) ||
            (!mflag && fabs(s - b) >= fabs(c - d) * 0.5) ||
            (mflag && fabs(b - c) < tol) ||
            (!mflag && fabs(c - d) < tol)) {
            s = 0.5 * (a + b);
            mflag = 1;
        } else {
            mflag = 0;
        }

        double fs = f(s, data);
        d = c; c = b; fc = fb;

        if (fa * fs < 0) { b = s; fb = fs; }
        else { a = s; fa = fs; }

        if (fabs(fa) < fabs(fb)) {
            double tmp;
            tmp = a; a = b; b = tmp;
            tmp = fa; fa = fb; fb = tmp;
        }
    }
    return b;
}

/* ================================================================== */
/*  Root Finding: Newton-Raphson                                       */
/* ================================================================== */

double hala_root_newton(HalaScalarFunc f, HalaScalarFunc df,
                         double x0, void *data, double tol, int max_iter)
{
    double x = x0;
    for (int i = 0; i < max_iter; i++) {
        double fx = f(x, data);
        if (fabs(fx) < tol) return x;
        double dfx = df(x, data);
        if (fabs(dfx) < 1e-30) break;
        double dx = fx / dfx;
        x -= dx;
        if (fabs(dx) < tol) return x;
    }
    return x;
}

/* ================================================================== */
/*  Root Finding: Secant Method                                        */
/* ================================================================== */

double hala_root_secant(HalaScalarFunc f, double x0, double x1,
                         void *data, double tol, int max_iter)
{
    double f0 = f(x0, data), f1 = f(x1, data);
    for (int i = 0; i < max_iter; i++) {
        if (fabs(f1) < tol) return x1;
        if (fabs(f1 - f0) < 1e-30) break;
        double x2 = x1 - f1 * (x1 - x0) / (f1 - f0);
        x0 = x1; f0 = f1;
        x1 = x2; f1 = f(x1, data);
    }
    return x1;
}

/* ================================================================== */
/*  Root Finding: Illinois (Modified Regula Falsi)                     */
/* ================================================================== */

double hala_root_illinois(HalaScalarFunc f, double a, double b,
                           void *data, double tol, int max_iter)
{
    double fa = f(a, data), fb = f(b, data);
    if (fa * fb > 0) return 0.5 * (a + b);

    for (int i = 0; i < max_iter; i++) {
        double c = (a * fb - b * fa) / (fb - fa);
        double fc = f(c, data);
        if (fabs(fc) < tol || fabs(b - a) < tol) return c;

        if (fc * fb < 0) {
            a = b; fa = fb;
        } else {
            fa *= 0.5; /* Illinois modification */
        }
        b = c; fb = fc;
    }
    return b;
}

/* ================================================================== */
/*  Multi-dim Root Finding: Newton                                     */
/* ================================================================== */

/* Internal: solve Ax = b via Gaussian elimination (small n) */
static int _solve_dense(double *A, double *b, double *x, int n)
{
    double *aug = (double *)malloc(n * (n + 1) * sizeof(double));
    if (!aug) return -1;

    for (int i = 0; i < n; i++) {
        memcpy(aug + i * (n + 1), A + i * n, n * sizeof(double));
        aug[i * (n + 1) + n] = b[i];
    }

    for (int col = 0; col < n; col++) {
        /* Partial pivoting */
        int max_row = col;
        double max_val = fabs(aug[col * (n + 1) + col]);
        for (int row = col + 1; row < n; row++) {
            double v = fabs(aug[row * (n + 1) + col]);
            if (v > max_val) { max_val = v; max_row = row; }
        }
        if (max_val < 1e-14) { free(aug); return -1; }
        if (max_row != col) {
            for (int j = 0; j <= n; j++) {
                double tmp = aug[col * (n + 1) + j];
                aug[col * (n + 1) + j] = aug[max_row * (n + 1) + j];
                aug[max_row * (n + 1) + j] = tmp;
            }
        }
        for (int row = col + 1; row < n; row++) {
            double factor = aug[row * (n + 1) + col] / aug[col * (n + 1) + col];
            for (int j = col; j <= n; j++)
                aug[row * (n + 1) + j] -= factor * aug[col * (n + 1) + j];
        }
    }

    for (int i = n - 1; i >= 0; i--) {
        x[i] = aug[i * (n + 1) + n];
        for (int j = i + 1; j < n; j++)
            x[i] -= aug[i * (n + 1) + j] * x[j];
        x[i] /= aug[i * (n + 1) + i];
    }

    free(aug);
    return 0;
}

int hala_root_newton_nd(void (*f)(const double *x, double *fx, int n, void *data),
                         void (*J)(const double *x, double *Jac, int n, void *data),
                         double *x, int n, void *data, double tol, int max_iter)
{
    double *fx  = (double *)malloc(n * sizeof(double));
    double *Jac = (double *)malloc(n * n * sizeof(double));
    double *dx  = (double *)malloc(n * sizeof(double));
    if (!fx || !Jac || !dx) { free(fx); free(Jac); free(dx); return -1; }

    for (int iter = 0; iter < max_iter; iter++) {
        f(x, fx, n, data);

        /* Check convergence */
        double norm = 0.0;
        for (int i = 0; i < n; i++) norm += fx[i] * fx[i];
        if (sqrt(norm) < tol) { free(fx); free(Jac); free(dx); return iter; }

        /* Compute or approximate Jacobian */
        if (J) {
            J(x, Jac, n, data);
        } else {
            hala_diff_jacobian(f, x, Jac, n, data, 1e-7);
        }

        /* Solve J * dx = -fx */
        for (int i = 0; i < n; i++) fx[i] = -fx[i];
        if (_solve_dense(Jac, fx, dx, n) != 0) break;

        for (int i = 0; i < n; i++) x[i] += dx[i];

        double dx_norm = 0.0;
        for (int i = 0; i < n; i++) dx_norm += dx[i] * dx[i];
        if (sqrt(dx_norm) < tol) { free(fx); free(Jac); free(dx); return iter + 1; }
    }

    free(fx); free(Jac); free(dx);
    return -1;
}

/* ================================================================== */
/*  Broyden's Method                                                   */
/* ================================================================== */

int hala_root_broyden(void (*f)(const double *x, double *fx, int n, void *data),
                       double *x, int n, void *data, double tol, int max_iter)
{
    double *fx_old = (double *)malloc(n * sizeof(double));
    double *fx_new = (double *)malloc(n * sizeof(double));
    double *dx     = (double *)malloc(n * sizeof(double));
    double *df     = (double *)malloc(n * sizeof(double));
    double *Jinv   = (double *)calloc(n * n, sizeof(double));
    double *tmp    = (double *)malloc(n * sizeof(double));
    if (!fx_old || !fx_new || !dx || !df || !Jinv || !tmp) {
        free(fx_old); free(fx_new); free(dx); free(df); free(Jinv); free(tmp);
        return -1;
    }

    /* Initialize Jinv = -I */
    for (int i = 0; i < n; i++) Jinv[i * n + i] = -1.0;

    f(x, fx_old, n, data);

    for (int iter = 0; iter < max_iter; iter++) {
        /* dx = -Jinv * fx */
        for (int i = 0; i < n; i++) {
            dx[i] = 0.0;
            for (int j = 0; j < n; j++)
                dx[i] += Jinv[i * n + j] * (-fx_old[j]);
        }

        for (int i = 0; i < n; i++) x[i] += dx[i];
        f(x, fx_new, n, data);

        double norm = 0.0;
        for (int i = 0; i < n; i++) norm += fx_new[i] * fx_new[i];
        if (sqrt(norm) < tol) {
            free(fx_old); free(fx_new); free(dx); free(df); free(Jinv); free(tmp);
            return iter + 1;
        }

        /* df = fx_new - fx_old */
        for (int i = 0; i < n; i++) df[i] = fx_new[i] - fx_old[i];

        /* Sherman-Morrison update: Jinv += (dx - Jinv*df) * dx^T * Jinv / (dx^T * Jinv * df) */
        /* tmp = Jinv * df */
        for (int i = 0; i < n; i++) {
            tmp[i] = 0.0;
            for (int j = 0; j < n; j++) tmp[i] += Jinv[i * n + j] * df[j];
        }

        /* numerator vector: dx - tmp */
        double *num = (double *)malloc(n * sizeof(double));
        for (int i = 0; i < n; i++) num[i] = dx[i] - tmp[i];

        /* denominator: dx^T * Jinv * df = dx^T * tmp */
        double denom = 0.0;
        for (int i = 0; i < n; i++) denom += dx[i] * tmp[i];

        if (fabs(denom) > 1e-30) {
            /* dx^T * Jinv */
            double *dxJ = (double *)malloc(n * sizeof(double));
            for (int j = 0; j < n; j++) {
                dxJ[j] = 0.0;
                for (int i = 0; i < n; i++) dxJ[j] += dx[i] * Jinv[i * n + j];
            }
            for (int i = 0; i < n; i++)
                for (int j = 0; j < n; j++)
                    Jinv[i * n + j] += num[i] * dxJ[j] / denom;
            free(dxJ);
        }
        free(num);

        memcpy(fx_old, fx_new, n * sizeof(double));
    }

    free(fx_old); free(fx_new); free(dx); free(df); free(Jinv); free(tmp);
    return -1;
}
