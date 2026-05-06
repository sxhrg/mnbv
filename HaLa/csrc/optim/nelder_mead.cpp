/**
 * nelder_mead.cpp - Nelder-Mead simplex optimizer (derivative-free)
 */
#define HALA_BUILDING
#include "hala_optim.h"
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>

extern "C" {

hala_optim_result_t hala_nelder_mead(
    hala_optim_func_t f, const double* x0, int64_t n,
    double tol, int32_t maxiter, void* ctx)
{
    hala_optim_result_t res = {};
    if (!f || !x0 || n <= 0) { res.status = -1; return res; }
    if (tol <= 0) tol = 1e-8;
    if (maxiter <= 0) maxiter = (int32_t)(n * 200);

    int64_t nv = n + 1; /* Number of simplex vertices */
    std::vector<std::vector<double>> simplex(nv, std::vector<double>(n));
    std::vector<double> fvals(nv);

    /* Initialize simplex */
    for (int64_t i = 0; i < n; i++) simplex[0][i] = x0[i];
    fvals[0] = f(x0, n, ctx); res.n_feval = 1;

    for (int64_t i = 1; i < nv; i++) {
        simplex[i] = simplex[0];
        double step = (std::fabs(x0[i-1]) > 1e-10) ? 0.05 * x0[i-1] : 0.00025;
        simplex[i][i-1] += step;
        fvals[i] = f(simplex[i].data(), n, ctx); res.n_feval++;
    }

    /* NM parameters */
    double alpha = 1.0;  /* Reflection */
    double gamma = 2.0;  /* Expansion */
    double rho   = 0.5;  /* Contraction */
    double sigma = 0.5;  /* Shrink */

    std::vector<double> centroid(n), xr(n), xe(n), xc(n);

    for (int32_t iter = 0; iter < maxiter; iter++) {
        res.n_iter = iter + 1;

        /* Sort vertices by function value */
        std::vector<int64_t> idx(nv);
        for (int64_t i = 0; i < nv; i++) idx[i] = i;
        std::sort(idx.begin(), idx.end(), [&](int64_t a, int64_t b) {
            return fvals[a] < fvals[b];
        });

        /* Reorder */
        std::vector<std::vector<double>> sorted_s(nv);
        std::vector<double> sorted_f(nv);
        for (int64_t i = 0; i < nv; i++) {
            sorted_s[i] = simplex[idx[i]];
            sorted_f[i] = fvals[idx[i]];
        }
        simplex = sorted_s;
        fvals = sorted_f;

        /* Check convergence */
        double frange = fvals[nv-1] - fvals[0];
        double xrange = 0.0;
        for (int64_t i = 0; i < n; i++) {
            double d = simplex[nv-1][i] - simplex[0][i];
            xrange += d * d;
        }
        xrange = std::sqrt(xrange);
        if (frange < tol && xrange < tol) {
            res.status = 0; res.message = "converged"; break;
        }

        /* Centroid of all but worst */
        std::fill(centroid.begin(), centroid.end(), 0.0);
        for (int64_t i = 0; i < nv - 1; i++)
            for (int64_t j = 0; j < n; j++)
                centroid[j] += simplex[i][j];
        for (int64_t j = 0; j < n; j++) centroid[j] /= (double)(nv - 1);

        /* Reflection */
        for (int64_t j = 0; j < n; j++)
            xr[j] = centroid[j] + alpha * (centroid[j] - simplex[nv-1][j]);
        double fr = f(xr.data(), n, ctx); res.n_feval++;

        if (fr < fvals[0]) {
            /* Expansion */
            for (int64_t j = 0; j < n; j++)
                xe[j] = centroid[j] + gamma * (xr[j] - centroid[j]);
            double fe = f(xe.data(), n, ctx); res.n_feval++;
            if (fe < fr) {
                simplex[nv-1] = xe; fvals[nv-1] = fe;
            } else {
                simplex[nv-1] = xr; fvals[nv-1] = fr;
            }
        } else if (fr < fvals[nv-2]) {
            simplex[nv-1] = xr; fvals[nv-1] = fr;
        } else {
            /* Contraction */
            if (fr < fvals[nv-1]) {
                /* Outside contraction */
                for (int64_t j = 0; j < n; j++)
                    xc[j] = centroid[j] + rho * (xr[j] - centroid[j]);
            } else {
                /* Inside contraction */
                for (int64_t j = 0; j < n; j++)
                    xc[j] = centroid[j] + rho * (simplex[nv-1][j] - centroid[j]);
            }
            double fc = f(xc.data(), n, ctx); res.n_feval++;
            if (fc < std::min(fr, fvals[nv-1])) {
                simplex[nv-1] = xc; fvals[nv-1] = fc;
            } else {
                /* Shrink */
                for (int64_t i = 1; i < nv; i++) {
                    for (int64_t j = 0; j < n; j++)
                        simplex[i][j] = simplex[0][j] + sigma * (simplex[i][j] - simplex[0][j]);
                    fvals[i] = f(simplex[i].data(), n, ctx); res.n_feval++;
                }
            }
        }
    }

    int64_t shape[] = { n };
    res.x = hala_array_from_data(simplex[0].data(), 1, shape, HALA_F64);
    res.fun = fvals[0];
    if (res.status != 0) { res.status = 1; res.message = "max iterations"; }
    return res;
}

} /* extern "C" */
