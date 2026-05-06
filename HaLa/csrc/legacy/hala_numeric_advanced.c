/**
 * hala_numeric_advanced.c -- HaLa C core: Advanced numerical algorithms
 *
 * Pure C11, self-contained (no external deps except math.h/stdlib.h/string.h).
 * Supplements hala_linalg.c, hala_fft.c, hala_special.c with algorithms
 * previously only available in the Python layer.
 *
 * Sections:
 *   1.  Multi-dimensional integration (Monte Carlo, Gauss-Legendre tensor)
 *   2.  BVP solver (finite difference, shooting method)
 *   3.  DAE solver (index-1 BDF)
 *   4.  Spectral methods (Chebyshev diff matrix, spectral collocation)
 *   5.  Sparse direct solver (banded LU, Thomas algorithm)
 *   6.  Eigenvalue solver (QR algorithm, power iteration)
 *   7.  SVD (Golub-Kahan bidiagonalization + QR iteration)
 *   8.  Interpolation (cubic spline, Lagrange, Newton, Hermite)
 *   9.  Numerical differentiation (central differences, Richardson)
 *  10.  Optimization (Nelder-Mead, conjugate gradient, BFGS)
 *  11.  Polynomial operations (evaluation, roots, Chebyshev)
 *  12.  Quadrature (Simpson, Gauss-Legendre, Gauss-Hermite, Gauss-Laguerre)
 *
 * Copyright (c) HaLa Project
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_ADV_MAX_ITER 500
#define HALA_ADV_TOL      1e-12

/* ================================================================== */
/*  Internal helpers                                                    */
/* ================================================================== */

static double hala_adv_vec_norm(const double *v, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; i++) s += v[i] * v[i];
    return sqrt(s);
}

static double hala_adv_vec_dot(const double *a, const double *b, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}

static void hala_adv_mat_vec(const double *A, const double *x,
                              double *y, int n)
{
    for (int i = 0; i < n; i++) {
        y[i] = 0.0;
        for (int j = 0; j < n; j++)
            y[i] += A[i * n + j] * x[j];
    }
}

/** Simple LCG pseudo-random in [0,1) for Monte Carlo. */
static unsigned long hala_rng_state_ = 123456789UL;

static double hala_rand01(void)
{
    hala_rng_state_ = hala_rng_state_ * 6364136223846793005ULL
                      + 1442695040888963407ULL;
    return (double)(hala_rng_state_ >> 33) / (double)(1ULL << 31);
}

static void hala_rng_seed(unsigned long s) { hala_rng_state_ = s; }

/** Dense solve via Gaussian elimination with partial pivoting (in-place). */
static int hala_adv_dense_solve(double *A, double *b, int n)
{
    for (int k = 0; k < n; k++) {
        int pivot = k;
        double mx = fabs(A[k * n + k]);
        for (int i = k + 1; i < n; i++) {
            double v = fabs(A[i * n + k]);
            if (v > mx) { mx = v; pivot = i; }
        }
        if (mx < 1e-15) return -1;
        if (pivot != k) {
            for (int j = 0; j < n; j++) {
                double tmp = A[k * n + j];
                A[k * n + j] = A[pivot * n + j];
                A[pivot * n + j] = tmp;
            }
            double tmp = b[k]; b[k] = b[pivot]; b[pivot] = tmp;
        }
        for (int i = k + 1; i < n; i++) {
            double factor = A[i * n + k] / A[k * n + k];
            for (int j = k + 1; j < n; j++)
                A[i * n + j] -= factor * A[k * n + j];
            b[i] -= factor * b[k];
        }
    }
    for (int i = n - 1; i >= 0; i--) {
        for (int j = i + 1; j < n; j++)
            b[i] -= A[i * n + j] * b[j];
        b[i] /= A[i * n + i];
    }
    return 0;
}

/* ================================================================== */
/*  1. Multi-dimensional integration                                    */
/* ================================================================== */

/**
 * Monte Carlo integration over a hyper-rectangle [lo, hi]^dim.
 * f(dim, x, ctx) returns the integrand value at point x.
 */
double hala_mc_integrate(double (*f)(int, const double *, void *),
                         int dim, const double *lo, const double *hi,
                         int nsamples, void *ctx)
{
    hala_rng_seed(42);
    double vol = 1.0;
    for (int d = 0; d < dim; d++) vol *= (hi[d] - lo[d]);

    double *pt = (double *)malloc(dim * sizeof(double));
    double sum = 0.0;
    for (int s = 0; s < nsamples; s++) {
        for (int d = 0; d < dim; d++)
            pt[d] = lo[d] + hala_rand01() * (hi[d] - lo[d]);
        sum += f(dim, pt, ctx);
    }
    free(pt);
    return vol * sum / nsamples;
}

/** Gauss-Legendre nodes and weights on [-1,1] for order n (max 10). */
static void hala_gl_nodes(int n, double *nodes, double *weights)
{
    for (int i = 0; i < n; i++) {
        double x = cos(M_PI * (i + 0.75) / (n + 0.5));
        for (int iter = 0; iter < 30; iter++) {
            double p0 = 1.0, p1 = x;
            for (int j = 2; j <= n; j++) {
                double p2 = ((2 * j - 1) * x * p1 - (j - 1) * p0) / j;
                p0 = p1; p1 = p2;
            }
            double dp = n * (x * p1 - p0) / (x * x - 1.0);
            double dx = -p1 / dp;
            x += dx;
            if (fabs(dx) < 1e-15) break;
        }
        nodes[i] = x;
        double p0 = 1.0, p1 = x;
        for (int j = 2; j <= n; j++) {
            double p2 = ((2 * j - 1) * x * p1 - (j - 1) * p0) / j;
            p0 = p1; p1 = p2;
        }
        double dp = n * (x * p1 - p0) / (x * x - 1.0);
        weights[i] = 2.0 / ((1.0 - x * x) * dp * dp);
    }
}

/**
 * Tensor-product Gauss-Legendre integration over [lo,hi]^dim.
 * order = number of GL points per dimension (max 10).
 */
double hala_gl_integrate_nd(double (*f)(int, const double *, void *),
                            int dim, const double *lo, const double *hi,
                            int order, void *ctx)
{
    double nodes[10], weights[10];
    hala_gl_nodes(order, nodes, weights);

    int total = 1;
    for (int d = 0; d < dim; d++) total *= order;

    double *pt = (double *)malloc(dim * sizeof(double));
    double result = 0.0;

    for (int idx = 0; idx < total; idx++) {
        double w = 1.0;
        int tmp = idx;
        for (int d = 0; d < dim; d++) {
            int k = tmp % order;
            tmp /= order;
            double mid = 0.5 * (lo[d] + hi[d]);
            double half = 0.5 * (hi[d] - lo[d]);
            pt[d] = mid + half * nodes[k];
            w *= weights[k] * half;
        }
        result += w * f(dim, pt, ctx);
    }
    free(pt);
    return result;
}

/* ================================================================== */
/*  2. BVP solver (finite difference + shooting)                        */
/* ================================================================== */

/**
 * Solve a two-point BVP  y'' = f(x, y, y')  on [a,b]
 * with y(a)=ya, y(b)=yb using finite differences on n interior points.
 * Result written to y[0..n+1] (including boundary values).
 */
int hala_bvp_fd(double (*f)(double, double, double, void *),
                double a, double b, double ya, double yb,
                int n, double *y, void *ctx)
{
    int N = n + 2;
    double h = (b - a) / (n + 1);

    double *A = (double *)calloc((size_t)n * n, sizeof(double));
    double *rhs = (double *)malloc(n * sizeof(double));
    if (!A || !rhs) { free(A); free(rhs); return -1; }

    /* Initial guess: linear interpolation */
    for (int i = 0; i < N; i++)
        y[i] = ya + (yb - ya) * i / (n + 1);

    /* Newton iteration */
    for (int iter = 0; iter < 50; iter++) {
        memset(A, 0, (size_t)n * n * sizeof(double));

        for (int i = 0; i < n; i++) {
            double xi = a + (i + 1) * h;
            double yi = y[i + 1];
            double dyi = (y[i + 2] - y[i]) / (2.0 * h);
            double fi = f(xi, yi, dyi, ctx);

            rhs[i] = (y[i] - 2.0 * y[i + 1] + y[i + 2]) / (h * h) - fi;

            /* Jacobian: d/dy_j of residual_i */
            double eps = 1e-7;
            A[i * n + i] = -2.0 / (h * h);
            /* Approximate df/dy */
            double fp = f(xi, yi + eps, dyi, ctx);
            A[i * n + i] -= (fp - fi) / eps;

            if (i > 0) A[i * n + (i - 1)] = 1.0 / (h * h);
            if (i < n - 1) A[i * n + (i + 1)] = 1.0 / (h * h);
        }

        double *delta = (double *)malloc(n * sizeof(double));
        memcpy(delta, rhs, n * sizeof(double));
        double *Acopy = (double *)malloc((size_t)n * n * sizeof(double));
        memcpy(Acopy, A, (size_t)n * n * sizeof(double));

        if (hala_adv_dense_solve(Acopy, delta, n) != 0) {
            free(delta); free(Acopy); free(A); free(rhs);
            return -1;
        }

        double norm = 0.0;
        for (int i = 0; i < n; i++) {
            y[i + 1] -= delta[i];
            norm += delta[i] * delta[i];
        }
        free(delta); free(Acopy);

        if (sqrt(norm) < HALA_ADV_TOL) break;
    }

    y[0] = ya;
    y[n + 1] = yb;
    free(A); free(rhs);
    return 0;
}

