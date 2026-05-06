/*
 * hala_optim_advanced.c
 *
 * Comprehensive optimization library implementing unconstrained, constrained,
 * global, least-squares, and linear programming methods from scratch.
 *
 * No external dependencies beyond math.h, stdlib.h, string.h, stdio.h.
 */

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#define HALA_OPTIM_MAX_DIM 128

/* ========================================================================== */
/*  Type definitions                                                           */
/* ========================================================================== */

typedef double (*hala_optim_obj_fn)(const double *x, int n, void *data);
typedef void (*hala_optim_grad_fn)(const double *x, int n, double *g, void *data);
typedef void (*hala_optim_resid_fn)(const double *x, int n, double *r, int m, void *data);
typedef void (*hala_optim_jac_fn)(const double *x, int n, double *J, int m, void *data);
typedef void (*hala_optim_constr_fn)(const double *x, int n, double *c, int nc, void *data);
typedef void (*hala_optim_constr_jac_fn)(const double *x, int n, double *Jc, int nc, void *data);

typedef struct {
    double *x;
    double fval;
    int iterations;
    int converged;
    int func_evals;
} hala_optim_result_t;

typedef struct {
    int max_iter;
    double tol;
    double step_size;
    int verbose;
    void *user_data;
} hala_optim_config_t;

typedef enum {
    HALA_LINESEARCH_ARMIJO = 0,
    HALA_LINESEARCH_WOLFE  = 1
} hala_optim_linesearch_type_t;

typedef enum {
    HALA_CG_FLETCHER_REEVES = 0,
    HALA_CG_POLAK_RIBIERE   = 1
} hala_optim_cg_variant_t;

typedef struct {
    int max_iter;
    double tol;
    int m;
    int verbose;
    void *user_data;
} hala_optim_lbfgs_config_t;

typedef struct {
    int max_iter;
    double tol;
    double delta0;
    double delta_max;
    int verbose;
    void *user_data;
} hala_optim_tr_config_t;

typedef struct {
    int max_iter;
    int max_inner_iter;
    double tol;
    double penalty_init;
    double penalty_mult;
    int num_eq;
    int num_ineq;
    int verbose;
    void *user_data;
} hala_optim_constr_config_t;

typedef struct {
    int max_iter;
    double temp_init;
    double temp_min;
    double cooling_rate;
    double step_size;
    int verbose;
    void *user_data;
} hala_optim_sa_config_t;

typedef struct {
    int max_iter;
    int pop_size;
    double F;
    double CR;
    double *lower;
    double *upper;
    double tol;
    int verbose;
    void *user_data;
} hala_optim_de_config_t;

typedef struct {
    int max_iter;
    int pop_size;
    double w;
    double c1;
    double c2;
    double *lower;
    double *upper;
    double tol;
    int verbose;
    void *user_data;
} hala_optim_pso_config_t;

typedef struct {
    int max_iter;
    double step_size;
    double temp;
    int verbose;
    void *user_data;
} hala_optim_bh_config_t;

typedef struct {
    int max_iter;
    double tol;
    double lambda_init;
    int verbose;
    void *user_data;
} hala_optim_ls_config_t;

typedef struct {
    int max_iter;
    double tol;
    int verbose;
} hala_optim_lp_config_t;

typedef struct {
    double *x;
    double obj_val;
    int iterations;
    int status; /* 0=optimal, 1=unbounded, 2=infeasible */
} hala_optim_lp_result_t;

/* ========================================================================== */
/*  Internal utilities                                                         */
/* ========================================================================== */

