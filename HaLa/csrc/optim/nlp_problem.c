/**
 * nlp_problem.c - NLP problem lifecycle and solver dispatch
 */

#define HALA_BUILDING
#include "hala_nonlinear_optim.h"
#include <string.h>

/* ═══════════════════════════════════════════════════════════════════════════
 * Problem lifecycle
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_nlp_problem_t* hala_nlp_problem_create(int64_t n, int64_t m_eq, int64_t m_ineq)
{
    if (n <= 0 || m_eq < 0 || m_ineq < 0) return NULL;

    hala_nlp_problem_t* prob = (hala_nlp_problem_t*)hala_calloc(1, sizeof(*prob));
    if (!prob) return NULL;

    prob->n = n;
    prob->m_eq = m_eq;
    prob->m_ineq = m_ineq;

    prob->lb = (double*)hala_calloc((size_t)n, sizeof(double));
    prob->ub = (double*)hala_calloc((size_t)n, sizeof(double));

    if (!prob->lb || !prob->ub) {
        hala_free(prob->lb);
        hala_free(prob->ub);
        hala_free(prob);
        return NULL;
    }

    for (int64_t i = 0; i < n; i++) {
        prob->lb[i] = -INFINITY;
        prob->ub[i] = INFINITY;
    }

    return prob;
}

void hala_nlp_problem_free(hala_nlp_problem_t* problem)
{
    if (!problem) return;

    if (problem->_pool) {
        hala_arena_destroy(problem->_pool);
    } else {
        hala_free(problem->lb);
        hala_free(problem->ub);
    }

    hala_free(problem);
}

hala_status_t hala_nlp_problem_validate(const hala_nlp_problem_t* problem)
{
    if (!problem) return HALA_ERR_INVALID_ARG;
    if (problem->n <= 0) return HALA_ERR_INVALID_ARG;
    if (problem->m_eq < 0 || problem->m_ineq < 0) return HALA_ERR_INVALID_ARG;

    /* Check required callbacks */
    if (!problem->obj || !problem->grad) return HALA_ERR_INVALID_ARG;

    /* Check constraint callbacks */
    if (problem->m_eq > 0 && (!problem->eq_cons || !problem->jac_eq)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (problem->m_ineq > 0 && (!problem->ineq_cons || !problem->jac_ineq)) {
        return HALA_ERR_INVALID_ARG;
    }

    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Main solver interface
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_nlp_result_t hala_nlp_solve(
    const hala_nlp_problem_t*   problem,
    const double*               x0,
    const hala_solve_options_t* opts)
{
    hala_nlp_result_t result = {0};

    /* Validate problem */
    hala_status_t status = hala_nlp_problem_validate(problem);
    if (status != HALA_OK) {
        result.status = HALA_OPTIM_INVALID_MODEL;
        return result;
    }

    if (!x0) {
        result.status = HALA_OPTIM_INVALID_MODEL;
        return result;
    }

    /* Use default options if not provided */
    hala_solve_options_t default_opts;
    if (!opts) {
        default_opts = hala_solve_options_default();
        opts = &default_opts;
    }

    /* Select solver based on options and problem structure */
    hala_solver_type_t solver = opts->solver;
    if (solver == HALA_SOLVER_AUTO) {
        /* Automatic selection */
        if (problem->m_eq == 0 && problem->m_ineq == 0) {
            /* Unconstrained: use L-BFGS for large problems, BFGS for small */
            solver = (problem->n > 100) ? HALA_SOLVER_LBFGS : HALA_SOLVER_BFGS;
        } else {
            /* Constrained: use SQP */
            solver = HALA_SOLVER_SQP;
        }
    }

    /* Dispatch to appropriate solver */
    switch (solver) {
        case HALA_SOLVER_SQP:
            result = hala_nlp_solve_sqp(problem, x0, opts);
            break;

        case HALA_SOLVER_TRUST_REGION:
            result = hala_nlp_solve_trust_region(problem, x0, opts);
            break;

        case HALA_SOLVER_BFGS:
            result = hala_nlp_solve_bfgs(problem, x0, opts);
            break;

        case HALA_SOLVER_LBFGS:
            result = hala_nlp_solve_lbfgs(problem, x0, opts);
            break;

        case HALA_SOLVER_AUGMENTED_LAGRANGIAN:
            result = hala_nlp_solve_augmented_lagrangian(problem, x0, opts);
            break;

        default:
            result.status = HALA_OPTIM_INVALID_MODEL;
            break;
    }

    return result;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Augmented Lagrangian (stub implementation)
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_nlp_result_t hala_nlp_solve_augmented_lagrangian(
    const hala_nlp_problem_t*   problem,
    const double*               x0,
    const hala_solve_options_t* opts)
{
    /* Augmented Lagrangian method combines penalty and Lagrange multipliers
       For now, delegate to SQP as a placeholder */
    return hala_nlp_solve_sqp(problem, x0, opts);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Result management
 * ═══════════════════════════════════════════════════════════════════════════ */

void hala_nlp_result_free(hala_nlp_result_t* result)
{
    if (!result) return;

    if (result->_pool) {
        hala_arena_destroy(result->_pool);
        result->_pool = NULL;
    } else {
        hala_free(result->x);
        hala_free(result->lambda_eq);
        hala_free(result->lambda_ineq);
        hala_free(result->grad);
    }

    hala_solve_log_free(&result->log);

    result->x = NULL;
    result->lambda_eq = NULL;
    result->lambda_ineq = NULL;
    result->grad = NULL;
}
