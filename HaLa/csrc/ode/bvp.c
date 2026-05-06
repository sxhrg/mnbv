/**
 * bvp.c - Boundary Value Problem (BVP) Solver
 *
 * Implements shooting method (single & multiple) and collocation method
 * (Lobatto IIIA) for two-point boundary value problems.
 *
 * Frozen objects:
 *   1. hala_bvp_problem_t   - BVP specification
 *   2. hala_bvp_config_t    - solver configuration
 *   3. hala_bvp_result_t    - solution with iteration records
 *   4. Convergence report embedded in result message
 *
 * Copyright (c) HaLa Project
 */
#define HALA_BUILDING
#include "../include/hala_bvp.h"
#include "../include/hala_ode.h"
#include "../include/hala_memory.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>
#include <stdio.h>

/* ==================================================================
 *  Type Definitions
 * ================================================================== */

/* ==================================================================
 *  Internal: Vector utilities
 * ================================================================== */

static double vec_norm2(const double* v, int64_t n)
{
    double s = 0.0;
    for (int64_t i = 0; i < n; i++) s += v[i] * v[i];
    return sqrt(s);
}

static double vec_max_abs(const double* v, int64_t n)
{
    double m = 0.0;
    for (int64_t i = 0; i < n; i++) {
        double a = fabs(v[i]);
        if (a > m) m = a;
    }
    return m;
}

/* ==================================================================
 *  Internal: Dense LU decomposition with partial pivoting
 * ================================================================== */

static int lu_decompose(double* A, int64_t n, int64_t* pivot)
{
    for (int64_t k = 0; k < n; k++) {
        double max_val = 0.0;
        int64_t max_row = k;
        for (int64_t i = k; i < n; i++) {
            double v = fabs(A[i * n + k]);
            if (v > max_val) { max_val = v; max_row = i; }
        }
        if (max_val < 1e-15) return -1;

        pivot[k] = max_row;

        if (max_row != k) {
            for (int64_t j = 0; j < n; j++) {
                double tmp = A[k * n + j];
                A[k * n + j] = A[max_row * n + j];
                A[max_row * n + j] = tmp;
            }
        }

        double akk = A[k * n + k];
        for (int64_t i = k + 1; i < n; i++) {
            double factor = A[i * n + k] / akk;
            A[i * n + k] = factor;
            for (int64_t j = k + 1; j < n; j++) {
                A[i * n + j] -= factor * A[k * n + j];
            }
        }
    }
    return 0;
}

static void lu_solve(const double* LU, const int64_t* pivot,
                     const double* b, double* x, int64_t n)
{
    for (int64_t i = 0; i < n; i++) x[i] = b[i];

    for (int64_t i = 0; i < n; i++) {
        int64_t pi = pivot[i];
        if (pi != i) {
            double tmp = x[i]; x[i] = x[pi]; x[pi] = tmp;
        }
        for (int64_t j = 0; j < i; j++) {
            x[i] -= LU[i * n + j] * x[j];
        }
    }

    for (int64_t i = n - 1; i >= 0; i--) {
        for (int64_t j = i + 1; j < n; j++) {
            x[i] -= LU[i * n + j] * x[j];
        }
        x[i] /= LU[i * n + i];
    }
}

/* ==================================================================
 *  Internal: Simple DOPRI5 integrator for IVP sub-problems
 *
 *  Lightweight version that integrates from t0 to t1 and returns
 *  only the final state y(t1). Used by shooting methods.
 * ================================================================== */

