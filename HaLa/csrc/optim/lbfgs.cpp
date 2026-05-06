/**
 * lbfgs.cpp - L-BFGS quasi-Newton optimizer
 */
#define HALA_BUILDING
#include "hala_optim.h"
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>

extern "C" {

void hala_optim_result_free(hala_optim_result_t* r) {
    if (!r) return;
    if (r->x) { hala_array_decref(r->x); r->x = NULL; }
}

/* Backtracking line search (Armijo condition) */
static double line_search(
    hala_optim_func_t f, const double* x, const double* dir,
    double fx, const double* grad, int64_t n, void* ctx,
    int32_t* n_feval)
{
    double alpha = 1.0;
    double c1 = 1e-4;
    double rho = 0.5;

    /* Directional derivative */
    double dg = 0.0;
    for (int64_t i = 0; i < n; i++) dg += grad[i] * dir[i];

    std::vector<double> xt(n);
    for (int32_t k = 0; k < 40; k++) {
        for (int64_t i = 0; i < n; i++) xt[i] = x[i] + alpha * dir[i];
        double fxt = f(xt.data(), n, ctx); (*n_feval)++;
        if (fxt <= fx + c1 * alpha * dg) return alpha;
        alpha *= rho;
    }
    return alpha;
}

hala_optim_result_t hala_lbfgs(
    hala_optim_func_t f, hala_optim_grad_t g,
    const double* x0, int64_t n, int32_t m,
    double tol, int32_t maxiter, void* ctx)
{
    hala_optim_result_t res = {};
    if (!f || !g || !x0 || n <= 0) { res.status = -1; res.message = "invalid args"; return res; }

    if (m <= 0) m = 10;
    if (tol <= 0) tol = 1e-8;
    if (maxiter <= 0) maxiter = 1000;

    std::vector<double> x(x0, x0 + n);
    std::vector<double> grad_vec(n), grad_old(n), dir(n), q(n), r(n);

    /* L-BFGS history */
    std::vector<std::vector<double>> s_hist(m, std::vector<double>(n));
    std::vector<std::vector<double>> y_hist(m, std::vector<double>(n));
    std::vector<double> rho_hist(m);
    std::vector<double> alpha_hist(m);

    res.n_feval = 0;
    res.n_iter = 0;

    double fx = f(x.data(), n, ctx); res.n_feval++;
    g(x.data(), grad_vec.data(), n, ctx); res.n_feval++;

    int32_t hist_count = 0;

    for (int32_t iter = 0; iter < maxiter; iter++) {
        res.n_iter = iter + 1;

        /* Check convergence */
        double gnorm = 0.0;
        for (int64_t i = 0; i < n; i++) gnorm += grad_vec[i] * grad_vec[i];
        gnorm = std::sqrt(gnorm);
        if (gnorm < tol) {
            res.status = 0;
            res.message = "converged";
            break;
        }

        /* L-BFGS two-loop recursion */
        std::memcpy(q.data(), grad_vec.data(), n * sizeof(double));

        int32_t bound = std::min(hist_count, m);

        /* First loop (backward) */
        for (int32_t i = bound - 1; i >= 0; i--) {
            int32_t idx = (hist_count - 1 - (bound - 1 - i)) % m;
            double dot = 0.0;
            for (int64_t j = 0; j < n; j++) dot += s_hist[idx][j] * q[j];
            alpha_hist[i] = rho_hist[idx] * dot;
            for (int64_t j = 0; j < n; j++) q[j] -= alpha_hist[i] * y_hist[idx][j];
        }

        /* Initial Hessian approximation: H0 = gamma * I */
        double gamma = 1.0;
        if (hist_count > 0) {
            int32_t last = (hist_count - 1) % m;
            double sy = 0.0, yy = 0.0;
            for (int64_t j = 0; j < n; j++) {
                sy += s_hist[last][j] * y_hist[last][j];
                yy += y_hist[last][j] * y_hist[last][j];
            }
            if (yy > 0) gamma = sy / yy;
        }
        for (int64_t j = 0; j < n; j++) r[j] = gamma * q[j];

        /* Second loop (forward) */
        for (int32_t i = 0; i < bound; i++) {
            int32_t idx = (hist_count - bound + i) % m;
            double dot = 0.0;
            for (int64_t j = 0; j < n; j++) dot += y_hist[idx][j] * r[j];
            double beta = rho_hist[idx] * dot;
            for (int64_t j = 0; j < n; j++) r[j] += s_hist[idx][j] * (alpha_hist[i] - beta);
        }

        /* Search direction: d = -H * g */
        for (int64_t j = 0; j < n; j++) dir[j] = -r[j];

        /* Line search */
        int32_t ls_evals = 0;
        double alpha = line_search(f, x.data(), dir.data(), fx, grad_vec.data(), n, ctx, &ls_evals);
        res.n_feval += ls_evals;

        /* Update x and gradient */
        std::memcpy(grad_old.data(), grad_vec.data(), n * sizeof(double));
        int32_t hidx = hist_count % m;
        for (int64_t j = 0; j < n; j++) {
            s_hist[hidx][j] = alpha * dir[j];
            x[j] += s_hist[hidx][j];
        }

        fx = f(x.data(), n, ctx); res.n_feval++;
        g(x.data(), grad_vec.data(), n, ctx); res.n_feval++;

        /* Update y = grad_new - grad_old */
        double sy = 0.0;
        for (int64_t j = 0; j < n; j++) {
            y_hist[hidx][j] = grad_vec[j] - grad_old[j];
            sy += s_hist[hidx][j] * y_hist[hidx][j];
        }

        if (sy > 1e-15) {
            rho_hist[hidx] = 1.0 / sy;
            hist_count++;
        }
    }

    /* Pack result */
    int64_t shape[] = { n };
    res.x = hala_array_from_data(x.data(), 1, shape, HALA_F64);
    res.fun = fx;
    if (res.status != 0) { res.status = 1; res.message = "max iterations reached"; }
    return res;
}

} /* extern "C" */
