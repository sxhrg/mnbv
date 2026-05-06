/**
 * boundary.c - Thermal Boundary Conditions
 *
 * Document: HaLa-PLAN-17, Topic 07 (Heat Transfer & Conjugate Heat Transfer)
 * Purpose: Temperature, heat flux, convection, radiation boundary conditions
 */
#define HALA_BUILDING
#include "hala_thermal.h"
#include "../core/hala_memory.h"
#include <string.h>
#include <math.h>

HALA_EXPORT hala_thermal_boundary_t* hala_thermal_boundary_create(
    hala_thermal_bc_type_t type, const char* name)
{
    hala_thermal_boundary_t* bc = (hala_thermal_boundary_t*)hala_calloc(1, sizeof(hala_thermal_boundary_t));
    if (!bc) return NULL;

    bc->type = type;
    bc->nnodes = 0;
    bc->node_ids = NULL;
    bc->temperature = 300.0;
    bc->heat_flux = 0.0;
    bc->convection_coeff = 10.0;
    bc->ambient_temp = 300.0;
    bc->emissivity = 0.9;
    bc->ambient_radiation_temp = 300.0;
    bc->stefan_boltzmann = 5.67e-8;

    if (name) {
        strncpy(bc->name, name, sizeof(bc->name) - 1);
        bc->name[sizeof(bc->name) - 1] = '\0';
    } else {
        bc->name[0] = '\0';
    }

    return bc;
}

HALA_EXPORT void hala_thermal_boundary_free(hala_thermal_boundary_t* bc) {
    if (!bc) return;
    if (bc->node_ids) hala_array_decref(bc->node_ids);
    hala_free(bc);
}

HALA_EXPORT hala_status_t hala_thermal_boundary_set_temperature(
    hala_thermal_boundary_t* bc, double T)
{
    if (!bc) return HALA_ERR_NULL_PTR;
    bc->temperature = T;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_boundary_set_heat_flux(
    hala_thermal_boundary_t* bc, double q)
{
    if (!bc) return HALA_ERR_NULL_PTR;
    bc->heat_flux = q;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_boundary_set_convection(
    hala_thermal_boundary_t* bc, double h, double T_amb)
{
    if (!bc) return HALA_ERR_NULL_PTR;
    if (h < 0.0) return HALA_ERR_INVALID;
    bc->convection_coeff = h;
    bc->ambient_temp = T_amb;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_boundary_set_radiation(
    hala_thermal_boundary_t* bc, double emissivity, double T_amb)
{
    if (!bc) return HALA_ERR_NULL_PTR;
    if (emissivity < 0.0 || emissivity > 1.0) return HALA_ERR_INVALID;
    bc->emissivity = emissivity;
    bc->ambient_radiation_temp = T_amb;
    return HALA_OK;
}