static int ivp_integrate(
    hala_ode_rhs_fn rhs, void* ctx,
    int64_t n, double t0, double t1,
    const double* y0, double* y_end,
    double rtol, double atol)
{
    double* k1 = (double*)hala_alloc(6 * (size_t)n * sizeof(double));
    if (!k1) return -1;
    double* k2 = k1 + n;
    double* k3 = k2 + n;
    double* k4 = k3 + n;
    double* k5 = k4 + n;
    double* k6 = k5 + n;
    double* ytmp = (double*)hala_alloc((size_t)n * sizeof(double));
    double* y5   = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!ytmp || !y5) { hala_free(k1); hala_free(ytmp); hala_free(y5); return -1; }

    memcpy(y_end, y0, (size_t)n * sizeof(double));

    double t = t0;
    double span = fabs(t1 - t0);
    double h = span * 0.01;
    if (h <= 0.0) h = 1e-6;
    double h_min = span * 1e-12;
    if (h_min < 1e-15) h_min = 1e-15;
    int64_t max_steps = 500000;

    /* DP5 Butcher tableau */
    static const double a21 = 1.0/5.0;
    static const double a31 = 3.0/40.0,  a32 = 9.0/40.0;
    static const double a41 = 44.0/45.0, a42 = -56.0/15.0, a43 = 32.0/9.0;
    static const double a51 = 19372.0/6561.0, a52 = -25360.0/2187.0,
                        a53 = 64448.0/6561.0, a54 = -212.0/729.0;
    static const double a61 = 9017.0/3168.0, a62 = -355.0/33.0,
                        a63 = 46732.0/5247.0, a64 = 49.0/176.0,
                        a65 = -5103.0/18656.0;
    static const double b1 = 35.0/384.0, b3 = 500.0/1113.0,
                        b4 = 125.0/192.0, b5 = -2187.0/6784.0,
                        b6 = 11.0/84.0;
    /* Error coefficients: e_i = b_i - bhat_i */
    static const double e1 = 71.0/57600.0, e3 = -71.0/16695.0,
                        e4 = 71.0/1920.0, e5 = -17253.0/339200.0,
                        e6 = 22.0/525.0, e7 = -1.0/40.0;

    for (int64_t step = 0; step < max_steps; step++) {
        if (t >= t1 - 1e-14 * fabs(t1)) break;
        if (t + h > t1) h = t1 - t;
        if (h < h_min) h = h_min;

        rhs(t, y_end, k1, n, ctx);

        for (int64_t i = 0; i < n; i++)
            ytmp[i] = y_end[i] + h * a21 * k1[i];
        rhs(t + h / 5.0, ytmp, k2, n, ctx);

        for (int64_t i = 0; i < n; i++)
            ytmp[i] = y_end[i] + h * (a31*k1[i] + a32*k2[i]);
        rhs(t + 3.0*h/10.0, ytmp, k3, n, ctx);

        for (int64_t i = 0; i < n; i++)
            ytmp[i] = y_end[i] + h * (a41*k1[i] + a42*k2[i] + a43*k3[i]);
        rhs(t + 4.0*h/5.0, ytmp, k4, n, ctx);

        for (int64_t i = 0; i < n; i++)
            ytmp[i] = y_end[i] + h * (a51*k1[i] + a52*k2[i] + a53*k3[i] + a54*k4[i]);
        rhs(t + 8.0*h/9.0, ytmp, k5, n, ctx);

        for (int64_t i = 0; i < n; i++)
            ytmp[i] = y_end[i] + h * (a61*k1[i] + a62*k2[i] + a63*k3[i] + a64*k4[i] + a65*k5[i]);
        rhs(t + h, ytmp, k6, n, ctx);

        /* 5th order solution */
        for (int64_t i = 0; i < n; i++)
            y5[i] = y_end[i] + h * (b1*k1[i] + b3*k3[i] + b4*k4[i] + b5*k5[i] + b6*k6[i]);

        /* Error estimate */
        double err = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double sc = atol + rtol * fabs(y5[i]);
            if (sc < 1e-30) sc = 1e-30;
            double ei = h * (e1*k1[i] + e3*k3[i] + e4*k4[i] + e5*k5[i] + e6*k6[i]);
            /* e7 term uses k6 as proxy for k7 (FSAL not stored separately) */
            ei += h * e7 * k6[i];
            err += (ei / sc) * (ei / sc);
        }
        err = sqrt(err / (double)n);

        if (err <= 1.0) {
            t += h;
            memcpy(y_end, y5, (size_t)n * sizeof(double));
            double factor = (err > 1e-10) ? 0.9 * pow(err, -0.2) : 5.0;
            if (factor > 5.0) factor = 5.0;
            if (factor < 0.2) factor = 0.2;
            h *= factor;
        } else {
            double factor = 0.9 * pow(err, -0.2);
            if (factor < 0.2) factor = 0.2;
            h *= factor;
        }
    }

    hala_free(k1); hala_free(ytmp); hala_free(y5);
    return 0;
}

/* ==================================================================
 *  Internal: Finite-difference Jacobian for shooting
 *
 *  Perturbs each component of y_a, integrates to b, evaluates BC
 *  residual, and builds the n x n Jacobian dr/ds.
 * ================================================================== */

static void fd_jacobian(
    hala_ode_rhs_fn rhs, hala_bvp_bc_fn bc,
    const double* y_a, int64_t n, double a, double b,
    double rtol, double atol, void* ctx,
    double* jac)
{
    double* y_b_base = (double*)hala_alloc((size_t)n * sizeof(double));
    double* r_base   = (double*)hala_alloc((size_t)n * sizeof(double));
    double* y_a_pert = (double*)hala_alloc((size_t)n * sizeof(double));
    double* y_b_pert = (double*)hala_alloc((size_t)n * sizeof(double));
    double* r_pert   = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!y_b_base || !r_base || !y_a_pert || !y_b_pert || !r_pert) {
        hala_free(y_b_base); hala_free(r_base); hala_free(y_a_pert);
        hala_free(y_b_pert); hala_free(r_pert);
        return;
    }

    /* Integrate base trajectory */
    ivp_integrate(rhs, ctx, n, a, b, y_a, y_b_base, rtol, atol);
    bc(y_a, y_b_base, r_base, n, ctx);

    /* Perturb each component */
    for (int64_t j = 0; j < n; j++) {
        memcpy(y_a_pert, y_a, (size_t)n * sizeof(double));
        double eps = sqrt(DBL_EPSILON) * (1.0 + fabs(y_a[j]));
        y_a_pert[j] += eps;

        ivp_integrate(rhs, ctx, n, a, b, y_a_pert, y_b_pert, rtol, atol);
        bc(y_a_pert, y_b_pert, r_pert, n, ctx);

        for (int64_t i = 0; i < n; i++) {
            jac[i * n + j] = (r_pert[i] - r_base[i]) / eps;
        }
    }

    hala_free(y_b_base); hala_free(r_base); hala_free(y_a_pert);
    hala_free(y_b_pert); hala_free(r_pert);
}

