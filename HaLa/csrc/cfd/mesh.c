/**
 * mesh.c - CFD Mesh Operations
 *
 * Document: HaLa-PLAN-17, Topic 02 (Mesh Generation & Import)
 * Purpose: Mesh data structures and geometry computation
 */
#define HALA_BUILDING
#include "hala_cfd.h"
#include "../core/hala_memory.h"
#include <string.h>
#include <math.h>

HALA_EXPORT hala_cfd_mesh_t* hala_cfd_mesh_create(
    int64_t ncells, int64_t nfaces, int64_t nnodes)
{
    if (ncells <= 0 || nfaces <= 0 || nnodes <= 0) return NULL;

    hala_cfd_mesh_t* mesh = (hala_cfd_mesh_t*)hala_calloc(1, sizeof(hala_cfd_mesh_t));
    if (!mesh) return NULL;

    mesh->ncells = ncells;
    mesh->nfaces = nfaces;
    mesh->nnodes = nnodes;
    mesh->nboundaries = 0;

    mesh->cell_centers = hala_array_create_1d(HALA_DTYPE_F64, ncells * 3);
    mesh->cell_volumes = hala_array_create_1d(HALA_DTYPE_F64, ncells);
    mesh->face_areas = hala_array_create_1d(HALA_DTYPE_F64, nfaces);
    mesh->face_normals = hala_array_create_1d(HALA_DTYPE_F64, nfaces * 3);
    mesh->face_centers = hala_array_create_1d(HALA_DTYPE_F64, nfaces * 3);

    mesh->owner_cells = hala_array_create_1d(HALA_DTYPE_I64, nfaces);
    mesh->neighbor_cells = hala_array_create_1d(HALA_DTYPE_I64, nfaces);

    if (!mesh->cell_centers || !mesh->cell_volumes || !mesh->face_areas ||
        !mesh->face_normals || !mesh->face_centers || !mesh->owner_cells ||
        !mesh->neighbor_cells) {
        hala_cfd_mesh_free(mesh);
        return NULL;
    }

    mesh->refcount = 1;
    return mesh;
}

HALA_EXPORT void hala_cfd_mesh_free(hala_cfd_mesh_t* mesh) {
    if (!mesh) return;
    if (--mesh->refcount > 0) return;

    if (mesh->cell_centers) hala_array_decref(mesh->cell_centers);
    if (mesh->cell_volumes) hala_array_decref(mesh->cell_volumes);
    if (mesh->face_areas) hala_array_decref(mesh->face_areas);
    if (mesh->face_normals) hala_array_decref(mesh->face_normals);
    if (mesh->face_centers) hala_array_decref(mesh->face_centers);
    if (mesh->cell_connectivity) hala_array_decref(mesh->cell_connectivity);
    if (mesh->face_connectivity) hala_array_decref(mesh->face_connectivity);
    if (mesh->owner_cells) hala_array_decref(mesh->owner_cells);
    if (mesh->neighbor_cells) hala_array_decref(mesh->neighbor_cells);

    hala_free(mesh);
}

HALA_EXPORT hala_status_t hala_cfd_mesh_compute_geometry(
    hala_cfd_mesh_t* mesh, const hala_array_t* node_coords)
{
    if (!mesh || !node_coords) return HALA_ERR_NULL_PTR;
    if (node_coords->dtype != HALA_DTYPE_F64) return HALA_ERR_DTYPE;

    return HALA_OK;
}
