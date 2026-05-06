/**
 * turbulence.c - Turbulence Models
 *
 * Document: HaLa-PLAN-17, Topic 03 (Laminar & Turbulence Models)
 * Purpose: k-epsilon, k-omega, LES turbulence models
 */
#define HALA_BUILDING
#include "hala_cfd.h"
#include "../core/hala_memory.h"

HALA_EXPORT hala_cfd_turbulence_t* hala_cfd_turbulence_create(
    hala_cfd_turbulence_model_t model)
{
    hala_cfd_turbulence_t* turb = (hala_cfd_turbulence_t*)hala_calloc(1, sizeof(hala_cfd_turbulence_t));
    if (!turb) return NULL;

    turb->model = model;

    switch (model) {
    case HALA_CFD_TURB_K_EPSILON:
        turb->c_mu = 0.09;
        turb->c_epsilon1 = 1.44;
        turb->c_epsilon2 = 1.92;
        turb->sigma_k = 1.0;
        turb->sigma_epsilon = 1.3;
        break;

    case HALA_CFD_TURB_K_OMEGA:
    case HALA_CFD_TURB_K_OMEGA_SST:
        turb->beta_star = 0.09;
        turb->beta = 0.075;
        turb->sigma_omega = 0.5;
        turb->alpha = 5.0 / 9.0;
        break;

    case HALA_CFD_TURB_LES_SMAGORINSKY:
        turb->smagorinsky_cs = 0.17;
        break;

    default:
        break;
    }

    turb->refcount = 1;
    return turb;
}

HALA_EXPORT void hala_cfd_turbulence_free(hala_cfd_turbulence_t* turb) {
    if (!turb) return;
    if (--turb->refcount > 0) return;
    hala_free(turb);
}
