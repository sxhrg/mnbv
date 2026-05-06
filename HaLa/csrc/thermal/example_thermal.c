/**
 * example_thermal.c - Thermal Analysis Module Usage Example
 *
 * Document: HaLa-PLAN-17
 * Purpose: Demonstrate basic thermal solver usage
 */
#include "hala_thermal.h"
#include "hala_cfd.h"
#include <stdio.h>

int main(void) {
    printf("HaLa Thermal Analysis Module Example\n");
    printf("=====================================\n\n");

    // Create mesh (shared with CFD)
    int64_t ncells = 1000;
    int64_t nfaces = 3000;
    int64_t nnodes = 1100;

    hala_cfd_mesh_t* mesh = hala_cfd_mesh_create(ncells, nfaces, nnodes);
    if (!mesh) {
        printf("Error: Failed to create mesh\n");
        return 1;
    }
    printf("Created mesh: %lld nodes\n", (long long)nnodes);

    // Create material
    hala_thermal_material_t* steel = hala_thermal_material_create(
        HALA_THERMAL_MATERIAL_ISOTROPIC);
    hala_thermal_material_set_conductivity(steel, 50.0);  // W/(m·K)
    hala_thermal_material_set_properties(steel, 7800.0, 500.0);  // kg/m³, J/(kg·K)
    printf("Material: Steel (k=50 W/m·K, rho=7800 kg/m³, cp=500 J/kg·K)\n");

    // Create solver configuration
    hala_thermal_config_t* config = hala_thermal_config_create();
    config->analysis_type = HALA_THERMAL_TRANSIENT;
    config->time_step = 0.1;
    config->end_time = 10.0;
    config->tolerance = 1e-6;
    printf("Analysis: Transient, dt=%.2f s, t_end=%.1f s\n",
           config->time_step, config->end_time);

    // Create solver
    hala_thermal_solver_t* solver = hala_thermal_solver_create(mesh, config);
    if (!solver) {
        printf("Error: Failed to create solver\n");
        hala_cfd_mesh_free(mesh);
        hala_thermal_material_free(steel);
        hala_thermal_config_free(config);
        return 1;
    }

    // Set material
    hala_thermal_solver_set_material(solver, steel);

    // Add temperature boundary condition
    hala_thermal_boundary_t* hot_bc = hala_thermal_boundary_create(
        HALA_THERMAL_BC_TEMPERATURE, "hot_surface");
    hala_thermal_boundary_set_temperature(hot_bc, 373.15);  // 100°C
    hala_thermal_solver_add_boundary(solver, hot_bc);
    printf("Added BC: Fixed temperature T=373.15 K (100°C)\n");

    // Add convection boundary condition
    hala_thermal_boundary_t* conv_bc = hala_thermal_boundary_create(
        HALA_THERMAL_BC_CONVECTION, "convection_surface");
    hala_thermal_boundary_set_convection(conv_bc, 10.0, 300.0);  // h=10 W/(m²·K), T_amb=300K
    hala_thermal_solver_add_boundary(solver, conv_bc);
    printf("Added BC: Convection h=10 W/m²·K, T_amb=300 K (27°C)\n");

    // Add heat flux boundary condition
    hala_thermal_boundary_t* flux_bc = hala_thermal_boundary_create(
        HALA_THERMAL_BC_HEAT_FLUX, "heat_source");
    hala_thermal_boundary_set_heat_flux(flux_bc, 1000.0);  // 1000 W/m²
    hala_thermal_solver_add_boundary(solver, flux_bc);
    printf("Added BC: Heat flux q=1000 W/m²\n");

    // Initialize and run solver
    printf("\nInitializing solver...\n");
    hala_status_t status = hala_thermal_solver_initialize(solver);
    if (status != HALA_OK) {
        printf("Error: Solver initialization failed\n");
        hala_thermal_solver_free(solver);
        hala_thermal_material_free(steel);
        return 1;
    }

    printf("Running transient thermal analysis...\n");
    status = hala_thermal_solver_run(solver);
    if (status != HALA_OK) {
        printf("Error: Solver run failed\n");
        hala_thermal_solver_free(solver);
        hala_thermal_material_free(steel);
        return 1;
    }

    printf("\nSolver completed successfully!\n");
    printf("Final time: %.2f s\n", solver->current_time);
    printf("Total iterations: %d\n", solver->iteration);
    printf("Final residual: %.2e\n", solver->residual);

    // Cleanup
    hala_thermal_solver_free(solver);
    hala_thermal_material_free(steel);
    printf("\nCleanup complete.\n");

    return 0;
}