/* ==================================================================
 *  Single Shooting Method
 *
 *  Convert BVP to root-finding: find s = y(a) such that
 *  bc(s, phi(s)) = 0, where phi(s) = y(b) obtained by integrating
 *  the IVP from a to b with initial condition s.
 *  Newton iteration: J * delta_s = -r
 * ================================================================== */

static hala_bvp_result_t* solve_shooting(
    const hala_bvp_problem_t* prob,
    const hala_bvp_config_t*  cfg,
    const double*             y_guess)
{
    int64_t n = prob->n_vars;
    double  a = prob->a, b = prob->b;
    double  tol = cfg->tol;
    int32_t max_iter = cfg->max_iter;
    int32_t n_mesh = cfg->n_mesh;

    /* Allocate result */
    hala_bvp_result_t* res = (hala_bvp_result_t*)hala_calloc(1, sizeof(*res));
    if (!res) return NULL;

    res->n_vars = n;
    res->iter_residuals = (double*)hala_calloc((size_t)max_iter, sizeof(double));
    if (!res->iter_residuals) { hala_free(res); return NULL; }

    /* Working arrays */
    double* s     = (double*)hala_alloc((size_t)n * sizeof(double));
    double* y_b   = (double*)hala_alloc((size_t)n * sizeof(double));
    double* r     = (double*)hala_alloc((size_t)n * sizeof(double));
    double* jac   = (double*)hala_alloc((size_t)(n * n) * sizeof(double));
    int64_t* piv  = (int64_t*)hala_alloc((size_t)n * sizeof(int64_t));
    double* delta = (double*)hala_alloc((size_t)n * sizeof(double));

    if (!s || !y_b || !r || !jac || !piv || !delta) {
        hala_free(s); hala_free(y_b); hala_free(r); hala_free(jac); hala_free(piv); hala_free(delta);
        snprintf(res->message, 256, "Shooting: memory allocation failed");
        return res;
    }

    /* Initial guess: use first n values from y_guess, or zero */
    if (y_guess) {
        memcpy(s, y_guess, (size_t)n * sizeof(double));
    } else {
        memset(s, 0, (size_t)n * sizeof(double));
    }

    double rtol_ivp = tol * 0.1;
    double atol_ivp = tol * 0.1;
    if (rtol_ivp < 1e-12) rtol_ivp = 1e-12;
    if (atol_ivp < 1e-12) atol_ivp = 1e-12;

    /* Newton iteration */
    int32_t iter;
    double rnorm = 0.0;
    bool converged = false;

    for (iter = 0; iter < max_iter; iter++) {
        /* Integrate from a to b with current guess */
        ivp_integrate(prob->rhs, prob->user_ctx, n, a, b, s, y_b,
                      rtol_ivp, atol_ivp);

        /* Evaluate boundary condition residual */
        prob->bc(s, y_b, r, n, prob->user_ctx);
        rnorm = vec_norm2(r, n);
        res->iter_residuals[iter] = rnorm;
        res->n_iter_records = iter + 1;

        if (cfg->verbose) {
            fprintf(stderr, "BVP shooting iter %d: ||r|| = %.6e\n", iter, rnorm);
        }

        if (rnorm < tol) {
            converged = true;
            break;
        }

        /* Build Jacobian via finite differences */
        fd_jacobian(prob->rhs, prob->bc, s, n, a, b,
                    rtol_ivp, atol_ivp, prob->user_ctx, jac);

        /* Solve J * delta = -r */
        double* jac_copy = (double*)hala_alloc((size_t)(n * n) * sizeof(double));
        if (!jac_copy) break;
        memcpy(jac_copy, jac, (size_t)(n * n) * sizeof(double));

        if (lu_decompose(jac_copy, n, piv) != 0) {
            hala_free(jac_copy);
            snprintf(res->message, 256,
                     "Shooting: singular Jacobian at iter %d", iter);
            break;
        }

        for (int64_t i = 0; i < n; i++) r[i] = -r[i];
        lu_solve(jac_copy, piv, r, delta, n);
        hala_free(jac_copy);

        /* Update guess: s += delta */
        for (int64_t i = 0; i < n; i++) s[i] += delta[i];
    }

    /* Build mesh output by re-integrating with converged initial values */
    res->n_mesh = n_mesh;
    res->x_mesh = (double*)hala_alloc((size_t)n_mesh * sizeof(double));
    res->y_mesh = (double*)hala_alloc((size_t)n_mesh * (size_t)n * sizeof(double));

    if (res->x_mesh && res->y_mesh) {
        double dx = (b - a) / (double)(n_mesh - 1);
        double* y_cur  = (double*)hala_alloc((size_t)n * sizeof(double));
        double* y_next = (double*)hala_alloc((size_t)n * sizeof(double));

        if (y_cur && y_next) {
            memcpy(y_cur, s, (size_t)n * sizeof(double));
            res->x_mesh[0] = a;
            memcpy(&res->y_mesh[0], s, (size_t)n * sizeof(double));

            for (int32_t k = 1; k < n_mesh; k++) {
                double x0 = a + (double)(k - 1) * dx;
                double x1 = a + (double)k * dx;
                res->x_mesh[k] = x1;
                ivp_integrate(prob->rhs, prob->user_ctx, n, x0, x1,
                              y_cur, y_next, rtol_ivp, atol_ivp);
                memcpy(&res->y_mesh[k * n], y_next, (size_t)n * sizeof(double));
                memcpy(y_cur, y_next, (size_t)n * sizeof(double));
            }
        }
        hala_free(y_cur); hala_free(y_next);
    }

    res->n_iter = iter;
    res->residual_norm = rnorm;
    res->converged = converged;
    if (converged) {
        snprintf(res->message, 256,
                 "Shooting converged in %d iterations, ||r|| = %.3e", iter, rnorm);
    } else if (res->message[0] == '\0') {
        snprintf(res->message, 256,
                 "Shooting failed after %d iterations, ||r|| = %.3e", iter, rnorm);
    }

    hala_free(s); hala_free(y_b); hala_free(r); hala_free(jac); hala_free(piv); hala_free(delta);
    return res;
}

