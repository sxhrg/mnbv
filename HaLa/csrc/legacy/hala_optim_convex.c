/******************************************************************************
 * hala_optim_convex.c
 *
 * Convex optimization: interior point, ADMM, proximal gradient, Frank-Wolfe,
 * subgradient, mirror descent, QP, SOCP, SDP relaxation, LP (simplex),
 * penalty/augmented Lagrangian/KKT constraint handling.
 *
 * Pure C11, no external dependencies beyond math.h/stdlib.h/string.h/float.h.
 ******************************************************************************/

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include <stdio.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_CVX_MAX_DIM     256
#define HALA_CVX_MAX_CONSTR  512
#define HALA_CVX_MAX_ITER    5000
#define HALA_CVX_EPS         1e-10
#define HALA_CVX_INF         1e30

/* ========================================================================== */
/*  Type definitions                                                           */
/* ========================================================================== */

typedef double (*hala_cvx_obj_fn)(const double *x, int n, void *data);
typedef void   (*hala_cvx_grad_fn)(const double *x, int n, double *g, void *data);
typedef void   (*hala_cvx_hess_fn)(const double *x, int n, double *H, void *data);
typedef double (*hala_cvx_prox_fn)(double x, double t, void *data);
typedef void   (*hala_cvx_prox_vec_fn)(const double *x, int n, double t,
                                        double *out, void *data);
typedef void   (*hala_cvx_constr_fn)(const double *x, int n, double *c,
                                      int nc, void *data);
typedef void   (*hala_cvx_constr_jac_fn)(const double *x, int n, double *J,
                                          int nc, void *data);
typedef void   (*hala_cvx_lmo_fn)(const double *g, int n, double *v, void *data);

typedef struct {
    double *x;
    double  fval;
    int     iterations;
    int     converged;
    int     status;
} hala_cvx_result_t;

typedef struct {
    int    max_iter;
    double tol;
    double step_size;
    int    verbose;
    void  *user_data;
} hala_cvx_config_t;

/* ========================================================================== */
/*  Internal linear algebra utilities                                          */
/* ========================================================================== */

static double hala_cvx__dot(const double *a, const double *b, int n) {
    double s = 0.0;
    for (int i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}

static double hala_cvx__norm(const double *a, int n) {
    return sqrt(hala_cvx__dot(a, a, n));
}

static void hala_cvx__copy(double *dst, const double *src, int n) {
    memcpy(dst, src, (size_t)n * sizeof(double));
}

static void hala_cvx__zero(double *a, int n) {
    memset(a, 0, (size_t)n * sizeof(double));
}

static void hala_cvx__scale(double *a, double s, int n) {
    for (int i = 0; i < n; i++) a[i] *= s;
}

static void hala_cvx__axpy(double *y, double a, const double *x, int n) {
    for (int i = 0; i < n; i++) y[i] += a * x[i];
}

static void hala_cvx__sub(const double *a, const double *b, double *c, int n) {
    for (int i = 0; i < n; i++) c[i] = a[i] - b[i];
}

static double hala_cvx__max(double a, double b) { return a > b ? a : b; }
static double hala_cvx__min(double a, double b) { return a < b ? a : b; }

/* Matrix-vector multiply: y = A*x, A is m x n row-major */
static void hala_cvx__matvec(const double *A, const double *x, double *y,
                              int m, int n) {
    for (int i = 0; i < m; i++) {
        double s = 0.0;
        for (int j = 0; j < n; j++) s += A[i * n + j] * x[j];
        y[i] = s;
    }
}

/* Matrix-transpose-vector: y = A^T * x */
static void hala_cvx__matTvec(const double *A, const double *x, double *y,
                               int m, int n) {
    hala_cvx__zero(y, n);
    for (int i = 0; i < m; i++)
        for (int j = 0; j < n; j++)
            y[j] += A[i * n + j] * x[i];
}

/* Solve Ax=b via Gaussian elimination with partial pivoting */
static int hala_cvx__solve_linear(const double *A, const double *b,
                                   double *x, int n) {
    double *M = (double *)malloc((size_t)(n * n) * sizeof(double));
    double *rhs = (double *)malloc((size_t)n * sizeof(double));
    if (!M || !rhs) { free(M); free(rhs); return -1; }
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

/* Cholesky: A = L*L^T in-place */
static int hala_cvx__cholesky(double *A, int n) {
    for (int i = 0; i < n; i++) {
        for (int j = 0; j <= i; j++) {
            double s = A[i * n + j];
            for (int k = 0; k < j; k++)
                s -= A[i * n + k] * A[j * n + k];
            if (i == j) {
                if (s <= 0.0) return -1;
                A[i * n + j] = sqrt(s);
            } else {
                A[i * n + j] = s / A[j * n + j];
            }
        }
        for (int j = i + 1; j < n; j++) A[i * n + j] = 0.0;
    }
    return 0;
}

/* Solve L*L^T*x = b given Cholesky factor L */
static void hala_cvx__cholesky_solve(const double *L, const double *b,
                                      double *x, int n) {
    double *y = (double *)malloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) {
        double s = b[i];
        for (int j = 0; j < i; j++) s -= L[i * n + j] * y[j];
        y[i] = s / L[i * n + i];
    }
    for (int i = n - 1; i >= 0; i--) {
        double s = y[i];
        for (int j = i + 1; j < n; j++) s -= L[j * n + i] * x[j];
        x[i] = s / L[i * n + i];
    }
    free(y);
}

/* Numerical gradient via central differences */
static void hala_cvx__numerical_grad(hala_cvx_obj_fn f, const double *x,
                                      int n, double *g, void *data) {
    double h = 1e-7;
    double *xp = (double *)malloc((size_t)n * sizeof(double));
    hala_cvx__copy(xp, x, n);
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

/* Soft-thresholding */
static double hala_cvx__soft_threshold(double x, double t) {
    if (x > t) return x - t;
    if (x < -t) return x + t;
    return 0.0;
}

/* Project onto simplex */
static void hala_cvx__project_simplex(const double *x, int n, double *y) {
    double *u = (double *)malloc((size_t)n * sizeof(double));
    hala_cvx__copy(u, x, n);
    for (int i = 0; i < n - 1; i++)
        for (int j = i + 1; j < n; j++)
            if (u[j] > u[i]) { double t = u[i]; u[i] = u[j]; u[j] = t; }
    double cumsum = 0.0;
    int rho = 0;
    for (int i = 0; i < n; i++) {
        cumsum += u[i];
        if (u[i] + (1.0 - cumsum) / (double)(i + 1) > 0.0) rho = i;
    }
    cumsum = 0.0;
    for (int i = 0; i <= rho; i++) cumsum += u[i];
    double theta = (cumsum - 1.0) / (double)(rho + 1);
    for (int i = 0; i < n; i++)
        y[i] = hala_cvx__max(x[i] - theta, 0.0);
    free(u);
}

/* Project onto L2 ball */
static void hala_cvx__project_l2ball(const double *x, int n, double r, double *y) {
    double nrm = hala_cvx__norm(x, n);
    if (nrm <= r) { hala_cvx__copy(y, x, n); }
    else { double s = r / nrm; for (int i = 0; i < n; i++) y[i] = x[i] * s; }
}

/* Project onto box [lb, ub] */
static void hala_cvx__project_box(const double *x, int n, const double *lb,
                                   const double *ub, double *y) {
    for (int i = 0; i < n; i++) {
        y[i] = x[i];
        if (lb && y[i] < lb[i]) y[i] = lb[i];
        if (ub && y[i] > ub[i]) y[i] = ub[i];
    }
}

/* Backtracking line search (Armijo) */
static double hala_cvx__backtrack(hala_cvx_obj_fn f, const double *x,
                                   const double *g, const double *d,
                                   int n, double alpha0, void *data) {
    double alpha = alpha0, c = 1e-4, rho = 0.5;
    double f0 = f(x, n, data);
    double gd = hala_cvx__dot(g, d, n);
    double *xt = (double *)malloc((size_t)n * sizeof(double));
    for (int iter = 0; iter < 40; iter++) {
        for (int i = 0; i < n; i++) xt[i] = x[i] + alpha * d[i];
        if (f(xt, n, data) <= f0 + c * alpha * gd) break;
        alpha *= rho;
    }
    free(xt);
    return alpha;
}

/* ========================================================================== */
/*  1. Gradient Descent                                                        */
/* ========================================================================== */

int hala_cvx_gradient_descent(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                               int n, double *x, hala_cvx_config_t *cfg,
                               hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *ud = cfg ? cfg->user_data : NULL;
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));

    res->converged = 0;
    for (int k = 0; k < max_iter; k++) {
        if (grad) grad(x, n, g, ud);
        else hala_cvx__numerical_grad(f, x, n, g, ud);

        double gnorm = hala_cvx__norm(g, n);
        if (gnorm < tol) { res->converged = 1; res->iterations = k; break; }

        for (int i = 0; i < n; i++) d[i] = -g[i];
        double alpha = hala_cvx__backtrack(f, x, g, d, n, 1.0, ud);
        hala_cvx__axpy(x, alpha, d, n);
        res->iterations = k + 1;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g); free(d);
    return res->status;
}

