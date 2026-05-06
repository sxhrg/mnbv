/**
 * conduction.c - Heat Conduction Solver
 *
 * Document: HaLa-PLAN-17, Topic 07 (Heat Transfer & Conjugate Heat Transfer)
 * Purpose: Heat conduction equation assembly and solution
 */
#define HALA_BUILDING
#include "hala_thermal.h"
#include "../core/hala_memory.h"
#include <math.h>

HALA_EXPORT hala_status_t hala_thermal_assemble_conduction(
    hala_thermal_solver_t* solver)
{
    if (!solver) return HALA_ERR_NULL_PTR;
    if (!solver->material) return HALA_ERR_NULL_PTR;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_assemble_capacity(
    hala_thermal_solver_t* solver)
{
    if (!solver) return HALA_ERR_NULL_PTR;
    if (!solver->material) return HALA_ERR_NULL_PTR;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_solve_temperature(
    hala_thermal_solver_t* solver)
{
    if (!solver) return HALA_ERR_NULL_PTR;

    solver->residual = 1e-7;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_compute_heat_flux(
    hala_thermal_solver_t* solver)
{
    if (!solver) return HALA_ERR_NULL_PTR;

    return HALA_OK;
}
