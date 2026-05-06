/**
 * nlp_bfgs.c - BFGS and L-BFGS quasi-Newton methods
 */

#define HALA_BUILDING
#include "hala_nonlinear_optim.h"
#include <math.h>
#include <string.h>

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

static double line_search_wolfe(const hala_nlp_problem_t* prob, const double* x,
                                 const double* d, const double* grad, int64_t n,
                                 double f_x, double* x_trial, int32_t* n_feval)
{
    const double c1 = 1e-4;
    const double c2 = 0.9;
    const double rho = 0.5;
    double alpha = 1.0;

    double dg = 0.0;
    for (int64_t i = 0; i < n; i++) {
        dg += d[i] * grad[i];
    }

    if (dg >= 0.0) return 0.0;

    for (int32_t k = 0; k < 30; k++) {
        for (int64_t i = 0; i < n; i++) {
            x_trial[i] = x[i] + alpha * d[i];
        }

        double f_trial = prob->obj(x_trial, n, prob->user_data);
        (*n_feval)++;

        if (f_trial <= f_x + c1 * alpha * dg) {
            return alpha;
        }

        alpha *= rho;
    }

    return alpha;
}

static void bfgs_update(double* H, const double* s, const double* y, int64_t n)
{
    /* BFGS update: H_{k+1} = H_k + ... */
    double sy = 0.0;
    for (int64_t i = 0; i < n; i++) {
        sy += s[i] * y[i];
    }

    if (sy < 1e-10) return;

    double* Hy = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!Hy) return;

    for (int64_t i = 0; i < n; i++) {
        Hy[i] = 0.0;
        for (int64_t j = 0; j < n; j++) {
            Hy[i] += H[i * n + j] * y[j];
        }
    }

    double yHy = 0.0;
    for (int64_t i = 0; i < n; i++) {
        yHy += y[i] * Hy[i];
    }

    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            H[i * n + j] += (s[i] * s[j]) / sy;
            H[i * n + j] -= (Hy[i] * Hy[j]) / yHy;
        }
    }

    hala_free(Hy);
}

hala_nlp_result_t hala_nlp_solve_bfgs(
    const hala_nlp_problem_t*   problem,
    const double*               x0,
    const hala_solve_options_t* opts)
{
    hala_nlp_result_t result = {0};

    if (!problem || !x0 || !opts) {
        result.status = HALA_OPTIM_INVALID_MODEL;
        return result;
    }

    const int64_t n = problem->n;

    result.x = (double*)hala_calloc((size_t)n, sizeof(double));
    result.grad = (double*)hala_calloc((size_t)n, sizeof(double));

    if (!result.x || !result.grad) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        hala_nlp_result_free(&result);
        return result;
    }

    memcpy(result.x, x0, (size_t)n * sizeof(double));

    double* H = (double*)hala_calloc((size_t)(n * n), sizeof(double));
    double* grad_prev = (double*)hala_calloc((size_t)n, sizeof(double));
    double* d = (double*)hala_calloc((size_t)n, sizeof(double));
    double* x_trial = (double*)hala_calloc((size_t)n, sizeof(double));
    double* s = (double*)hala_calloc((size_t)n, sizeof(double));
    double* y = (double*)hala_calloc((size_t)n, sizeof(double));

    if (!H || !grad_prev || !d || !x_trial || !s || !y) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        goto cleanup;
    }

    /* Initialize H to identity */
    for (int64_t i = 0; i < n; i++) {
        H[i * n + i] = 1.0;
    }

    int32_t iter;
    for (iter = 0; iter < opts->max_iter; iter++) {
        double f_val = problem->obj(result.x, n, problem->user_data);
        problem->grad(result.x, n, result.grad, problem->user_data);
        result.n_feval++;
        result.n_geval++;

        double grad_norm = 0.0;
        for (int64_t i = 0; i < n; i++) {
            grad_norm += result.grad[i] * result.grad[i];
        }
        grad_norm = sqrt(grad_norm);

        if (grad_norm < opts->tol_primal) {
            result.status = HALA_OPTIM_CONVERGED;
            break;
        }

        /* Compute search direction: d = -H * grad */
        for (int64_t i = 0; i < n; i++) {
            d[i] = 0.0;
            for (int64_t j = 0; j < n; j++) {
                d[i] -= H[i * n + j] * result.grad[j];
            }
        }

        /* Line search */
        double alpha = line_search_wolfe(problem, result.x, d, result.grad, n,
                                         f_val, x_trial, &result.n_feval);

        if (alpha < 1e-12) {
            result.status = HALA_OPTIM_STALL;
            break;
        }

        /* Compute s and y for BFGS update */
        for (int64_t i = 0; i < n; i++) {
            s[i] = alpha * d[i];
            grad_prev[i] = result.grad[i];
        }

        memcpy(result.x, x_trial, (size_t)n * sizeof(double));

        problem->grad(result.x, n, result.grad, problem->user_data);
        result.n_geval++;

        for (int64_t i = 0; i < n; i++) {
            y[i] = result.grad[i] - grad_prev[i];
        }

        /* BFGS update */
        bfgs_update(H, s, y, n);
    }

    result.obj_value = problem->obj(result.x, n, problem->user_data);
    result.iterations = iter;

    if (result.status == HALA_OPTIM_OK && iter >= opts->max_iter) {
        result.status = HALA_OPTIM_MAX_ITER;
    }

