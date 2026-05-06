/**
 * example_elasticity_3d.c - 3D Linear Elasticity Example
 *
 * Solves: -div(σ) = f in Ω
 * where σ = λ(tr ε)I + 2με is the stress tensor
 * and ε = (∇u + ∇u^T)/2 is the strain tensor
 */
#include "../pde/hala_pde.h"
#include "../fem/hala_fem.h"
#include <stdio.h>
#include <math.h>

int main(int argc, char** argv)
{
    printf("=== HaLa FEM: 3D Linear Elasticity Example ===\n\n");

    /* Problem parameters */
    int32_t nx = 10, ny = 10, nz = 10;
    double x_min = 0.0, x_max = 1.0;
    double y_min = 0.0, y_max = 1.0;
    double z_min = 0.0, z_max = 1.0;

    /* Material properties */
    double E = 200e9;      /* Young's modulus (Pa) */
    double nu = 0.3;       /* Poisson's ratio */
    double lambda = E * nu / ((1.0 + nu) * (1.0 - 2.0 * nu));
    double mu = E / (2.0 * (1.0 + nu));

    printf("Material properties:\n");
    printf("  Young's modulus: %g Pa\n", E);
    printf("  Poisson's ratio: %g\n", nu);
    printf("  Lame parameters: λ = %g, μ = %g\n\n", lambda, mu);

    /* Step 1: Create 3D mesh */
    printf("Step 1: Creating 3D box mesh (%dx%dx%d)...\n", nx, ny, nz);
    hala_fem_mesh_t* mesh = NULL;
    hala_status_t status = hala_fem_mesh_create_3d_box(
        nx, ny, nz,
        x_min, x_max, y_min, y_max, z_min, z_max,
        HALA_FEM_ELEMENT_P1_TET, &mesh);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create mesh\n");
        return 1;
    }
    printf("  Mesh created: %d vertices, %d elements\n",
           mesh->num_vertices, mesh->num_elements);

    /* Step 2: Create vector finite element space (3 DOFs per node) */
    printf("\nStep 2: Creating vector finite element space...\n");
    hala_fem_space_t* space = NULL;
    status = hala_fem_space_create(mesh, HALA_FEM_ELEMENT_P1_TET, 3, &space);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create FE space\n");
        hala_fem_mesh_destroy(mesh);
        return 1;
    }

    int32_t num_dofs = 0;
    hala_fem_space_get_num_dofs(space, &num_dofs);
    printf("  FE space created: %d degrees of freedom (3 per node)\n", num_dofs);

    /* Step 3: Create PDE problem */
    printf("\nStep 3: Setting up elasticity PDE problem...\n");
    hala_pde_problem_t* pde = NULL;
    status = hala_pde_problem_create(HALA_PDE_ELLIPTIC, 3, 3, &pde);

    if (status != HALA_STATUS_SUCCESS) {
        printf("Error: Failed to create PDE problem\n");
        hala_fem_space_destroy(space);
        hala_fem_mesh_destroy(mesh);
        return 1;
    }
    printf("  PDE problem created: %s type, %d equations\n",
           hala_pde_type_name(pde->type), pde->num_equations);

    /* Step 4: Set boundary conditions */
    printf("\nStep 4: Applying boundary conditions...\n");
    /* Fixed displacement on bottom face (z=0) */
    status = hala_pde_add_boundary_condition(pde, HALA_BC_DIRICHLET, 0, NULL, NULL);
    /* Traction on top face (z=1) */
    status = hala_pde_add_boundary_condition(pde, HALA_BC_NEUMANN, 1, NULL, NULL);
    printf("  Applied %d boundary conditions\n", pde->num_bc);

    /* Step 5: Create quadrature rule */
    printf("\nStep 5: Creating quadrature rule...\n");
    hala_fem_quadrature_data_t* quadrature = NULL;
    status = hala_fem_quadrature_create(
        HALA_FEM_ELEMENT_P1_TET,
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

    /* Step 7: Assemble elasticity system */
    printf("\nStep 7: Assembling elasticity system...\n");
    printf("  (Elasticity assembly not yet implemented - placeholder)\n");
    printf("  Would assemble: K_ij = ∫_Ω σ(u_i) : ε(u_j) dΩ\n");

    /* Step 8: Solve linear system */
    printf("\nStep 8: Solving linear system...\n");
    printf("  System size: %d x %d\n", num_dofs, num_dofs);
    printf("  (Solver not yet implemented - placeholder)\n");

    /* Step 9: Post-processing */
    printf("\nStep 9: Post-processing...\n");
    printf("  Computing von Mises stress...\n");
    printf("  (Post-processing not yet implemented - placeholder)\n");

    /* Step 10: Export results */
    printf("\nStep 10: Exporting results to VTK...\n");
    status = hala_fem_export_vtk(space, NULL, "elasticity_3d_solution.vtk");
    if (status == HALA_STATUS_SUCCESS) {
        printf("  Results exported to: elasticity_3d_solution.vtk\n");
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
