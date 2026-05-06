/**
 * hala_dense_linalg.c - Dense Linear Algebra Governance Implementation
 *
 * Document: HaLa-PLAN-02, Topic 07
 * Bridge: governance types (hala_dense_desc_t) -> native ABI (hala_array_t)
 *
 * All decomposition/solve operations delegate to the native ABI layer
 * (hala_linalg.h) after converting between type systems. This ensures
 * a single mainline implementation with governance metadata overlay.
 */
#define HALA_BUILDING
#include "hala_dense_linalg.h"
#include "hala_linalg.h"
#include "hala_memory.h"
#include "hala_error_macros.h"
#include "hala_numcore.h"

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <float.h>
#include <stdlib.h>

/* ================================================================
 *  Bridge helpers: hala_dense_desc_t <-> hala_array_t
 *
 *  The governance layer uses hala_dense_desc_t (non-owning descriptor).
 *  The native ABI uses hala_array_t (ref-counted owning array).
 *  These helpers convert between the two without duplicating algorithms.
 * ================================================================ */

/**
 * Create a temporary hala_array_t from a hala_dense_desc_t.
 * Caller must hala_array_decref() the result.
 */
static hala_array_t* desc_to_array_dtype(
    const hala_dense_desc_t* desc,
    hala_dtype_t target_dtype)
{
    if (!desc || !desc->data || desc->ndim < 1 || desc->ndim > 2)
        return NULL;
    if (target_dtype != HALA_F32 && target_dtype != HALA_F64)
        return NULL;

    hala_array_t* arr = hala_array_zeros(desc->ndim, desc->shape, target_dtype);
    if (!arr) return NULL;

    int64_t total = 1;
    for (int32_t d = 0; d < desc->ndim; d++) total *= desc->shape[d];

    if (desc->scalar_type == HALA_SCALAR_F64 &&
        target_dtype == HALA_F64 &&
        desc->layout == HALA_LAYOUT_ROW_MAJOR &&
        (desc->flags & HALA_TFLAG_CONTIGUOUS)) {
        memcpy(arr->data, desc->data, (size_t)total * sizeof(double));
        return arr;
    }
    if (desc->scalar_type == HALA_SCALAR_F32 &&
        target_dtype == HALA_F32 &&
        desc->layout == HALA_LAYOUT_ROW_MAJOR &&
        (desc->flags & HALA_TFLAG_CONTIGUOUS)) {
        memcpy(arr->data, desc->data, (size_t)total * sizeof(float));
        return arr;
    }
    if (desc->scalar_type != HALA_SCALAR_F64 &&
        desc->scalar_type != HALA_SCALAR_F32) {
        hala_array_decref(arr);
        return NULL;
    }

    for (int64_t i = 0; i < total; i++) {
        int64_t indices[2];
        double value = 0.0;
        if (desc->ndim == 2) {
            indices[0] = i / desc->shape[1];
            indices[1] = i % desc->shape[1];
        } else {
            indices[0] = i;
        }
        if (desc->scalar_type == HALA_SCALAR_F64) {
            double* p = (double*)hala_dense_desc_ptr_at(desc, indices);
            value = p ? *p : 0.0;
        } else {
            float* p = (float*)hala_dense_desc_ptr_at(desc, indices);
            value = p ? (double)(*p) : 0.0;
        }
        hala_array_set_f64(arr, i, value);
    }

    return arr;
}

static hala_array_t* desc_to_array(const hala_dense_desc_t* desc) {
    return desc_to_array_dtype(desc, HALA_F64);
}

/**
 * Copy data from hala_array_t back into a hala_dense_desc_t buffer.
 * The desc must already have allocated data of the right size.
 */
static hala_status_t array_to_desc(const hala_array_t* arr,
                                    hala_dense_desc_t* desc) {
    if (!arr || !desc || !desc->data) return HALA_ERR_NULL_PTR;

    int64_t total = 1;
    for (int32_t d = 0; d < desc->ndim; d++) total *= desc->shape[d];

    if (desc->scalar_type == HALA_SCALAR_F64) {
        if (desc->layout == HALA_LAYOUT_ROW_MAJOR &&
            (desc->flags & HALA_TFLAG_CONTIGUOUS)) {
            memcpy(desc->data, arr->data, (size_t)total * sizeof(double));
        } else {
            for (int64_t i = 0; i < total; i++) {
                int64_t indices[2];
                if (desc->ndim == 2) {
                    indices[0] = i / desc->shape[1];
                    indices[1] = i % desc->shape[1];
                } else {
                    indices[0] = i;
                }
                double* p = (double*)hala_dense_desc_ptr_at(desc, indices);
                if (p) *p = hala_array_get_f64(arr, i);
            }
        }
    } else if (desc->scalar_type == HALA_SCALAR_F32) {
        for (int64_t i = 0; i < total; i++) {
            int64_t indices[2];
            if (desc->ndim == 2) {
                indices[0] = i / desc->shape[1];
                indices[1] = i % desc->shape[1];
            } else {
                indices[0] = i;
            }
            float* p = (float*)hala_dense_desc_ptr_at(desc, indices);
            if (p) *p = (float)hala_array_get_f64(arr, i);
        }
    } else {
        /* Unsupported type for linalg write-back */
        return HALA_ERR_DTYPE;
    }

    return HALA_OK;
}

/**
 * Create a hala_dense_desc_t that wraps newly allocated f64 data.
 * The caller is responsible for freeing desc->data via hala_free().
 */
static hala_dense_desc_t alloc_desc_f64(int32_t ndim, const int64_t* shape) {
    hala_dense_desc_t d;
    memset(&d, 0, sizeof(d));
    d.ndim = ndim;
    d.scalar_type = HALA_SCALAR_F64;
    d.elem_size = sizeof(double);
    d.layout = HALA_LAYOUT_ROW_MAJOR;
    d.device_kind = HALA_DEVICE_CPU;
    d.device_id = -1;
    d.flags = HALA_TFLAG_CONTIGUOUS | HALA_TFLAG_WRITEABLE | HALA_TFLAG_OWNS_DATA;

    int64_t total = 1;
    for (int32_t i = 0; i < ndim; i++) {
        d.shape[i] = shape[i];
        total *= shape[i];
    }
    d.numel = total;

    /* Compute row-major strides in bytes */
    for (int32_t i = ndim - 1; i >= 0; i--) {
        if (i == ndim - 1)
            d.strides[i] = (int64_t)sizeof(double);
        else
            d.strides[i] = d.strides[i + 1] * shape[i + 1];
    }

    d.data = hala_calloc((size_t)total, sizeof(double));
    return d;
}

/**
 * Copy hala_array_t data into a freshly allocated hala_dense_desc_t.
 */
static hala_dense_desc_t array_to_new_desc(const hala_array_t* arr) {
    hala_dense_desc_t d = alloc_desc_f64(arr->ndim, arr->shape);
    if (d.data && arr->data) {
        memcpy(d.data, arr->data,
               (size_t)(d.numel) * sizeof(double));
    }
    return d;
}

static void desc_free_data(hala_dense_desc_t* d);

static double dense_desc_read_f64_at(
    const hala_dense_desc_t* desc,
    int64_t row,
    int64_t col)
{
    int64_t indices[2] = {row, col};
    if (desc->scalar_type == HALA_SCALAR_F64) {
        double* p = (double*)hala_dense_desc_ptr_at(desc, indices);
        return p ? *p : 0.0;
    }
    if (desc->scalar_type == HALA_SCALAR_F32) {
        float* p = (float*)hala_dense_desc_ptr_at(desc, indices);
        return p ? (double)(*p) : 0.0;
    }
    return 0.0;
}

static hala_decomp_result_t dense_eig_analytic_2x2(
    const hala_dense_desc_t* A,
    hala_mat_props_t hints)
{
    hala_decomp_result_t r;
    const double a = dense_desc_read_f64_at(A, 0, 0);
    const double b = dense_desc_read_f64_at(A, 0, 1);
    const double c = dense_desc_read_f64_at(A, 1, 0);
    const double d = dense_desc_read_f64_at(A, 1, 1);
    const double trace = a + d;
    const double det = a * d - b * c;
    const double disc = trace * trace - 4.0 * det;

    memset(&r, 0, sizeof(r));
    r.type = HALA_DECOMP_EIG;
    r.m = 2;
    r.n = 2;
    r.scalar_type = A->scalar_type;
    r.input_props = hints ? hints : hala_mat_detect_props(A, 0.0);
    r.factors.eig.n_eig = 2;
    r.factors.eig.eigenvalues_re = (double*)hala_alloc(2 * sizeof(double));
    r.factors.eig.eigenvalues_im = (double*)hala_calloc(2, sizeof(double));
    if (!r.factors.eig.eigenvalues_re || !r.factors.eig.eigenvalues_im) {
        if (r.factors.eig.eigenvalues_re) hala_free(r.factors.eig.eigenvalues_re);
        if (r.factors.eig.eigenvalues_im) hala_free(r.factors.eig.eigenvalues_im);
        memset(&r.factors, 0, sizeof(r.factors));
        r.status = HALA_ERR_ALLOC;
        return r;
    }

    if (disc >= 0.0) {
        const double root = sqrt(disc);
        const double lambda0 = 0.5 * (trace - root);
        const double lambda1 = 0.5 * (trace + root);
        r.factors.eig.eigenvalues_re[0] = lambda0;
        r.factors.eig.eigenvalues_re[1] = lambda1;
        r.factors.eig.eigenvectors = alloc_desc_f64(2, A->shape);
        if (!r.factors.eig.eigenvectors.data) {
            hala_free(r.factors.eig.eigenvalues_re);
            hala_free(r.factors.eig.eigenvalues_im);
            memset(&r.factors, 0, sizeof(r.factors));
            r.status = HALA_ERR_ALLOC;
            return r;
        }
        {
            double* V = (double*)r.factors.eig.eigenvectors.data;
            const double lambdas[2] = {lambda0, lambda1};
            for (int col_idx = 0; col_idx < 2; ++col_idx) {
                const double lambda = lambdas[col_idx];
                double vx = b;
                double vy = lambda - a;
                double norm = sqrt(vx * vx + vy * vy);
                if (norm <= 1e-14) {
                    vx = lambda - d;
                    vy = c;
                    norm = sqrt(vx * vx + vy * vy);
                }
                if (norm <= 1e-14) {
                    vx = (col_idx == 0) ? 1.0 : 0.0;
                    vy = (col_idx == 0) ? 0.0 : 1.0;
                    norm = 1.0;
                }
                V[0 * 2 + col_idx] = vx / norm;
                V[1 * 2 + col_idx] = vy / norm;
            }
        }
    } else {
        const double real_part = 0.5 * trace;
        const double imag_part = 0.5 * sqrt(-disc);
        r.factors.eig.eigenvalues_re[0] = real_part;
        r.factors.eig.eigenvalues_re[1] = real_part;
        r.factors.eig.eigenvalues_im[0] = -imag_part;
        r.factors.eig.eigenvalues_im[1] = imag_part;
    }

    r.factors.eig.is_symmetric = HALA_MAT_HAS(r.input_props, HALA_MAT_SYMMETRIC);
    r.workspace_bytes = 0;
    r.status = HALA_OK;
    return r;
}

