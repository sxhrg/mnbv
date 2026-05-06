/**
 * solver.c - Thermal Solver Core
 *
 * Document: HaLa-PLAN-17, Topic 07 (Heat Transfer & Conjugate Heat Transfer)
 * Purpose: Heat conduction equation solver (steady-state and transient)
 */
#define HALA_BUILDING
#include "hala_thermal.h"
#include "../core/hala_memory.h"
#include <math.h>

HALA_EXPORT hala_thermal_config_t* hala_thermal_config_create(void) {
    hala_thermal_config_t* config = (hala_thermal_config_t*)hala_calloc(1, sizeof(hala_thermal_config_t));
    if (!config) return NULL;

    config->analysis_type = HALA_THERMAL_STEADY;
    config->max_iterations = 1000;
    config->tolerance = 1e-6;
    config->time_step = 0.01;
    config->end_time = 1.0;
    config->n_time_steps = 100;
    config->include_convection = 0;
    config->include_radiation = 0;
    config->include_phase_change = 0;
    config->refcount = 1;

    return config;
}

HALA_EXPORT void hala_thermal_config_free(hala_thermal_config_t* config) {
    if (!config) return;
    if (--config->refcount > 0) return;
    hala_free(config);
}

HALA_EXPORT hala_thermal_solver_t* hala_thermal_solver_create(
    hala_cfd_mesh_t* mesh, hala_thermal_config_t* config)
{
    if (!mesh || !config) return NULL;

    hala_thermal_solver_t* solver = (hala_thermal_solver_t*)hala_calloc(1, sizeof(hala_thermal_solver_t));
    if (!solver) return NULL;

    solver->mesh = mesh;
    mesh->refcount++;

    solver->config = config;
    config->refcount++;

    solver->field = hala_thermal_field_create(mesh->nnodes);
    if (!solver->field) {
        hala_thermal_solver_free(solver);
        return NULL;
    }

    solver->material = NULL;
    solver->boundaries = NULL;
    solver->nboundaries = 0;
    solver->conductivity_matrix = NULL;
    solver->capacity_matrix = NULL;
    solver->current_time = 0.0;
    solver->iteration = 0;
    solver->residual = 1.0;
    solver->refcount = 1;

    return solver;
}

HALA_EXPORT void hala_thermal_solver_free(hala_thermal_solver_t* solver) {
    if (!solver) return;
    if (--solver->refcount > 0) return;

    if (solver->mesh) hala_cfd_mesh_free(solver->mesh);
    if (solver->field) hala_thermal_field_free(solver->field);
    if (solver->material) hala_thermal_material_free(solver->material);
    if (solver->config) hala_thermal_config_free(solver->config);

    if (solver->boundaries) {
        for (int32_t i = 0; i < solver->nboundaries; i++) {
            hala_thermal_boundary_free(solver->boundaries[i]);
        }
        hala_free(solver->boundaries);
    }

    if (solver->conductivity_matrix) hala_sparse_free(solver->conductivity_matrix);
    if (solver->capacity_matrix) hala_sparse_free(solver->capacity_matrix);

    hala_free(solver);
}

HALA_EXPORT hala_status_t hala_thermal_solver_set_material(
    hala_thermal_solver_t* solver, hala_thermal_material_t* mat)
{
    if (!solver || !mat) return HALA_ERR_NULL_PTR;

    if (solver->material) {
        hala_thermal_material_free(solver->material);
    }

    solver->material = mat;
    mat->refcount++;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_solver_add_boundary(
    hala_thermal_solver_t* solver, hala_thermal_boundary_t* bc)
{
    if (!solver || !bc) return HALA_ERR_NULL_PTR;

    hala_thermal_boundary_t** new_boundaries = (hala_thermal_boundary_t**)hala_realloc(
        solver->boundaries, (solver->nboundaries + 1) * sizeof(hala_thermal_boundary_t*));
    if (!new_boundaries) return HALA_ERR_ALLOC;

    solver->boundaries = new_boundaries;
    solver->boundaries[solver->nboundaries] = bc;
    solver->nboundaries++;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_solver_initialize(
    hala_thermal_solver_t* solver)
{
    if (!solver) return HALA_ERR_NULL_PTR;

    hala_status_t status = hala_thermal_field_initialize(solver->field, 300.0);
    if (status != HALA_OK) return status;

    solver->current_time = 0.0;
    solver->iteration = 0;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_solver_step(hala_thermal_solver_t* solver) {
    if (!solver) return HALA_ERR_NULL_PTR;

    hala_status_t status;

    status = hala_thermal_assemble_conduction(solver);
    if (status != HALA_OK) return status;

    if (solver->config->analysis_type == HALA_THERMAL_TRANSIENT) {
        status = hala_thermal_assemble_capacity(solver);
        if (status != HALA_OK) return status;
    }

    status = hala_thermal_solve_temperature(solver);
    if (status != HALA_OK) return status;

    status = hala_thermal_compute_heat_flux(solver);
    if (status != HALA_OK) return status;

    solver->iteration++;
    if (solver->config->analysis_type == HALA_THERMAL_TRANSIENT) {
        solver->current_time += solver->config->time_step;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_thermal_solver_run(hala_thermal_solver_t* solver) {
    if (!solver) return HALA_ERR_NULL_PTR;

    hala_status_t status = hala_thermal_solver_initialize(solver);
    if (status != HALA_OK) return status;

    if (solver->config->analysis_type == HALA_THERMAL_STEADY) {
        for (int32_t iter = 0; iter < solver->config->max_iterations; iter++) {
            status = hala_thermal_solver_step(solver);
            if (status != HALA_OK) return status;

            if (solver->residual < solver->config->tolerance) {
                break;
            }
        }
    } else {
        while (solver->current_time < solver->config->end_time) {
            status = hala_thermal_solver_step(solver);
            if (status != HALA_OK) return status;
        }
    }

    return HALA_OK;
}