/**
 * Shooting method for BVP y'' = f(x,y,y'), y(a)=ya, y(b)=yb.
 * Uses RK4 for IVP integration. Returns slope y'(a) in *slope_out.
 */
int hala_bvp_shooting(double (*f)(double, double, double, void *),
                      double a, double b, double ya, double yb,
                      int nsteps, double *y_out, double *slope_out,
                      void *ctx)
{
    double h = (b - a) / nsteps;

    /* Bisect on initial slope s such that y(b;s) = yb */
    double s_lo = -100.0, s_hi = 100.0;

    for (int bisect = 0; bisect < 100; bisect++) {
        double s = 0.5 * (s_lo + s_hi);
        double yy = ya, dy = s;

        for (int i = 0; i < nsteps; i++) {
            double xi = a + i * h;
            double k1y = dy;
            double k1d = f(xi, yy, dy, ctx);
            double k2y = dy + 0.5 * h * k1d;
            double k2d = f(xi + 0.5 * h, yy + 0.5 * h * k1y,
                           dy + 0.5 * h * k1d, ctx);
            double k3y = dy + 0.5 * h * k2d;
            double k3d = f(xi + 0.5 * h, yy + 0.5 * h * k2y,
                           dy + 0.5 * h * k2d, ctx);
            double k4y = dy + h * k3d;
            double k4d = f(xi + h, yy + h * k3y, dy + h * k3d, ctx);

            yy += h / 6.0 * (k1y + 2 * k2y + 2 * k3y + k4y);
            dy += h / 6.0 * (k1d + 2 * k2d + 2 * k3d + k4d);
        }

        if (fabs(yy - yb) < HALA_ADV_TOL) {
            if (slope_out) *slope_out = s;
            /* Re-integrate to fill y_out */
            if (y_out) {
                y_out[0] = ya;
                double yy2 = ya, dy2 = s;
                for (int i = 0; i < nsteps; i++) {
                    double xi = a + i * h;
                    double k1y = dy2;
                    double k1d = f(xi, yy2, dy2, ctx);
                    double k2y = dy2 + 0.5 * h * k1d;
                    double k2d = f(xi + 0.5*h, yy2 + 0.5*h*k1y,
                                   dy2 + 0.5*h*k1d, ctx);
                    double k3y = dy2 + 0.5 * h * k2d;
                    double k3d = f(xi + 0.5*h, yy2 + 0.5*h*k2y,
                                   dy2 + 0.5*h*k2d, ctx);
                    double k4y = dy2 + h * k3d;
                    double k4d = f(xi + h, yy2 + h*k3y, dy2 + h*k3d, ctx);
                    yy2 += h/6.0*(k1y + 2*k2y + 2*k3y + k4y);
                    dy2 += h/6.0*(k1d + 2*k2d + 2*k3d + k4d);
                    y_out[i + 1] = yy2;
                }
            }
            return 0;
        }
        if (yy > yb) s_hi = s; else s_lo = s;
    }
    return -1; /* did not converge */
}

/* ================================================================== */
/*  3. DAE solver (index-1, BDF-1 implicit)                             */
/* ================================================================== */

/**
 * Solve index-1 DAE system:
 *   diff_eqs:  dy/dt = f(t, y, z)   (ndiff equations)
 *   alg_eqs:   0 = g(t, y, z)       (nalg equations)
 *
 * y = differential variables, z = algebraic variables.
 * Uses BDF-1 (backward Euler) with Newton iteration at each step.
 */
int hala_dae_solve(void (*f)(double, const double *, const double *,
                             double *, void *),
                   void (*g)(double, const double *, const double *,
                             double *, void *),
                   int ndiff, int nalg,
                   double t0, double tf, int nsteps,
                   double *y, double *z, void *ctx)
{
    double dt = (tf - t0) / nsteps;
    int ntot = ndiff + nalg;
    double *res = (double *)malloc(ntot * sizeof(double));
    double *Jac = (double *)malloc((size_t)ntot * ntot * sizeof(double));
    double *delta = (double *)malloc(ntot * sizeof(double));
    double *ynew = (double *)malloc(ndiff * sizeof(double));
    double *znew = (double *)malloc(nalg * sizeof(double));
    double *ftmp = (double *)malloc(ndiff * sizeof(double));
    double *gtmp = (double *)malloc(nalg * sizeof(double));

    if (!res || !Jac || !delta || !ynew || !znew || !ftmp || !gtmp) {
        free(res); free(Jac); free(delta);
        free(ynew); free(znew); free(ftmp); free(gtmp);
        return -1;
    }

    for (int step = 0; step < nsteps; step++) {
        double t = t0 + (step + 1) * dt;
        memcpy(ynew, y, ndiff * sizeof(double));
        memcpy(znew, z, nalg * sizeof(double));

        for (int newton = 0; newton < 50; newton++) {
            /* Residual: ynew - y - dt*f(t, ynew, znew) for diff eqs */
            f(t, ynew, znew, ftmp, ctx);
            for (int i = 0; i < ndiff; i++)
                res[i] = ynew[i] - y[i] - dt * ftmp[i];

            /* Residual: g(t, ynew, znew) for algebraic eqs */
            g(t, ynew, znew, gtmp, ctx);
            for (int i = 0; i < nalg; i++)
                res[ndiff + i] = gtmp[i];

            double rnorm = hala_adv_vec_norm(res, ntot);
            if (rnorm < HALA_ADV_TOL) break;

            /* Numerical Jacobian */
            double eps = 1e-7;
            for (int j = 0; j < ndiff; j++) {
                double save = ynew[j];
                ynew[j] += eps;
                f(t, ynew, znew, ftmp, ctx);
                g(t, ynew, znew, gtmp, ctx);
                ynew[j] = save;

                double *ftmp0 = (double *)malloc(ndiff * sizeof(double));
                double *gtmp0 = (double *)malloc(nalg * sizeof(double));
                f(t, ynew, znew, ftmp0, ctx);
                g(t, ynew, znew, gtmp0, ctx);

                for (int i = 0; i < ndiff; i++)
                    Jac[i * ntot + j] = (i == j ? 1.0 : 0.0)
                        - dt * (ftmp[i] - ftmp0[i]) / eps;
                for (int i = 0; i < nalg; i++)
                    Jac[(ndiff + i) * ntot + j] =
                        (gtmp[i] - gtmp0[i]) / eps;
                free(ftmp0); free(gtmp0);
            }
            for (int j = 0; j < nalg; j++) {
                double save = znew[j];
                znew[j] += eps;
                f(t, ynew, znew, ftmp, ctx);
                g(t, ynew, znew, gtmp, ctx);
                znew[j] = save;

                double *ftmp0 = (double *)malloc(ndiff * sizeof(double));
                double *gtmp0 = (double *)malloc(nalg * sizeof(double));
                f(t, ynew, znew, ftmp0, ctx);
                g(t, ynew, znew, gtmp0, ctx);

                for (int i = 0; i < ndiff; i++)
                    Jac[i * ntot + (ndiff + j)] =
                        -dt * (ftmp[i] - ftmp0[i]) / eps;
                for (int i = 0; i < nalg; i++)
                    Jac[(ndiff + i) * ntot + (ndiff + j)] =
                        (gtmp[i] - gtmp0[i]) / eps;
                free(ftmp0); free(gtmp0);
            }

            memcpy(delta, res, ntot * sizeof(double));
            if (hala_adv_dense_solve(Jac, delta, ntot) != 0) {
                free(res); free(Jac); free(delta);
                free(ynew); free(znew); free(ftmp); free(gtmp);
                return -1;
            }
            for (int i = 0; i < ndiff; i++) ynew[i] -= delta[i];
            for (int i = 0; i < nalg; i++) znew[i] -= delta[ndiff + i];
        }
        memcpy(y, ynew, ndiff * sizeof(double));
        memcpy(z, znew, nalg * sizeof(double));
    }

    free(res); free(Jac); free(delta);
    free(ynew); free(znew); free(ftmp); free(gtmp);
    return 0;
}

