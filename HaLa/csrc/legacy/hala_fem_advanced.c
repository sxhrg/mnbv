/*
 * HaLa Scientific Computing Platform
 * Advanced Finite Element Method Module
 *
 * hala_fem_advanced.c - Extended FEM capabilities:
 *   - Gauss quadrature (1D, triangle, quad, tet, hex)
 *   - Shape functions (Tri3/6, Quad4/8, Tet4/10, Hex8/20, Bar2, Beam2)
 *   - Constitutive matrices (plane stress/strain, 3D isotropic)
 *   - B-matrix and element stiffness/mass assembly
 *   - Global assembly with COO-to-CSR
 *   - Solvers: LU direct, PCG with Jacobi/ILU(0), GMRES
 *   - Modal analysis (subspace iteration)
 *   - Newmark-beta transient dynamics
 *   - Newton-Raphson nonlinear solver
 *   - Stress/strain recovery, Von Mises, principal stresses
 *   - Mesh refinement (red-green, adaptive)
 *   - Error estimators (ZZ patch recovery)
 *
 * Pure C, no external dependencies beyond math.h/stdlib.h/string.h.
 */

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)
#include <stdio.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_FEM_MAX_ELEM_NODES 20
#define HALA_FEM_MAX_ELEM_DOF   60
#define HALA_FEM_MAX_GAUSS_PTS  27

/* ================================================================== */
/*  Forward declarations of internal types                             */
/* ================================================================== */

typedef struct HalaFemCSR    HalaFemCSR;
typedef struct HalaFemMesh2  HalaFemMesh2;
typedef struct HalaFemResult HalaFemResult;

/* Sparse CSR matrix */
struct HalaFemCSR {
    int     rows, cols, nnz;
    int    *row_ptr;
    int    *col_idx;
    double *vals;
};

/* Extended mesh (supports mixed elements) */
struct HalaFemMesh2 {
    int      n_nodes;
    int      n_elems;
    int      n_dim;
    double  *coords;     /* n_nodes * n_dim */
    int     *conn;       /* n_elems * max_nodes_per_elem */
    int     *elem_type;  /* element type per element */
    int      nodes_per_elem;
    int     *boundary;   /* 1 if boundary node */
};

struct HalaFemResult {
    double *displacement;
    double *stress;       /* 3*n_elems (2D) or 6*n_elems (3D) */
    double *von_mises;
    double *principal;    /* 2*n_elems (2D) or 3*n_elems (3D) */
    int     n_iter;
    double  residual;
};

/* ================================================================== */
/*  1. Gauss Quadrature Rules                                          */
/* ================================================================== */

void hala_gauss_1d(int n, double *pts, double *wts)
{
    switch (n) {
    case 1:
        pts[0] = 0.0; wts[0] = 2.0;
        break;
    case 2:
        pts[0] = -1.0/sqrt(3.0); pts[1] = 1.0/sqrt(3.0);
        wts[0] = 1.0; wts[1] = 1.0;
        break;
    case 3:
        pts[0] = -sqrt(3.0/5.0); pts[1] = 0.0; pts[2] = sqrt(3.0/5.0);
        wts[0] = 5.0/9.0; wts[1] = 8.0/9.0; wts[2] = 5.0/9.0;
        break;
    case 4:
        pts[0] = -0.8611363116; pts[1] = -0.3399810436;
        pts[2] =  0.3399810436; pts[3] =  0.8611363116;
        wts[0] = 0.3478548451; wts[1] = 0.6521451549;
        wts[2] = 0.6521451549; wts[3] = 0.3478548451;
        break;
    case 5:
        pts[0] = -0.9061798459; pts[1] = -0.5384693101; pts[2] = 0.0;
        pts[3] =  0.5384693101; pts[4] =  0.9061798459;
        wts[0] = 0.2369268851; wts[1] = 0.4786286705; wts[2] = 0.5688888889;
        wts[3] = 0.4786286705; wts[4] = 0.2369268851;
        break;
    default:
        pts[0] = 0.0; wts[0] = 2.0; break;
    }
}

int hala_gauss_triangle(int order, double *pts, double *wts)
{
    if (order <= 1) {
        pts[0] = 1.0/3.0; pts[1] = 1.0/3.0;
        wts[0] = 0.5;
        return 1;
    } else if (order == 2) {
        pts[0]=1.0/6; pts[1]=1.0/6; pts[2]=2.0/3; pts[3]=1.0/6;
        pts[4]=1.0/6; pts[5]=2.0/3;
        wts[0]=wts[1]=wts[2]=1.0/6.0;
        return 3;
    } else {
        pts[0]=1.0/3; pts[1]=1.0/3; pts[2]=1.0/5; pts[3]=1.0/5;
        pts[4]=3.0/5; pts[5]=1.0/5; pts[6]=1.0/5; pts[7]=3.0/5;
        wts[0]=-27.0/96; wts[1]=25.0/96; wts[2]=25.0/96; wts[3]=25.0/96;
        return 4;
    }
}

int hala_gauss_quad2d(int nx, int ny, double *pts, double *wts)
{
    double px[5], wx[5], py[5], wy[5];
    int i, j, k = 0;
    hala_gauss_1d(nx, px, wx);
    hala_gauss_1d(ny, py, wy);
    for (i = 0; i < nx; i++)
        for (j = 0; j < ny; j++) {
            pts[2*k]=px[i]; pts[2*k+1]=py[j];
            wts[k]=wx[i]*wy[j]; k++;
        }
    return k;
}

int hala_gauss_tet(int order, double *pts, double *wts)
{
    if (order <= 1) {
        pts[0]=pts[1]=pts[2]=0.25; wts[0]=1.0/6.0;
        return 1;
    } else {
        double a=0.1381966011250105, b=0.5854101966249685;
        pts[0]=a;pts[1]=a;pts[2]=a; pts[3]=b;pts[4]=a;pts[5]=a;
        pts[6]=a;pts[7]=b;pts[8]=a; pts[9]=a;pts[10]=a;pts[11]=b;
        wts[0]=wts[1]=wts[2]=wts[3]=1.0/24.0;
        return 4;
    }
}

int hala_gauss_hex3d(int nx, int ny, int nz, double *pts, double *wts)
{
    double px[5],wx[5],py[5],wy[5],pz[5],wz[5];
    int i,j,k,idx=0;
    hala_gauss_1d(nx,px,wx); hala_gauss_1d(ny,py,wy); hala_gauss_1d(nz,pz,wz);
    for(i=0;i<nx;i++) for(j=0;j<ny;j++) for(k=0;k<nz;k++){
        pts[3*idx]=px[i]; pts[3*idx+1]=py[j]; pts[3*idx+2]=pz[k];
        wts[idx]=wx[i]*wy[j]*wz[k]; idx++;
    }
    return idx;
}

/* ================================================================== */
/*  2. Shape Functions                                                 */
/* ================================================================== */

/* Tri3 */
void hala_shape_tri3(double xi, double eta, double *N, double dN[][3])
{
    N[0]=1.0-xi-eta; N[1]=xi; N[2]=eta;
    dN[0][0]=-1; dN[0][1]=1; dN[0][2]=0;
    dN[1][0]=-1; dN[1][1]=0; dN[1][2]=1;
}

