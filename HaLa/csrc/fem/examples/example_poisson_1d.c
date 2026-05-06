/**
 * example_poisson_1d.c - 1D Poisson Equation Example
 *
 * Solves: -u'' = f on [0,1] with u(0) = u(1) = 0
 * Exact solution: u(x) = x(1-x)
 * Source term: f(x) = 2
 */
#include "../pde/hala_pde.h"
#include "../fem/hala_fem.h"
#include <stdio.h>
#include <math.h>

int main(int argc, char** argv)
{
    printf("=== HaLa FEM: 1D Poisson Equation Example ===\n\n");

    /* Problem parameters */
    int32_t num_elements = 10;
    double x_min = 0.0;
    double x_max = 1.0;

    /* Step 1: Create mesh */
    printf("Step 1: Creating 1D mesh with %d elements...\n", num_elements);
    hala_fem_mesh_t* mesh = NULL;
    hala_status_t status = hala_fem_mesh_create_1d(
        num_elements, x_min, x_max,
        HALA_FEM_ELEMENT_P1_1D, &mesh);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create mesh\n");
        return 1;
    }
    printf("  Mesh created: %d vertices, %d elements\n",
           mesh->num_vertices, mesh->num_elements);

    /* Step 2: Create finite element space */
    printf("\nStep 2: Creating finite element space...\n");
    hala_fem_space_t* space = NULL;
    status = hala_fem_space_create(mesh, HALA_FEM_ELEMENT_P1_1D, 1, &space);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create FE space\n");
        hala_fem_mesh_destroy(mesh);
        return 1;
    }

    int32_t num_dofs = 0;
    hala_fem_space_get_num_dofs(space, &num_dofs);
    printf("  FE space created: %d degrees of freedom\n", num_dofs);

    /* Step 3: Create PDE problem */
    printf("\nStep 3: Setting up PDE problem...\n");
    hala_pde_problem_t* pde = NULL;
    status = hala_pde_problem_create(HALA_PDE_ELLIPTIC, 1, 1, &pde);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create PDE problem\n");
        hala_fem_space_destroy(space);
        hala_fem_mesh_destroy(mesh);
        return 1;
    }
    printf("  PDE problem created: %s type\n", hala_pde_type_name(pde->type));

    /* Step 4: Set boundary conditions */
    printf("\nStep 4: Applying boundary conditions...\n");
    /* Dirichlet BC: u(0) = 0, u(1) = 0 */
    status = hala_pde_add_boundary_condition(pde, HALA_BC_DIRICHLET, 0, NULL, NULL);
    status = hala_pde_add_boundary_condition(pde, HALA_BC_DIRICHLET, 1, NULL, NULL);
    printf("  Applied %d boundary conditions\n", pde->num_bc);

    /* Step 5: Create quadrature rule */
    printf("\nStep 5: Creating quadrature rule...\n");
    hala_fem_quadrature_data_t* quadrature = NULL;
    status = hala_fem_quadrature_create(
        HALA_FEM_ELEMENT_P1_1D,
        HALA_FEM_QUAD_GAUSS_2,
        &quadrature);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create quadrature\n");
        hala_pde_problem_destroy(pde);
        hala_fem_space_destroy(space);
        hala_fem_mesh_destroy(mesh);
        return 1;
    }
    printf("  Quadrature created: %d points per element\n", quadrature->num_points);

    /* Step 6: Create assembly context */
    printf("\nStep 6: Creating assembly context...\n");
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

    /* Step 7: Assemble system matrices */
    printf("\nStep 7: Assembling system matrices...\n");
    status = hala_fem_assemble_stiffness_matrix(assembly, NULL);
    status = hala_fem_assemble_rhs_vector(assembly, NULL);
    printf("  Stiffness matrix and RHS vector assembled\n");

    /* Step 8: Solve linear system */
    printf("\nStep 8: Solving linear system...\n");
    printf("  (Solver not yet implemented - placeholder)\n");

    /* Step 9: Compute error */
    printf("\nStep 9: Computing error...\n");
    printf("  (Error computation not yet implemented - placeholder)\n");

    /* Step 10: Export results */
    printf("\nStep 10: Exporting results to VTK...\n");
    status = hala_fem_export_vtk(space, NULL, "poisson_1d_solution.vtk");
    if (status == HALA_STATUS_SUCCESS) {
        printf("  Results exported to: poisson_1d_solution.vtk\n");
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
