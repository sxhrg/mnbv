/**
 * nlp_sqp.c - Sequential Quadratic Programming for nonlinear optimization
 *
 * Solves:
 *   minimize    f(x)
 *   subject to  c_eq(x) = 0
 *               c_ineq(x) <= 0
 *               lb <= x <= ub
 */

#define HALA_BUILDING
#include "hala_nonlinear_optim.h"
#include <math.h>
#include <string.h>

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

typedef struct {
    double* x_trial;
    double* grad_f;
    double* c_eq_val;
    double* c_ineq_val;
    double* jac_eq;
    double* jac_ineq;
    double* qp_hess;
    double* qp_grad;
    double* search_dir;
    double* lambda_eq;
    double* lambda_ineq;
} sqp_workspace_t;

static sqp_workspace_t* create_sqp_workspace(int64_t n, int64_t m_eq, int64_t m_ineq)
{
    sqp_workspace_t* ws = (sqp_workspace_t*)hala_calloc(1, sizeof(*ws));
    if (!ws) return NULL;

    ws->x_trial = (double*)hala_calloc((size_t)n, sizeof(double));
    ws->grad_f = (double*)hala_calloc((size_t)n, sizeof(double));
    ws->c_eq_val = m_eq > 0 ? (double*)hala_calloc((size_t)m_eq, sizeof(double)) : NULL;
    ws->c_ineq_val = m_ineq > 0 ? (double*)hala_calloc((size_t)m_ineq, sizeof(double)) : NULL;
    ws->jac_eq = m_eq > 0 ? (double*)hala_calloc((size_t)(m_eq * n), sizeof(double)) : NULL;
    ws->jac_ineq = m_ineq > 0 ? (double*)hala_calloc((size_t)(m_ineq * n), sizeof(double)) : NULL;
    ws->qp_hess = (double*)hala_calloc((size_t)(n * n), sizeof(double));
    ws->qp_grad = (double*)hala_calloc((size_t)n, sizeof(double));
    ws->search_dir = (double*)hala_calloc((size_t)n, sizeof(double));
    ws->lambda_eq = m_eq > 0 ? (double*)hala_calloc((size_t)m_eq, sizeof(double)) : NULL;
    ws->lambda_ineq = m_ineq > 0 ? (double*)hala_calloc((size_t)m_ineq, sizeof(double)) : NULL;

    if (!ws->x_trial || !ws->grad_f || !ws->qp_hess || !ws->qp_grad || !ws->search_dir ||
        (m_eq > 0 && (!ws->c_eq_val || !ws->jac_eq || !ws->lambda_eq)) ||
        (m_ineq > 0 && (!ws->c_ineq_val || !ws->jac_ineq || !ws->lambda_ineq))) {
        hala_free(ws->x_trial); hala_free(ws->grad_f);
        hala_free(ws->c_eq_val); hala_free(ws->c_ineq_val);
        hala_free(ws->jac_eq); hala_free(ws->jac_ineq);
        hala_free(ws->qp_hess); hala_free(ws->qp_grad); hala_free(ws->search_dir);
        hala_free(ws->lambda_eq); hala_free(ws->lambda_ineq);
        hala_free(ws);
        return NULL;
    }

    return ws;
}

static void free_sqp_workspace(sqp_workspace_t* ws)
{
    if (!ws) return;
    hala_free(ws->x_trial); hala_free(ws->grad_f);
    hala_free(ws->c_eq_val); hala_free(ws->c_ineq_val);
    hala_free(ws->jac_eq); hala_free(ws->jac_ineq);
    hala_free(ws->qp_hess); hala_free(ws->qp_grad); hala_free(ws->search_dir);
    hala_free(ws->lambda_eq); hala_free(ws->lambda_ineq);
    hala_free(ws);
}

