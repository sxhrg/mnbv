/**
 * solver.c - CFD Solver Core
 *
 * Document: HaLa-PLAN-17, Topic 12 (Pressure-Velocity Coupling)
 * Purpose: SIMPLE, PISO, PIMPLE algorithms for Navier-Stokes equations
 */
#define HALA_BUILDING
#include "hala_cfd.h"
#include "../core/hala_memory.h"
#include <string.h>
#include <math.h>

HALA_EXPORT hala_cfd_solver_config_t* hala_cfd_solver_config_create(void) {
    hala_cfd_solver_config_t* config = (hala_cfd_solver_config_t*)hala_calloc(1, sizeof(hala_cfd_solver_config_t));
    if (!config) return NULL;

    config->solver_type = HALA_CFD_SOLVER_SIMPLE;
    config->flow_type = HALA_CFD_FLOW_INCOMPRESSIBLE;
    config->max_iterations = 1000;
    config->tolerance = 1e-6;
    config->under_relaxation_p = 0.3;
    config->under_relaxation_u = 0.7;
    config->n_correctors = 2;
    config->n_non_orthogonal_correctors = 0;
    config->steady_state = 1;
    config->time_step = 0.001;
    config->end_time = 1.0;
    config->refcount = 1;

    return config;
}

HALA_EXPORT void hala_cfd_solver_config_free(hala_cfd_solver_config_t* config) {
    if (!config) return;
    if (--config->refcount > 0) return;
    hala_free(config);
}

HALA_EXPORT hala_cfd_solver_t* hala_cfd_solver_create(
    hala_cfd_mesh_t* mesh, hala_cfd_solver_config_t* config)
{
    if (!mesh || !config) return NULL;

    hala_cfd_solver_t* solver = (hala_cfd_solver_t*)hala_calloc(1, sizeof(hala_cfd_solver_t));
    if (!solver) return NULL;

    solver->mesh = mesh;
    mesh->refcount++;

    solver->config = config;
    config->refcount++;

    solver->field = hala_cfd_field_create(mesh->ncells);
    if (!solver->field) {
        hala_cfd_solver_free(solver);
        return NULL;
    }

    solver->boundaries = NULL;
    solver->nboundaries = 0;

    solver->momentum_matrix = NULL;
    solver->pressure_matrix = NULL;

    solver->current_time = 0.0;
    solver->iteration = 0;
    solver->residual_u = 1.0;
    solver->residual_v = 1.0;
    solver->residual_w = 1.0;
    solver->residual_p = 1.0;

    solver->refcount = 1;
    return solver;
}

HALA_EXPORT void hala_cfd_solver_free(hala_cfd_solver_t* solver) {
    if (!solver) return;
    if (--solver->refcount > 0) return;

    if (solver->mesh) hala_cfd_mesh_free(solver->mesh);
    if (solver->field) hala_cfd_field_free(solver->field);
    if (solver->turbulence) hala_cfd_turbulence_free(solver->turbulence);
    if (solver->config) hala_cfd_solver_config_free(solver->config);

    if (solver->boundaries) {
        for (int32_t i = 0; i < solver->nboundaries; i++) {
            hala_cfd_boundary_free(solver->boundaries[i]);
        }
        hala_free(solver->boundaries);
    }

    if (solver->momentum_matrix) hala_sparse_free(solver->momentum_matrix);
    if (solver->pressure_matrix) hala_sparse_free(solver->pressure_matrix);

    hala_free(solver);
}

HALA_EXPORT hala_status_t hala_cfd_solver_add_boundary(
    hala_cfd_solver_t* solver, hala_cfd_boundary_t* bc)
{
    if (!solver || !bc) return HALA_ERR_NULL_PTR;

    hala_cfd_boundary_t** new_boundaries = (hala_cfd_boundary_t**)hala_realloc(
        solver->boundaries, (solver->nboundaries + 1) * sizeof(hala_cfd_boundary_t*));
    if (!new_boundaries) return HALA_ERR_ALLOC;

    solver->boundaries = new_boundaries;
    solver->boundaries[solver->nboundaries] = bc;
    solver->nboundaries++;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_solver_initialize(hala_cfd_solver_t* solver) {
    if (!solver) return HALA_ERR_NULL_PTR;

    hala_status_t status = hala_cfd_field_initialize(solver->field, 0.0, 0.0, 0.0, 0.0);
    if (status != HALA_OK) return status;

    double* rho = (double*)solver->field->density->data;
    double* mu = (double*)solver->field->viscosity->data;
    int64_t ncells = solver->mesh->ncells;

    for (int64_t i = 0; i < ncells; i++) {
        rho[i] = 1.0;
        mu[i] = 1e-3;
    }

    solver->current_time = 0.0;
    solver->iteration = 0;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_solver_step(hala_cfd_solver_t* solver) {
    if (!solver) return HALA_ERR_NULL_PTR;

    hala_status_t status;

    switch (solver->config->solver_type) {
    case HALA_CFD_SOLVER_SIMPLE:
        status = hala_cfd_assemble_momentum(solver);
        if (status != HALA_OK) return status;

        status = hala_cfd_solve_momentum(solver);
        if (status != HALA_OK) return status;

        status = hala_cfd_assemble_pressure(solver);
        if (status != HALA_OK) return status;

        status = hala_cfd_solve_pressure(solver);
        if (status != HALA_OK) return status;

        status = hala_cfd_correct_velocity(solver);
        if (status != HALA_OK) return status;
        break;

    case HALA_CFD_SOLVER_PISO:
    case HALA_CFD_SOLVER_PIMPLE:
        status = hala_cfd_assemble_momentum(solver);
        if (status != HALA_OK) return status;

        status = hala_cfd_solve_momentum(solver);
        if (status != HALA_OK) return status;

        for (int32_t corr = 0; corr < solver->config->n_correctors; corr++) {
            status = hala_cfd_assemble_pressure(solver);
            if (status != HALA_OK) return status;

            status = hala_cfd_solve_pressure(solver);
            if (status != HALA_OK) return status;

            status = hala_cfd_correct_velocity(solver);
            if (status != HALA_OK) return status;
        }
        break;

    default:
        return HALA_ERR_INVALID;
    }

    solver->iteration++;
    if (!solver->config->steady_state) {
        solver->current_time += solver->config->time_step;
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_cfd_solver_run(hala_cfd_solver_t* solver) {
    if (!solver) return HALA_ERR_NULL_PTR;

    hala_status_t status = hala_cfd_solver_initialize(solver);
    if (status != HALA_OK) return status;

    if (solver->config->steady_state) {
        for (int32_t iter = 0; iter < solver->config->max_iterations; iter++) {
            status = hala_cfd_solver_step(solver);
            if (status != HALA_OK) return status;

            double max_residual = fmax(fmax(solver->residual_u, solver->residual_v),
                                       fmax(solver->residual_w, solver->residual_p));
            if (max_residual < solver->config->tolerance) {
                break;
            }
        }
    } else {
        while (solver->current_time < solver->config->end_time) {
            status = hala_cfd_solver_step(solver);
            if (status != HALA_OK) return status;
        }
    }

    return HALA_OK;
}
