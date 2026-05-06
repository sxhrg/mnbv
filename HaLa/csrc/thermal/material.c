/**
 * material.c - Thermal Material Properties
 *
 * Document: HaLa-PLAN-17, Topic 07 (Heat Transfer & Conjugate Heat Transfer)
 * Purpose: Material property management for thermal analysis
 */
#define HALA_BUILDING
#include "hala_thermal.h"
#include "../core/hala_memory.h"
#include <string.h>

HALA_EXPORT hala_thermal_material_t* hala_thermal_material_create(
    hala_thermal_material_type_t type)
{
    hala_thermal_material_t* mat = (hala_thermal_material_t*)hala_calloc(1, sizeof(hala_thermal_material_t));
    if (!mat) return NULL;

    mat->type = type;
    mat->conductivity = 1.0;
    mat->conductivity_x = 1.0;
    mat->conductivity_y = 1.0;
    mat->conductivity_z = 1.0;
    mat->density = 1000.0;
    mat->specific_heat = 1000.0;
    mat->emissivity = 0.9;
    mat->absorptivity = 0.9;
    mat->temperature_dependent = 0;
    mat->temp_table = NULL;
    mat->conductivity_table = NULL;
    mat->refcount = 1;

    return mat;
}

HALA_EXPORT void hala_thermal_material_free(hala_thermal_material_t* mat) {
    if (!mat) return;
    if (--mat->refcount > 0) return;

    if (mat->temp_table) hala_array_decref(mat->temp_table);
    if (mat->conductivity_table) hala_array_decref(mat->conductivity_table);

    hala_free(mat);
}

HALA_EXPORT hala_status_t hala_thermal_material_set_conductivity(
    hala_thermal_material_t* mat, double k)
{
    if (!mat) return HALA_ERR_NULL_PTR;
    if (k <= 0.0) return HALA_ERR_INVALID;

    mat->conductivity = k;
    if (mat->type == HALA_THERMAL_MATERIAL_ISOTROPIC) {
        mat->conductivity_x = k;
        mat->conductivity_y = k;
        mat->conductivity_z = k;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_material_set_properties(
    hala_thermal_material_t* mat, double rho, double cp)
{
    if (!mat) return HALA_ERR_NULL_PTR;
    if (rho <= 0.0 || cp <= 0.0) return HALA_ERR_INVALID;

    mat->density = rho;
    mat->specific_heat = cp;

    return HALA_OK;
}