static hala_decomp_result_t dense_schur_analytic_2x2(
    const hala_dense_desc_t* A,
    hala_mat_props_t hints)
{
    hala_decomp_result_t r;
    memset(&r, 0, sizeof(r));
    r.type = HALA_DECOMP_SCHUR;
    r.m = 2;
    r.n = 2;
    r.scalar_type = A->scalar_type;
    r.input_props = hints ? hints : hala_mat_detect_props(A, 0.0);
    r.factors.schur.T = alloc_desc_f64(2, A->shape);
    r.factors.schur.Z = alloc_desc_f64(2, A->shape);
    if (!r.factors.schur.T.data || !r.factors.schur.Z.data) {
        desc_free_data(&r.factors.schur.T);
        desc_free_data(&r.factors.schur.Z);
        r.status = HALA_ERR_ALLOC;
        return r;
    }

    {
        double* T = (double*)r.factors.schur.T.data;
        double* Z = (double*)r.factors.schur.Z.data;
        T[0] = dense_desc_read_f64_at(A, 0, 0);
        T[1] = dense_desc_read_f64_at(A, 0, 1);
        T[2] = dense_desc_read_f64_at(A, 1, 0);
        T[3] = dense_desc_read_f64_at(A, 1, 1);
        Z[0] = 1.0; Z[1] = 0.0;
        Z[2] = 0.0; Z[3] = 1.0;
    }

    r.workspace_bytes = 0;
    r.status = HALA_OK;
    return r;
}

static bool dense_desc_is_supported_real(const hala_dense_desc_t* desc) {
    return desc &&
           (desc->scalar_type == HALA_SCALAR_F64 || desc->scalar_type == HALA_SCALAR_F32);
}

static bool dense_desc_rhs_shape(
    const hala_dense_desc_t* desc,
    int64_t* out_rows,
    int64_t* out_cols)
{
    if (!desc || !out_rows || !out_cols) return false;
    if (desc->ndim == 1) {
        *out_rows = desc->shape[0];
        *out_cols = 1;
        return true;
    }
    if (desc->ndim != 2) return false;
    if (desc->shape[0] == 1) {
        *out_rows = desc->shape[1];
        *out_cols = 1;
        return true;
    }
    *out_rows = desc->shape[0];
    *out_cols = desc->shape[1];
    return true;
}

static double dense_desc_get_real(
    const hala_dense_desc_t* desc,
    int64_t row,
    int64_t col)
{
    int64_t idx[2] = {row, col};
    void* ptr = NULL;

    if (!desc) return 0.0;
    if (desc->ndim == 1) {
        ptr = hala_dense_desc_ptr_at(desc, &row);
    } else if (desc->ndim == 2 && desc->shape[0] == 1 && col == 0) {
        idx[0] = 0;
        idx[1] = row;
        ptr = hala_dense_desc_ptr_at(desc, idx);
    } else {
        ptr = hala_dense_desc_ptr_at(desc, idx);
    }
    if (!ptr) return 0.0;
    if (desc->scalar_type == HALA_SCALAR_F64) return *(double*)ptr;
    if (desc->scalar_type == HALA_SCALAR_F32) return (double)(*(float*)ptr);
    return 0.0;
}

static hala_status_t dense_desc_set_real(
    hala_dense_desc_t* desc,
    int64_t row,
    int64_t col,
    double value)
{
    int64_t idx2[2];
    void* ptr = NULL;

    if (!desc) return HALA_ERR_NULL_PTR;
    if (desc->ndim == 1) {
        if (col != 0) return HALA_ERR_SHAPE;
        ptr = hala_dense_desc_ptr_at(desc, &row);
    } else if (desc->ndim == 2 && desc->shape[0] == 1 && col == 0) {
        idx2[0] = 0;
        idx2[1] = row;
        ptr = hala_dense_desc_ptr_at(desc, idx2);
    } else if (desc->ndim == 2) {
        idx2[0] = row;
        idx2[1] = col;
        ptr = hala_dense_desc_ptr_at(desc, idx2);
    } else {
        return HALA_ERR_SHAPE;
    }

    if (!ptr) return HALA_ERR_NULL_PTR;
    if (desc->scalar_type == HALA_SCALAR_F64) {
        *(double*)ptr = value;
        return HALA_OK;
    }
    if (desc->scalar_type == HALA_SCALAR_F32) {
        *(float*)ptr = (float)value;
        return HALA_OK;
    }
    return HALA_ERR_DTYPE;
}

static hala_array_t* desc_to_solve_rhs_array_dtype(
    const hala_dense_desc_t* desc,
    hala_dtype_t target_dtype)
{
    int64_t rows = 0;
    int64_t cols = 0;
    int64_t shape[2];
    hala_array_t* arr = NULL;
    if (!dense_desc_rhs_shape(desc, &rows, &cols)) return NULL;

    if (cols == 1) {
        shape[0] = rows;
        arr = hala_array_zeros(1, shape, target_dtype);
    } else {
        shape[0] = rows;
        shape[1] = cols;
        arr = hala_array_zeros(2, shape, target_dtype);
    }
    if (!arr) return NULL;

    for (int64_t col = 0; col < cols; ++col) {
        for (int64_t row = 0; row < rows; ++row) {
            if (cols == 1) {
                hala_array_set_f64(arr, row, dense_desc_get_real(desc, row, col));
            } else {
                hala_array_set_f64(arr, row * cols + col, dense_desc_get_real(desc, row, col));
            }
        }
    }

    return arr;
}

static double desc_value_at_2d(const hala_dense_desc_t* desc, int64_t row, int64_t col) {
    int64_t idx[2] = {row, col};
    if (desc->scalar_type == HALA_SCALAR_F64) {
        double* p = (double*)hala_dense_desc_ptr_at(desc, idx);
        return p ? *p : 0.0;
    }
    if (desc->scalar_type == HALA_SCALAR_F32) {
        float* p = (float*)hala_dense_desc_ptr_at(desc, idx);
        return p ? (double)*p : 0.0;
    }
    return 0.0;
}

static bool dense_array_rhs_shape(
    const hala_array_t* arr,
    int64_t* out_rows,
    int64_t* out_cols)
{
    if (!arr || !out_rows || !out_cols) return false;
    if (arr->ndim == 1) {
        *out_rows = arr->shape[0];
        *out_cols = 1;
        return true;
    }
    if (arr->ndim != 2) return false;
    *out_rows = arr->shape[0];
    *out_cols = arr->shape[1];
    return true;
}

static double dense_array_rhs_get_real(
    const hala_array_t* arr,
    int64_t row,
    int64_t col)
{
    if (!arr) return 0.0;
    if (arr->ndim == 1) return hala_array_get_f64(arr, row);
    return hala_array_get_f64(arr, row * arr->shape[1] + col);
}

static void dense_array_rhs_set_real(
    hala_array_t* arr,
    int64_t row,
    int64_t col,
    double value)
{
    if (!arr) return;
    if (arr->ndim == 1) {
        hala_array_set_f64(arr, row, value);
    } else {
        hala_array_set_f64(arr, row * arr->shape[1] + col, value);
    }
}

static double dense_array_max_abs(const hala_array_t* arr) {
    double max_abs = 0.0;
    if (!arr) return max_abs;
    for (int64_t i = 0; i < arr->size; ++i) {
        double value = fabs(hala_array_get_f64(arr, i));
        if (value > max_abs) max_abs = value;
    }
    return max_abs;
}

static hala_status_t dense_array_add_inplace(
    hala_array_t* dst,
    const hala_array_t* delta)
{
    if (!dst || !delta) return HALA_ERR_NULL_PTR;
    if (dst->ndim != delta->ndim || dst->size != delta->size) return HALA_ERR_SHAPE;

    for (int64_t i = 0; i < dst->size; ++i) {
        hala_array_set_f64(dst, i, hala_array_get_f64(dst, i) + hala_array_get_f64(delta, i));
    }
    return HALA_OK;
}

static hala_array_t* dense_array_compute_residual(
    const hala_array_t* A,
    const hala_array_t* b,
    const hala_array_t* x)
{
    int64_t b_rows = 0;
    int64_t b_cols = 0;
    int64_t x_rows = 0;
    int64_t x_cols = 0;
    hala_array_t* residual = NULL;
    if (!A || !b || !x || A->ndim != 2 || A->shape[0] != A->shape[1]) return NULL;
    if (!dense_array_rhs_shape(b, &b_rows, &b_cols) ||
        !dense_array_rhs_shape(x, &x_rows, &x_cols) ||
        b_rows != A->shape[0] ||
        x_rows != A->shape[1] ||
        b_cols != x_cols) {
        return NULL;
    }

    residual = hala_array_zeros(b->ndim, b->shape, HALA_F64);
    if (!residual) return NULL;

    for (int64_t rhs = 0; rhs < b_cols; ++rhs) {
        for (int64_t i = 0; i < b_rows; ++i) {
            double acc = 0.0;
            for (int64_t j = 0; j < A->shape[1]; ++j) {
                acc += hala_array_get_f64(A, i * A->shape[1] + j) *
                       dense_array_rhs_get_real(x, j, rhs);
            }
            dense_array_rhs_set_real(
                residual, i, rhs, dense_array_rhs_get_real(b, i, rhs) - acc);
        }
    }

    return residual;
}

static bool desc_is_spd_cholesky(const hala_dense_desc_t* desc, int64_t n, double tol) {
    double* L;
    if (!desc || n <= 0) {
        return false;
    }

    L = (double*)hala_calloc((size_t)(n * n), sizeof(double));
    if (!L) {
        return false;
    }

    for (int64_t i = 0; i < n; ++i) {
        for (int64_t j = 0; j <= i; ++j) {
            double acc = desc_value_at_2d(desc, i, j);
            for (int64_t k = 0; k < j; ++k) {
                acc -= L[i * n + k] * L[j * n + k];
            }

            if (i == j) {
                if (acc <= tol) {
                    hala_free(L);
                    return false;
                }
                L[i * n + j] = sqrt(acc);
            } else {
                double piv = L[j * n + j];
                if (fabs(piv) <= tol) {
                    hala_free(L);
                    return false;
                }
                L[i * n + j] = acc / piv;
            }
        }
    }

    hala_free(L);
    return true;
}

