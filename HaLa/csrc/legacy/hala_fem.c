/*
 * HaLa Scientific Computing Platform
 * Finite Element Method Module
 *
 * hala_fem.c — Implementation of 2D FEM for Poisson & plane-stress elasticity
 *
 * Supports:
 *   - Structured triangular mesh generation on rectangular domains
 *   - P1 (linear triangle) shape functions
 *   - Stiffness matrix assembly (Poisson & elasticity)
 *   - Load vector assembly (constant source, point loads, Neumann BCs)
 *   - Dirichlet BCs (direct & penalty methods)
 *   - Jacobi-preconditioned Conjugate Gradient solver
 *   - Stress recovery and Von Mises post-processing
 */

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#include "../include/hala_fem.h"

/* ================================================================== */
/*  Internal helpers                                                   */
/* ================================================================== */

/* Compute area of triangle with vertices (x0,y0), (x1,y1), (x2,y2). */
static double tri_area(double x0, double y0,
                       double x1, double y1,
                       double x2, double y2)
{
    return 0.5 * fabs((x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0));
}

/* Shape-function gradients for a linear triangle (constant per element).
 * dN[i][0] = dNi/dx,  dN[i][1] = dNi/dy   (i = 0,1,2)
 * Returns the element area.                                           */
static double tri_shape_grads(double x0, double y0,
                              double x1, double y1,
                              double x2, double y2,
                              double dN[3][2])
{
    double det = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
    double inv = 1.0 / det;

    /* dN1 = d(1-xi-eta)/d(x,y) */
    dN[0][0] = (y1 - y2) * inv;
    dN[0][1] = (x2 - x1) * inv;
    /* dN2 = d(xi)/d(x,y) */
    dN[1][0] = (y2 - y0) * inv;
    dN[1][1] = (x0 - x2) * inv;
    /* dN3 = d(eta)/d(x,y) */
    dN[2][0] = (y0 - y1) * inv;
    dN[2][1] = (x1 - x0) * inv;

    return 0.5 * fabs(det);
}

/* CSR matrix-vector product: y = A * x */
static void csr_matvec(const HalaSparseCSR *A, const double *x, double *y)
{
    int i, j;
    for (i = 0; i < A->rows; i++) {
        double s = 0.0;
        for (j = A->row_ptr[i]; j < A->row_ptr[i + 1]; j++)
            s += A->vals[j] * x[A->col_idx[j]];
        y[i] = s;
    }
}

/* Dot product of two vectors of length n. */
static double vec_dot(const double *a, const double *b, int n)
{
    double s = 0.0;
    int i;
    for (i = 0; i < n; i++)
        s += a[i] * b[i];
    return s;
}

/* y = a*x + y  (DAXPY) */
static void vec_axpy(double a, const double *x, double *y, int n)
{
    int i;
    for (i = 0; i < n; i++)
        y[i] += a * x[i];
}

/* ================================================================== */
/*  COO helper for assembly (converted to CSR after)                   */
/* ================================================================== */

typedef struct {
    int     capacity;
    int     size;
    int    *row;
    int    *col;
    double *val;
} COO;

static COO *coo_create(int capacity)
{
    COO *c = (COO *)malloc(sizeof(COO));
    c->capacity = capacity;
    c->size = 0;
    c->row = (int *)malloc(capacity * sizeof(int));
    c->col = (int *)malloc(capacity * sizeof(int));
    c->val = (double *)malloc(capacity * sizeof(double));
    return c;
}

static void coo_push(COO *c, int r, int col, double v)
{
    if (c->size == c->capacity) {
        c->capacity *= 2;
        c->row = (int *)realloc(c->row, c->capacity * sizeof(int));
        c->col = (int *)realloc(c->col, c->capacity * sizeof(int));
        c->val = (double *)realloc(c->val, c->capacity * sizeof(double));
    }
    c->row[c->size] = r;
    c->col[c->size] = col;
    c->val[c->size] = v;
    c->size++;
}

static void coo_destroy(COO *c)
{
    free(c->row);
    free(c->col);
    free(c->val);
    free(c);
}

/* Compare function for sorting COO entries by (row, col). */
typedef struct { int r, c; double v; } COOEntry;

static int coo_cmp(const void *a, const void *b)
{
    const COOEntry *ea = (const COOEntry *)a;
    const COOEntry *eb = (const COOEntry *)b;
    if (ea->r != eb->r) return ea->r - eb->r;
    return ea->c - eb->c;
}