static double hala_optim__dot(const double *a, const double *b, int n) {
    double s = 0.0;
    for (int i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}

static double hala_optim__norm(const double *a, int n) {
    return sqrt(hala_optim__dot(a, a, n));
}

static void hala_optim__copy(double *dst, const double *src, int n) {
    memcpy(dst, src, (size_t)n * sizeof(double));
}

static void hala_optim__scale(double *a, double s, int n) {
    for (int i = 0; i < n; i++) a[i] *= s;
}

static void hala_optim__axpy(double *y, double a, const double *x, int n) {
    for (int i = 0; i < n; i++) y[i] += a * x[i];
}

static void hala_optim__zero(double *a, int n) {
    memset(a, 0, (size_t)n * sizeof(double));
}

static unsigned long long hala_optim__rng_state = 123456789ULL;

static void hala_optim__seed_rng(unsigned long long s) {
    hala_optim__rng_state = s ? s : 1ULL;
}

static double hala_optim__rand01(void) {
    unsigned long long x = hala_optim__rng_state;
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    hala_optim__rng_state = x;
    return (double)(x & 0x7FFFFFFFFFFFFFFFULL) / (double)0x7FFFFFFFFFFFFFFFULL;
}

static double hala_optim__rand_range(double lo, double hi) {
    return lo + (hi - lo) * hala_optim__rand01();
}

/* Numerical gradient via central differences */
static void hala_optim__numerical_grad(hala_optim_obj_fn f, const double *x,
                                       int n, double *g, void *data) {
    double h = 1e-7;
    double *xp = (double *)malloc((size_t)n * sizeof(double));
    hala_optim__copy(xp, x, n);
    for (int i = 0; i < n; i++) {
        double orig = xp[i];
        xp[i] = orig + h;
        double fp = f(xp, n, data);
        xp[i] = orig - h;
        double fm = f(xp, n, data);
        g[i] = (fp - fm) / (2.0 * h);
        xp[i] = orig;
    }
    free(xp);
}

/* Numerical Jacobian for residuals (m x n row-major) */
static void hala_optim__numerical_jac(hala_optim_resid_fn rfn, const double *x,
                                      int n, double *J, int m, void *data) {
    double h = 1e-7;
    double *xp = (double *)malloc((size_t)n * sizeof(double));
    double *rp = (double *)malloc((size_t)m * sizeof(double));
    double *rm = (double *)malloc((size_t)m * sizeof(double));
    hala_optim__copy(xp, x, n);
    for (int j = 0; j < n; j++) {
        double orig = xp[j];
        xp[j] = orig + h;
        rfn(xp, n, rp, m, data);
        xp[j] = orig - h;
        rfn(xp, n, rm, m, data);
        for (int i = 0; i < m; i++)
            J[i * n + j] = (rp[i] - rm[i]) / (2.0 * h);
        xp[j] = orig;
    }
    free(xp); free(rp); free(rm);
}

/* Solve Ax=b via Gaussian elimination with partial pivoting */
static int hala_optim__solve_linear(const double *A, const double *b,
                                    double *x, int n) {
    double *M = (double *)malloc((size_t)(n * n) * sizeof(double));
    double *rhs = (double *)malloc((size_t)n * sizeof(double));
    memcpy(M, A, (size_t)(n * n) * sizeof(double));
    memcpy(rhs, b, (size_t)n * sizeof(double));
    for (int k = 0; k < n; k++) {
        int maxrow = k;
        double maxval = fabs(M[k * n + k]);
        for (int i = k + 1; i < n; i++) {
            if (fabs(M[i * n + k]) > maxval) {
                maxval = fabs(M[i * n + k]);
                maxrow = i;
            }
        }
        if (maxval < 1e-15) { free(M); free(rhs); return -1; }
        if (maxrow != k) {
            for (int j = 0; j < n; j++) {
                double tmp = M[k * n + j];
                M[k * n + j] = M[maxrow * n + j];
                M[maxrow * n + j] = tmp;
            }
            double tmp = rhs[k]; rhs[k] = rhs[maxrow]; rhs[maxrow] = tmp;
        }
        for (int i = k + 1; i < n; i++) {
            double factor = M[i * n + k] / M[k * n + k];
            for (int j = k + 1; j < n; j++)
                M[i * n + j] -= factor * M[k * n + j];
            rhs[i] -= factor * rhs[k];
            M[i * n + k] = 0.0;
        }
    }
    for (int i = n - 1; i >= 0; i--) {
        double s = rhs[i];
        for (int j = i + 1; j < n; j++) s -= M[i * n + j] * x[j];
        x[i] = s / M[i * n + i];
    }
    free(M); free(rhs);
    return 0;
}

/* Armijo backtracking line search */
static double hala_optim__armijo(hala_optim_obj_fn f, const double *x,
                                 const double *g, const double *d, int n,
                                 double f0, void *data) {
    double alpha = 1.0, c1 = 1e-4, rho = 0.5;
    double dg = hala_optim__dot(g, d, n);
    double *xt = (double *)malloc((size_t)n * sizeof(double));
    for (int iter = 0; iter < 40; iter++) {
        for (int i = 0; i < n; i++) xt[i] = x[i] + alpha * d[i];
        double ft = f(xt, n, data);
        if (ft <= f0 + c1 * alpha * dg) { free(xt); return alpha; }
        alpha *= rho;
    }
    free(xt);
    return alpha;
}

/* Wolfe line search */
static double hala_optim__wolfe(hala_optim_obj_fn f, hala_optim_grad_fn gfn,
                                const double *x, const double *g,
                                const double *d, int n, double f0,
                                void *data) {
    double c1 = 1e-4, c2 = 0.9;
    double alpha = 1.0, alpha_lo = 0.0, alpha_hi = 1e10;
    double dg0 = hala_optim__dot(g, d, n);
    double *xt = (double *)malloc((size_t)n * sizeof(double));
    double *gt = (double *)malloc((size_t)n * sizeof(double));
    for (int iter = 0; iter < 40; iter++) {
        for (int i = 0; i < n; i++) xt[i] = x[i] + alpha * d[i];
        double ft = f(xt, n, data);
        if (ft > f0 + c1 * alpha * dg0) {
            alpha_hi = alpha;
            alpha = 0.5 * (alpha_lo + alpha_hi);
            continue;
        }
        if (gfn) gfn(xt, n, gt, data);
        else hala_optim__numerical_grad(f, xt, n, gt, data);
        double dgt = hala_optim__dot(gt, d, n);
        if (fabs(dgt) <= -c2 * dg0) { free(xt); free(gt); return alpha; }
        if (dgt >= 0.0) alpha_hi = alpha;
        else alpha_lo = alpha;
        alpha = 0.5 * (alpha_lo + alpha_hi);
        if (alpha_hi - alpha_lo < 1e-14) break;
    }
    free(xt); free(gt);
    return alpha;
}

static hala_optim_config_t hala_optim_default_config(void) {
    hala_optim_config_t c;
    c.max_iter = 1000; c.tol = 1e-8; c.step_size = 0.01;
    c.verbose = 0; c.user_data = NULL;
    return c;
}

/* ========================================================================== */
/*  1. Nelder-Mead Simplex Method                                              */
/* ========================================================================== */

static void hala_optim_nelder_mead_impl(hala_optim_obj_fn f, double *x0, int n,
                            hala_optim_config_t *cfg, hala_optim_result_t *res) {
    int npts = n + 1;
    double alpha = 1.0, gamma_nm = 2.0, rho_nm = 0.5, sigma = 0.5;
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *data = cfg ? cfg->user_data : NULL;
    double step = cfg ? cfg->step_size : 0.5;
    if (step <= 0.0) step = 0.5;

    double *simplex = (double *)malloc((size_t)(npts * n) * sizeof(double));
    double *fvals = (double *)malloc((size_t)npts * sizeof(double));
    double *centroid = (double *)malloc((size_t)n * sizeof(double));
    double *xr = (double *)malloc((size_t)n * sizeof(double));
    double *xe = (double *)malloc((size_t)n * sizeof(double));
    double *xc = (double *)malloc((size_t)n * sizeof(double));
    int *idx = (int *)malloc((size_t)npts * sizeof(int));

    /* Initialize simplex */
    hala_optim__copy(simplex, x0, n);
    fvals[0] = f(x0, n, data);
    for (int i = 1; i < npts; i++) {
        hala_optim__copy(simplex + i * n, x0, n);
        simplex[i * n + (i - 1)] += step;
        fvals[i] = f(simplex + i * n, n, data);
    }

    int fevals = npts;
    int iter;
    for (iter = 0; iter < max_iter; iter++) {
        /* Sort indices by function value */
        for (int i = 0; i < npts; i++) idx[i] = i;
        for (int i = 0; i < npts - 1; i++)
            for (int j = i + 1; j < npts; j++)
                if (fvals[idx[j]] < fvals[idx[i]]) {
                    int tmp = idx[i]; idx[i] = idx[j]; idx[j] = tmp;
                }

        /* Check convergence */
        double spread = fabs(fvals[idx[npts - 1]] - fvals[idx[0]]);
        if (spread < tol) break;

        int best = idx[0], worst = idx[npts - 1], second_worst = idx[npts - 2];

        /* Centroid of all points except worst */
        hala_optim__zero(centroid, n);
        for (int i = 0; i < npts; i++) {
            if (i == worst) continue;
            hala_optim__axpy(centroid, 1.0, simplex + i * n, n);
        }
        hala_optim__scale(centroid, 1.0 / n, n);

        /* Reflection */
        for (int i = 0; i < n; i++)
            xr[i] = centroid[i] + alpha * (centroid[i] - simplex[worst * n + i]);
        double fr = f(xr, n, data); fevals++;

        if (fr < fvals[second_worst] && fr >= fvals[best]) {
            hala_optim__copy(simplex + worst * n, xr, n);
            fvals[worst] = fr;
        } else if (fr < fvals[best]) {
            /* Expansion */
            for (int i = 0; i < n; i++)
                xe[i] = centroid[i] + gamma_nm * (xr[i] - centroid[i]);
            double fe = f(xe, n, data); fevals++;
            if (fe < fr) {
                hala_optim__copy(simplex + worst * n, xe, n);
                fvals[worst] = fe;
            } else {
                hala_optim__copy(simplex + worst * n, xr, n);
                fvals[worst] = fr;
            }
        } else {
            /* Contraction */
            for (int i = 0; i < n; i++)
                xc[i] = centroid[i] + rho_nm * (simplex[worst * n + i] - centroid[i]);
            double fc = f(xc, n, data); fevals++;
            if (fc < fvals[worst]) {
                hala_optim__copy(simplex + worst * n, xc, n);
                fvals[worst] = fc;
            } else {
                /* Shrink */
                for (int i = 0; i < npts; i++) {
                    if (i == best) continue;
                    for (int j = 0; j < n; j++)
                        simplex[i * n + j] = simplex[best * n + j] +
                            sigma * (simplex[i * n + j] - simplex[best * n + j]);
                    fvals[i] = f(simplex + i * n, n, data); fevals++;
                }
            }
        }
    }

    /* Find best */
    int best = 0;
    for (int i = 1; i < npts; i++)
        if (fvals[i] < fvals[best]) best = i;

    if (res) {
        hala_optim__copy(res->x, simplex + best * n, n);
        res->fval = fvals[best];
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(simplex); free(fvals); free(centroid);
    free(xr); free(xe); free(xc); free(idx);
}

/* ========================================================================== */
/*  2. Conjugate Gradient (Fletcher-Reeves / Polak-Ribiere)                    */
/* ========================================================================== */

void hala_optim_conjugate_gradient(hala_optim_obj_fn f, hala_optim_grad_fn gfn,
                                   double *x0, int n,
                                   hala_optim_cg_variant_t variant,
                                   hala_optim_config_t *cfg,
                                   hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *data = cfg ? cfg->user_data : NULL;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *g_old = (double *)malloc((size_t)n * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));

    hala_optim__copy(x, x0, n);
    if (gfn) gfn(x, n, g, data);
    else hala_optim__numerical_grad(f, x, n, g, data);

    for (int i = 0; i < n; i++) d[i] = -g[i];
    double fval = f(x, n, data);
    int fevals = 1;
    int iter;

    for (iter = 0; iter < max_iter; iter++) {
        double gnorm = hala_optim__norm(g, n);
        if (gnorm < tol) break;

        double alpha = hala_optim__armijo(f, x, g, d, n, fval, data);
        fevals += 40; /* upper bound */

        for (int i = 0; i < n; i++) x[i] += alpha * d[i];
        fval = f(x, n, data); fevals++;

        hala_optim__copy(g_old, g, n);
        if (gfn) gfn(x, n, g, data);
        else hala_optim__numerical_grad(f, x, n, g, data);

        double beta;
        double gg_new = hala_optim__dot(g, g, n);
        double gg_old = hala_optim__dot(g_old, g_old, n);
        if (variant == HALA_CG_POLAK_RIBIERE) {
            double num = 0.0;
            for (int i = 0; i < n; i++) num += g[i] * (g[i] - g_old[i]);
            beta = fmax(0.0, num / (gg_old + 1e-30));
        } else {
            beta = gg_new / (gg_old + 1e-30);
        }

        for (int i = 0; i < n; i++) d[i] = -g[i] + beta * d[i];

        /* Restart if direction is not descent */
        if (hala_optim__dot(d, g, n) >= 0.0)
            for (int i = 0; i < n; i++) d[i] = -g[i];
    }

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = fval;
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(g); free(g_old); free(d);
}

/* ========================================================================== */
/*  3. BFGS Quasi-Newton Method                                                */
/* ========================================================================== */

static void hala_optim_bfgs_impl(hala_optim_obj_fn f, hala_optim_grad_fn gfn,
                     double *x0, int n, hala_optim_config_t *cfg,
                     hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *data = cfg ? cfg->user_data : NULL;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *g_old = (double *)malloc((size_t)n * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));
    double *s = (double *)malloc((size_t)n * sizeof(double));
    double *y = (double *)malloc((size_t)n * sizeof(double));
    double *Hg = (double *)malloc((size_t)n * sizeof(double));
    double *H = (double *)malloc((size_t)(n * n) * sizeof(double));
    double *Hy = (double *)malloc((size_t)n * sizeof(double));
    double *tmp = (double *)malloc((size_t)(n * n) * sizeof(double));

    hala_optim__copy(x, x0, n);
    /* Initialize H to identity */
    hala_optim__zero(H, n * n);
    for (int i = 0; i < n; i++) H[i * n + i] = 1.0;

    if (gfn) gfn(x, n, g, data);
    else hala_optim__numerical_grad(f, x, n, g, data);
    double fval = f(x, n, data);
    int fevals = 1, iter;

    for (iter = 0; iter < max_iter; iter++) {
        double gnorm = hala_optim__norm(g, n);
        if (gnorm < tol) break;

        /* d = -H * g */
        for (int i = 0; i < n; i++) {
            d[i] = 0.0;
            for (int j = 0; j < n; j++) d[i] -= H[i * n + j] * g[j];
        }

        double alpha = hala_optim__armijo(f, x, g, d, n, fval, data);
        fevals += 40;

        hala_optim__copy(g_old, g, n);
        for (int i = 0; i < n; i++) {
            s[i] = alpha * d[i];
            x[i] += s[i];
        }
        fval = f(x, n, data); fevals++;

        if (gfn) gfn(x, n, g, data);
        else hala_optim__numerical_grad(f, x, n, g, data);

        for (int i = 0; i < n; i++) y[i] = g[i] - g_old[i];

        double sy = hala_optim__dot(s, y, n);
        if (fabs(sy) < 1e-20) continue;

        /* BFGS update: H = (I - s*y'/sy) * H * (I - y*s'/sy) + s*s'/sy */
        /* Hy = H * y */
        for (int i = 0; i < n; i++) {
            Hy[i] = 0.0;
            for (int j = 0; j < n; j++) Hy[i] += H[i * n + j] * y[j];
        }
        double yHy = hala_optim__dot(y, Hy, n);

        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                H[i * n + j] += (sy + yHy) / (sy * sy) * s[i] * s[j]
                               - (Hy[i] * s[j] + s[i] * Hy[j]) / sy;
    }

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = fval;
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(g); free(g_old); free(d); free(s);
    free(y); free(Hg); free(H); free(Hy); free(tmp);
}

/* ========================================================================== */
/*  4. L-BFGS (Limited-memory BFGS)                                            */
/* ========================================================================== */

