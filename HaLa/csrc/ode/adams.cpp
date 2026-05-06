/**
 * adams.cpp - Adams-Bashforth-Moulton predictor-corrector ODE solver
 */
#define HALA_BUILDING
#include "hala_ode.h"
#include "hala_cpp_allocator.h"
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>

extern "C" {

using hala_double_vector = std::vector<double, hala_cpp_allocator<double>>;

void hala_ode_result_free(hala_ode_result_t* r) {
    if (!r) return;
    if (r->t) { hala_array_decref(r->t); r->t = NULL; }
    if (r->y) { hala_array_decref(r->y); r->y = NULL; }
}

/*
 * Adams-Bashforth-Moulton 4th order predictor-corrector.
 * Uses RK4 for the first 3 steps to bootstrap.
 *
 * Predictor (AB4): y*_{n+1} = y_n + h/24*(55*f_n - 59*f_{n-1} + 37*f_{n-2} - 9*f_{n-3})
 * Corrector (AM4): y_{n+1} = y_n + h/24*(9*f*_{n+1} + 19*f_n - 5*f_{n-1} + f_{n-2})
 */
hala_ode_result_t hala_ode_adams(
    hala_ode_func_t f, const double* y0, int64_t n,
    double t0, double t1, double rtol, double atol, void* ctx)
{
    hala_ode_result_t res = {};
    if (!f || !y0 || n <= 0 || t1 <= t0) { res.status = -1; return res; }

    if (rtol <= 0) rtol = 1e-8;
    if (atol <= 0) atol = 1e-8;

    /* Estimate step size */
    double h = (t1 - t0) * 0.001;
    h = std::min(h, (t1 - t0) / 100.0);

    int64_t n_steps = (int64_t)std::ceil((t1 - t0) / h) + 1;

    hala_double_vector t_vec((size_t)n_steps);
    hala_double_vector y_vec((size_t)(n_steps * n));

    /* f history: store last 4 evaluations */
    hala_double_vector fhist((size_t)(4 * n), 0.0);
    hala_double_vector ytmp((size_t)n);
    hala_double_vector ftmp((size_t)n);
    hala_double_vector ypred((size_t)n);

    /* Initial conditions */
    t_vec[0] = t0;
    std::memcpy(&y_vec[0], y0, n * sizeof(double));
    f(t0, y0, &fhist[0], n, ctx);
    res.n_eval = 1;

    /* Bootstrap with RK4 for first 3 steps */
    hala_double_vector k1((size_t)n);
    hala_double_vector k2((size_t)n);
    hala_double_vector k3((size_t)n);
    hala_double_vector k4((size_t)n);

    int64_t actual_steps = 1;
    double t = t0;

    for (int64_t step = 0; step < std::min((int64_t)3, n_steps - 1); step++) {
        const double* yc = &y_vec[step * n];
        double* yn = &y_vec[(step + 1) * n];
        double hc = h;
        if (t + hc > t1) hc = t1 - t;

        /* RK4 step */
        f(t, yc, k1.data(), n, ctx); res.n_eval++;
        for (int64_t i = 0; i < n; i++) ytmp[i] = yc[i] + 0.5*hc*k1[i];
        f(t + 0.5*hc, ytmp.data(), k2.data(), n, ctx); res.n_eval++;
        for (int64_t i = 0; i < n; i++) ytmp[i] = yc[i] + 0.5*hc*k2[i];
        f(t + 0.5*hc, ytmp.data(), k3.data(), n, ctx); res.n_eval++;
        for (int64_t i = 0; i < n; i++) ytmp[i] = yc[i] + hc*k3[i];
        f(t + hc, ytmp.data(), k4.data(), n, ctx); res.n_eval++;

        for (int64_t i = 0; i < n; i++)
            yn[i] = yc[i] + (hc/6.0)*(k1[i] + 2*k2[i] + 2*k3[i] + k4[i]);

        t += hc;
        t_vec[step + 1] = t;
        actual_steps++;

        /* Store f evaluation for history */
        f(t, yn, &fhist[((step + 1) % 4) * n], n, ctx); res.n_eval++;
    }

    /* Adams-Bashforth-Moulton steps */
    for (int64_t step = 3; step < n_steps - 1; step++) {
        if (t >= t1 - 1e-15) break;
        double hc = h;
        if (t + hc > t1) hc = t1 - t;

        const double* yc = &y_vec[step * n];
        double* yn = &y_vec[(step + 1) * n];

        /* Get f history indices (circular buffer) */
        const double* fn0 = &fhist[(step % 4) * n];       /* f_n */
        const double* fn1 = &fhist[((step-1) % 4) * n];   /* f_{n-1} */
        const double* fn2 = &fhist[((step-2) % 4) * n];   /* f_{n-2} */
        const double* fn3 = &fhist[((step-3) % 4) * n];   /* f_{n-3} */

        /* Predictor (AB4) */
        for (int64_t i = 0; i < n; i++) {
            ypred[i] = yc[i] + (hc / 24.0) * (
                55.0 * fn0[i] - 59.0 * fn1[i] + 37.0 * fn2[i] - 9.0 * fn3[i]);
        }

        /* Evaluate f at predicted point */
        f(t + hc, ypred.data(), ftmp.data(), n, ctx); res.n_eval++;

        /* Corrector (AM4) */
        for (int64_t i = 0; i < n; i++) {
            yn[i] = yc[i] + (hc / 24.0) * (
                9.0 * ftmp[i] + 19.0 * fn0[i] - 5.0 * fn1[i] + fn2[i]);
        }

        t += hc;
        t_vec[step + 1] = t;
        actual_steps++;

        /* Store f for next step */
        f(t, yn, &fhist[((step + 1) % 4) * n], n, ctx); res.n_eval++;
    }

    /* Pack results (trim to actual steps) */
    int64_t t_shape[] = { actual_steps };
    int64_t y_shape[] = { actual_steps, n };
    res.t = hala_array_from_data(t_vec.data(), 1, t_shape, HALA_F64);
    res.y = hala_array_from_data(y_vec.data(), 2, y_shape, HALA_F64);
    res.status = 0;
    return res;
}

} /* extern "C" */
