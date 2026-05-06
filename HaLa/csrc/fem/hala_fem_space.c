/**
 * hala_fem_space.c - FEM Space and Shape Functions Implementation
 */
#include "hala_fem.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* Finite Element Space Creation */

hala_status_t hala_fem_space_create(
    hala_fem_mesh_t* mesh,
    hala_fem_element_type_t element_type,
    int32_t dofs_per_node,
    hala_fem_space_t** space)
{
    if (!mesh || !space || dofs_per_node < 1) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    hala_fem_space_t* s = (hala_fem_space_t*)calloc(1, sizeof(hala_fem_space_t));
    if (!s) {
        return HALA_STATUS_OUT_OF_MEMORY;
    }

    s->mesh = mesh;
    s->element_type = element_type;
    s->dofs_per_node = dofs_per_node;
    s->num_dofs = mesh->num_vertices * dofs_per_node;

    *space = s;
    return HALA_STATUS_SUCCESS;
}

hala_status_t hala_fem_space_destroy(hala_fem_space_t* space)
{
    if (!space) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    free(space);
    return HALA_STATUS_SUCCESS;
}

hala_status_t hala_fem_space_get_num_dofs(
    const hala_fem_space_t* space,
    int32_t* num_dofs)
{
    if (!space || !num_dofs) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    *num_dofs = space->num_dofs;
    return HALA_STATUS_SUCCESS;
}

/* Quadrature Rules */

hala_status_t hala_fem_quadrature_create(
    hala_fem_element_type_t element_type,
    hala_fem_quadrature_t rule,
    hala_fem_quadrature_data_t** quadrature)
{
    if (!quadrature) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    hala_fem_quadrature_data_t* q = (hala_fem_quadrature_data_t*)calloc(
        1, sizeof(hala_fem_quadrature_data_t));
    if (!q) {
        return HALA_STATUS_OUT_OF_MEMORY;
    }

    q->rule = rule;

    /* Set number of quadrature points based on rule and element type */
    int32_t spatial_dim = hala_fem_element_spatial_dim(element_type);

    switch (rule) {
        case HALA_FEM_QUAD_GAUSS_1:
            q->num_points = 1;
            break;
        case HALA_FEM_QUAD_GAUSS_2:
            q->num_points = (spatial_dim == 1) ? 2 : (spatial_dim == 2) ? 3 : 4;
            break;
        case HALA_FEM_QUAD_GAUSS_3:
            q->num_points = (spatial_dim == 1) ? 3 : (spatial_dim == 2) ? 4 : 8;
            break;
        case HALA_FEM_QUAD_GAUSS_4:
            q->num_points = (spatial_dim == 1) ? 4 : (spatial_dim == 2) ? 6 : 14;
            break;
        case HALA_FEM_QUAD_GAUSS_5:
            q->num_points = (spatial_dim == 1) ? 5 : (spatial_dim == 2) ? 7 : 15;
            break;
        default:
            free(q);
            return HALA_STATUS_INVALID_ARGUMENT;
    }

    *quadrature = q;
    return HALA_STATUS_SUCCESS;
}

hala_status_t hala_fem_quadrature_destroy(hala_fem_quadrature_data_t* quadrature)
{
    if (!quadrature) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    free(quadrature);
    return HALA_STATUS_SUCCESS;
}

/* Shape Functions */

hala_status_t hala_fem_shape_functions_compute(
    const hala_fem_space_t* space,
    const hala_fem_quadrature_data_t* quadrature,
    hala_fem_shape_functions_t** shape_functions)
{
    if (!space || !quadrature || !shape_functions) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    hala_fem_shape_functions_t* sf = (hala_fem_shape_functions_t*)calloc(
        1, sizeof(hala_fem_shape_functions_t));
    if (!sf) {
        return HALA_STATUS_OUT_OF_MEMORY;
    }

    *shape_functions = sf;
    return HALA_STATUS_SUCCESS;
}

hala_status_t hala_fem_shape_functions_destroy(
    hala_fem_shape_functions_t* shape_functions)
{
    if (!shape_functions) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    free(shape_functions);
    return HALA_STATUS_SUCCESS;
}

/* Shape Function Evaluation */