static void hala_optim_lbfgs_impl(hala_optim_obj_fn f, hala_optim_grad_fn gfn,
                      double *x0, int n, hala_optim_lbfgs_config_t *cfg,
                      hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    int m = cfg ? cfg->m : 10;
    void *data = cfg ? cfg->user_data : NULL;
    if (m < 1) m = 1;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *g_old = (double *)malloc((size_t)n * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));
    double *q = (double *)malloc((size_t)n * sizeof(double));
    double *alpha_arr = (double *)malloc((size_t)m * sizeof(double));
    double *rho_arr = (double *)malloc((size_t)m * sizeof(double));
    double *S = (double *)malloc((size_t)(m * n) * sizeof(double)); /* s vectors */
    double *Y = (double *)malloc((size_t)(m * n) * sizeof(double)); /* y vectors */

    hala_optim__copy(x, x0, n);
    if (gfn) gfn(x, n, g, data);
    else hala_optim__numerical_grad(f, x, n, g, data);
    double fval = f(x, n, data);
    int fevals = 1, iter;
    int k = 0; /* number of stored pairs */

    for (iter = 0; iter < max_iter; iter++) {
        double gnorm = hala_optim__norm(g, n);
        if (gnorm < tol) break;

        /* L-BFGS two-loop recursion */
        hala_optim__copy(q, g, n);
        int bound = (k < m) ? k : m;
        for (int i = bound - 1; i >= 0; i--) {
            int idx = i;
            rho_arr[idx] = 1.0 / hala_optim__dot(S + idx * n, Y + idx * n, n);
            alpha_arr[idx] = rho_arr[idx] * hala_optim__dot(S + idx * n, q, n);
            hala_optim__axpy(q, -alpha_arr[idx], Y + idx * n, n);
        }

        /* Initial Hessian scaling */
        double gamma = 1.0;
        if (bound > 0) {
            int last = bound - 1;
            double yy = hala_optim__dot(Y + last * n, Y + last * n, n);
            double sy = hala_optim__dot(S + last * n, Y + last * n, n);
            if (yy > 1e-30) gamma = sy / yy;
        }
        for (int i = 0; i < n; i++) d[i] = gamma * q[i];

        for (int i = 0; i < bound; i++) {
            int idx = i;
            double beta = rho_arr[idx] * hala_optim__dot(Y + idx * n, d, n);
            hala_optim__axpy(d, alpha_arr[idx] - beta, S + idx * n, n);
        }
        for (int i = 0; i < n; i++) d[i] = -d[i];

        double alpha = hala_optim__armijo(f, x, g, d, n, fval, data);
        fevals += 40;

        hala_optim__copy(g_old, g, n);
        double *sk, *yk;

        /* Shift storage if full */
        if (k >= m) {
            memmove(S, S + n, (size_t)((m - 1) * n) * sizeof(double));
            memmove(Y, Y + n, (size_t)((m - 1) * n) * sizeof(double));
            sk = S + (m - 1) * n;
            yk = Y + (m - 1) * n;
        } else {
            sk = S + k * n;
            yk = Y + k * n;
        }

        for (int i = 0; i < n; i++) {
            sk[i] = alpha * d[i];
            x[i] += sk[i];
        }
        fval = f(x, n, data); fevals++;

        if (gfn) gfn(x, n, g, data);
        else hala_optim__numerical_grad(f, x, n, g, data);

        for (int i = 0; i < n; i++) yk[i] = g[i] - g_old[i];

        if (k < m) k++;
    }

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = fval;
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(g); free(g_old); free(d); free(q);
    free(alpha_arr); free(rho_arr); free(S); free(Y);
}

/* ========================================================================== */
/*  5. Trust Region (Cauchy Point + Dogleg)                                    */
/* ========================================================================== */

void hala_optim_trust_region(hala_optim_obj_fn f, hala_optim_grad_fn gfn,
                             double *x0, int n, hala_optim_tr_config_t *cfg,
                             hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    double delta = cfg ? cfg->delta0 : 1.0;
    double delta_max = cfg ? cfg->delta_max : 100.0;
    void *data = cfg ? cfg->user_data : NULL;
    if (delta <= 0.0) delta = 1.0;
    if (delta_max <= 0.0) delta_max = 100.0;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *p = (double *)malloc((size_t)n * sizeof(double));
    double *xt = (double *)malloc((size_t)n * sizeof(double));
    double *Bg = (double *)malloc((size_t)n * sizeof(double));
    double *B = (double *)malloc((size_t)(n * n) * sizeof(double));

    hala_optim__copy(x, x0, n);
    double fval = f(x, n, data);
    int fevals = 1, iter;

    for (iter = 0; iter < max_iter; iter++) {
        if (gfn) gfn(x, n, g, data);
        else hala_optim__numerical_grad(f, x, n, g, data);

        double gnorm = hala_optim__norm(g, n);
        if (gnorm < tol) break;

        /* Approximate Hessian via finite differences of gradient */
        double h = 1e-5;
        double *xp = (double *)malloc((size_t)n * sizeof(double));
        double *gp = (double *)malloc((size_t)n * sizeof(double));
        for (int j = 0; j < n; j++) {
            hala_optim__copy(xp, x, n);
            xp[j] += h;
            if (gfn) gfn(xp, n, gp, data);
            else hala_optim__numerical_grad(f, xp, n, gp, data);
            for (int i = 0; i < n; i++)
                B[i * n + j] = (gp[i] - g[i]) / h;
        }
        free(xp); free(gp);

        /* Make B symmetric */
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++) {
                double avg = 0.5 * (B[i * n + j] + B[j * n + i]);
                B[i * n + j] = avg;
                B[j * n + i] = avg;
            }

        /* Cauchy point: pC = -tau * (delta/||g||) * g */
        /* where tau minimizes m(pC) */
        for (int i = 0; i < n; i++) {
            Bg[i] = 0.0;
            for (int j = 0; j < n; j++) Bg[i] += B[i * n + j] * g[j];
        }
        double gBg = hala_optim__dot(g, Bg, n);
        double tau;
        if (gBg <= 0.0) tau = 1.0;
        else tau = fmin(1.0, gnorm * gnorm * gnorm / (delta * gBg));

        for (int i = 0; i < n; i++)
            p[i] = -tau * (delta / gnorm) * g[i];

        /* If Newton step is inside trust region, use it instead */
        double *pN = (double *)malloc((size_t)n * sizeof(double));
        double *neg_g = (double *)malloc((size_t)n * sizeof(double));
        for (int i = 0; i < n; i++) neg_g[i] = -g[i];
        if (hala_optim__solve_linear(B, neg_g, pN, n) == 0) {
            double pN_norm = hala_optim__norm(pN, n);
            if (pN_norm <= delta) {
                hala_optim__copy(p, pN, n);
            } else {
                /* Dogleg: interpolate between Cauchy and Newton */
                double pC_norm = hala_optim__norm(p, n);
                if (pC_norm >= delta) {
                    hala_optim__scale(p, delta / pC_norm, n);
                } else {
                    /* Find tau in [0,1] such that ||pC + tau*(pN-pC)|| = delta */
                    double *diff = (double *)malloc((size_t)n * sizeof(double));
                    for (int i = 0; i < n; i++) diff[i] = pN[i] - p[i];
                    double a_coef = hala_optim__dot(diff, diff, n);
                    double b_coef = 2.0 * hala_optim__dot(p, diff, n);
                    double c_coef = hala_optim__dot(p, p, n) - delta * delta;
                    double disc = b_coef * b_coef - 4.0 * a_coef * c_coef;
                    double t = (-b_coef + sqrt(fmax(0.0, disc))) / (2.0 * a_coef);
                    t = fmin(fmax(t, 0.0), 1.0);
                    for (int i = 0; i < n; i++) p[i] += t * diff[i];
                    free(diff);
                }
            }
        }
        free(pN); free(neg_g);

        /* Evaluate actual vs predicted reduction */
        for (int i = 0; i < n; i++) xt[i] = x[i] + p[i];
        double ft = f(xt, n, data); fevals++;

        double actual = fval - ft;
        double pred = -(hala_optim__dot(g, p, n));
        double *Bp = (double *)malloc((size_t)n * sizeof(double));
        for (int i = 0; i < n; i++) {
            Bp[i] = 0.0;
            for (int j = 0; j < n; j++) Bp[i] += B[i * n + j] * p[j];
        }
        pred -= 0.5 * hala_optim__dot(p, Bp, n);
        free(Bp);

        double rho_ratio = (fabs(pred) > 1e-30) ? actual / pred : 0.0;

        if (rho_ratio > 0.75) {
            delta = fmin(2.0 * delta, delta_max);
        } else if (rho_ratio < 0.25) {
            delta *= 0.25;
        }

        if (rho_ratio > 0.0) {
            hala_optim__copy(x, xt, n);
            fval = ft;
        }
    }

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = fval;
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(g); free(p); free(xt); free(Bg); free(B);
}

/* ========================================================================== */
/*  6. Gradient Descent with Armijo Line Search                                */
/* ========================================================================== */

void hala_optim_gradient_descent(hala_optim_obj_fn f, hala_optim_grad_fn gfn,
                                 double *x0, int n, hala_optim_config_t *cfg,
                                 hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *data = cfg ? cfg->user_data : NULL;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));

    hala_optim__copy(x, x0, n);
    double fval = f(x, n, data);
    int fevals = 1, iter;

    for (iter = 0; iter < max_iter; iter++) {
        if (gfn) gfn(x, n, g, data);
        else hala_optim__numerical_grad(f, x, n, g, data);

        double gnorm = hala_optim__norm(g, n);
        if (gnorm < tol) break;

        for (int i = 0; i < n; i++) d[i] = -g[i];
        double alpha = hala_optim__armijo(f, x, g, d, n, fval, data);
        fevals += 40;

        for (int i = 0; i < n; i++) x[i] += alpha * d[i];
        fval = f(x, n, data); fevals++;
    }

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = fval;
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(g); free(d);
}

/* ========================================================================== */
/*  7. Augmented Lagrangian Method                                             */
/* ========================================================================== */

/* Augmented Lagrangian subproblem data */
typedef struct {
    hala_optim_obj_fn obj;
    hala_optim_constr_fn eq_constr;
    hala_optim_constr_fn ineq_constr;
    double *lambda_eq;
    double *lambda_ineq;
    double mu;
    int num_eq;
    int num_ineq;
    int n;
    void *user_data;
} hala_optim__al_data_t;