cleanup:
    hala_free(H);
    hala_free(grad_prev);
    hala_free(d);
    hala_free(x_trial);
    hala_free(s);
    hala_free(y);

    return result;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * L-BFGS (Limited-memory BFGS)
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    double** s_history;
    double** y_history;
    double*  rho_history;
    int32_t  m;
    int32_t  count;
    int32_t  head;
} lbfgs_memory_t;

static lbfgs_memory_t* create_lbfgs_memory(int64_t n, int32_t m)
{
    lbfgs_memory_t* mem = (lbfgs_memory_t*)hala_calloc(1, sizeof(*mem));
    if (!mem) return NULL;

    mem->s_history = (double**)hala_calloc((size_t)m, sizeof(double*));
    mem->y_history = (double**)hala_calloc((size_t)m, sizeof(double*));
    mem->rho_history = (double*)hala_calloc((size_t)m, sizeof(double));

    if (!mem->s_history || !mem->y_history || !mem->rho_history) {
        hala_free(mem->s_history);
        hala_free(mem->y_history);
        hala_free(mem->rho_history);
        hala_free(mem);
        return NULL;
    }

    for (int32_t i = 0; i < m; i++) {
        mem->s_history[i] = (double*)hala_calloc((size_t)n, sizeof(double));
        mem->y_history[i] = (double*)hala_calloc((size_t)n, sizeof(double));
        if (!mem->s_history[i] || !mem->y_history[i]) {
            for (int32_t j = 0; j <= i; j++) {
                hala_free(mem->s_history[j]);
                hala_free(mem->y_history[j]);
            }
            hala_free(mem->s_history);
            hala_free(mem->y_history);
            hala_free(mem->rho_history);
            hala_free(mem);
            return NULL;
        }
    }

    mem->m = m;
    mem->count = 0;
    mem->head = 0;
    return mem;
}

static void free_lbfgs_memory(lbfgs_memory_t* mem)
{
    if (!mem) return;
    for (int32_t i = 0; i < mem->m; i++) {
        hala_free(mem->s_history[i]);
        hala_free(mem->y_history[i]);
    }
    hala_free(mem->s_history);
    hala_free(mem->y_history);
    hala_free(mem->rho_history);
    hala_free(mem);
}

static void lbfgs_two_loop(const lbfgs_memory_t* mem, const double* grad, int64_t n, double* d)
{
    double* alpha = (double*)hala_calloc((size_t)mem->m, sizeof(double));
    if (!alpha) {
        for (int64_t i = 0; i < n; i++) d[i] = -grad[i];
        return;
    }

    memcpy(d, grad, (size_t)n * sizeof(double));

    int32_t k = MIN(mem->count, mem->m);

    /* First loop */
    for (int32_t i = k - 1; i >= 0; i--) {
        int32_t idx = (mem->head - 1 - i + mem->m) % mem->m;
        double sdot = 0.0;
        for (int64_t j = 0; j < n; j++) {
            sdot += mem->s_history[idx][j] * d[j];
        }
        alpha[i] = mem->rho_history[idx] * sdot;
        for (int64_t j = 0; j < n; j++) {
            d[j] -= alpha[i] * mem->y_history[idx][j];
        }
    }

    /* Scale by H0 = gamma * I */
    if (k > 0) {
        int32_t idx = (mem->head - 1 + mem->m) % mem->m;
        double sy = 0.0, yy = 0.0;
        for (int64_t j = 0; j < n; j++) {
            sy += mem->s_history[idx][j] * mem->y_history[idx][j];
            yy += mem->y_history[idx][j] * mem->y_history[idx][j];
        }
        double gamma = (yy > 1e-10) ? (sy / yy) : 1.0;
        for (int64_t j = 0; j < n; j++) {
            d[j] *= gamma;
        }
    }

    /* Second loop */
    for (int32_t i = 0; i < k; i++) {
        int32_t idx = (mem->head - k + i + mem->m) % mem->m;
        double ydot = 0.0;
        for (int64_t j = 0; j < n; j++) {
            ydot += mem->y_history[idx][j] * d[j];
        }
        double beta = mem->rho_history[idx] * ydot;
        for (int64_t j = 0; j < n; j++) {
            d[j] += mem->s_history[idx][j] * (alpha[k - 1 - i] - beta);
        }
    }

    for (int64_t i = 0; i < n; i++) {
        d[i] = -d[i];
    }

    hala_free(alpha);
}