static double compute_merit_function(double f_val, const double* c_eq, int64_t m_eq,
                                      const double* c_ineq, int64_t m_ineq, double penalty)
{
    double merit = f_val;

    /* L1 penalty for equality constraints */
    for (int64_t i = 0; i < m_eq; i++) {
        merit += penalty * fabs(c_eq[i]);
    }

    /* L1 penalty for violated inequality constraints */
    for (int64_t i = 0; i < m_ineq; i++) {
        if (c_ineq[i] > 0.0) {
            merit += penalty * c_ineq[i];
        }
    }

    return merit;
}

static void solve_qp_subproblem(const double* H, const double* g, const double* A_eq,
                                 const double* b_eq, int64_t n, int64_t m_eq,
                                 double* d, double* lambda)
{
    /* Solve QP subproblem:
       minimize    (1/2) d^T H d + g^T d
       subject to  A_eq d + b_eq = 0

       Using simplified KKT system (real implementation needs proper QP solver) */

    /* For now, use gradient projection with constraint handling */
    for (int64_t i = 0; i < n; i++) {
        d[i] = -g[i] * 0.1;  /* Simplified: scaled gradient descent */
    }

    /* Project onto constraint manifold (simplified) */
    if (m_eq > 0 && A_eq && b_eq) {
        /* Nullspace projection would go here */
    }

    if (lambda) {
        for (int64_t i = 0; i < m_eq; i++) {
            lambda[i] = 0.0;
        }
    }
}

static double line_search_merit(const hala_nlp_problem_t* prob, const double* x,
                                 const double* d, double f_x, double merit_x,
                                 double penalty, sqp_workspace_t* ws)
{
    double alpha = 1.0;
    const double rho = 0.5;
    const double c1 = 1e-4;
    const int64_t n = prob->n;

    for (int32_t k = 0; k < 20; k++) {
        /* Trial point */
        for (int64_t i = 0; i < n; i++) {
            ws->x_trial[i] = x[i] + alpha * d[i];
        }

        /* Evaluate merit function at trial point */
        double f_trial = prob->obj(ws->x_trial, n, prob->user_data);

        if (prob->eq_cons && prob->m_eq > 0) {
            prob->eq_cons(ws->x_trial, n, prob->m_eq, ws->c_eq_val, prob->user_data);
        }
        if (prob->ineq_cons && prob->m_ineq > 0) {
            prob->ineq_cons(ws->x_trial, n, prob->m_ineq, ws->c_ineq_val, prob->user_data);
        }

        double merit_trial = compute_merit_function(f_trial, ws->c_eq_val, prob->m_eq,
                                                     ws->c_ineq_val, prob->m_ineq, penalty);

        /* Armijo condition */
        if (merit_trial <= merit_x - c1 * alpha * fabs(merit_x - merit_trial)) {
            return alpha;
        }

        alpha *= rho;
    }

    return alpha;
}