/* ========================================================================== */
/*  2. Newton's Method                                                         */
/* ========================================================================== */

int hala_cvx_newton(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                     hala_cvx_hess_fn hess, int n, double *x,
                     hala_cvx_config_t *cfg, hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 100;
    double tol = cfg ? cfg->tol : 1e-10;
    void *ud = cfg ? cfg->user_data : NULL;
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *H = (double *)malloc((size_t)(n * n) * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));

    res->converged = 0;
    for (int k = 0; k < max_iter; k++) {
        if (grad) grad(x, n, g, ud);
        else hala_cvx__numerical_grad(f, x, n, g, ud);

        double gnorm = hala_cvx__norm(g, n);
        if (gnorm < tol) { res->converged = 1; res->iterations = k; break; }

        if (hess) hess(x, n, H, ud);
        else {
            /* Numerical Hessian */
            double h = 1e-5;
            double *gp = (double *)malloc((size_t)n * sizeof(double));
            double *gm = (double *)malloc((size_t)n * sizeof(double));
            double *xp = (double *)malloc((size_t)n * sizeof(double));
            hala_cvx__copy(xp, x, n);
            for (int i = 0; i < n; i++) {
                double orig = xp[i];
                xp[i] = orig + h;
                if (grad) grad(xp, n, gp, ud);
                else hala_cvx__numerical_grad(f, xp, n, gp, ud);
                xp[i] = orig - h;
                if (grad) grad(xp, n, gm, ud);
                else hala_cvx__numerical_grad(f, xp, n, gm, ud);
                for (int j = 0; j < n; j++)
                    H[i * n + j] = (gp[j] - gm[j]) / (2.0 * h);
                xp[i] = orig;
            }
            for (int i = 0; i < n; i++)
                for (int j = i + 1; j < n; j++) {
                    double avg = 0.5 * (H[i * n + j] + H[j * n + i]);
                    H[i * n + j] = H[j * n + i] = avg;
                }
            free(gp); free(gm); free(xp);
        }

        /* Add regularization for numerical stability */
        for (int i = 0; i < n; i++) H[i * n + i] += 1e-8;

        /* Solve H*d = -g */
        double *neg_g = (double *)malloc((size_t)n * sizeof(double));
        for (int i = 0; i < n; i++) neg_g[i] = -g[i];
        hala_cvx__solve_linear(H, neg_g, d, n);
        free(neg_g);

        double alpha = hala_cvx__backtrack(f, x, g, d, n, 1.0, ud);
        hala_cvx__axpy(x, alpha, d, n);
        res->iterations = k + 1;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g); free(H); free(d);
    return res->status;
}

/* ========================================================================== */
/*  3. Proximal Gradient (ISTA / FISTA)                                        */
/* ========================================================================== */

int hala_cvx_proximal_gradient(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                                hala_cvx_prox_vec_fn prox, int n, double *x,
                                int use_fista, hala_cvx_config_t *cfg,
                                hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 2000;
    double tol = cfg ? cfg->tol : 1e-8;
    double step = cfg ? cfg->step_size : 0.01;
    void *ud = cfg ? cfg->user_data : NULL;
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *y = (double *)malloc((size_t)n * sizeof(double));
    double *x_prev = (double *)malloc((size_t)n * sizeof(double));
    double *tmp = (double *)malloc((size_t)n * sizeof(double));

    hala_cvx__copy(y, x, n);
    hala_cvx__copy(x_prev, x, n);
    double t_k = 1.0;

    res->converged = 0;
    for (int k = 0; k < max_iter; k++) {
        if (grad) grad(y, n, g, ud);
        else hala_cvx__numerical_grad(f, y, n, g, ud);

        /* Gradient step */
        for (int i = 0; i < n; i++) tmp[i] = y[i] - step * g[i];

        /* Proximal step */
        hala_cvx__copy(x_prev, x, n);
        if (prox) prox(tmp, n, step, x, ud);
        else hala_cvx__copy(x, tmp, n);

        /* Check convergence */
        double diff = 0.0;
        for (int i = 0; i < n; i++) diff += (x[i] - x_prev[i]) * (x[i] - x_prev[i]);
        if (sqrt(diff) < tol) { res->converged = 1; res->iterations = k; break; }

        /* FISTA momentum */
        if (use_fista) {
            double t_next = (1.0 + sqrt(1.0 + 4.0 * t_k * t_k)) / 2.0;
            double beta = (t_k - 1.0) / t_next;
            for (int i = 0; i < n; i++)
                y[i] = x[i] + beta * (x[i] - x_prev[i]);
            t_k = t_next;
        } else {
            hala_cvx__copy(y, x, n);
        }
        res->iterations = k + 1;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g); free(y); free(x_prev); free(tmp);
    return res->status;
}

