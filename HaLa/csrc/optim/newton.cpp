/**
 * newton.cpp - Newton's method optimizer
 */
#define HALA_BUILDING
#include "hala_optim.h"
#include <cstring>
#include <cmath>
#include <vector>

extern "C" {

hala_optim_result_t hala_newton(
    hala_optim_func_t f, hala_optim_grad_t g,
    const double* x0, int64_t n,
    double tol, int32_t maxiter, void* ctx)
{
    hala_optim_result_t res = {};
    if (!f || !g || !x0 || n <= 0) { res.status = -1; return res; }
    if (tol <= 0) tol = 1e-8;
    if (maxiter <= 0) maxiter = 100;

    std::vector<double> x(x0, x0 + n);
    std::vector<double> grad_vec(n), dir(n);
    std::vector<double> grad_eps(n);
    std::vector<double> H(n * n); /* Approximate Hessian via finite differences */

    res.n_feval = 0;
    double fx = f(x.data(), n, ctx); res.n_feval++;

    double eps = 1e-7;

    for (int32_t iter = 0; iter < maxiter; iter++) {
        res.n_iter = iter + 1;
        g(x.data(), grad_vec.data(), n, ctx); res.n_feval++;

        /* Check convergence */
        double gnorm = 0.0;
        for (int64_t i = 0; i < n; i++) gnorm += grad_vec[i] * grad_vec[i];
        gnorm = std::sqrt(gnorm);
        if (gnorm < tol) { res.status = 0; res.message = "converged"; break; }

        /* Approximate Hessian via finite differences of gradient */
        for (int64_t j = 0; j < n; j++) {
            double xj_orig = x[j];
            x[j] += eps;
            g(x.data(), grad_eps.data(), n, ctx); res.n_feval++;
            x[j] = xj_orig;
            for (int64_t i = 0; i < n; i++) {
                H[i * n + j] = (grad_eps[i] - grad_vec[i]) / eps;
            }
        }

        /* Solve H * dir = -grad using simple Gaussian elimination */
        /* Augmented matrix [H | -grad] */
        std::vector<double> aug(n * (n + 1));
        for (int64_t i = 0; i < n; i++) {
            for (int64_t j = 0; j < n; j++) aug[i*(n+1)+j] = H[i*n+j];
            aug[i*(n+1)+n] = -grad_vec[i];
        }

        /* Forward elimination with partial pivoting */
        for (int64_t k = 0; k < n; k++) {
            int64_t max_row = k;
            double max_val = std::fabs(aug[k*(n+1)+k]);
            for (int64_t i = k+1; i < n; i++) {
                if (std::fabs(aug[i*(n+1)+k]) > max_val) {
                    max_val = std::fabs(aug[i*(n+1)+k]);
                    max_row = i;
                }
            }
            if (max_val < 1e-15) {
                /* Singular Hessian, fall back to gradient descent */
                for (int64_t i = 0; i < n; i++) dir[i] = -grad_vec[i];
                goto do_step;
            }
            if (max_row != k) {
                for (int64_t j = k; j <= n; j++)
                    std::swap(aug[k*(n+1)+j], aug[max_row*(n+1)+j]);
            }
            for (int64_t i = k+1; i < n; i++) {
                double factor = aug[i*(n+1)+k] / aug[k*(n+1)+k];
                for (int64_t j = k; j <= n; j++)
                    aug[i*(n+1)+j] -= factor * aug[k*(n+1)+j];
            }
        }

        /* Back substitution */
        for (int64_t i = n-1; i >= 0; i--) {
            dir[i] = aug[i*(n+1)+n];
            for (int64_t j = i+1; j < n; j++)
                dir[i] -= aug[i*(n+1)+j] * dir[j];
            dir[i] /= aug[i*(n+1)+i];
        }

do_step:
        /* Line search (simple backtracking) */
        double alpha = 1.0;
        double dg = 0.0;
        for (int64_t i = 0; i < n; i++) dg += grad_vec[i] * dir[i];

        std::vector<double> xt(n);
        for (int32_t ls = 0; ls < 30; ls++) {
            for (int64_t i = 0; i < n; i++) xt[i] = x[i] + alpha * dir[i];
            double fxt = f(xt.data(), n, ctx); res.n_feval++;
            if (fxt <= fx + 1e-4 * alpha * dg) { fx = fxt; break; }
            alpha *= 0.5;
        }

        for (int64_t i = 0; i < n; i++) x[i] += alpha * dir[i];
        fx = f(x.data(), n, ctx); res.n_feval++;
    }

    int64_t shape[] = { n };
    res.x = hala_array_from_data(x.data(), 1, shape, HALA_F64);
    res.fun = fx;
    if (res.status != 0) { res.status = 1; res.message = "max iterations"; }
    return res;
}

} /* extern "C" */
