/**
 * constrained.cpp - Conjugate gradient optimizer
 */
#define HALA_BUILDING
#include "hala_optim.h"
#include <cstring>
#include <cmath>
#include <vector>

extern "C" {

hala_optim_result_t hala_cg_optim(
    hala_optim_func_t f, hala_optim_grad_t g,
    const double* x0, int64_t n,
    double tol, int32_t maxiter, void* ctx)
{
    hala_optim_result_t res = {};
    if (!f || !g || !x0 || n <= 0) { res.status = -1; return res; }
    if (tol <= 0) tol = 1e-8;
    if (maxiter <= 0) maxiter = (int32_t)(n * 100);

    std::vector<double> x(x0, x0 + n);
    std::vector<double> grad_vec(n), grad_old(n), dir(n), xt(n);

    double fx = f(x.data(), n, ctx); res.n_feval = 1;
    g(x.data(), grad_vec.data(), n, ctx); res.n_feval++;

    /* Initial direction = -gradient */
    double gnorm2 = 0.0;
    for (int64_t i = 0; i < n; i++) {
        dir[i] = -grad_vec[i];
        gnorm2 += grad_vec[i] * grad_vec[i];
    }

    for (int32_t iter = 0; iter < maxiter; iter++) {
        res.n_iter = iter + 1;

        if (std::sqrt(gnorm2) < tol) {
            res.status = 0; res.message = "converged"; break;
        }

        /* Line search (backtracking) */
        double alpha = 1.0;
        double dg = 0.0;
        for (int64_t i = 0; i < n; i++) dg += grad_vec[i] * dir[i];
        if (dg > 0) {
            /* Reset direction if not descent */
            for (int64_t i = 0; i < n; i++) dir[i] = -grad_vec[i];
            dg = -gnorm2;
        }

        for (int32_t ls = 0; ls < 30; ls++) {
            for (int64_t i = 0; i < n; i++) xt[i] = x[i] + alpha * dir[i];
            double fxt = f(xt.data(), n, ctx); res.n_feval++;
            if (fxt <= fx + 1e-4 * alpha * dg) { fx = fxt; break; }
            alpha *= 0.5;
        }

        for (int64_t i = 0; i < n; i++) x[i] += alpha * dir[i];
        fx = f(x.data(), n, ctx); res.n_feval++;

        /* Update gradient */
        std::memcpy(grad_old.data(), grad_vec.data(), n * sizeof(double));
        g(x.data(), grad_vec.data(), n, ctx); res.n_feval++;

        /* Fletcher-Reeves beta */
        double gnorm2_new = 0.0;
        for (int64_t i = 0; i < n; i++) gnorm2_new += grad_vec[i] * grad_vec[i];
        double beta = gnorm2_new / (gnorm2 + 1e-30);
        gnorm2 = gnorm2_new;

        /* Update direction */
        for (int64_t i = 0; i < n; i++)
            dir[i] = -grad_vec[i] + beta * dir[i];

        /* Restart every n iterations */
        if ((iter + 1) % (int32_t)n == 0) {
            for (int64_t i = 0; i < n; i++) dir[i] = -grad_vec[i];
        }
    }

    int64_t shape[] = { n };
    res.x = hala_array_from_data(x.data(), 1, shape, HALA_F64);
    res.fun = fx;
    if (res.status != 0) { res.status = 1; res.message = "max iterations"; }
    return res;
}

} /* extern "C" */

extern "C" {
#include "lp_model.c"
#include "lp_dual_simplex.c"
#include "lp_freeze_impl.c"
}