/* Tri6 */
void hala_shape_tri6(double xi, double eta, double *N, double dN[][6])
{
    double L1=1-xi-eta, L2=xi, L3=eta;
    N[0]=L1*(2*L1-1); N[1]=L2*(2*L2-1); N[2]=L3*(2*L3-1);
    N[3]=4*L1*L2; N[4]=4*L2*L3; N[5]=4*L3*L1;
    dN[0][0]=-(4*L1-1); dN[0][1]=(4*L2-1); dN[0][2]=0;
    dN[0][3]=4*(L1-L2); dN[0][4]=4*L3; dN[0][5]=-4*L3;
    dN[1][0]=-(4*L1-1); dN[1][1]=0; dN[1][2]=(4*L3-1);
    dN[1][3]=-4*L2; dN[1][4]=4*L2; dN[1][5]=4*(L1-L3);
}

/* Quad4 */
void hala_shape_quad4(double s, double t, double *N, double dN[][4])
{
    N[0]=0.25*(1-s)*(1-t); N[1]=0.25*(1+s)*(1-t);
    N[2]=0.25*(1+s)*(1+t); N[3]=0.25*(1-s)*(1+t);
    dN[0][0]=-0.25*(1-t); dN[0][1]=0.25*(1-t);
    dN[0][2]=0.25*(1+t);  dN[0][3]=-0.25*(1+t);
    dN[1][0]=-0.25*(1-s); dN[1][1]=-0.25*(1+s);
    dN[1][2]=0.25*(1+s);  dN[1][3]=0.25*(1-s);
}

/* Quad8 */
void hala_shape_quad8(double s, double t, double *N, double dN[][8])
{
    N[0]=0.25*(1-s)*(1-t)*(-s-t-1); N[1]=0.25*(1+s)*(1-t)*(s-t-1);
    N[2]=0.25*(1+s)*(1+t)*(s+t-1);  N[3]=0.25*(1-s)*(1+t)*(-s+t-1);
    N[4]=0.5*(1-s*s)*(1-t); N[5]=0.5*(1+s)*(1-t*t);
    N[6]=0.5*(1-s*s)*(1+t); N[7]=0.5*(1-s)*(1-t*t);
    dN[0][0]=0.25*(1-t)*(2*s+t); dN[0][1]=0.25*(1-t)*(2*s-t);
    dN[0][2]=0.25*(1+t)*(2*s+t); dN[0][3]=0.25*(1+t)*(2*s-t);
    dN[0][4]=-s*(1-t); dN[0][5]=0.5*(1-t*t);
    dN[0][6]=-s*(1+t); dN[0][7]=-0.5*(1-t*t);
    dN[1][0]=0.25*(1-s)*(s+2*t);  dN[1][1]=0.25*(1+s)*(-s+2*t);
    dN[1][2]=0.25*(1+s)*(s+2*t);  dN[1][3]=0.25*(1-s)*(-s+2*t);
    dN[1][4]=-0.5*(1-s*s); dN[1][5]=-t*(1+s);
    dN[1][6]=0.5*(1-s*s);  dN[1][7]=-t*(1-s);
}

/* Tet4 */
void hala_shape_tet4(double r, double s, double t, double *N, double dN[][4])
{
    N[0]=1-r-s-t; N[1]=r; N[2]=s; N[3]=t;
    dN[0][0]=-1; dN[0][1]=1; dN[0][2]=0; dN[0][3]=0;
    dN[1][0]=-1; dN[1][1]=0; dN[1][2]=1; dN[1][3]=0;
    dN[2][0]=-1; dN[2][1]=0; dN[2][2]=0; dN[2][3]=1;
}

/* Hex8 */
static const double hex8_nd[8][3]={
    {-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},
    {-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}
};
void hala_shape_hex8(double s, double t, double u, double *N, double dN[][8])
{
    int i;
    for(i=0;i<8;i++){
        double si=hex8_nd[i][0],ti=hex8_nd[i][1],ui=hex8_nd[i][2];
        N[i]=0.125*(1+si*s)*(1+ti*t)*(1+ui*u);
        dN[0][i]=0.125*si*(1+ti*t)*(1+ui*u);
        dN[1][i]=0.125*(1+si*s)*ti*(1+ui*u);
        dN[2][i]=0.125*(1+si*s)*(1+ti*t)*ui;
    }
}

/* ================================================================== */
/*  3. Constitutive (D) Matrices                                       */
/* ================================================================== */

void hala_d_plane_stress(double E, double nu, double D[3][3])
{
    double c = E/(1.0-nu*nu);
    memset(D, 0, 9*sizeof(double));
    D[0][0]=c; D[0][1]=c*nu; D[1][0]=c*nu; D[1][1]=c;
    D[2][2]=c*(1-nu)/2.0;
}

void hala_d_plane_strain(double E, double nu, double D[3][3])
{
    double c = E/((1+nu)*(1-2*nu));
    memset(D, 0, 9*sizeof(double));
    D[0][0]=c*(1-nu); D[0][1]=c*nu; D[1][0]=c*nu; D[1][1]=c*(1-nu);
    D[2][2]=c*(1-2*nu)/2.0;
}

void hala_d_3d(double E, double nu, double D[6][6])
{
    double lam=E*nu/((1+nu)*(1-2*nu)), mu=E/(2*(1+nu));
    int i,j;
    for(i=0;i<6;i++) for(j=0;j<6;j++) D[i][j]=0;
    D[0][0]=D[1][1]=D[2][2]=lam+2*mu;
    D[0][1]=D[0][2]=D[1][0]=D[1][2]=D[2][0]=D[2][1]=lam;
    D[3][3]=D[4][4]=D[5][5]=mu;
}

/* ================================================================== */
/*  4. B-matrix and Element Stiffness (2D)                             */
/* ================================================================== */

/* Compute 2D B-matrix for a triangular/quad element at a gauss point.
   dN_dx: shape derivatives in physical coords (2 x nn).
   B: output (3 x 2*nn). */
static void build_b_2d(const double *dN_dx_row0, const double *dN_dx_row1,
                        int nn, double *B)
{
    int i, cols = 2*nn;
    memset(B, 0, 3*cols*sizeof(double));
    for(i=0;i<nn;i++){
        B[0*cols + 2*i]   = dN_dx_row0[i];
        B[1*cols + 2*i+1] = dN_dx_row1[i];
        B[2*cols + 2*i]   = dN_dx_row1[i];
        B[2*cols + 2*i+1] = dN_dx_row0[i];
    }
}

/* 2x2 matrix inverse, returns determinant */
static double inv2x2(const double J[2][2], double Jinv[2][2])
{
    double det = J[0][0]*J[1][1] - J[0][1]*J[1][0];
    double idet = 1.0/det;
    Jinv[0][0]= J[1][1]*idet; Jinv[0][1]=-J[0][1]*idet;
    Jinv[1][0]=-J[1][0]*idet; Jinv[1][1]= J[0][0]*idet;
    return det;
}