static double hala_optim__al_subproblem(const double *x, int n, void *data) {
    hala_optim__al_data_t *d = (hala_optim__al_data_t *)data;
    double val = d->obj(x, n, d->user_data);

    if (d->eq_constr && d->num_eq > 0) {
        double *ce = (double *)malloc((size_t)d->num_eq * sizeof(double));
        d->eq_constr(x, n, ce, d->num_eq, d->user_data);
        for (int i = 0; i < d->num_eq; i++) {
            val += d->lambda_eq[i] * ce[i];
            val += 0.5 * d->mu * ce[i] * ce[i];
        }
        free(ce);
    }

    if (d->ineq_constr && d->num_ineq > 0) {
        double *ci = (double *)malloc((size_t)d->num_ineq * sizeof(double));
        d->ineq_constr(x, n, ci, d->num_ineq, d->user_data);
        for (int i = 0; i < d->num_ineq; i++) {
            /* c(x) <= 0 form; use max(0, lambda + mu*c) trick */
            double v = d->lambda_ineq[i] + d->mu * ci[i];
            if (v > 0.0) {
                val += v * ci[i] - 0.5 * d->lambda_ineq[i] * d->lambda_ineq[i] / d->mu;
                val += 0.5 * d->mu * ci[i] * ci[i];
            } else {
                val -= 0.5 * d->lambda_ineq[i] * d->lambda_ineq[i] / d->mu;
            }
        }
        free(ci);
    }
    return val;
}

void hala_optim_augmented_lagrangian(hala_optim_obj_fn f,
                                     hala_optim_constr_fn eq_constr,
                                     hala_optim_constr_fn ineq_constr,
                                     double *x0, int n,
                                     hala_optim_constr_config_t *cfg,
                                     hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 50;
    int max_inner = cfg ? cfg->max_inner_iter : 500;
    double tol = cfg ? cfg->tol : 1e-6;
    double mu = cfg ? cfg->penalty_init : 10.0;
    double mu_mult = cfg ? cfg->penalty_mult : 10.0;
    int neq = cfg ? cfg->num_eq : 0;
    int nineq = cfg ? cfg->num_ineq : 0;
    void *data = cfg ? cfg->user_data : NULL;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *lambda_eq = (double *)calloc((size_t)(neq > 0 ? neq : 1), sizeof(double));
    double *lambda_ineq = (double *)calloc((size_t)(nineq > 0 ? nineq : 1), sizeof(double));

    hala_optim__copy(x, x0, n);

    hala_optim__al_data_t al_data;
    al_data.obj = f;
    al_data.eq_constr = eq_constr;
    al_data.ineq_constr = ineq_constr;
    al_data.lambda_eq = lambda_eq;
    al_data.lambda_ineq = lambda_ineq;
    al_data.mu = mu;
    al_data.num_eq = neq;
    al_data.num_ineq = nineq;
    al_data.n = n;
    al_data.user_data = data;

    int iter;
    for (iter = 0; iter < max_iter; iter++) {
        /* Solve subproblem using L-BFGS */
        hala_optim_lbfgs_config_t inner_cfg;
        inner_cfg.max_iter = max_inner;
        inner_cfg.tol = tol * 0.1;
        inner_cfg.m = 10;
        inner_cfg.verbose = 0;
        inner_cfg.user_data = &al_data;

        double *xsol = (double *)malloc((size_t)n * sizeof(double));
        hala_optim_result_t inner_res;
        inner_res.x = xsol;
        hala_optim_lbfgs_impl(hala_optim__al_subproblem, NULL, x, n, &inner_cfg, &inner_res);
        hala_optim__copy(x, xsol, n);
        free(xsol);

        /* Update multipliers */
        double viol = 0.0;
        if (eq_constr && neq > 0) {
            double *ce = (double *)malloc((size_t)neq * sizeof(double));
            eq_constr(x, n, ce, neq, data);
            for (int i = 0; i < neq; i++) {
                lambda_eq[i] += mu * ce[i];
                viol += fabs(ce[i]);
            }
            free(ce);
        }
        if (ineq_constr && nineq > 0) {
            double *ci = (double *)malloc((size_t)nineq * sizeof(double));
            ineq_constr(x, n, ci, nineq, data);
            for (int i = 0; i < nineq; i++) {
                lambda_ineq[i] = fmax(0.0, lambda_ineq[i] + mu * ci[i]);
                if (ci[i] > 0.0) viol += ci[i];
            }
            free(ci);
        }

        if (viol < tol) break;
        mu *= mu_mult;
        al_data.mu = mu;
    }

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = f(x, n, data);
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = 0;
    }
    free(x); free(lambda_eq); free(lambda_ineq);
}

/* ========================================================================== */
/*  8. Penalty Method                                                          */
/* ========================================================================== */

typedef struct {
    hala_optim_obj_fn obj;
    hala_optim_constr_fn eq_constr;
    hala_optim_constr_fn ineq_constr;
    double mu;
    int num_eq;
    int num_ineq;
    void *user_data;
} hala_optim__penalty_data_t;

static double hala_optim__penalty_subproblem(const double *x, int n, void *data) {
    hala_optim__penalty_data_t *d = (hala_optim__penalty_data_t *)data;
    double val = d->obj(x, n, d->user_data);

    if (d->eq_constr && d->num_eq > 0) {
        double *ce = (double *)malloc((size_t)d->num_eq * sizeof(double));
        d->eq_constr(x, n, ce, d->num_eq, d->user_data);
        for (int i = 0; i < d->num_eq; i++)
            val += 0.5 * d->mu * ce[i] * ce[i];
        free(ce);
    }
    if (d->ineq_constr && d->num_ineq > 0) {
        double *ci = (double *)malloc((size_t)d->num_ineq * sizeof(double));
        d->ineq_constr(x, n, ci, d->num_ineq, d->user_data);
        for (int i = 0; i < d->num_ineq; i++) {
            double v = fmax(0.0, ci[i]);
            val += 0.5 * d->mu * v * v;
        }
        free(ci);
    }
    return val;
}

void hala_optim_penalty(hala_optim_obj_fn f,
                        hala_optim_constr_fn eq_constr,
                        hala_optim_constr_fn ineq_constr,
                        double *x0, int n,
                        hala_optim_constr_config_t *cfg,
                        hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 50;
    int max_inner = cfg ? cfg->max_inner_iter : 500;
    double tol = cfg ? cfg->tol : 1e-6;
    double mu = cfg ? cfg->penalty_init : 10.0;
    double mu_mult = cfg ? cfg->penalty_mult : 10.0;
    int neq = cfg ? cfg->num_eq : 0;
    int nineq = cfg ? cfg->num_ineq : 0;
    void *data = cfg ? cfg->user_data : NULL;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    hala_optim__copy(x, x0, n);

    hala_optim__penalty_data_t pd;
    pd.obj = f; pd.eq_constr = eq_constr; pd.ineq_constr = ineq_constr;
    pd.mu = mu; pd.num_eq = neq; pd.num_ineq = nineq; pd.user_data = data;

    int iter;
    for (iter = 0; iter < max_iter; iter++) {
        hala_optim_lbfgs_config_t inner_cfg;
        inner_cfg.max_iter = max_inner;
        inner_cfg.tol = tol * 0.1;
        inner_cfg.m = 10;
        inner_cfg.verbose = 0;
        inner_cfg.user_data = &pd;

        double *xsol = (double *)malloc((size_t)n * sizeof(double));
        hala_optim_result_t inner_res;
        inner_res.x = xsol;
        hala_optim_lbfgs_impl(hala_optim__penalty_subproblem, NULL, x, n, &inner_cfg, &inner_res);
        hala_optim__copy(x, xsol, n);
        free(xsol);

        double viol = 0.0;
        if (eq_constr && neq > 0) {
            double *ce = (double *)malloc((size_t)neq * sizeof(double));
            eq_constr(x, n, ce, neq, data);
            for (int i = 0; i < neq; i++) viol += fabs(ce[i]);
            free(ce);
        }
        if (ineq_constr && nineq > 0) {
            double *ci = (double *)malloc((size_t)nineq * sizeof(double));
            ineq_constr(x, n, ci, nineq, data);
            for (int i = 0; i < nineq; i++) if (ci[i] > 0.0) viol += ci[i];
            free(ci);
        }
        if (viol < tol) break;
        mu *= mu_mult;
        pd.mu = mu;
    }

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = f(x, n, data);
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = 0;
    }
    free(x);
}

/* ========================================================================== */
/*  9. SQP (Sequential Quadratic Programming) - simplified                     */
/* ========================================================================== */

