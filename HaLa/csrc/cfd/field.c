/**
 * field.c - CFD Field Variables
 *
 * Document: HaLa-PLAN-17, Topic 01 (Control Volume & FVM Framework)
 * Purpose: Field variable management (velocity, pressure, temperature, etc.)
 */
#define HALA_BUILDING
#include "hala_cfd.h"
#include "../core/hala_memory.h"
#include <string.h>

HALA_EXPORT hala_cfd_field_t* hala_cfd_field_create(int64_t ncells) {
    if (ncells <= 0) return NULL;

    hala_cfd_field_t* field = (hala_cfd_field_t*)hala_calloc(1, sizeof(hala_cfd_field_t));
    if (!field) return NULL;

    field->velocity = hala_array_create_1d(HALA_DTYPE_F64, ncells * 3);
    field->pressure = hala_array_create_1d(HALA_DTYPE_F64, ncells);
    field->temperature = hala_array_create_1d(HALA_DTYPE_F64, ncells);
    field->density = hala_array_create_1d(HALA_DTYPE_F64, ncells);
    field->viscosity = hala_array_create_1d(HALA_DTYPE_F64, ncells);

    if (!field->velocity || !field->pressure || !field->temperature ||
        !field->density || !field->viscosity) {
        hala_cfd_field_free(field);
        return NULL;
    }

    field->refcount = 1;
    return field;
}

HALA_EXPORT void hala_cfd_field_free(hala_cfd_field_t* field) {
    if (!field) return;
    if (--field->refcount > 0) return;

    if (field->velocity) hala_array_decref(field->velocity);
    if (field->pressure) hala_array_decref(field->pressure);
    if (field->temperature) hala_array_decref(field->temperature);
    if (field->density) hala_array_decref(field->density);
    if (field->viscosity) hala_array_decref(field->viscosity);
    if (field->turbulent_ke) hala_array_decref(field->turbulent_ke);
    if (field->turbulent_epsilon) hala_array_decref(field->turbulent_epsilon);
    if (field->turbulent_omega) hala_array_decref(field->turbulent_omega);

    hala_free(field);
}

HALA_EXPORT hala_status_t hala_cfd_field_initialize(
    hala_cfd_field_t* field, double u0, double v0, double w0, double p0)
{
    if (!field) return HALA_ERR_NULL_PTR;

    int64_t ncells = field->pressure->size;
    double* vel = (double*)field->velocity->data;
    double* p = (double*)field->pressure->data;

    for (int64_t i = 0; i < ncells; i++) {
        vel[i * 3 + 0] = u0;
        vel[i * 3 + 1] = v0;
        vel[i * 3 + 2] = w0;
        p[i] = p0;
    }

    return HALA_OK;
}