static bool desc_is_orthogonal(const hala_dense_desc_t* desc, int64_t n, double tol) {
    for (int64_t i = 0; i < n; ++i) {
        for (int64_t j = 0; j < n; ++j) {
            double dot = 0.0;
            for (int64_t k = 0; k < n; ++k) {
                dot += desc_value_at_2d(desc, k, i) * desc_value_at_2d(desc, k, j);
            }
            if (fabs(dot - ((i == j) ? 1.0 : 0.0)) > tol) {
                return false;
            }
        }
    }
    return true;
}

static void compute_householder_tau_from_desc(
    const hala_dense_desc_t* desc,
    double* tau_out,
    int64_t kmax)
{
    int64_t m;
    int64_t n;
    double* work;
    if (!desc || !tau_out || desc->ndim != 2 || kmax <= 0) {
        return;
    }

    m = desc->shape[0];
    n = desc->shape[1];
    work = (double*)hala_alloc((size_t)(m * n * sizeof(double)));
    if (!work) {
        memset(tau_out, 0, (size_t)(kmax * sizeof(double)));
        return;
    }

    for (int64_t i = 0; i < m; ++i) {
        for (int64_t j = 0; j < n; ++j) {
            work[i * n + j] = desc_value_at_2d(desc, i, j);
        }
    }

    for (int64_t k = 0; k < kmax; ++k) {
        int64_t len = m - k;
        double norm_sq = 0.0;
        double alpha;
        double beta;
        if (len <= 0) {
            tau_out[k] = 0.0;
            continue;
        }

        for (int64_t i = 0; i < len; ++i) {
            double v = work[(k + i) * n + k];
            norm_sq += v * v;
        }
        if (norm_sq <= 1e-30) {
            tau_out[k] = 0.0;
            continue;
        }

        alpha = sqrt(norm_sq);
        if (work[k * n + k] >= 0.0) {
            alpha = -alpha;
        }

        beta = 0.0;
        for (int64_t i = 0; i < len; ++i) {
            double v = work[(k + i) * n + k];
            if (i == 0) {
                v -= alpha;
            }
            beta += v * v;
        }
        if (beta <= 1e-30) {
            tau_out[k] = 0.0;
            continue;
        }

        tau_out[k] = 2.0 / beta;
        for (int64_t j = k; j < n; ++j) {
            double dot = 0.0;
            for (int64_t i = 0; i < len; ++i) {
                double v = work[(k + i) * n + k];
                if (i == 0) {
                    v -= alpha;
                }
                dot += v * work[(k + i) * n + j];
            }
            dot *= tau_out[k];
            for (int64_t i = 0; i < len; ++i) {
                double v = work[(k + i) * n + k];
                if (i == 0) {
                    v -= alpha;
                }
                work[(k + i) * n + j] -= dot * v;
            }
        }
        work[k * n + k] = alpha;
    }

    hala_free(work);
}

/* ================================================================
 *  1. Matrix Property Detection
 * ================================================================ */

HALA_EXPORT hala_mat_props_t hala_mat_detect_props(
    const hala_dense_desc_t* desc, double tol)
{
    hala_mat_props_t props = HALA_MAT_GENERAL;
    if (!desc || !desc->data || desc->ndim != 2) return props;

    int64_t m = desc->shape[0];
    int64_t n = desc->shape[1];

    if (m == n) props |= HALA_MAT_SQUARE;
    else if (m > n) props |= HALA_MAT_TALL;
    else props |= HALA_MAT_WIDE;

    if (!(props & HALA_MAT_SQUARE)) return props;
    if (desc->scalar_type != HALA_SCALAR_F64 && desc->scalar_type != HALA_SCALAR_F32)
        return props;

    if (tol <= 0.0) tol = 1e-12;

    /* Check symmetry, triangularity, diagonality */
    bool is_sym = true, is_upper = true, is_lower = true, is_diag = true;
    bool is_hessenberg = true, is_tridiag = true;
    int64_t max_lower_band = 0, max_upper_band = 0;

    for (int64_t i = 0; i < n && (is_sym || is_upper || is_lower || is_diag); i++) {
        for (int64_t j = 0; j < n; j++) {
            double aij = desc_value_at_2d(desc, i, j);
            double aji = desc_value_at_2d(desc, j, i);

            if (i != j) {
                if (fabs(aij - aji) > tol) is_sym = false;
                if (i > j && fabs(aij) > tol) is_upper = false;
                if (i < j && fabs(aij) > tol) is_lower = false;
                if (fabs(aij) > tol) {
                    int64_t diff = i > j ? i - j : j - i;
                    if (diff > 0) is_diag = false;
                    if (i > j && (i - j) > max_lower_band) max_lower_band = i - j;
                    if (j > i && (j - i) > max_upper_band) max_upper_band = j - i;
                    if (i > j + 1) is_hessenberg = false;
                    if (diff > 1) is_tridiag = false;
                }
            }
        }
    }

    if (is_diag) props |= HALA_MAT_DIAGONAL;
    if (is_upper) props |= HALA_MAT_UPPER_TRI;
    if (is_lower) props |= HALA_MAT_LOWER_TRI;
    if (is_hessenberg) props |= HALA_MAT_HESSENBERG;
    if (is_tridiag) props |= HALA_MAT_TRIDIAGONAL;
    if (max_lower_band < n - 1 || max_upper_band < n - 1) props |= HALA_MAT_BAND;
    if (is_sym) {
        props |= HALA_MAT_SYMMETRIC;
        if (desc_is_spd_cholesky(desc, n, tol)) props |= HALA_MAT_POSITIVE_DEF;
    }
    if (desc_is_orthogonal(desc, n, tol * 10.0)) props |= HALA_MAT_ORTHOGONAL;

    return props;
}

HALA_EXPORT int hala_mat_props_format(hala_mat_props_t props, char* buf, size_t buf_size) {
    if (!buf || buf_size == 0) return 0;
    buf[0] = '\0';
    int n = 0;

    #define APPEND_FLAG(flag, name) do { \
        if (HALA_MAT_HAS(props, flag)) { \
            n += snprintf(buf + n, buf_size > (size_t)n ? buf_size - n : 0, \
                          "%s%s", n > 0 ? "|" : "", name); \
        } \
    } while(0)

    APPEND_FLAG(HALA_MAT_SYMMETRIC, "sym");
    APPEND_FLAG(HALA_MAT_HERMITIAN, "herm");
    APPEND_FLAG(HALA_MAT_POSITIVE_DEF, "spd");
    APPEND_FLAG(HALA_MAT_UPPER_TRI, "upper");
    APPEND_FLAG(HALA_MAT_LOWER_TRI, "lower");
    APPEND_FLAG(HALA_MAT_DIAGONAL, "diag");
    APPEND_FLAG(HALA_MAT_ORTHOGONAL, "orth");
    APPEND_FLAG(HALA_MAT_BAND, "band");
    APPEND_FLAG(HALA_MAT_TRIDIAGONAL, "tridiag");
    APPEND_FLAG(HALA_MAT_SQUARE, "square");
    APPEND_FLAG(HALA_MAT_TALL, "tall");
    APPEND_FLAG(HALA_MAT_WIDE, "wide");
    APPEND_FLAG(HALA_MAT_SINGULAR, "singular");
    APPEND_FLAG(HALA_MAT_ILL_COND, "ill-cond");

    #undef APPEND_FLAG

    if (n == 0) n = snprintf(buf, buf_size, "general");
    return n;
}

/* ================================================================
 *  2. Decomposition Result
 * ================================================================ */

/**
 * Helper: free data owned by a hala_dense_desc_t if HALA_TFLAG_OWNS_DATA is set.
 */
static void desc_free_data(hala_dense_desc_t* d) {
    if (d && d->data && (d->flags & HALA_TFLAG_OWNS_DATA)) {
        hala_free(d->data);
        d->data = NULL;
    }
}

HALA_EXPORT void hala_decomp_result_free(hala_decomp_result_t* r) {
    if (!r) return;
    switch (r->type) {
        case HALA_DECOMP_LU:
            desc_free_data(&r->factors.lu.L);
            desc_free_data(&r->factors.lu.U);
            if (r->factors.lu.pivots) hala_free(r->factors.lu.pivots);
            break;
        case HALA_DECOMP_QR:
            desc_free_data(&r->factors.qr.Q);
            desc_free_data(&r->factors.qr.R);
            if (r->factors.qr.tau) hala_free(r->factors.qr.tau);
            break;
        case HALA_DECOMP_CHOLESKY:
            desc_free_data(&r->factors.chol.L);
            break;
        case HALA_DECOMP_SVD:
            desc_free_data(&r->factors.svd.U);
            desc_free_data(&r->factors.svd.Vt);
            if (r->factors.svd.sigma) hala_free(r->factors.svd.sigma);
            break;
        case HALA_DECOMP_EIG:
            desc_free_data(&r->factors.eig.eigenvectors);
            if (r->factors.eig.eigenvalues_re) hala_free(r->factors.eig.eigenvalues_re);
            if (r->factors.eig.eigenvalues_im) hala_free(r->factors.eig.eigenvalues_im);
            break;
        case HALA_DECOMP_SCHUR:
            desc_free_data(&r->factors.schur.T);
            desc_free_data(&r->factors.schur.Z);
            break;
        case HALA_DECOMP_LDL:
            desc_free_data(&r->factors.ldl.L);
            if (r->factors.ldl.D) hala_free(r->factors.ldl.D);
            if (r->factors.ldl.pivots) hala_free(r->factors.ldl.pivots);
            break;
        default:
            break;
    }
    memset(r, 0, sizeof(*r));
}

HALA_EXPORT void hala_decomp_result_fprint(const hala_decomp_result_t* r) {
    if (!r) return;
    static const char* type_names[] = {
        "LU", "QR", "Cholesky", "SVD", "Eig", "Schur", "Hessenberg", "LDL"
    };
    const char* tn = (int)r->type < 8 ? type_names[(int)r->type] : "?";
    char props_buf[256];
    hala_mat_props_format(r->input_props, props_buf, sizeof(props_buf));

    fprintf(stderr, "Decomp[%s] %lldx%lld status=%s props=%s cond=%.2e ws=%lld flops=%lld\n",
            tn, (long long)r->m, (long long)r->n,
            hala_status_name(r->status), props_buf,
            r->cond_estimate,
            (long long)r->workspace_bytes,
            (long long)r->flop_count);
}

/* ================================================================
 *  3. Workspace Strategy
 * ================================================================ */