void hala_optim_sqp(hala_optim_obj_fn f, hala_optim_grad_fn gfn,
                    hala_optim_constr_fn eq_constr,
                    hala_optim_constr_jac_fn eq_jac,
                    double *x0, int n, int neq,
                    hala_optim_config_t *cfg,
                    hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 200;
    double tol = cfg ? cfg->tol : 1e-8;
    void *data = cfg ? cfg->user_data : NULL;

    int dim = n + neq; /* KKT system size */
    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *ce = (double *)malloc((size_t)(neq > 0 ? neq : 1) * sizeof(double));
    double *Jc = (double *)malloc((size_t)(neq * n) * sizeof(double));
    double *KKT = (double *)calloc((size_t)(dim * dim), sizeof(double));
    double *rhs = (double *)malloc((size_t)dim * sizeof(double));
    double *sol = (double *)malloc((size_t)dim * sizeof(double));

    hala_optim__copy(x, x0, n);
    double fval = f(x, n, data);
    int fevals = 1, iter;

    for (iter = 0; iter < max_iter; iter++) {
        if (gfn) gfn(x, n, g, data);
        else hala_optim__numerical_grad(f, x, n, g, data);

        if (eq_constr) eq_constr(x, n, ce, neq, data);

        /* Check KKT conditions */
        double gnorm = hala_optim__norm(g, n);
        double cnorm = (neq > 0) ? hala_optim__norm(ce, neq) : 0.0;
        if (gnorm < tol && cnorm < tol) break;

        /* Build KKT system: [H A'; A 0] [dx; lam] = [-g; -c] */
        /* Use identity for H (simplified) */
        hala_optim__zero(KKT, dim * dim);
        for (int i = 0; i < n; i++) KKT[i * dim + i] = 1.0;

        if (eq_jac) eq_jac(x, n, Jc, neq, data);
        else {
            /* Numerical Jacobian of constraints */
            double h = 1e-7;
            double *xp = (double *)malloc((size_t)n * sizeof(double));
            double *cp = (double *)malloc((size_t)neq * sizeof(double));
            for (int j = 0; j < n; j++) {
                hala_optim__copy(xp, x, n);
                xp[j] += h;
                eq_constr(xp, n, cp, neq, data);
                for (int i = 0; i < neq; i++)
                    Jc[i * n + j] = (cp[i] - ce[i]) / h;
            }
            free(xp); free(cp);
        }

        /* Fill A and A' blocks */
        for (int i = 0; i < neq; i++)
            for (int j = 0; j < n; j++) {
                KKT[(n + i) * dim + j] = Jc[i * n + j];
                KKT[j * dim + (n + i)] = Jc[i * n + j];
            }

        for (int i = 0; i < n; i++) rhs[i] = -g[i];
        for (int i = 0; i < neq; i++) rhs[n + i] = -ce[i];

        if (hala_optim__solve_linear(KKT, rhs, sol, dim) != 0) break;

        /* Line search on merit function */
        double alpha = 1.0;
        for (int i = 0; i < n; i++) x[i] += alpha * sol[i];
        fval = f(x, n, data); fevals++;

        double step_norm = 0.0;
        for (int i = 0; i < n; i++) step_norm += sol[i] * sol[i];
        if (sqrt(step_norm) < tol) break;
    }

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = fval;
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(g); free(ce); free(Jc);
    free(KKT); free(rhs); free(sol);
}

/* ========================================================================== */
/*  10. Interior Point Method (Barrier Method)                                 */
/* ========================================================================== */

typedef struct {
    hala_optim_obj_fn obj;
    hala_optim_constr_fn ineq_constr;
    double t; /* barrier parameter */
    int num_ineq;
    void *user_data;
} hala_optim__barrier_data_t;

static double hala_optim__barrier_subproblem(const double *x, int n, void *data) {
    hala_optim__barrier_data_t *d = (hala_optim__barrier_data_t *)data;
    double val = d->t * d->obj(x, n, d->user_data);

    if (d->ineq_constr && d->num_ineq > 0) {
        double *ci = (double *)malloc((size_t)d->num_ineq * sizeof(double));
        d->ineq_constr(x, n, ci, d->num_ineq, d->user_data);
        for (int i = 0; i < d->num_ineq; i++) {
            /* Constraint: c(x) <= 0, so -c(x) > 0 */
            if (-ci[i] <= 1e-15) { free(ci); return 1e30; }
            val -= log(-ci[i]);
        }
        free(ci);
    }
    return val;
}

void hala_optim_interior_point(hala_optim_obj_fn f,
                               hala_optim_constr_fn ineq_constr,
                               double *x0, int n,
                               hala_optim_constr_config_t *cfg,
                               hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 50;
    int max_inner = cfg ? cfg->max_inner_iter : 500;
    double tol = cfg ? cfg->tol : 1e-8;
    int nineq = cfg ? cfg->num_ineq : 0;
    void *data = cfg ? cfg->user_data : NULL;
    double mu_mult = cfg ? cfg->penalty_mult : 10.0;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    hala_optim__copy(x, x0, n);

    hala_optim__barrier_data_t bd;
    bd.obj = f;
    bd.ineq_constr = ineq_constr;
    bd.t = 1.0;
    bd.num_ineq = nineq;
    bd.user_data = data;

    int iter;
    for (iter = 0; iter < max_iter; iter++) {
        hala_optim_lbfgs_config_t inner_cfg;
        inner_cfg.max_iter = max_inner;
        inner_cfg.tol = tol / bd.t;
        inner_cfg.m = 10;
        inner_cfg.verbose = 0;
        inner_cfg.user_data = &bd;

        double *xsol = (double *)malloc((size_t)n * sizeof(double));
        hala_optim_result_t inner_res;
        inner_res.x = xsol;
        hala_optim_lbfgs_impl(hala_optim__barrier_subproblem, NULL, x, n, &inner_cfg, &inner_res);
        hala_optim__copy(x, xsol, n);
        free(xsol);

        double gap = (double)nineq / bd.t;
        if (gap < tol) break;

        bd.t *= mu_mult;
    }

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = f(x, n, data);
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = 0;
    }
    free(x);
}

/* ========================================================================== */
/*  11. Simulated Annealing                                                    */
/* ========================================================================== */

