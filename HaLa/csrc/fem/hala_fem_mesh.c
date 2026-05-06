/**
 * hala_fem_mesh.c - FEM Mesh Implementation
 */
#include "hala_fem.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* Mesh Creation - 1D */

hala_status_t hala_fem_mesh_create_1d(
    int32_t num_elements,
    double x_min,
    double x_max,
    hala_fem_element_type_t element_type,
    hala_fem_mesh_t** mesh)
{
    if (!mesh || num_elements < 1 || x_max <= x_min) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    if (element_type != HALA_FEM_ELEMENT_P1_1D &&
        element_type != HALA_FEM_ELEMENT_P2_1D) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    hala_fem_mesh_t* m = (hala_fem_mesh_t*)calloc(1, sizeof(hala_fem_mesh_t));
    if (!m) {
        return HALA_STATUS_OUT_OF_MEMORY;
    }

    m->spatial_dim = 1;
    m->num_elements = num_elements;
    m->element_type = element_type;

    /* P1: 2 nodes per element, P2: 3 nodes per element */
    m->nodes_per_element = (element_type == HALA_FEM_ELEMENT_P1_1D) ? 2 : 3;

    /* Number of vertices */
    if (element_type == HALA_FEM_ELEMENT_P1_1D) {
        m->num_vertices = num_elements + 1;
    } else {
        m->num_vertices = 2 * num_elements + 1;
    }

    /* Boundary faces (endpoints) */
    m->num_boundary_faces = 2;

    *mesh = m;
    return HALA_STATUS_SUCCESS;
}

/* Mesh Creation - 2D Rectangle */

