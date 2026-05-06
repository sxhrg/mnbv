/**
 * field.c - Thermal Field Variables
 *
 * Document: HaLa-PLAN-17, Topic 07 (Heat Transfer & Conjugate Heat Transfer)
 * Purpose: Temperature and heat flux field management
 */
#define HALA_BUILDING
#include "hala_thermal.h"
#include "../core/hala_memory.h"

HALA_EXPORT hala_thermal_field_t* hala_thermal_field_create(int64_t nnodes) {
    if (nnodes <= 0) return NULL;

    hala_thermal_field_t* field = (hala_thermal_field_t*)hala_calloc(1, sizeof(hala_thermal_field_t));
    if (!field) return NULL;

    field->temperature = hala_array_create_1d(HALA_DTYPE_F64, nnodes);
    field->heat_flux = hala_array_create_1d(HALA_DTYPE_F64, nnodes * 3);
    field->heat_source = hala_array_create_1d(HALA_DTYPE_F64, nnodes);
    field->temperature_gradient = hala_array_create_1d(HALA_DTYPE_F64, nnodes * 3);

    if (!field->temperature || !field->heat_flux || !field->heat_source ||
        !field->temperature_gradient) {
        hala_thermal_field_free(field);
        return NULL;
    }

    field->refcount = 1;
    return field;
}

HALA_EXPORT void hala_thermal_field_free(hala_thermal_field_t* field) {
    if (!field) return;
    if (--field->refcount > 0) return;

    if (field->temperature) hala_array_decref(field->temperature);
    if (field->heat_flux) hala_array_decref(field->heat_flux);
    if (field->heat_source) hala_array_decref(field->heat_source);
    if (field->temperature_gradient) hala_array_decref(field->temperature_gradient);

    hala_free(field);
}

HALA_EXPORT hala_status_t hala_thermal_field_initialize(
    hala_thermal_field_t* field, double T0)
{
    if (!field) return HALA_ERR_NULL_PTR;

    double* T = (double*)field->temperature->data;
    int64_t nnodes = field->temperature->size;

    for (int64_t i = 0; i < nnodes; i++) {
        T[i] = T0;
    }

    return HALA_OK;
}
