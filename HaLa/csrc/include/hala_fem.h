/*
 * HaLa Scientific Computing Platform
 * Finite Element Method Module
 *
 * hala_fem.h - Public API for 2D FEM (Poisson & plane-stress elasticity)
 */

#ifndef HALA_FEM_H
#define HALA_FEM_H

#include <stdlib.h>

/* ------------------------------------------------------------------ */
/*  Data structures                                                    */
/* ------------------------------------------------------------------ */

/* Sparse matrix in CSR (Compressed Sparse Row) format */
typedef struct {
    int      rows;
    int      cols;
    int      nnz;        /* number of non-zeros                       */
    int     *row_ptr;    /* length rows+1                             */
    int     *col_idx;    /* length nnz                                */
    double  *vals;       /* length nnz                                */
} HalaSparseCSR;

/* Triangular mesh (linear P1 elements) */
typedef struct {
    int      n_nodes;
    int      n_elems;
    double  *x;          /* node x-coordinates, length n_nodes        */
    double  *y;          /* node y-coordinates, length n_nodes        */
    int     *elems;      /* element connectivity, 3*n_elems           */
    int     *boundary;   /* 1 if node is on boundary, else 0          */
} HalaMesh;

/* Complete FEM problem description */
typedef struct {
    HalaMesh       *mesh;
    HalaSparseCSR  *K;          /* global stiffness matrix            */
    double         *F;          /* global load vector                 */
    double         *u;          /* solution vector                    */
    int             dof;        /* total degrees of freedom           */
    double          E;          /* Young's modulus (elasticity)       */
    double          nu;         /* Poisson's ratio (elasticity)       */
} HalaFEMProblem;

/* ------------------------------------------------------------------ */
/*  Mesh generation                                                    */
/* ------------------------------------------------------------------ */

/* Generate a structured triangular mesh on [0,Lx] x [0,Ly].
 * nx, ny - number of subdivisions along each axis.                   */
HalaMesh *hala_fem_mesh_rect(int nx, int ny, double Lx, double Ly);

/* Free all memory owned by the mesh. */
void hala_fem_mesh_destroy(HalaMesh *mesh);

/* ------------------------------------------------------------------ */
/*  Sparse matrix helpers                                              */
/* ------------------------------------------------------------------ */

HalaSparseCSR *hala_fem_csr_create(int rows, int cols, int nnz);
void           hala_fem_csr_destroy(HalaSparseCSR *A);

/* ------------------------------------------------------------------ */
/*  Assembly - Poisson                                                 */
/* ------------------------------------------------------------------ */

/* Assemble stiffness matrix and load vector for -Laplacian u = f
 * with constant source term f.  Returns stiffness in *K_out and
 * load vector in *F_out (caller must free both).                     */
void hala_fem_assemble_poisson(const HalaMesh *mesh, double f,
                               HalaSparseCSR **K_out, double **F_out);

/* ------------------------------------------------------------------ */
/*  Assembly - 2D elasticity (plane stress)                            */
/* ------------------------------------------------------------------ */

/* Assemble stiffness matrix for plane-stress elasticity.
 * DOFs: 2 per node (ux, uy).  Returns stiffness in *K_out.          */
void hala_fem_assemble_elasticity(const HalaMesh *mesh, double E,
                                  double nu, HalaSparseCSR **K_out);

/* ------------------------------------------------------------------ */
/*  Boundary conditions                                                */
/* ------------------------------------------------------------------ */

/* Apply Dirichlet BCs by row/column zeroing (direct method).
 * bc_nodes - array of constrained DOF indices.
 * bc_values - prescribed values.  n_bc - count.                     */
void hala_fem_apply_dirichlet(HalaSparseCSR *K, double *F,
                              const int *bc_nodes,
                              const double *bc_values, int n_bc);

/* Apply Dirichlet BCs via penalty method (penalty = 1e20).           */
void hala_fem_apply_dirichlet_penalty(HalaSparseCSR *K, double *F,
                                      const int *bc_nodes,
                                      const double *bc_values, int n_bc);

/* ------------------------------------------------------------------ */
/*  Load vector helpers                                                */
/* ------------------------------------------------------------------ */

/* Add a point load at DOF `dof_idx` with magnitude `value`. */
void hala_fem_add_point_load(double *F, int dof_idx, double value);

/* Add Neumann BC (constant traction t) along boundary edge
 * defined by nodes n0 -> n1.  Contributes t*L/2 to each node.       */
void hala_fem_add_neumann(double *F, const HalaMesh *mesh,
                          int n0, int n1, double t);

/* ------------------------------------------------------------------ */
/*  Solver                                                             */
/* ------------------------------------------------------------------ */

/* Preconditioned Conjugate Gradient (Jacobi preconditioner).
 * Returns number of iterations performed.  Solution written to x.   */
int hala_fem_solve_cg(const HalaSparseCSR *K, const double *F,
                      double *x, int n, double tol, int max_iter);

/* ------------------------------------------------------------------ */
/*  Post-processing                                                    */
/* ------------------------------------------------------------------ */

/* Compute element stresses (sxx, syy, sxy) from displacement u.
 * stress_out must hold 3 * mesh->n_elems doubles.                   */
void hala_fem_stress(const HalaMesh *mesh, const double *u,
                     double E, double nu, double *stress_out);

/* Compute Von Mises stress per element.
 * vm_out must hold mesh->n_elems doubles.                           */
void hala_fem_von_mises(const double *stress, int n_elems,
                        double *vm_out);

/*
 * Phase-1 variational foundation packet surface.
 *
 * The historical FEM API remains available above, while the frozen
 * variational packet enters through the stable include root instead of the
 * legacy source-tree path.
 */
#include "hala_fem_variational_freeze.h"

#endif /* HALA_FEM_H */
