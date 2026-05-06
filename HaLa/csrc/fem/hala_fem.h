/**
 * hala_fem.h - Finite Element Method Module
 *
 * Document: HaLa-PLAN-16 (PDE/FEM and Multiphysics)
 * Purpose: Mesh data structures, finite element spaces, shape functions,
 *          numerical integration, matrix assembly, and FEM solvers.
 *
 * Upstream: linalg, sparse, pde, geometry
 * Downstream: multiphysics applications, structural analysis
 */
#ifndef HALA_FEM_H
#define HALA_FEM_H

#include "../include/hala_abi.h"
#include "../include/hala_array.h"
#include "../pde/hala_pde.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Element Types */
typedef enum hala_fem_element_type_t {
    HALA_FEM_ELEMENT_P1_1D = 0,     /* Linear 1D */
    HALA_FEM_ELEMENT_P2_1D = 1,     /* Quadratic 1D */
    HALA_FEM_ELEMENT_P1_TRI = 2,    /* Linear triangle */
    HALA_FEM_ELEMENT_P2_TRI = 3,    /* Quadratic triangle */
    HALA_FEM_ELEMENT_Q1_QUAD = 4,   /* Bilinear quadrilateral */
    HALA_FEM_ELEMENT_Q2_QUAD = 5,   /* Biquadratic quadrilateral */
    HALA_FEM_ELEMENT_P1_TET = 6,    /* Linear tetrahedron */
    HALA_FEM_ELEMENT_P2_TET = 7,    /* Quadratic tetrahedron */
    HALA_FEM_ELEMENT_Q1_HEX = 8,    /* Trilinear hexahedron */
    HALA_FEM_ELEMENT_Q2_HEX = 9     /* Triquadratic hexahedron */
} hala_fem_element_type_t;

/* Quadrature Rules */
typedef enum hala_fem_quadrature_t {
    HALA_FEM_QUAD_GAUSS_1 = 0,
    HALA_FEM_QUAD_GAUSS_2 = 1,
    HALA_FEM_QUAD_GAUSS_3 = 2,
    HALA_FEM_QUAD_GAUSS_4 = 3,
    HALA_FEM_QUAD_GAUSS_5 = 4
} hala_fem_quadrature_t;

/* Mesh Structure */
typedef struct hala_fem_mesh_t {
    int32_t spatial_dim;            /* 1, 2, or 3 */
    int32_t num_vertices;
    int32_t num_elements;
    int32_t num_boundary_faces;

    hala_array_t* vertices;         /* [num_vertices, spatial_dim] */
    hala_array_t* elements;         /* [num_elements, nodes_per_elem] */
    hala_array_t* boundary_faces;   /* [num_boundary_faces, nodes_per_face] */
    hala_array_t* boundary_markers; /* [num_boundary_faces] */

    hala_fem_element_type_t element_type;
    int32_t nodes_per_element;
} hala_fem_mesh_t;

/* Finite Element Space */
typedef struct hala_fem_space_t {
    hala_fem_mesh_t* mesh;
    hala_fem_element_type_t element_type;
    int32_t num_dofs;               /* Total degrees of freedom */
    int32_t dofs_per_node;          /* DOFs per node (1 for scalar) */

    hala_array_t* dof_map;          /* Element to global DOF mapping */
    hala_array_t* boundary_dofs;    /* Boundary DOF indices */
} hala_fem_space_t;

/* Quadrature Point Data */
typedef struct hala_fem_quadrature_data_t {
    hala_fem_quadrature_t rule;
    int32_t num_points;
    hala_array_t* points;           /* [num_points, spatial_dim] */
    hala_array_t* weights;          /* [num_points] */
} hala_fem_quadrature_data_t;

/* Shape Function Values */
typedef struct hala_fem_shape_functions_t {
    hala_array_t* values;           /* [num_quad_points, num_basis] */
    hala_array_t* gradients;        /* [num_quad_points, num_basis, spatial_dim] */
    hala_array_t* jacobians;        /* [num_elements, num_quad_points, spatial_dim, spatial_dim] */
    hala_array_t* det_jacobians;    /* [num_elements, num_quad_points] */
} hala_fem_shape_functions_t;

/* Assembly Context */
typedef struct hala_fem_assembly_t {
    hala_fem_space_t* space;
    hala_fem_quadrature_data_t* quadrature;
    hala_fem_shape_functions_t* shape_functions;

    void* stiffness_matrix;         /* Sparse matrix handle */
    void* mass_matrix;              /* Sparse matrix handle */
    hala_array_t* rhs_vector;       /* Right-hand side */

    int32_t parallel_assembly;      /* Enable parallel assembly */
    int32_t num_threads;
} hala_fem_assembly_t;

/* Mesh API */

HALA_EXPORT hala_status_t hala_fem_mesh_create_1d(
    int32_t num_elements,
    double x_min,
    double x_max,
    hala_fem_element_type_t element_type,
    hala_fem_mesh_t** mesh);

HALA_EXPORT hala_status_t hala_fem_mesh_create_2d_rectangle(
    int32_t nx,
    int32_t ny,
    double x_min,
    double x_max,
    double y_min,
    double y_max,
    hala_fem_element_type_t element_type,
    hala_fem_mesh_t** mesh);