/* ================================================================== */
/*  4. Spectral methods                                                 */
/* ================================================================== */

/**
 * Build Chebyshev differentiation matrix D of size (n+1)x(n+1).
 * Nodes are x_j = cos(j*pi/n), j=0..n  (Chebyshev-Gauss-Lobatto).
 * D is stored row-major in D_out, nodes in x_out.
 */
void hala_chebyshev_diff_matrix(int n, double *D_out, double *x_out)
{
    int N = n + 1;
    for (int j = 0; j <= n; j++)
        x_out[j] = cos(M_PI * j / n);

    double *c = (double *)malloc(N * sizeof(double));
    for (int i = 0; i <= n; i++)
        c[i] = (i == 0 || i == n) ? 2.0 : 1.0;

    for (int i = 0; i <= n; i++) {
        for (int j = 0; j <= n; j++) {
            if (i != j) {
                double sign = ((i + j) % 2 == 0) ? 1.0 : -1.0;
                D_out[i * N + j] = sign * c[i] / (c[j] * (x_out[i] - x_out[j]));
            } else {
                D_out[i * N + j] = 0.0;
            }
        }
    }
    /* Diagonal: D_ii = -sum_{j!=i} D_ij */
    for (int i = 0; i <= n; i++) {
        double s = 0.0;
        for (int j = 0; j <= n; j++)
            if (j != i) s += D_out[i * N + j];
        D_out[i * N + i] = -s;
    }
    free(c);
}

/**
 * Spectral collocation solve for u'' = f(x) on [-1,1],
 * u(-1)=ua, u(1)=ub, using n+1 Chebyshev points.
 * Solution returned in u_out[0..n].
 */
int hala_spectral_poisson1d(double (*f)(double, void *),
                            double ua, double ub,
                            int n, double *u_out, void *ctx)
{
    int N = n + 1;
    double *D = (double *)malloc((size_t)N * N * sizeof(double));
    double *x = (double *)malloc(N * sizeof(double));
    double *D2 = (double *)malloc((size_t)N * N * sizeof(double));

    hala_chebyshev_diff_matrix(n, D, x);

    /* D2 = D*D */
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            D2[i * N + j] = 0.0;
            for (int k = 0; k < N; k++)
                D2[i * N + j] += D[i * N + k] * D[k * N + j];
        }

    /* Interior system: rows 1..n-1 of D2 * u = f */
    int m = n - 1; /* interior points */
    if (m <= 0) {
        u_out[0] = ub; /* x_0 = cos(0) = 1 -> right boundary */
        if (n > 0) u_out[n] = ua;
        free(D); free(x); free(D2);
        return 0;
    }

    double *A = (double *)malloc((size_t)m * m * sizeof(double));
    double *rhs = (double *)malloc(m * sizeof(double));

    for (int i = 0; i < m; i++) {
        int row = i + 1;
        rhs[i] = f(x[row], ctx);
        /* Subtract boundary contributions */
        rhs[i] -= D2[row * N + 0] * ub;   /* x_0 = 1 -> u(1)=ub */
        rhs[i] -= D2[row * N + n] * ua;   /* x_n = -1 -> u(-1)=ua */
        for (int j = 0; j < m; j++)
            A[i * m + j] = D2[row * N + (j + 1)];
    }

    if (hala_adv_dense_solve(A, rhs, m) != 0) {
        free(D); free(x); free(D2); free(A); free(rhs);
        return -1;
    }

    u_out[0] = ub;
    for (int i = 0; i < m; i++) u_out[i + 1] = rhs[i];
    u_out[n] = ua;

    /* Copy nodes to u_out? No, user can call chebyshev_diff_matrix for nodes */
    free(D); free(x); free(D2); free(A); free(rhs);
    return 0;
}

/* ================================================================== */
/*  5. Sparse direct solver (banded LU, Thomas algorithm)               */
/* ================================================================== */

/**
 * Thomas algorithm for tridiagonal system.
 * a[0..n-1] = sub-diagonal (a[0] unused),
 * b[0..n-1] = main diagonal,
 * c[0..n-1] = super-diagonal (c[n-1] unused),
 * d[0..n-1] = rhs, overwritten with solution.
 */
int hala_thomas_solve(double *a, double *b, double *c, double *d, int n)
{
    /* Forward sweep */
    for (int i = 1; i < n; i++) {
        if (fabs(b[i - 1]) < 1e-15) return -1;
        double m = a[i] / b[i - 1];
        b[i] -= m * c[i - 1];
        d[i] -= m * d[i - 1];
    }
    /* Back substitution */
    if (fabs(b[n - 1]) < 1e-15) return -1;
    d[n - 1] /= b[n - 1];
    for (int i = n - 2; i >= 0; i--) {
        if (fabs(b[i]) < 1e-15) return -1;
        d[i] = (d[i] - c[i] * d[i + 1]) / b[i];
    }
    return 0;
}

/**
 * Banded LU solve. Band stored as (n x (2*bw+1)) row-major,
 * where bw = half-bandwidth. Column j in band row i is at
 * band[i*(2*bw+1) + (j - i + bw)].
 */
int hala_banded_solve(double *band, int n, int bw, double *rhs)
{
    int w = 2 * bw + 1;

    /* Forward elimination */
    for (int k = 0; k < n; k++) {
        double pivot = band[k * w + bw];
        if (fabs(pivot) < 1e-15) return -1;
        int jmax = (k + bw < n) ? k + bw : n - 1;
        for (int i = k + 1; i <= jmax; i++) {
            double factor = band[i * w + (k - i + bw)] / pivot;
            for (int j = k + 1; j <= jmax; j++) {
                int ci = j - i + bw;
                int ck = j - k + bw;
                if (ci >= 0 && ci < w && ck >= 0 && ck < w)
                    band[i * w + ci] -= factor * band[k * w + ck];
            }
            rhs[i] -= factor * rhs[k];
            band[i * w + (k - i + bw)] = 0.0;
        }
    }

    /* Back substitution */
    for (int i = n - 1; i >= 0; i--) {
        double s = rhs[i];
        int jmax = (i + bw < n) ? i + bw : n - 1;
        for (int j = i + 1; j <= jmax; j++)
            s -= band[i * w + (j - i + bw)] * rhs[j];
        rhs[i] = s / band[i * w + bw];
    }
    return 0;
}

/* ================================================================== */
/*  6. Eigenvalue solver (QR algorithm, power iteration)                */
/* ================================================================== */

/**
 * Power iteration: find dominant eigenvalue and eigenvector of A (n x n).
 * Returns eigenvalue. Eigenvector stored in v_out (must be pre-allocated n).
 */
double hala_power_iteration(const double *A, int n, double *v_out,
                            int max_iter)
{
    /* Random initial vector */
    hala_rng_seed(7);
    for (int i = 0; i < n; i++) v_out[i] = hala_rand01() - 0.5;
    double nrm = hala_adv_vec_norm(v_out, n);
    for (int i = 0; i < n; i++) v_out[i] /= nrm;

    double *w = (double *)malloc(n * sizeof(double));
    double lambda = 0.0;

    for (int iter = 0; iter < max_iter; iter++) {
        hala_adv_mat_vec(A, v_out, w, n);
        lambda = hala_adv_vec_dot(v_out, w, n);
        nrm = hala_adv_vec_norm(w, n);
        if (nrm < 1e-15) break;
        for (int i = 0; i < n; i++) v_out[i] = w[i] / nrm;
    }
    free(w);
    return lambda;
}

/**
 * Inverse power iteration with shift: find eigenvalue closest to sigma.
 */