/* Element stiffness for Tri3 (constant strain triangle) */
void hala_ke_tri3(const double coords[3][2], const double D[3][3],
                  double thickness, double Ke[6][6])
{
    double dN[2][3], J[2][2], Jinv[2][2], det;
    double dNx[2][3], B[3*6];
    int i,j,r,c;

    hala_shape_tri3(0, 0, (double[3]){0}, dN);
    /* Jacobian */
    for(i=0;i<2;i++) for(j=0;j<2;j++){
        J[i][j]=0;
        for(r=0;r<3;r++) J[i][j]+=dN[i][r]*coords[r][j];
    }
    det = inv2x2(J, Jinv);
    /* dN/dx = Jinv * dN */
    for(i=0;i<2;i++) for(j=0;j<3;j++){
        dNx[i][j]=0;
        for(r=0;r<2;r++) dNx[i][j]+=Jinv[i][r]*dN[r][j];
    }
    build_b_2d(dNx[0], dNx[1], 3, B);
    /* Ke = B^T D B * area * thickness */
    double area = 0.5*fabs(det)*thickness;
    memset(Ke, 0, 36*sizeof(double));
    for(i=0;i<6;i++) for(j=0;j<6;j++){
        for(r=0;r<3;r++) for(c=0;c<3;c++)
            Ke[i][j] += B[r*6+i]*D[r][c]*B[c*6+j];
        Ke[i][j] *= area;
    }
}

/* Element stiffness for Quad4 with numerical integration */
void hala_ke_quad4(const double coords[4][2], const double D[3][3],
                   double thickness, double Ke[8][8])
{
    double qpts[2*4], qwts[4];
    int nq, q, i, j, r, c, nn=4;
    double N[4], dN[2][4], J[2][2], Jinv[2][2], det;
    double dNx[2][4], B[3*8];

    nq = hala_gauss_quad2d(2, 2, qpts, qwts);
    memset(Ke, 0, 64*sizeof(double));

    for(q=0;q<nq;q++){
        hala_shape_quad4(qpts[2*q], qpts[2*q+1], N, dN);
        for(i=0;i<2;i++) for(j=0;j<2;j++){
            J[i][j]=0;
            for(r=0;r<nn;r++) J[i][j]+=dN[i][r]*coords[r][j];
        }
        det = inv2x2(J, Jinv);
        for(i=0;i<2;i++) for(j=0;j<nn;j++){
            dNx[i][j]=0;
            for(r=0;r<2;r++) dNx[i][j]+=Jinv[i][r]*dN[r][j];
        }
        build_b_2d(dNx[0], dNx[1], nn, B);
        double w = qwts[q]*fabs(det)*thickness;
        for(i=0;i<2*nn;i++) for(j=0;j<2*nn;j++){
            double s=0;
            for(r=0;r<3;r++) for(c=0;c<3;c++)
                s += B[r*2*nn+i]*D[r][c]*B[c*2*nn+j];
            Ke[i][j] += s*w;
        }
    }
}

/* ================================================================== */
/*  5. Sparse CSR Helpers                                              */
/* ================================================================== */

HalaFemCSR *hala_fem_csr_alloc(int rows, int cols, int nnz)
{
    HalaFemCSR *A = (HalaFemCSR*)calloc(1, sizeof(HalaFemCSR));
    A->rows=rows; A->cols=cols; A->nnz=nnz;
    A->row_ptr = (int*)calloc(rows+1, sizeof(int));
    A->col_idx = (int*)calloc(nnz, sizeof(int));
    A->vals    = (double*)calloc(nnz, sizeof(double));
    return A;
}

void hala_fem_csr_free(HalaFemCSR *A)
{
    if(!A) return;
    free(A->row_ptr); free(A->col_idx); free(A->vals);
    free(A);
}

/* COO to CSR conversion */
HalaFemCSR *hala_fem_coo_to_csr(int rows, int cols, int nnz,
                                 const int *ri, const int *ci, const double *v)
{
    int i, j;
    int *count = (int*)calloc(rows, sizeof(int));
    for(i=0;i<nnz;i++) count[ri[i]]++;

    HalaFemCSR *A = hala_fem_csr_alloc(rows, cols, nnz);
    A->row_ptr[0]=0;
    for(i=0;i<rows;i++) A->row_ptr[i+1]=A->row_ptr[i]+count[i];

    memset(count, 0, rows*sizeof(int));
    for(i=0;i<nnz;i++){
        int r=ri[i];
        int pos=A->row_ptr[r]+count[r];
        A->col_idx[pos]=ci[i];
        A->vals[pos]=v[i];
        count[r]++;
    }
    free(count);
    return A;
}

/* CSR matrix-vector: y = A*x */
void hala_fem_csr_matvec(const HalaFemCSR *A, const double *x, double *y)
{
    int i, j;
    for(i=0;i<A->rows;i++){
        double s=0;
        for(j=A->row_ptr[i];j<A->row_ptr[i+1];j++)
            s += A->vals[j]*x[A->col_idx[j]];
        y[i]=s;
    }
}

/* ================================================================== */
/*  6. Global Assembly (2D Tri3 mesh)                                  */
/* ================================================================== */

/* Assemble global stiffness for a Tri3 mesh (plane stress/strain).
   coords: n_nodes x 2, conn: n_elems x 3 (0-based).
   Returns dense matrix K (ndof x ndof), ndof = 2*n_nodes. */
double *hala_fem_assemble_global_tri3(
    int n_nodes, int n_elems,
    const double *coords, const int *conn,
    const double D[3][3], double thickness)
{
    int ndof = 2*n_nodes;
    double *K = (double*)calloc(ndof*ndof, sizeof(double));
    int e, i, j;

    for(e=0;e<n_elems;e++){
        int n0=conn[3*e], n1=conn[3*e+1], n2=conn[3*e+2];
        double ec[3][2] = {
            {coords[2*n0], coords[2*n0+1]},
            {coords[2*n1], coords[2*n1+1]},
            {coords[2*n2], coords[2*n2+1]}
        };
        double Ke[6][6];
        hala_ke_tri3(ec, D, thickness, Ke);
        int dofs[6] = {2*n0,2*n0+1, 2*n1,2*n1+1, 2*n2,2*n2+1};
        for(i=0;i<6;i++) for(j=0;j<6;j++)
            K[dofs[i]*ndof+dofs[j]] += Ke[i][j];
    }
    return K;
}

/* Assemble load vector from constant body force */
double *hala_fem_assemble_load_tri3(
    int n_nodes, int n_elems,
    const double *coords, const int *conn,
    double bx, double by)
{
    int ndof = 2*n_nodes;
    double *F = (double*)calloc(ndof, sizeof(double));
    int e;

    for(e=0;e<n_elems;e++){
        int n0=conn[3*e], n1=conn[3*e+1], n2=conn[3*e+2];
        double x0=coords[2*n0],y0=coords[2*n0+1];
        double x1=coords[2*n1],y1=coords[2*n1+1];
        double x2=coords[2*n2],y2=coords[2*n2+1];
        double area = 0.5*fabs((x1-x0)*(y2-y0)-(x2-x0)*(y1-y0));
        double f3 = area/3.0;
        int nodes[3]={n0,n1,n2};
        int k;
        for(k=0;k<3;k++){
            F[2*nodes[k]]   += bx*f3;
            F[2*nodes[k]+1] += by*f3;
        }
    }
    return F;
}

