/**
 * hala_symbolic_matrix.h - Matrix symbolic operations for HaLa
 *
 * Symbolic matrix algebra, determinants, eigenvalues, and decompositions.
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_MATRIX_H
#define HALA_SYMBOLIC_MATRIX_H

#include "hala_symbolic_expr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Matrix construction
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Create a symbolic matrix from a 2D array of expressions.
 *
 * @param ctx     Owning symbolic context; must not be NULL.
 * @param entries Flattened array of entries (row-major); must not be NULL.
 * @param rows    Number of rows.
 * @param cols    Number of columns.
 * @return        Matrix expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix(HalaSymContext* ctx,
                                          HalaSymExpr**   entries,
                                          uint32_t        rows,
                                          uint32_t        cols);

/**
 * Create an identity matrix.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param size Matrix dimension.
 * @return     Identity matrix, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_identity(HalaSymContext* ctx,
                                                   uint32_t        size);

/**
 * Create a zero matrix.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param rows Number of rows.
 * @param cols Number of columns.
 * @return     Zero matrix, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_zeros(HalaSymContext* ctx,
                                                uint32_t        rows,
                                                uint32_t        cols);

/**
 * Create a diagonal matrix from a vector.
 *
 * @param ctx     Owning symbolic context; must not be NULL.
 * @param entries Array of diagonal entries; must not be NULL.
 * @param size    Number of entries.
 * @return        Diagonal matrix, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_diag(HalaSymContext* ctx,
                                               HalaSymExpr**   entries,
                                               uint32_t        size);

/* ═══════════════════════════════════════════════════════════════════
 * Matrix operations
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Matrix addition.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @param a   First matrix; must not be NULL.
 * @param b   Second matrix; must not be NULL.
 * @return    Sum matrix, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_add(HalaSymContext* ctx,
                                              HalaSymExpr*    a,
                                              HalaSymExpr*    b);

/**
 * Matrix multiplication.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @param a   First matrix; must not be NULL.
 * @param b   Second matrix; must not be NULL.
 * @return    Product matrix, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_mul(HalaSymContext* ctx,
                                              HalaSymExpr*    a,
                                              HalaSymExpr*    b);

/**
 * Scalar multiplication.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Matrix; must not be NULL.
 * @param scalar Scalar expression; must not be NULL.
 * @return       Scaled matrix, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_scale(HalaSymContext* ctx,
                                                HalaSymExpr*    matrix,
                                                HalaSymExpr*    scalar);

/**
 * Matrix transpose.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Matrix; must not be NULL.
 * @return       Transposed matrix, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_transpose(HalaSymContext* ctx,
                                                    HalaSymExpr*    matrix);

/**
 * Matrix power (repeated multiplication).
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Square matrix; must not be NULL.
 * @param power  Non-negative integer power.
 * @return       Matrix power, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_pow(HalaSymContext* ctx,
                                              HalaSymExpr*    matrix,
                                              int             power);

/* ═══════════════════════════════════════════════════════════════════
 * Matrix properties
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Compute the determinant.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Square matrix; must not be NULL.
 * @return       Determinant expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_det(HalaSymContext* ctx,
                                              HalaSymExpr*    matrix);

/**
 * Compute the trace (sum of diagonal elements).
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Square matrix; must not be NULL.
 * @return       Trace expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_trace(HalaSymContext* ctx,
                                                HalaSymExpr*    matrix);

/**
 * Compute the rank.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Matrix; must not be NULL.
 * @return       Rank as integer expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_rank(HalaSymContext* ctx,
                                               HalaSymExpr*    matrix);

/**
 * Get matrix dimensions.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param matrix   Matrix; must not be NULL.
 * @param out_rows Output for number of rows; must not be NULL.
 * @param out_cols Output for number of columns; must not be NULL.
 * @return         true on success, false on error.
 */
HALA_EXPORT bool hala_sym_matrix_shape(HalaSymContext* ctx,
                                        HalaSymExpr*    matrix,
                                        uint32_t*       out_rows,
                                        uint32_t*       out_cols);