hala_status_t hala_fem_mesh_create_2d_rectangle(
    int32_t nx,
    int32_t ny,
    double x_min,
    double x_max,
    double y_min,
    double y_max,
    hala_fem_element_type_t element_type,
    hala_fem_mesh_t** mesh)
{
    if (!mesh || nx < 1 || ny < 1 || x_max <= x_min || y_max <= y_min) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    hala_fem_mesh_t* m = (hala_fem_mesh_t*)calloc(1, sizeof(hala_fem_mesh_t));
    if (!m) {
        return HALA_STATUS_OUT_OF_MEMORY;
    }

    m->spatial_dim = 2;
    m->element_type = element_type;

    /* For triangular mesh: 2 triangles per rectangle */
    if (element_type == HALA_FEM_ELEMENT_P1_TRI ||
        element_type == HALA_FEM_ELEMENT_P2_TRI) {
        m->num_elements = 2 * nx * ny;
        m->nodes_per_element = (element_type == HALA_FEM_ELEMENT_P1_TRI) ? 3 : 6;
        m->num_vertices = (nx + 1) * (ny + 1);
    }
    /* For quadrilateral mesh */
    else if (element_type == HALA_FEM_ELEMENT_Q1_QUAD ||
             element_type == HALA_FEM_ELEMENT_Q2_QUAD) {
        m->num_elements = nx * ny;
        m->nodes_per_element = (element_type == HALA_FEM_ELEMENT_Q1_QUAD) ? 4 : 9;
        m->num_vertices = (nx + 1) * (ny + 1);
    } else {
        free(m);
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    /* Boundary faces */
    m->num_boundary_faces = 2 * (nx + ny);

    *mesh = m;
    return HALA_STATUS_SUCCESS;
}

/* Mesh Creation - 3D Box */

hala_status_t hala_fem_mesh_create_3d_box(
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
    hala_fem_mesh_t** mesh)
{
    if (!mesh || nx < 1 || ny < 1 || nz < 1 ||
        x_max <= x_min || y_max <= y_min || z_max <= z_min) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    hala_fem_mesh_t* m = (hala_fem_mesh_t*)calloc(1, sizeof(hala_fem_mesh_t));
    if (!m) {
        return HALA_STATUS_OUT_OF_MEMORY;
    }

    m->spatial_dim = 3;
    m->element_type = element_type;

    /* For tetrahedral mesh: 6 tetrahedra per box */
    if (element_type == HALA_FEM_ELEMENT_P1_TET ||
        element_type == HALA_FEM_ELEMENT_P2_TET) {
        m->num_elements = 6 * nx * ny * nz;
        m->nodes_per_element = (element_type == HALA_FEM_ELEMENT_P1_TET) ? 4 : 10;
        m->num_vertices = (nx + 1) * (ny + 1) * (nz + 1);
    }
    /* For hexahedral mesh */
    else if (element_type == HALA_FEM_ELEMENT_Q1_HEX ||
             element_type == HALA_FEM_ELEMENT_Q2_HEX) {
        m->num_elements = nx * ny * nz;
        m->nodes_per_element = (element_type == HALA_FEM_ELEMENT_Q1_HEX) ? 8 : 27;
        m->num_vertices = (nx + 1) * (ny + 1) * (nz + 1);
    } else {
        free(m);
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    /* Boundary faces */
    m->num_boundary_faces = 2 * (nx * ny + ny * nz + nz * nx);

    *mesh = m;
    return HALA_STATUS_SUCCESS;
}

/* Mesh I/O */

hala_status_t hala_fem_mesh_load_from_file(
    const char* filename,
    hala_fem_mesh_t** mesh)
{
    if (!filename || !mesh) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    /* Placeholder for mesh file loading (e.g., Gmsh, VTK formats) */
    return HALA_STATUS_NOT_IMPLEMENTED;
}

/* Mesh Destruction */

hala_status_t hala_fem_mesh_destroy(hala_fem_mesh_t* mesh)
{
    if (!mesh) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    free(mesh);
    return HALA_STATUS_SUCCESS;
}

/* Mesh Refinement */

hala_status_t hala_fem_mesh_refine(
    const hala_fem_mesh_t* mesh,
    hala_fem_mesh_t** refined_mesh)
{
    if (!mesh || !refined_mesh) {
        return HALA_STATUS_INVALID_ARGUMENT;
    }

    /* Placeholder for uniform mesh refinement */
    return HALA_STATUS_NOT_IMPLEMENTED;
}

/* Utility Functions */

const char* hala_fem_element_type_name(hala_fem_element_type_t type)
{
    switch (type) {
        case HALA_FEM_ELEMENT_P1_1D: return "P1-1D";
        case HALA_FEM_ELEMENT_P2_1D: return "P2-1D";
        case HALA_FEM_ELEMENT_P1_TRI: return "P1-Triangle";
        case HALA_FEM_ELEMENT_P2_TRI: return "P2-Triangle";
        case HALA_FEM_ELEMENT_Q1_QUAD: return "Q1-Quadrilateral";
        case HALA_FEM_ELEMENT_Q2_QUAD: return "Q2-Quadrilateral";
        case HALA_FEM_ELEMENT_P1_TET: return "P1-Tetrahedron";
        case HALA_FEM_ELEMENT_P2_TET: return "P2-Tetrahedron";
        case HALA_FEM_ELEMENT_Q1_HEX: return "Q1-Hexahedron";
        case HALA_FEM_ELEMENT_Q2_HEX: return "Q2-Hexahedron";
        default: return "Unknown";
    }
}

int32_t hala_fem_element_num_nodes(hala_fem_element_type_t type)
{
    switch (type) {
        case HALA_FEM_ELEMENT_P1_1D: return 2;
        case HALA_FEM_ELEMENT_P2_1D: return 3;
        case HALA_FEM_ELEMENT_P1_TRI: return 3;
        case HALA_FEM_ELEMENT_P2_TRI: return 6;
        case HALA_FEM_ELEMENT_Q1_QUAD: return 4;
        case HALA_FEM_ELEMENT_Q2_QUAD: return 9;
        case HALA_FEM_ELEMENT_P1_TET: return 4;
        case HALA_FEM_ELEMENT_P2_TET: return 10;
        case HALA_FEM_ELEMENT_Q1_HEX: return 8;
        case HALA_FEM_ELEMENT_Q2_HEX: return 27;
        default: return 0;
    }
}

int32_t hala_fem_element_spatial_dim(hala_fem_element_type_t type)
{
    switch (type) {
        case HALA_FEM_ELEMENT_P1_1D:
        case HALA_FEM_ELEMENT_P2_1D:
            return 1;
        case HALA_FEM_ELEMENT_P1_TRI:
        case HALA_FEM_ELEMENT_P2_TRI:
        case HALA_FEM_ELEMENT_Q1_QUAD:
        case HALA_FEM_ELEMENT_Q2_QUAD:
            return 2;
        case HALA_FEM_ELEMENT_P1_TET:
        case HALA_FEM_ELEMENT_P2_TET:
        case HALA_FEM_ELEMENT_Q1_HEX:
        case HALA_FEM_ELEMENT_Q2_HEX:
            return 3;
        default:
            return 0;
    }
}