/* Convert COO to CSR, summing duplicate entries. */
static HalaSparseCSR *coo_to_csr(COO *coo, int rows, int cols)
{
    int i, nnz;
    COOEntry *entries;
    HalaSparseCSR *A;

    /* Sort entries */
    entries = (COOEntry *)malloc(coo->size * sizeof(COOEntry));
    for (i = 0; i < coo->size; i++) {
        entries[i].r = coo->row[i];
        entries[i].c = coo->col[i];
        entries[i].v = coo->val[i];
    }
    qsort(entries, coo->size, sizeof(COOEntry), coo_cmp);

    /* Count unique entries (merge duplicates) */
    nnz = 0;
    for (i = 0; i < coo->size; i++) {
        if (i > 0 && entries[i].r == entries[i - 1].r &&
            entries[i].c == entries[i - 1].c) {
            continue;
        }
        nnz++;
    }

    A = hala_fem_csr_create(rows, cols, nnz);

    /* Fill CSR arrays */
    memset(A->row_ptr, 0, (rows + 1) * sizeof(int));
    {
        int pos = 0;
        int prev_r = -1, prev_c = -1;
        for (i = 0; i < coo->size; i++) {
            if (i > 0 && entries[i].r == prev_r && entries[i].c == prev_c) {
                A->vals[pos - 1] += entries[i].v;
            } else {
                A->col_idx[pos] = entries[i].c;
                A->vals[pos] = entries[i].v;
                A->row_ptr[entries[i].r + 1]++;
                pos++;
                prev_r = entries[i].r;
                prev_c = entries[i].c;
            }
        }
        /* Prefix sum for row_ptr */
        for (i = 0; i < rows; i++)
            A->row_ptr[i + 1] += A->row_ptr[i];
    }

    free(entries);
    return A;
}

/* ================================================================== */
/*  Sparse matrix helpers                                              */
/* ================================================================== */

HalaSparseCSR *hala_fem_csr_create(int rows, int cols, int nnz)
{
    HalaSparseCSR *A = (HalaSparseCSR *)malloc(sizeof(HalaSparseCSR));
    A->rows = rows;
    A->cols = cols;
    A->nnz = nnz;
    A->row_ptr = (int *)calloc(rows + 1, sizeof(int));
    A->col_idx = (int *)malloc(nnz * sizeof(int));
    A->vals = (double *)malloc(nnz * sizeof(double));
    return A;
}

void hala_fem_csr_destroy(HalaSparseCSR *A)
{
    if (!A) return;
    free(A->row_ptr);
    free(A->col_idx);
    free(A->vals);
    free(A);
}

/* Find the index of entry (row, col) in CSR.  Returns -1 if absent. */
static int csr_find(const HalaSparseCSR *A, int row, int col)
{
    int j;
    for (j = A->row_ptr[row]; j < A->row_ptr[row + 1]; j++) {
        if (A->col_idx[j] == col) return j;
    }
    return -1;
}

/* ================================================================== */
/*  Mesh generation                                                    */
/* ================================================================== */

HalaMesh *hala_fem_mesh_rect(int nx, int ny, double Lx, double Ly)
{
    int i, j, idx;
    double hx, hy;
    HalaMesh *m;

    if (nx < 1 || ny < 1) return NULL;

    m = (HalaMesh *)malloc(sizeof(HalaMesh));
    m->n_nodes = (nx + 1) * (ny + 1);
    m->n_elems = 2 * nx * ny;

    m->x = (double *)malloc(m->n_nodes * sizeof(double));
    m->y = (double *)malloc(m->n_nodes * sizeof(double));
    m->elems = (int *)malloc(3 * m->n_elems * sizeof(int));
    m->boundary = (int *)calloc(m->n_nodes, sizeof(int));

    hx = Lx / nx;
    hy = Ly / ny;

    /* Generate nodes row by row */
    for (j = 0; j <= ny; j++) {
        for (i = 0; i <= nx; i++) {
            idx = j * (nx + 1) + i;
            m->x[idx] = i * hx;
            m->y[idx] = j * hy;

            /* Mark boundary nodes */
            if (i == 0 || i == nx || j == 0 || j == ny)
                m->boundary[idx] = 1;
        }
    }

    /* Generate triangular elements.
     * Each quad (i,j)-(i+1,j)-(i+1,j+1)-(i,j+1) is split into
     * two triangles along the diagonal (i,j)-(i+1,j+1).
     *
     *  n2---n3          Triangle 0: n0, n1, n3
     *  | \ |            Triangle 1: n0, n3, n2
     *  n0---n1
     */
    for (j = 0; j < ny; j++) {
        for (i = 0; i < nx; i++) {
            int n0 = j * (nx + 1) + i;
            int n1 = n0 + 1;
            int n2 = n0 + (nx + 1);
            int n3 = n2 + 1;
            int e = 2 * (j * nx + i);

            m->elems[3 * e + 0] = n0;
            m->elems[3 * e + 1] = n1;
            m->elems[3 * e + 2] = n3;

            m->elems[3 * (e + 1) + 0] = n0;
            m->elems[3 * (e + 1) + 1] = n3;
            m->elems[3 * (e + 1) + 2] = n2;
        }
    }

    return m;
}

