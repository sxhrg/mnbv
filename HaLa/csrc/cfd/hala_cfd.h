/**
 * hala_cfd.h - HaLa CFD Module Header
 *
 * Document: HaLa-PLAN-17 (CFD & Thermal Analysis)
 * Purpose: Computational Fluid Dynamics core definitions
 * Platform: Windows-first, cross-platform compatible
 */
#ifndef HALA_CFD_H
#define HALA_CFD_H

#include "../core/hala_runtime.h"
#include "../core/hala_array.h"
#include "../sparse/hala_sparse.h"
#include "../linalg/hala_linalg_foundation.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================
 *  CFD Domain & Mesh Types
 * ================================================================ */

typedef enum {
    HALA_CFD_CELL_TRI = 3,
    HALA_CFD_CELL_QUAD = 4,
    HALA_CFD_CELL_TET = 10,
    HALA_CFD_CELL_HEX = 12,
    HALA_CFD_CELL_PRISM = 13,
    HALA_CFD_CELL_PYRAMID = 14
} hala_cfd_cell_type_t;

typedef enum {
    HALA_CFD_BC_INLET,
    HALA_CFD_BC_OUTLET,
    HALA_CFD_BC_WALL,
    HALA_CFD_BC_SYMMETRY,
    HALA_CFD_BC_PERIODIC,
    HALA_CFD_BC_PRESSURE_INLET,
    HALA_CFD_BC_PRESSURE_OUTLET,
    HALA_CFD_BC_VELOCITY_INLET,
    HALA_CFD_BC_MASS_FLOW_INLET
} hala_cfd_bc_type_t;

typedef struct {
    int64_t ncells;
    int64_t nfaces;
    int64_t nnodes;
    int64_t nboundaries;

    hala_array_t* cell_centers;
    hala_array_t* cell_volumes;
    hala_array_t* face_areas;
    hala_array_t* face_normals;
    hala_array_t* face_centers;

    hala_array_t* cell_connectivity;
    hala_array_t* face_connectivity;
    hala_array_t* owner_cells;
    hala_array_t* neighbor_cells;

    int32_t refcount;
} hala_cfd_mesh_t;

typedef struct {
    hala_cfd_bc_type_t type;
    int64_t nfaces;
    hala_array_t* face_ids;

    double velocity[3];
    double pressure;
    double temperature;
    double mass_flow;

    char name[64];
} hala_cfd_boundary_t;

/* ================================================================
 *  CFD Field Variables
 * ================================================================ */

typedef struct {
    hala_array_t* velocity;
    hala_array_t* pressure;
    hala_array_t* temperature;
    hala_array_t* density;
    hala_array_t* viscosity;

    hala_array_t* turbulent_ke;
    hala_array_t* turbulent_epsilon;
    hala_array_t* turbulent_omega;

    int32_t refcount;
} hala_cfd_field_t;

/* ================================================================
 *  Turbulence Models
 * ================================================================ */

typedef enum {
    HALA_CFD_TURB_NONE,
    HALA_CFD_TURB_LAMINAR,
    HALA_CFD_TURB_K_EPSILON,
    HALA_CFD_TURB_K_OMEGA,
    HALA_CFD_TURB_K_OMEGA_SST,
    HALA_CFD_TURB_LES_SMAGORINSKY,
    HALA_CFD_TURB_LES_WALE
} hala_cfd_turbulence_model_t;

typedef struct {
    hala_cfd_turbulence_model_t model;

    double c_mu;
    double c_epsilon1;
    double c_epsilon2;
    double sigma_k;
    double sigma_epsilon;

    double beta_star;
    double beta;
    double sigma_omega;
    double alpha;

    double smagorinsky_cs;

    int32_t refcount;
} hala_cfd_turbulence_t;

/* ================================================================
 *  Solver Configuration
 * ================================================================ */

typedef enum {
    HALA_CFD_SOLVER_SIMPLE,
    HALA_CFD_SOLVER_SIMPLEC,
    HALA_CFD_SOLVER_PISO,
    HALA_CFD_SOLVER_PIMPLE
} hala_cfd_solver_type_t;

typedef enum {
    HALA_CFD_FLOW_INCOMPRESSIBLE,
    HALA_CFD_FLOW_COMPRESSIBLE
} hala_cfd_flow_type_t;

typedef struct {
    hala_cfd_solver_type_t solver_type;
    hala_cfd_flow_type_t flow_type;

    int32_t max_iterations;
    double tolerance;
    double under_relaxation_p;
    double under_relaxation_u;

    int32_t n_correctors;
    int32_t n_non_orthogonal_correctors;

    int32_t steady_state;
    double time_step;
    double end_time;

    int32_t refcount;
} hala_cfd_solver_config_t;

/* ================================================================
 *  CFD Solver State
 * ================================================================ */

