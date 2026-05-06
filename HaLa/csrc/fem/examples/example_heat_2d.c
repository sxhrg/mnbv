/**
 * example_heat_2d.c - 2D Heat Equation Example
 *
 * Solves: ∂u/∂t - Δu = f on [0,1]×[0,1] with Dirichlet BC
 * Initial condition: u(x,y,0) = sin(πx)sin(πy)
 */
#include "../pde/hala_pde.h"
#include "../fem/hala_fem.h"
#include <stdio.h>
#include <math.h>

int main(int argc, char** argv)
{
    printf("=== HaLa FEM: 2D Heat Equation Example ===\n\n");

    /* Problem parameters */
    int32_t nx = 20;
    int32_t ny = 20;
    double x_min = 0.0, x_max = 1.0;
    double y_min = 0.0, y_max = 1.0;
    double t_start = 0.0, t_end = 0.1;
    double dt = 0.001;

    /* Step 1: Create 2D mesh */
    printf("Step 1: Creating 2D rectangular mesh (%dx%d)...\n", nx, ny);
    hala_fem_mesh_t* mesh = NULL;
    hala_status_t status = hala_fem_mesh_create_2d_rectangle(
        nx, ny, x_min, x_max, y_min, y_max,
        HALA_FEM_ELEMENT_P1_TRI, &mesh);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create mesh\n");
        return 1;
    }
    printf("  Mesh created: %d vertices, %d elements\n",
           mesh->num_vertices, mesh->num_elements);

    /* Step 2: Create finite element space */
    printf("\nStep 2: Creating finite element space...\n");
    hala_fem_space_t* space = NULL;
    status = hala_fem_space_create(mesh, HALA_FEM_ELEMENT_P1_TRI, 1, &space);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create FE space\n");
        hala_fem_mesh_destroy(mesh);
        return 1;
    }

    int32_t num_dofs = 0;
    hala_fem_space_get_num_dofs(space, &num_dofs);
    printf("  FE space created: %d degrees of freedom\n", num_dofs);

    /* Step 3: Create PDE problem */
    printf("\nStep 3: Setting up parabolic PDE problem...\n");
    hala_pde_problem_t* pde = NULL;
    status = hala_pde_problem_create(HALA_PDE_PARABOLIC, 2, 1, &pde);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create PDE problem\n");
        hala_fem_space_destroy(space);
        hala_fem_mesh_destroy(mesh);
        return 1;
    }
    printf("  PDE problem created: %s type\n", hala_pde_type_name(pde->type));

    /* Step 4: Set time parameters */
    printf("\nStep 4: Setting time integration parameters...\n");
    status = hala_pde_set_time_parameters(
        pde, t_start, t_end, dt, HALA_TIME_CRANK_NICOLSON);
    printf("  Time scheme: %s\n", hala_time_scheme_name(pde->time_scheme));
    printf("  Time interval: [%g, %g], dt = %g\n", t_start, t_end, dt);

    /* Step 5: Set boundary conditions */
    printf("\nStep 5: Applying boundary conditions...\n");
    /* Homogeneous Dirichlet BC on all boundaries */
    for (int32_t i = 0; i < 4; i++) {
        status = hala_pde_add_boundary_condition(
            pde, HALA_BC_DIRICHLET, i, NULL, NULL);
    }
    printf("  Applied %d boundary conditions\n", pde->num_bc);

    /* Step 6: Create quadrature rule */
    printf("\nStep 6: Creating quadrature rule...\n");
    hala_fem_quadrature_data_t* quadrature = NULL;
    status = hala_fem_quadrature_create(
        HALA_FEM_ELEMENT_P1_TRI,
        HALA_FEM_QUAD_GAUSS_3,
        &quadrature);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create quadrature\n");
        hala_pde_problem_destroy(pde);
        hala_fem_space_destroy(space);
        hala_fem_mesh_destroy(mesh);
        return 1;
    }
    printf("  Quadrature created: %d points per element\n", quadrature->num_points);

    /* Step 7: Create assembly context */
    printf("\nStep 7: Creating assembly context...\n");
    hala_fem_assembly_t* assembly = NULL;
    status = hala_fem_assembly_create(space, quadrature, &assembly);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create assembly context\n");
        hala_fem_quadrature_destroy(quadrature);
        hala_pde_problem_destroy(pde);
        hala_fem_space_destroy(space);
        hala_fem_mesh_destroy(mesh);
        return 1;
    }
    printf("  Assembly context created\n");

    /* Step 8: Assemble system matrices */
    printf("\nStep 8: Assembling system matrices...\n");
    status = hala_fem_assemble_stiffness_matrix(assembly, NULL);
    status = hala_fem_assemble_mass_matrix(assembly, NULL);
    printf("  Stiffness and mass matrices assembled\n");

    /* Step 9: Time stepping */
    printf("\nStep 9: Time stepping...\n");
    int32_t num_steps = (int32_t)((t_end - t_start) / dt);
    printf("  Number of time steps: %d\n", num_steps);
    printf("  (Time integration not yet implemented - placeholder)\n");

    /* Step 10: Export results */
    printf("\nStep 10: Exporting results to VTK...\n");
    status = hala_fem_export_vtk(space, NULL, "heat_2d_solution.vtk");
    if (status == HALA_STATUS_SUCCESS) {
        printf("  Results exported to: heat_2d_solution.vtk\n");
    }

    /* Cleanup */
    printf("\nCleaning up...\n");
    hala_fem_assembly_destroy(assembly);
    hala_fem_quadrature_destroy(quadrature);
    hala_pde_problem_destroy(pde);
    hala_fem_space_destroy(space);
    hala_fem_mesh_destroy(mesh);

    printf("\n=== Example completed successfully ===\n");
    return 0;
}