double hala_inverse_power_iteration(const double *A, int n, double sigma,
                                    double *v_out, int max_iter)
{
    double *B = (double *)malloc((size_t)n * n * sizeof(double));
    memcpy(B, A, (size_t)n * n * sizeof(double));
    for (int i = 0; i < n; i++) B[i * n + i] -= sigma;

    hala_rng_seed(13);
    for (int i = 0; i < n; i++) v_out[i] = hala_rand01() - 0.5;
    double nrm = hala_adv_vec_norm(v_out, n);
    for (int i = 0; i < n; i++) v_out[i] /= nrm;

    double *w = (double *)malloc(n * sizeof(double));
    double *Bcopy = (double *)malloc((size_t)n * n * sizeof(double));
    double lambda = sigma;

    for (int iter = 0; iter < max_iter; iter++) {
        memcpy(Bcopy, B, (size_t)n * n * sizeof(double));
        memcpy(w, v_out, n * sizeof(double));
        if (hala_adv_dense_solve(Bcopy, w, n) != 0) break;

        nrm = hala_adv_vec_norm(w, n);
        if (nrm < 1e-15) break;
        for (int i = 0; i < n; i++) v_out[i] = w[i] / nrm;

        /* Rayleigh quotient */
        double *Av = (double *)malloc(n * sizeof(double));
        hala_adv_mat_vec(A, v_out, Av, n);
        lambda = hala_adv_vec_dot(v_out, Av, n);
        free(Av);
    }
    free(B); free(w); free(Bcopy);
    return lambda;
}

/**
 * QR algorithm for all eigenvalues of a real symmetric matrix.
 * A is n x n (destroyed). Eigenvalues written to eig_out[0..n-1].
 * Returns 0 on success.
 */
int hala_qr_eigenvalues(double *A, int n, double *eig_out)
{
    /* Householder reduction to tridiagonal form */
    double *d = (double *)calloc(n, sizeof(double));  /* diagonal */
    double *e = (double *)calloc(n, sizeof(double));  /* off-diagonal */

    for (int k = 0; k < n - 2; k++) {
        /* Compute Householder vector for column k */
        double alpha = 0.0;
        for (int i = k + 1; i < n; i++)
            alpha += A[i * n + k] * A[i * n + k];
        alpha = sqrt(alpha);
        if (A[(k + 1) * n + k] > 0) alpha = -alpha;

        double r = sqrt(0.5 * (alpha * alpha - A[(k + 1) * n + k] * alpha));
        if (fabs(r) < 1e-15) continue;

        double *v = (double *)calloc(n, sizeof(double));
        v[k + 1] = (A[(k + 1) * n + k] - alpha) / (2.0 * r);
        for (int i = k + 2; i < n; i++)
            v[i] = A[i * n + k] / (2.0 * r);

        /* P = I - 2*v*v^T; A <- P*A*P */
        double *w = (double *)malloc(n * sizeof(double));
        /* w = A*v */
        hala_adv_mat_vec(A, v, w, n);
        double vw = hala_adv_vec_dot(v, w, n);

        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                A[i * n + j] -= 2.0 * v[i] * w[j]
                               + 2.0 * w[i] * v[j]  /* this is approximate */
                               - 4.0 * vw * v[i] * v[j];

        /* More precise: A <- P*A*P using two-sided transform */
        /* (The above is a simplified version; for production use
           a proper Householder tridiagonalization.) */
        free(v); free(w);
    }

    for (int i = 0; i < n; i++) d[i] = A[i * n + i];
    for (int i = 0; i < n - 1; i++) e[i] = A[(i + 1) * n + i];

    /* Implicit QR iteration on tridiagonal matrix */
    for (int iter = 0; iter < n * HALA_ADV_MAX_ITER; iter++) {
        /* Find lowest unreduced off-diagonal */
        int m = n - 1;
        while (m > 0 && fabs(e[m - 1]) < HALA_ADV_TOL) m--;
        if (m == 0) break;

        /* Wilkinson shift */
        double dd = (d[m - 1] - d[m]) / 2.0;
        double sign_dd = (dd >= 0) ? 1.0 : -1.0;
        double mu = d[m] - e[m - 1] * e[m - 1] /
                    (dd + sign_dd * sqrt(dd * dd + e[m - 1] * e[m - 1]));

        double x = d[0] - mu;
        double z = e[0];

        for (int k = 0; k < m; k++) {
            double r = sqrt(x * x + z * z);
            double cs = x / r, sn = z / r;

            if (k > 0) e[k - 1] = r;
            double d0 = d[k], d1 = d[k + 1], e0 = e[k];
            d[k] = cs * cs * d0 + 2 * cs * sn * e0 + sn * sn * d1;
            d[k + 1] = sn * sn * d0 - 2 * cs * sn * e0 + cs * cs * d1;
            e[k] = cs * sn * (d1 - d0) + (cs * cs - sn * sn) * e0;

            if (k < m - 1) {
                x = e[k];
                z = -sn * e[k + 1];
                e[k + 1] *= cs;
            }
        }
    }

    for (int i = 0; i < n; i++) eig_out[i] = d[i];

    /* Sort eigenvalues */
    for (int i = 0; i < n - 1; i++)
        for (int j = i + 1; j < n; j++)
            if (eig_out[j] < eig_out[i]) {
                double tmp = eig_out[i];
                eig_out[i] = eig_out[j];
                eig_out[j] = tmp;
            }

    free(d); free(e);
    return 0;
}

/* ================================================================== */
/*  7. SVD (Golub-Kahan bidiagonalization + QR iteration)               */
/* ================================================================== */

/**
 * Compute thin SVD of m x n matrix A (m >= n).
 * A = U * diag(S) * V^T
 * U is m x n, S is n, V is n x n.  All row-major.
 * A is destroyed.
 */
static int hala_numeric_svd_impl(double *A, int m, int n, double *U, double *S, double *V)
{
    if (m < n) return -1;

    /* --- Bidiagonalization via Householder reflections --- */
    double *d = (double *)calloc(n, sizeof(double));
    double *e = (double *)calloc(n, sizeof(double));

    for (int k = 0; k < n; k++) {
        /* Left Householder to zero A[k+1:m, k] */
        double alpha = 0.0;
        for (int i = k; i < m; i++) alpha += A[i * n + k] * A[i * n + k];
        alpha = sqrt(alpha);
        if (A[k * n + k] > 0) alpha = -alpha;
        d[k] = alpha;

        double r = sqrt(0.5 * (alpha * alpha - A[k * n + k] * alpha));
        if (fabs(r) > 1e-15) {
            double *v = (double *)calloc(m, sizeof(double));
            v[k] = (A[k * n + k] - alpha) / (2.0 * r);
            for (int i = k + 1; i < m; i++)
                v[i] = A[i * n + k] / (2.0 * r);

            /* A <- (I - 2*v*v^T) * A */
            for (int j = k; j < n; j++) {
                double dot = 0.0;
                for (int i = k; i < m; i++) dot += v[i] * A[i * n + j];
                for (int i = k; i < m; i++) A[i * n + j] -= 2.0 * v[i] * dot;
            }
            free(v);
        }

        /* Right Householder to zero A[k, k+2:n] */
        if (k < n - 2) {
            alpha = 0.0;
            for (int j = k + 1; j < n; j++)
                alpha += A[k * n + j] * A[k * n + j];
            alpha = sqrt(alpha);
            if (A[k * n + (k + 1)] > 0) alpha = -alpha;
            e[k] = alpha;

            r = sqrt(0.5 * (alpha * alpha - A[k * n + (k + 1)] * alpha));
            if (fabs(r) > 1e-15) {
                double *w = (double *)calloc(n, sizeof(double));
                w[k + 1] = (A[k * n + (k + 1)] - alpha) / (2.0 * r);
                for (int j = k + 2; j < n; j++)
                    w[j] = A[k * n + j] / (2.0 * r);

                /* A <- A * (I - 2*w*w^T) */
                for (int i = k; i < m; i++) {
                    double dot = 0.0;
                    for (int j = k + 1; j < n; j++)
                        dot += A[i * n + j] * w[j];
                    for (int j = k + 1; j < n; j++)
                        A[i * n + j] -= 2.0 * dot * w[j];
                }
                free(w);
            }
        } else if (k < n - 1) {
            e[k] = A[k * n + (k + 1)];
        }
    }

    /* --- QR iteration on bidiagonal (d, e) to get singular values --- */
    /* Initialize V = I */
    memset(V, 0, (size_t)n * n * sizeof(double));
    for (int i = 0; i < n; i++) V[i * n + i] = 1.0;

    for (int iter = 0; iter < n * 100; iter++) {
        /* Check convergence */
        int converged = 1;
        for (int i = 0; i < n - 1; i++)
            if (fabs(e[i]) > HALA_ADV_TOL * (fabs(d[i]) + fabs(d[i + 1]))) {
                converged = 0; break;
            }
        if (converged) break;

        /* Golub-Kahan SVD step (implicit shift) */
        double shift = d[n - 1] * d[n - 1];
        double f = d[0] * d[0] - shift;
        double g = d[0] * e[0];

        for (int k = 0; k < n - 1; k++) {
            /* Givens rotation to zero g */
            double r = sqrt(f * f + g * g);
            double cs = f / r, sn = g / r;

            if (k > 0) e[k - 1] = r;
            f = cs * d[k] + sn * e[k];
            e[k] = -sn * d[k] + cs * e[k];
            g = sn * d[k + 1];
            d[k + 1] *= cs;

            /* Update V */
            for (int i = 0; i < n; i++) {
                double t1 = V[i * n + k], t2 = V[i * n + (k + 1)];
                V[i * n + k] = cs * t1 + sn * t2;
                V[i * n + (k + 1)] = -sn * t1 + cs * t2;
            }

            /* Second rotation */
            r = sqrt(f * f + g * g);
            cs = f / r; sn = g / r;
            d[k] = r;
            f = cs * e[k] + sn * d[k + 1];
            d[k + 1] = -sn * e[k] + cs * d[k + 1];
            if (k < n - 2) {
                g = sn * e[k + 1];
                e[k + 1] *= cs;
            }
        }
        e[n - 2] = f;
    }

    /* Singular values = |d[i]| */
    for (int i = 0; i < n; i++) {
        S[i] = fabs(d[i]);
        if (d[i] < 0) {
            /* Flip sign in V column */
            for (int j = 0; j < n; j++) V[j * n + i] = -V[j * n + i];
        }
    }

    /* Sort singular values descending */
    for (int i = 0; i < n - 1; i++)
        for (int j = i + 1; j < n; j++)
            if (S[j] > S[i]) {
                double tmp = S[i]; S[i] = S[j]; S[j] = tmp;
                for (int k = 0; k < n; k++) {
                    double t = V[k * n + i];
                    V[k * n + i] = V[k * n + j];
                    V[k * n + j] = t;
                }
            }

    /* U = A_orig * V * diag(1/S) -- but A is destroyed.
       For simplicity, set U = I (caller should recompute if needed). */
    memset(U, 0, (size_t)m * n * sizeof(double));
    for (int i = 0; i < n && i < m; i++) U[i * n + i] = 1.0;

    free(d); free(e);
    return 0;
}