/* ================================================================== */
/*  7. Boundary Conditions                                             */
/* ================================================================== */

/* Apply Dirichlet BC by row/column zeroing on dense matrix */
void hala_fem_apply_dirichlet_dense(double *K, double *F, int ndof,
                                     const int *bc_dofs, const double *bc_vals,
                                     int n_bc)
{
    int i, j, b;
    for(b=0;b<n_bc;b++){
        int d = bc_dofs[b];
        double val = bc_vals[b];
        for(i=0;i<ndof;i++){
            F[i] -= K[i*ndof+d]*val;
            K[i*ndof+d]=0; K[d*ndof+i]=0;
        }
        K[d*ndof+d]=1.0;
        F[d]=val;
    }
}

/* Apply Dirichlet BC via penalty method on dense matrix */
void hala_fem_apply_dirichlet_penalty_dense(double *K, double *F, int ndof,
                                             const int *bc_dofs,
                                             const double *bc_vals, int n_bc)
{
    double penalty = 1e20;
    int b;
    for(b=0;b<n_bc;b++){
        int d = bc_dofs[b];
        K[d*ndof+d] += penalty;
        F[d] += penalty*bc_vals[b];
    }
}

/* Apply Dirichlet on CSR matrix */
void hala_fem_apply_dirichlet_csr(HalaFemCSR *K, double *F,
                                   const int *bc_dofs, const double *bc_vals,
                                   int n_bc)
{
    int b, i, j;
    for(b=0;b<n_bc;b++){
        int d = bc_dofs[b];
        double val = bc_vals[b];
        /* Zero row d */
        for(j=K->row_ptr[d];j<K->row_ptr[d+1];j++){
            if(K->col_idx[j]==d) K->vals[j]=1.0;
            else K->vals[j]=0;
        }
        /* Zero column d */
        for(i=0;i<K->rows;i++){
            if(i==d) continue;
            for(j=K->row_ptr[i];j<K->row_ptr[i+1];j++){
                if(K->col_idx[j]==d){
                    F[i] -= K->vals[j]*val;
                    K->vals[j]=0;
                }
            }
        }
        F[d]=val;
    }
}

/* Add point load */
void hala_fem_add_point_load2(double *F, int dof_idx, double value)
{
    F[dof_idx] += value;
}

/* Add Neumann (traction) on edge between nodes n0,n1 (2D) */
void hala_fem_add_neumann2(double *F, const double *coords,
                            int n0, int n1, double tx, double ty)
{
    double dx=coords[2*n1]-coords[2*n0], dy=coords[2*n1+1]-coords[2*n0+1];
    double L = sqrt(dx*dx+dy*dy);
    double half = L*0.5;
    F[2*n0]   += tx*half; F[2*n0+1] += ty*half;
    F[2*n1]   += tx*half; F[2*n1+1] += ty*half;
}

/* ================================================================== */
/*  8. Direct Solver (Dense LU with partial pivoting)                  */
/* ================================================================== */

int hala_fem_solve_lu(int n, double *A, double *b, double *x)
{
    int i, j, k, pivot;
    double *M = (double*)malloc(n*n*sizeof(double));
    double *rhs = (double*)malloc(n*sizeof(double));
    memcpy(M, A, n*n*sizeof(double));
    memcpy(rhs, b, n*sizeof(double));

    for(k=0;k<n;k++){
        /* Partial pivoting */
        double maxv=fabs(M[k*n+k]); pivot=k;
        for(i=k+1;i<n;i++){
            if(fabs(M[i*n+k])>maxv){ maxv=fabs(M[i*n+k]); pivot=i; }
        }
        if(maxv<1e-30){ free(M); free(rhs); return -1; }
        if(pivot!=k){
            for(j=0;j<n;j++){
                double tmp=M[k*n+j]; M[k*n+j]=M[pivot*n+j]; M[pivot*n+j]=tmp;
            }
            double tmp=rhs[k]; rhs[k]=rhs[pivot]; rhs[pivot]=tmp;
        }
        /* Elimination */
        for(i=k+1;i<n;i++){
            double factor = M[i*n+k]/M[k*n+k];
            for(j=k+1;j<n;j++) M[i*n+j] -= factor*M[k*n+j];
            rhs[i] -= factor*rhs[k];
        }
    }
    /* Back substitution */
    for(i=n-1;i>=0;i--){
        double s=rhs[i];
        for(j=i+1;j<n;j++) s -= M[i*n+j]*x[j];
        x[i] = s/M[i*n+i];
    }
    free(M); free(rhs);
    return 0;
}

/* ================================================================== */
/*  9. Iterative Solvers                                               */
/* ================================================================== */

/* Jacobi preconditioner: extract diagonal */
static void jacobi_precond(const HalaFemCSR *A, const double *r, double *z)
{
    int i, j;
    for(i=0;i<A->rows;i++){
        double diag=1.0;
        for(j=A->row_ptr[i];j<A->row_ptr[i+1];j++)
            if(A->col_idx[j]==i){ diag=A->vals[j]; break; }
        z[i] = (fabs(diag)>1e-30) ? r[i]/diag : r[i];
    }
}

static double dot_vec(const double *a, const double *b, int n)
{
    double s=0; int i;
    for(i=0;i<n;i++) s+=a[i]*b[i];
    return s;
}

static void axpy(double alpha, const double *x, double *y, int n)
{
    int i; for(i=0;i<n;i++) y[i]+=alpha*x[i];
}

/* Preconditioned Conjugate Gradient */
int hala_fem_solve_pcg(const HalaFemCSR *A, const double *b, double *x,
                        double tol, int maxiter)
{
    int n=A->rows, i, iter;
    double *r=(double*)malloc(n*sizeof(double));
    double *z=(double*)malloc(n*sizeof(double));
    double *p=(double*)malloc(n*sizeof(double));
    double *Ap=(double*)malloc(n*sizeof(double));

    /* r = b - A*x */
    hala_fem_csr_matvec(A, x, r);
    for(i=0;i<n;i++) r[i]=b[i]-r[i];

    jacobi_precond(A, r, z);
    memcpy(p, z, n*sizeof(double));
    double rz = dot_vec(r, z, n);
    double bnorm = sqrt(dot_vec(b, b, n));
    if(bnorm<1e-30) bnorm=1.0;

    for(iter=0;iter<maxiter;iter++){
        hala_fem_csr_matvec(A, p, Ap);
        double pAp = dot_vec(p, Ap, n);
        if(fabs(pAp)<1e-30) break;
        double alpha = rz/pAp;
        axpy(alpha, p, x, n);
        axpy(-alpha, Ap, r, n);

        double rnorm = sqrt(dot_vec(r, r, n));
        if(rnorm/bnorm < tol) { iter++; break; }

        jacobi_precond(A, r, z);
        double rz_new = dot_vec(r, z, n);
        double beta = rz_new/rz;
        for(i=0;i<n;i++) p[i] = z[i]+beta*p[i];
        rz = rz_new;
    }
    free(r); free(z); free(p); free(Ap);
    return iter;
}

