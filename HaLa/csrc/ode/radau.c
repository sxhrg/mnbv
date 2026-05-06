/**
 * radau.c - Radau IIA 5th-order (3-stage) implicit Runge-Kutta solver
 *
 * Professional-grade solver for stiff ODEs and index-1 DAE systems.
 * Implements the Hairer-Wanner transformation to reduce the 3n-dimensional
 * Newton system into block-diagonal form.
 *
 * Reference: Hairer & Wanner, "Solving Ordinary Differential Equations II",
 *            Springer, 2nd edition.
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_ode_system.h"
#include "../include/hala_ode.h"
#include "../include/hala_memory.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

/* ================================================================
 *  Constants
 * ================================================================ */

#define RADAU_ORDER      5
#define RADAU_MAX_NEWTON 7
#define RADAU_MAX_RETRY  10
#define RADAU_FAC        0.9
#define RADAU_FAC_MIN    0.2
#define RADAU_FAC_MAX    8.0
#define RADAU_UROUND     2.2204460492503131e-16
#define RADAU_NEWTON_TOL 0.03

/* sqrt(6) */
#define SQ6 2.44948974278317809819728407470589139196594748328

/* ================================================================
 *  Radau IIA Butcher tableau (3-stage, order 5)
 * ================================================================ */

static const double rc[3] = {
    (4.0 - SQ6) / 10.0,
    (4.0 + SQ6) / 10.0,
    1.0
};

static const double rA[3][3] = {
    { (88.0 - 7.0*SQ6)/360.0,    (296.0 - 169.0*SQ6)/1800.0, (-2.0 + 3.0*SQ6)/225.0 },
    { (296.0 + 169.0*SQ6)/1800.0, (88.0 + 7.0*SQ6)/360.0,    (-2.0 - 3.0*SQ6)/225.0 },
    { (16.0 - SQ6)/36.0,          (16.0 + SQ6)/36.0,           1.0/9.0                }
};

/* Eigenvalues of A^{-1}: gamma (real), alpha +/- i*beta (complex pair)
 * From Hairer's FORTRAN radau5.f implementation. */
static const double MU_REAL  = 3.637834252744495732208418513577775;
static const double MU_ALPHA = 2.681082873627752133895790743211112;
static const double MU_BETA  = 3.050430199247410541498790895246763;

/* T-inverse matrix (Hairer radau5.f, verified numerically) */
static const double TI[3][3] = {
    {  4.325579890063155351e-01,  8.391384205602240085e-01, -4.031839256852620580e-02 },
    { -4.178718591551904727e-01,  3.282013624969709110e-01, -1.388565173081907053e+00 },
    {  2.462390305950616362e-02, -5.765670009979658202e-02,  7.418553657498531256e-01 }
};

/* T matrix */
static const double TT[3][3] = {
    {  1.968154231721887352e+00, -2.568220402987949036e-01,  2.186911693321492701e-01 },
    {  1.351207191959657449e+00,  1.512932740347498696e+00, -2.890420117080692881e-01 },
    { -6.462039535676608252e-01,  7.757939898062791218e-01,  1.000000000000000000e+00 }
};

/* Embedded error estimation weights (3rd order) */
static const double E1 = -10.04880769724280967;
static const double E2 =   1.382142733160748895;
static const double E3 =  -0.3333333333333333333;

/* ================================================================
 *  Dense LU factorization with partial pivoting (real)
 *  Factorizes A = P*L*U in-place. pivot[i] stores the row swap.
 *  Returns 0 on success, -1 if singular.
 * ================================================================ */

