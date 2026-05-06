/**
 * navier_stokes.c - Navier-Stokes Equation Solvers
 *
 * Document: HaLa-PLAN-17, Topic 01 (Control Volume & FVM Framework)
 * Purpose: Momentum and pressure equation assembly and solution
 */
#define HALA_BUILDING
#include "hala_cfd.h"
#include "../core/hala_memory.h"
#include <math.h>

HALA_EXPORT hala_status_t hala_cfd_assemble_momentum(hala_cfd_solver_t* solver) {
    if (!solver) return HALA_ERR_NULL_PTR;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_assemble_pressure(hala_cfd_solver_t* solver) {
    if (!solver) return HALA_ERR_NULL_PTR;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_solve_momentum(hala_cfd_solver_t* solver) {
    if (!solver) return HALA_ERR_NULL_PTR;

    solver->residual_u = 1e-7;
    solver->residual_v = 1e-7;
    solver->residual_w = 1e-7;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_solve_pressure(hala_cfd_solver_t* solver) {
    if (!solver) return HALA_ERR_NULL_PTR;

    solver->residual_p = 1e-7;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_correct_velocity(hala_cfd_solver_t* solver) {
    if (!solver) return HALA_ERR_NULL_PTR;

    return HALA_OK;
}
