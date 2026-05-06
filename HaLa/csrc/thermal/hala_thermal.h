/**
 * hala_thermal.h - HaLa Thermal Analysis Module Header
 *
 * Document: HaLa-PLAN-17 (CFD & Thermal Analysis)
 * Purpose: Heat transfer analysis (conduction, convection, radiation)
 * Platform: Windows-first, cross-platform compatible
 */
#ifndef HALA_THERMAL_H
#define HALA_THERMAL_H

#include "../core/hala_runtime.h"
#include "../core/hala_array.h"
#include "../sparse/hala_sparse.h"
#include "../cfd/hala_cfd.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================
 *  Thermal Analysis Types
 * ================================================================ */

typedef enum {
    HALA_THERMAL_STEADY,
    HALA_THERMAL_TRANSIENT
} hala_thermal_analysis_type_t;

typedef enum {
    HALA_THERMAL_BC_TEMPERATURE,
    HALA_THERMAL_BC_HEAT_FLUX,
    HALA_THERMAL_BC_CONVECTION,
    HALA_THERMAL_BC_RADIATION,
    HALA_THERMAL_BC_ADIABATIC
} hala_thermal_bc_type_t;

typedef enum {
    HALA_THERMAL_MATERIAL_ISOTROPIC,
    HALA_THERMAL_MATERIAL_ORTHOTROPIC,
    HALA_THERMAL_MATERIAL_ANISOTROPIC
} hala_thermal_material_type_t;

/* ================================================================
 *  Material Properties
 * ================================================================ */

typedef struct {
    hala_thermal_material_type_t type;

    double conductivity;
    double conductivity_x;
    double conductivity_y;
    double conductivity_z;

    double density;
    double specific_heat;

    double emissivity;
    double absorptivity;

    int32_t temperature_dependent;
    hala_array_t* temp_table;
    hala_array_t* conductivity_table;

    int32_t refcount;
} hala_thermal_material_t;

/* ================================================================
 *  Thermal Field
 * ================================================================ */

typedef struct {
    hala_array_t* temperature;
    hala_array_t* heat_flux;
    hala_array_t* heat_source;

    hala_array_t* temperature_gradient;

    int32_t refcount;
} hala_thermal_field_t;

/* ================================================================
 *  Thermal Boundary Conditions
 * ================================================================ */

typedef struct {
    hala_thermal_bc_type_t type;
    int64_t nnodes;
    hala_array_t* node_ids;

    double temperature;
    double heat_flux;

    double convection_coeff;
    double ambient_temp;

    double emissivity;
    double ambient_radiation_temp;
    double stefan_boltzmann;

    char name[64];
} hala_thermal_boundary_t;

/* ================================================================
 *  Thermal Solver Configuration
 * ================================================================ */

typedef struct {
    hala_thermal_analysis_type_t analysis_type;

    int32_t max_iterations;
    double tolerance;

    double time_step;
    double end_time;
    int32_t n_time_steps;

    int32_t include_convection;
    int32_t include_radiation;
    int32_t include_phase_change;

    int32_t refcount;
} hala_thermal_config_t;

/* ================================================================
 *  Thermal Solver State
 * ================================================================ */

typedef struct {
    hala_cfd_mesh_t* mesh;
    hala_thermal_field_t* field;
    hala_thermal_material_t* material;
    hala_thermal_config_t* config;

    hala_thermal_boundary_t** boundaries;
    int32_t nboundaries;

    hala_sparse_t* conductivity_matrix;
    hala_sparse_t* capacity_matrix;

    double current_time;
    int32_t iteration;
    double residual;

    int32_t refcount;
} hala_thermal_solver_t;

/* ================================================================
 *  Phase Change Model
 * ================================================================ */

typedef struct {
    double melting_temp;
    double solidus_temp;
    double liquidus_temp;
    double latent_heat;

    hala_array_t* phase_fraction;

    int32_t refcount;
} hala_thermal_phase_change_t;

/* ================================================================
 *  Material Operations
 * ================================================================ */

HALA_EXPORT hala_thermal_material_t* hala_thermal_material_create(
    hala_thermal_material_type_t type);

HALA_EXPORT void hala_thermal_material_free(hala_thermal_material_t* mat);

HALA_EXPORT hala_status_t hala_thermal_material_set_conductivity(
    hala_thermal_material_t* mat, double k);

HALA_EXPORT hala_status_t hala_thermal_material_set_properties(
    hala_thermal_material_t* mat, double rho, double cp);

/* ================================================================
 *  Field Operations
 * ================================================================ */

