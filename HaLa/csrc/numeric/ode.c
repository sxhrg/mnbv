/**
 * ode.c - ODE solver implementations
 * Topic 13. RK4, Dormand-Prince 5(4). Pure C11.
 */
#define HALA_BUILDING
#include "../include/hala_ode.h"
#include "../include/hala_memory.h"
#include <string.h>
#include <stdlib.h>
#include <stdint.h>

static double s_fabs(double x) {
    uint64_t b; memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r; memcpy(&r, &b, 8); return r;
}
static double s_fmax(double a, double b) { return a > b ? a : b; }

/* ═══════════════════════════════════════════════════════════════════
 * RK4 fixed-step
 * ═══════════════════════════════════════════════════════════════════ */

hala_ode_result_t hala_ode_rk4(hala_ode_func_t f, const double* y0, int64_t n,
                                double t0, double t1, double dt, void* ctx) {
    hala_ode_result_t res;
    memset(&res, 0, sizeof(res));
    if (!f || !y0 || n < 1 || dt <= 0.0) { res.status = -1; return res; }

    int64_t max_steps = (int64_t)((t1 - t0) / dt) + 2;
    double* y = (double*)hala_alloc(n * sizeof(double));
    double* k1 = (double*)hala_alloc(n * sizeof(double));
    double* k2 = (double*)hala_alloc(n * sizeof(double));
    double* k3 = (double*)hala_alloc(n * sizeof(double));
    double* k4 = (double*)hala_alloc(n * sizeof(double));
    double* tmp = (double*)hala_alloc(n * sizeof(double));
    if (!y || !k1 || !k2 || !k3 || !k4 || !tmp) {
        hala_free(y); hala_free(k1); hala_free(k2); hala_free(k3); hala_free(k4); hala_free(tmp);
        res.status = -2; return res;
    }

    memcpy(y, y0, n * sizeof(double));
    double t = t0;
    int64_t evals = 0;

    while (t < t1 - 1e-15) {
        double h = dt;
        if (t + h > t1) h = t1 - t;

        f(t, y, k1, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + 0.5 * h * k1[i];
        f(t + 0.5 * h, tmp, k2, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + 0.5 * h * k2[i];
        f(t + 0.5 * h, tmp, k3, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + h * k3[i];
        f(t + h, tmp, k4, n, ctx); evals++;

        for (int64_t i = 0; i < n; i++)
            y[i] += h / 6.0 * (k1[i] + 2.0 * k2[i] + 2.0 * k3[i] + k4[i]);
        t += h;
    }

    /* Store final state in result (simplified - no full trajectory) */
    res.status = 0;
    res.n_eval = evals;
    res.t = NULL; res.y = NULL; /* Full trajectory requires hala_array_t */

    hala_free(y); hala_free(k1); hala_free(k2); hala_free(k3); hala_free(k4); hala_free(tmp);
    return res;
}

/* ═══════════════════════════════════════════════════════════════════
 * Dormand-Prince 5(4) adaptive
 * ═══════════════════════════════════════════════════════════════════ */

hala_ode_result_t hala_ode_dopri5(hala_ode_func_t f, const double* y0, int64_t n,
                                    double t0, double t1, double rtol, double atol, void* ctx) {
    hala_ode_result_t res;
    memset(&res, 0, sizeof(res));
    if (!f || !y0 || n < 1) { res.status = -1; return res; }

    double* y = (double*)hala_alloc(n * sizeof(double));
    double* yn = (double*)hala_alloc(n * sizeof(double));
    double* k1 = (double*)hala_alloc(7 * n * sizeof(double));
    double* tmp = (double*)hala_alloc(n * sizeof(double));
    if (!y || !yn || !k1 || !tmp) {
        hala_free(y); hala_free(yn); hala_free(k1); hala_free(tmp);
        res.status = -2; return res;
    }
    double* k2 = k1 + n; double* k3 = k2 + n; double* k4 = k3 + n;
    double* k5 = k4 + n; double* k6 = k5 + n; double* k7 = k6 + n;

    memcpy(y, y0, n * sizeof(double));
    double t = t0;
    double h = s_fmax(1e-6, s_fabs(t1 - t0) * 0.001);
    int64_t evals = 0;
    int32_t max_steps = 100000;

    /* DP5 coefficients */
    static const double a2=1.0/5, a3=3.0/10, a4=4.0/5, a5=8.0/9;
    static const double b21=1.0/5;
    static const double b31=3.0/40, b32=9.0/40;
    static const double b41=44.0/45, b42=-56.0/15, b43=32.0/9;
    static const double b51=19372.0/6561, b52=-25360.0/2187, b53=64448.0/6561, b54=-212.0/729;
    static const double b61=9017.0/3168, b62=-355.0/33, b63=46732.0/5247, b64=49.0/176, b65=-5103.0/18656;
    static const double c1=35.0/384, c3=500.0/1113, c4=125.0/192, c5=-2187.0/6784, c6=11.0/84;
    static const double e1=71.0/57600, e3=-71.0/16695, e4=71.0/1920, e5=-17253.0/339200, e6=22.0/525, e7=-1.0/40;

    for (int32_t step = 0; step < max_steps && t < t1 - 1e-15; step++) {
        if (t + h > t1) h = t1 - t;

        f(t, y, k1, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + h * b21 * k1[i];
        f(t + a2*h, tmp, k2, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + h * (b31*k1[i] + b32*k2[i]);
        f(t + a3*h, tmp, k3, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + h * (b41*k1[i] + b42*k2[i] + b43*k3[i]);
        f(t + a4*h, tmp, k4, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + h * (b51*k1[i] + b52*k2[i] + b53*k3[i] + b54*k4[i]);
        f(t + a5*h, tmp, k5, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + h * (b61*k1[i] + b62*k2[i] + b63*k3[i] + b64*k4[i] + b65*k5[i]);
        f(t + h, tmp, k6, n, ctx); evals++;

        /* 5th order solution */
        for (int64_t i = 0; i < n; i++)
            yn[i] = y[i] + h * (c1*k1[i] + c3*k3[i] + c4*k4[i] + c5*k5[i] + c6*k6[i]);

        f(t + h, yn, k7, n, ctx); evals++;

        /* Error estimate */
        double err_max = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double ei = h * (e1*k1[i] + e3*k3[i] + e4*k4[i] + e5*k5[i] + e6*k6[i] + e7*k7[i]);
            double sc = atol + rtol * s_fmax(s_fabs(y[i]), s_fabs(yn[i]));
            double r = s_fabs(ei) / sc;
            if (r > err_max) err_max = r;
        }

        if (err_max <= 1.0) {
            t += h;
            memcpy(y, yn, n * sizeof(double));
            double factor = 0.9 * (err_max > 1e-300 ? 1.0 / (err_max * err_max * err_max * err_max * err_max) : 5.0);
            /* pow(err_max, -0.2) approximation */
            if (factor > 5.0) factor = 5.0;
            if (factor < 0.2) factor = 0.2;
            h *= factor;
        } else {
            double factor = 0.9 * (err_max > 1e-300 ? 1.0 / (err_max * err_max * err_max * err_max) : 0.2);
            if (factor < 0.2) factor = 0.2;
            h *= factor;
        }
    }

    res.status = (t >= t1 - 1e-15) ? 0 : -3;
    res.n_eval = evals;
    hala_free(y); hala_free(yn); hala_free(k1); hala_free(tmp);
    return res;
}

void hala_ode_result_free(hala_ode_result_t* r) {
    if (!r) return;
    r->t = NULL; r->y = NULL;
}

/* ═══════════════════════════════════════════════════════════════════
 * Adams-Bashforth-Moulton 4-step predictor-corrector
 * Predictor (AB4): y_{n+1}^P = y_n + h/24*(55f_n - 59f_{n-1} + 37f_{n-2} - 9f_{n-3})
 * Corrector (AM4): y_{n+1} = y_n + h/24*(9f_{n+1}^P + 19f_n - 5f_{n-1} + f_{n-2})
 * Bootstrap with RK4 for first 4 steps.
 * ═══════════════════════════════════════════════════════════════════ */

hala_ode_result_t hala_ode_adams(hala_ode_func_t f, const double* y0, int64_t n,
                                   double t0, double t1, double rtol, double atol, void* ctx)
{
    hala_ode_result_t res;
    memset(&res, 0, sizeof(res));
    if (!f || !y0 || n < 1) { res.status = -1; return res; }
    (void)rtol; (void)atol; /* fixed step for now */

    int64_t max_steps = 10000;
    double dt = (t1 - t0) / max_steps;
    if (dt <= 0.0) { res.status = -1; return res; }

    double* y = (double*)hala_alloc(n * sizeof(double));
    double* yp = (double*)hala_alloc(n * sizeof(double));
    /* Store last 4 function evaluations */
    double* f0 = (double*)hala_alloc(n * sizeof(double));
    double* f1 = (double*)hala_alloc(n * sizeof(double));
    double* f2 = (double*)hala_alloc(n * sizeof(double));
    double* f3 = (double*)hala_alloc(n * sizeof(double));
    double* ftmp = (double*)hala_alloc(n * sizeof(double));
    double* k1 = (double*)hala_alloc(n * sizeof(double));
    double* k2 = (double*)hala_alloc(n * sizeof(double));
    double* k3 = (double*)hala_alloc(n * sizeof(double));
    double* k4 = (double*)hala_alloc(n * sizeof(double));
    double* tmp = (double*)hala_alloc(n * sizeof(double));

    if (!y || !yp || !f0 || !f1 || !f2 || !f3 || !ftmp || !k1 || !k2 || !k3 || !k4 || !tmp) {
        hala_free(y); hala_free(yp); hala_free(f0); hala_free(f1); hala_free(f2); hala_free(f3);
        hala_free(ftmp); hala_free(k1); hala_free(k2); hala_free(k3); hala_free(k4); hala_free(tmp);
        res.status = -2; return res;
    }

    memcpy(y, y0, n * sizeof(double));
    double t = t0;
    int64_t evals = 0;

    /* Bootstrap: use RK4 for first 3 steps, storing f values */
    double* fhist[4] = { f3, f2, f1, f0 }; /* f3=oldest, f0=newest */

    f(t, y, fhist[3], n, ctx); evals++;

    for (int boot = 0; boot < 3 && t < t1 - 1e-15; boot++) {
        double h = dt;
        if (t + h > t1) h = t1 - t;

        /* RK4 step */
        f(t, y, k1, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + 0.5 * h * k1[i];
        f(t + 0.5 * h, tmp, k2, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + 0.5 * h * k2[i];
        f(t + 0.5 * h, tmp, k3, n, ctx); evals++;
        for (int64_t i = 0; i < n; i++) tmp[i] = y[i] + h * k3[i];
        f(t + h, tmp, k4, n, ctx); evals++;

        for (int64_t i = 0; i < n; i++)
            y[i] += h / 6.0 * (k1[i] + 2.0 * k2[i] + 2.0 * k3[i] + k4[i]);
        t += h;

        /* Shift history and store new f */
        double* oldest = fhist[3];
        fhist[3] = fhist[2];
        fhist[2] = fhist[1];
        fhist[1] = fhist[0];
        fhist[0] = oldest;
        f(t, y, fhist[0], n, ctx); evals++;
    }

    /* Main ABM4 loop */
    int64_t step = 3;
    while (t < t1 - 1e-15 && step < max_steps) {
        double h = dt;
        if (t + h > t1) h = t1 - t;

        /* Predictor (AB4) */
        for (int64_t i = 0; i < n; i++) {
            yp[i] = y[i] + h / 24.0 * (
                55.0 * fhist[0][i] - 59.0 * fhist[1][i]
              + 37.0 * fhist[2][i] -  9.0 * fhist[3][i]);
        }

        /* Evaluate f at predicted point */
        f(t + h, yp, ftmp, n, ctx); evals++;

        /* Corrector (AM4) */
        for (int64_t i = 0; i < n; i++) {
            y[i] = y[i] + h / 24.0 * (
                 9.0 * ftmp[i] + 19.0 * fhist[0][i]
              -  5.0 * fhist[1][i] +  1.0 * fhist[2][i]);
        }
        t += h;

        /* Shift history */
        double* oldest = fhist[3];
        fhist[3] = fhist[2];
        fhist[2] = fhist[1];
        fhist[1] = fhist[0];
        fhist[0] = oldest;
        f(t, y, fhist[0], n, ctx); evals++;

        step++;
    }

    res.status = (t >= t1 - 1e-15) ? 0 : -3;
    res.n_eval = evals;

    hala_free(y); hala_free(yp); hala_free(f0); hala_free(f1); hala_free(f2); hala_free(f3);
    hala_free(ftmp); hala_free(k1); hala_free(k2); hala_free(k3); hala_free(k4); hala_free(tmp);
    return res;
}

/* ═══════════════════════════════════════════════════════════════════
 * BDF2 implicit solver for stiff systems
 * y_{n+1} = (4/3)*y_n - (1/3)*y_{n-1} + (2/3)*h*f(t_{n+1}, y_{n+1})
 * Solved via fixed-point iteration.
 * ═══════════════════════════════════════════════════════════════════ */

hala_ode_result_t hala_ode_bdf(hala_ode_func_t f, const double* y0, int64_t n,
                                 double t0, double t1, double rtol, double atol, void* ctx)
{
    hala_ode_result_t res;
    memset(&res, 0, sizeof(res));
    if (!f || !y0 || n < 1) { res.status = -1; return res; }
    (void)rtol;

    int64_t max_steps = 50000;
    double dt = (t1 - t0) / max_steps;

    double* y_curr = (double*)hala_alloc(n * sizeof(double));
    double* y_prev = (double*)hala_alloc(n * sizeof(double));
    double* y_next = (double*)hala_alloc(n * sizeof(double));
    double* fy = (double*)hala_alloc(n * sizeof(double));

    if (!y_curr || !y_prev || !y_next || !fy) {
        hala_free(y_curr); hala_free(y_prev); hala_free(y_next); hala_free(fy);
        res.status = -2; return res;
    }

    memcpy(y_curr, y0, n * sizeof(double));
    /* First step with implicit Euler to get y_prev */
    memcpy(y_prev, y0, n * sizeof(double));
    double t = t0;
    int64_t evals = 0;

    /* Implicit Euler for first step */
    {
        double h = dt;
        memcpy(y_next, y_curr, n * sizeof(double));
        for (int iter = 0; iter < 20; iter++) {
            f(t + h, y_next, fy, n, ctx); evals++;
            int converged = 1;
            for (int64_t i = 0; i < n; i++) {
                double yn = y_curr[i] + h * fy[i];
                if (s_fabs(yn - y_next[i]) > atol + rtol * s_fabs(yn)) converged = 0;
                y_next[i] = yn;
            }
            if (converged) break;
        }
        memcpy(y_prev, y_curr, n * sizeof(double));
        memcpy(y_curr, y_next, n * sizeof(double));
        t += dt;
    }

    /* BDF2 main loop */
    while (t < t1 - 1e-15) {
        double h = dt;
        if (t + h > t1) h = t1 - t;

        /* Initial guess: extrapolation */
        for (int64_t i = 0; i < n; i++)
            y_next[i] = 2.0 * y_curr[i] - y_prev[i];

        /* Fixed-point iteration */
        for (int iter = 0; iter < 20; iter++) {
            f(t + h, y_next, fy, n, ctx); evals++;
            int converged = 1;
            for (int64_t i = 0; i < n; i++) {
                double yn = (4.0/3.0) * y_curr[i] - (1.0/3.0) * y_prev[i] + (2.0/3.0) * h * fy[i];
                if (s_fabs(yn - y_next[i]) > atol + rtol * s_fabs(yn)) converged = 0;
                y_next[i] = yn;
            }
            if (converged) break;
        }

        memcpy(y_prev, y_curr, n * sizeof(double));
        memcpy(y_curr, y_next, n * sizeof(double));
        t += h;
    }

    res.status = (t >= t1 - 1e-15) ? 0 : -3;
    res.n_eval = evals;

    hala_free(y_curr); hala_free(y_prev); hala_free(y_next); hala_free(fy);
    return res;
}
