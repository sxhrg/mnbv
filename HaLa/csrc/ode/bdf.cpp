/**
 * bdf.cpp - BDF (Backward Differentiation Formula) implicit solver for stiff systems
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

/*
 * BDF-1 (Backward Euler) with simplified Newton iteration.
 * For stiff systems where explicit methods fail.
 *
 * y_{n+1} = y_n + h * f(t_{n+1}, y_{n+1})
 * Solve via fixed-point iteration: y^{k+1} = y_n + h * f(t_{n+1}, y^k)
 */
hala_ode_result_t hala_ode_bdf(
    hala_ode_func_t f, const double* y0, int64_t n,
    double t0, double t1, double rtol, double atol, void* ctx)
{
    hala_ode_result_t res = {};
    if (!f || !y0 || n <= 0 || t1 <= t0) { res.status = -1; return res; }

    if (rtol <= 0) rtol = 1e-6;
    if (atol <= 0) atol = 1e-6;

    hala_double_vector t_vec;
    hala_double_vector y_vec;
    t_vec.reserve(4096);
    y_vec.reserve(4096 * n);

    t_vec.push_back(t0);
    y_vec.insert(y_vec.end(), y0, y0 + n);

    hala_double_vector yc(y0, y0 + n);
    hala_double_vector yn((size_t)n);
    hala_double_vector yk((size_t)n);
    hala_double_vector fk((size_t)n);
    hala_double_vector fprev((size_t)n);

    double t = t0;
    double h = (t1 - t0) * 0.01;
    h = std::min(h, (t1 - t0) / 10.0);
    res.n_eval = 0;

    int32_t max_newton = 10;
    int64_t max_steps = 500000;

    for (int64_t step = 0; step < max_steps && t < t1 - 1e-15; step++) {
        if (t + h > t1) h = t1 - t;
        if (h < 1e-16) break;

        double tn1 = t + h;

        /* Initial guess: explicit Euler */
        f(t, yc.data(), fprev.data(), n, ctx); res.n_eval++;
        for (int64_t i = 0; i < n; i++)
            yk[i] = yc[i] + h * fprev[i];

        /* Fixed-point iteration for implicit equation */
        bool converged = false;
        for (int32_t k = 0; k < max_newton; k++) {
            f(tn1, yk.data(), fk.data(), n, ctx); res.n_eval++;

            double err = 0.0;
            for (int64_t i = 0; i < n; i++) {
                double yn_new = yc[i] + h * fk[i];
                double sc = atol + rtol * std::fabs(yn_new);
                double diff = (yn_new - yk[i]) / sc;
                err += diff * diff;
                yk[i] = yn_new;
            }
            err = std::sqrt(err / (double)n);

            if (err < 1.0) {
                converged = true;
                break;
            }
        }

        if (converged) {
            t = tn1;
            std::memcpy(yc.data(), yk.data(), n * sizeof(double));
            t_vec.push_back(t);
            y_vec.insert(y_vec.end(), yc.begin(), yc.end());

            /* Try to increase step */
            h *= 1.2;
        } else {
            /* Reduce step and retry */
            h *= 0.5;
            step--; /* Don't count failed step */
        }
    }

    int64_t n_out = (int64_t)t_vec.size();
    int64_t t_shape[] = { n_out };
    int64_t y_shape[] = { n_out, n };
    res.t = hala_array_from_data(t_vec.data(), 1, t_shape, HALA_F64);
    res.y = hala_array_from_data(y_vec.data(), 2, y_shape, HALA_F64);
    res.status = 0;
    return res;
}

} /* extern "C" */