static int lu_factor_real(double* A, int64_t n, int64_t* pivot)
{
    for (int64_t k = 0; k < n; k++) {
        double max_val = 0.0;
        int64_t max_row = k;
        for (int64_t i = k; i < n; i++) {
            double v = fabs(A[i * n + k]);
            if (v > max_val) { max_val = v; max_row = i; }
        }
        pivot[k] = max_row;
        if (max_val < 1e-30) return -1;

        if (max_row != k) {
            for (int64_t j = 0; j < n; j++) {
                double tmp = A[k * n + j];
                A[k * n + j] = A[max_row * n + j];
                A[max_row * n + j] = tmp;
            }
        }

        double akk_inv = 1.0 / A[k * n + k];
        for (int64_t i = k + 1; i < n; i++) {
            double factor = A[i * n + k] * akk_inv;
            A[i * n + k] = factor;
            for (int64_t j = k + 1; j < n; j++) {
                A[i * n + j] -= factor * A[k * n + j];
            }
        }
    }
    return 0;
}

/* Solve L*U*x = P*b using precomputed LU factorization (real) */
static void lu_solve_real(const double* LU, int64_t n,
                          const int64_t* pivot, double* b)
{
    /* Apply permutation */
    for (int64_t i = 0; i < n; i++) {
        if (pivot[i] != i) {
            double tmp = b[i];
            b[i] = b[pivot[i]];
            b[pivot[i]] = tmp;
        }
    }
    /* Forward substitution (L * y = Pb) */
    for (int64_t i = 1; i < n; i++) {
        double sum = 0.0;
        for (int64_t j = 0; j < i; j++)
            sum += LU[i * n + j] * b[j];
        b[i] -= sum;
    }
    /* Back substitution (U * x = y) */
    for (int64_t i = n - 1; i >= 0; i--) {
        double sum = 0.0;
        for (int64_t j = i + 1; j < n; j++)
            sum += LU[i * n + j] * b[j];
        b[i] = (b[i] - sum) / LU[i * n + i];
    }
}

/* ================================================================
 *  Dense LU factorization with partial pivoting (complex)
 *  Complex stored as pairs: A[2*(i*n+j)] = real, A[2*(i*n+j)+1] = imag
 * ================================================================ */

static int lu_factor_complex(double* A, int64_t n, int64_t* pivot)
{
    for (int64_t k = 0; k < n; k++) {
        double max_val = 0.0;
        int64_t max_row = k;
        for (int64_t i = k; i < n; i++) {
            double re = A[2 * (i * n + k)];
            double im = A[2 * (i * n + k) + 1];
            double v = re * re + im * im;
            if (v > max_val) { max_val = v; max_row = i; }
        }
        pivot[k] = max_row;
        if (max_val < 1e-60) return -1;

        if (max_row != k) {
            for (int64_t j = 0; j < n; j++) {
                double tr = A[2 * (k * n + j)];
                double ti = A[2 * (k * n + j) + 1];
                A[2 * (k * n + j)]     = A[2 * (max_row * n + j)];
                A[2 * (k * n + j) + 1] = A[2 * (max_row * n + j) + 1];
                A[2 * (max_row * n + j)]     = tr;
                A[2 * (max_row * n + j) + 1] = ti;
            }
        }

        double akk_r = A[2 * (k * n + k)];
        double akk_i = A[2 * (k * n + k) + 1];
        double denom = akk_r * akk_r + akk_i * akk_i;
        double inv_r =  akk_r / denom;
        double inv_i = -akk_i / denom;

        for (int64_t i = k + 1; i < n; i++) {
            double aik_r = A[2 * (i * n + k)];
            double aik_i = A[2 * (i * n + k) + 1];
            double fr = aik_r * inv_r - aik_i * inv_i;
            double fi = aik_r * inv_i + aik_i * inv_r;
            A[2 * (i * n + k)]     = fr;
            A[2 * (i * n + k) + 1] = fi;

            for (int64_t j = k + 1; j < n; j++) {
                double akj_r = A[2 * (k * n + j)];
                double akj_i = A[2 * (k * n + j) + 1];
                A[2 * (i * n + j)]     -= fr * akj_r - fi * akj_i;
                A[2 * (i * n + j) + 1] -= fr * akj_i + fi * akj_r;
            }
        }
    }
    return 0;
}

