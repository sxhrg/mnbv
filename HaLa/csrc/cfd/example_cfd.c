/**
 * example_cfd.c - CFD Module Usage Example
 *
 * Document: HaLa-PLAN-17
 * Purpose: Demonstrate basic CFD solver usage
 */
#include "hala_cfd.h"
#include <stdio.h>

int main(void) {
    printf("HaLa CFD Module Example\n");
    printf("=======================\n\n");

    // Create mesh
    int64_t ncells = 1000;
    int64_t nfaces = 3000;
    int64_t nnodes = 1100;

    hala_cfd_mesh_t* mesh = hala_cfd_mesh_create(ncells, nfaces, nnodes);
    if (!mesh) {
        printf("Error: Failed to create mesh\n");
        return 1;
    }
    printf("Created mesh: %lld cells, %lld faces, %lld nodes\n",
           (long long)ncells, (long long)nfaces, (long long)nnodes);

    // Create solver configuration
    hala_cfd_solver_config_t* config = hala_cfd_solver_config_create();
    config->solver_type = HALA_CFD_SOLVER_SIMPLE;
    config->flow_type = HALA_CFD_FLOW_INCOMPRESSIBLE;
    config->max_iterations = 100;
    config->tolerance = 1e-6;
    printf("Solver: SIMPLE, max_iter=%d, tol=%.1e\n",
           config->max_iterations, config->tolerance);

    // Create solver
    hala_cfd_solver_t* solver = hala_cfd_solver_create(mesh, config);
    if (!solver) {
        printf("Error: Failed to create solver\n");
        hala_cfd_mesh_free(mesh);
        hala_cfd_solver_config_free(config);
        return 1;
    }

    // Add inlet boundary condition
    hala_cfd_boundary_t* inlet = hala_cfd_boundary_create(
        HALA_CFD_BC_VELOCITY_INLET, "inlet");
    hala_cfd_boundary_set_velocity(inlet, 1.0, 0.0, 0.0);
    hala_cfd_solver_add_boundary(solver, inlet);
    printf("Added inlet BC: u=1.0 m/s\n");

    // Add outlet boundary condition
    hala_cfd_boundary_t* outlet = hala_cfd_boundary_create(
        HALA_CFD_BC_PRESSURE_OUTLET, "outlet");
    hala_cfd_boundary_set_pressure(outlet, 0.0);
    hala_cfd_solver_add_boundary(solver, outlet);
    printf("Added outlet BC: p=0.0 Pa\n");

    // Add wall boundary condition
    hala_cfd_boundary_t* wall = hala_cfd_boundary_create(
        HALA_CFD_BC_WALL, "wall");
    hala_cfd_solver_add_boundary(solver, wall);
    printf("Added wall BC: no-slip\n");

    // Initialize and run solver
    printf("\nInitializing solver...\n");
    hala_status_t status = hala_cfd_solver_initialize(solver);
    if (status != HALA_OK) {
        printf("Error: Solver initialization failed\n");
        hala_cfd_solver_free(solver);
        return 1;
    }

    printf("Running solver...\n");
    status = hala_cfd_solver_run(solver);
    if (status != HALA_OK) {
        printf("Error: Solver run failed\n");
        hala_cfd_solver_free(solver);
        return 1;
    }

    printf("\nSolver completed successfully!\n");
    printf("Final iteration: %d\n", solver->iteration);
    printf("Residuals: u=%.2e, v=%.2e, w=%.2e, p=%.2e\n",
           solver->residual_u, solver->residual_v,
           solver->residual_w, solver->residual_p);

    // Cleanup
    hala_cfd_solver_free(solver);
    printf("\nCleanup complete.\n");

    return 0;
}