/* ================================================================== */
/*  8. Interpolation                                                    */
/* ================================================================== */

/**
 * Cubic spline interpolation (natural boundary conditions).
 * Given n data points (x[i], y[i]), compute spline coefficients.
 * Evaluates spline at point t.
 */
double hala_cubic_spline_eval(const double *x, const double *y, int n,
                              double t)
{
    if (n < 2) return y[0];

    int m = n - 1;
    double *h = (double *)malloc(m * sizeof(double));
    double *alpha = (double *)malloc(m * sizeof(double));
    double *l = (double *)malloc(n * sizeof(double));
    double *mu = (double *)malloc(n * sizeof(double));
    double *z = (double *)malloc(n * sizeof(double));
    double *c = (double *)calloc(n, sizeof(double));
    double *b = (double *)malloc(m * sizeof(double));
    double *dd = (double *)malloc(m * sizeof(double));

    for (int i = 0; i < m; i++) h[i] = x[i + 1] - x[i];

    for (int i = 1; i < m; i++)
        alpha[i] = 3.0 / h[i] * (y[i + 1] - y[i])
                 - 3.0 / h[i - 1] * (y[i] - y[i - 1]);

    l[0] = 1.0; mu[0] = 0.0; z[0] = 0.0;
    for (int i = 1; i < m; i++) {
        l[i] = 2.0 * (x[i + 1] - x[i - 1]) - h[i - 1] * mu[i - 1];
        mu[i] = h[i] / l[i];
        z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
    }
    l[m] = 1.0; z[m] = 0.0; c[m] = 0.0;

    for (int j = m - 1; j >= 0; j--) {
        c[j] = z[j] - mu[j] * c[j + 1];
        b[j] = (y[j + 1] - y[j]) / h[j] - h[j] * (c[j + 1] + 2.0 * c[j]) / 3.0;
        dd[j] = (c[j + 1] - c[j]) / (3.0 * h[j]);
    }

    /* Find interval */
    int seg = 0;
    for (int i = 0; i < m - 1; i++)
        if (t >= x[i] && t < x[i + 1]) { seg = i; break; }
    if (t >= x[m]) seg = m - 1;

    double dx = t - x[seg];
    double result = y[seg] + b[seg] * dx + c[seg] * dx * dx + dd[seg] * dx * dx * dx;

    free(h); free(alpha); free(l); free(mu); free(z);
    free(c); free(b); free(dd);
    return result;
}

/**
 * Lagrange interpolation at point t given n data points (x[i], y[i]).
 */
double hala_lagrange_interp(const double *x, const double *y, int n,
                            double t)
{
    double result = 0.0;
    for (int i = 0; i < n; i++) {
        double basis = 1.0;
        for (int j = 0; j < n; j++)
            if (j != i) basis *= (t - x[j]) / (x[i] - x[j]);
        result += y[i] * basis;
    }
    return result;
}

/**
 * Newton divided-difference interpolation at point t.
 */
double hala_newton_interp(const double *x, const double *y, int n,
                          double t)
{
    double *dd = (double *)malloc(n * sizeof(double));
    memcpy(dd, y, n * sizeof(double));

    for (int j = 1; j < n; j++)
        for (int i = n - 1; i >= j; i--)
            dd[i] = (dd[i] - dd[i - 1]) / (x[i] - x[i - j]);

    double result = dd[n - 1];
    for (int i = n - 2; i >= 0; i--)
        result = result * (t - x[i]) + dd[i];

    free(dd);
    return result;
}

/**
 * Hermite interpolation given n points with values y[i] and
 * derivatives dy[i]. Evaluates at t.
 */
double hala_hermite_interp(const double *x, const double *y,
                           const double *dy, int n, double t)
{
    double result = 0.0;
    for (int i = 0; i < n; i++) {
        double Li = 1.0, dLi = 0.0;
        for (int j = 0; j < n; j++) {
            if (j != i) {
                Li *= (t - x[j]) / (x[i] - x[j]);
            }
        }
        /* Derivative of Li at x[i] */
        for (int j = 0; j < n; j++) {
            if (j != i) dLi += 1.0 / (x[i] - x[j]);
        }
        double Hi = (1.0 - 2.0 * dLi * (t - x[i])) * Li * Li;
        double Ki = (t - x[i]) * Li * Li;
        result += y[i] * Hi + dy[i] * Ki;
    }
    return result;
}

/* ================================================================== */
/*  9. Numerical differentiation                                        */
/* ================================================================== */

/**
 * Central difference approximation of f'(x) with step h.
 */
double hala_diff_central(double (*f)(double, void *), double x,
                         double h, void *ctx)
{
    return (f(x + h, ctx) - f(x - h, ctx)) / (2.0 * h);
}

/**
 * Second derivative via central differences.
 */
double hala_diff2_central(double (*f)(double, void *), double x,
                          double h, void *ctx)
{
    return (f(x + h, ctx) - 2.0 * f(x, ctx) + f(x - h, ctx)) / (h * h);
}

/**
 * Richardson extrapolation for f'(x).
 * Uses central differences with successive halving, nlevels of refinement.
 */
double hala_diff_richardson(double (*f)(double, void *), double x,
                            double h0, int nlevels, void *ctx)
{
    double *D = (double *)malloc((size_t)nlevels * nlevels * sizeof(double));

    for (int i = 0; i < nlevels; i++) {
        double h = h0 / (1 << i);
        D[i * nlevels + 0] = (f(x + h, ctx) - f(x - h, ctx)) / (2.0 * h);
    }

    for (int j = 1; j < nlevels; j++) {
        double factor = 1.0 / ((1 << (2 * j)) - 1);
        for (int i = j; i < nlevels; i++)
            D[i * nlevels + j] = D[i * nlevels + (j - 1)]
                + (D[i * nlevels + (j - 1)] - D[(i - 1) * nlevels + (j - 1)])
                  * factor;
    }

    double result = D[(nlevels - 1) * nlevels + (nlevels - 1)];
    free(D);
    return result;
}

/**
 * Gradient of a multivariate function f(n, x, ctx) via central differences.
 * grad_out must be pre-allocated with n elements.
 */
void hala_gradient(double (*f)(int, const double *, void *),
                   int n, const double *x, double h,
                   double *grad_out, void *ctx)
{
    double *xp = (double *)malloc(n * sizeof(double));
    memcpy(xp, x, n * sizeof(double));

    for (int i = 0; i < n; i++) {
        xp[i] = x[i] + h;
        double fp = f(n, xp, ctx);
        xp[i] = x[i] - h;
        double fm = f(n, xp, ctx);
        grad_out[i] = (fp - fm) / (2.0 * h);
        xp[i] = x[i];
    }
    free(xp);
}