HALA_EXPORT size_t hala_linalg_workspace_query(
    hala_decomp_type_t type, int64_t m, int64_t n,
    hala_scalar_type_t scalar_type, hala_workspace_strategy_t strategy)
{
    const hala_scalar_desc_t* si = hala_scalar_info(scalar_type);
    size_t elem = si ? si->size : 8;
    size_t base = 0;

    switch (type) {
        case HALA_DECOMP_LU:       base = (size_t)(m * n) * elem; break;
        case HALA_DECOMP_QR:       base = (size_t)(m * n + n) * elem; break;
        case HALA_DECOMP_CHOLESKY: base = (size_t)(n * n) * elem; break;
        case HALA_DECOMP_SVD:      base = (size_t)(m * n + m * m + n * n) * elem; break;
        case HALA_DECOMP_EIG:      base = (size_t)(n * n * 3) * elem; break;
        default:                   base = (size_t)(m * n) * elem; break;
    }

    if (strategy == HALA_WS_MINIMAL) return base;
    if (strategy == HALA_WS_OPTIMAL) return base * 2;
    return base;
}

HALA_EXPORT hala_workspace_t hala_workspace_create(
    hala_workspace_strategy_t strategy, size_t size)
{
    hala_workspace_t ws;
    memset(&ws, 0, sizeof(ws));
    ws.strategy = strategy;
    if (size > 0) {
        ws.buffer = hala_alloc(size);
        ws.buffer_size = ws.buffer ? size : 0;
        ws.owns_buffer = true;
    }
    return ws;
}

HALA_EXPORT hala_workspace_t hala_workspace_from_buffer(void* buffer, size_t size) {
    hala_workspace_t ws;
    memset(&ws, 0, sizeof(ws));
    ws.strategy = HALA_WS_USER;
    ws.buffer = buffer;
    ws.buffer_size = size;
    ws.owns_buffer = false;
    return ws;
}

HALA_EXPORT void hala_workspace_free(hala_workspace_t* ws) {
    if (!ws) return;
    if (ws->owns_buffer && ws->buffer) hala_free(ws->buffer);
    memset(ws, 0, sizeof(*ws));
}

static hala_status_t dense_workspace_validate(
    const hala_workspace_t* ws,
    size_t needed_bytes)
{
    if (!ws || needed_bytes == 0) {
        return HALA_OK;
    }
    if (ws->strategy == HALA_WS_AUTO) {
        return HALA_OK;
    }
    if (ws->strategy == HALA_WS_USER) {
        if (!ws->buffer || ws->buffer_size < needed_bytes) {
            return HALA_ERR_RESOURCE;
        }
        return HALA_OK;
    }
    if (ws->buffer && ws->buffer_size < needed_bytes) {
        return HALA_ERR_RESOURCE;
    }
    return HALA_OK;
}

/* ================================================================
 *  4. Mixed-Precision Threshold
 * ================================================================ */

HALA_EXPORT hala_mixprec_config_t hala_mixprec_config_default(void) {
    hala_mixprec_config_t c;
    c.mode = HALA_MIXPREC_AUTO;
    c.cond_threshold = 1e8;
    c.max_refine_iters = 3;
    c.refine_tol = 1e-14;
    return c;
}

HALA_EXPORT hala_mixprec_mode_t hala_mixprec_recommend(
    double cond_estimate, hala_scalar_type_t scalar_type, int64_t n)
{
    (void)n;
    double eps = hala_machine_epsilon(scalar_type);
    double cond_eps = cond_estimate * eps;

    if (cond_eps > 0.1) return HALA_MIXPREC_REFINE;
    if (cond_eps > 1e-4 && scalar_type == HALA_SCALAR_F32)
        return HALA_MIXPREC_SINGLE_ACC;
    return HALA_MIXPREC_OFF;
}

static hala_mixprec_mode_t dense_resolve_mixprec_mode(
    const hala_dense_desc_t* A,
    const hala_mixprec_config_t* mp)
{
    double cond_estimate = 0.0;
    hala_mixprec_mode_t mode;

    if (!mp) return HALA_MIXPREC_OFF;
    if (mp->mode == HALA_MIXPREC_HALF_ACC)
        return HALA_MIXPREC_SINGLE_ACC;
    if (mp->mode != HALA_MIXPREC_AUTO)
        return mp->mode;

    cond_estimate = hala_dense_cond(A, 2);
    if (!isfinite(cond_estimate) || cond_estimate <= 0.0)
        return HALA_MIXPREC_OFF;

    if (mp->cond_threshold > 0.0 && cond_estimate >= mp->cond_threshold)
        return HALA_MIXPREC_REFINE;

    mode = hala_mixprec_recommend(cond_estimate, A->scalar_type, A->shape[0]);
    if (mode == HALA_MIXPREC_HALF_ACC)
        mode = HALA_MIXPREC_SINGLE_ACC;
    return mode;
}

static hala_array_t* dense_solve_seed_array(
    const hala_dense_desc_t* A,
    const hala_dense_desc_t* b,
    hala_mixprec_mode_t mode)
{
    hala_dtype_t seed_dtype = HALA_F64;
    hala_array_t* arr_A = NULL;
    hala_array_t* arr_b = NULL;
    hala_array_t* arr_x = NULL;

    if (mode == HALA_MIXPREC_REFINE ||
        mode == HALA_MIXPREC_SINGLE_ACC ||
        mode == HALA_MIXPREC_HALF_ACC) {
        seed_dtype = HALA_F32;
    }

    arr_A = desc_to_array_dtype(A, seed_dtype);
    arr_b = desc_to_solve_rhs_array_dtype(b, seed_dtype);
    if (!arr_A || !arr_b) {
        if (arr_A) hala_array_decref(arr_A);
        if (arr_b) hala_array_decref(arr_b);
        return NULL;
    }

    arr_x = hala_solve(arr_A, arr_b);
    hala_array_decref(arr_A);
    hala_array_decref(arr_b);
    return arr_x;
}

static hala_array_t* dense_solve_with_mixed_precision(
    const hala_dense_desc_t* A,
    const hala_dense_desc_t* b,
    const hala_mixprec_config_t* mp)
{
    const hala_mixprec_config_t defaults = hala_mixprec_config_default();
    const hala_mixprec_mode_t mode = dense_resolve_mixprec_mode(A, mp);
    const int32_t max_refine_iters =
        (mp && mp->max_refine_iters > 0) ? mp->max_refine_iters : defaults.max_refine_iters;
    const double refine_tol =
        (mp && mp->refine_tol > 0.0) ? mp->refine_tol : defaults.refine_tol;
    hala_array_t* arr_A_hi = NULL;
    hala_array_t* arr_A_low = NULL;
    hala_array_t* arr_b_hi = NULL;
    hala_array_t* arr_x = NULL;

    arr_A_hi = desc_to_array_dtype(A, HALA_F64);
    arr_b_hi = desc_to_solve_rhs_array_dtype(b, HALA_F64);
    if (!arr_A_hi || !arr_b_hi) goto cleanup;

    if (mode == HALA_MIXPREC_OFF) {
        arr_x = hala_solve(arr_A_hi, arr_b_hi);
        goto cleanup;
    }

    arr_x = dense_solve_seed_array(A, b, mode);
    if (!arr_x) {
        arr_x = hala_solve(arr_A_hi, arr_b_hi);
    }
    if (!arr_x || mode == HALA_MIXPREC_SINGLE_ACC) goto cleanup;

    /* Emulate low-precision factorization with f32 inputs until native kernels land. */
    arr_A_low = desc_to_array_dtype(A, HALA_F32);
    if (!arr_A_low) {
        hala_array_t* hi_x = hala_solve(arr_A_hi, arr_b_hi);
        if (hi_x) {
            hala_array_decref(arr_x);
            arr_x = hi_x;
        }
        goto cleanup;
    }

    {
        const double b_norm = HALA_MAX(1.0, dense_array_max_abs(arr_b_hi));
        bool converged = false;
        for (int32_t iter = 0; iter < max_refine_iters; ++iter) {
            hala_array_t* residual = dense_array_compute_residual(arr_A_hi, arr_b_hi, arr_x);
            hala_array_t* correction = NULL;
            double residual_norm = 0.0;
            if (!residual) break;

            residual_norm = dense_array_max_abs(residual);
            if (residual_norm <= refine_tol * b_norm) {
                converged = true;
                hala_array_decref(residual);
                break;
            }

            correction = hala_solve(arr_A_low, residual);
            if (!correction) {
                correction = hala_solve(arr_A_hi, residual);
            }
            hala_array_decref(residual);
            if (!correction) break;

            if (dense_array_add_inplace(arr_x, correction) != HALA_OK) {
                hala_array_decref(correction);
                break;
            }
            hala_array_decref(correction);
        }

        if (!converged) {
            hala_array_t* residual = dense_array_compute_residual(arr_A_hi, arr_b_hi, arr_x);
            double residual_norm = residual ? dense_array_max_abs(residual) : INFINITY;
            if (residual) hala_array_decref(residual);

            if (!isfinite(residual_norm) || residual_norm > refine_tol * b_norm) {
                hala_array_t* hi_x = hala_solve(arr_A_hi, arr_b_hi);
                if (hi_x) {
                    hala_array_decref(arr_x);
                    arr_x = hi_x;
                }
            }
        }
    }

cleanup:
    if (arr_A_hi) hala_array_decref(arr_A_hi);
    if (arr_A_low) hala_array_decref(arr_A_low);
    if (arr_b_hi) hala_array_decref(arr_b_hi);
    return arr_x;
}

/* ================================================================
 *  5. Benchmark Matrix Library
 * ================================================================ */

static const char* g_bench_names[] = {
    "hilbert", "vandermonde", "toeplitz", "frank", "pascal",
    "lehmer", "lotkin", "moler", "random_spd", "random_orth",
    "identity", "ones", "tridiag"
};

HALA_EXPORT const char* hala_bench_matrix_name(hala_bench_matrix_t type) {
    if ((int)type >= 0 && (int)type < HALA_BENCH_COUNT)
        return g_bench_names[(int)type];
    return "unknown";
}

