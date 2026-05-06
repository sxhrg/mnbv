/**
 * hala_fem_postprocess.c - FEM Post-processing and Error Estimation
 */
#include "hala_fem.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* Error Computation - L2 Norm */

hala_status_t hala_fem_compute_error_l2(
    const hala_fem_space_t* space,
    const hala_array_t* numerical_solution,
    const hala_array_t* exact_solution,
    double* error)
{
    if (!space || !numerical_solution || !exact_solution || !error) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    /* L2 error: ||u_h - u_exact||_L2 = sqrt(∫_Ω (u_h - u_exact)^2 dΩ)
     *
     * Computation:
     * 1. Loop over elements
     * 2. For each element, loop over quadrature points
     * 3. Evaluate numerical and exact solutions at quadrature points
     * 4. Compute squared difference and integrate
     */

    hala_fem_mesh_t* mesh = space->mesh;
    int32_t num_elements = mesh->num_elements;

    double error_squared = 0.0;

    for (int32_t elem = 0; elem < num_elements; elem++) {
        /* Get element nodes and DOFs */
        int32_t nodes_per_elem = mesh->nodes_per_element;

        /* Loop over quadrature points */
        int32_t num_quad_points = 4; /* Placeholder */
        for (int32_t q = 0; q < num_quad_points; q++) {
            /* Evaluate numerical solution at quadrature point */
            double u_h = 0.0;
            for (int32_t i = 0; i < nodes_per_elem; i++) {
                /* u_h += u_i * φ_i(x_q) */
            }

            /* Evaluate exact solution at quadrature point */
            double u_exact = 0.0; /* From exact_solution array */

            /* Compute squared difference */
            double diff = u_h - u_exact;
            double weight = 1.0; /* Quadrature weight */
            double det_J = 1.0;  /* Jacobian determinant */

            error_squared += weight * det_J * diff * diff;
        }
    }

    *error = sqrt(error_squared);
    return HALA_STATUS_SUCCESS;
}

/* Error Computation - H1 Seminorm */

hala_status_t hala_fem_compute_error_h1(
    const hala_fem_space_t* space,
    const hala_array_t* numerical_solution,
    const hala_array_t* exact_solution,
    double* error)
{
    if (!space || !numerical_solution || !exact_solution || !error) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    /* H1 seminorm error: |u_h - u_exact|_H1 = sqrt(∫_Ω |∇(u_h - u_exact)|^2 dΩ)
     *
     * Computation similar to L2 but using gradients
     */

    hala_fem_mesh_t* mesh = space->mesh;
    int32_t num_elements = mesh->num_elements;
    int32_t spatial_dim = mesh->spatial_dim;

    double error_squared = 0.0;

    for (int32_t elem = 0; elem < num_elements; elem++) {
        int32_t nodes_per_elem = mesh->nodes_per_element;
        int32_t num_quad_points = 4;

        for (int32_t q = 0; q < num_quad_points; q++) {
            /* Evaluate gradient of numerical solution */
            double grad_u_h[3] = {0.0, 0.0, 0.0};
            for (int32_t i = 0; i < nodes_per_elem; i++) {
                /* grad_u_h += u_i * ∇φ_i(x_q) */
            }

            /* Evaluate gradient of exact solution */
            double grad_u_exact[3] = {0.0, 0.0, 0.0};

            /* Compute squared gradient difference */
            double grad_diff_norm_sq = 0.0;
            for (int32_t d = 0; d < spatial_dim; d++) {
                double diff = grad_u_h[d] - grad_u_exact[d];
                grad_diff_norm_sq += diff * diff;
            }

            double weight = 1.0;
            double det_J = 1.0;

            error_squared += weight * det_J * grad_diff_norm_sq;
        }
    }

    *error = sqrt(error_squared);
    return HALA_STATUS_SUCCESS;
}

/* Solution Interpolation */