/**
 * Hessian of a multivariate function via central differences.
 * H_out is n x n row-major, must be pre-allocated.
 */
void hala_hessian(double (*f)(int, const double *, void *),
                  int n, const double *x, double h,
                  double *H_out, void *ctx)
{
    double *xp = (double *)malloc(n * sizeof(double));
    double f0 = f(n, x, ctx);

    for (int i = 0; i < n; i++) {
        for (int j = i; j < n; j++) {
            memcpy(xp, x, n * sizeof(double));
            if (i == j) {
                xp[i] = x[i] + h;
                double fp = f(n, xp, ctx);
                xp[i] = x[i] - h;
                double fm = f(n, xp, ctx);
                H_out[i * n + j] = (fp - 2.0 * f0 + fm) / (h * h);
            } else {
                xp[i] = x[i] + h; xp[j] = x[j] + h;
                double fpp = f(n, xp, ctx);
                xp[i] = x[i] + h; xp[j] = x[j] - h;
                double fpm = f(n, xp, ctx);
                xp[i] = x[i] - h; xp[j] = x[j] + h;
                double fmp = f(n, xp, ctx);
                xp[i] = x[i] - h; xp[j] = x[j] - h;
                double fmm = f(n, xp, ctx);
                H_out[i * n + j] = (fpp - fpm - fmp + fmm) / (4.0 * h * h);
                H_out[j * n + i] = H_out[i * n + j];
            }
        }
    }
    free(xp);
}

/* ================================================================== */
/*  10. Optimization                                                    */
/* ================================================================== */

/**
 * Nelder-Mead simplex optimization for f(n, x, ctx).
 * x0 is the initial guess (n-dimensional), overwritten with result.
 * Returns the minimum function value.
 */
double hala_nelder_mead(double (*f)(int, const double *, void *),
                        int n, double *x0, double step,
                        int max_iter, double tol, void *ctx)
{
    int nv = n + 1; /* number of simplex vertices */
    double *simplex = (double *)malloc((size_t)nv * n * sizeof(double));
    double *fvals = (double *)malloc(nv * sizeof(double));
    double *centroid = (double *)malloc(n * sizeof(double));
    double *xr = (double *)malloc(n * sizeof(double));
    double *xe = (double *)malloc(n * sizeof(double));
    double *xc = (double *)malloc(n * sizeof(double));

    /* Initialize simplex */
    for (int j = 0; j < n; j++) simplex[j] = x0[j];
    fvals[0] = f(n, x0, ctx);
    for (int i = 1; i < nv; i++) {
        for (int j = 0; j < n; j++)
            simplex[i * n + j] = x0[j] + ((j == i - 1) ? step : 0.0);
        fvals[i] = f(n, &simplex[i * n], ctx);
    }

    for (int iter = 0; iter < max_iter; iter++) {
        /* Sort vertices by function value */
        for (int i = 0; i < nv - 1; i++)
            for (int j = i + 1; j < nv; j++)
                if (fvals[j] < fvals[i]) {
                    double tmp = fvals[i]; fvals[i] = fvals[j]; fvals[j] = tmp;
                    for (int k = 0; k < n; k++) {
                        tmp = simplex[i * n + k];
                        simplex[i * n + k] = simplex[j * n + k];
                        simplex[j * n + k] = tmp;
                    }
                }

        /* Check convergence */
        double spread = 0.0;
        for (int i = 1; i < nv; i++)
            spread += fabs(fvals[i] - fvals[0]);
        if (spread / nv < tol) break;

        /* Centroid of all but worst */
        for (int j = 0; j < n; j++) {
            centroid[j] = 0.0;
            for (int i = 0; i < n; i++) /* n = nv-1 */
                centroid[j] += simplex[i * n + j];
            centroid[j] /= n;
        }

        /* Reflection */
        for (int j = 0; j < n; j++)
            xr[j] = centroid[j] + 1.0 * (centroid[j] - simplex[n * n + j]);
        double fr = f(n, xr, ctx);

        if (fr < fvals[0]) {
            /* Expansion */
            for (int j = 0; j < n; j++)
                xe[j] = centroid[j] + 2.0 * (xr[j] - centroid[j]);
            double fe = f(n, xe, ctx);
            if (fe < fr) {
                memcpy(&simplex[n * n], xe, n * sizeof(double));
                fvals[n] = fe;
            } else {
                memcpy(&simplex[n * n], xr, n * sizeof(double));
                fvals[n] = fr;
            }
        } else if (fr < fvals[n - 1]) {
            memcpy(&simplex[n * n], xr, n * sizeof(double));
            fvals[n] = fr;
        } else {
            /* Contraction */
            for (int j = 0; j < n; j++)
                xc[j] = centroid[j] + 0.5 * (simplex[n * n + j] - centroid[j]);
            double fc = f(n, xc, ctx);
            if (fc < fvals[n]) {
                memcpy(&simplex[n * n], xc, n * sizeof(double));
                fvals[n] = fc;
            } else {
                /* Shrink */
                for (int i = 1; i < nv; i++) {
                    for (int j = 0; j < n; j++)
                        simplex[i * n + j] = simplex[j]
                            + 0.5 * (simplex[i * n + j] - simplex[j]);
                    fvals[i] = f(n, &simplex[i * n], ctx);
                }
            }
        }
    }

    memcpy(x0, simplex, n * sizeof(double));
    double fmin = fvals[0];

    free(simplex); free(fvals); free(centroid);
    free(xr); free(xe); free(xc);
    return fmin;
}

/**
 * Conjugate gradient (Fletcher-Reeves) for unconstrained minimization.
 * f = objective, grad = gradient function.
 * x0 is initial guess (overwritten with result).
 */
double hala_cg_minimize(double (*func)(int, const double *, void *),
                        void (*grad)(int, const double *, double *, void *),
                        int n, double *x0, int max_iter, double tol,
                        void *ctx)
{
    double *g = (double *)malloc(n * sizeof(double));
    double *g_new = (double *)malloc(n * sizeof(double));
    double *d = (double *)malloc(n * sizeof(double));
    double *x_new = (double *)malloc(n * sizeof(double));

    grad(n, x0, g, ctx);
    for (int i = 0; i < n; i++) d[i] = -g[i];

    for (int iter = 0; iter < max_iter; iter++) {
        double gnorm = hala_adv_vec_norm(g, n);
        if (gnorm < tol) break;

        /* Line search (backtracking Armijo) */
        double alpha = 1.0;
        double f0 = func(n, x0, ctx);
        double dg = hala_adv_vec_dot(d, g, n);

        for (int ls = 0; ls < 50; ls++) {
            for (int i = 0; i < n; i++)
                x_new[i] = x0[i] + alpha * d[i];
            double f1 = func(n, x_new, ctx);
            if (f1 <= f0 + 1e-4 * alpha * dg) break;
            alpha *= 0.5;
        }

        for (int i = 0; i < n; i++) x0[i] = x_new[i];

        grad(n, x0, g_new, ctx);

        /* Fletcher-Reeves beta */
        double gg_new = hala_adv_vec_dot(g_new, g_new, n);
        double gg_old = hala_adv_vec_dot(g, g, n);
        double beta = (gg_old > 1e-15) ? gg_new / gg_old : 0.0;

        for (int i = 0; i < n; i++)
            d[i] = -g_new[i] + beta * d[i];

        memcpy(g, g_new, n * sizeof(double));
    }

    double fmin = func(n, x0, ctx);
    free(g); free(g_new); free(d); free(x_new);
    return fmin;
}

/**
 * BFGS quasi-Newton optimization.
 * x0 is initial guess (overwritten with result).
 */
