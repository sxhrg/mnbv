#ifndef HALA_BVP_H
#define HALA_BVP_H

#include "hala_ode_system.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_BVP_MAX_MSG 256

typedef void (*hala_bvp_bc_fn)(
    const double* ya, const double* yb, double* residual,
    int64_t n, void* ctx);

typedef enum {
    HALA_BVP_SHOOTING       = 0,
    HALA_BVP_MULTI_SHOOTING = 1,
    HALA_BVP_COLLOCATION    = 2
} hala_bvp_method_t;

typedef struct {
    int64_t          n_vars;
    hala_ode_rhs_fn  rhs;
    hala_bvp_bc_fn   bc;
    hala_ode_jac_fn  jac;
    void*            user_ctx;
    double           a;
    double           b;
} hala_bvp_problem_t;

typedef struct {
    hala_bvp_method_t method;
    double            tol;
    int32_t           max_iter;
    int32_t           n_mesh;
    int32_t           max_mesh;
    double            mesh_refine_tol;
    bool              verbose;
} hala_bvp_config_t;

typedef struct {
    double*  x_mesh;
    double*  y_mesh;
    int64_t  n_mesh;
    int64_t  n_vars;
    int32_t  n_iter;
    double   residual_norm;
    bool     converged;
    char     message[HALA_BVP_MAX_MSG];
    double*  iter_residuals;
    int32_t  n_iter_records;
} hala_bvp_result_t;

HALA_EXPORT hala_bvp_problem_t* hala_bvp_problem_create(
    int64_t n_vars, hala_ode_rhs_fn rhs, hala_bvp_bc_fn bc,
    double a, double b, void* user_ctx);

HALA_EXPORT void hala_bvp_problem_destroy(hala_bvp_problem_t* prob);
HALA_EXPORT hala_bvp_config_t hala_bvp_config_default(void);
HALA_EXPORT void hala_bvp_result_destroy(hala_bvp_result_t* res);
HALA_EXPORT hala_bvp_result_t* hala_bvp_solve(
    const hala_bvp_problem_t* prob,
    const hala_bvp_config_t*  cfg,
    const double*             y_guess);

#ifdef __cplusplus
}
#endif

#endif /* HALA_BVP_H */