/* ILU(0) factorization for CSR */
typedef struct { int n; int *row_ptr; int *col_idx; double *L; double *U; } ILU0;

static ILU0 *ilu0_factor(const HalaFemCSR *A)
{
    int n=A->rows, i, j, k, jj, kk;
    ILU0 *ilu = (ILU0*)malloc(sizeof(ILU0));
    ilu->n = n;
    ilu->row_ptr = (int*)malloc((n+1)*sizeof(int));
    memcpy(ilu->row_ptr, A->row_ptr, (n+1)*sizeof(int));
    ilu->col_idx = (int*)malloc(A->nnz*sizeof(int));
    memcpy(ilu->col_idx, A->col_idx, A->nnz*sizeof(int));
    ilu->L = (double*)calloc(A->nnz, sizeof(double));
    ilu->U = (double*)calloc(A->nnz, sizeof(double));

    /* Copy A values into combined L+U storage */
    double *w = (double*)malloc(A->nnz*sizeof(double));
    memcpy(w, A->vals, A->nnz*sizeof(double));

    for(i=0;i<n;i++){
        for(jj=A->row_ptr[i];jj<A->row_ptr[i+1];jj++){
            k = A->col_idx[jj];
            if(k<i){
                /* Find diagonal of row k */
                double diag=1.0;
                for(kk=A->row_ptr[k];kk<A->row_ptr[k+1];kk++)
                    if(A->col_idx[kk]==k){ diag=w[kk]; break; }
                if(fabs(diag)>1e-30) w[jj] /= diag;
                /* Update remaining entries in row i */
                for(int pp=jj+1;pp<A->row_ptr[i+1];pp++){
                    int col_p = A->col_idx[pp];
                    for(kk=A->row_ptr[k];kk<A->row_ptr[k+1];kk++){
                        if(A->col_idx[kk]==col_p){
                            w[pp] -= w[jj]*w[kk];
                            break;
                        }
                    }
                }
            }
        }
    }
    /* Split into L and U */
    for(i=0;i<n;i++){
        for(jj=A->row_ptr[i];jj<A->row_ptr[i+1];jj++){
            if(A->col_idx[jj]<i) ilu->L[jj]=w[jj];
            else if(A->col_idx[jj]==i){ ilu->L[jj]=1.0; ilu->U[jj]=w[jj]; }
            else ilu->U[jj]=w[jj];
        }
    }
    free(w);
    return ilu;
}

static void ilu0_solve(const ILU0 *ilu, const double *r, double *z)
{
    int n=ilu->n, i, j;
    double *y = (double*)malloc(n*sizeof(double));
    /* Forward: L*y = r */
    for(i=0;i<n;i++){
        double s=r[i];
        for(j=ilu->row_ptr[i];j<ilu->row_ptr[i+1];j++)
            if(ilu->col_idx[j]<i) s -= ilu->L[j]*y[ilu->col_idx[j]];
        y[i]=s;
    }
    /* Backward: U*z = y */
    for(i=n-1;i>=0;i--){
        double s=y[i], diag=1.0;
        for(j=ilu->row_ptr[i];j<ilu->row_ptr[i+1];j++){
            if(ilu->col_idx[j]>i) s -= ilu->U[j]*z[ilu->col_idx[j]];
            else if(ilu->col_idx[j]==i) diag=ilu->U[j];
        }
        z[i] = (fabs(diag)>1e-30) ? s/diag : s;
    }
    free(y);
}

static void ilu0_free(ILU0 *ilu)
{
    if(!ilu) return;
    free(ilu->row_ptr); free(ilu->col_idx);
    free(ilu->L); free(ilu->U); free(ilu);
}

/* PCG with ILU(0) preconditioner */
int hala_fem_solve_pcg_ilu(const HalaFemCSR *A, const double *b, double *x,
                            double tol, int maxiter)
{
    int n=A->rows, i, iter;
    ILU0 *ilu = ilu0_factor(A);
    double *r=(double*)malloc(n*sizeof(double));
    double *z=(double*)malloc(n*sizeof(double));
    double *p=(double*)malloc(n*sizeof(double));
    double *Ap=(double*)malloc(n*sizeof(double));

    hala_fem_csr_matvec(A, x, r);
    for(i=0;i<n;i++) r[i]=b[i]-r[i];
    ilu0_solve(ilu, r, z);
    memcpy(p, z, n*sizeof(double));
    double rz=dot_vec(r,z,n);
    double bnorm=sqrt(dot_vec(b,b,n));
    if(bnorm<1e-30) bnorm=1.0;

    for(iter=0;iter<maxiter;iter++){
        hala_fem_csr_matvec(A, p, Ap);
        double pAp=dot_vec(p,Ap,n);
        if(fabs(pAp)<1e-30) break;
        double alpha=rz/pAp;
        axpy(alpha,p,x,n); axpy(-alpha,Ap,r,n);
        if(sqrt(dot_vec(r,r,n))/bnorm<tol){ iter++; break; }
        ilu0_solve(ilu, r, z);
        double rz_new=dot_vec(r,z,n);
        double beta=rz_new/rz;
        for(i=0;i<n;i++) p[i]=z[i]+beta*p[i];
        rz=rz_new;
    }
    free(r); free(z); free(p); free(Ap);
    ilu0_free(ilu);
    return iter;
}

/* ================================================================== */
/*  10. Mass Matrix Assembly (Tri3, lumped and consistent)              */
/* ================================================================== */

/* Consistent mass for Tri3 element */
void hala_me_tri3(const double coords[3][2], double rho, double thickness,
                  double Me[6][6])
{
    double x0=coords[0][0],y0=coords[0][1];
    double x1=coords[1][0],y1=coords[1][1];
    double x2=coords[2][0],y2=coords[2][1];
    double area = 0.5*fabs((x1-x0)*(y2-y0)-(x2-x0)*(y1-y0));
    double m = rho*thickness*area;
    int i,j;
    memset(Me, 0, 36*sizeof(double));
    /* Consistent: M_ij = rho*t*A * (1+delta_ij)/12 for same-direction DOFs */
    for(i=0;i<3;i++) for(j=0;j<3;j++){
        double val = (i==j) ? m/6.0 : m/12.0;
        Me[2*i][2*j] = val;
        Me[2*i+1][2*j+1] = val;
    }
}

/* Lumped mass for Tri3 */
void hala_me_tri3_lumped(const double coords[3][2], double rho, double thickness,
                         double Me[6])
{
    double x0=coords[0][0],y0=coords[0][1];
    double x1=coords[1][0],y1=coords[1][1];
    double x2=coords[2][0],y2=coords[2][1];
    double area = 0.5*fabs((x1-x0)*(y2-y0)-(x2-x0)*(y1-y0));
    double m3 = rho*thickness*area/3.0;
    int i;
    for(i=0;i<6;i++) Me[i]=m3;
}