void hala_fem_mesh_destroy(HalaMesh *mesh)
{
    if (!mesh) return;
    free(mesh->x);
    free(mesh->y);
    free(mesh->elems);
    free(mesh->boundary);
    free(mesh);
}

/* ================================================================== */
/*  Assembly — Poisson (-Laplacian u = f)                              */
/* ================================================================== */

void hala_fem_assemble_poisson(const HalaMesh *mesh, double f,
                               HalaSparseCSR **K_out, double **F_out)
{
    int e, i, j, n = mesh->n_nodes;
    double *F;
    COO *coo;

    /* Estimate: each element contributes 9 entries (3x3 local matrix) */
    coo = coo_create(9 * mesh->n_elems);
    F = (double *)calloc(n, sizeof(double));

    for (e = 0; e < mesh->n_elems; e++) {
        int *el = mesh->elems + 3 * e;
        double dN[3][2], area, ke;

        area = tri_shape_grads(mesh->x[el[0]], mesh->y[el[0]],
                               mesh->x[el[1]], mesh->y[el[1]],
                               mesh->x[el[2]], mesh->y[el[2]], dN);

        /* Element stiffness: Ke_ij = area * (dNi . dNj) */
        for (i = 0; i < 3; i++) {
            for (j = 0; j < 3; j++) {
                ke = area * (dN[i][0] * dN[j][0] + dN[i][1] * dN[j][1]);
                coo_push(coo, el[i], el[j], ke);
            }
        }

        /* Load vector: Fe_i = f * area / 3 */
        for (i = 0; i < 3; i++)
            F[el[i]] += f * area / 3.0;
    }

    *K_out = coo_to_csr(coo, n, n);
    *F_out = F;
    coo_destroy(coo);
}

/* ================================================================== */
/*  Assembly — 2D elasticity (plane stress)                            */
/* ================================================================== */

/*
 * Plane stress constitutive matrix D (3x3):
 *
 *         E        [ 1   nu   0          ]
 * D = --------- *  [ nu  1    0          ]
 *     1 - nu^2     [ 0   0   (1-nu)/2    ]
 */

void hala_fem_assemble_elasticity(const HalaMesh *mesh, double E,
                                  double nu, HalaSparseCSR **K_out)
{
    int e, i, j, p, q;
    int ndof = 2 * mesh->n_nodes;
    double D[3][3];
    double coeff;
    COO *coo;

    /* Build D matrix */
    coeff = E / (1.0 - nu * nu);
    memset(D, 0, sizeof(D));
    D[0][0] = coeff;
    D[0][1] = coeff * nu;
    D[1][0] = coeff * nu;
    D[1][1] = coeff;
    D[2][2] = coeff * (1.0 - nu) / 2.0;

    coo = coo_create(36 * mesh->n_elems);  /* 6x6 per element */

    for (e = 0; e < mesh->n_elems; e++) {
        int *el = mesh->elems + 3 * e;
        double dN[3][2], area;
        double B[3][6];   /* strain-displacement matrix */
        double Ke[6][6];

        area = tri_shape_grads(mesh->x[el[0]], mesh->y[el[0]],
                               mesh->x[el[1]], mesh->y[el[1]],
                               mesh->x[el[2]], mesh->y[el[2]], dN);

        /* Build B matrix:
         * B = [ dN1/dx   0      dN2/dx   0      dN3/dx   0     ]
         *     [ 0        dN1/dy 0        dN2/dy 0        dN3/dy ]
         *     [ dN1/dy   dN1/dx dN2/dy   dN2/dx dN3/dy   dN3/dx]
         */
        memset(B, 0, sizeof(B));
        for (i = 0; i < 3; i++) {
            B[0][2 * i]     = dN[i][0];
            B[1][2 * i + 1] = dN[i][1];
            B[2][2 * i]     = dN[i][1];
            B[2][2 * i + 1] = dN[i][0];
        }

        /* Ke = area * B^T * D * B */
        memset(Ke, 0, sizeof(Ke));
        for (i = 0; i < 6; i++) {
            for (j = 0; j < 6; j++) {
                double s = 0.0;
                for (p = 0; p < 3; p++)
                    for (q = 0; q < 3; q++)
                        s += B[p][i] * D[p][q] * B[q][j];
                Ke[i][j] = area * s;
            }
        }

        /* Scatter into global matrix */
        {
            int gdof[6];
            for (i = 0; i < 3; i++) {
                gdof[2 * i]     = 2 * el[i];
                gdof[2 * i + 1] = 2 * el[i] + 1;
            }
            for (i = 0; i < 6; i++)
                for (j = 0; j < 6; j++)
                    coo_push(coo, gdof[i], gdof[j], Ke[i][j]);
        }
    }

    *K_out = coo_to_csr(coo, ndof, ndof);
    coo_destroy(coo);
}