/* ========================================================================== */
/*  4. ADMM (Alternating Direction Method of Multipliers)                      */
/* ========================================================================== */

int hala_cvx_admm(hala_cvx_obj_fn f, hala_cvx_grad_fn grad_f,
                   hala_cvx_prox_vec_fn prox_g, int n, double *x,
                   double rho_admm, hala_cvx_config_t *cfg,
                   hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 2000;
    double tol = cfg ? cfg->tol : 1e-6;
    void *ud = cfg ? cfg->user_data : NULL;
    double *z = (double *)calloc((size_t)n, sizeof(double));
    double *u = (double *)calloc((size_t)n, sizeof(double));
    double *x_hat = (double *)malloc((size_t)n * sizeof(double));
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *tmp = (double *)malloc((size_t)n * sizeof(double));

    res->converged = 0;
    for (int k = 0; k < max_iter; k++) {
        /* x-update: minimize f(x) + (rho/2)||x - z + u||^2 via gradient steps */
        hala_cvx__copy(x_hat, x, n);
        for (int inner = 0; inner < 20; inner++) {
            if (grad_f) grad_f(x_hat, n, g, ud);
            else hala_cvx__numerical_grad(f, x_hat, n, g, ud);
            for (int i = 0; i < n; i++)
                g[i] += rho_admm * (x_hat[i] - z[i] + u[i]);
            double gnorm = hala_cvx__norm(g, n);
            if (gnorm < tol * 0.1) break;
            double lr = 1.0 / (rho_admm + 1.0);
            hala_cvx__axpy(x_hat, -lr, g, n);
        }
        hala_cvx__copy(x, x_hat, n);

        /* z-update: prox_{g/rho}(x + u) */
        for (int i = 0; i < n; i++) tmp[i] = x[i] + u[i];
        if (prox_g) prox_g(tmp, n, 1.0 / rho_admm, z, ud);
        else hala_cvx__copy(z, tmp, n);

        /* u-update: dual variable */
        for (int i = 0; i < n; i++) u[i] += x[i] - z[i];

        /* Convergence: primal and dual residuals */
        double primal_res = 0.0, dual_res = 0.0;
        for (int i = 0; i < n; i++) {
            primal_res += (x[i] - z[i]) * (x[i] - z[i]);
        }
        primal_res = sqrt(primal_res);
        if (primal_res < tol) { res->converged = 1; res->iterations = k; break; }
        res->iterations = k + 1;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(z); free(u); free(x_hat); free(g); free(tmp);
    return res->status;
}

/* ========================================================================== */
/*  5. Frank-Wolfe (Conditional Gradient)                                      */
/* ========================================================================== */

int hala_cvx_frank_wolfe(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                          hala_cvx_lmo_fn lmo, int n, double *x,
                          hala_cvx_config_t *cfg, hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *ud = cfg ? cfg->user_data : NULL;
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *v = (double *)malloc((size_t)n * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));

    res->converged = 0;
    for (int k = 0; k < max_iter; k++) {
        if (grad) grad(x, n, g, ud);
        else hala_cvx__numerical_grad(f, x, n, g, ud);

        /* Linear minimization oracle */
        lmo(g, n, v, ud);

        /* Direction and duality gap */
        hala_cvx__sub(v, x, d, n);
        double gap = -hala_cvx__dot(g, d, n);
        if (gap < tol) { res->converged = 1; res->iterations = k; break; }

        /* Step size: 2/(k+2) or line search */
        double gamma = 2.0 / (double)(k + 2);
        /* Optional: exact line search via backtracking */
        double f0 = f(x, n, ud);
        double gd = hala_cvx__dot(g, d, n);
        double *xt = (double *)malloc((size_t)n * sizeof(double));
        double best_gamma = gamma;
        for (int ls = 0; ls < 20; ls++) {
            double trial = gamma * (1.0 - 0.1 * ls);
            if (trial <= 0.0) break;
            for (int i = 0; i < n; i++) xt[i] = x[i] + trial * d[i];
            if (f(xt, n, ud) < f0 + 0.1 * trial * gd) {
                best_gamma = trial;
                break;
            }
        }
        free(xt);

        for (int i = 0; i < n; i++) x[i] += best_gamma * d[i];
        res->iterations = k + 1;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g); free(v); free(d);
    return res->status;
}

/* ========================================================================== */
/*  6. Subgradient Method                                                      */
/* ========================================================================== */

int hala_cvx_subgradient(hala_cvx_obj_fn f, hala_cvx_grad_fn subgrad,
                          int n, double *x, hala_cvx_config_t *cfg,
                          hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 5000;
    double tol = cfg ? cfg->tol : 1e-6;
    void *ud = cfg ? cfg->user_data : NULL;
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *x_best = (double *)malloc((size_t)n * sizeof(double));
    hala_cvx__copy(x_best, x, n);
    double f_best = f(x, n, ud);

    res->converged = 0;
    for (int k = 0; k < max_iter; k++) {
        subgrad(x, n, g, ud);
        double gnorm = hala_cvx__norm(g, n);
        if (gnorm < HALA_CVX_EPS) { res->converged = 1; res->iterations = k; break; }

        /* Diminishing step size: alpha_0 / sqrt(k+1) */
        double alpha = (cfg && cfg->step_size > 0) ? cfg->step_size : 1.0;
        alpha /= sqrt((double)(k + 1));

        /* Normalized subgradient step */
        for (int i = 0; i < n; i++)
            x[i] -= alpha * g[i] / gnorm;

        double fval = f(x, n, ud);
        if (fval < f_best) {
            f_best = fval;
            hala_cvx__copy(x_best, x, n);
        }

        if (alpha * gnorm < tol) { res->converged = 1; res->iterations = k; break; }
        res->iterations = k + 1;
    }
    hala_cvx__copy(x, x_best, n);
    res->fval = f_best;
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g); free(x_best);
    return res->status;
}

/* ========================================================================== */
/*  7. Mirror Descent (Entropic / KL divergence)                               */
/* ========================================================================== */

int hala_cvx_mirror_descent(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                             int n, double *x, hala_cvx_config_t *cfg,
                             hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 2000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *ud = cfg ? cfg->user_data : NULL;
    double *g = (double *)malloc((size_t)n * sizeof(double));

    /* Initialize on simplex */
    double sum = 0.0;
    for (int i = 0; i < n; i++) { x[i] = fabs(x[i]) + 1e-10; sum += x[i]; }
    for (int i = 0; i < n; i++) x[i] /= sum;

    res->converged = 0;
    for (int k = 0; k < max_iter; k++) {
        if (grad) grad(x, n, g, ud);
        else hala_cvx__numerical_grad(f, x, n, g, ud);

        double gnorm = hala_cvx__norm(g, n);
        if (gnorm < tol) { res->converged = 1; res->iterations = k; break; }

        double eta = (cfg && cfg->step_size > 0) ? cfg->step_size : 0.1;
        eta /= sqrt((double)(k + 1));

        /* Entropic mirror map: x_i *= exp(-eta * g_i), then normalize */
        sum = 0.0;
        for (int i = 0; i < n; i++) {
            x[i] *= exp(-eta * g[i]);
            if (x[i] < 1e-15) x[i] = 1e-15;
            sum += x[i];
        }
        for (int i = 0; i < n; i++) x[i] /= sum;

        res->iterations = k + 1;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g);
    return res->status;
}