HALA_EXPORT hala_status_t hala_fem_mesh_create_3d_box(
    int32_t nx,
    int32_t ny,
    int32_t nz,
    double x_min,
    double x_max,
    double y_min,
    double y_max,
    double z_min,
    double z_max,
    hala_fem_element_type_t element_type,
    hala_fem_mesh_t** mesh);

HALA_EXPORT hala_status_t hala_fem_mesh_load_from_file(
    const char* filename,
    hala_fem_mesh_t** mesh);

HALA_EXPORT hala_status_t hala_fem_mesh_destroy(
    hala_fem_mesh_t* mesh);

HALA_EXPORT hala_status_t hala_fem_mesh_refine(
    const hala_fem_mesh_t* mesh,
    hala_fem_mesh_t** refined_mesh);

/* Finite Element Space API */

HALA_EXPORT hala_status_t hala_fem_space_create(
    hala_fem_mesh_t* mesh,
    hala_fem_element_type_t element_type,
    int32_t dofs_per_node,
    hala_fem_space_t** space);

HALA_EXPORT hala_status_t hala_fem_space_destroy(
    hala_fem_space_t* space);

HALA_EXPORT hala_status_t hala_fem_space_get_num_dofs(
    const hala_fem_space_t* space,
    int32_t* num_dofs);

/* Quadrature API */

HALA_EXPORT hala_status_t hala_fem_quadrature_create(
    hala_fem_element_type_t element_type,
    hala_fem_quadrature_t rule,
    hala_fem_quadrature_data_t** quadrature);

HALA_EXPORT hala_status_t hala_fem_quadrature_destroy(
    hala_fem_quadrature_data_t* quadrature);

/* Shape Functions API */

HALA_EXPORT hala_status_t hala_fem_shape_functions_compute(
    const hala_fem_space_t* space,
    const hala_fem_quadrature_data_t* quadrature,
    hala_fem_shape_functions_t** shape_functions);

HALA_EXPORT hala_status_t hala_fem_shape_functions_destroy(
    hala_fem_shape_functions_t* shape_functions);

HALA_EXPORT hala_status_t hala_fem_shape_function_eval(
    hala_fem_element_type_t element_type,
    const double* xi,
    int32_t basis_index,
    double* value,
    double* gradient);

/* Assembly API */

HALA_EXPORT hala_status_t hala_fem_assembly_create(
    hala_fem_space_t* space,
    hala_fem_quadrature_data_t* quadrature,
    hala_fem_assembly_t** assembly);

HALA_EXPORT hala_status_t hala_fem_assembly_destroy(
    hala_fem_assembly_t* assembly);

HALA_EXPORT hala_status_t hala_fem_assemble_stiffness_matrix(
    hala_fem_assembly_t* assembly,
    const hala_array_t* diffusion_coeff);

HALA_EXPORT hala_status_t hala_fem_assemble_mass_matrix(
    hala_fem_assembly_t* assembly,
    const hala_array_t* density);

HALA_EXPORT hala_status_t hala_fem_assemble_rhs_vector(
    hala_fem_assembly_t* assembly,
    const hala_array_t* source_term);

HALA_EXPORT hala_status_t hala_fem_assemble_convection_matrix(
    hala_fem_assembly_t* assembly,
    const hala_array_t* velocity_field);

/* Boundary Condition Application */

HALA_EXPORT hala_status_t hala_fem_apply_dirichlet_bc(
    hala_fem_assembly_t* assembly,
    const hala_array_t* boundary_dofs,
    const hala_array_t* boundary_values);

HALA_EXPORT hala_status_t hala_fem_apply_neumann_bc(
    hala_fem_assembly_t* assembly,
    int32_t boundary_id,
    const hala_array_t* flux_values);

HALA_EXPORT hala_status_t hala_fem_apply_robin_bc(
    hala_fem_assembly_t* assembly,
    int32_t boundary_id,
    double alpha,
    double beta,
    const hala_array_t* boundary_values);

/* Solver Interface */

HALA_EXPORT hala_status_t hala_fem_solve_linear_system(
    const hala_fem_assembly_t* assembly,
    hala_array_t* solution);

HALA_EXPORT hala_status_t hala_fem_solve_pde(
    const hala_pde_problem_t* pde_problem,
    hala_fem_space_t* fem_space,
    hala_array_t** solution);

/* Post-processing */

HALA_EXPORT hala_status_t hala_fem_compute_error_l2(
    const hala_fem_space_t* space,
    const hala_array_t* numerical_solution,
    const hala_array_t* exact_solution,
    double* error);

HALA_EXPORT hala_status_t hala_fem_compute_error_h1(
    const hala_fem_space_t* space,
    const hala_array_t* numerical_solution,
    const hala_array_t* exact_solution,
    double* error);

HALA_EXPORT hala_status_t hala_fem_interpolate_to_points(
    const hala_fem_space_t* space,
    const hala_array_t* solution,
    const hala_array_t* points,
    hala_array_t* interpolated_values);

HALA_EXPORT hala_status_t hala_fem_export_vtk(
    const hala_fem_space_t* space,
    const hala_array_t* solution,
    const char* filename);

/* Utility Functions */

HALA_EXPORT const char* hala_fem_element_type_name(
    hala_fem_element_type_t type);

HALA_EXPORT int32_t hala_fem_element_num_nodes(
    hala_fem_element_type_t type);

HALA_EXPORT int32_t hala_fem_element_spatial_dim(
    hala_fem_element_type_t type);

#ifdef __cplusplus
}
#endif

#endif /* HALA_FEM_H */