/* ================================================================== */
/*  Boundary conditions                                                */
/* ================================================================== */

void hala_fem_apply_dirichlet(HalaSparseCSR *K, double *F,
                              const int *bc_nodes,
                              const double *bc_values, int n_bc)
{
    int b, j, idx;

    for (b = 0; b < n_bc; b++) {
        int node = bc_nodes[b];
        double val = bc_values[b];

        /* Zero out the row except diagonal */
        for (j = K->row_ptr[node]; j < K->row_ptr[node + 1]; j++) {
            if (K->col_idx[j] == node) {
                K->vals[j] = 1.0;
            } else {
                /* Modify RHS for symmetry: F[col] -= K[node][col]*val */
                F[K->col_idx[j]] -= K->vals[j] * val;
                K->vals[j] = 0.0;
            }
        }

        /* Zero out the column entries (for symmetry) */
        {
            int r;
            for (r = 0; r < K->rows; r++) {
                if (r == node) continue;
                idx = csr_find(K, r, node);
                if (idx >= 0) {
                    K->vals[idx] = 0.0;
                }
            }
        }

        F[node] = val;
    }
}

void hala_fem_apply_dirichlet_penalty(HalaSparseCSR *K, double *F,
                                      const int *bc_nodes,
                                      const double *bc_values, int n_bc)
{
    int b, idx;
    double penalty = 1.0e20;

    for (b = 0; b < n_bc; b++) {
        int node = bc_nodes[b];
        idx = csr_find(K, node, node);
        if (idx >= 0)
            K->vals[idx] += penalty;
        F[node] += penalty * bc_values[b];
    }
}

/* ================================================================== */
/*  Load vector helpers                                                */
/* ================================================================== */

void hala_fem_add_point_load(double *F, int dof_idx, double value)
{
    F[dof_idx] += value;
}

void hala_fem_add_neumann(double *F, const HalaMesh *mesh,
                          int n0, int n1, double t)
{
    double dx = mesh->x[n1] - mesh->x[n0];
    double dy = mesh->y[n1] - mesh->y[n0];
    double L = sqrt(dx * dx + dy * dy);
    double contrib = t * L / 2.0;

    F[n0] += contrib;
    F[n1] += contrib;
}

/* ================================================================== */
/*  Solver — Jacobi-preconditioned Conjugate Gradient                  */
/* ================================================================== */