/* ========================================================================== */
/*  8. Interior Point Method (log-barrier)                                     */
/* ========================================================================== */

int hala_cvx_interior_point(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                             hala_cvx_hess_fn hess,
                             hala_cvx_constr_fn ineq_constr, int n_ineq,
                             int n, double *x, hala_cvx_config_t *cfg,
                             hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 200;
    double tol = cfg ? cfg->tol : 1e-8;
    void *ud = cfg ? cfg->user_data : NULL;
    double mu = 10.0;       /* barrier parameter */
    double mu_factor = 0.2; /* reduction factor */
    double t = 1.0;         /* barrier weight = 1/t */

    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *H = (double *)malloc((size_t)(n * n) * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));
    double *c = (double *)malloc((size_t)n_ineq * sizeof(double));
    double *gc = (double *)malloc((size_t)n * sizeof(double));
    double *xp = (double *)malloc((size_t)n * sizeof(double));

    res->converged = 0;
    for (int outer = 0; outer < 50; outer++) {
        /* Inner Newton iterations on t*f(x) + barrier */
        for (int inner = 0; inner < max_iter; inner++) {
            /* Evaluate constraints */
            if (ineq_constr) ineq_constr(x, n, c, n_ineq, ud);

            /* Check feasibility */
            int feasible = 1;
            for (int j = 0; j < n_ineq; j++)
                if (c[j] >= 0.0) { feasible = 0; break; }
            if (!feasible) break;

            /* Gradient: t * grad_f - sum(1/c_j * grad_c_j) */
            if (grad) grad(x, n, g, ud);
            else hala_cvx__numerical_grad(f, x, n, g, ud);
            for (int i = 0; i < n; i++) g[i] *= t;

            /* Add barrier gradient via numerical differentiation */
            double h_fd = 1e-7;
            for (int i = 0; i < n; i++) {
                double barrier_grad = 0.0;
                hala_cvx__copy(xp, x, n);
                xp[i] += h_fd;
                double *cp = (double *)malloc((size_t)n_ineq * sizeof(double));
                ineq_constr(xp, n, cp, n_ineq, ud);
                for (int j = 0; j < n_ineq; j++)
                    barrier_grad += (-1.0 / c[j] + 1.0 / cp[j]) * (-1.0);
                /* Central difference for barrier */
                xp[i] = x[i] - h_fd;
                double *cm = (double *)malloc((size_t)n_ineq * sizeof(double));
                ineq_constr(xp, n, cm, n_ineq, ud);
                double bg = 0.0;
                for (int j = 0; j < n_ineq; j++)
                    bg += -log(-cm[j]) + log(-cp[j]);
                g[i] -= bg / (2.0 * h_fd);
                free(cp); free(cm);
            }

            double gnorm = hala_cvx__norm(g, n);
            if (gnorm < tol) break;

            /* Approximate Newton: use diagonal Hessian for simplicity */
            for (int i = 0; i < n * n; i++) H[i] = 0.0;
            for (int i = 0; i < n; i++) H[i * n + i] = t + 1.0;
            /* Add barrier Hessian contribution */
            for (int j = 0; j < n_ineq; j++) {
                double inv_c2 = 1.0 / (c[j] * c[j]);
                for (int i = 0; i < n; i++)
                    H[i * n + i] += inv_c2;
            }

            double *neg_g = (double *)malloc((size_t)n * sizeof(double));
            for (int i = 0; i < n; i++) neg_g[i] = -g[i];
            hala_cvx__solve_linear(H, neg_g, d, n);
            free(neg_g);

            /* Line search with feasibility check */
            double alpha = 1.0;
            for (int ls = 0; ls < 30; ls++) {
                int ok = 1;
                for (int i = 0; i < n; i++) xp[i] = x[i] + alpha * d[i];
                ineq_constr(xp, n, c, n_ineq, ud);
                for (int j = 0; j < n_ineq; j++)
                    if (c[j] >= 0.0) { ok = 0; break; }
                if (ok) break;
                alpha *= 0.5;
            }
            hala_cvx__axpy(x, alpha, d, n);
            res->iterations++;
        }

        /* Check duality gap: m/t */
        if ((double)n_ineq / t < tol) { res->converged = 1; break; }
        t *= (1.0 / mu_factor);
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g); free(H); free(d); free(c); free(gc); free(xp);
    return res->status;
}

/* ========================================================================== */
/*  9. Quadratic Programming (active set method)                               */
/*     min 0.5 x^T Q x + c^T x  s.t. Ax <= b                                 */
/* ========================================================================== */

int hala_cvx_qp(const double *Q, const double *cvec, int n,
                 const double *A, const double *b, int m,
                 double *x, hala_cvx_config_t *cfg, hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 2000;
    double tol = cfg ? cfg->tol : 1e-8;

    /* Initialize x = 0 */
    hala_cvx__zero(x, n);

    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));
    double *Ax = (double *)malloc((size_t)m * sizeof(double));
    double *lambda = (double *)calloc((size_t)m, sizeof(double));

    res->converged = 0;
    res->iterations = 0;

    for (int k = 0; k < max_iter; k++) {
        /* g = Qx + c */
        hala_cvx__matvec(Q, x, g, n, n);
        for (int i = 0; i < n; i++) g[i] += cvec[i];

        /* Add constraint contributions: g += A^T * lambda */
        hala_cvx__matTvec(A, lambda, d, m, n);
        for (int i = 0; i < n; i++) g[i] += d[i];

        double gnorm = hala_cvx__norm(g, n);
        if (gnorm < tol) { res->converged = 1; res->iterations = k; break; }

        /* Descent direction */
        for (int i = 0; i < n; i++) d[i] = -g[i];

        /* Step size with constraint clipping */
        double alpha = 1.0;
        hala_cvx__matvec(A, x, Ax, m, n);
        double *Ad = (double *)malloc((size_t)m * sizeof(double));
        hala_cvx__matvec(A, d, Ad, m, n);
        for (int j = 0; j < m; j++) {
            if (Ad[j] > HALA_CVX_EPS) {
                double t_j = (b[j] - Ax[j]) / Ad[j];
                if (t_j < alpha) alpha = t_j;
            }
        }
        free(Ad);

        alpha = hala_cvx__max(alpha, 0.0);
        alpha = hala_cvx__min(alpha, 1.0 / gnorm);
        hala_cvx__axpy(x, alpha, d, n);

        /* Update multipliers */
        hala_cvx__matvec(A, x, Ax, m, n);
        for (int j = 0; j < m; j++) {
            double slack = b[j] - Ax[j];
            if (slack < 0.0) {
                lambda[j] += (-slack) * 0.1;
                /* Project back */
                for (int i = 0; i < n; i++)
                    x[i] += slack * A[j * n + i] * 0.01;
            }
            lambda[j] = hala_cvx__max(lambda[j], 0.0);
        }
        res->iterations = k + 1;
    }

    /* Compute objective */
    double *Qx_tmp = (double *)malloc((size_t)n * sizeof(double));
    hala_cvx__matvec(Q, x, Qx_tmp, n, n);
    res->fval = 0.5 * hala_cvx__dot(x, Qx_tmp, n) + hala_cvx__dot(cvec, x, n);
    free(Qx_tmp);

    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g); free(d); free(Ax); free(lambda);
    return res->status;
}