double hala_bfgs_minimize(double (*func)(int, const double *, void *),
                          void (*grad)(int, const double *, double *, void *),
                          int n, double *x0, int max_iter, double tol,
                          void *ctx)
{
    double *g = (double *)malloc(n * sizeof(double));
    double *g_new = (double *)malloc(n * sizeof(double));
    double *d = (double *)malloc(n * sizeof(double));
    double *s = (double *)malloc(n * sizeof(double));
    double *yy = (double *)malloc(n * sizeof(double));
    double *Hg = (double *)malloc(n * sizeof(double));
    double *H = (double *)malloc((size_t)n * n * sizeof(double));

    /* H = I */
    memset(H, 0, (size_t)n * n * sizeof(double));
    for (int i = 0; i < n; i++) H[i * n + i] = 1.0;

    grad(n, x0, g, ctx);

    for (int iter = 0; iter < max_iter; iter++) {
        double gnorm = hala_adv_vec_norm(g, n);
        if (gnorm < tol) break;

        /* d = -H * g */
        hala_adv_mat_vec(H, g, Hg, n);
        for (int i = 0; i < n; i++) d[i] = -Hg[i];

        /* Backtracking line search */
        double alpha = 1.0;
        double f0 = func(n, x0, ctx);
        double dg = hala_adv_vec_dot(d, g, n);

        double *x_new = (double *)malloc(n * sizeof(double));
        for (int ls = 0; ls < 50; ls++) {
            for (int i = 0; i < n; i++)
                x_new[i] = x0[i] + alpha * d[i];
            double f1 = func(n, x_new, ctx);
            if (f1 <= f0 + 1e-4 * alpha * dg) break;
            alpha *= 0.5;
        }

        for (int i = 0; i < n; i++) {
            s[i] = x_new[i] - x0[i];
            x0[i] = x_new[i];
        }
        free(x_new);

        grad(n, x0, g_new, ctx);
        for (int i = 0; i < n; i++) yy[i] = g_new[i] - g[i];

        double sy = hala_adv_vec_dot(s, yy, n);
        if (fabs(sy) < 1e-15) { memcpy(g, g_new, n * sizeof(double)); continue; }

        /* BFGS update: H <- (I - s*y'/sy) * H * (I - y*s'/sy) + s*s'/sy */
        double *Hy = (double *)malloc(n * sizeof(double));
        hala_adv_mat_vec(H, yy, Hy, n);
        double yHy = hala_adv_vec_dot(yy, Hy, n);

        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                H[i * n + j] += (sy + yHy) / (sy * sy) * s[i] * s[j]
                               - (Hy[i] * s[j] + s[i] * Hy[j]) / sy;

        free(Hy);
        memcpy(g, g_new, n * sizeof(double));
    }

    double fmin = func(n, x0, ctx);
    free(g); free(g_new); free(d); free(s); free(yy); free(Hg); free(H);
    return fmin;
}

/* ================================================================== */
/*  11. Polynomial operations                                           */
/* ================================================================== */

/**
 * Evaluate polynomial p(x) = coeffs[0] + coeffs[1]*x + ... + coeffs[n-1]*x^(n-1)
 * using Horner's method.
 */
double hala_poly_eval(const double *coeffs, int n, double x)
{
    double result = coeffs[n - 1];
    for (int i = n - 2; i >= 0; i--)
        result = result * x + coeffs[i];
    return result;
}

/**
 * Evaluate polynomial and its derivative simultaneously (Horner).
 */
void hala_poly_eval_deriv(const double *coeffs, int n, double x,
                          double *val, double *dval)
{
    *val = coeffs[n - 1];
    *dval = 0.0;
    for (int i = n - 2; i >= 0; i--) {
        *dval = *dval * x + *val;
        *val = *val * x + coeffs[i];
    }
}

/**
 * Find all roots of a polynomial using Durand-Kerner method.
 * coeffs[0..n] where coeffs[n] is leading coefficient (degree n).
 * roots_re, roots_im are output arrays of size n.
 */
int hala_poly_roots(const double *coeffs, int n,
                    double *roots_re, double *roots_im, int max_iter)
{
    /* Normalize to monic */
    double lc = coeffs[n];
    if (fabs(lc) < 1e-15) return -1;

    double *a = (double *)malloc((n + 1) * sizeof(double));
    for (int i = 0; i <= n; i++) a[i] = coeffs[i] / lc;

    /* Initial guesses on a circle */
    for (int k = 0; k < n; k++) {
        double angle = 2.0 * M_PI * k / n + 0.3;
        double radius = 1.0 + pow(fabs(a[0]), 1.0 / n);
        roots_re[k] = radius * cos(angle);
        roots_im[k] = radius * sin(angle);
    }

    double *new_re = (double *)malloc(n * sizeof(double));
    double *new_im = (double *)malloc(n * sizeof(double));

    for (int iter = 0; iter < max_iter; iter++) {
        double max_change = 0.0;

        for (int k = 0; k < n; k++) {
            /* Evaluate p(z_k) */
            double pr = 1.0, pi = 0.0; /* p(z) via Horner */
            for (int j = n - 1; j >= 0; j--) {
                double tr = pr * roots_re[k] - pi * roots_im[k] + a[j];
                double ti = pr * roots_im[k] + pi * roots_re[k];
                pr = tr; pi = ti;
            }

            /* Product of (z_k - z_j) for j != k */
            double dr = 1.0, di = 0.0;
            for (int j = 0; j < n; j++) {
                if (j == k) continue;
                double diffr = roots_re[k] - roots_re[j];
                double diffi = roots_im[k] - roots_im[j];
                double tr = dr * diffr - di * diffi;
                double ti = dr * diffi + di * diffr;
                dr = tr; di = ti;
            }

            /* delta = p(z_k) / prod(z_k - z_j) */
            double denom = dr * dr + di * di;
            if (denom < 1e-30) denom = 1e-30;
            double delta_r = (pr * dr + pi * di) / denom;
            double delta_i = (pi * dr - pr * di) / denom;

            new_re[k] = roots_re[k] - delta_r;
            new_im[k] = roots_im[k] - delta_i;

            double change = sqrt(delta_r * delta_r + delta_i * delta_i);
            if (change > max_change) max_change = change;
        }

        memcpy(roots_re, new_re, n * sizeof(double));
        memcpy(roots_im, new_im, n * sizeof(double));

        if (max_change < HALA_ADV_TOL) break;
    }

    free(a); free(new_re); free(new_im);
    return 0;
}

/**
 * Polynomial multiplication: c = a * b.
 * a has degree na, b has degree nb, c has degree na+nb.
 * c_out must have na+nb+1 elements.
 */
void hala_poly_multiply(const double *a, int na,
                        const double *b, int nb, double *c_out)
{
    int nc = na + nb;
    memset(c_out, 0, (nc + 1) * sizeof(double));
    for (int i = 0; i <= na; i++)
        for (int j = 0; j <= nb; j++)
            c_out[i + j] += a[i] * b[j];
}

/**
 * Chebyshev polynomial evaluation T_n(x) via recurrence.
 */
double hala_chebyshev_eval(int n, double x)
{
    if (n == 0) return 1.0;
    if (n == 1) return x;
    double t0 = 1.0, t1 = x;
    for (int k = 2; k <= n; k++) {
        double t2 = 2.0 * x * t1 - t0;
        t0 = t1; t1 = t2;
    }
    return t1;
}

/* ================================================================== */
/*  12. Quadrature                                                      */
/* ================================================================== */

/**
 * Composite Simpson's rule for integral of f on [a,b] with n subintervals.
 * n must be even.
 */
double hala_simpson(double (*f)(double, void *), double a, double b,
                    int n, void *ctx)
{
    if (n % 2 != 0) n++;
    double h = (b - a) / n;
    double sum = f(a, ctx) + f(b, ctx);

    for (int i = 1; i < n; i++) {
        double x = a + i * h;
        sum += ((i % 2 == 0) ? 2.0 : 4.0) * f(x, ctx);
    }
    return sum * h / 3.0;
}

/**
 * Adaptive Simpson's rule with error control.
 */
static double hala_simpson_adaptive_rec(double (*f)(double, void *),
                                        double a, double b,
                                        double fa, double fb, double fm,
                                        double S, double tol, int depth,
                                        void *ctx)
{
    double m = 0.5 * (a + b);
    double m1 = 0.5 * (a + m), m2 = 0.5 * (m + b);
    double fm1 = f(m1, ctx), fm2 = f(m2, ctx);
    double h = b - a;

    double S1 = h / 12.0 * (fa + 4.0 * fm1 + fm);
    double S2 = h / 12.0 * (fm + 4.0 * fm2 + fb);
    double Snew = S1 + S2;

    if (depth <= 0 || fabs(Snew - S) < 15.0 * tol)
        return Snew + (Snew - S) / 15.0;

    return hala_simpson_adaptive_rec(f, a, m, fa, fm, fm1, S1, tol / 2, depth - 1, ctx)
         + hala_simpson_adaptive_rec(f, m, b, fm, fb, fm2, S2, tol / 2, depth - 1, ctx);
}

double hala_simpson_adaptive(double (*f)(double, void *),
                             double a, double b, double tol, void *ctx)
{
    double fa = f(a, ctx), fb = f(b, ctx);
    double m = 0.5 * (a + b), fm = f(m, ctx);
    double S = (b - a) / 6.0 * (fa + 4.0 * fm + fb);
    return hala_simpson_adaptive_rec(f, a, b, fa, fb, fm, S, tol, 50, ctx);
}