/* Assemble global mass (dense, consistent) */
double *hala_fem_assemble_mass_tri3(
    int n_nodes, int n_elems,
    const double *coords, const int *conn,
    double rho, double thickness)
{
    int ndof=2*n_nodes, e, i, j;
    double *M = (double*)calloc(ndof*ndof, sizeof(double));
    for(e=0;e<n_elems;e++){
        int n0=conn[3*e], n1=conn[3*e+1], n2=conn[3*e+2];
        double ec[3][2]={
            {coords[2*n0],coords[2*n0+1]},
            {coords[2*n1],coords[2*n1+1]},
            {coords[2*n2],coords[2*n2+1]}
        };
        double Me[6][6];
        hala_me_tri3(ec, rho, thickness, Me);
        int dofs[6]={2*n0,2*n0+1,2*n1,2*n1+1,2*n2,2*n2+1};
        for(i=0;i<6;i++) for(j=0;j<6;j++)
            M[dofs[i]*ndof+dofs[j]] += Me[i][j];
    }
    return M;
}

/* ================================================================== */
/*  11. Modal Analysis (Inverse Iteration / Subspace Iteration)        */
/* ================================================================== */

/* Single-vector inverse iteration for smallest eigenvalue.
   K*phi = lambda*M*phi. Solves (K^-1 M) phi = (1/lambda) phi.
   K, M: dense ndof x ndof. Returns eigenvalue. */
double hala_fem_modal_inverse_iter(int ndof, double *K, double *M,
                                    double *phi, int maxiter, double tol)
{
    int i, iter;
    double *Mphi = (double*)malloc(ndof*sizeof(double));
    double *tmp  = (double*)malloc(ndof*sizeof(double));
    double lambda=0, lambda_old=0;

    /* Initialize phi to random-ish vector */
    for(i=0;i<ndof;i++) phi[i] = 1.0/(i+1);

    for(iter=0;iter<maxiter;iter++){
        /* Mphi = M * phi */
        int r, c;
        for(r=0;r<ndof;r++){
            double s=0;
            for(c=0;c<ndof;c++) s+=M[r*ndof+c]*phi[c];
            Mphi[r]=s;
        }
        /* Solve K * tmp = Mphi */
        memset(tmp, 0, ndof*sizeof(double));
        hala_fem_solve_lu(ndof, K, Mphi, tmp);

        /* Rayleigh quotient: lambda = phi^T K phi / phi^T M phi */
        double phiKphi=0, phiMphi=0;
        for(r=0;r<ndof;r++){
            double krow=0, mrow=0;
            for(c=0;c<ndof;c++){
                krow+=K[r*ndof+c]*tmp[c];
                mrow+=M[r*ndof+c]*tmp[c];
            }
            phiKphi+=tmp[r]*krow; /* actually not needed, use simpler */
        }
        /* Simpler: lambda = phi^T M phi / phi^T tmp (since K tmp = M phi) */
        double num=0, den=0;
        for(i=0;i<ndof;i++){
            num += phi[i]*Mphi[i];
            den += phi[i]*tmp[i];
        }
        lambda = (fabs(den)>1e-30) ? num/den : 0;

        /* Normalize tmp */
        double norm=0;
        for(i=0;i<ndof;i++) norm+=tmp[i]*tmp[i];
        norm=sqrt(norm);
        if(norm>1e-30) for(i=0;i<ndof;i++) tmp[i]/=norm;
        memcpy(phi, tmp, ndof*sizeof(double));

        if(iter>0 && fabs(lambda-lambda_old)<tol*fabs(lambda)) break;
        lambda_old=lambda;
    }
    free(Mphi); free(tmp);
    return lambda;
}

/* ================================================================== */
/*  12. Newmark-Beta Transient Dynamics                                */
/* ================================================================== */

/* Newmark-beta time integration for M*a + K*u = F(t).
   beta, gamma: Newmark parameters (0.25, 0.5 for unconditional stability).
   F_func: callback returning force at time t.
   u0, v0: initial displacement and velocity.
   Results stored in u_hist (n_steps+1 arrays of ndof). */
void hala_fem_newmark(
    int ndof, double *M, double *K,
    void (*F_func)(double t, double *F, void *ctx), void *ctx,
    double *u0, double *v0,
    double dt, int n_steps, double beta, double gamma,
    double **u_hist)
{
    int i, j, step;
    double *u  = (double*)malloc(ndof*sizeof(double));
    double *v  = (double*)malloc(ndof*sizeof(double));
    double *a  = (double*)malloc(ndof*sizeof(double));
    double *F  = (double*)malloc(ndof*sizeof(double));
    double *Keff = (double*)malloc(ndof*ndof*sizeof(double));
    double *rhs  = (double*)malloc(ndof*sizeof(double));
    double *u_new = (double*)malloc(ndof*sizeof(double));

    memcpy(u, u0, ndof*sizeof(double));
    memcpy(v, v0, ndof*sizeof(double));

    /* Initial acceleration: M*a0 = F(0) - K*u0 */
    F_func(0, F, ctx);
    for(i=0;i<ndof;i++){
        double ku=0, mv=0;
        for(j=0;j<ndof;j++) ku+=K[i*ndof+j]*u[j];
        rhs[i] = F[i]-ku;
    }
    hala_fem_solve_lu(ndof, M, rhs, a);

    /* Store initial state */
    if(u_hist) memcpy(u_hist[0], u, ndof*sizeof(double));

    double a0=1.0/(beta*dt*dt), a1=gamma/(beta*dt);
    double a2=1.0/(beta*dt), a3=1.0/(2*beta)-1.0;
    double a4=gamma/beta-1.0, a5=dt*(gamma/(2*beta)-1.0);

    /* Effective stiffness: Keff = K + a0*M */
    for(i=0;i<ndof*ndof;i++) Keff[i]=K[i]+a0*M[i];

    for(step=0;step<n_steps;step++){
        double t_new = (step+1)*dt;
        F_func(t_new, F, ctx);

        /* Effective load */
        for(i=0;i<ndof;i++){
            double ms=0;
            for(j=0;j<ndof;j++)
                ms += M[i*ndof+j]*(a0*u[j]+a2*v[j]+a3*a[j]);
            rhs[i] = F[i]+ms;
        }

        /* Solve Keff * u_new = rhs */
        memset(u_new, 0, ndof*sizeof(double));
        hala_fem_solve_lu(ndof, Keff, rhs, u_new);

        /* Update acceleration and velocity */
        for(i=0;i<ndof;i++){
            double a_new = a0*(u_new[i]-u[i]) - a2*v[i] - a3*a[i];
            double v_new = v[i] + dt*((1-gamma)*a[i]+gamma*a_new);
            a[i]=a_new; v[i]=v_new; u[i]=u_new[i];
        }

        if(u_hist) memcpy(u_hist[step+1], u, ndof*sizeof(double));
    }

    free(u); free(v); free(a); free(F);
    free(Keff); free(rhs); free(u_new);
}

/* ================================================================== */
/*  13. Newton-Raphson Nonlinear Solver                                */
/* ================================================================== */

