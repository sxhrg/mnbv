/**
 * rk4.cpp - Classical 4th-order Runge-Kutta solver
 */
#define HALA_BUILDING
#include "hala_ode.h"
#include "hala_cpp_allocator.h"
#include <cstring>
#include <cmath>
#include <vector>

extern "C" {

using hala_double_vector = std::vector<double, hala_cpp_allocator<double>>;

hala_ode_result_t hala_ode_rk4(
    hala_ode_func_t f, const double* y0, int64_t n,
    double t0, double t1, double dt, void* ctx)
{
    hala_ode_result_t res = {};
    if (!f || !y0 || n <= 0 || dt <= 0.0 || t1 <= t0) {
        res.status = -1;
        return res;
    }

    int64_t n_steps = (int64_t)std::ceil((t1 - t0) / dt) + 1;

    /* Allocate output */
    int64_t t_shape[] = { n_steps };
    int64_t y_shape[] = { n_steps, n };
    res.t = hala_array_empty(1, t_shape, HALA_F64);
    res.y = hala_array_empty(2, y_shape, HALA_F64);
    if (!res.t || !res.y) { res.status = -2; return res; }

    double* t_data = (double*)res.t->data;
    double* y_data = (double*)res.y->data;

    /* Temp arrays */
    hala_double_vector k1((size_t)n);
    hala_double_vector k2((size_t)n);
    hala_double_vector k3((size_t)n);
    hala_double_vector k4((size_t)n);
    hala_double_vector ytmp((size_t)n);

    /* Initial conditions */
    t_data[0] = t0;
    std::memcpy(&y_data[0], y0, n * sizeof(double));

    int64_t step = 0;
    double t = t0;
    res.n_eval = 0;

    for (step = 0; step < n_steps - 1; step++) {
        const double* yc = &y_data[step * n];
        double* yn = &y_data[(step + 1) * n];
        double h = dt;
        if (t + h > t1) h = t1 - t;

        /* k1 = f(t, y) */
        f(t, yc, k1.data(), n, ctx); res.n_eval++;

        /* k2 = f(t + h/2, y + h/2 * k1) */
        for (int64_t i = 0; i < n; i++) ytmp[i] = yc[i] + 0.5 * h * k1[i];
        f(t + 0.5 * h, ytmp.data(), k2.data(), n, ctx); res.n_eval++;

        /* k3 = f(t + h/2, y + h/2 * k2) */
        for (int64_t i = 0; i < n; i++) ytmp[i] = yc[i] + 0.5 * h * k2[i];
        f(t + 0.5 * h, ytmp.data(), k3.data(), n, ctx); res.n_eval++;

        /* k4 = f(t + h, y + h * k3) */
        for (int64_t i = 0; i < n; i++) ytmp[i] = yc[i] + h * k3[i];
        f(t + h, ytmp.data(), k4.data(), n, ctx); res.n_eval++;

        /* y_{n+1} = y_n + h/6 * (k1 + 2*k2 + 2*k3 + k4) */
        for (int64_t i = 0; i < n; i++) {
            yn[i] = yc[i] + (h / 6.0) * (k1[i] + 2.0*k2[i] + 2.0*k3[i] + k4[i]);
        }

        t += h;
        t_data[step + 1] = t;
    }

    res.status = 0;
    return res;
}

} /* extern "C" */