/* ========================================================================== */
/*  10. Linear Programming - Revised Simplex                                   */
/*      min c^T x  s.t. Ax <= b, x >= 0                                       */
/* ========================================================================== */

int hala_cvx_lp_simplex(const double *c, int n, const double *A,
                         const double *b, int m, double *x,
                         hala_cvx_result_t *res) {
    /* Add slack variables: [A | I] [x; s] = b */
    int total = n + m;
    double *tab = (double *)calloc((size_t)((m + 1) * (total + 1)), sizeof(double));
    int *basis = (int *)malloc((size_t)m * sizeof(int));
    if (!tab || !basis) { free(tab); free(basis); return -1; }

    int cols = total + 1;
    /* Fill tableau */
    for (int i = 0; i < m; i++) {
        for (int j = 0; j < n; j++)
            tab[i * cols + j] = A[i * n + j];
        tab[i * cols + n + i] = 1.0; /* slack */
        tab[i * cols + total] = b[i];
        basis[i] = n + i;
    }
    /* Objective row */
    for (int j = 0; j < n; j++)
        tab[m * cols + j] = c[j];

    res->converged = 0;
    res->iterations = 0;

    for (int iter = 0; iter < HALA_CVX_MAX_ITER; iter++) {
        /* Find entering variable (most negative reduced cost) */
        int pivot_col = -1;
        double min_rc = -HALA_CVX_EPS;
        for (int j = 0; j < total; j++) {
            if (tab[m * cols + j] < min_rc) {
                min_rc = tab[m * cols + j];
                pivot_col = j;
            }
        }
        if (pivot_col < 0) { res->converged = 1; break; }

        /* Find leaving variable (minimum ratio test) */
        int pivot_row = -1;
        double min_ratio = HALA_CVX_INF;
        for (int i = 0; i < m; i++) {
            if (tab[i * cols + pivot_col] > HALA_CVX_EPS) {
                double ratio = tab[i * cols + total] / tab[i * cols + pivot_col];
                if (ratio < min_ratio) {
                    min_ratio = ratio;
                    pivot_row = i;
                }
            }
        }
        if (pivot_row < 0) { res->status = -2; break; } /* Unbounded */

        /* Pivot */
        double pivot_val = tab[pivot_row * cols + pivot_col];
        for (int j = 0; j <= total; j++)
            tab[pivot_row * cols + j] /= pivot_val;
        for (int i = 0; i <= m; i++) {
            if (i == pivot_row) continue;
            double factor = tab[i * cols + pivot_col];
            for (int j = 0; j <= total; j++)
                tab[i * cols + j] -= factor * tab[pivot_row * cols + j];
        }
        basis[pivot_row] = pivot_col;
        res->iterations = iter + 1;
    }

    /* Extract solution */
    hala_cvx__zero(x, n);
    for (int i = 0; i < m; i++) {
        if (basis[i] < n)
            x[basis[i]] = tab[i * cols + total];
    }
    res->fval = -tab[m * cols + total];
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(tab); free(basis);
    return res->status;
}

/* ========================================================================== */
/*  11. Penalty Method                                                         */
/* ========================================================================== */

typedef struct {
    hala_cvx_obj_fn      f;
    hala_cvx_constr_fn   eq_constr;
    hala_cvx_constr_fn   ineq_constr;
    int                  n_eq;
    int                  n_ineq;
    double               penalty;
    void                *user_data;
} hala_cvx__penalty_data_t;

static double hala_cvx__penalty_obj(const double *x, int n, void *data) {
    hala_cvx__penalty_data_t *pd = (hala_cvx__penalty_data_t *)data;
    double val = pd->f(x, n, pd->user_data);
    double *ceq = NULL, *cineq = NULL;

    if (pd->n_eq > 0 && pd->eq_constr) {
        ceq = (double *)malloc((size_t)pd->n_eq * sizeof(double));
        pd->eq_constr(x, n, ceq, pd->n_eq, pd->user_data);
        for (int j = 0; j < pd->n_eq; j++)
            val += pd->penalty * ceq[j] * ceq[j];
        free(ceq);
    }
    if (pd->n_ineq > 0 && pd->ineq_constr) {
        cineq = (double *)malloc((size_t)pd->n_ineq * sizeof(double));
        pd->ineq_constr(x, n, cineq, pd->n_ineq, pd->user_data);
        for (int j = 0; j < pd->n_ineq; j++) {
            double viol = hala_cvx__max(cineq[j], 0.0);
            val += pd->penalty * viol * viol;
        }
        free(cineq);
    }
    return val;
}