hala_status_t hala_fem_interpolate_to_points(
    const hala_fem_space_t* space,
    const hala_array_t* solution,
    const hala_array_t* points,
    hala_array_t* interpolated_values)
{
    if (!space || !solution || !points || !interpolated_values) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    /* Interpolate FEM solution to arbitrary points:
     * 1. For each point, find containing element
     * 2. Map point to reference element
     * 3. Evaluate basis functions at reference point
     * 4. Compute u(x) = Σ u_i φ_i(x)
     */

    return HALA_STATUS_NOT_IMPLEMENTED;
}

/* VTK Export */

hala_status_t hala_fem_export_vtk(
    const hala_fem_space_t* space,
    const hala_array_t* solution,
    const char* filename)
{
    if (!space || !solution || !filename) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    /* Export mesh and solution to VTK format for visualization
     *
     * VTK file structure:
     * 1. Header
     * 2. Points (vertices)
     * 3. Cells (elements)
     * 4. Point data (solution values)
     */

    FILE* fp = fopen(filename, "w");
    if (!fp) {
        return HALA_STATUS_IO_ERROR;
    }

    hala_fem_mesh_t* mesh = space->mesh;

    /* Write VTK header */
    fprintf(fp, "# vtk DataFile Version 3.0\n");
    fprintf(fp, "HaLa FEM Solution\n");
    fprintf(fp, "ASCII\n");
    fprintf(fp, "DATASET UNSTRUCTURED_GRID\n");

    /* Write points */
    fprintf(fp, "POINTS %d double\n", mesh->num_vertices);
    for (int32_t i = 0; i < mesh->num_vertices; i++) {
        /* Write vertex coordinates */
        if (mesh->spatial_dim == 1) {
            fprintf(fp, "%f 0.0 0.0\n", 0.0); /* Placeholder */
        } else if (mesh->spatial_dim == 2) {
            fprintf(fp, "%f %f 0.0\n", 0.0, 0.0);
        } else {
            fprintf(fp, "%f %f %f\n", 0.0, 0.0, 0.0);
        }
    }

    /* Write cells */
    int32_t total_cell_size = mesh->num_elements * (mesh->nodes_per_element + 1);
    fprintf(fp, "CELLS %d %d\n", mesh->num_elements, total_cell_size);
    for (int32_t i = 0; i < mesh->num_elements; i++) {
        fprintf(fp, "%d", mesh->nodes_per_element);
        for (int32_t j = 0; j < mesh->nodes_per_element; j++) {
            fprintf(fp, " %d", 0); /* Placeholder */
        }
        fprintf(fp, "\n");
    }

    /* Write cell types */
    fprintf(fp, "CELL_TYPES %d\n", mesh->num_elements);
    int32_t vtk_cell_type = 0;
    switch (space->element_type) {
        case HALA_FEM_ELEMENT_P1_1D: vtk_cell_type = 3; break;  /* VTK_LINE */
        case HALA_FEM_ELEMENT_P1_TRI: vtk_cell_type = 5; break; /* VTK_TRIANGLE */
        case HALA_FEM_ELEMENT_Q1_QUAD: vtk_cell_type = 9; break; /* VTK_QUAD */
        case HALA_FEM_ELEMENT_P1_TET: vtk_cell_type = 10; break; /* VTK_TETRA */
        case HALA_FEM_ELEMENT_Q1_HEX: vtk_cell_type = 12; break; /* VTK_HEXAHEDRON */
        default: vtk_cell_type = 1; break; /* VTK_VERTEX */
    }
    for (int32_t i = 0; i < mesh->num_elements; i++) {
        fprintf(fp, "%d\n", vtk_cell_type);
    }

    /* Write point data */
    fprintf(fp, "POINT_DATA %d\n", mesh->num_vertices);
    fprintf(fp, "SCALARS solution double 1\n");
    fprintf(fp, "LOOKUP_TABLE default\n");
    for (int32_t i = 0; i < mesh->num_vertices; i++) {
        fprintf(fp, "%f\n", 0.0); /* Placeholder - should read from solution array */
    }

    fclose(fp);
    return HALA_STATUS_SUCCESS;
}