typedef struct {
    hala_cfd_mesh_t* mesh;
    hala_cfd_field_t* field;
    hala_cfd_turbulence_t* turbulence;
    hala_cfd_solver_config_t* config;

    hala_cfd_boundary_t** boundaries;
    int32_t nboundaries;

    hala_sparse_t* momentum_matrix;
    hala_sparse_t* pressure_matrix;

    double current_time;
    int32_t iteration;
    double residual_u;
    double residual_v;
    double residual_w;
    double residual_p;

    int32_t refcount;
} hala_cfd_solver_t;

/* ================================================================
 *  Mesh Operations
 * ================================================================ */

HALA_EXPORT hala_cfd_mesh_t* hala_cfd_mesh_create(
    int64_t ncells, int64_t nfaces, int64_t nnodes);

HALA_EXPORT void hala_cfd_mesh_free(hala_cfd_mesh_t* mesh);

HALA_EXPORT hala_status_t hala_cfd_mesh_compute_geometry(
    hala_cfd_mesh_t* mesh, const hala_array_t* node_coords);

/* ================================================================
 *  Field Operations
 * ================================================================ */

HALA_EXPORT hala_cfd_field_t* hala_cfd_field_create(int64_t ncells);

HALA_EXPORT void hala_cfd_field_free(hala_cfd_field_t* field);

HALA_EXPORT hala_status_t hala_cfd_field_initialize(
    hala_cfd_field_t* field, double u0, double v0, double w0, double p0);

/* ================================================================
 *  Boundary Conditions
 * ================================================================ */

HALA_EXPORT hala_cfd_boundary_t* hala_cfd_boundary_create(
    hala_cfd_bc_type_t type, const char* name);

HALA_EXPORT void hala_cfd_boundary_free(hala_cfd_boundary_t* bc);

HALA_EXPORT hala_status_t hala_cfd_boundary_set_velocity(
    hala_cfd_boundary_t* bc, double u, double v, double w);

HALA_EXPORT hala_status_t hala_cfd_boundary_set_pressure(
    hala_cfd_boundary_t* bc, double p);

/* ================================================================
 *  Turbulence Models
 * ================================================================ */

HALA_EXPORT hala_cfd_turbulence_t* hala_cfd_turbulence_create(
    hala_cfd_turbulence_model_t model);

HALA_EXPORT void hala_cfd_turbulence_free(hala_cfd_turbulence_t* turb);

/* ================================================================
 *  Solver Configuration
 * ================================================================ */

HALA_EXPORT hala_cfd_solver_config_t* hala_cfd_solver_config_create(void);

HALA_EXPORT void hala_cfd_solver_config_free(hala_cfd_solver_config_t* config);

/* ================================================================
 *  CFD Solver
 * ================================================================ */

HALA_EXPORT hala_cfd_solver_t* hala_cfd_solver_create(
    hala_cfd_mesh_t* mesh, hala_cfd_solver_config_t* config);

HALA_EXPORT void hala_cfd_solver_free(hala_cfd_solver_t* solver);

HALA_EXPORT hala_status_t hala_cfd_solver_add_boundary(
    hala_cfd_solver_t* solver, hala_cfd_boundary_t* bc);

HALA_EXPORT hala_status_t hala_cfd_solver_initialize(
    hala_cfd_solver_t* solver);

HALA_EXPORT hala_status_t hala_cfd_solver_step(
    hala_cfd_solver_t* solver);

HALA_EXPORT hala_status_t hala_cfd_solver_run(
    hala_cfd_solver_t* solver);

/* ================================================================
 *  Navier-Stokes Equations
 * ================================================================ */

HALA_EXPORT hala_status_t hala_cfd_assemble_momentum(
    hala_cfd_solver_t* solver);

HALA_EXPORT hala_status_t hala_cfd_assemble_pressure(
    hala_cfd_solver_t* solver);

HALA_EXPORT hala_status_t hala_cfd_solve_momentum(
    hala_cfd_solver_t* solver);

HALA_EXPORT hala_status_t hala_cfd_solve_pressure(
    hala_cfd_solver_t* solver);

HALA_EXPORT hala_status_t hala_cfd_correct_velocity(
    hala_cfd_solver_t* solver);

/* ================================================================
 *  Finite Volume Method
 * ================================================================ */

HALA_EXPORT hala_status_t hala_cfd_fvm_gradient(
    const hala_cfd_mesh_t* mesh, const hala_array_t* phi, hala_array_t* grad_phi);

HALA_EXPORT hala_status_t hala_cfd_fvm_divergence(
    const hala_cfd_mesh_t* mesh, const hala_array_t* vec_field, hala_array_t* div_field);

HALA_EXPORT hala_status_t hala_cfd_fvm_laplacian(
    const hala_cfd_mesh_t* mesh, const hala_array_t* phi, hala_array_t* lapl_phi);

HALA_EXPORT hala_status_t hala_cfd_fvm_convection(
    const hala_cfd_mesh_t* mesh, const hala_array_t* velocity,
    const hala_array_t* phi, hala_array_t* conv_phi);

#ifdef __cplusplus
}
#endif

#endif /* HALA_CFD_H */