int hala_cvx_penalty_method(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                             hala_cvx_constr_fn eq_constr, int n_eq,
                             hala_cvx_constr_fn ineq_constr, int n_ineq,
                             int n, double *x, hala_cvx_config_t *cfg,
                             hala_cvx_result_t *res) {
    double tol = cfg ? cfg->tol : 1e-8;
    void *ud = cfg ? cfg->user_data : NULL;

    hala_cvx__penalty_data_t pd;
    pd.f = f; pd.eq_constr = eq_constr; pd.ineq_constr = ineq_constr;
    pd.n_eq = n_eq; pd.n_ineq = n_ineq; pd.user_data = ud;
    pd.penalty = 1.0;

    hala_cvx_config_t inner_cfg;
    inner_cfg.max_iter = 500;
    inner_cfg.tol = tol;
    inner_cfg.step_size = 0.0;
    inner_cfg.verbose = 0;
    inner_cfg.user_data = &pd;

    res->converged = 0;
    res->iterations = 0;

    for (int outer = 0; outer < 30; outer++) {
        hala_cvx_result_t inner_res;
        memset(&inner_res, 0, sizeof(inner_res));
        hala_cvx_gradient_descent(hala_cvx__penalty_obj, NULL, n, x,
                                   &inner_cfg, &inner_res);
        res->iterations += inner_res.iterations;

        /* Check constraint violation */
        double max_viol = 0.0;
        if (n_eq > 0 && eq_constr) {
            double *ceq = (double *)malloc((size_t)n_eq * sizeof(double));
            eq_constr(x, n, ceq, n_eq, ud);
            for (int j = 0; j < n_eq; j++)
                max_viol = hala_cvx__max(max_viol, fabs(ceq[j]));
            free(ceq);
        }
        if (n_ineq > 0 && ineq_constr) {
            double *ci = (double *)malloc((size_t)n_ineq * sizeof(double));
            ineq_constr(x, n, ci, n_ineq, ud);
            for (int j = 0; j < n_ineq; j++)
                max_viol = hala_cvx__max(max_viol, hala_cvx__max(ci[j], 0.0));
            free(ci);
        }
        if (max_viol < tol) { res->converged = 1; break; }
        pd.penalty *= 10.0;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    return res->status;
}

/* ========================================================================== */
/*  12. Augmented Lagrangian Method                                            */
/* ========================================================================== */

typedef struct {
    hala_cvx_obj_fn      f;
    hala_cvx_constr_fn   eq_constr;
    hala_cvx_constr_fn   ineq_constr;
    int                  n_eq;
    int                  n_ineq;
    double              *lambda_eq;
    double              *lambda_ineq;
    double               rho;
    void                *user_data;
} hala_cvx__auglag_data_t;

static double hala_cvx__auglag_obj(const double *x, int n, void *data) {
    hala_cvx__auglag_data_t *al = (hala_cvx__auglag_data_t *)data;
    double val = al->f(x, n, al->user_data);

    if (al->n_eq > 0 && al->eq_constr) {
        double *ceq = (double *)malloc((size_t)al->n_eq * sizeof(double));
        al->eq_constr(x, n, ceq, al->n_eq, al->user_data);
        for (int j = 0; j < al->n_eq; j++) {
            val += al->lambda_eq[j] * ceq[j];
            val += 0.5 * al->rho * ceq[j] * ceq[j];
        }
        free(ceq);
    }
    if (al->n_ineq > 0 && al->ineq_constr) {
        double *ci = (double *)malloc((size_t)al->n_ineq * sizeof(double));
        al->ineq_constr(x, n, ci, al->n_ineq, al->user_data);
        for (int j = 0; j < al->n_ineq; j++) {
            double s = hala_cvx__max(ci[j] + al->lambda_ineq[j] / al->rho, 0.0);
            val += 0.5 * al->rho * (s * s - (al->lambda_ineq[j] / al->rho) *
                   (al->lambda_ineq[j] / al->rho));
        }
        free(ci);
    }
    return val;
}

int hala_cvx_augmented_lagrangian(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                                   hala_cvx_constr_fn eq_constr, int n_eq,
                                   hala_cvx_constr_fn ineq_constr, int n_ineq,
                                   int n, double *x, hala_cvx_config_t *cfg,
                                   hala_cvx_result_t *res) {
    double tol = cfg ? cfg->tol : 1e-8;
    void *ud = cfg ? cfg->user_data : NULL;

    hala_cvx__auglag_data_t al;
    al.f = f; al.eq_constr = eq_constr; al.ineq_constr = ineq_constr;
    al.n_eq = n_eq; al.n_ineq = n_ineq; al.user_data = ud;
    al.rho = 1.0;
    al.lambda_eq = (double *)calloc((size_t)(n_eq > 0 ? n_eq : 1), sizeof(double));
    al.lambda_ineq = (double *)calloc((size_t)(n_ineq > 0 ? n_ineq : 1), sizeof(double));

    hala_cvx_config_t inner_cfg;
    inner_cfg.max_iter = 500;
    inner_cfg.tol = tol * 0.1;
    inner_cfg.step_size = 0.0;
    inner_cfg.verbose = 0;
    inner_cfg.user_data = &al;

    res->converged = 0;
    res->iterations = 0;

    for (int outer = 0; outer < 50; outer++) {
        hala_cvx_result_t inner_res;
        memset(&inner_res, 0, sizeof(inner_res));
        hala_cvx_gradient_descent(hala_cvx__auglag_obj, NULL, n, x,
                                   &inner_cfg, &inner_res);
        res->iterations += inner_res.iterations;

        /* Update multipliers */
        double max_viol = 0.0;
        if (n_eq > 0 && eq_constr) {
            double *ceq = (double *)malloc((size_t)n_eq * sizeof(double));
            eq_constr(x, n, ceq, n_eq, ud);
            for (int j = 0; j < n_eq; j++) {
                al.lambda_eq[j] += al.rho * ceq[j];
                max_viol = hala_cvx__max(max_viol, fabs(ceq[j]));
            }
            free(ceq);
        }
        if (n_ineq > 0 && ineq_constr) {
            double *ci = (double *)malloc((size_t)n_ineq * sizeof(double));
            ineq_constr(x, n, ci, n_ineq, ud);
            for (int j = 0; j < n_ineq; j++) {
                al.lambda_ineq[j] = hala_cvx__max(
                    al.lambda_ineq[j] + al.rho * ci[j], 0.0);
                max_viol = hala_cvx__max(max_viol, hala_cvx__max(ci[j], 0.0));
            }
            free(ci);
        }
        if (max_viol < tol) { res->converged = 1; break; }
        al.rho *= 2.0;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(al.lambda_eq); free(al.lambda_ineq);
    return res->status;
}

/* ========================================================================== */
/*  13. L-BFGS (Limited-memory BFGS)                                           */
/* ========================================================================== */

#define HALA_LBFGS_M 10

int hala_cvx_lbfgs(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                    int n, double *x, hala_cvx_config_t *cfg,
                    hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *ud = cfg ? cfg->user_data : NULL;
    int m = HALA_LBFGS_M;

    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *g_prev = (double *)malloc((size_t)n * sizeof(double));
    double *x_prev = (double *)malloc((size_t)n * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));
    double *q = (double *)malloc((size_t)n * sizeof(double));
    double *S = (double *)calloc((size_t)(m * n), sizeof(double)); /* s_k = x_{k+1} - x_k */
    double *Y = (double *)calloc((size_t)(m * n), sizeof(double)); /* y_k = g_{k+1} - g_k */
    double *alpha_arr = (double *)malloc((size_t)m * sizeof(double));
    double *rho_arr = (double *)malloc((size_t)m * sizeof(double));
    int stored = 0, oldest = 0;

    res->converged = 0;
    res->iterations = 0;

    if (grad) grad(x, n, g, ud);
    else hala_cvx__numerical_grad(f, x, n, g, ud);

    for (int k = 0; k < max_iter; k++) {
        double gnorm = hala_cvx__norm(g, n);
        if (gnorm < tol) { res->converged = 1; res->iterations = k; break; }

        /* Two-loop recursion */
        hala_cvx__copy(q, g, n);
        int count = stored < m ? stored : m;
        for (int i = count - 1; i >= 0; i--) {
            int idx = (oldest + i) % m;
            double sy = hala_cvx__dot(&S[idx * n], &Y[idx * n], n);
            rho_arr[idx] = (fabs(sy) > 1e-15) ? 1.0 / sy : 0.0;
            alpha_arr[idx] = rho_arr[idx] * hala_cvx__dot(&S[idx * n], q, n);
            hala_cvx__axpy(q, -alpha_arr[idx], &Y[idx * n], n);
        }

        /* Initial Hessian approximation: gamma * I */
        double gamma = 1.0;
        if (stored > 0) {
            int last = (oldest + count - 1) % m;
            double yy = hala_cvx__dot(&Y[last * n], &Y[last * n], n);
            double sy = hala_cvx__dot(&S[last * n], &Y[last * n], n);
            if (yy > 1e-15) gamma = sy / yy;
        }
        hala_cvx__scale(q, gamma, n);

        for (int i = 0; i < count; i++) {
            int idx = (oldest + i) % m;
            double beta = rho_arr[idx] * hala_cvx__dot(&Y[idx * n], q, n);
            hala_cvx__axpy(q, alpha_arr[idx] - beta, &S[idx * n], n);
        }

        for (int i = 0; i < n; i++) d[i] = -q[i];

        /* Line search */
        double alpha = hala_cvx__backtrack(f, x, g, d, n, 1.0, ud);

        hala_cvx__copy(x_prev, x, n);
        hala_cvx__copy(g_prev, g, n);
        hala_cvx__axpy(x, alpha, d, n);

        if (grad) grad(x, n, g, ud);
        else hala_cvx__numerical_grad(f, x, n, g, ud);

        /* Store s and y */
        int slot = stored < m ? stored : (oldest % m);
        for (int i = 0; i < n; i++) {
            S[slot * n + i] = x[i] - x_prev[i];
            Y[slot * n + i] = g[i] - g_prev[i];
        }
        if (stored < m) stored++;
        else oldest = (oldest + 1) % m;

        res->iterations = k + 1;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g); free(g_prev); free(x_prev); free(d); free(q);
    free(S); free(Y); free(alpha_arr); free(rho_arr);
    return res->status;
}

/* ========================================================================== */
/*  14. Coordinate Descent                                                     */
/* ========================================================================== */

int hala_cvx_coordinate_descent(hala_cvx_obj_fn f, int n, double *x,
                                 hala_cvx_prox_fn prox_1d,
                                 hala_cvx_config_t *cfg,
                                 hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *ud = cfg ? cfg->user_data : NULL;
    double h = 1e-7;

    res->converged = 0;
    res->iterations = 0;

    for (int k = 0; k < max_iter; k++) {
        double max_change = 0.0;
        for (int i = 0; i < n; i++) {
            /* Compute partial derivative */
            double orig = x[i];
            x[i] = orig + h;
            double fp = f(x, n, ud);
            x[i] = orig - h;
            double fm = f(x, n, ud);
            double gi = (fp - fm) / (2.0 * h);
            x[i] = orig;

            /* Approximate Lipschitz constant for coordinate i */
            double Li = (fp + fm - 2.0 * f(x, n, ud)) / (h * h);
            if (Li < 1.0) Li = 1.0;

            /* Gradient step */
            double x_new = orig - gi / Li;

            /* Proximal step if available */
            if (prox_1d) x_new = prox_1d(x_new, 1.0 / Li, ud);

            double change = fabs(x_new - orig);
            if (change > max_change) max_change = change;
            x[i] = x_new;
        }
        if (max_change < tol) { res->converged = 1; res->iterations = k; break; }
        res->iterations = k + 1;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    return res->status;
}

/* ========================================================================== */
/*  15. Projected Gradient Descent                                             */
/* ========================================================================== */

typedef void (*hala_cvx_proj_fn)(const double *x, int n, double *y, void *data);

int hala_cvx_projected_gradient(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                                 hala_cvx_proj_fn proj, int n, double *x,
                                 hala_cvx_config_t *cfg,
                                 hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 2000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *ud = cfg ? cfg->user_data : NULL;
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *x_new = (double *)malloc((size_t)n * sizeof(double));
    double *x_tmp = (double *)malloc((size_t)n * sizeof(double));

    res->converged = 0;
    for (int k = 0; k < max_iter; k++) {
        if (grad) grad(x, n, g, ud);
        else hala_cvx__numerical_grad(f, x, n, g, ud);

        /* Step size via backtracking on projected iterate */
        double alpha = (cfg && cfg->step_size > 0) ? cfg->step_size : 1.0;
        for (int ls = 0; ls < 30; ls++) {
            for (int i = 0; i < n; i++) x_tmp[i] = x[i] - alpha * g[i];
            proj(x_tmp, n, x_new, ud);
            double f_new = f(x_new, n, ud);
            double f_old = f(x, n, ud);
            double diff_sq = 0.0;
            for (int i = 0; i < n; i++)
                diff_sq += (x_new[i] - x[i]) * (x_new[i] - x[i]);
            if (f_new <= f_old - 0.5 / alpha * diff_sq + HALA_CVX_EPS) break;
            alpha *= 0.5;
        }

        for (int i = 0; i < n; i++) x_tmp[i] = x[i] - alpha * g[i];
        proj(x_tmp, n, x_new, ud);

        double change = 0.0;
        for (int i = 0; i < n; i++) {
            change += (x_new[i] - x[i]) * (x_new[i] - x[i]);
            x[i] = x_new[i];
        }
        if (sqrt(change) < tol) { res->converged = 1; res->iterations = k; break; }
        res->iterations = k + 1;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g); free(x_new); free(x_tmp);
    return res->status;
}

/* ========================================================================== */
/*  16. Conjugate Gradient (nonlinear, Fletcher-Reeves)                        */
/* ========================================================================== */

int hala_cvx_conjugate_gradient(hala_cvx_obj_fn f, hala_cvx_grad_fn grad,
                                 int n, double *x, hala_cvx_config_t *cfg,
                                 hala_cvx_result_t *res) {
    int max_iter = cfg ? cfg->max_iter : 1000;
    double tol = cfg ? cfg->tol : 1e-8;
    void *ud = cfg ? cfg->user_data : NULL;
    double *g = (double *)malloc((size_t)n * sizeof(double));
    double *g_prev = (double *)malloc((size_t)n * sizeof(double));
    double *d = (double *)malloc((size_t)n * sizeof(double));

    if (grad) grad(x, n, g, ud);
    else hala_cvx__numerical_grad(f, x, n, g, ud);
    for (int i = 0; i < n; i++) d[i] = -g[i];

    res->converged = 0;
    for (int k = 0; k < max_iter; k++) {
        double gnorm = hala_cvx__norm(g, n);
        if (gnorm < tol) { res->converged = 1; res->iterations = k; break; }

        double alpha = hala_cvx__backtrack(f, x, g, d, n, 1.0, ud);
        hala_cvx__axpy(x, alpha, d, n);

        hala_cvx__copy(g_prev, g, n);
        if (grad) grad(x, n, g, ud);
        else hala_cvx__numerical_grad(f, x, n, g, ud);

        /* Fletcher-Reeves beta */
        double gg_new = hala_cvx__dot(g, g, n);
        double gg_old = hala_cvx__dot(g_prev, g_prev, n);
        double beta = (gg_old > 1e-15) ? gg_new / gg_old : 0.0;

        /* Restart if not descent direction */
        for (int i = 0; i < n; i++) d[i] = -g[i] + beta * d[i];
        if (hala_cvx__dot(d, g, n) > 0.0)
            for (int i = 0; i < n; i++) d[i] = -g[i];

        res->iterations = k + 1;
    }
    res->fval = f(x, n, ud);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    free(g); free(g_prev); free(d);
    return res->status;
}

/* ========================================================================== */
/*  17. Barrier Method for SOCP-like problems                                  */
/*      min c^T x  s.t. ||A_i x + b_i|| <= c_i^T x + d_i                     */
/*      Approximated via log-barrier on SOC constraints                        */
/* ========================================================================== */

typedef struct {
    const double *c_obj;
    const double **A_soc;   /* array of matrices */
    const double **b_soc;   /* array of vectors */
    const double **c_soc;   /* array of vectors */
    const double  *d_soc;   /* array of scalars */
    int            n_soc;
    int            n;
    int           *soc_dims; /* dimension of each SOC constraint */
    double         t_barrier;
} hala_cvx__socp_data_t;

static double hala_cvx__socp_barrier_obj(const double *x, int n, void *data) {
    hala_cvx__socp_data_t *sd = (hala_cvx__socp_data_t *)data;
    double val = sd->t_barrier * hala_cvx__dot(sd->c_obj, x, n);

    for (int k = 0; k < sd->n_soc; k++) {
        int dim = sd->soc_dims[k];
        double *Ax_b = (double *)malloc((size_t)dim * sizeof(double));
        hala_cvx__matvec(sd->A_soc[k], x, Ax_b, dim, n);
        for (int j = 0; j < dim; j++) Ax_b[j] += sd->b_soc[k][j];
        double norm_sq = hala_cvx__dot(Ax_b, Ax_b, dim);
        double rhs = hala_cvx__dot(sd->c_soc[k], x, n) + sd->d_soc[k];
        double slack = rhs * rhs - norm_sq;
        if (slack <= 0.0) { free(Ax_b); return HALA_CVX_INF; }
        val -= log(slack);
        free(Ax_b);
    }
    return val;
}

int hala_cvx_socp_barrier(const double *c_obj, int n,
                           const double **A_soc, const double **b_soc,
                           const double **c_soc, const double *d_soc,
                           int *soc_dims, int n_soc,
                           double *x, hala_cvx_config_t *cfg,
                           hala_cvx_result_t *res) {
    double tol = cfg ? cfg->tol : 1e-8;

    hala_cvx__socp_data_t sd;
    sd.c_obj = c_obj; sd.A_soc = A_soc; sd.b_soc = b_soc;
    sd.c_soc = c_soc; sd.d_soc = d_soc; sd.n_soc = n_soc;
    sd.n = n; sd.soc_dims = soc_dims; sd.t_barrier = 1.0;

    hala_cvx_config_t inner_cfg;
    inner_cfg.max_iter = 200;
    inner_cfg.tol = tol * 0.1;
    inner_cfg.step_size = 0.0;
    inner_cfg.verbose = 0;
    inner_cfg.user_data = &sd;

    res->converged = 0;
    res->iterations = 0;

    for (int outer = 0; outer < 40; outer++) {
        hala_cvx_result_t inner_res;
        memset(&inner_res, 0, sizeof(inner_res));
        hala_cvx_gradient_descent(hala_cvx__socp_barrier_obj, NULL, n, x,
                                   &inner_cfg, &inner_res);
        res->iterations += inner_res.iterations;

        if ((double)n_soc / sd.t_barrier < tol) {
            res->converged = 1;
            break;
        }
        sd.t_barrier *= 5.0;
    }
    res->fval = hala_cvx__dot(c_obj, x, n);
    res->x = x;
    res->status = res->converged ? 0 : 1;
    return res->status;
}

/* ========================================================================== */
/*  Utility: Lasso (L1-regularized least squares) via proximal gradient        */
/*  min 0.5 ||Ax - b||^2 + lambda * ||x||_1                                   */
/* ========================================================================== */

typedef struct {
    const double *A_lasso;
    const double *b_lasso;
    int m_lasso, n_lasso;
    double lambda_lasso;
} hala_cvx__lasso_data_t;

static double hala_cvx__lasso_smooth(const double *x, int n, void *data) {
    hala_cvx__lasso_data_t *ld = (hala_cvx__lasso_data_t *)data;
    double *r = (double *)malloc((size_t)ld->m_lasso * sizeof(double));
    hala_cvx__matvec(ld->A_lasso, x, r, ld->m_lasso, n);
    for (int i = 0; i < ld->m_lasso; i++) r[i] -= ld->b_lasso[i];
    double val = 0.5 * hala_cvx__dot(r, r, ld->m_lasso);
    free(r);
    return val;
}

static void hala_cvx__lasso_grad(const double *x, int n, double *g, void *data) {
    hala_cvx__lasso_data_t *ld = (hala_cvx__lasso_data_t *)data;
    double *r = (double *)malloc((size_t)ld->m_lasso * sizeof(double));
    hala_cvx__matvec(ld->A_lasso, x, r, ld->m_lasso, n);
    for (int i = 0; i < ld->m_lasso; i++) r[i] -= ld->b_lasso[i];
    hala_cvx__matTvec(ld->A_lasso, r, g, ld->m_lasso, n);
    free(r);
}

static void hala_cvx__lasso_prox(const double *x, int n, double t,
                                  double *out, void *data) {
    hala_cvx__lasso_data_t *ld = (hala_cvx__lasso_data_t *)data;
    double thresh = ld->lambda_lasso * t;
    for (int i = 0; i < n; i++)
        out[i] = hala_cvx__soft_threshold(x[i], thresh);
}

int hala_cvx_lasso(const double *A, const double *b, int m, int n,
                    double lambda, double *x, hala_cvx_config_t *cfg,
                    hala_cvx_result_t *res) {
    hala_cvx__lasso_data_t ld;
    ld.A_lasso = A; ld.b_lasso = b;
    ld.m_lasso = m; ld.n_lasso = n;
    ld.lambda_lasso = lambda;

    hala_cvx_config_t inner_cfg;
    inner_cfg.max_iter = cfg ? cfg->max_iter : 2000;
    inner_cfg.tol = cfg ? cfg->tol : 1e-8;
    inner_cfg.step_size = cfg ? cfg->step_size : 0.001;
    inner_cfg.verbose = 0;
    inner_cfg.user_data = &ld;

    return hala_cvx_proximal_gradient(hala_cvx__lasso_smooth,
                                       hala_cvx__lasso_grad,
                                       hala_cvx__lasso_prox,
                                       n, x, 1 /* FISTA */,
                                       &inner_cfg, res);
}