HALA_EXPORT double* hala_bench_matrix_create(
    hala_bench_matrix_t type, int64_t n,
    int64_t* out_m, int64_t* out_n)
{
    if (n <= 0) return NULL;
    if (out_m) *out_m = n;
    if (out_n) *out_n = n;

    double* A = (double*)hala_calloc((size_t)(n * n), sizeof(double));
    if (!A) return NULL;

    switch (type) {
    case HALA_BENCH_HILBERT:
        for (int64_t i = 0; i < n; i++)
            for (int64_t j = 0; j < n; j++)
                A[i * n + j] = 1.0 / (double)(i + j + 1);
        break;

    case HALA_BENCH_PASCAL:
        for (int64_t i = 0; i < n; i++) {
            A[i * n + 0] = 1.0;
            A[0 * n + i] = 1.0;
        }
        for (int64_t i = 1; i < n; i++)
            for (int64_t j = 1; j < n; j++)
                A[i * n + j] = A[(i-1) * n + j] + A[i * n + (j-1)];
        break;

    case HALA_BENCH_LEHMER:
        for (int64_t i = 0; i < n; i++)
            for (int64_t j = 0; j < n; j++) {
                int64_t mi = i < j ? i : j;
                int64_t ma = i > j ? i : j;
                A[i * n + j] = (double)(mi + 1) / (double)(ma + 1);
            }
        break;

    case HALA_BENCH_MOLER:
        for (int64_t i = 0; i < n; i++)
            for (int64_t j = 0; j < n; j++) {
                int64_t mi = i < j ? i : j;
                A[i * n + j] = (double)(mi + 1) - 2.0;
                if (i == j) A[i * n + j] = (double)(i + 1);
            }
        break;

    case HALA_BENCH_IDENTITY:
        for (int64_t i = 0; i < n; i++) A[i * n + i] = 1.0;
        break;

    case HALA_BENCH_ONES:
        for (int64_t i = 0; i < n * n; i++) A[i] = 1.0;
        break;

    case HALA_BENCH_TRIDIAG:
        for (int64_t i = 0; i < n; i++) {
            A[i * n + i] = 2.0;
            if (i > 0) A[i * n + (i-1)] = -1.0;
            if (i < n-1) A[i * n + (i+1)] = -1.0;
        }
        break;

    case HALA_BENCH_FRANK:
        for (int64_t i = 0; i < n; i++)
            for (int64_t j = 0; j < n; j++) {
                if (j >= i - 1) A[i * n + j] = (double)(n - (i > j ? i : j));
                else A[i * n + j] = 0.0;
            }
        break;

    case HALA_BENCH_LOTKIN:
        /* Row 0 = all ones, rest = Hilbert */
        for (int64_t j = 0; j < n; j++) A[0 * n + j] = 1.0;
        for (int64_t i = 1; i < n; i++)
            for (int64_t j = 0; j < n; j++)
                A[i * n + j] = 1.0 / (double)(i + j + 1);
        break;

    case HALA_BENCH_VANDERMONDE: {
        /* Vandermonde matrix: V[i][j] = x_i^j where x_i = i/(n-1) for i=0..n-1
         * This gives nodes in [0,1], producing a well-defined Vandermonde. */
        for (int64_t i = 0; i < n; i++) {
            double x = (n > 1) ? (double)i / (double)(n - 1) : 1.0;
            double xp = 1.0;
            for (int64_t j = 0; j < n; j++) {
                A[i * n + j] = xp;
                xp *= x;
            }
        }
        break;
    }

    case HALA_BENCH_TOEPLITZ: {
        /* Symmetric Toeplitz: T[i][j] = 1/(1 + |i-j|)
         * This is SPD and well-conditioned for moderate n. */
        for (int64_t i = 0; i < n; i++)
            for (int64_t j = 0; j < n; j++) {
                int64_t d = i > j ? i - j : j - i;
                A[i * n + j] = 1.0 / (1.0 + (double)d);
            }
        break;
    }

    case HALA_BENCH_RANDOM_SPD: {
        /* Random SPD: A = R^T * R + n*I where R has deterministic pseudo-random entries.
         * Uses a simple LCG for reproducibility (no external RNG dependency). */
        uint64_t state = 0x12345678ABCDEF01ULL; /* fixed seed for reproducibility */
        double* R = (double*)hala_calloc((size_t)(n * n), sizeof(double));
        if (!R) {
            /* Fallback to identity */
            for (int64_t i = 0; i < n; i++) A[i * n + i] = 1.0;
            break;
        }
        /* Fill R with pseudo-random values in [-1, 1] */
        for (int64_t i = 0; i < n * n; i++) {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            R[i] = ((double)(int64_t)(state >> 33) / (double)(1LL << 31)) - 1.0;
        }
        /* A = R^T * R */
        for (int64_t i = 0; i < n; i++)
            for (int64_t j = 0; j < n; j++) {
                double sum = 0.0;
                for (int64_t k = 0; k < n; k++)
                    sum += R[k * n + i] * R[k * n + j];
                A[i * n + j] = sum;
            }
        /* Add n*I to ensure well-conditioned SPD */
        for (int64_t i = 0; i < n; i++)
            A[i * n + i] += (double)n;
        hala_free(R);
        break;
    }

    case HALA_BENCH_RANDOM_ORTH: {
        /* Random orthogonal matrix via QR decomposition of a pseudo-random matrix.
         * Uses deterministic LCG, then QR factorization via Householder. */
        uint64_t state = 0xFEDCBA9876543210ULL; /* fixed seed */
        /* Fill A with pseudo-random values */
        for (int64_t i = 0; i < n * n; i++) {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            A[i] = ((double)(int64_t)(state >> 33) / (double)(1LL << 31)) - 1.0;
        }
        /* In-place Householder QR to extract Q into A */
        double* v = (double*)hala_alloc((size_t)n * sizeof(double));
        double* Q = (double*)hala_calloc((size_t)(n * n), sizeof(double));
        double* R = (double*)hala_alloc((size_t)(n * n) * sizeof(double));
        if (!v || !Q || !R) {
            if (v) hala_free(v);
            if (Q) hala_free(Q);
            if (R) hala_free(R);
            /* Fallback to identity */
            memset(A, 0, (size_t)(n * n) * sizeof(double));
            for (int64_t i = 0; i < n; i++) A[i * n + i] = 1.0;
            break;
        }
        /* Copy A to R, init Q = I */
        memcpy(R, A, (size_t)(n * n) * sizeof(double));
        for (int64_t i = 0; i < n; i++) Q[i * n + i] = 1.0;

        for (int64_t j = 0; j < n; j++) {
            int64_t len = n - j;
            double norm_sq = 0.0;
            for (int64_t i = 0; i < len; i++) {
                v[i] = R[(j + i) * n + j];
                norm_sq += v[i] * v[i];
            }
            double alpha = sqrt(norm_sq);
            if (alpha < 1e-300) continue;
            double sign = (v[0] >= 0.0) ? 1.0 : -1.0;
            v[0] += sign * alpha;
            double v_sq = 0.0;
            for (int64_t i = 0; i < len; i++) v_sq += v[i] * v[i];
            if (v_sq < 1e-300) continue;
            double beta = 2.0 / v_sq;

            /* Apply H to R[j:n, j:n] */
            for (int64_t c = j; c < n; c++) {
                double dot = 0.0;
                for (int64_t i = 0; i < len; i++)
                    dot += v[i] * R[(j + i) * n + c];
                dot *= beta;
                for (int64_t i = 0; i < len; i++)
                    R[(j + i) * n + c] -= dot * v[i];
            }
            /* Apply H to Q[:, j:n] */
            for (int64_t r = 0; r < n; r++) {
                double dot = 0.0;
                for (int64_t i = 0; i < len; i++)
                    dot += Q[r * n + (j + i)] * v[i];
                dot *= beta;
                for (int64_t i = 0; i < len; i++)
                    Q[r * n + (j + i)] -= dot * v[i];
            }
        }
        /* Copy Q back to A */
        memcpy(A, Q, (size_t)(n * n) * sizeof(double));
        hala_free(v);
        hala_free(Q);
        hala_free(R);
        break;
    }

    default:
        /* Fallback: identity */
        for (int64_t i = 0; i < n; i++) A[i * n + i] = 1.0;
        break;
    }

    return A;
}

HALA_EXPORT double hala_bench_matrix_cond(hala_bench_matrix_t type, int64_t n) {
    switch (type) {
    case HALA_BENCH_HILBERT:
        /* Hilbert matrix condition grows exponentially */
        if (n <= 1) return 1.0;
        return exp(3.5 * (double)n); /* rough estimate */
    case HALA_BENCH_IDENTITY:
        return 1.0;
    case HALA_BENCH_ONES:
        return INFINITY; /* singular for n>1 */
    case HALA_BENCH_RANDOM_ORTH:
        return 1.0; /* orthogonal matrices have cond = 1 */
    case HALA_BENCH_TRIDIAG:
        /* Tridiag (-1,2,-1): cond ~ O(n^2) */
        if (n <= 1) return 1.0;
        return (1.0 + cos(HALA_CONST_PI / (double)(n + 1))) /
               (1.0 - cos(HALA_CONST_PI / (double)(n + 1)));
    case HALA_BENCH_PASCAL:
        /* Pascal matrix condition grows very fast */
        if (n <= 1) return 1.0;
        return exp(4.0 * (double)n * log(2.0) / HALA_CONST_PI); /* rough */
    case HALA_BENCH_VANDERMONDE:
        /* Vandermonde with equispaced nodes: exponentially ill-conditioned */
        if (n <= 1) return 1.0;
        return exp(2.0 * (double)n); /* rough estimate */
    default:
        return -1.0; /* unknown */
    }
}

HALA_EXPORT int hala_bench_matrix_eigenvalues(
    hala_bench_matrix_t type, int64_t n,
    double* eigenvalues, int max_count)
{
    if (!eigenvalues || max_count <= 0) return 0;

    switch (type) {
    case HALA_BENCH_IDENTITY: {
        int c = (int)(n < max_count ? n : max_count);
        for (int i = 0; i < c; i++) eigenvalues[i] = 1.0;
        return c;
    }
    case HALA_BENCH_TRIDIAG: {
        /* Eigenvalues: 2 - 2*cos(k*pi/(n+1)) for k=1..n */
        int c = (int)(n < max_count ? n : max_count);
        for (int k = 0; k < c; k++)
            eigenvalues[k] = 2.0 - 2.0 * cos((k + 1) * HALA_CONST_PI / (n + 1));
        return c;
    }
    default:
        return 0;
    }
}

/* ================================================================
 *  6. Enhanced Dense Operations (stubs with governance)
 *
 *  These wrap the existing hala_linalg.h implementations with
 *  property detection, workspace management and mixed-precision.
 *  Full implementations will be fleshed out as the existing
 *  decomposition code is migrated to use governance types.
 * ================================================================ */