/* ═══════════════════════════════════════════════════════════════════
 * Matrix inversion and solving
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Compute the matrix inverse.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Square invertible matrix; must not be NULL.
 * @return       Inverse matrix, or NULL if singular.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_inv(HalaSymContext* ctx,
                                              HalaSymExpr*    matrix);

/**
 * Solve a linear system Ax = b.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @param a   Coefficient matrix; must not be NULL.
 * @param b   Right-hand side vector; must not be NULL.
 * @return    Solution vector x, or NULL if no unique solution.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_solve(HalaSymContext* ctx,
                                                HalaSymExpr*    a,
                                                HalaSymExpr*    b);

/**
 * Compute the adjugate (classical adjoint) matrix.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Square matrix; must not be NULL.
 * @return       Adjugate matrix, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_adjugate(HalaSymContext* ctx,
                                                   HalaSymExpr*    matrix);

/**
 * Compute the cofactor matrix.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Square matrix; must not be NULL.
 * @return       Cofactor matrix, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_cofactor(HalaSymContext* ctx,
                                                   HalaSymExpr*    matrix);

/* ═══════════════════════════════════════════════════════════════════
 * Eigenvalues and eigenvectors
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Compute the characteristic polynomial det(A - λI).
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param matrix   Square matrix; must not be NULL.
 * @param variable Variable name for λ; must not be NULL.
 * @return         Characteristic polynomial, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_charpoly(HalaSymContext* ctx,
                                                   HalaSymExpr*    matrix,
                                                   const char*     variable);

/**
 * Compute eigenvalues (roots of characteristic polynomial).
 *
 * @param ctx           Owning symbolic context; must not be NULL.
 * @param matrix        Square matrix; must not be NULL.
 * @param out_eigenvals Output array for eigenvalues; may be NULL to query count.
 * @param max_count     Maximum eigenvalues to return.
 * @return              Number of eigenvalues found.
 */
HALA_EXPORT int hala_sym_matrix_eigenvals(HalaSymContext* ctx,
                                           HalaSymExpr*    matrix,
                                           HalaSymExpr**   out_eigenvals,
                                           int             max_count);

/**
 * Compute eigenvectors for a given eigenvalue.
 *
 * @param ctx           Owning symbolic context; must not be NULL.
 * @param matrix        Square matrix; must not be NULL.
 * @param eigenvalue    Eigenvalue; must not be NULL.
 * @param out_eigenvecs Output array for eigenvectors; may be NULL to query count.
 * @param max_count     Maximum eigenvectors to return.
 * @return              Number of eigenvectors found.
 */
HALA_EXPORT int hala_sym_matrix_eigenvecs(HalaSymContext* ctx,
                                           HalaSymExpr*    matrix,
                                           HalaSymExpr*    eigenvalue,
                                           HalaSymExpr**   out_eigenvecs,
                                           int             max_count);

/* ═══════════════════════════════════════════════════════════════════
 * Matrix decompositions
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * LU decomposition result.
 */
typedef struct {
    HalaSymExpr* l;           /* Lower triangular matrix              */
    HalaSymExpr* u;           /* Upper triangular matrix              */
    HalaSymExpr* p;           /* Permutation matrix (may be NULL)     */
    bool         success;     /* true if decomposition succeeded      */
} HalaLUResult;

/**
 * Compute LU decomposition: PA = LU.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Matrix to decompose; must not be NULL.
 * @return       LU decomposition result.
 */
HALA_EXPORT HalaLUResult hala_sym_matrix_lu(HalaSymContext* ctx,
                                             HalaSymExpr*    matrix);

/**
 * QR decomposition result.
 */
typedef struct {
    HalaSymExpr* q;           /* Orthogonal matrix                    */
    HalaSymExpr* r;           /* Upper triangular matrix              */
    bool         success;     /* true if decomposition succeeded      */
} HalaQRResult;

/**
 * Compute QR decomposition: A = QR.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Matrix to decompose; must not be NULL.
 * @return       QR decomposition result.
 */
HALA_EXPORT HalaQRResult hala_sym_matrix_qr(HalaSymContext* ctx,
                                             HalaSymExpr*    matrix);

/**
 * Compute row echelon form.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param matrix Matrix; must not be NULL.
 * @return       Row echelon form, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_matrix_rref(HalaSymContext* ctx,
                                               HalaSymExpr*    matrix);

/**
 * Compute the nullspace (kernel) of a matrix.
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param matrix    Matrix; must not be NULL.
 * @param out_basis Output array for basis vectors; may be NULL to query count.
 * @param max_count Maximum basis vectors to return.
 * @return          Dimension of nullspace.
 */
HALA_EXPORT int hala_sym_matrix_nullspace(HalaSymContext* ctx,
                                           HalaSymExpr*    matrix,
                                           HalaSymExpr**   out_basis,
                                           int             max_count);

/**
 * Compute the column space basis.
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param matrix    Matrix; must not be NULL.
 * @param out_basis Output array for basis vectors; may be NULL to query count.
 * @param max_count Maximum basis vectors to return.
 * @return          Dimension of column space.
 */
HALA_EXPORT int hala_sym_matrix_columnspace(HalaSymContext* ctx,
                                             HalaSymExpr*    matrix,
                                             HalaSymExpr**   out_basis,
                                             int             max_count);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_MATRIX_H */