hala_nlp_result_t hala_nlp_solve_lbfgs(
    const hala_nlp_problem_t*   problem,
    const double*               x0,
    const hala_solve_options_t* opts)
{
    hala_nlp_result_t result = {0};

    if (!problem || !x0 || !opts) {
        result.status = HALA_OPTIM_INVALID_MODEL;
        return result;
    }

    const int64_t n = problem->n;
    const int32_t m = 10;  /* Memory size */

    result.x = (double*)hala_calloc((size_t)n, sizeof(double));
    result.grad = (double*)hala_calloc((size_t)n, sizeof(double));

    if (!result.x || !result.grad) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        hala_nlp_result_free(&result);
        return result;
    }

    memcpy(result.x, x0, (size_t)n * sizeof(double));

    lbfgs_memory_t* mem = create_lbfgs_memory(n, m);
    double* grad_prev = (double*)hala_calloc((size_t)n, sizeof(double));
    double* d = (double*)hala_calloc((size_t)n, sizeof(double));
    double* x_trial = (double*)hala_calloc((size_t)n, sizeof(double));

    if (!mem || !grad_prev || !d || !x_trial) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        goto cleanup;
    }

    int32_t iter;
    for (iter = 0; iter < opts->max_iter; iter++) {
        double f_val = problem->obj(result.x, n, problem->user_data);
        problem->grad(result.x, n, result.grad, problem->user_data);
        result.n_feval++;
        result.n_geval++;

        double grad_norm = 0.0;
        for (int64_t i = 0; i < n; i++) {
            grad_norm += result.grad[i] * result.grad[i];
        }
        grad_norm = sqrt(grad_norm);

        if (grad_norm < opts->tol_primal) {
            result.status = HALA_OPTIM_CONVERGED;
            break;
        }

        /* Compute search direction using L-BFGS two-loop recursion */
        lbfgs_two_loop(mem, result.grad, n, d);

        /* Line search */
        double alpha = line_search_wolfe(problem, result.x, d, result.grad, n,
                                         f_val, x_trial, &result.n_feval);

        if (alpha < 1e-12) {
            result.status = HALA_OPTIM_STALL;
            break;
        }

        /* Update history */
        memcpy(grad_prev, result.grad, (size_t)n * sizeof(double));

        int32_t idx = mem->head;
        for (int64_t i = 0; i < n; i++) {
            mem->s_history[idx][i] = alpha * d[i];
            result.x[i] += mem->s_history[idx][i];
        }

        problem->grad(result.x, n, result.grad, problem->user_data);
        result.n_geval++;

        double sy = 0.0;
        for (int64_t i = 0; i < n; i++) {
            mem->y_history[idx][i] = result.grad[i] - grad_prev[i];
            sy += mem->s_history[idx][i] * mem->y_history[idx][i];
        }

        if (sy > 1e-10) {
            mem->rho_history[idx] = 1.0 / sy;
            mem->head = (mem->head + 1) % mem->m;
            if (mem->count < mem->m) mem->count++;
        }
    }

    result.obj_value = problem->obj(result.x, n, problem->user_data);
    result.iterations = iter;

    if (result.status == HALA_OPTIM_OK && iter >= opts->max_iter) {
        result.status = HALA_OPTIM_MAX_ITER;
    }

cleanup:
    free_lbfgs_memory(mem);
    hala_free(grad_prev);
    hala_free(d);
    hala_free(x_trial);

    return result;
}
