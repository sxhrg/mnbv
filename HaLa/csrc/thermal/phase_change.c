/**
 * phase_change.c - Phase Change Model
 *
 * Document: HaLa-PLAN-17, Topic 07 (Heat Transfer & Conjugate Heat Transfer)
 * Purpose: Melting/solidification phase change modeling
 */
#define HALA_BUILDING
#include "hala_thermal.h"
#include "../core/hala_memory.h"
#include <math.h>

HALA_EXPORT hala_thermal_phase_change_t* hala_thermal_phase_change_create(
    double T_melt, double latent_heat)
{
    hala_thermal_phase_change_t* phase = (hala_thermal_phase_change_t*)hala_calloc(
        1, sizeof(hala_thermal_phase_change_t));
    if (!phase) return NULL;

    phase->melting_temp = T_melt;
    phase->solidus_temp = T_melt - 10.0;
    phase->liquidus_temp = T_melt + 10.0;
    phase->latent_heat = latent_heat;
    phase->phase_fraction = NULL;
    phase->refcount = 1;

    return phase;
}

HALA_EXPORT void hala_thermal_phase_change_free(
    hala_thermal_phase_change_t* phase)
{
    if (!phase) return;
    if (--phase->refcount > 0) return;

    if (phase->phase_fraction) hala_array_decref(phase->phase_fraction);
    hala_free(phase);
}

HALA_EXPORT hala_status_t hala_thermal_apply_phase_change(
    hala_thermal_solver_t* solver, hala_thermal_phase_change_t* phase)
{
    if (!solver || !phase) return HALA_ERR_NULL_PTR;

    return HALA_OK;
}