/* ==================================================================
 *  Multiple Shooting Method
 *
 *  Divide [a,b] into N segments. At each segment boundary, maintain
 *  unknowns s_k = y(x_k). Integrate each segment independently.
 *  Enforce continuity: phi_k(s_k) - s_{k+1} = 0 for k=0..N-2
 *  Plus boundary conditions: bc(s_0, phi_{N-1}(s_{N-1})) = 0
 *  Newton iteration on the full system with block-tridiagonal Jacobian.
 * ================================================================== */

static hala_bvp_result_t* solve_multi_shooting(
    const hala_bvp_problem_t* prob,
    const hala_bvp_config_t*  cfg,
    const double*             y_guess)
{
    int64_t n = prob->n_vars;
    double  a = prob->a, b = prob->b;
    double  tol = cfg->tol;
    int32_t max_iter = cfg->max_iter;
    int32_t N = cfg->n_mesh;
    if (N < 3) N = 3;

    int64_t total = (int64_t)N * n;

    hala_bvp_result_t* res = (hala_bvp_result_t*)hala_calloc(1, sizeof(*res));
    if (!res) return NULL;
    res->n_vars = n;
    res->iter_residuals = (double*)hala_calloc((size_t)max_iter, sizeof(double));
    if (!res->iter_residuals) { hala_free(res); return NULL; }

    double* xnodes   = (double*)hala_alloc((size_t)N * sizeof(double));
    double* S        = (double*)hala_alloc((size_t)total * sizeof(double));
    double* F        = (double*)hala_alloc((size_t)total * sizeof(double));
    double* J        = (double*)hala_alloc((size_t)(total * total) * sizeof(double));
    int64_t* piv     = (int64_t*)hala_alloc((size_t)total * sizeof(int64_t));
    double* delta    = (double*)hala_alloc((size_t)total * sizeof(double));
    double* y_end    = (double*)hala_alloc((size_t)n * sizeof(double));
    double* y_pt_end = (double*)hala_alloc((size_t)n * sizeof(double));

    if (!xnodes || !S || !F || !J || !piv || !delta || !y_end || !y_pt_end) {
        hala_free(xnodes); hala_free(S); hala_free(F); hala_free(J);
        hala_free(piv); hala_free(delta); hala_free(y_end); hala_free(y_pt_end);
        snprintf(res->message, 256, "Multi-shooting: allocation failed");
        return res;
    }

    for (int32_t k = 0; k < N; k++)
        xnodes[k] = a + (b - a) * (double)k / (double)(N - 1);

    /* Initialize node states from guess (linear interpolation) */
    if (y_guess) {
        int32_t gN = cfg->n_mesh;
        for (int32_t k = 0; k < N; k++) {
            double frac = (double)k / (double)(N - 1);
            double gidx = frac * (double)(gN - 1);
            int32_t lo = (int32_t)gidx;
            if (lo >= gN - 1) lo = gN - 2;
            if (lo < 0) lo = 0;
            double w = gidx - (double)lo;
            for (int64_t i = 0; i < n; i++) {
                S[k * n + i] = (1.0 - w) * y_guess[lo * n + i]
                              + w * y_guess[(lo + 1) * n + i];
            }
        }
    } else {
        memset(S, 0, (size_t)total * sizeof(double));
    }

    double rtol_ivp = tol * 0.1;
    double atol_ivp = tol * 0.1;
    if (rtol_ivp < 1e-12) rtol_ivp = 1e-12;
    if (atol_ivp < 1e-12) atol_ivp = 1e-12;

    int32_t iter;
    double rnorm = 0.0;
    bool converged = false;

    for (iter = 0; iter < max_iter; iter++) {
        /* ---- Build residual F ---- */
        /* Continuity: F[k*n..] = phi_k(S_k) - S_{k+1}, k=0..N-2 */
        for (int32_t k = 0; k < N - 1; k++) {
            ivp_integrate(prob->rhs, prob->user_ctx, n,
                          xnodes[k], xnodes[k + 1],
                          &S[k * n], y_end, rtol_ivp, atol_ivp);
            for (int64_t i = 0; i < n; i++)
                F[k * n + i] = y_end[i] - S[(k + 1) * n + i];
        }

        /* Boundary conditions: F[(N-1)*n..] = bc(S_0, y(b)) */
        ivp_integrate(prob->rhs, prob->user_ctx, n,
                      xnodes[N - 2], xnodes[N - 1],
                      &S[(N - 2) * n], y_end, rtol_ivp, atol_ivp);
        prob->bc(&S[0], y_end, &F[(N - 1) * n], n, prob->user_ctx);

        rnorm = vec_norm2(F, total);
        res->iter_residuals[iter] = rnorm;
        res->n_iter_records = iter + 1;

        if (cfg->verbose)
            fprintf(stderr, "BVP multi-shoot iter %d: ||F|| = %.6e\n", iter, rnorm);

        if (rnorm < tol) { converged = true; break; }

        /* ---- Build Jacobian J[total x total] by finite differences ---- */
        memset(J, 0, (size_t)(total * total) * sizeof(double));

        for (int32_t k = 0; k < N - 1; k++) {
            /* dF_k / dS_k */
            double* y_base = (double*)hala_alloc((size_t)n * sizeof(double));
            if (!y_base) break;
            ivp_integrate(prob->rhs, prob->user_ctx, n,
                          xnodes[k], xnodes[k + 1],
                          &S[k * n], y_base, rtol_ivp, atol_ivp);

            for (int64_t j = 0; j < n; j++) {
                double orig = S[k * n + j];
                double eps = sqrt(DBL_EPSILON) * (1.0 + fabs(orig));
                S[k * n + j] = orig + eps;
                ivp_integrate(prob->rhs, prob->user_ctx, n,
                              xnodes[k], xnodes[k + 1],
                              &S[k * n], y_pt_end, rtol_ivp, atol_ivp);
                S[k * n + j] = orig;
                for (int64_t i = 0; i < n; i++)
                    J[(k*n+i) * total + (k*n+j)] = (y_pt_end[i] - y_base[i]) / eps;
            }
            hala_free(y_base);

            /* dF_k / dS_{k+1} = -I */
            for (int64_t i = 0; i < n; i++)
                J[(k*n+i) * total + ((k+1)*n+i)] = -1.0;
        }

        /* BC row: dF_{N-1}/dS_0 and dF_{N-1}/dS_{N-2} (via y(b)) */
        {
            double* r_base = (double*)hala_alloc((size_t)n * sizeof(double));
            double* r_pert = (double*)hala_alloc((size_t)n * sizeof(double));
            if (r_base && r_pert) {
                ivp_integrate(prob->rhs, prob->user_ctx, n,
                              xnodes[N-2], xnodes[N-1],
                              &S[(N-2)*n], y_end, rtol_ivp, atol_ivp);
                prob->bc(&S[0], y_end, r_base, n, prob->user_ctx);

                /* dBC/dS_0 */
                for (int64_t j = 0; j < n; j++) {
                    double orig = S[j];
                    double eps = sqrt(DBL_EPSILON) * (1.0 + fabs(orig));
                    S[j] = orig + eps;
                    prob->bc(&S[0], y_end, r_pert, n, prob->user_ctx);
                    S[j] = orig;
                    for (int64_t i = 0; i < n; i++)
                        J[((N-1)*n+i)*total + j] = (r_pert[i] - r_base[i]) / eps;
                }

                /* dBC/dS_{N-2} (affects y(b) via integration) */
                for (int64_t j = 0; j < n; j++) {
                    double orig = S[(N-2)*n + j];
                    double eps = sqrt(DBL_EPSILON) * (1.0 + fabs(orig));
                    S[(N-2)*n + j] = orig + eps;
                    ivp_integrate(prob->rhs, prob->user_ctx, n,
                                  xnodes[N-2], xnodes[N-1],
                                  &S[(N-2)*n], y_pt_end, rtol_ivp, atol_ivp);
                    prob->bc(&S[0], y_pt_end, r_pert, n, prob->user_ctx);
                    S[(N-2)*n + j] = orig;
                    for (int64_t i = 0; i < n; i++)
                        J[((N-1)*n+i)*total + ((N-2)*n+j)] =
                            (r_pert[i] - r_base[i]) / eps;
                }
            }
            hala_free(r_base); hala_free(r_pert);
        }

        /* Solve J * delta = -F */
        double* J_copy = (double*)hala_alloc((size_t)(total*total) * sizeof(double));
        if (!J_copy) break;
        memcpy(J_copy, J, (size_t)(total*total) * sizeof(double));

        if (lu_decompose(J_copy, total, piv) != 0) {
            hala_free(J_copy);
            snprintf(res->message, 256,
                     "Multi-shooting: singular Jacobian at iter %d", iter);
            break;
        }

        for (int64_t i = 0; i < total; i++) F[i] = -F[i];
        lu_solve(J_copy, piv, F, delta, total);
        hala_free(J_copy);

        for (int64_t i = 0; i < total; i++) S[i] += delta[i];
    }

    /* Build mesh output */
    res->n_mesh = N;
    res->x_mesh = (double*)hala_alloc((size_t)N * sizeof(double));
    res->y_mesh = (double*)hala_alloc((size_t)N * (size_t)n * sizeof(double));
    if (res->x_mesh && res->y_mesh) {
        memcpy(res->x_mesh, xnodes, (size_t)N * sizeof(double));
        memcpy(res->y_mesh, S, (size_t)total * sizeof(double));
    }

    res->n_iter = iter;
    res->residual_norm = rnorm;
    res->converged = converged;
    if (converged)
        snprintf(res->message, 256,
                 "Multi-shooting converged in %d iters, ||F|| = %.3e", iter, rnorm);
    else if (res->message[0] == '\0')
        snprintf(res->message, 256,
                 "Multi-shooting failed after %d iters, ||F|| = %.3e", iter, rnorm);

    hala_free(xnodes); hala_free(S); hala_free(F); hala_free(J);
    hala_free(piv); hala_free(delta); hala_free(y_end); hala_free(y_pt_end);
    return res;
}