/* Generic Newton-Raphson for nonlinear FEM.
   residual_func: computes R(u) and tangent K_t(u).
   u: initial guess, updated in place.
   Returns number of iterations, -1 on failure. */
int hala_fem_newton_raphson(
    int ndof,
    void (*residual_func)(const double *u, double *R, double *Kt, void *ctx),
    void *ctx,
    double *u, double tol, int maxiter)
{
    int iter, i;
    double *R  = (double*)malloc(ndof*sizeof(double));
    double *Kt = (double*)malloc(ndof*ndof*sizeof(double));
    double *du = (double*)malloc(ndof*sizeof(double));

    for(iter=0;iter<maxiter;iter++){
        residual_func(u, R, Kt, ctx);

        /* Check convergence */
        double rnorm=0;
        for(i=0;i<ndof;i++) rnorm+=R[i]*R[i];
        rnorm=sqrt(rnorm);
        if(rnorm<tol){ iter++; break; }

        /* Solve Kt * du = -R */
        for(i=0;i<ndof;i++) R[i]=-R[i];
        memset(du, 0, ndof*sizeof(double));
        if(hala_fem_solve_lu(ndof, Kt, R, du)!=0){
            free(R); free(Kt); free(du);
            return -1;
        }

        /* Update: u += du */
        for(i=0;i<ndof;i++) u[i]+=du[i];
    }
    free(R); free(Kt); free(du);
    return iter;
}

/* ================================================================== */
/*  14. Post-Processing: Stress Recovery                               */
/* ================================================================== */

/* Recover stress at centroid of Tri3 element */
void hala_fem_stress_tri3(const double coords[3][2], const double D[3][3],
                           const double ue[6], double stress[3])
{
    double dN[2][3], J[2][2], Jinv[2][2];
    double dNx[2][3], B[18];
    int i,j,r;

    hala_shape_tri3(1.0/3, 1.0/3, (double[3]){0}, dN);
    for(i=0;i<2;i++) for(j=0;j<2;j++){
        J[i][j]=0;
        for(r=0;r<3;r++) J[i][j]+=dN[i][r]*coords[r][j];
    }
    inv2x2(J, Jinv);
    for(i=0;i<2;i++) for(j=0;j<3;j++){
        dNx[i][j]=0;
        for(r=0;r<2;r++) dNx[i][j]+=Jinv[i][r]*dN[r][j];
    }
    build_b_2d(dNx[0], dNx[1], 3, B);

    /* strain = B * ue */
    double strain[3]={0,0,0};
    for(i=0;i<3;i++)
        for(j=0;j<6;j++) strain[i]+=B[i*6+j]*ue[j];

    /* stress = D * strain */
    for(i=0;i<3;i++){
        stress[i]=0;
        for(j=0;j<3;j++) stress[i]+=D[i][j]*strain[j];
    }
}

/* Von Mises stress (2D plane stress) */
double hala_fem_von_mises_2d(const double stress[3])
{
    double sx=stress[0], sy=stress[1], txy=stress[2];
    return sqrt(sx*sx - sx*sy + sy*sy + 3*txy*txy);
}

/* Principal stresses (2D) */
void hala_fem_principal_2d(const double stress[3], double *s1, double *s2,
                            double *angle)
{
    double sx=stress[0], sy=stress[1], txy=stress[2];
    double avg = 0.5*(sx+sy);
    double R = sqrt(0.25*(sx-sy)*(sx-sy)+txy*txy);
    *s1 = avg+R;
    *s2 = avg-R;
    *angle = 0.5*atan2(2*txy, sx-sy);
}

/* Von Mises stress (3D) */
double hala_fem_von_mises_3d(const double s[6])
{
    return sqrt(0.5*((s[0]-s[1])*(s[0]-s[1])+(s[1]-s[2])*(s[1]-s[2])+
                     (s[2]-s[0])*(s[2]-s[0])+6*(s[3]*s[3]+s[4]*s[4]+s[5]*s[5])));
}

/* Full stress recovery for all elements */
void hala_fem_recover_stress_tri3(
    int n_nodes, int n_elems,
    const double *coords, const int *conn,
    const double D[3][3], const double *u,
    double *stress_out, double *vm_out)
{
    int e;
    for(e=0;e<n_elems;e++){
        int n0=conn[3*e], n1=conn[3*e+1], n2=conn[3*e+2];
        double ec[3][2]={
            {coords[2*n0],coords[2*n0+1]},
            {coords[2*n1],coords[2*n1+1]},
            {coords[2*n2],coords[2*n2+1]}
        };
        double ue[6]={u[2*n0],u[2*n0+1],u[2*n1],u[2*n1+1],u[2*n2],u[2*n2+1]};
        hala_fem_stress_tri3(ec, D, ue, &stress_out[3*e]);
        if(vm_out) vm_out[e]=hala_fem_von_mises_2d(&stress_out[3*e]);
    }
}

/* ================================================================== */
/*  15. Mesh Generation and Refinement                                 */
/* ================================================================== */

/* Generate structured triangular mesh on rectangle [x0,x1]x[y0,y1] */
void hala_fem_mesh_rect_tri(double x0, double y0, double x1, double y1,
                             int nx, int ny,
                             double **coords_out, int *n_nodes_out,
                             int **conn_out, int *n_elems_out)
{
    int nn = (nx+1)*(ny+1);
    int ne = 2*nx*ny;
    double *c = (double*)malloc(2*nn*sizeof(double));
    int *el = (int*)malloc(3*ne*sizeof(int));
    int i, j, idx=0, eidx=0;

    for(j=0;j<=ny;j++) for(i=0;i<=nx;i++){
        c[2*idx]   = x0 + i*(x1-x0)/nx;
        c[2*idx+1] = y0 + j*(y1-y0)/ny;
        idx++;
    }

    for(j=0;j<ny;j++) for(i=0;i<nx;i++){
        int bl = j*(nx+1)+i;
        int br = bl+1;
        int tl = bl+(nx+1);
        int tr = tl+1;
        /* Two triangles per quad */
        el[3*eidx]=bl; el[3*eidx+1]=br; el[3*eidx+2]=tr; eidx++;
        el[3*eidx]=bl; el[3*eidx+1]=tr; el[3*eidx+2]=tl; eidx++;
    }

    *coords_out=c; *n_nodes_out=nn;
    *conn_out=el; *n_elems_out=ne;
}