HALA_EXPORT hala_thermal_field_t* hala_thermal_field_create(int64_t nnodes);

HALA_EXPORT void hala_thermal_field_free(hala_thermal_field_t* field);

HALA_EXPORT hala_status_t hala_thermal_field_initialize(
    hala_thermal_field_t* field, double T0);

/* ================================================================
 *  Boundary Conditions
 * ================================================================ */

HALA_EXPORT hala_thermal_boundary_t* hala_thermal_boundary_create(
    hala_thermal_bc_type_t type, const char* name);

HALA_EXPORT void hala_thermal_boundary_free(hala_thermal_boundary_t* bc);

HALA_EXPORT hala_status_t hala_thermal_boundary_set_temperature(
    hala_thermal_boundary_t* bc, double T);

HALA_EXPORT hala_status_t hala_thermal_boundary_set_heat_flux(
    hala_thermal_boundary_t* bc, double q);

HALA_EXPORT hala_status_t hala_thermal_boundary_set_convection(
    hala_thermal_boundary_t* bc, double h, double T_amb);

HALA_EXPORT hala_status_t hala_thermal_boundary_set_radiation(
    hala_thermal_boundary_t* bc, double emissivity, double T_amb);

/* ================================================================
 *  Solver Configuration
 * ================================================================ */

HALA_EXPORT hala_thermal_config_t* hala_thermal_config_create(void);

HALA_EXPORT void hala_thermal_config_free(hala_thermal_config_t* config);

/* ================================================================
 *  Thermal Solver
 * ================================================================ */

HALA_EXPORT hala_thermal_solver_t* hala_thermal_solver_create(
    hala_cfd_mesh_t* mesh, hala_thermal_config_t* config);

HALA_EXPORT void hala_thermal_solver_free(hala_thermal_solver_t* solver);

HALA_EXPORT hala_status_t hala_thermal_solver_set_material(
    hala_thermal_solver_t* solver, hala_thermal_material_t* mat);

HALA_EXPORT hala_status_t hala_thermal_solver_add_boundary(
    hala_thermal_solver_t* solver, hala_thermal_boundary_t* bc);

HALA_EXPORT hala_status_t hala_thermal_solver_initialize(
    hala_thermal_solver_t* solver);

HALA_EXPORT hala_status_t hala_thermal_solver_step(
    hala_thermal_solver_t* solver);

HALA_EXPORT hala_status_t hala_thermal_solver_run(
    hala_thermal_solver_t* solver);

/* ================================================================
 *  Heat Transfer Equations
 * ================================================================ */

HALA_EXPORT hala_status_t hala_thermal_assemble_conduction(
    hala_thermal_solver_t* solver);

HALA_EXPORT hala_status_t hala_thermal_assemble_capacity(
    hala_thermal_solver_t* solver);

HALA_EXPORT hala_status_t hala_thermal_solve_temperature(
    hala_thermal_solver_t* solver);

HALA_EXPORT hala_status_t hala_thermal_compute_heat_flux(
    hala_thermal_solver_t* solver);

/* ================================================================
 *  Convection Heat Transfer
 * ================================================================ */

HALA_EXPORT hala_status_t hala_thermal_apply_convection(
    hala_thermal_solver_t* solver, const hala_array_t* velocity);

/* ================================================================
 *  Radiation Heat Transfer
 * ================================================================ */

HALA_EXPORT hala_status_t hala_thermal_apply_radiation(
    hala_thermal_solver_t* solver);

HALA_EXPORT hala_status_t hala_thermal_compute_view_factors(
    const hala_cfd_mesh_t* mesh, hala_array_t* view_factors);

/* ================================================================
 *  Phase Change
 * ================================================================ */

HALA_EXPORT hala_thermal_phase_change_t* hala_thermal_phase_change_create(
    double T_melt, double latent_heat);

HALA_EXPORT void hala_thermal_phase_change_free(
    hala_thermal_phase_change_t* phase);

HALA_EXPORT hala_status_t hala_thermal_apply_phase_change(
    hala_thermal_solver_t* solver, hala_thermal_phase_change_t* phase);

/* ================================================================
 *  Thermal-Structure Coupling
 * ================================================================ */

HALA_EXPORT hala_status_t hala_thermal_get_thermal_strain(
    const hala_thermal_field_t* field, double T_ref, double alpha,
    hala_array_t* thermal_strain);

HALA_EXPORT hala_status_t hala_thermal_apply_heat_generation(
    hala_thermal_solver_t* solver, const hala_array_t* heat_source);

#ifdef __cplusplus
}
#endif

#endif /* HALA_THERMAL_H */