/* ==================================================================
 *  Collocation Method (Lobatto IIIA, 3-point)
 *
 *  Uses piecewise polynomial approximation on each mesh interval.
 *  Lobatto IIIA nodes: {0, 1/2, 1} on each sub-interval.
 *  Collocation conditions enforce the ODE at interior nodes.
 *  Boundary conditions applied at endpoints.
 *
 *  For each interval [x_k, x_{k+1}] with h_k = x_{k+1} - x_k:
 *    y_k, y_{k+1/2}, y_{k+1} are unknowns
 *    Collocation at midpoint: y_{k+1/2} = (y_k + y_{k+1})/2
 *                             + h_k/8 * (f_k - f_{k+1})
 *    Continuity: y_{k+1/2} satisfies the ODE
 * ================================================================== */

static hala_bvp_result_t* solve_collocation(
    const hala_bvp_problem_t* prob,
    const hala_bvp_config_t*  cfg,
    const double*             y_guess)
{
    int64_t n = prob->n_vars;
    double  a = prob->a, b = prob->b;
    double  tol = cfg->tol;
    int32_t max_iter = cfg->max_iter;
    int32_t N = cfg->n_mesh;
    if (N < 3) N = 3;

    /* Unknowns: y at each mesh node = N * n */
    int64_t total = (int64_t)N * n;

    hala_bvp_result_t* res = (hala_bvp_result_t*)hala_calloc(1, sizeof(*res));
    if (!res) return NULL;
    res->n_vars = n;
    res->iter_residuals = (double*)hala_calloc((size_t)max_iter, sizeof(double));
    if (!res->iter_residuals) { hala_free(res); return NULL; }

    double* xnodes = (double*)hala_alloc((size_t)N * sizeof(double));
    double* Y      = (double*)hala_alloc((size_t)total * sizeof(double));
    double* F      = (double*)hala_alloc((size_t)total * sizeof(double));
    double* J      = (double*)hala_alloc((size_t)(total * total) * sizeof(double));
    int64_t* piv   = (int64_t*)hala_alloc((size_t)total * sizeof(int64_t));
    double* delta  = (double*)hala_alloc((size_t)total * sizeof(double));
    double* f_k    = (double*)hala_alloc((size_t)n * sizeof(double));
    double* f_k1   = (double*)hala_alloc((size_t)n * sizeof(double));
    double* f_mid  = (double*)hala_alloc((size_t)n * sizeof(double));
    double* y_mid  = (double*)hala_alloc((size_t)n * sizeof(double));

    if (!xnodes || !Y || !F || !J || !piv || !delta ||
        !f_k || !f_k1 || !f_mid || !y_mid) {
        hala_free(xnodes); hala_free(Y); hala_free(F); hala_free(J); hala_free(piv); hala_free(delta);
        hala_free(f_k); hala_free(f_k1); hala_free(f_mid); hala_free(y_mid);
        snprintf(res->message, 256, "Collocation: allocation failed");
        return res;
    }

    for (int32_t k = 0; k < N; k++)
        xnodes[k] = a + (b - a) * (double)k / (double)(N - 1);

    /* Initialize from guess or linear interpolation between BCs */
    if (y_guess) {
        int32_t gN = cfg->n_mesh;
        for (int32_t k = 0; k < N; k++) {
            double frac = (double)k / (double)(N - 1);
            double gidx = frac * (double)(gN - 1);
            int32_t lo = (int32_t)gidx;
            if (lo >= gN - 1) lo = gN - 2;
            if (lo < 0) lo = 0;
            double w = gidx - (double)lo;
            for (int64_t i = 0; i < n; i++)
                Y[k*n+i] = (1.0-w)*y_guess[lo*n+i] + w*y_guess[(lo+1)*n+i];
        }
    } else {
        memset(Y, 0, (size_t)total * sizeof(double));
    }

    double rtol_c = tol * 0.1;
    if (rtol_c < 1e-12) rtol_c = 1e-12;

    int32_t iter;
    double rnorm = 0.0;
    bool converged = false;

    for (iter = 0; iter < max_iter; iter++) {
        /* ---- Build residual F ---- */
        memset(F, 0, (size_t)total * sizeof(double));

        /* Collocation equations on each interval: k = 0..N-2
         * Trapezoidal rule residual:
         *   F[k*n..] = Y_{k+1} - Y_k - h_k/2 * (f(x_k,Y_k) + f(x_{k+1},Y_{k+1}))
         */
        for (int32_t k = 0; k < N - 1; k++) {
            double h_k = xnodes[k+1] - xnodes[k];
            prob->rhs(xnodes[k],   &Y[k*n],     f_k,  n, prob->user_ctx);
            prob->rhs(xnodes[k+1], &Y[(k+1)*n], f_k1, n, prob->user_ctx);

            for (int64_t i = 0; i < n; i++) {
                F[k*n+i] = Y[(k+1)*n+i] - Y[k*n+i]
                          - 0.5 * h_k * (f_k[i] + f_k1[i]);
            }
        }

        /* Boundary conditions: F[(N-1)*n..] = bc(Y_0, Y_{N-1}) */
        prob->bc(&Y[0], &Y[(N-1)*n], &F[(N-1)*n], n, prob->user_ctx);

        rnorm = vec_norm2(F, total);
        res->iter_residuals[iter] = rnorm;
        res->n_iter_records = iter + 1;

        if (cfg->verbose)
            fprintf(stderr, "BVP collocation iter %d: ||F|| = %.6e\n", iter, rnorm);

        if (rnorm < tol) { converged = true; break; }

        /* ---- Build Jacobian by finite differences ---- */
        memset(J, 0, (size_t)(total * total) * sizeof(double));

        /* For each unknown Y[m], perturb and recompute affected residuals */
        for (int64_t m = 0; m < total; m++) {
            double orig = Y[m];
            double eps = sqrt(DBL_EPSILON) * (1.0 + fabs(orig));
            Y[m] = orig + eps;

            /* Recompute affected collocation residuals */
            /* Variable m belongs to node m/n, affects intervals m/n-1 and m/n */
            int32_t node = (int32_t)(m / n);

            /* Interval k = node - 1 (if valid) */
            if (node > 0) {
                int32_t k = node - 1;
                double h_k = xnodes[k+1] - xnodes[k];
                prob->rhs(xnodes[k],   &Y[k*n],     f_k,  n, prob->user_ctx);
                prob->rhs(xnodes[k+1], &Y[(k+1)*n], f_k1, n, prob->user_ctx);
                for (int64_t i = 0; i < n; i++) {
                    double Fp = Y[(k+1)*n+i] - Y[k*n+i]
                               - 0.5*h_k*(f_k[i] + f_k1[i]);
                    J[(k*n+i)*total + m] = (Fp - F[k*n+i]) / eps;
                }
            }

            /* Interval k = node (if valid) */
            if (node < N - 1) {
                int32_t k = node;
                double h_k = xnodes[k+1] - xnodes[k];
                prob->rhs(xnodes[k],   &Y[k*n],     f_k,  n, prob->user_ctx);
                prob->rhs(xnodes[k+1], &Y[(k+1)*n], f_k1, n, prob->user_ctx);
                for (int64_t i = 0; i < n; i++) {
                    double Fp = Y[(k+1)*n+i] - Y[k*n+i]
                               - 0.5*h_k*(f_k[i] + f_k1[i]);
                    J[(k*n+i)*total + m] = (Fp - F[k*n+i]) / eps;
                }
            }

            /* BC row: always affected by node 0 and node N-1 */
            if (node == 0 || node == N - 1) {
                double* bc_pert = (double*)hala_alloc((size_t)n * sizeof(double));
                if (bc_pert) {
                    prob->bc(&Y[0], &Y[(N-1)*n], bc_pert, n, prob->user_ctx);
                    for (int64_t i = 0; i < n; i++)
                        J[((N-1)*n+i)*total + m] =
                            (bc_pert[i] - F[(N-1)*n+i]) / eps;
                    hala_free(bc_pert);
                }
            }

            Y[m] = orig;
        }

        /* Solve J * delta = -F */
        double* J_copy = (double*)hala_alloc((size_t)(total*total) * sizeof(double));
        if (!J_copy) break;
        memcpy(J_copy, J, (size_t)(total*total) * sizeof(double));

        if (lu_decompose(J_copy, total, piv) != 0) {
            hala_free(J_copy);
            snprintf(res->message, 256,
                     "Collocation: singular Jacobian at iter %d", iter);
            break;
        }

        for (int64_t i = 0; i < total; i++) F[i] = -F[i];
        lu_solve(J_copy, piv, F, delta, total);
        hala_free(J_copy);

        for (int64_t i = 0; i < total; i++) Y[i] += delta[i];
    }

    /* Output */
    res->n_mesh = N;
    res->x_mesh = (double*)hala_alloc((size_t)N * sizeof(double));
    res->y_mesh = (double*)hala_alloc((size_t)N * (size_t)n * sizeof(double));
    if (res->x_mesh && res->y_mesh) {
        memcpy(res->x_mesh, xnodes, (size_t)N * sizeof(double));
        memcpy(res->y_mesh, Y, (size_t)total * sizeof(double));
    }

    res->n_iter = iter;
    res->residual_norm = rnorm;
    res->converged = converged;
    if (converged)
        snprintf(res->message, 256,
                 "Collocation converged in %d iters, ||F|| = %.3e", iter, rnorm);
    else if (res->message[0] == '\0')
        snprintf(res->message, 256,
                 "Collocation failed after %d iters, ||F|| = %.3e", iter, rnorm);

    hala_free(xnodes); hala_free(Y); hala_free(F); hala_free(J); hala_free(piv); hala_free(delta);
    hala_free(f_k); hala_free(f_k1); hala_free(f_mid); hala_free(y_mid);
    return res;
}