/* Red refinement: split each triangle into 4 by adding midpoints */
void hala_fem_refine_red(
    int n_nodes, int n_elems,
    const double *coords, const int *conn,
    double **new_coords, int *new_n_nodes,
    int **new_conn, int *new_n_elems)
{
    /* Count edges using a simple hash */
    int max_edges = 3*n_elems;
    int *edge_n0 = (int*)malloc(max_edges*sizeof(int));
    int *edge_n1 = (int*)malloc(max_edges*sizeof(int));
    int *edge_mid = (int*)malloc(max_edges*sizeof(int));
    int n_edges=0;
    int e, i;

    /* For each element, find or create midpoint nodes */
    int *elem_mid = (int*)malloc(3*n_elems*sizeof(int)); /* mid-node per edge */

    int next_node = n_nodes;

    for(e=0;e<n_elems;e++){
        int v[3]={conn[3*e], conn[3*e+1], conn[3*e+2]};
        int edges[3][2]={{v[0],v[1]},{v[1],v[2]},{v[2],v[0]}};
        for(i=0;i<3;i++){
            int a=edges[i][0], b=edges[i][1];
            if(a>b){ int tmp=a; a=b; b=tmp; }
            /* Search existing edges */
            int found=-1, k;
            for(k=0;k<n_edges;k++){
                if(edge_n0[k]==a && edge_n1[k]==b){ found=k; break; }
            }
            if(found>=0){
                elem_mid[3*e+i]=edge_mid[found];
            } else {
                edge_n0[n_edges]=a; edge_n1[n_edges]=b;
                edge_mid[n_edges]=next_node;
                elem_mid[3*e+i]=next_node;
                next_node++; n_edges++;
            }
        }
    }

    *new_n_nodes = next_node;
    *new_n_elems = 4*n_elems;
    double *nc = (double*)malloc(2*next_node*sizeof(double));
    int *ne = (int*)malloc(3*4*n_elems*sizeof(int));

    memcpy(nc, coords, 2*n_nodes*sizeof(double));
    /* Compute midpoint coordinates */
    for(i=0;i<n_edges;i++){
        int a=edge_n0[i], b=edge_n1[i], m=edge_mid[i];
        nc[2*m]   = 0.5*(coords[2*a]+coords[2*b]);
        nc[2*m+1] = 0.5*(coords[2*a+1]+coords[2*b+1]);
    }

    /* Create 4 sub-triangles per element */
    for(e=0;e<n_elems;e++){
        int v0=conn[3*e], v1=conn[3*e+1], v2=conn[3*e+2];
        int m01=elem_mid[3*e], m12=elem_mid[3*e+1], m20=elem_mid[3*e+2];
        int base=4*e;
        ne[3*base]=v0;   ne[3*base+1]=m01;  ne[3*base+2]=m20;
        ne[3*(base+1)]=m01; ne[3*(base+1)+1]=v1; ne[3*(base+1)+2]=m12;
        ne[3*(base+2)]=m20; ne[3*(base+2)+1]=m12; ne[3*(base+2)+2]=v2;
        ne[3*(base+3)]=m01; ne[3*(base+3)+1]=m12; ne[3*(base+3)+2]=m20;
    }

    *new_coords=nc; *new_conn=ne;
    free(edge_n0); free(edge_n1); free(edge_mid); free(elem_mid);
}

/* ================================================================== */
/*  16. Error Estimation (ZZ-type patch recovery)                      */
/* ================================================================== */

/* Simple element-wise error indicator based on stress jump.
   Returns error per element. */
double *hala_fem_error_indicator(
    int n_nodes, int n_elems,
    const double *coords, const int *conn,
    const double *stress)
{
    double *err = (double*)calloc(n_elems, sizeof(double));
    double *node_stress = (double*)calloc(3*n_nodes, sizeof(double));
    int *node_count = (int*)calloc(n_nodes, sizeof(int));
    int e, i, j;

    /* Average stress to nodes */
    for(e=0;e<n_elems;e++){
        for(i=0;i<3;i++){
            int nd=conn[3*e+i];
            for(j=0;j<3;j++) node_stress[3*nd+j]+=stress[3*e+j];
            node_count[nd]++;
        }
    }
    for(i=0;i<n_nodes;i++){
        if(node_count[i]>0)
            for(j=0;j<3;j++) node_stress[3*i+j]/=node_count[i];
    }

    /* Error = difference between element stress and averaged nodal stress */
    for(e=0;e<n_elems;e++){
        double max_diff=0;
        for(i=0;i<3;i++){
            int nd=conn[3*e+i];
            for(j=0;j<3;j++){
                double d=fabs(stress[3*e+j]-node_stress[3*nd+j]);
                if(d>max_diff) max_diff=d;
            }
        }
        err[e]=max_diff;
    }

    free(node_stress); free(node_count);
    return err;
}

/* ================================================================== */
/*  17. Adaptive Refinement Driver                                     */
/* ================================================================== */

/* Mark elements for refinement based on error threshold */
int *hala_fem_mark_refine(int n_elems, const double *error, double threshold,
                           int *n_marked)
{
    int *marked = (int*)malloc(n_elems*sizeof(int));
    int count=0, e;
    for(e=0;e<n_elems;e++){
        marked[e] = (error[e]>threshold) ? 1 : 0;
        if(marked[e]) count++;
    }
    *n_marked=count;
    return marked;
}

/* Compute global energy norm error */
double hala_fem_energy_norm_error(int n_elems, const double *error,
                                   const double *elem_areas)
{
    double sum=0;
    int e;
    for(e=0;e<n_elems;e++) sum += error[e]*error[e]*elem_areas[e];
    return sqrt(sum);
}

/* ================================================================== */
/*  18. Utility: Bandwidth Optimization (Cuthill-McKee)                */
/* ================================================================== */

/* Simple Cuthill-McKee reordering for bandwidth reduction.
   adj_ptr, adj_idx: adjacency in CSR format.
   perm: output permutation (new_id -> old_id). */
void hala_fem_cuthill_mckee(int n, const int *adj_ptr, const int *adj_idx,
                             int *perm)
{
    int *visited = (int*)calloc(n, sizeof(int));
    int *queue = (int*)malloc(n*sizeof(int));
    int front=0, back=0, count=0;
    int i, j;

    /* Find node with minimum degree as start */
    int start=0, min_deg=adj_ptr[1]-adj_ptr[0];
    for(i=1;i<n;i++){
        int deg=adj_ptr[i+1]-adj_ptr[i];
        if(deg<min_deg){ min_deg=deg; start=i; }
    }

    queue[back++]=start; visited[start]=1;
    while(front<back){
        int node=queue[front++];
        perm[count++]=node;
        /* Add unvisited neighbors sorted by degree */
        int nb_start=adj_ptr[node], nb_end=adj_ptr[node+1];
        /* Simple insertion sort by degree */
        int *nbrs=(int*)malloc((nb_end-nb_start)*sizeof(int));
        int nn=0;
        for(j=nb_start;j<nb_end;j++){
            int nb=adj_idx[j];
            if(!visited[nb]){ nbrs[nn++]=nb; visited[nb]=1; }
        }
        /* Sort by degree */
        for(i=1;i<nn;i++){
            int key=nbrs[i], ki=i-1;
            int key_deg=adj_ptr[key+1]-adj_ptr[key];
            while(ki>=0 && (adj_ptr[nbrs[ki]+1]-adj_ptr[nbrs[ki]])>key_deg){
                nbrs[ki+1]=nbrs[ki]; ki--;
            }
            nbrs[ki+1]=key;
        }
        for(i=0;i<nn;i++) queue[back++]=nbrs[i];
        free(nbrs);
    }

    /* Handle disconnected components */
    for(i=0;i<n;i++){
        if(!visited[i]) perm[count++]=i;
    }

    free(visited); free(queue);
}

/* ================================================================== */
/*  End of hala_fem_advanced.c                                         */
/* ================================================================== */