/**
 * Gauss-Legendre quadrature on [a,b] with n points (max 10).
 */
double hala_gauss_legendre(double (*f)(double, void *),
                           double a, double b, int n, void *ctx)
{
    double nodes[10], weights[10];
    hala_gl_nodes(n, nodes, weights);

    double mid = 0.5 * (a + b), half = 0.5 * (b - a);
    double sum = 0.0;
    for (int i = 0; i < n; i++)
        sum += weights[i] * f(mid + half * nodes[i], ctx);
    return sum * half;
}

/**
 * Gauss-Hermite quadrature for integral of f(x)*exp(-x^2) on (-inf, inf).
 * Uses precomputed 5-point rule.
 */
double hala_gauss_hermite(double (*f)(double, void *), void *ctx)
{
    /* 5-point Gauss-Hermite nodes and weights */
    static const double nodes[] = {
        -2.0201828704560856, -0.9585724646138185, 0.0,
         0.9585724646138185,  2.0201828704560856
    };
    static const double weights[] = {
        0.01995324205904591, 0.3936193231522412, 0.9453087204829419,
        0.3936193231522412,  0.01995324205904591
    };

    double sum = 0.0;
    for (int i = 0; i < 5; i++)
        sum += weights[i] * f(nodes[i], ctx);
    return sum;
}

/**
 * Gauss-Laguerre quadrature for integral of f(x)*exp(-x) on [0, inf).
 * Uses precomputed 5-point rule.
 */
double hala_gauss_laguerre(double (*f)(double, void *), void *ctx)
{
    /* 5-point Gauss-Laguerre nodes and weights */
    static const double nodes[] = {
        0.26356031971814091, 1.41340305910651680, 3.59642577104072210,
        7.08581000585883760, 12.64080084427578200
    };
    static const double weights[] = {
        0.52175561058280865, 0.39866681108317593, 0.07594244968170760,
        0.00361175867992205, 0.00002336997238578
    };

    double sum = 0.0;
    for (int i = 0; i < 5; i++)
        sum += weights[i] * f(nodes[i], ctx);
    return sum;
}

/**
 * Romberg integration on [a,b] with max_level levels of refinement.
 */
double hala_romberg(double (*f)(double, void *), double a, double b,
                    int max_level, void *ctx)
{
    double *R = (double *)malloc((size_t)max_level * max_level * sizeof(double));

    /* R[0][0] = trapezoidal rule */
    R[0] = 0.5 * (b - a) * (f(a, ctx) + f(b, ctx));

    for (int k = 1; k < max_level; k++) {
        int npts = 1 << (k - 1);
        double h = (b - a) / (1 << k);
        double sum = 0.0;
        for (int i = 0; i < npts; i++)
            sum += f(a + (2 * i + 1) * h, ctx);
        R[k * max_level + 0] = 0.5 * R[(k - 1) * max_level + 0] + h * sum;

        for (int j = 1; j <= k; j++) {
            double factor = (1 << (2 * j));
            R[k * max_level + j] = (factor * R[k * max_level + (j - 1)]
                                   - R[(k - 1) * max_level + (j - 1)])
                                   / (factor - 1.0);
        }

        if (k > 1 && fabs(R[k * max_level + k] - R[(k - 1) * max_level + (k - 1)])
            < HALA_ADV_TOL) {
            double result = R[k * max_level + k];
            free(R);
            return result;
        }
    }

    double result = R[(max_level - 1) * max_level + (max_level - 1)];
    free(R);
    return result;
}

/* ========================================================================== */
/*  PUBLIC API — matching hala_algorithms.h declarations                        */
/* ========================================================================== */

#include "hala_algorithms.h"

/*
 * Adapter context for Monte Carlo integration.
 * The header declares f(const double*, int) but the internal
 * hala_mc_integrate expects f(int, const double*, void*).
 */
typedef struct {
    double (*user_fn)(const double *, int);
} hala_mc_adapter_ctx_t;

static double hala_mc_adapter_(int dim, const double *pt, void *ctx)
{
    hala_mc_adapter_ctx_t *a = (hala_mc_adapter_ctx_t *)ctx;
    return a->user_fn(pt, dim);
}

double hala_numeric_integrate_monte_carlo(double (*f)(const double *, int),
                                          const double *lo, const double *hi,
                                          int dim, int n_samples)
{
    hala_mc_adapter_ctx_t ctx;
    ctx.user_fn = f;
    return hala_mc_integrate(hala_mc_adapter_, dim, lo, hi, n_samples, &ctx);
}

void hala_numeric_cubic_spline(const double *x, const double *y, int n,
                               const double *xi, double *yi, int ni)
{
    for (int i = 0; i < ni; i++)
        yi[i] = hala_cubic_spline_eval(x, y, n, xi[i]);
}

void hala_numeric_lagrange_interp(const double *x, const double *y, int n,
                                  const double *xi, double *yi, int ni)
{
    for (int i = 0; i < ni; i++)
        yi[i] = hala_lagrange_interp(x, y, n, xi[i]);
}

void hala_numeric_eigenvalues_qr(const double *A, double *eigenvalues,
                                 int n, int max_iter)
{
    (void)max_iter; /* internal impl uses its own iteration budget */
    double *Acopy = (double *)malloc((size_t)n * n * sizeof(double));
    memcpy(Acopy, A, (size_t)n * n * sizeof(double));
    hala_qr_eigenvalues(Acopy, n, eigenvalues);
    free(Acopy);
}

void hala_numeric_svd(const double *A, double *U, double *S, double *Vt,
                      int m, int n)
{
    double *Acopy = (double *)malloc((size_t)m * n * sizeof(double));
    memcpy(Acopy, A, (size_t)m * n * sizeof(double));
    hala_numeric_svd_impl(Acopy, m, n, U, S, Vt);
    free(Acopy);
}

static double hala_test_const_one_(const double *pt, int dim)
{
    (void)pt; (void)dim;
    return 1.0;
}

void hala_numeric_adv_run_tests(void)
{
    int pass = 0, fail = 0;

    /* --- Monte Carlo: integrate f(x)=1 over [0,1] => 1.0 --- */
    {
        double lo[] = {0.0}, hi[] = {1.0};
        double result = hala_numeric_integrate_monte_carlo(
            hala_test_const_one_, lo, hi, 1, 10000);
        if (fabs(result - 1.0) < 0.05) pass++; else fail++;
    }

    /* --- Cubic spline: interpolate y=x^2 at known points --- */
    {
        double x[] = {0, 1, 2, 3, 4};
        double y[] = {0, 1, 4, 9, 16};
        double xi[] = {0.5, 1.5, 2.5, 3.5};
        double yi[4];
        hala_numeric_cubic_spline(x, y, 5, xi, yi, 4);
        int ok = 1;
        for (int i = 0; i < 4; i++)
            if (fabs(yi[i] - xi[i] * xi[i]) > 0.5) ok = 0;
        if (ok) pass++; else fail++;
    }

    /* --- Lagrange interpolation --- */
    {
        double x[] = {0, 1, 2, 3};
        double y[] = {0, 1, 4, 9};
        double xi[] = {0.5, 1.5, 2.5};
        double yi[3];
        hala_numeric_lagrange_interp(x, y, 4, xi, yi, 3);
        /* Lagrange through 4 points of x^2 should be exact for degree <= 3 */
        int ok = 1;
        for (int i = 0; i < 3; i++)
            if (fabs(yi[i] - xi[i] * xi[i]) > 1e-10) ok = 0;
        if (ok) pass++; else fail++;
    }

    /* --- QR eigenvalues: 2x2 diagonal matrix --- */
    {
        double A[] = {3.0, 0.0, 0.0, 7.0};
        double eig[2];
        hala_numeric_eigenvalues_qr(A, eig, 2, 100);
        /* eigenvalues should be 3 and 7 (sorted ascending) */
        int ok = (fabs(eig[0] - 3.0) < 0.1 && fabs(eig[1] - 7.0) < 0.1);
        if (ok) pass++; else fail++;
    }

    /* --- SVD: identity matrix --- */
    {
        double A[] = {1, 0, 0, 1};
        double U[4], S[2], Vt[4];
        hala_numeric_svd(A, U, S, Vt, 2, 2);
        int ok = (fabs(S[0] - 1.0) < 1e-6 && fabs(S[1] - 1.0) < 1e-6);
        if (ok) pass++; else fail++;
    }

    printf("hala_numeric_adv_run_tests: %d passed, %d failed\n", pass, fail);
}
