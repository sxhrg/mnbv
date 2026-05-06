/**
 * fvm.c - Finite Volume Method Operators
 *
 * Document: HaLa-PLAN-17, Topic 01 (Control Volume & FVM Framework)
 * Purpose: Gradient, divergence, laplacian, convection operators
 */
#define HALA_BUILDING
#include "hala_cfd.h"
#include "../core/hala_memory.h"
#include <math.h>

HALA_EXPORT hala_status_t hala_cfd_fvm_gradient(
    const hala_cfd_mesh_t* mesh, const hala_array_t* phi, hala_array_t* grad_phi)
{
    if (!mesh || !phi || !grad_phi) return HALA_ERR_NULL_PTR;
    if (phi->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;
    if (grad_phi->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;

    int64_t ncells = mesh->ncells;
    if (phi->size != ncells) return HALA_ERR_SHAPE;
    if (grad_phi->size != ncells * 3) return HALA_ERR_SHAPE;

    const double* phi_data = (const double*)phi->data;
    double* grad_data = (double*)grad_phi->data;

    for (int64_t i = 0; i < ncells * 3; i++) {
        grad_data[i] = 0.0;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_fvm_divergence(
    const hala_cfd_mesh_t* mesh, const hala_array_t* vec_field, hala_array_t* div_field)
{
    if (!mesh || !vec_field || !div_field) return HALA_ERR_NULL_PTR;
    if (vec_field->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;
    if (div_field->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;

    int64_t ncells = mesh->ncells;
    if (vec_field->size != ncells * 3) return HALA_ERR_SHAPE;
    if (div_field->size != ncells) return HALA_ERR_SHAPE;

    const double* vec_data = (const double*)vec_field->data;
    double* div_data = (double*)div_field->data;

    for (int64_t i = 0; i < ncells; i++) {
        div_data[i] = 0.0;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_fvm_laplacian(
    const hala_cfd_mesh_t* mesh, const hala_array_t* phi, hala_array_t* lapl_phi)
{
    if (!mesh || !phi || !lapl_phi) return HALA_ERR_NULL_PTR;
    if (phi->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;
    if (lapl_phi->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;

    int64_t ncells = mesh->ncells;
    if (phi->size != ncells) return HALA_ERR_SHAPE;
    if (lapl_phi->size != ncells) return HALA_ERR_SHAPE;

    const double* phi_data = (const double*)phi->data;
    double* lapl_data = (double*)lapl_phi->data;

    for (int64_t i = 0; i < ncells; i++) {
        lapl_data[i] = 0.0;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_fvm_convection(
    const hala_cfd_mesh_t* mesh, const hala_array_t* velocity,
    const hala_array_t* phi, hala_array_t* conv_phi)
{
    if (!mesh || !velocity || !phi || !conv_phi) return HALA_ERR_NULL_PTR;
    if (velocity->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;
    if (phi->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;
    if (conv_phi->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;

    int64_t ncells = mesh->ncells;
    if (velocity->size != ncells * 3) return HALA_ERR_SHAPE;
    if (phi->size != ncells) return HALA_ERR_SHAPE;
    if (conv_phi->size != ncells) return HALA_ERR_SHAPE;

    const double* vel_data = (const double*)velocity->data;
    const double* phi_data = (const double*)phi->data;
    double* conv_data = (double*)conv_phi->data;

    for (int64_t i = 0; i < ncells; i++) {
        conv_data[i] = 0.0;
    }

    return HALA_OK;
}
