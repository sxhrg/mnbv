/**
 * hala_pde.h - Partial Differential Equation Module
 *
 * Document: HaLa-PLAN-16 (PDE/FEM and Multiphysics)
 * Purpose: PDE classification, boundary conditions, initial conditions,
 *          time integration methods for solving partial differential equations.
 *
 * Upstream: linalg, sparse, numeric
 * Downstream: fem, multiphysics applications
 */
#ifndef HALA_PDE_H
#define HALA_PDE_H

#include "../include/hala_abi.h"
#include "../include/hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* PDE Classification */
typedef enum hala_pde_type_t {
    HALA_PDE_ELLIPTIC = 0,      /* e.g., Laplace, Poisson */
    HALA_PDE_PARABOLIC = 1,     /* e.g., Heat equation */
    HALA_PDE_HYPERBOLIC = 2,    /* e.g., Wave equation */
    HALA_PDE_MIXED = 3          /* Mixed type */
} hala_pde_type_t;

/* Boundary Condition Types */
typedef enum hala_bc_type_t {
    HALA_BC_DIRICHLET = 0,      /* Essential BC: u = g on boundary */
    HALA_BC_NEUMANN = 1,        /* Natural BC: du/dn = g on boundary */
    HALA_BC_ROBIN = 2,          /* Mixed BC: a*u + b*du/dn = g */
    HALA_BC_PERIODIC = 3        /* Periodic BC */
} hala_bc_type_t;

/* Time Integration Schemes */
typedef enum hala_time_scheme_t {
    HALA_TIME_EXPLICIT_EULER = 0,
    HALA_TIME_IMPLICIT_EULER = 1,
    HALA_TIME_CRANK_NICOLSON = 2,
    HALA_TIME_RK4 = 3,
    HALA_TIME_BDF2 = 4
} hala_time_scheme_t;

/* Boundary Condition Descriptor */
typedef struct hala_boundary_condition_t {
    hala_bc_type_t type;
    int32_t boundary_id;
    double* coefficients;       /* For Robin BC: [a, b] */
    hala_array_t* values;       /* Boundary values g(x,t) */
    void* user_data;
} hala_boundary_condition_t;

/* Initial Condition */
typedef struct hala_initial_condition_t {
    hala_array_t* u0;           /* Initial solution */
    hala_array_t* du0_dt;       /* Initial time derivative (for 2nd order) */
} hala_initial_condition_t;

/* PDE Problem Descriptor */
typedef struct hala_pde_problem_t {
    hala_pde_type_t type;
    int32_t spatial_dim;        /* 1D, 2D, or 3D */
    int32_t num_equations;      /* System size */

    /* Coefficients for standard form */
    hala_array_t* diffusion;    /* Diffusion coefficient */
    hala_array_t* convection;   /* Convection coefficient */
    hala_array_t* reaction;     /* Reaction coefficient */
    hala_array_t* source;       /* Source term */

    /* Boundary and initial conditions */
    int32_t num_bc;
    hala_boundary_condition_t* boundary_conditions;
    hala_initial_condition_t* initial_condition;

    /* Time parameters */
    double t_start;
    double t_end;
    double dt;
    hala_time_scheme_t time_scheme;
} hala_pde_problem_t;

/* PDE API Functions */

HALA_EXPORT hala_status_t hala_pde_problem_create(
    hala_pde_type_t type,
    int32_t spatial_dim,
    int32_t num_equations,
    hala_pde_problem_t** problem);

HALA_EXPORT hala_status_t hala_pde_problem_destroy(
    hala_pde_problem_t* problem);

HALA_EXPORT hala_status_t hala_pde_set_coefficients(
    hala_pde_problem_t* problem,
    const hala_array_t* diffusion,
    const hala_array_t* convection,
    const hala_array_t* reaction,
    const hala_array_t* source);

HALA_EXPORT hala_status_t hala_pde_add_boundary_condition(
    hala_pde_problem_t* problem,
    hala_bc_type_t type,
    int32_t boundary_id,
    const hala_array_t* values,
    const double* coefficients);

HALA_EXPORT hala_status_t hala_pde_set_initial_condition(
    hala_pde_problem_t* problem,
    const hala_array_t* u0,
    const hala_array_t* du0_dt);

HALA_EXPORT hala_status_t hala_pde_set_time_parameters(
    hala_pde_problem_t* problem,
    double t_start,
    double t_end,
    double dt,
    hala_time_scheme_t scheme);

HALA_EXPORT hala_status_t hala_pde_validate_problem(
    const hala_pde_problem_t* problem,
    uint32_t* diagnostic_flags);

/* Time Integration */

HALA_EXPORT hala_status_t hala_pde_time_step_explicit(
    const hala_pde_problem_t* problem,
    const hala_array_t* u_current,
    double t_current,
    hala_array_t* u_next);

HALA_EXPORT hala_status_t hala_pde_time_step_implicit(
    const hala_pde_problem_t* problem,
    const hala_array_t* u_current,
    double t_current,
    hala_array_t* u_next);

HALA_EXPORT hala_status_t hala_pde_solve_transient(
    const hala_pde_problem_t* problem,
    hala_array_t** solution_history,
    int32_t* num_steps);

/* Utility Functions */

HALA_EXPORT const char* hala_pde_type_name(hala_pde_type_t type);
HALA_EXPORT const char* hala_bc_type_name(hala_bc_type_t type);
HALA_EXPORT const char* hala_time_scheme_name(hala_time_scheme_t scheme);

#ifdef __cplusplus
}
#endif

#endif /* HALA_PDE_H */