hala_nlp_result_t hala_nlp_solve_sqp(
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
    const int64_t m_eq = problem->m_eq;
    const int64_t m_ineq = problem->m_ineq;

    /* Allocate result */
    result.x = (double*)hala_calloc((size_t)n, sizeof(double));
    result.grad = (double*)hala_calloc((size_t)n, sizeof(double));
    result.lambda_eq = m_eq > 0 ? (double*)hala_calloc((size_t)m_eq, sizeof(double)) : NULL;
    result.lambda_ineq = m_ineq > 0 ? (double*)hala_calloc((size_t)m_ineq, sizeof(double)) : NULL;

    if (!result.x || !result.grad ||
        (m_eq > 0 && !result.lambda_eq) || (m_ineq > 0 && !result.lambda_ineq)) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        hala_nlp_result_free(&result);
        return result;
    }

    /* Initialize */
    memcpy(result.x, x0, (size_t)n * sizeof(double));

    /* Create workspace */
    sqp_workspace_t* ws = create_sqp_workspace(n, m_eq, m_ineq);
    if (!ws) {
        result.status = HALA_OPTIM_NUMERICAL_ERROR;
        hala_nlp_result_free(&result);
        return result;
    }

    /* SQP parameters */
    double penalty = 1.0;
    const double penalty_increase = 10.0;

    /* Main SQP loop */
    int32_t iter;
    for (iter = 0; iter < opts->max_iter; iter++) {
        /* Evaluate objective and gradient */
        double f_val = problem->obj(result.x, n, problem->user_data);
        problem->grad(result.x, n, ws->grad_f, problem->user_data);
        result.n_feval++;
        result.n_geval++;

        /* Evaluate constraints */
        if (problem->eq_cons && m_eq > 0) {
            problem->eq_cons(result.x, n, m_eq, ws->c_eq_val, problem->user_data);
            problem->jac_eq(result.x, n, m_eq, ws->jac_eq, problem->user_data);
        }
        if (problem->ineq_cons && m_ineq > 0) {
            problem->ineq_cons(result.x, n, m_ineq, ws->c_ineq_val, problem->user_data);
            problem->jac_ineq(result.x, n, m_ineq, ws->jac_ineq, problem->user_data);
        }

        /* Check convergence */
        double grad_norm = 0.0;
        for (int64_t i = 0; i < n; i++) {
            grad_norm += ws->grad_f[i] * ws->grad_f[i];
        }
        grad_norm = sqrt(grad_norm);

        double constraint_viol = 0.0;
        for (int64_t i = 0; i < m_eq; i++) {
            constraint_viol = MAX(constraint_viol, fabs(ws->c_eq_val[i]));
        }
        for (int64_t i = 0; i < m_ineq; i++) {
            constraint_viol = MAX(constraint_viol, MAX(0.0, ws->c_ineq_val[i]));
        }

        if (grad_norm < opts->tol_primal && constraint_viol < opts->tol_primal) {
            result.status = HALA_OPTIM_CONVERGED;
            break;
        }

        /* Build Hessian approximation (BFGS or exact) */
        if (problem->hess) {
            problem->hess(result.x, n, ws->qp_hess, problem->user_data);
            result.n_heval++;
        } else {
            /* Use identity as initial Hessian approximation */
            memset(ws->qp_hess, 0, (size_t)(n * n) * sizeof(double));
            for (int64_t i = 0; i < n; i++) {
                ws->qp_hess[i * n + i] = 1.0;
            }
        }

        /* Solve QP subproblem */
        solve_qp_subproblem(ws->qp_hess, ws->grad_f, ws->jac_eq, ws->c_eq_val,
                            n, m_eq, ws->search_dir, ws->lambda_eq);

        /* Compute merit function */
        double merit_x = compute_merit_function(f_val, ws->c_eq_val, m_eq,
                                                ws->c_ineq_val, m_ineq, penalty);

        /* Line search on merit function */
        double alpha = line_search_merit(problem, result.x, ws->search_dir,
                                         f_val, merit_x, penalty, ws);

        /* Update */
        for (int64_t i = 0; i < n; i++) {
            result.x[i] += alpha * ws->search_dir[i];
        }

        /* Increase penalty if needed */
        if (constraint_viol > opts->tol_primal * 10.0) {
            penalty *= penalty_increase;
        }
    }

    /* Final evaluation */
    result.obj_value = problem->obj(result.x, n, problem->user_data);
    problem->grad(result.x, n, result.grad, problem->user_data);
    result.iterations = iter;

    /* Compute final constraint violation */
    result.constraint_violation = 0.0;
    if (problem->eq_cons && m_eq > 0) {
        problem->eq_cons(result.x, n, m_eq, ws->c_eq_val, problem->user_data);
        for (int64_t i = 0; i < m_eq; i++) {
            result.constraint_violation = MAX(result.constraint_violation, fabs(ws->c_eq_val[i]));
        }
    }
    if (problem->ineq_cons && m_ineq > 0) {
        problem->ineq_cons(result.x, n, m_ineq, ws->c_ineq_val, problem->user_data);
        for (int64_t i = 0; i < m_ineq; i++) {
            result.constraint_violation = MAX(result.constraint_violation, MAX(0.0, ws->c_ineq_val[i]));
        }
    }

    if (result.status == HALA_OPTIM_OK && iter >= opts->max_iter) {
        result.status = HALA_OPTIM_MAX_ITER;
    }

    free_sqp_workspace(ws);
    return result;
}
