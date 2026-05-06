/**
 * dopri5.cpp - Dormand-Prince 5(4) adaptive step-size ODE solver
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

/* Dormand-Prince 5(4) Butcher tableau */
static const double dp_a2 = 1.0/5.0;
static const double dp_a3[] = {3.0/40.0, 9.0/40.0};
static const double dp_a4[] = {44.0/45.0, -56.0/15.0, 32.0/9.0};
static const double dp_a5[] = {19372.0/6561.0, -25360.0/2187.0, 64448.0/6561.0, -212.0/729.0};
static const double dp_a6[] = {9017.0/3168.0, -355.0/33.0, 46732.0/5247.0, 49.0/176.0, -5103.0/18656.0};

/* 5th order weights */
static const double dp_b5[] = {35.0/384.0, 0.0, 500.0/1113.0, 125.0/192.0, -2187.0/6784.0, 11.0/84.0};
/* 4th order weights (for error estimation) */
static const double dp_b4[] = {5179.0/57600.0, 0.0, 7571.0/16695.0, 393.0/640.0, -92097.0/339200.0, 187.0/2100.0, 1.0/40.0};

hala_ode_result_t hala_ode_dopri5(
    hala_ode_func_t f, const double* y0, int64_t n,
    double t0, double t1, double rtol, double atol, void* ctx)
{
    hala_ode_result_t res = {};
    if (!f || !y0 || n <= 0 || t1 <= t0) { res.status = -1; return res; }

    if (rtol <= 0) rtol = 1e-8;
    if (atol <= 0) atol = 1e-8;

    /* Dynamic storage for variable step results */
    hala_double_vector t_vec;
    hala_double_vector y_vec;
    t_vec.reserve(1024);
    y_vec.reserve(1024 * n);

    /* Initial conditions */
    t_vec.push_back(t0);
    y_vec.insert(y_vec.end(), y0, y0 + n);

    hala_double_vector k1((size_t)n);
    hala_double_vector k2((size_t)n);
    hala_double_vector k3((size_t)n);
    hala_double_vector k4((size_t)n);
    hala_double_vector k5((size_t)n);
    hala_double_vector k6((size_t)n);
    hala_double_vector k7((size_t)n);
    hala_double_vector ytmp((size_t)n);
    hala_double_vector y5((size_t)n);
    hala_double_vector y4((size_t)n);

    double t = t0;
    hala_double_vector yc(y0, y0 + n);
    double h = (t1 - t0) * 0.001; /* Initial step guess */
    h = std::min(h, t1 - t0);

    res.n_eval = 0;
    int64_t max_steps = 1000000;

    /* First evaluation */
    f(t, yc.data(), k1.data(), n, ctx); res.n_eval++;

    for (int64_t step = 0; step < max_steps; step++) {
        if (t >= t1 - 1e-15 * std::fabs(t1)) break;
        if (t + h > t1) h = t1 - t;
        if (h < 1e-15) break;

        /* Stage 2 */
        for (int64_t i = 0; i < n; i++)
            ytmp[i] = yc[i] + h * dp_a2 * k1[i];
        f(t + h/5.0, ytmp.data(), k2.data(), n, ctx); res.n_eval++;

        /* Stage 3 */
        for (int64_t i = 0; i < n; i++)
            ytmp[i] = yc[i] + h * (dp_a3[0]*k1[i] + dp_a3[1]*k2[i]);
        f(t + 3.0*h/10.0, ytmp.data(), k3.data(), n, ctx); res.n_eval++;

        /* Stage 4 */
        for (int64_t i = 0; i < n; i++)
            ytmp[i] = yc[i] + h * (dp_a4[0]*k1[i] + dp_a4[1]*k2[i] + dp_a4[2]*k3[i]);
        f(t + 4.0*h/5.0, ytmp.data(), k4.data(), n, ctx); res.n_eval++;

        /* Stage 5 */
        for (int64_t i = 0; i < n; i++)
            ytmp[i] = yc[i] + h * (dp_a5[0]*k1[i] + dp_a5[1]*k2[i] + dp_a5[2]*k3[i] + dp_a5[3]*k4[i]);
        f(t + 8.0*h/9.0, ytmp.data(), k5.data(), n, ctx); res.n_eval++;

        /* Stage 6 */
        for (int64_t i = 0; i < n; i++)
            ytmp[i] = yc[i] + h * (dp_b5[0]*k1[i] + dp_a6[0]*k2[i] + dp_a6[1]*k3[i] +
                                    dp_a6[2]*k4[i] + dp_a6[3]*k5[i]);
        /* Corrected stage 6 */
        for (int64_t i = 0; i < n; i++)
            ytmp[i] = yc[i] + h * (dp_b5[0]*k1[i] + dp_b5[2]*k3[i] + dp_b5[3]*k4[i] +
                                    dp_b5[4]*k5[i]);
        /* Actually compute proper stage 6 for error */
        double c6_a[] = {9017.0/3168.0, -355.0/33.0, 46732.0/5247.0, 49.0/176.0, -5103.0/18656.0};
        for (int64_t i = 0; i < n; i++)
            ytmp[i] = yc[i] + h * (c6_a[0]*k1[i] + c6_a[1]*k2[i] + c6_a[2]*k3[i] +
                                    c6_a[3]*k4[i] + c6_a[4]*k5[i]);
        f(t + h, ytmp.data(), k6.data(), n, ctx); res.n_eval++;

        /* 5th order solution */
        for (int64_t i = 0; i < n; i++)
            y5[i] = yc[i] + h * (dp_b5[0]*k1[i] + dp_b5[2]*k3[i] + dp_b5[3]*k4[i] +
                                  dp_b5[4]*k5[i] + dp_b5[5]*k6[i]);

        /* Stage 7 for error estimate */
        f(t + h, y5.data(), k7.data(), n, ctx); res.n_eval++;

        /* 4th order solution */
        for (int64_t i = 0; i < n; i++)
            y4[i] = yc[i] + h * (dp_b4[0]*k1[i] + dp_b4[2]*k3[i] + dp_b4[3]*k4[i] +
                                  dp_b4[4]*k5[i] + dp_b4[5]*k6[i] + dp_b4[6]*k7[i]);

        /* Error estimate */
        double err = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double sc = atol + rtol * std::max(std::fabs(yc[i]), std::fabs(y5[i]));
            double ei = (y5[i] - y4[i]) / sc;
            err += ei * ei;
        }
        err = std::sqrt(err / (double)n);

        if (err <= 1.0) {
            /* Accept step */
            t += h;
            std::memcpy(yc.data(), y5.data(), n * sizeof(double));
            t_vec.push_back(t);
            y_vec.insert(y_vec.end(), yc.begin(), yc.end());

            /* FSAL: k1 for next step = k7 */
            std::memcpy(k1.data(), k7.data(), n * sizeof(double));
        }

        /* Adjust step size */
        double factor = 0.9 * std::pow(err > 0 ? 1.0/err : 10.0, 0.2);
        factor = std::max(0.2, std::min(factor, 5.0));
        h *= factor;
    }

    /* Pack results */
    int64_t n_out = (int64_t)t_vec.size();
    int64_t t_shape[] = { n_out };
    int64_t y_shape[] = { n_out, n };
    res.t = hala_array_from_data(t_vec.data(), 1, t_shape, HALA_F64);
    res.y = hala_array_from_data(y_vec.data(), 2, y_shape, HALA_F64);
    res.status = 0;
    return res;
}

} /* extern "C" */
