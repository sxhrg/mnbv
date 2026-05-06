/**
 * radiation.c - Radiation Heat Transfer
 *
 * Document: HaLa-PLAN-17, Topic 09 (Radiation Model)
 * Purpose: Radiative heat transfer and view factor computation
 */
#define HALA_BUILDING
#include "hala_thermal.h"
#include "../core/hala_memory.h"
#include <math.h>

HALA_EXPORT hala_status_t hala_thermal_apply_radiation(
    hala_thermal_solver_t* solver)
{
    if (!solver) return HALA_ERR_NULL_PTR;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_compute_view_factors(
    const hala_cfd_mesh_t* mesh, hala_array_t* view_factors)
{
    if (!mesh || !view_factors) return HALA_ERR_NULL_PTR;

    return HALA_OK;
}