static void eval_p1_1d(const double* xi, int32_t basis_index,
                       double* value, double* gradient)
{
    /* P1 1D: Linear basis functions on [-1, 1] */
    if (basis_index == 0) {
        *value = 0.5 * (1.0 - xi[0]);
        gradient[0] = -0.5;
    } else if (basis_index == 1) {
        *value = 0.5 * (1.0 + xi[0]);
        gradient[0] = 0.5;
    }
}

static void eval_p1_tri(const double* xi, int32_t basis_index,
                        double* value, double* gradient)
{
    /* P1 Triangle: Linear basis functions on reference triangle */
    double xi0 = xi[0];
    double xi1 = xi[1];

    if (basis_index == 0) {
        *value = 1.0 - xi0 - xi1;
        gradient[0] = -1.0;
        gradient[1] = -1.0;
    } else if (basis_index == 1) {
        *value = xi0;
        gradient[0] = 1.0;
        gradient[1] = 0.0;
    } else if (basis_index == 2) {
        *value = xi1;
        gradient[0] = 0.0;
        gradient[1] = 1.0;
    }
}

static void eval_q1_quad(const double* xi, int32_t basis_index,
                         double* value, double* gradient)
{
    /* Q1 Quadrilateral: Bilinear basis functions on [-1,1]^2 */
    double xi0 = xi[0];
    double xi1 = xi[1];

    switch (basis_index) {
        case 0:
            *value = 0.25 * (1.0 - xi0) * (1.0 - xi1);
            gradient[0] = -0.25 * (1.0 - xi1);
            gradient[1] = -0.25 * (1.0 - xi0);
            break;
        case 1:
            *value = 0.25 * (1.0 + xi0) * (1.0 - xi1);
            gradient[0] = 0.25 * (1.0 - xi1);
            gradient[1] = -0.25 * (1.0 + xi0);
            break;
        case 2:
            *value = 0.25 * (1.0 + xi0) * (1.0 + xi1);
            gradient[0] = 0.25 * (1.0 + xi1);
            gradient[1] = 0.25 * (1.0 + xi0);
            break;
        case 3:
            *value = 0.25 * (1.0 - xi0) * (1.0 + xi1);
            gradient[0] = -0.25 * (1.0 + xi1);
            gradient[1] = 0.25 * (1.0 - xi0);
            break;
    }
}

static void eval_p1_tet(const double* xi, int32_t basis_index,
                        double* value, double* gradient)
{
    /* P1 Tetrahedron: Linear basis functions on reference tetrahedron */
    double xi0 = xi[0];
    double xi1 = xi[1];
    double xi2 = xi[2];

    if (basis_index == 0) {
        *value = 1.0 - xi0 - xi1 - xi2;
        gradient[0] = -1.0;
        gradient[1] = -1.0;
        gradient[2] = -1.0;
    } else if (basis_index == 1) {
        *value = xi0;
        gradient[0] = 1.0;
        gradient[1] = 0.0;
        gradient[2] = 0.0;
    } else if (basis_index == 2) {
        *value = xi1;
        gradient[0] = 0.0;
        gradient[1] = 1.0;
        gradient[2] = 0.0;
    } else if (basis_index == 3) {
        *value = xi2;
        gradient[0] = 0.0;
        gradient[1] = 0.0;
        gradient[2] = 1.0;
    }
}

hala_status_t hala_fem_shape_function_eval(
    hala_fem_element_type_t element_type,
    const double* xi,
    int32_t basis_index,
    double* value,
    double* gradient)
{
    if (!xi || !value || !gradient) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    switch (element_type) {
        case HALA_FEM_ELEMENT_P1_1D:
            eval_p1_1d(xi, basis_index, value, gradient);
            break;
        case HALA_FEM_ELEMENT_P1_TRI:
            eval_p1_tri(xi, basis_index, value, gradient);
            break;
        case HALA_FEM_ELEMENT_Q1_QUAD:
            eval_q1_quad(xi, basis_index, value, gradient);
            break;
        case HALA_FEM_ELEMENT_P1_TET:
            eval_p1_tet(xi, basis_index, value, gradient);
            break;
        default:
            return HALA_STATUS_NOT_IMPLEMENTED;
    }

    return HALA_STATUS_SUCCESS;
}