/* Solve complex LU system */
static void lu_solve_complex(const double* LU, int64_t n,
                             const int64_t* pivot, double* b)
{
    /* Apply permutation */
    for (int64_t i = 0; i < n; i++) {
        if (pivot[i] != i) {
            double tr = b[2 * i];
            double ti = b[2 * i + 1];
            b[2 * i]     = b[2 * pivot[i]];
            b[2 * i + 1] = b[2 * pivot[i] + 1];
            b[2 * pivot[i]]     = tr;
            b[2 * pivot[i] + 1] = ti;
        }
    }
    /* Forward substitution */
    for (int64_t i = 1; i < n; i++) {
        double sr = 0.0, si = 0.0;
        for (int64_t j = 0; j < i; j++) {
            double lr = LU[2 * (i * n + j)];
            double li = LU[2 * (i * n + j) + 1];
            sr += lr * b[2 * j] - li * b[2 * j + 1];
            si += lr * b[2 * j + 1] + li * b[2 * j];
        }
        b[2 * i]     -= sr;
        b[2 * i + 1] -= si;
    }
    /* Back substitution */
    for (int64_t i = n - 1; i >= 0; i--) {
        double sr = 0.0, si = 0.0;
        for (int64_t j = i + 1; j < n; j++) {
            double ur = LU[2 * (i * n + j)];
            double ui = LU[2 * (i * n + j) + 1];
            sr += ur * b[2 * j] - ui * b[2 * j + 1];
            si += ur * b[2 * j + 1] + ui * b[2 * j];
        }
        double dr = b[2 * i] - sr;
        double di = b[2 * i + 1] - si;
        double ur = LU[2 * (i * n + i)];
        double ui = LU[2 * (i * n + i) + 1];
        double dd = ur * ur + ui * ui;
        b[2 * i]     = (dr * ur + di * ui) / dd;
        b[2 * i + 1] = (di * ur - dr * ui) / dd;
    }
}

/* ================================================================
 *  Finite-difference Jacobian approximation
 *  J[i][j] = (f(y + eps*e_j) - f(y)) / eps
 * ================================================================ */

static void fd_jacobian(hala_ode_func_t rhs, double t,
                        const double* y, double* jac,
                        int64_t n, void* ctx,
                        double* f0, double* ftmp, double* ytmp)
{
    double sq_uround = sqrt(RADAU_UROUND);
    for (int64_t j = 0; j < n; j++) {
        memcpy(ytmp, y, (size_t)n * sizeof(double));
        double yj_abs = fabs(y[j]);
        double eps = sq_uround * (yj_abs > 1.0 ? yj_abs : 1.0);
        ytmp[j] += eps;
        rhs(t, ytmp, ftmp, n, ctx);
        double inv_eps = 1.0 / eps;
        for (int64_t i = 0; i < n; i++) {
            jac[i * n + j] = (ftmp[i] - f0[i]) * inv_eps;
        }
    }
}

/* ================================================================
 *  Build and factorize the two Newton iteration matrices:
 *    Real:    M_real = gamma/h * I - J
 *    Complex: M_cmpl = (alpha + i*beta)/h * I - J
 * ================================================================ */

static int build_and_factor_matrices(
    const double* jac, int64_t n, double h,
    double* M_real, int64_t* piv_real,
    double* M_cmpl, int64_t* piv_cmpl)
{
    double h_inv = 1.0 / h;
    double gamma_h = MU_REAL * h_inv;
    double alpha_h = MU_ALPHA * h_inv;
    double beta_h  = MU_BETA  * h_inv;

    /* Build real matrix: M_real = gamma/h * I - J */
    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            M_real[i * n + j] = -jac[i * n + j];
        }
        M_real[i * n + i] += gamma_h;
    }

    /* Build complex matrix: M_cmpl = (alpha/h + i*beta/h) * I - J */
    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            M_cmpl[2 * (i * n + j)]     = -jac[i * n + j];
            M_cmpl[2 * (i * n + j) + 1] = 0.0;
        }
        M_cmpl[2 * (i * n + i)]     += alpha_h;
        M_cmpl[2 * (i * n + i) + 1] += beta_h;
    }

    if (lu_factor_real(M_real, n, piv_real) != 0) return -1;
    if (lu_factor_complex(M_cmpl, n, piv_cmpl) != 0) return -1;
    return 0;
}