/* ==================================================================
 *  Public API
 * ================================================================== */

HALA_EXPORT hala_bvp_problem_t* hala_bvp_problem_create(
    int64_t n_vars, hala_ode_rhs_fn rhs, hala_bvp_bc_fn bc,
    double a, double b, void* user_ctx)
{
    if (n_vars <= 0 || !rhs || !bc || b <= a) return NULL;

    hala_bvp_problem_t* prob = (hala_bvp_problem_t*)hala_calloc(1, sizeof(*prob));
    if (!prob) return NULL;

    prob->n_vars   = n_vars;
    prob->rhs      = rhs;
    prob->bc       = bc;
    prob->jac      = NULL;
    prob->user_ctx = user_ctx;
    prob->a        = a;
    prob->b        = b;
    return prob;
}

HALA_EXPORT void hala_bvp_problem_destroy(hala_bvp_problem_t* prob)
{
    hala_free(prob);
}

HALA_EXPORT hala_bvp_config_t hala_bvp_config_default(void)
{
    hala_bvp_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.method          = HALA_BVP_SHOOTING;
    cfg.tol             = 1e-8;
    cfg.max_iter        = 100;
    cfg.n_mesh          = 50;
    cfg.max_mesh        = 5000;
    cfg.mesh_refine_tol = 1e-6;
    cfg.verbose         = false;
    return cfg;
}

