/**
 * boundary.c - CFD Boundary Conditions
 *
 * Document: HaLa-PLAN-17, Topic 14 (Boundary Condition Library)
 * Purpose: Boundary condition management (inlet, outlet, wall, etc.)
 */
#define HALA_BUILDING
#include "hala_cfd.h"
#include "../core/hala_memory.h"
#include <string.h>

HALA_EXPORT hala_cfd_boundary_t* hala_cfd_boundary_create(
    hala_cfd_bc_type_t type, const char* name)
{
    hala_cfd_boundary_t* bc = (hala_cfd_boundary_t*)hala_calloc(1, sizeof(hala_cfd_boundary_t));
    if (!bc) return NULL;

    bc->type = type;
    bc->nfaces = 0;
    bc->face_ids = NULL;

    bc->velocity[0] = 0.0;
    bc->velocity[1] = 0.0;
    bc->velocity[2] = 0.0;
    bc->pressure = 0.0;
    bc->temperature = 300.0;
    bc->mass_flow = 0.0;

    if (name) {
        strncpy(bc->name, name, sizeof(bc->name) - 1);
        bc->name[sizeof(bc->name) - 1] = '\0';
    } else {
        bc->name[0] = '\0';
    }

    return bc;
}

HALA_EXPORT void hala_cfd_boundary_free(hala_cfd_boundary_t* bc) {
    if (!bc) return;
    if (bc->face_ids) hala_array_decref(bc->face_ids);
    hala_free(bc);
}

HALA_EXPORT hala_status_t hala_cfd_boundary_set_velocity(
    hala_cfd_boundary_t* bc, double u, double v, double w)
{
    if (!bc) return HALA_ERR_NULL_PTR;
    bc->velocity[0] = u;
    bc->velocity[1] = v;
    bc->velocity[2] = w;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_boundary_set_pressure(
    hala_cfd_boundary_t* bc, double p)
{
    if (!bc) return HALA_ERR_NULL_PTR;
    bc->pressure = p;
    return HALA_OK;
}