/* ================================================================
 *  Weighted RMS error norm
 * ================================================================ */

static double error_norm(const double* v, const double* y,
                         int64_t n, double atol, double rtol)
{
    double sum = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double sc = atol + rtol * fabs(y[i]);
        double e = v[i] / sc;
        sum += e * e;
    }
    return sqrt(sum / (double)n);
}

/* ================================================================
 *  Main Radau IIA solver
 * ================================================================ */

HALA_EXPORT hala_ode_result_t hala_ode_radau(
    hala_ode_func_t rhs, const double* y0, int64_t n,
    double t0, double t1, double rtol, double atol,
    hala_ode_jac_fn_t jac, void* ctx)
{
    hala_ode_result_t result;
    memset(&result, 0, sizeof(result));

    /* Input validation */
    if (!rhs || !y0 || n <= 0 || t1 <= t0) {
        result.status = -1;
        return result;
    }
    if (rtol <= 0.0) rtol = 1e-6;
    if (atol <= 0.0) atol = 1e-6;

    int64_t max_steps = 100000;
    size_t sn  = (size_t)n;
    size_t snn = sn * sn;

    /* Allocate all workspace */
    double* y      = (double*)hala_alloc(sn * sizeof(double));
    double* Z1     = (double*)hala_alloc(sn * sizeof(double));
    double* Z2     = (double*)hala_alloc(sn * sizeof(double));
    double* Z3     = (double*)hala_alloc(sn * sizeof(double));
    double* F1     = (double*)hala_alloc(sn * sizeof(double));
    double* F2     = (double*)hala_alloc(sn * sizeof(double));
    double* F3     = (double*)hala_alloc(sn * sizeof(double));
    double* W1     = (double*)hala_alloc(sn * sizeof(double));
    double* W2     = (double*)hala_alloc(sn * sizeof(double));
    double* W3     = (double*)hala_alloc(sn * sizeof(double));
    double* rhs_r  = (double*)hala_alloc(sn * sizeof(double));
    double* rhs_c  = (double*)hala_alloc(2 * sn * sizeof(double));
    double* J      = (double*)hala_alloc(snn * sizeof(double));
    double* M_real = (double*)hala_alloc(snn * sizeof(double));
    double* M_cmpl = (double*)hala_alloc(2 * snn * sizeof(double));
    int64_t* piv_r = (int64_t*)hala_alloc(sn * sizeof(int64_t));
    int64_t* piv_c = (int64_t*)hala_alloc(sn * sizeof(int64_t));
    double* f0     = (double*)hala_alloc(sn * sizeof(double));
    double* ftmp   = (double*)hala_alloc(sn * sizeof(double));
    double* ytmp   = (double*)hala_alloc(sn * sizeof(double));
    double* err_v  = (double*)hala_alloc(sn * sizeof(double));

    /* Output storage (dynamic) */
    int64_t out_cap = 4096;
    int64_t out_len = 0;
    double* t_out = (double*)hala_alloc((size_t)out_cap * sizeof(double));
    double* y_out = (double*)hala_alloc((size_t)out_cap * sn * sizeof(double));

    if (!y || !Z1 || !Z2 || !Z3 || !F1 || !F2 || !F3 ||
        !W1 || !W2 || !W3 || !rhs_r || !rhs_c ||
        !J || !M_real || !M_cmpl || !piv_r || !piv_c ||
        !f0 || !ftmp || !ytmp || !err_v || !t_out || !y_out)
    {
        result.status = -1;
        goto cleanup;
    }

    /* Initialize */
    memcpy(y, y0, sn * sizeof(double));
    t_out[0] = t0;
    memcpy(y_out, y0, sn * sizeof(double));
    out_len = 1;

    int64_t n_rhs_eval = 0;
    int64_t n_jac_eval = 0;
    int64_t n_lu_decomp = 0;
    int64_t n_accepted = 0;
    int64_t n_rejected = 0;
    int64_t n_newton_total = 0;

    /* Initial step size estimate (Hairer-Norsett-Wanner) */
    double h;
    {
        rhs(t0, y, f0, n, ctx); n_rhs_eval++;
        double dnorm = 0.0, fnorm = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double sc = atol + rtol * fabs(y[i]);
            dnorm += (y[i] / sc) * (y[i] / sc);
            fnorm += (f0[i] / sc) * (f0[i] / sc);
        }
        dnorm = sqrt(dnorm / (double)n);
        fnorm = sqrt(fnorm / (double)n);
        if (dnorm < 1e-5 || fnorm < 1e-5)
            h = 1e-6;
        else
            h = 0.01 * dnorm / fnorm;
        double h_max = (t1 - t0) * 0.5;
        if (h > h_max) h = h_max;
        if (h < 1e-14) h = 1e-14;
    }

    double t = t0;
    int need_jac = 1;
    int need_lu  = 1;
    double h_old = h;
    int consec_reject = 0;

    memset(Z1, 0, sn * sizeof(double));
    memset(Z2, 0, sn * sizeof(double));
    memset(Z3, 0, sn * sizeof(double));

    /* ================================================================
     *  Main integration loop
     * ================================================================ */
    for (int64_t step = 0; step < max_steps; step++) {
        if (t >= t1 - 1e-14 * fabs(t1)) break;
        if (t + h > t1) h = t1 - t;
        if (h < 1e-16) break;

        /* Compute Jacobian if needed */
        if (need_jac) {
            rhs(t, y, f0, n, ctx); n_rhs_eval++;
            if (jac) {
                jac(t, y, J, n, ctx);
            } else {
                fd_jacobian(rhs, t, y, J, n, ctx, f0, ftmp, ytmp);
                n_rhs_eval += n;
            }
            n_jac_eval++;
            need_jac = 0;
            need_lu = 1;
        }

        /* Build and factorize Newton matrices if needed */
        if (need_lu || fabs(h - h_old) > 1e-14 * fabs(h)) {
            if (build_and_factor_matrices(J, n, h,
                    M_real, piv_r, M_cmpl, piv_c) != 0) {
                need_jac = 1;
                h *= 0.5;
                n_rejected++;
                consec_reject++;
                if (consec_reject > RADAU_MAX_RETRY) {
                    result.status = -1;
                    goto pack_results;
                }
                continue;
            }
            n_lu_decomp++;
            need_lu = 0;
            h_old = h;
        }

        /* ---- Simplified Newton iteration ------------------------------------------------ */
        int newton_ok = 0;
        double theta = 0.0;
        double newton_err_prev = 1e18;

        for (int iter = 0; iter < RADAU_MAX_NEWTON; iter++) {
            n_newton_total++;

            /* Evaluate RHS at each stage: Y_i = y + Z_i */
            for (int64_t i = 0; i < n; i++) ytmp[i] = y[i] + Z1[i];
            rhs(t + rc[0] * h, ytmp, F1, n, ctx);

            for (int64_t i = 0; i < n; i++) ytmp[i] = y[i] + Z2[i];
            rhs(t + rc[1] * h, ytmp, F2, n, ctx);

            for (int64_t i = 0; i < n; i++) ytmp[i] = y[i] + Z3[i];
            rhs(t + rc[2] * h, ytmp, F3, n, ctx);
            n_rhs_eval += 3;

            /* Compute residuals and transform to W-space */
            for (int64_t i = 0; i < n; i++) {
                double r1 = Z1[i] - h*(rA[0][0]*F1[i] + rA[0][1]*F2[i] + rA[0][2]*F3[i]);
                double r2 = Z2[i] - h*(rA[1][0]*F1[i] + rA[1][1]*F2[i] + rA[1][2]*F3[i]);
                double r3 = Z3[i] - h*(rA[2][0]*F1[i] + rA[2][1]*F2[i] + rA[2][2]*F3[i]);

                /* dW = T^{-1} * R */
                /* The transformed Newton system is solved for A^{-1} R / h.
                 * Without the 1/h factor, stage corrections collapse to O(h^2)
                 * and the solution barely evolves. */
                rhs_r[i]        = (TI[0][0]*r1 + TI[0][1]*r2 + TI[0][2]*r3) / h;
                rhs_c[2*i]      = (TI[1][0]*r1 + TI[1][1]*r2 + TI[1][2]*r3) / h;
                rhs_c[2*i + 1]  = (TI[2][0]*r1 + TI[2][1]*r2 + TI[2][2]*r3) / h;
            }

            /* Solve the two decoupled linear systems */
            lu_solve_real(M_real, n, piv_r, rhs_r);
            lu_solve_complex(M_cmpl, n, piv_c, rhs_c);

            /* Extract corrections */
            for (int64_t i = 0; i < n; i++) {
                W1[i] = rhs_r[i];
                W2[i] = rhs_c[2*i];
                W3[i] = rhs_c[2*i + 1];
            }

            /* Transform back: dZ = T * dW, update Z -= dZ */
            for (int64_t i = 0; i < n; i++) {
                Z1[i] -= TT[0][0]*W1[i] + TT[0][1]*W2[i] + TT[0][2]*W3[i];
                Z2[i] -= TT[1][0]*W1[i] + TT[1][1]*W2[i] + TT[1][2]*W3[i];
                Z3[i] -= TT[2][0]*W1[i] + TT[2][1]*W2[i] + TT[2][2]*W3[i];
            }

            /* Convergence check */
            double newton_err = error_norm(W1, y, n, atol, rtol);
            {
                double e2 = error_norm(W2, y, n, atol, rtol);
                double e3 = error_norm(W3, y, n, atol, rtol);
                if (e2 > newton_err) newton_err = e2;
                if (e3 > newton_err) newton_err = e3;
            }

            if (iter > 0 && newton_err_prev > 0.0) {
                theta = newton_err / newton_err_prev;
                if (theta >= 1.0) break; /* Diverging */
            }
            newton_err_prev = newton_err;

            double conv_est = newton_err;
            if (iter > 0 && theta < 1.0)
                conv_est = newton_err * theta / (1.0 - theta);

            if (conv_est < RADAU_NEWTON_TOL) {
                newton_ok = 1;
                break;
            }
        }

        /* Handle Newton failure */
        if (!newton_ok) {
            n_rejected++;
            consec_reject++;
            h *= 0.5;
            need_jac = 1;
            need_lu = 1;
            memset(Z1, 0, sn * sizeof(double));
            memset(Z2, 0, sn * sizeof(double));
            memset(Z3, 0, sn * sizeof(double));
            if (h < 1e-15 || consec_reject > RADAU_MAX_RETRY) {
                result.status = -1;
                goto pack_results;
            }
            continue;
        }

        /* ---- Error estimation ---------------------------------------------------------------------- */
        /* Embedded 3rd-order formula for local error estimate.
         * err_vec = h*(E1*F1 + E2*F2 + E3*F3) + (Z3 - Z1)
         * Then solve through the real LU for a better estimate. */
        for (int64_t i = 0; i < n; i++) {
            err_v[i] = h * (E1 * F1[i] + E2 * F2[i] + E3 * F3[i]);
        }

        /* Solve (gamma/h * I - J) * err_hat = err_v for improved estimate */
        {
            double* err_tmp = (double*)hala_alloc(sn * sizeof(double));
            if (err_tmp) {
                memcpy(err_tmp, err_v, sn * sizeof(double));
                lu_solve_real(M_real, n, piv_r, err_tmp);
                memcpy(err_v, err_tmp, sn * sizeof(double));
                hala_free(err_tmp);
            }
        }

        double err = error_norm(err_v, y, n, atol, rtol);

        /* ---- Step size control -------------------------------------------------------------------- */
        double fac = RADAU_FAC * pow(1.0 / (err + 1e-30),
                                     1.0 / ((double)RADAU_ORDER + 1.0));
        if (fac < RADAU_FAC_MIN) fac = RADAU_FAC_MIN;
        if (fac > RADAU_FAC_MAX) fac = RADAU_FAC_MAX;
        double h_new = h * fac;

        if (err <= 1.0) {
            /* ---- Accept step ------------------------------------------------------------------------ */
            n_accepted++;
            consec_reject = 0;
            t += h;

            /* y_new = y + Z3 (c3 = 1, so 3rd stage gives the solution) */
            for (int64_t i = 0; i < n; i++)
                y[i] += Z3[i];

            /* Grow output buffer if needed */
            if (out_len >= out_cap) {
                int64_t new_cap = out_cap * 2;
                double* nt = (double*)hala_realloc(t_out,
                    (size_t)new_cap * sizeof(double));
                double* ny = (double*)hala_realloc(y_out,
                    (size_t)new_cap * sn * sizeof(double));
                if (!nt || !ny) {
                    if (nt) t_out = nt;
                    if (ny) y_out = ny;
                    goto pack_results;
                }
                t_out = nt;
                y_out = ny;
                out_cap = new_cap;
            }
            t_out[out_len] = t;
            memcpy(&y_out[out_len * n], y, sn * sizeof(double));
            out_len++;

            /* Predict initial Z for next step (extrapolation) */
            {
                double ratio = h_new / h;
                double r2 = ratio * ratio;
                double r3 = r2 * ratio;
                for (int64_t i = 0; i < n; i++) {
                    Z1[i] *= ratio;
                    Z2[i] *= r2;
                    Z3[i] *= r3;
                }
            }

            h = h_new;

            /* Recompute Jacobian if step changed drastically */
            if (fac < 0.5 || fac > 2.0) {
                need_jac = 1;
            }
        } else {
            /* ---- Reject step ------------------------------------------------------------------------ */
            n_rejected++;
            consec_reject++;
            h = h_new;
            need_lu = 1;
            memset(Z1, 0, sn * sizeof(double));
            memset(Z2, 0, sn * sizeof(double));
            memset(Z3, 0, sn * sizeof(double));

            if (consec_reject > RADAU_MAX_RETRY) {
                need_jac = 1;
                consec_reject = 0;
            }
        }
    } /* end main loop */

    (void)n_jac_eval;
    (void)n_lu_decomp;
    (void)n_accepted;
    (void)n_rejected;
    (void)n_newton_total;

pack_results:
    /* ---- Pack results into hala_ode_result_t ---------------------------------------- */
    {
        int64_t t_shape[1] = { out_len };
        int64_t y_shape[2] = { out_len, n };
        result.t = hala_array_from_data(t_out, 1, t_shape, HALA_F64);
        result.y = hala_array_from_data(y_out, 2, y_shape, HALA_F64);
        if (result.status == 0) result.status = 0;
        result.n_eval = n_rhs_eval;
    }

cleanup:
    hala_free(y);
    hala_free(Z1);     hala_free(Z2);     hala_free(Z3);
    hala_free(F1);     hala_free(F2);     hala_free(F3);
    hala_free(W1);     hala_free(W2);     hala_free(W3);
    hala_free(rhs_r);  hala_free(rhs_c);
    hala_free(J);      hala_free(M_real); hala_free(M_cmpl);
    hala_free(piv_r);  hala_free(piv_c);
    hala_free(f0);     hala_free(ftmp);   hala_free(ytmp);
    hala_free(err_v);
    hala_free(t_out);  hala_free(y_out);

    return result;
}
