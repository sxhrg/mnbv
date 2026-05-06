/**
 * coupling.c - Thermal-Structure Coupling
 *
 * Document: HaLa-PLAN-17, Topic 07 (Heat Transfer & Conjugate Heat Transfer)
 * Purpose: Thermal strain and heat generation for coupled analysis
 */
#define HALA_BUILDING
#include "hala_thermal.h"
#include "../core/hala_memory.h"
#include <math.h>

HALA_EXPORT hala_status_t hala_thermal_get_thermal_strain(
    const hala_thermal_field_t* field, double T_ref, double alpha,
    hala_array_t* thermal_strain)
{
    if (!field || !thermal_strain) return HALA_ERR_NULL_PTR;
    if (thermal_strain->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;

    const double* T = (const double*)field->temperature->data;
    double* strain = (double*)thermal_strain->data;
    int64_t nnodes = field->temperature->size;

    if (thermal_strain->size != nnodes * 6) return HALA_ERR_SHAPE;

    for (int64_t i = 0; i < nnodes; i++) {
        double dT = T[i] - T_ref;
        double eps = alpha * dT;

        strain[i * 6 + 0] = eps;
        strain[i * 6 + 1] = eps;
        strain[i * 6 + 2] = eps;
        strain[i * 6 + 3] = 0.0;
        strain[i * 6 + 4] = 0.0;
        strain[i * 6 + 5] = 0.0;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_apply_heat_generation(
    hala_thermal_solver_t* solver, const hala_array_t* heat_source)
{
    if (!solver || !heat_source) return HALA_ERR_NULL_PTR;
    if (heat_source->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;

    if (heat_source->size != solver->field->heat_source->size) {
        return HALA_ERR_SHAPE;
    }

    const double* src = (const double*)heat_source->data;
    double* dst = (double*)solver->field->heat_source->data;
    int64_t n = heat_source->size;

    for (int64_t i = 0; i < n; i++) {
        dst[i] = src[i];
    }

    return HALA_OK;
}