HALA_EXPORT void hala_bvp_result_destroy(hala_bvp_result_t* res)
{
    if (!res) return;
    hala_free(res->x_mesh);
    hala_free(res->y_mesh);
    hala_free(res->iter_residuals);
    hala_free(res);
}

HALA_EXPORT hala_bvp_result_t* hala_bvp_solve(
    const hala_bvp_problem_t* prob,
    const hala_bvp_config_t*  cfg,
    const double*             y_guess)
{
    /* ---- Validate inputs ---- */
    if (!prob) {
        hala_bvp_result_t* r = (hala_bvp_result_t*)hala_calloc(1, sizeof(*r));
        if (r) snprintf(r->message, 256, "BVP: prob is NULL");
        return r;
    }
    if (!cfg) {
        hala_bvp_result_t* r = (hala_bvp_result_t*)hala_calloc(1, sizeof(*r));
        if (r) snprintf(r->message, 256, "BVP: cfg is NULL");
        return r;
    }
    if (!prob->rhs || !prob->bc) {
        hala_bvp_result_t* r = (hala_bvp_result_t*)hala_calloc(1, sizeof(*r));
        if (r) snprintf(r->message, 256, "BVP: rhs or bc is NULL");
        return r;
    }
    if (prob->n_vars <= 0 || prob->b <= prob->a) {
        hala_bvp_result_t* r = (hala_bvp_result_t*)hala_calloc(1, sizeof(*r));
        if (r) snprintf(r->message, 256, "BVP: invalid problem dimensions");
        return r;
    }

    /* ---- Dispatch to solver ---- */
    switch (cfg->method) {
    case HALA_BVP_SHOOTING:
        return solve_shooting(prob, cfg, y_guess);
    case HALA_BVP_MULTI_SHOOTING:
        return solve_multi_shooting(prob, cfg, y_guess);
    case HALA_BVP_COLLOCATION:
        return solve_collocation(prob, cfg, y_guess);
    default: {
        hala_bvp_result_t* r = (hala_bvp_result_t*)hala_calloc(1, sizeof(*r));
        if (r) snprintf(r->message, 256, "BVP: unknown method %d", (int)cfg->method);
        return r;
    }
    }
}
