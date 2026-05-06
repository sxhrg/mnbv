/**
 * hala_nonlinear_optim.h - Nonlinear Programming solver interface
 *
 * Provides SQP, trust-region, BFGS, and augmented Lagrangian methods for:
 *
 *   minimize    f(x)
 *   subject to  c_eq(x) = 0
 *               c_ineq(x) <= 0
 *               lb <= x <= ub
 */
#ifndef HALA_NONLINEAR_OPTIM_H
#define HALA_NONLINEAR_OPTIM_H

#include "hala_optim_base.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef double (*hala_nlp_obj_func_t)(const double* x, int64_t n, void* user_data);
typedef void (*hala_nlp_grad_func_t)(const double* x, int64_t n, double* grad, void* user_data);
typedef void (*hala_nlp_hess_func_t)(const double* x, int64_t n, double* hess, void* user_data);
typedef void (*hala_nlp_eq_cons_func_t)(const double* x, int64_t n, int64_t m_eq, double* c_eq, void* user_data);
typedef void (*hala_nlp_ineq_cons_func_t)(const double* x, int64_t n, int64_t m_ineq, double* c_ineq, void* user_data);
typedef void (*hala_nlp_jac_eq_func_t)(const double* x, int64_t n, int64_t m_eq, double* jac, void* user_data);
typedef void (*hala_nlp_jac_ineq_func_t)(const double* x, int64_t n, int64_t m_ineq, double* jac, void* user_data);

typedef struct {
    int64_t n, m_eq, m_ineq;
    hala_nlp_obj_func_t obj;
    hala_nlp_grad_func_t grad;
    hala_nlp_hess_func_t hess;
    hala_nlp_eq_cons_func_t eq_cons;
    hala_nlp_ineq_cons_func_t ineq_cons;
    hala_nlp_jac_eq_func_t jac_eq;
    hala_nlp_jac_ineq_func_t jac_ineq;
    double* lb;
    double* ub;
    void* user_data;
    const char** var_names;
    const char* problem_name;
    hala_pool_t* _pool;
} hala_nlp_problem_t;

typedef struct {
    hala_optim_status_t status;
    double obj_value;
    double* x;
    double* lambda_eq;
    double* lambda_ineq;
    double* grad;
    int32_t iterations, n_feval, n_geval, n_heval;
    double solve_time;
    double constraint_violation, optimality_error;
    hala_solve_log_t log;
    hala_pool_t* _pool;
} hala_nlp_result_t;

HALA_EXPORT hala_nlp_problem_t* hala_nlp_problem_create(int64_t n, int64_t m_eq, int64_t m_ineq);
HALA_EXPORT void hala_nlp_problem_free(hala_nlp_problem_t* problem);
HALA_EXPORT hala_status_t hala_nlp_problem_validate(const hala_nlp_problem_t* problem);

HALA_EXPORT hala_nlp_result_t hala_nlp_solve_sqp(const hala_nlp_problem_t* problem, const double* x0, const hala_solve_options_t* opts);
HALA_EXPORT hala_nlp_result_t hala_nlp_solve_trust_region(const hala_nlp_problem_t* problem, const double* x0, const hala_solve_options_t* opts);
HALA_EXPORT hala_nlp_result_t hala_nlp_solve_bfgs(const hala_nlp_problem_t* problem, const double* x0, const hala_solve_options_t* opts);
HALA_EXPORT hala_nlp_result_t hala_nlp_solve_lbfgs(const hala_nlp_problem_t* problem, const double* x0, const hala_solve_options_t* opts);
HALA_EXPORT hala_nlp_result_t hala_nlp_solve_augmented_lagrangian(const hala_nlp_problem_t* problem, const double* x0, const hala_solve_options_t* opts);
HALA_EXPORT hala_nlp_result_t hala_nlp_solve(const hala_nlp_problem_t* problem, const double* x0, const hala_solve_options_t* opts);
HALA_EXPORT void hala_nlp_result_free(hala_nlp_result_t* result);

#ifdef __cplusplus
}
#endif

#endif /* HALA_NONLINEAR_OPTIM_H */