int hala_fem_solve_cg(const HalaSparseCSR *K, const double *F,
                      double *x, int n, double tol, int max_iter)
{
    double *r, *z, *p, *Ap, *M_inv;
    double rz, rz_new, alpha, beta, rnorm, bnorm;
    int iter, i, j;

    r     = (double *)malloc(n * sizeof(double));
    z     = (double *)malloc(n * sizeof(double));
    p     = (double *)malloc(n * sizeof(double));
    Ap    = (double *)malloc(n * sizeof(double));
    M_inv = (double *)malloc(n * sizeof(double));

    /* Jacobi preconditioner: M_inv = 1 / diag(K) */
    for (i = 0; i < n; i++) {
        double diag = 0.0;
        for (j = K->row_ptr[i]; j < K->row_ptr[i + 1]; j++) {
            if (K->col_idx[j] == i) {
                diag = K->vals[j];
                break;
            }
        }
        M_inv[i] = (fabs(diag) > 1e-30) ? 1.0 / diag : 1.0;
    }

    /* Initial guess x = 0 */
    memset(x, 0, n * sizeof(double));

    /* r = F - K*x = F (since x=0) */
    memcpy(r, F, n * sizeof(double));

    /* z = M_inv * r */
    for (i = 0; i < n; i++)
        z[i] = M_inv[i] * r[i];

    /* p = z */
    memcpy(p, z, n * sizeof(double));

    rz = vec_dot(r, z, n);
    bnorm = sqrt(vec_dot(F, F, n));
    if (bnorm < 1e-30) bnorm = 1.0;

    for (iter = 0; iter < max_iter; iter++) {
        /* Ap = K * p */
        csr_matvec(K, p, Ap);

        alpha = rz / vec_dot(p, Ap, n);

        /* x = x + alpha * p */
        vec_axpy(alpha, p, x, n);

        /* r = r - alpha * Ap */
        vec_axpy(-alpha, Ap, r, n);

        rnorm = sqrt(vec_dot(r, r, n));
        if (rnorm / bnorm < tol) {
            iter++;
            break;
        }

        /* z = M_inv * r */
        for (i = 0; i < n; i++)
            z[i] = M_inv[i] * r[i];

        rz_new = vec_dot(r, z, n);
        beta = rz_new / rz;
        rz = rz_new;

        /* p = z + beta * p */
        for (i = 0; i < n; i++)
            p[i] = z[i] + beta * p[i];
    }

    free(r);
    free(z);
    free(p);
    free(Ap);
    free(M_inv);

    return iter;
}

/* ================================================================== */
/*  Post-processing                                                    */
/* ================================================================== */

void hala_fem_stress(const HalaMesh *mesh, const double *u,
                     double E, double nu, double *stress_out)
{
    int e, i;
    double D[3][3], coeff;

    /* Build D matrix (plane stress) */
    coeff = E / (1.0 - nu * nu);
    memset(D, 0, sizeof(D));
    D[0][0] = coeff;
    D[0][1] = coeff * nu;
    D[1][0] = coeff * nu;
    D[1][1] = coeff;
    D[2][2] = coeff * (1.0 - nu) / 2.0;

    for (e = 0; e < mesh->n_elems; e++) {
        int *el = mesh->elems + 3 * e;
        double dN[3][2], B[3][6], strain[3], ue[6];

        tri_shape_grads(mesh->x[el[0]], mesh->y[el[0]],
                        mesh->x[el[1]], mesh->y[el[1]],
                        mesh->x[el[2]], mesh->y[el[2]], dN);

        /* Build B matrix */
        memset(B, 0, sizeof(B));
        for (i = 0; i < 3; i++) {
            B[0][2 * i]     = dN[i][0];
            B[1][2 * i + 1] = dN[i][1];
            B[2][2 * i]     = dN[i][1];
            B[2][2 * i + 1] = dN[i][0];
        }

        /* Gather element displacements */
        for (i = 0; i < 3; i++) {
            ue[2 * i]     = u[2 * el[i]];
            ue[2 * i + 1] = u[2 * el[i] + 1];
        }

        /* strain = B * ue */
        {
            int k;
            for (i = 0; i < 3; i++) {
                strain[i] = 0.0;
                for (k = 0; k < 6; k++)
                    strain[i] += B[i][k] * ue[k];
            }
        }

        /* stress = D * strain */
        {
            int k;
            for (i = 0; i < 3; i++) {
                double s = 0.0;
                for (k = 0; k < 3; k++)
                    s += D[i][k] * strain[k];
                stress_out[3 * e + i] = s;
            }
        }
    }
}

void hala_fem_von_mises(const double *stress, int n_elems, double *vm_out)
{
    int e;
    for (e = 0; e < n_elems; e++) {
        double sxx = stress[3 * e + 0];
        double syy = stress[3 * e + 1];
        double sxy = stress[3 * e + 2];

        /* Von Mises: sqrt(sxx^2 - sxx*syy + syy^2 + 3*sxy^2) */
        vm_out[e] = sqrt(sxx * sxx - sxx * syy + syy * syy + 3.0 * sxy * sxy);
    }
}