static void hala_optim_simulated_annealing_impl(hala_optim_obj_fn f, double *x0, int n,
                                    hala_optim_sa_config_t *cfg,
                                    hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 100000;
    double T = cfg ? cfg->temp_init : 100.0;
    double T_min = cfg ? cfg->temp_min : 1e-8;
    double cool = cfg ? cfg->cooling_rate : 0.999;
    double step = cfg ? cfg->step_size : 1.0;
    void *data = cfg ? cfg->user_data : NULL;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *xnew = (double *)malloc((size_t)n * sizeof(double));
    double *xbest = (double *)malloc((size_t)n * sizeof(double));

    hala_optim__copy(x, x0, n);
    double fx = f(x, n, data);
    double fbest = fx;
    hala_optim__copy(xbest, x, n);
    int fevals = 1, iter;

    for (iter = 0; iter < max_iter && T > T_min; iter++) {
        for (int i = 0; i < n; i++)
            xnew[i] = x[i] + step * (2.0 * hala_optim__rand01() - 1.0);

        double fnew = f(xnew, n, data); fevals++;
        double delta = fnew - fx;

        if (delta < 0.0 || hala_optim__rand01() < exp(-delta / T)) {
            hala_optim__copy(x, xnew, n);
            fx = fnew;
            if (fx < fbest) {
                fbest = fx;
                hala_optim__copy(xbest, x, n);
            }
        }
        T *= cool;
    }

    if (res) {
        hala_optim__copy(res->x, xbest, n);
        res->fval = fbest;
        res->iterations = iter;
        res->converged = (T <= T_min) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(xnew); free(xbest);
}

/* ========================================================================== */
/*  12. Differential Evolution                                                 */
/* ========================================================================== */

static void hala_optim_differential_evolution_impl(hala_optim_obj_fn f, int n,
                                       hala_optim_de_config_t *cfg,
                                       hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    int NP = cfg ? cfg->pop_size : 10 * n;
    double F = cfg ? cfg->F : 0.8;
    double CR = cfg ? cfg->CR : 0.9;
    double *lo = cfg ? cfg->lower : NULL;
    double *hi = cfg ? cfg->upper : NULL;
    double tol_de = cfg ? cfg->tol : 1e-10;
    void *data = cfg ? cfg->user_data : NULL;
    if (NP < 4) NP = 4;

    double *pop = (double *)malloc((size_t)(NP * n) * sizeof(double));
    double *trial = (double *)malloc((size_t)n * sizeof(double));
    double *fit = (double *)malloc((size_t)NP * sizeof(double));

    /* Initialize population */
    for (int i = 0; i < NP; i++) {
        for (int j = 0; j < n; j++) {
            double l = lo ? lo[j] : -10.0;
            double h = hi ? hi[j] : 10.0;
            pop[i * n + j] = hala_optim__rand_range(l, h);
        }
        fit[i] = f(pop + i * n, n, data);
    }
    int fevals = NP;

    int best = 0;
    for (int i = 1; i < NP; i++)
        if (fit[i] < fit[best]) best = i;

    int iter;
    for (iter = 0; iter < max_iter; iter++) {
        for (int i = 0; i < NP; i++) {
            /* Pick 3 distinct random indices != i */
            int r1, r2, r3;
            do { r1 = (int)(hala_optim__rand01() * NP) % NP; } while (r1 == i);
            do { r2 = (int)(hala_optim__rand01() * NP) % NP; } while (r2 == i || r2 == r1);
            do { r3 = (int)(hala_optim__rand01() * NP) % NP; } while (r3 == i || r3 == r1 || r3 == r2);

            int jrand = (int)(hala_optim__rand01() * n) % n;
            for (int j = 0; j < n; j++) {
                if (hala_optim__rand01() < CR || j == jrand)
                    trial[j] = pop[r1 * n + j] + F * (pop[r2 * n + j] - pop[r3 * n + j]);
                else
                    trial[j] = pop[i * n + j];

                /* Clip to bounds */
                if (lo && trial[j] < lo[j]) trial[j] = lo[j];
                if (hi && trial[j] > hi[j]) trial[j] = hi[j];
            }

            double ftrial = f(trial, n, data); fevals++;
            if (ftrial <= fit[i]) {
                hala_optim__copy(pop + i * n, trial, n);
                fit[i] = ftrial;
                if (ftrial < fit[best]) best = i;
            }
        }

        /* Check convergence: spread of fitness */
        double fmin_v = fit[0], fmax_v = fit[0];
        for (int i = 1; i < NP; i++) {
            if (fit[i] < fmin_v) fmin_v = fit[i];
            if (fit[i] > fmax_v) fmax_v = fit[i];
        }
        if (fmax_v - fmin_v < tol_de) break;
    }

    if (res) {
        hala_optim__copy(res->x, pop + best * n, n);
        res->fval = fit[best];
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(pop); free(trial); free(fit);
}

/* ========================================================================== */
/*  13. Particle Swarm Optimization                                            */
/* ========================================================================== */

void hala_optim_pso(hala_optim_obj_fn f, int n,
                    hala_optim_pso_config_t *cfg,
                    hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    int NP = cfg ? cfg->pop_size : 30;
    double w = cfg ? cfg->w : 0.7;
    double c1 = cfg ? cfg->c1 : 1.5;
    double c2 = cfg ? cfg->c2 : 1.5;
    double *lo = cfg ? cfg->lower : NULL;
    double *hi = cfg ? cfg->upper : NULL;
    double tol_pso = cfg ? cfg->tol : 1e-10;
    void *data = cfg ? cfg->user_data : NULL;
    if (NP < 2) NP = 2;

    double *pos = (double *)malloc((size_t)(NP * n) * sizeof(double));
    double *vel = (double *)malloc((size_t)(NP * n) * sizeof(double));
    double *pbest = (double *)malloc((size_t)(NP * n) * sizeof(double));
    double *pbest_f = (double *)malloc((size_t)NP * sizeof(double));
    double *gbest = (double *)malloc((size_t)n * sizeof(double));
    double gbest_f = DBL_MAX;

    /* Initialize */
    for (int i = 0; i < NP; i++) {
        for (int j = 0; j < n; j++) {
            double l = lo ? lo[j] : -10.0;
            double h = hi ? hi[j] : 10.0;
            pos[i * n + j] = hala_optim__rand_range(l, h);
            vel[i * n + j] = hala_optim__rand_range(-(h - l) * 0.1, (h - l) * 0.1);
        }
        pbest_f[i] = f(pos + i * n, n, data);
        hala_optim__copy(pbest + i * n, pos + i * n, n);
        if (pbest_f[i] < gbest_f) {
            gbest_f = pbest_f[i];
            hala_optim__copy(gbest, pos + i * n, n);
        }
    }
    int fevals = NP, iter;

    for (iter = 0; iter < max_iter; iter++) {
        for (int i = 0; i < NP; i++) {
            for (int j = 0; j < n; j++) {
                double r1 = hala_optim__rand01();
                double r2 = hala_optim__rand01();
                vel[i * n + j] = w * vel[i * n + j]
                    + c1 * r1 * (pbest[i * n + j] - pos[i * n + j])
                    + c2 * r2 * (gbest[j] - pos[i * n + j]);
                pos[i * n + j] += vel[i * n + j];

                /* Clip to bounds */
                if (lo && pos[i * n + j] < lo[j]) {
                    pos[i * n + j] = lo[j];
                    vel[i * n + j] = 0.0;
                }
                if (hi && pos[i * n + j] > hi[j]) {
                    pos[i * n + j] = hi[j];
                    vel[i * n + j] = 0.0;
                }
            }

            double fi = f(pos + i * n, n, data); fevals++;
            if (fi < pbest_f[i]) {
                pbest_f[i] = fi;
                hala_optim__copy(pbest + i * n, pos + i * n, n);
                if (fi < gbest_f) {
                    gbest_f = fi;
                    hala_optim__copy(gbest, pos + i * n, n);
                }
            }
        }

        /* Check convergence */
        double spread = 0.0;
        for (int i = 0; i < NP; i++)
            spread += fabs(pbest_f[i] - gbest_f);
        if (spread / NP < tol_pso) break;
    }

    if (res) {
        hala_optim__copy(res->x, gbest, n);
        res->fval = gbest_f;
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(pos); free(vel); free(pbest); free(pbest_f); free(gbest);
}

/* ========================================================================== */
/*  14. Basin Hopping                                                          */
/* ========================================================================== */

void hala_optim_basin_hopping(hala_optim_obj_fn f, hala_optim_grad_fn gfn,
                              double *x0, int n,
                              hala_optim_bh_config_t *cfg,
                              hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 100;
    double step = cfg ? cfg->step_size : 1.0;
    double temp = cfg ? cfg->temp : 1.0;
    void *data = cfg ? cfg->user_data : NULL;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *xnew = (double *)malloc((size_t)n * sizeof(double));
    double *xbest = (double *)malloc((size_t)n * sizeof(double));
    double *xlocal = (double *)malloc((size_t)n * sizeof(double));

    hala_optim__copy(x, x0, n);

    /* Local minimization of starting point */
    hala_optim_config_t local_cfg = hala_optim_default_config();
    local_cfg.max_iter = 200;
    local_cfg.tol = 1e-10;
    local_cfg.user_data = data;
    hala_optim_result_t local_res;
    local_res.x = xlocal;
    hala_optim_gradient_descent(f, gfn, x, n, &local_cfg, &local_res);
    hala_optim__copy(x, xlocal, n);
    double fx = local_res.fval;
    double fbest = fx;
    hala_optim__copy(xbest, x, n);
    int fevals = local_res.func_evals, iter;

    for (iter = 0; iter < max_iter; iter++) {
        /* Random perturbation */
        for (int i = 0; i < n; i++)
            xnew[i] = x[i] + step * (2.0 * hala_optim__rand01() - 1.0);

        /* Local minimization */
        local_res.x = xlocal;
        hala_optim_gradient_descent(f, gfn, xnew, n, &local_cfg, &local_res);
        fevals += local_res.func_evals;
        double fnew = local_res.fval;

        /* Metropolis acceptance */
        double delta = fnew - fx;
        if (delta < 0.0 || hala_optim__rand01() < exp(-delta / temp)) {
            hala_optim__copy(x, xlocal, n);
            fx = fnew;
            if (fx < fbest) {
                fbest = fx;
                hala_optim__copy(xbest, x, n);
            }
        }
    }

    if (res) {
        hala_optim__copy(res->x, xbest, n);
        res->fval = fbest;
        res->iterations = iter;
        res->converged = 1;
        res->func_evals = fevals;
    }
    free(x); free(xnew); free(xbest); free(xlocal);
}

/* ========================================================================== */
/*  15. Gauss-Newton for Nonlinear Least Squares                               */
/* ========================================================================== */

void hala_optim_gauss_newton(hala_optim_resid_fn rfn, hala_optim_jac_fn jfn,
                             double *x0, int n, int m,
                             hala_optim_ls_config_t *cfg,
                             hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 200;
    double tol = cfg ? cfg->tol : 1e-10;
    void *data = cfg ? cfg->user_data : NULL;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *r = (double *)malloc((size_t)m * sizeof(double));
    double *J = (double *)malloc((size_t)(m * n) * sizeof(double));
    double *JtJ = (double *)malloc((size_t)(n * n) * sizeof(double));
    double *Jtr = (double *)malloc((size_t)n * sizeof(double));
    double *dx = (double *)malloc((size_t)n * sizeof(double));

    hala_optim__copy(x, x0, n);
    int fevals = 0, iter;

    for (iter = 0; iter < max_iter; iter++) {
        rfn(x, n, r, m, data); fevals++;

        double cost = 0.0;
        for (int i = 0; i < m; i++) cost += r[i] * r[i];
        cost *= 0.5;

        if (jfn) jfn(x, n, J, m, data);
        else hala_optim__numerical_jac(rfn, x, n, J, m, data);

        /* JtJ = J' * J */
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) {
                double s = 0.0;
                for (int k = 0; k < m; k++) s += J[k * n + i] * J[k * n + j];
                JtJ[i * n + j] = s;
            }

        /* Jtr = J' * r */
        for (int i = 0; i < n; i++) {
            double s = 0.0;
            for (int k = 0; k < m; k++) s += J[k * n + i] * r[k];
            Jtr[i] = s;
        }

        /* Solve JtJ * dx = -Jtr */
        for (int i = 0; i < n; i++) Jtr[i] = -Jtr[i];
        if (hala_optim__solve_linear(JtJ, Jtr, dx, n) != 0) break;

        double dx_norm = hala_optim__norm(dx, n);
        for (int i = 0; i < n; i++) x[i] += dx[i];

        if (dx_norm < tol) { iter++; break; }
    }

    rfn(x, n, r, m, data); fevals++;
    double final_cost = 0.0;
    for (int i = 0; i < m; i++) final_cost += r[i] * r[i];
    final_cost *= 0.5;

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = final_cost;
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(r); free(J); free(JtJ); free(Jtr); free(dx);
}

/* ========================================================================== */
/*  16. Levenberg-Marquardt                                                    */
/* ========================================================================== */

static void hala_optim_levenberg_marquardt_impl(hala_optim_resid_fn rfn, hala_optim_jac_fn jfn,
                                   double *x0, int n, int m,
                                   hala_optim_ls_config_t *cfg,
                                   hala_optim_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 200;
    double tol = cfg ? cfg->tol : 1e-10;
    double lambda = cfg ? cfg->lambda_init : 1e-3;
    void *data = cfg ? cfg->user_data : NULL;
    if (lambda <= 0.0) lambda = 1e-3;

    double *x = (double *)malloc((size_t)n * sizeof(double));
    double *r = (double *)malloc((size_t)m * sizeof(double));
    double *J = (double *)malloc((size_t)(m * n) * sizeof(double));
    double *A = (double *)malloc((size_t)(n * n) * sizeof(double));
    double *Jtr = (double *)malloc((size_t)n * sizeof(double));
    double *dx = (double *)malloc((size_t)n * sizeof(double));
    double *xt = (double *)malloc((size_t)n * sizeof(double));
    double *rt = (double *)malloc((size_t)m * sizeof(double));

    hala_optim__copy(x, x0, n);
    rfn(x, n, r, m, data);
    double cost = 0.0;
    for (int i = 0; i < m; i++) cost += r[i] * r[i];
    cost *= 0.5;
    int fevals = 1, iter;

    for (iter = 0; iter < max_iter; iter++) {
        if (jfn) jfn(x, n, J, m, data);
        else hala_optim__numerical_jac(rfn, x, n, J, m, data);

        /* A = J'J + lambda * diag(J'J) */
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) {
                double s = 0.0;
                for (int k = 0; k < m; k++) s += J[k * n + i] * J[k * n + j];
                A[i * n + j] = s;
            }
        for (int i = 0; i < n; i++)
            A[i * n + i] *= (1.0 + lambda);

        /* Jtr = -J' * r */
        for (int i = 0; i < n; i++) {
            double s = 0.0;
            for (int k = 0; k < m; k++) s += J[k * n + i] * r[k];
            Jtr[i] = -s;
        }

        if (hala_optim__solve_linear(A, Jtr, dx, n) != 0) break;

        for (int i = 0; i < n; i++) xt[i] = x[i] + dx[i];
        rfn(xt, n, rt, m, data); fevals++;
        double cost_new = 0.0;
        for (int i = 0; i < m; i++) cost_new += rt[i] * rt[i];
        cost_new *= 0.5;

        if (cost_new < cost) {
            hala_optim__copy(x, xt, n);
            hala_optim__copy(r, rt, m);
            cost = cost_new;
            lambda *= 0.1;
        } else {
            lambda *= 10.0;
        }

        double dx_norm = hala_optim__norm(dx, n);
        if (dx_norm < tol) { iter++; break; }
    }

    if (res) {
        hala_optim__copy(res->x, x, n);
        res->fval = cost;
        res->iterations = iter;
        res->converged = (iter < max_iter) ? 1 : 0;
        res->func_evals = fevals;
    }
    free(x); free(r); free(J); free(A); free(Jtr);
    free(dx); free(xt); free(rt);
}

/* ========================================================================== */
/*  17. Simplex Method for Linear Programming                                  */
/*      Minimize c'x subject to Ax <= b, x >= 0                               */
/*      A is m x n (row-major), b is m, c is n                                */
/* ========================================================================== */

void hala_optim_lp_simplex(const double *c, int n_vars,
                           const double *A, const double *b, int m_constr,
                           hala_optim_lp_config_t *cfg,
                           hala_optim_lp_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 10000;
    double tol_lp = cfg ? cfg->tol : 1e-10;
    (void)tol_lp;

    int n = n_vars;
    int m = m_constr;
    int ncols = n + m + 1; /* original + slack + rhs */

    /* Tableau: (m+1) rows x ncols columns */
    double *tab = (double *)calloc((size_t)((m + 1) * ncols), sizeof(double));

    /* Fill constraints: A x + s = b */
    for (int i = 0; i < m; i++) {
        for (int j = 0; j < n; j++)
            tab[i * ncols + j] = A[i * n + j];
        tab[i * ncols + (n + i)] = 1.0; /* slack variable */
        tab[i * ncols + (ncols - 1)] = b[i];
    }

    /* Objective row: minimize c'x => row = c (we look for most negative) */
    for (int j = 0; j < n; j++)
        tab[m * ncols + j] = c[j];

    int iter;
    int status = 0; /* 0=optimal */
    for (iter = 0; iter < max_iter; iter++) {
        /* Find pivot column (most negative in objective row) */
        int pivot_col = -1;
        double min_val = -1e-10;
        for (int j = 0; j < n + m; j++) {
            if (tab[m * ncols + j] < min_val) {
                min_val = tab[m * ncols + j];
                pivot_col = j;
            }
        }
        if (pivot_col == -1) break; /* optimal */

        /* Find pivot row (minimum ratio test) */
        int pivot_row = -1;
        double min_ratio = DBL_MAX;
        for (int i = 0; i < m; i++) {
            if (tab[i * ncols + pivot_col] > 1e-10) {
                double ratio = tab[i * ncols + (ncols - 1)] / tab[i * ncols + pivot_col];
                if (ratio < min_ratio) {
                    min_ratio = ratio;
                    pivot_row = i;
                }
            }
        }
        if (pivot_row == -1) { status = 1; break; } /* unbounded */

        /* Pivot */
        double pivot_val = tab[pivot_row * ncols + pivot_col];
        for (int j = 0; j < ncols; j++)
            tab[pivot_row * ncols + j] /= pivot_val;

        for (int i = 0; i <= m; i++) {
            if (i == pivot_row) continue;
            double factor = tab[i * ncols + pivot_col];
            for (int j = 0; j < ncols; j++)
                tab[i * ncols + j] -= factor * tab[pivot_row * ncols + j];
        }
    }

    if (res) {
        if (res->x) hala_optim__zero(res->x, n);
        /* Extract solution: for each column, check if it's a basic variable */
        for (int j = 0; j < n; j++) {
            int basic_row = -1;
            int is_basic = 1;
            for (int i = 0; i < m; i++) {
                if (fabs(tab[i * ncols + j] - 1.0) < 1e-8) {
                    if (basic_row >= 0) { is_basic = 0; break; }
                    basic_row = i;
                } else if (fabs(tab[i * ncols + j]) > 1e-8) {
                    is_basic = 0; break;
                }
            }
            if (is_basic && basic_row >= 0 && res->x)
                res->x[j] = tab[basic_row * ncols + (ncols - 1)];
        }
        res->obj_val = -tab[m * ncols + (ncols - 1)];
        res->iterations = iter;
        res->status = status;
    }
    free(tab);
}

/* ========================================================================== */
/*  TEST SUITE                                                                 */
/* ========================================================================== */

/* Rosenbrock function: f(x,y) = (1-x)^2 + 100*(y-x^2)^2 */
static double test_rosenbrock(const double *x, int n, void *data) {
    (void)n; (void)data;
    double a = 1.0 - x[0];
    double b = x[1] - x[0] * x[0];
    return a * a + 100.0 * b * b;
}

static void test_rosenbrock_grad(const double *x, int n, double *g, void *data) {
    (void)n; (void)data;
    g[0] = -2.0 * (1.0 - x[0]) - 400.0 * x[0] * (x[1] - x[0] * x[0]);
    g[1] = 200.0 * (x[1] - x[0] * x[0]);
}

/* Sphere function: f(x) = sum(x_i^2) */
static double test_sphere(const double *x, int n, void *data) {
    (void)data;
    double s = 0.0;
    for (int i = 0; i < n; i++) s += x[i] * x[i];
    return s;
}

/* Residual for circle fitting: r_i = sqrt((xi-cx)^2+(yi-cy)^2) - R */
typedef struct { double *px; double *py; int np; } circle_data_t;

static void test_circle_resid(const double *params, int n, double *r, int m, void *data) {
    (void)n;
    circle_data_t *cd = (circle_data_t *)data;
    double cx = params[0], cy = params[1], R = params[2];
    for (int i = 0; i < m; i++) {
        double dx = cd->px[i] - cx, dy = cd->py[i] - cy;
        r[i] = sqrt(dx * dx + dy * dy) - R;
    }
}

/* Equality constraint for constrained test: x^2 + y^2 = 1 */
static void test_eq_constr(const double *x, int n, double *c, int nc, void *data) {
    (void)n; (void)nc; (void)data;
    c[0] = x[0] * x[0] + x[1] * x[1] - 1.0;
}

/* Inequality constraint: x + y <= 1 => c(x) = x + y - 1 <= 0 */
static void test_ineq_constr(const double *x, int n, double *c, int nc, void *data) {
    (void)n; (void)nc; (void)data;
    c[0] = x[0] + x[1] - 1.0;
}

static int test_pass(const char *name, int cond) {
    printf("  [%s] %s\n", cond ? "PASS" : "FAIL", name);
    return cond ? 0 : 1;
}

static int hala_optim_adv_run_tests_impl(void) {
    int fails = 0;
    double x0[HALA_OPTIM_MAX_DIM], xres[HALA_OPTIM_MAX_DIM];
    hala_optim_result_t res;
    res.x = xres;

    printf("=== hala_optim_advanced tests ===\n");

    /* 1. Nelder-Mead on Rosenbrock */
    x0[0] = -1.0; x0[1] = 1.0;
    {
        hala_optim_config_t cfg = hala_optim_default_config();
        cfg.max_iter = 5000; cfg.tol = 1e-10; cfg.step_size = 0.5;
        hala_optim_nelder_mead_impl(test_rosenbrock, x0, 2, &cfg, &res);
        fails += test_pass("Nelder-Mead Rosenbrock converges",
                           fabs(res.x[0] - 1.0) < 1e-3 && fabs(res.x[1] - 1.0) < 1e-3);
    }

    /* 2. Conjugate Gradient (FR) on Rosenbrock */
    x0[0] = -1.0; x0[1] = 1.0;
    {
        hala_optim_config_t cfg = hala_optim_default_config();
        cfg.max_iter = 5000; cfg.tol = 1e-10;
        hala_optim_conjugate_gradient(test_rosenbrock, test_rosenbrock_grad,
                                     x0, 2, HALA_CG_FLETCHER_REEVES, &cfg, &res);
        fails += test_pass("CG Fletcher-Reeves Rosenbrock",
                           fabs(res.x[0] - 1.0) < 1e-3 && fabs(res.x[1] - 1.0) < 1e-3);
    }

    /* 3. Conjugate Gradient (PR) on Rosenbrock */
    x0[0] = -1.0; x0[1] = 1.0;
    {
        hala_optim_config_t cfg = hala_optim_default_config();
        cfg.max_iter = 5000; cfg.tol = 1e-10;
        hala_optim_conjugate_gradient(test_rosenbrock, test_rosenbrock_grad,
                                     x0, 2, HALA_CG_POLAK_RIBIERE, &cfg, &res);
        fails += test_pass("CG Polak-Ribiere Rosenbrock",
                           fabs(res.x[0] - 1.0) < 1e-3 && fabs(res.x[1] - 1.0) < 1e-3);
    }

    /* 4. BFGS on Rosenbrock */
    x0[0] = -1.0; x0[1] = 1.0;
    {
        hala_optim_config_t cfg = hala_optim_default_config();
        cfg.max_iter = 2000; cfg.tol = 1e-10;
        hala_optim_bfgs_impl(test_rosenbrock, test_rosenbrock_grad, x0, 2, &cfg, &res);
        fails += test_pass("BFGS Rosenbrock",
                           fabs(res.x[0] - 1.0) < 1e-3 && fabs(res.x[1] - 1.0) < 1e-3);
    }

    /* 5. L-BFGS on Rosenbrock */
    x0[0] = -1.0; x0[1] = 1.0;
    {
        hala_optim_lbfgs_config_t cfg;
        cfg.max_iter = 2000; cfg.tol = 1e-10; cfg.m = 10;
        cfg.verbose = 0; cfg.user_data = NULL;
        hala_optim_lbfgs_impl(test_rosenbrock, test_rosenbrock_grad, x0, 2, &cfg, &res);
        fails += test_pass("L-BFGS Rosenbrock",
                           fabs(res.x[0] - 1.0) < 1e-3 && fabs(res.x[1] - 1.0) < 1e-3);
    }

    /* 6. Trust Region on Sphere */
    x0[0] = 5.0; x0[1] = -3.0;
    {
        hala_optim_tr_config_t cfg;
        cfg.max_iter = 200; cfg.tol = 1e-10;
        cfg.delta0 = 1.0; cfg.delta_max = 100.0;
        cfg.verbose = 0; cfg.user_data = NULL;
        hala_optim_trust_region(test_sphere, NULL, x0, 2, &cfg, &res);
        fails += test_pass("Trust Region Sphere",
                           fabs(res.x[0]) < 1e-3 && fabs(res.x[1]) < 1e-3);
    }

    /* 7. Gradient Descent on Sphere */
    x0[0] = 5.0; x0[1] = -3.0;
    {
        hala_optim_config_t cfg = hala_optim_default_config();
        cfg.max_iter = 5000; cfg.tol = 1e-10;
        hala_optim_gradient_descent(test_sphere, NULL, x0, 2, &cfg, &res);
        fails += test_pass("Gradient Descent Sphere",
                           fabs(res.x[0]) < 1e-3 && fabs(res.x[1]) < 1e-3);
    }

    /* 8. Simulated Annealing on Sphere */
    x0[0] = 5.0; x0[1] = -3.0;
    {
        hala_optim_sa_config_t cfg;
        cfg.max_iter = 200000; cfg.temp_init = 100.0;
        cfg.temp_min = 1e-10; cfg.cooling_rate = 0.99995;
        cfg.step_size = 0.5; cfg.user_data = NULL;
        hala_optim_simulated_annealing_impl(test_sphere, x0, 2, &cfg, &res);
        fails += test_pass("Simulated Annealing Sphere",
                           fabs(res.x[0]) < 0.5 && fabs(res.x[1]) < 0.5);
    }

    /* 9. Differential Evolution on Sphere */
    {
        double lo[] = {-10.0, -10.0}, hi[] = {10.0, 10.0};
        hala_optim_de_config_t cfg;
        cfg.max_iter = 500; cfg.pop_size = 40;
        cfg.F = 0.8; cfg.CR = 0.9;
        cfg.lower = lo; cfg.upper = hi;
        cfg.tol = 1e-12; cfg.user_data = NULL;
        hala_optim_differential_evolution_impl(test_sphere, 2, &cfg, &res);
        fails += test_pass("Differential Evolution Sphere",
                           fabs(res.x[0]) < 0.1 && fabs(res.x[1]) < 0.1);
    }

    /* 10. PSO on Sphere */
    {
        double lo[] = {-10.0, -10.0}, hi[] = {10.0, 10.0};
        hala_optim_pso_config_t cfg;
        cfg.max_iter = 500; cfg.pop_size = 40;
        cfg.w = 0.7; cfg.c1 = 1.5; cfg.c2 = 1.5;
        cfg.lower = lo; cfg.upper = hi;
        cfg.tol = 1e-12; cfg.user_data = NULL;
        hala_optim_pso(test_sphere, 2, &cfg, &res);
        fails += test_pass("PSO Sphere",
                           fabs(res.x[0]) < 0.5 && fabs(res.x[1]) < 0.5);
    }

    /* 11. Levenberg-Marquardt circle fitting */
    {
        /* Points on a circle of radius 2 centered at (1, 1) */
        double px[] = {3.0, 1.0, -1.0, 1.0, 2.414, -0.414, 2.414, -0.414};
        double py[] = {1.0, 3.0, 1.0, -1.0, 2.414, 2.414, -0.414, -0.414};
        circle_data_t cd; cd.px = px; cd.py = py; cd.np = 8;

        x0[0] = 0.0; x0[1] = 0.0; x0[2] = 1.0; /* initial guess */
        hala_optim_ls_config_t cfg;
        cfg.max_iter = 200; cfg.tol = 1e-10;
        cfg.lambda_init = 1e-3; cfg.user_data = &cd;
        hala_optim_levenberg_marquardt_impl(test_circle_resid, NULL, x0, 3, 8, &cfg, &res);
        fails += test_pass("Levenberg-Marquardt circle fit",
                           fabs(res.x[0] - 1.0) < 0.1 && fabs(res.x[1] - 1.0) < 0.1
                           && fabs(res.x[2] - 2.0) < 0.1);
    }

    /* 12. LP Simplex: minimize -x - y s.t. x + y <= 4, x <= 3, y <= 3, x,y >= 0 */
    {
        double c_lp[] = {-1.0, -1.0};
        double A_lp[] = {1.0, 1.0,  1.0, 0.0,  0.0, 1.0};
        double b_lp[] = {4.0, 3.0, 3.0};
        double xlp[2] = {0};
        hala_optim_lp_config_t lp_cfg;
        lp_cfg.max_iter = 100; lp_cfg.tol = 1e-10;
        hala_optim_lp_result_t lp_res;
        lp_res.x = xlp;
        hala_optim_lp_simplex(c_lp, 2, A_lp, b_lp, 3, &lp_cfg, &lp_res);
        fails += test_pass("LP Simplex",
                           lp_res.status == 0 && fabs(lp_res.obj_val - (-4.0)) < 0.1);
    }

    /* 13. Augmented Lagrangian: min x^2+y^2 s.t. x+y=1 */
    x0[0] = 0.0; x0[1] = 0.0;
    {
        hala_optim_constr_config_t cfg;
        cfg.max_iter = 30; cfg.max_inner_iter = 500;
        cfg.tol = 1e-6; cfg.penalty_init = 10.0; cfg.penalty_mult = 10.0;
        cfg.num_eq = 1; cfg.num_ineq = 0; cfg.user_data = NULL;
        /* eq constraint: x+y-1=0 reuse test_ineq_constr which computes x+y-1 */
        hala_optim_augmented_lagrangian(test_sphere, test_ineq_constr, NULL,
                                       x0, 2, &cfg, &res);
        fails += test_pass("Augmented Lagrangian eq constraint",
                           fabs(res.x[0] - 0.5) < 0.1 && fabs(res.x[1] - 0.5) < 0.1);
    }

    /* 14. Penalty Method: min x^2+y^2 s.t. x+y=1 */
    x0[0] = 0.0; x0[1] = 0.0;
    {
        hala_optim_constr_config_t cfg;
        cfg.max_iter = 30; cfg.max_inner_iter = 500;
        cfg.tol = 1e-6; cfg.penalty_init = 10.0; cfg.penalty_mult = 10.0;
        cfg.num_eq = 1; cfg.num_ineq = 0; cfg.user_data = NULL;
        hala_optim_penalty(test_sphere, test_ineq_constr, NULL,
                          x0, 2, &cfg, &res);
        fails += test_pass("Penalty Method eq constraint",
                           fabs(res.x[0] - 0.5) < 0.1 && fabs(res.x[1] - 0.5) < 0.1);
    }

    printf("=== %d test(s) failed ===\n", fails);
    return fails;
}

/* ========================================================================== */
/*  PUBLIC API — matching hala_algorithms.h declarations                        */
/* ========================================================================== */

#include "hala_algorithms.h"

int hala_optim_nelder_mead(HalaObjFunc f, double *x, int n, void *data,
                            double tol, int max_iter) {
    hala_optim_config_t cfg = hala_optim_default_config();
    cfg.tol = tol; cfg.max_iter = max_iter; cfg.user_data = data;
    hala_optim_result_t res;
    hala_optim_nelder_mead_impl((hala_optim_obj_fn)f, x, n, &cfg, &res);
    return res.iterations;
}

int hala_optim_bfgs(HalaObjFunc f, HalaGradFunc g, double *x, int n, void *data,
                     double tol, int max_iter) {
    hala_optim_config_t cfg = hala_optim_default_config();
    cfg.tol = tol; cfg.max_iter = max_iter; cfg.user_data = data;
    hala_optim_result_t res;
    hala_optim_bfgs_impl((hala_optim_obj_fn)f, (hala_optim_grad_fn)g, x, n, &cfg, &res);
    return res.iterations;
}

int hala_optim_lbfgs(HalaObjFunc f, HalaGradFunc g, double *x, int n, void *data,
                      int m, double tol, int max_iter) {
    hala_optim_lbfgs_config_t cfg;
    cfg.max_iter = max_iter; cfg.tol = tol; cfg.m = m;
    hala_optim_result_t res;
    hala_optim_lbfgs_impl((hala_optim_obj_fn)f, (hala_optim_grad_fn)g, x, n, &cfg, &res);
    return res.iterations;
}

int hala_optim_simulated_annealing(HalaObjFunc f, double *x, int n, void *data,
                                    double T0, double alpha, int max_iter) {
    hala_optim_sa_config_t cfg;
    cfg.max_iter = max_iter; cfg.user_data = data;
    cfg.temp_init = T0; cfg.temp_min = 1e-10;
    cfg.cooling_rate = alpha; cfg.step_size = 1.0; cfg.verbose = 0;
    hala_optim_result_t res;
    hala_optim_simulated_annealing_impl((hala_optim_obj_fn)f, x, n, &cfg, &res);
    return res.iterations;
}

int hala_optim_differential_evolution(HalaObjFunc f, double *x, int n, void *data,
                                       const double *lo, const double *hi,
                                       int pop_size, int max_gen) {
    hala_optim_de_config_t cfg;
    cfg.max_iter = max_gen; cfg.user_data = data;
    cfg.pop_size = pop_size; cfg.F = 0.8; cfg.CR = 0.9;
    cfg.lower = (double *)lo; cfg.upper = (double *)hi;
    cfg.tol = 1e-8; cfg.verbose = 0;
    hala_optim_result_t res;
    hala_optim_differential_evolution_impl((hala_optim_obj_fn)f, n, &cfg, &res);
    for (int i = 0; i < n; i++) x[i] = res.x[i];
    return res.iterations;
}

int hala_optim_levenberg_marquardt(void (*residual)(const double *, double *, int, int, void *),
                                    double *x, int n, int m, void *data,
                                    double tol, int max_iter) {
    hala_optim_ls_config_t cfg;
    cfg.tol = tol; cfg.max_iter = max_iter; cfg.user_data = data;
    cfg.lambda_init = 1e-3; cfg.verbose = 0;
    hala_optim_result_t res;
    hala_optim_levenberg_marquardt_impl((hala_optim_resid_fn)residual, NULL, x, n, m, &cfg, &res);
    return res.iterations;
}

void hala_optim_adv_run_tests(void) {
    hala_optim_adv_run_tests_impl();
}