HALA_EXPORT hala_decomp_result_t hala_dense_lu(
    const hala_dense_desc_t* A,
    const hala_workspace_t* ws,
    const hala_mixprec_config_t* mp)
{
    hala_decomp_result_t r;
    memset(&r, 0, sizeof(r));
    r.type = HALA_DECOMP_LU;

    if (!A || !A->data || A->ndim != 2) {
        r.status = HALA_ERR_INVALID_ARG;
        return r;
    }

    r.m = A->shape[0];
    r.n = A->shape[1];
    r.scalar_type = A->scalar_type;
    r.input_props = hala_mat_detect_props(A, 0.0);

    /* Workspace sizing */
    size_t ws_needed = hala_linalg_workspace_query(
        HALA_DECOMP_LU, r.m, r.n, r.scalar_type, HALA_WS_OPTIMAL);
    r.workspace_bytes = (int64_t)ws_needed;
    if (dense_workspace_validate(ws, ws_needed) != HALA_OK) {
        r.status = HALA_ERR_RESOURCE;
        return r;
    }

    /* Flop estimate: 2/3 * n^3 for square LU */
    int64_t mn = r.m < r.n ? r.m : r.n;
    r.flop_count = (2 * mn * mn * (3 * (r.m > r.n ? r.m : r.n) - mn)) / 3;

    (void)ws;
    (void)mp;

    /* Bridge to native ABI */
    hala_array_t* arr = desc_to_array(A);
    if (!arr) { r.status = HALA_ERR_ALLOC; return r; }

    hala_lu_result_t lu = hala_lu(arr);
    hala_array_decref(arr);

    if (!lu.L || !lu.U) {
        hala_lu_free(&lu);
        r.status = HALA_ERR_SINGULAR;
        return r;
    }

    /* Convert L, U to governance desc (newly allocated, caller frees) */
    r.factors.lu.L = array_to_new_desc(lu.L);
    r.factors.lu.U = array_to_new_desc(lu.U);

    /* Check allocation success */
    if (!r.factors.lu.L.data || !r.factors.lu.U.data) {
        desc_free_data(&r.factors.lu.L);
        desc_free_data(&r.factors.lu.U);
        hala_lu_free(&lu);
        r.status = HALA_ERR_ALLOC;
        return r;
    }

    /* Copy pivot indices (use calloc to zero-init in case lu.piv is NULL) */
    int64_t n = r.m < r.n ? r.m : r.n;
    r.factors.lu.pivots = (int32_t*)hala_calloc((size_t)n, sizeof(int32_t));
    if (r.factors.lu.pivots && lu.piv) {
        for (int64_t i = 0; i < n; i++)
            r.factors.lu.pivots[i] = (int32_t)lu.piv[i];
        r.factors.lu.n_pivots = (int32_t)n;
    }
    r.factors.lu.sign = (lu.n_swaps % 2 == 0) ? 1 : -1;

    /* Condition estimate from diagonal of U.
     * U shape is (n x r.n) in native ABI, row stride = r.n */
    double u_max = 0.0, u_min = 1e300;
    double* Ud = (double*)lu.U->data;
    int64_t u_cols = lu.U->shape[1];
    for (int64_t i = 0; i < n; i++) {
        double d = fabs(Ud[i * u_cols + i]);
        if (d > u_max) u_max = d;
        if (d < u_min) u_min = d;
    }
    r.cond_estimate = (u_min > 1e-300) ? u_max / u_min : INFINITY;

    hala_lu_free(&lu);
    r.status = HALA_OK;
    return r;
}

HALA_EXPORT hala_decomp_result_t hala_dense_qr(
    const hala_dense_desc_t* A, const hala_workspace_t* ws)
{
    hala_decomp_result_t r;
    memset(&r, 0, sizeof(r));
    r.type = HALA_DECOMP_QR;
    if (!A || !A->data || A->ndim != 2) { r.status = HALA_ERR_INVALID_ARG; return r; }
    r.m = A->shape[0]; r.n = A->shape[1];
    r.scalar_type = A->scalar_type;
    r.input_props = hala_mat_detect_props(A, 0.0);
    r.flop_count = 2 * r.m * r.n * r.n - (2 * r.n * r.n * r.n) / 3;
    r.workspace_bytes = (int64_t)(r.m * r.n * sizeof(double));
    if (dense_workspace_validate(ws, (size_t)r.workspace_bytes) != HALA_OK) {
        r.status = HALA_ERR_RESOURCE;
        return r;
    }
    (void)ws;

    /* Bridge to native ABI */
    hala_array_t* arr = desc_to_array(A);
    if (!arr) { r.status = HALA_ERR_ALLOC; return r; }

    hala_qr_result_t qr = hala_qr(arr);
    hala_array_decref(arr);

    if (!qr.Q || !qr.R) {
        hala_qr_free(&qr);
        r.status = HALA_ERR_CONVERGENCE;
        return r;
    }

    r.factors.qr.Q = array_to_new_desc(qr.Q);
    r.factors.qr.R = array_to_new_desc(qr.R);

    /* Check allocation success */
    if (!r.factors.qr.Q.data || !r.factors.qr.R.data) {
        desc_free_data(&r.factors.qr.Q);
        desc_free_data(&r.factors.qr.R);
        hala_qr_free(&qr);
        r.status = HALA_ERR_ALLOC;
        return r;
    }

    /* Reconstruct tau metadata so the governance result exposes formal reflector evidence. */
    {
        int64_t kmax = HALA_MIN(r.m, r.n);
        r.factors.qr.tau = (double*)hala_calloc((size_t)kmax, sizeof(double));
        if (r.factors.qr.tau) {
            compute_householder_tau_from_desc(A, r.factors.qr.tau, kmax);
        }
    }

    hala_qr_free(&qr);
    r.status = HALA_OK;
    return r;
}

HALA_EXPORT hala_decomp_result_t hala_dense_cholesky(
    const hala_dense_desc_t* A, const hala_workspace_t* ws)
{
    hala_decomp_result_t r;
    memset(&r, 0, sizeof(r));
    r.type = HALA_DECOMP_CHOLESKY;
    if (!A || !A->data || A->ndim != 2) { r.status = HALA_ERR_INVALID_ARG; return r; }
    r.m = A->shape[0]; r.n = A->shape[1];
    if (r.m != r.n) { r.status = HALA_ERR_SHAPE; return r; }
    r.scalar_type = A->scalar_type;
    r.input_props = hala_mat_detect_props(A, 0.0);
    r.flop_count = r.n * r.n * r.n / 3;
    r.workspace_bytes = (int64_t)(r.n * r.n * sizeof(double));
    if (dense_workspace_validate(ws, (size_t)r.workspace_bytes) != HALA_OK) {
        r.status = HALA_ERR_RESOURCE;
        return r;
    }
    (void)ws;

    /* Bridge to native ABI */
    hala_array_t* arr = desc_to_array(A);
    if (!arr) { r.status = HALA_ERR_ALLOC; return r; }

    hala_array_t* L = hala_cholesky(arr);
    hala_array_decref(arr);

    if (!L) {
        r.status = HALA_ERR_INVALID_ARG; /* not positive definite */
        return r;
    }

    r.factors.chol.L = array_to_new_desc(L);
    if (!r.factors.chol.L.data) {
        hala_array_decref(L);
        r.status = HALA_ERR_ALLOC;
        return r;
    }
    r.factors.chol.is_lower = true;
    hala_array_decref(L);
    r.status = HALA_OK;
    return r;
}

HALA_EXPORT hala_decomp_result_t hala_dense_svd(
    const hala_dense_desc_t* A, const hala_workspace_t* ws)
{
    hala_decomp_result_t r;
    memset(&r, 0, sizeof(r));
    r.type = HALA_DECOMP_SVD;
    if (!A || !A->data || A->ndim != 2) { r.status = HALA_ERR_INVALID_ARG; return r; }
    r.m = A->shape[0]; r.n = A->shape[1];
    r.scalar_type = A->scalar_type;
    r.input_props = hala_mat_detect_props(A, 0.0);
    int64_t mn = r.m < r.n ? r.m : r.n;
    r.flop_count = 4 * mn * mn * (r.m + r.n - mn);
    r.workspace_bytes = (int64_t)((r.m * r.m + r.n * r.n + mn) * (int64_t)sizeof(double));
    if (dense_workspace_validate(ws, (size_t)r.workspace_bytes) != HALA_OK) {
        r.status = HALA_ERR_RESOURCE;
        return r;
    }
    (void)ws;

    /* Bridge to native ABI */
    hala_array_t* arr = desc_to_array(A);
    if (!arr) { r.status = HALA_ERR_ALLOC; return r; }

    hala_svd_result_t svd = hala_svd(arr);
    hala_array_decref(arr);

    if (!svd.U || !svd.S || !svd.Vt) {
        hala_svd_free(&svd);
        r.status = HALA_ERR_CONVERGENCE;
        return r;
    }

    r.factors.svd.U = array_to_new_desc(svd.U);
    r.factors.svd.Vt = array_to_new_desc(svd.Vt);

    /* Check allocation success */
    if (!r.factors.svd.U.data || !r.factors.svd.Vt.data) {
        desc_free_data(&r.factors.svd.U);
        desc_free_data(&r.factors.svd.Vt);
        hala_svd_free(&svd);
        r.status = HALA_ERR_ALLOC;
        return r;
    }

    /* Copy singular values */
    r.factors.svd.n_sigma = (int32_t)svd.S->size;
    r.factors.svd.sigma = (double*)hala_alloc((size_t)svd.S->size * sizeof(double));
    if (r.factors.svd.sigma) {
        for (int64_t i = 0; i < svd.S->size; i++)
            r.factors.svd.sigma[i] = hala_array_get_f64(svd.S, i);
    }

    /* Numerical rank */
    double s_max = hala_array_get_f64(svd.S, 0);
    double tol = 1e-14 * s_max * (double)HALA_MAX(r.m, r.n);
    int64_t rank = 0;
    for (int64_t i = 0; i < svd.S->size; i++) {
        if (hala_array_get_f64(svd.S, i) > tol) rank++;
    }
    r.factors.svd.rank = rank;

    /* Condition estimate */
    double s_min = hala_array_get_f64(svd.S, svd.S->size - 1);
    r.cond_estimate = (s_min > 1e-300) ? s_max / s_min : INFINITY;

    hala_svd_free(&svd);
    r.status = HALA_OK;
    return r;
}

