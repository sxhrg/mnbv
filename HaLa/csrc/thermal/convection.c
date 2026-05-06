/**
 * convection.c - Convection Heat Transfer
 *
 * Document: HaLa-PLAN-17, Topic 07 (Heat Transfer & Conjugate Heat Transfer)
 * Purpose: Convective heat transfer coupling with fluid flow
 */
#define HALA_BUILDING
#include "hala_thermal.h"
#include "../core/hala_memory.h"
#include <math.h>

HALA_EXPORT hala_status_t hala_thermal_apply_convection(
    hala_thermal_solver_t* solver, const hala_array_t* velocity)
{
    if (!solver || !velocity) return HALA_ERR_NULL_PTR;
    if (velocity->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;

    return HALA_OK;
}