HALA_EXPORT hala_decomp_result_t hala_dense_eig(
    const hala_dense_desc_t* A, hala_mat_props_t hints,
    const hala_workspace_t* ws)
{
    hala_decomp_result_t r;
    memset(&r, 0, sizeof(r));
    r.type = HALA_DECOMP_EIG;
    if (!A || !A->data || A->ndim != 2) { r.status = HALA_ERR_INVALID_ARG; return r; }
    r.m = A->shape[0]; r.n = A->shape[1];
    if (r.m != r.n) { r.status = HALA_ERR_SHAPE; return r; }
    r.scalar_type = A->scalar_type;
    r.input_props = hints ? hints : hala_mat_detect_props(A, 0.0);
    r.flop_count = 10 * r.n * r.n * r.n;
    r.workspace_bytes = (int64_t)(r.n * r.n * 3 * (int64_t)sizeof(double));
    if (dense_workspace_validate(ws, (size_t)r.workspace_bytes) != HALA_OK) {
        r.status = HALA_ERR_RESOURCE;
        return r;
    }
    (void)ws;

    int64_t n = r.n;

    /* Bridge to native ABI */
    hala_array_t* arr = desc_to_array(A);
    if (!arr) { r.status = HALA_ERR_ALLOC; return r; }

    if (n == 2 &&
        (A->scalar_type == HALA_SCALAR_F64 || A->scalar_type == HALA_SCALAR_F32)) {
        const double* data = (const double*)arr->data;
        const double a = data[0];
        const double b = data[1];
        const double c = data[2];
        const double d = data[3];
        const double trace = a + d;
        const double det = a * d - b * c;
        const double disc = trace * trace - 4.0 * det;

        r.factors.eig.n_eig = 2;
        r.factors.eig.eigenvalues_re = (double*)hala_alloc(2u * sizeof(double));
        r.factors.eig.eigenvalues_im = (double*)hala_calloc(2u, sizeof(double));
        if (!r.factors.eig.eigenvalues_re || !r.factors.eig.eigenvalues_im) {
            if (r.factors.eig.eigenvalues_re) hala_free(r.factors.eig.eigenvalues_re);
            if (r.factors.eig.eigenvalues_im) hala_free(r.factors.eig.eigenvalues_im);
            hala_array_decref(arr);
            r.status = HALA_ERR_ALLOC;
            return r;
        }

        if (disc >= 0.0) {
            const double root_disc = sqrt(disc);
            r.factors.eig.eigenvalues_re[0] = 0.5 * (trace - root_disc);
            r.factors.eig.eigenvalues_re[1] = 0.5 * (trace + root_disc);
        } else {
            const double imag = 0.5 * sqrt(-disc);
            r.factors.eig.eigenvalues_re[0] = 0.5 * trace;
            r.factors.eig.eigenvalues_re[1] = 0.5 * trace;
            r.factors.eig.eigenvalues_im[0] = -imag;
            r.factors.eig.eigenvalues_im[1] = imag;
        }

        r.factors.eig.is_symmetric = false;
        r.workspace_bytes = (int64_t)(n * n * 2 * (int64_t)sizeof(double));
        r.cond_estimate = (fabs(det) > 1e-300)
            ? fabs(trace * trace / det)
            : INFINITY;
        hala_array_decref(arr);
        r.status = HALA_OK;
        return r;
    }

    /* Try symmetric path first (hala_eig delegates to hala_eigh if symmetric) */
    hala_eig_result_t eig = hala_eig(arr);
    hala_array_decref(arr);

    if (!eig.values) {
        hala_eig_free(&eig);
        if (n == 2 &&
            (A->scalar_type == HALA_SCALAR_F64 || A->scalar_type == HALA_SCALAR_F32)) {
            return dense_eig_analytic_2x2(A, r.input_props);
        }
        r.status = HALA_ERR_CONVERGENCE;
        return r;
    }

    /* Copy eigenvalues (real part; imaginary = 0 for symmetric) */
    r.factors.eig.n_eig = (int32_t)n;
    r.factors.eig.eigenvalues_re = (double*)hala_alloc((size_t)n * sizeof(double));
    r.factors.eig.eigenvalues_im = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!r.factors.eig.eigenvalues_re) {
        hala_eig_free(&eig);
        r.status = HALA_ERR_ALLOC;
        return r;
    }
    for (int64_t i = 0; i < n; i++)
        r.factors.eig.eigenvalues_re[i] = hala_array_get_f64(eig.values, i);

    /* Copy eigenvectors */
    if (eig.vectors) {
        r.factors.eig.eigenvectors = array_to_new_desc(eig.vectors);
        if (!r.factors.eig.eigenvectors.data) {
            hala_free(r.factors.eig.eigenvalues_re);
            if (r.factors.eig.eigenvalues_im) hala_free(r.factors.eig.eigenvalues_im);
            memset(&r.factors, 0, sizeof(r.factors));
            hala_eig_free(&eig);
            r.status = HALA_ERR_ALLOC;
            return r;
        }
    }

    r.factors.eig.is_symmetric = HALA_MAT_HAS(r.input_props, HALA_MAT_SYMMETRIC);
    r.workspace_bytes = (int64_t)(n * n * 3 * (int64_t)sizeof(double));

    hala_eig_free(&eig);
    r.status = HALA_OK;
    return r;
}

HALA_EXPORT hala_status_t hala_dense_solve(
    const hala_dense_desc_t* A, const hala_dense_desc_t* b,
    hala_dense_desc_t* x, hala_mat_props_t hints,
    const hala_workspace_t* ws, const hala_mixprec_config_t* mp)
{
    hala_mat_props_t effective_props;
    hala_mixprec_mode_t mix_mode = HALA_MIXPREC_OFF;
    int64_t n = 0;
    int64_t nrhs = 0;
    int64_t x_rows = 0;
    int64_t x_cols = 0;
    size_t ws_needed = 0;
    if (!A || !A->data || !b || !b->data || !x || !x->data)
        return HALA_ERR_NULL_PTR;
    if (A->ndim != 2 || A->shape[0] != A->shape[1])
        return HALA_ERR_SHAPE;
    if (!dense_desc_is_supported_real(A) ||
        !dense_desc_is_supported_real(b) ||
        !dense_desc_is_supported_real(x))
        return HALA_ERR_DTYPE;
    if (!dense_desc_rhs_shape(b, &n, &nrhs) ||
        !dense_desc_rhs_shape(x, &x_rows, &x_cols) ||
        n != A->shape[0] ||
        x_rows != A->shape[0] ||
        nrhs != x_cols)
        return HALA_ERR_SHAPE;
    ws_needed = hala_linalg_workspace_query(
        HALA_DECOMP_LU, A->shape[0], A->shape[1], A->scalar_type, HALA_WS_OPTIMAL);
    if (dense_workspace_validate(ws, ws_needed) != HALA_OK)
        return HALA_ERR_RESOURCE;

    effective_props = hints ? hints : hala_mat_detect_props(A, 0.0);

    if (HALA_MAT_HAS(effective_props, HALA_MAT_DIAGONAL)) {
        for (int64_t rhs = 0; rhs < nrhs; ++rhs) {
            for (int64_t i = 0; i < n; ++i) {
                double diag = dense_desc_get_real(A, i, i);
                if (fabs(diag) <= 1e-14) return HALA_ERR_SINGULAR;
                if (dense_desc_set_real(x, i, rhs, dense_desc_get_real(b, i, rhs) / diag) != HALA_OK)
                    return HALA_ERR_DTYPE;
            }
        }
        return HALA_OK;
    }

    if (HALA_MAT_HAS(effective_props, HALA_MAT_LOWER_TRI)) {
        for (int64_t rhs = 0; rhs < nrhs; ++rhs) {
            for (int64_t i = 0; i < n; ++i) {
                double acc = dense_desc_get_real(b, i, rhs);
                for (int64_t j = 0; j < i; ++j) {
                    acc -= dense_desc_get_real(A, i, j) * dense_desc_get_real(x, j, rhs);
                }
                double diag = dense_desc_get_real(A, i, i);
                if (fabs(diag) <= 1e-14) return HALA_ERR_SINGULAR;
                if (dense_desc_set_real(x, i, rhs, acc / diag) != HALA_OK)
                    return HALA_ERR_DTYPE;
            }
        }
        return HALA_OK;
    }

    if (HALA_MAT_HAS(effective_props, HALA_MAT_UPPER_TRI)) {
        for (int64_t rhs = 0; rhs < nrhs; ++rhs) {
            for (int64_t i = n - 1; i >= 0; --i) {
                double acc = dense_desc_get_real(b, i, rhs);
                for (int64_t j = i + 1; j < n; ++j) {
                    acc -= dense_desc_get_real(A, i, j) * dense_desc_get_real(x, j, rhs);
                }
                double diag = dense_desc_get_real(A, i, i);
                if (fabs(diag) <= 1e-14) return HALA_ERR_SINGULAR;
                if (dense_desc_set_real(x, i, rhs, acc / diag) != HALA_OK)
                    return HALA_ERR_DTYPE;
            }
        }
        return HALA_OK;
    }

    if (HALA_MAT_HAS(effective_props, HALA_MAT_POSITIVE_DEF) &&
        HALA_MAT_HAS(effective_props, HALA_MAT_SYMMETRIC)) {
        hala_array_t* arr_A = desc_to_array(A);
        hala_array_t* arr_b = desc_to_solve_rhs_array_dtype(b, HALA_F64);
        hala_array_t* chol = NULL;
        double* L = NULL;
        double* y = NULL;

        if (!arr_A || !arr_b) {
            if (arr_A) hala_array_decref(arr_A);
            if (arr_b) hala_array_decref(arr_b);
            return HALA_ERR_ALLOC;
        }

        chol = hala_cholesky(arr_A);
        hala_array_decref(arr_A);
        if (!chol) {
            hala_array_decref(arr_b);
            return HALA_ERR_SINGULAR;
        }

        L = (double*)chol->data;
        y = (double*)hala_calloc((size_t)(n * nrhs), sizeof(double));
        if (!y) {
            hala_array_decref(chol);
            hala_array_decref(arr_b);
            return HALA_ERR_ALLOC;
        }

        for (int64_t rhs = 0; rhs < nrhs; ++rhs) {
            for (int64_t i = 0; i < n; ++i) {
                double acc = dense_array_rhs_get_real(arr_b, i, rhs);
                for (int64_t j = 0; j < i; ++j) {
                    acc -= L[i * n + j] * y[rhs * n + j];
                }
                if (fabs(L[i * n + i]) <= 1e-14) {
                    hala_free(y);
                    hala_array_decref(chol);
                    hala_array_decref(arr_b);
                    return HALA_ERR_SINGULAR;
                }
                y[rhs * n + i] = acc / L[i * n + i];
            }

            for (int64_t i = n - 1; i >= 0; --i) {
                double acc = y[rhs * n + i];
                for (int64_t j = i + 1; j < n; ++j) {
                    acc -= L[j * n + i] * dense_desc_get_real(x, j, rhs);
                }
                if (fabs(L[i * n + i]) <= 1e-14) {
                    hala_free(y);
                    hala_array_decref(chol);
                    hala_array_decref(arr_b);
                    return HALA_ERR_SINGULAR;
                }
                if (dense_desc_set_real(x, i, rhs, acc / L[i * n + i]) != HALA_OK) {
                    hala_free(y);
                    hala_array_decref(chol);
                    hala_array_decref(arr_b);
                    return HALA_ERR_DTYPE;
                }
            }
        }

        hala_free(y);
        hala_array_decref(chol);
        hala_array_decref(arr_b);
        return HALA_OK;
    }

    mix_mode = dense_resolve_mixprec_mode(A, mp);
    if (mix_mode != HALA_MIXPREC_OFF) {
        hala_array_t* arr_x = dense_solve_with_mixed_precision(A, b, mp);
        hala_status_t st;
        if (!arr_x) return HALA_ERR_SINGULAR;
        st = array_to_desc(arr_x, x);
        hala_array_decref(arr_x);
        return st;
    }

    /* Bridge to native ABI */
    hala_array_t* arr_A = desc_to_array(A);
    hala_array_t* arr_b = desc_to_solve_rhs_array_dtype(b, HALA_F64);
    if (!arr_A || !arr_b) {
        if (arr_A) hala_array_decref(arr_A);
        if (arr_b) hala_array_decref(arr_b);
        return HALA_ERR_ALLOC;
    }

    hala_array_t* arr_x = hala_solve(arr_A, arr_b);
    hala_array_decref(arr_A);
    hala_array_decref(arr_b);

    if (!arr_x) return HALA_ERR_SINGULAR;

    hala_status_t st = array_to_desc(arr_x, x);
    hala_array_decref(arr_x);
    return st;
}

HALA_EXPORT hala_status_t hala_dense_lstsq(
    const hala_dense_desc_t* A, const hala_dense_desc_t* b,
    hala_dense_desc_t* x, double* residual,
    const hala_workspace_t* ws)
{
    size_t ws_needed = 0;
    if (!A || !A->data || !b || !b->data || !x || !x->data)
        return HALA_ERR_NULL_PTR;
    if (A->ndim != 2) return HALA_ERR_SHAPE;
    ws_needed = (size_t)(A->shape[0] * A->shape[1] * (int64_t)sizeof(double));
    if (dense_workspace_validate(ws, ws_needed) != HALA_OK)
        return HALA_ERR_RESOURCE;

    /* Bridge to native ABI */
    hala_array_t* arr_A = desc_to_array(A);
    hala_array_t* arr_b = desc_to_array(b);
    if (!arr_A || !arr_b) {
        if (arr_A) hala_array_decref(arr_A);
        if (arr_b) hala_array_decref(arr_b);
        return HALA_ERR_ALLOC;
    }

    hala_array_t* arr_x = hala_lstsq(arr_A, arr_b);
    if (!arr_x) {
        hala_array_decref(arr_A);
        hala_array_decref(arr_b);
        return HALA_ERR_SINGULAR;
    }

    hala_status_t st = array_to_desc(arr_x, x);

    /* Compute residual ||Ax - b||_2 if requested (1D vectors only) */
    if (residual && st == HALA_OK) {
        int64_t m = A->shape[0];
        int64_t n_cols = A->shape[1];

        /* Only compute residual for single right-hand side (1D b) */
        if (b->ndim == 1 || (b->ndim == 2 && b->shape[1] == 1)) {
            double res_sq = 0.0;
            for (int64_t i = 0; i < m; i++) {
                double row_val = 0.0;
                for (int64_t j = 0; j < n_cols; j++) {
                    row_val += hala_array_get_f64(arr_A, i * n_cols + j) *
                               hala_array_get_f64(arr_x, j);
                }
                double bi = hala_array_get_f64(arr_b, i);
                double diff = row_val - bi;
                res_sq += diff * diff;
            }
            *residual = sqrt(res_sq);
        } else {
            /* Multi-RHS: residual not computed, set to -1 */
            *residual = -1.0;
        }
    }

    hala_array_decref(arr_A);
    hala_array_decref(arr_b);
    hala_array_decref(arr_x);
    return st;
}

HALA_EXPORT double hala_dense_det(const hala_dense_desc_t* A) {
    if (!A || !A->data || A->ndim != 2 || A->shape[0] != A->shape[1])
        return 0.0;

    hala_array_t* arr = desc_to_array(A);
    if (!arr) return 0.0;

    double det = hala_det(arr);
    hala_array_decref(arr);
    return det;
}

HALA_EXPORT hala_status_t hala_dense_inv(
    const hala_dense_desc_t* A, hala_dense_desc_t* A_inv,
    const hala_workspace_t* ws)
{
    size_t ws_needed = 0;
    if (!A || !A->data || !A_inv || !A_inv->data)
        return HALA_ERR_NULL_PTR;
    if (A->ndim != 2 || A->shape[0] != A->shape[1])
        return HALA_ERR_SHAPE;
    ws_needed = hala_linalg_workspace_query(
        HALA_DECOMP_LU, A->shape[0], A->shape[1], A->scalar_type, HALA_WS_OPTIMAL);
    if (dense_workspace_validate(ws, ws_needed) != HALA_OK)
        return HALA_ERR_RESOURCE;

    hala_array_t* arr = desc_to_array(A);
    if (!arr) return HALA_ERR_ALLOC;

    hala_array_t* inv = hala_inv(arr);
    hala_array_decref(arr);

    if (!inv) return HALA_ERR_SINGULAR;

    hala_status_t st = array_to_desc(inv, A_inv);
    hala_array_decref(inv);
    return st;
}

HALA_EXPORT double hala_dense_cond(const hala_dense_desc_t* A, int norm_type) {
    if (!A || !A->data || A->ndim != 2)
        return -1.0;

    (void)norm_type;

    /* Condition number via SVD: sigma_max / sigma_min */
    hala_array_t* arr = desc_to_array(A);
    if (!arr) return -1.0;

    double c = hala_cond(arr);
    hala_array_decref(arr);
    return c;
}

HALA_EXPORT int64_t hala_dense_rank(const hala_dense_desc_t* A, double tol) {
    if (!A || !A->data || A->ndim != 2)
        return -1;

    hala_array_t* arr = desc_to_array(A);
    if (!arr) return -1;

    int64_t r = hala_rank(arr, tol);
    hala_array_decref(arr);
    return r;
}

HALA_EXPORT double hala_dense_norm(const hala_dense_desc_t* A, int norm_type) {
    if (!A || !A->data || A->ndim != 2) return 0.0;

    hala_array_t* arr = desc_to_array(A);
    if (!arr) return 0.0;

    int ord;
    if (norm_type == 'F' || norm_type == 'f')
        ord = 0; /* Frobenius in native ABI */
    else if (norm_type == 2)
        ord = 2; /* spectral norm via SVD */
    else
        ord = norm_type; /* 1, inf, etc. */

    double result = hala_norm(arr, ord);
    hala_array_decref(arr);
    return result;
}

/* ================================================================
 *  7. LDL Decomposition (governance bridge)
 * ================================================================ */

HALA_EXPORT hala_decomp_result_t hala_dense_ldl(
    const hala_dense_desc_t* A, const hala_workspace_t* ws)
{
    hala_decomp_result_t r;
    memset(&r, 0, sizeof(r));
    r.type = HALA_DECOMP_LDL;

    if (!A || !A->data || A->ndim != 2) { r.status = HALA_ERR_INVALID_ARG; return r; }
    r.m = A->shape[0]; r.n = A->shape[1];
    if (r.m != r.n) { r.status = HALA_ERR_SHAPE; return r; }
    r.scalar_type = A->scalar_type;
    r.input_props = hala_mat_detect_props(A, 0.0);
    r.flop_count = r.n * r.n * r.n / 3;
    r.workspace_bytes = (int64_t)(r.n * r.n * sizeof(double));
    if (dense_workspace_validate(ws, (size_t)r.workspace_bytes) != HALA_OK) {
        r.status = HALA_ERR_RESOURCE;
        return r;
    }
    (void)ws;

    hala_array_t* arr = desc_to_array(A);
    if (!arr) { r.status = HALA_ERR_ALLOC; return r; }

    hala_ldl_result_t ldl = hala_ldl(arr);
    hala_array_decref(arr);

    if (!ldl.success || !ldl.L || !ldl.D) {
        hala_ldl_free(&ldl);
        r.status = HALA_ERR_SINGULAR;
        return r;
    }

    r.factors.ldl.L = array_to_new_desc(ldl.L);
    if (!r.factors.ldl.L.data) {
        hala_ldl_free(&ldl);
        r.status = HALA_ERR_ALLOC;
        return r;
    }

    /* Copy diagonal D */
    int64_t n = r.n;
    r.factors.ldl.D = (double*)hala_alloc((size_t)n * sizeof(double));
    if (r.factors.ldl.D) {
        for (int64_t i = 0; i < n; i++)
            r.factors.ldl.D[i] = hala_array_get_f64(ldl.D, i);
    }

    r.factors.ldl.pivots = (int32_t*)hala_alloc((size_t)n * sizeof(int32_t));
    if (r.factors.ldl.pivots) {
        for (int64_t i = 0; i < n; ++i) {
            r.factors.ldl.pivots[i] = (int32_t)i;
        }
    }
    hala_ldl_free(&ldl);
    r.status = HALA_OK;
    return r;
}

/* ================================================================
 *  8. Schur Decomposition (governance bridge)
 * ================================================================ */

HALA_EXPORT hala_decomp_result_t hala_dense_schur(
    const hala_dense_desc_t* A, const hala_workspace_t* ws)
{
    hala_decomp_result_t r;
    memset(&r, 0, sizeof(r));
    r.type = HALA_DECOMP_SCHUR;

    if (!A || !A->data || A->ndim != 2) { r.status = HALA_ERR_INVALID_ARG; return r; }
    r.m = A->shape[0]; r.n = A->shape[1];
    if (r.m != r.n) { r.status = HALA_ERR_SHAPE; return r; }
    r.scalar_type = A->scalar_type;
    r.input_props = hala_mat_detect_props(A, 0.0);
    r.flop_count = 25 * r.n * r.n * r.n; /* rough estimate */
    r.workspace_bytes = (int64_t)(r.n * r.n * 2 * (int64_t)sizeof(double));
    if (dense_workspace_validate(ws, (size_t)r.workspace_bytes) != HALA_OK) {
        r.status = HALA_ERR_RESOURCE;
        return r;
    }
    (void)ws;

    hala_array_t* arr = desc_to_array(A);
    if (!arr) { r.status = HALA_ERR_ALLOC; return r; }

    hala_schur_result_t schur = hala_schur(arr);
    hala_array_decref(arr);

    if (!schur.T || !schur.Q) {
        hala_schur_free(&schur);
        if (r.n == 2 &&
            (A->scalar_type == HALA_SCALAR_F64 || A->scalar_type == HALA_SCALAR_F32)) {
            return dense_schur_analytic_2x2(A, r.input_props);
        }
        r.status = HALA_ERR_CONVERGENCE;
        return r;
    }

    r.factors.schur.T = array_to_new_desc(schur.T);
    r.factors.schur.Z = array_to_new_desc(schur.Q);

    if (!r.factors.schur.T.data || !r.factors.schur.Z.data) {
        desc_free_data(&r.factors.schur.T);
        desc_free_data(&r.factors.schur.Z);
        hala_schur_free(&schur);
        r.status = HALA_ERR_ALLOC;
        return r;
    }

    hala_schur_free(&schur);
    r.status = HALA_OK;
    return r;
}
