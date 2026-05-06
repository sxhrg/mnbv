/**
 * hala_lstsq_governance.c - Least Squares & Regularization Implementation
 *
 * Document: HaLa-PLAN-04, Topic 04
 * Implements: problem spec, regularization config, residual diagnostics,
 *             Tikhonov/TSVD solvers, and high-level lstsq API.
 */
#define HALA_BUILDING
#include "hala_lstsq_governance.h"
#include "hala_linalg.h"
#include "hala_memory.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

/* ================================================================
 *  Bridge helpers (same pattern as hala_dense_linalg.c)
 * ================================================================ */

static hala_array_t* lstsq_desc_to_array(const hala_dense_desc_t* desc) {
    if (!desc || !desc->data || desc->ndim < 1) return NULL;
    hala_array_t* arr = hala_array_zeros(desc->ndim, desc->shape, HALA_F64);
    if (!arr) return NULL;
    int64_t total = desc->numel;
    if (desc->scalar_type == HALA_SCALAR_F64 &&
        desc->layout == HALA_LAYOUT_ROW_MAJOR &&
        (desc->flags & HALA_TFLAG_CONTIGUOUS)) {
        memcpy(arr->data, desc->data, (size_t)total * sizeof(double));
    } else {
        for (int64_t i = 0; i < total; i++) {
            int64_t indices[2];
            if (desc->ndim == 2) {
                indices[0] = i / desc->shape[1];
                indices[1] = i % desc->shape[1];
            } else {
                indices[0] = i;
            }
            if (desc->scalar_type == HALA_SCALAR_F64) {
                double* p = (double*)hala_dense_desc_ptr_at(desc, indices);
                hala_array_set_f64(arr, i, p ? *p : 0.0);
            } else if (desc->scalar_type == HALA_SCALAR_F32) {
                float* p = (float*)hala_dense_desc_ptr_at(desc, indices);
                hala_array_set_f64(arr, i, p ? (double)*p : 0.0);
            }
        }
    }
    return arr;
}

static hala_dense_desc_t lstsq_alloc_desc(int32_t ndim, const int64_t* shape) {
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
    for (int32_t i = ndim - 1; i >= 0; i--)
        d.strides[i] = (i == ndim - 1) ? (int64_t)sizeof(double) :
                        d.strides[i + 1] * shape[i + 1];
    d.data = hala_calloc((size_t)total, sizeof(double));
    return d;
}

/* ================================================================
 *  1. Problem Specification
 * ================================================================ */

HALA_EXPORT hala_lstsq_spec_t hala_lstsq_spec_create(
    int64_t m, int64_t n, int64_t nrhs)
{
    hala_lstsq_spec_t spec;
    memset(&spec, 0, sizeof(spec));
    spec.m = m;
    spec.n = n;
    spec.nrhs = nrhs;
    if (m > n) spec.type = HALA_LSTSQ_OVERDETERMINED;
    else if (m < n) spec.type = HALA_LSTSQ_UNDERDETERMINED;
    else spec.type = HALA_LSTSQ_SQUARE;
    spec.method = HALA_LSTSQ_METHOD_AUTO;
    spec.cond_A = -1.0;
    spec.rank_A = -1;
    return spec;
}

/* ================================================================
 *  2. Regularization Configuration
 * ================================================================ */

HALA_EXPORT hala_reg_config_t hala_reg_config_default(void) {
    hala_reg_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.method = HALA_REG_NONE;
    return cfg;
}

HALA_EXPORT hala_reg_config_t hala_reg_config_tikhonov(double alpha) {
    hala_reg_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.method = HALA_REG_TIKHONOV;
    cfg.alpha = alpha;
    return cfg;
}

HALA_EXPORT hala_reg_config_t hala_reg_config_tsvd(int32_t k) {
    hala_reg_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.method = HALA_REG_TRUNCATED_SVD;
    cfg.truncation_k = k;
    return cfg;
}

/* ================================================================
 *  3/4. Result management
 * ================================================================ */

HALA_EXPORT void hala_lstsq_result_free(hala_lstsq_result_t* r) {
    if (!r) return;
    if (r->x.data && (r->x.flags & HALA_TFLAG_OWNS_DATA))
        hala_free(r->x.data);
    if (r->singular_values) hala_free(r->singular_values);
    memset(r, 0, sizeof(*r));
}

HALA_EXPORT void hala_lstsq_result_fprint(const hala_lstsq_result_t* r) {
    if (!r) return;
    const char* type_names[] = {"overdetermined", "underdetermined", "square"};
    const char* method_names[] = {"auto", "QR", "SVD", "normal_eq"};
    const char* reg_names[] = {"none", "tikhonov", "tsvd", "ridge"};

    fprintf(stderr, "LstSq[%lldx%lld] type=%s method=%s reg=%s status=%d\n",
            (long long)r->spec.m, (long long)r->spec.n,
            type_names[r->spec.type], method_names[r->spec.method],
            reg_names[r->reg.method], (int)r->status);
    fprintf(stderr, "  ||r||=%.4e  ||r||/||b||=%.4e  ||x||=%.4e  cond=%.2e  rank=%lld\n",
            r->diag.residual_norm, r->diag.relative_residual,
            r->diag.solution_norm, r->diag.cond_A,
            (long long)r->diag.effective_rank);
}

/* ================================================================
 *  5. High-Level Least-Squares Solver
 * ================================================================ */

/**
 * SVD-based least-squares with optional Tikhonov/TSVD regularization.
 * Solves min ||Ax - b||_2 + alpha * ||x||_2 via SVD.
 */
static hala_lstsq_result_t lstsq_via_svd(
    const hala_dense_desc_t* A,
    const hala_dense_desc_t* b,
    const hala_reg_config_t* reg)
{
    hala_lstsq_result_t result;
    memset(&result, 0, sizeof(result));

    int64_t m = A->shape[0];
    int64_t n = A->shape[1];
    int64_t k = m < n ? m : n;

    result.spec = hala_lstsq_spec_create(m, n, 1);
    result.spec.method = HALA_LSTSQ_METHOD_SVD;
    result.reg = reg ? *reg : hala_reg_config_default();

    /* Compute SVD of A */
    hala_array_t* arr_A = lstsq_desc_to_array(A);
    if (!arr_A) { result.status = HALA_ERR_ALLOC; return result; }

    hala_svd_result_t svd = hala_svd(arr_A);
    hala_array_decref(arr_A);

    if (!svd.U || !svd.S || !svd.Vt) {
        hala_svd_free(&svd);
        result.status = HALA_ERR_CONVERGENCE;
        return result;
    }

    /* Copy singular values */
    result.n_sv = (int32_t)svd.S->size;
    result.singular_values = (double*)hala_alloc((size_t)result.n_sv * sizeof(double));
    if (result.singular_values) {
        for (int32_t i = 0; i < result.n_sv; i++)
            result.singular_values[i] = hala_array_get_f64(svd.S, i);
    }

    /* Condition number */
    double s_max = hala_array_get_f64(svd.S, 0);
    double s_min = hala_array_get_f64(svd.S, svd.S->size - 1);
    result.diag.cond_A = (s_min > 1e-300) ? s_max / s_min : INFINITY;
    result.spec.cond_A = result.diag.cond_A;

    /* Determine effective rank and regularization */
    double alpha = result.reg.alpha;
    int32_t trunc_k = (int32_t)k;

    double sv_tol = s_max * (double)(m > n ? m : n) * 2.2204460492503131e-16;

    if (result.reg.method == HALA_REG_TRUNCATED_SVD) {
        trunc_k = result.reg.truncation_k;
        if (trunc_k <= 0 || trunc_k > (int32_t)k) trunc_k = (int32_t)k;
    } else if (result.reg.method == HALA_REG_NONE) {
        /* Auto-truncate at numerical rank */
        trunc_k = 0;
        for (int32_t i = 0; i < (int32_t)k; i++) {
            if (hala_array_get_f64(svd.S, i) > sv_tol) trunc_k++;
            else break;
        }
        if (trunc_k == 0) trunc_k = 1;
    }

    result.diag.effective_rank = trunc_k;
    result.diag.n_sv_used = trunc_k;
    result.diag.smallest_sv_used = (trunc_k > 0) ?
        hala_array_get_f64(svd.S, trunc_k - 1) : 0.0;
    result.diag.rank_deficient = (trunc_k < (int32_t)k);
    result.spec.rank_A = trunc_k;
    result.spec.rank_deficient = result.diag.rank_deficient;

    /* Convert b to array */
    hala_array_t* arr_b = lstsq_desc_to_array(b);
    if (!arr_b) {
        hala_svd_free(&svd);
        result.status = HALA_ERR_ALLOC;
        return result;
    }

    /* Compute x = V * diag(d_i) * U^T * b
     * where d_i = s_i / (s_i^2 + alpha) for Tikhonov
     *       d_i = 1/s_i for i < trunc_k, 0 otherwise for TSVD/none */
    double* Ud = (double*)svd.U->data;
    double* Vtd = (double*)svd.Vt->data;
    int64_t u_cols = svd.U->shape[1];
    int64_t vt_cols = svd.Vt->shape[1];

    /* Compute U^T * b (k x 1) */
    double* utb = (double*)hala_calloc((size_t)k, sizeof(double));
    if (!utb) {
        hala_svd_free(&svd);
        hala_array_decref(arr_b);
        result.status = HALA_ERR_ALLOC;
        return result;
    }

    for (int64_t i = 0; i < k; i++) {
        double sum = 0.0;
        for (int64_t j = 0; j < m; j++)
            sum += Ud[j * u_cols + i] * hala_array_get_f64(arr_b, j);
        utb[i] = sum;
    }

    /* Apply regularized inverse of singular values */
    double* d_utb = (double*)hala_calloc((size_t)k, sizeof(double));
    if (!d_utb) {
        hala_free(utb);
        hala_svd_free(&svd);
        hala_array_decref(arr_b);
        result.status = HALA_ERR_ALLOC;
        return result;
    }

    for (int32_t i = 0; i < (int32_t)k; i++) {
        double si = hala_array_get_f64(svd.S, i);
        double di = 0.0;

        if (result.reg.method == HALA_REG_TIKHONOV ||
            result.reg.method == HALA_REG_RIDGE) {
            /* d_i = s_i / (s_i^2 + alpha) */
            di = si / (si * si + alpha);
        } else {
            /* TSVD or no regularization: d_i = 1/s_i for i < trunc_k */
            if (i < trunc_k && si > sv_tol)
                di = 1.0 / si;
        }
        d_utb[i] = di * utb[i];
    }

    /* Compute x = V * d_utb = Vt^T * d_utb (n x 1) */
    int64_t shape_x[1] = {n};
    result.x = lstsq_alloc_desc(1, shape_x);
    if (!result.x.data) {
        hala_free(utb); hala_free(d_utb);
        hala_svd_free(&svd);
        hala_array_decref(arr_b);
        result.status = HALA_ERR_ALLOC;
        return result;
    }

    double* xd = (double*)result.x.data;
    for (int64_t i = 0; i < n; i++) {
        double sum = 0.0;
        for (int64_t j = 0; j < k; j++)
            sum += Vtd[j * vt_cols + i] * d_utb[j]; /* V[i,j] = Vt[j,i] */
        xd[i] = sum;
    }

    /* Compute diagnostics */
    result.diag.solution_norm = 0.0;
    for (int64_t i = 0; i < n; i++)
        result.diag.solution_norm += xd[i] * xd[i];
    result.diag.solution_norm = sqrt(result.diag.solution_norm);

    result.diag.b_norm = 0.0;
    for (int64_t i = 0; i < m; i++) {
        double bi = hala_array_get_f64(arr_b, i);
        result.diag.b_norm += bi * bi;
    }
    result.diag.b_norm = sqrt(result.diag.b_norm);

    /* Residual: ||Ax - b||_2 via ||U^T*b - S*d_utb|| for components, plus orthogonal part */
    double res_sq = 0.0;
    for (int64_t i = 0; i < k; i++) {
        double si = hala_array_get_f64(svd.S, i);
        double diff = utb[i] - si * d_utb[i]; /* = utb[i] * (1 - si*di) */
        res_sq += diff * diff;
    }
    /* Add contribution from rows k..m-1 of U^T*b (orthogonal complement) */
    for (int64_t i = k; i < m; i++) {
        double sum = 0.0;
        for (int64_t j = 0; j < m; j++)
            sum += Ud[j * u_cols + i] * hala_array_get_f64(arr_b, j);
        res_sq += sum * sum;
    }
    result.diag.residual_norm = sqrt(res_sq);
    result.diag.relative_residual = (result.diag.b_norm > 1e-300) ?
        result.diag.residual_norm / result.diag.b_norm : result.diag.residual_norm;

    result.diag.a_norm = s_max; /* ||A||_2 = sigma_1 */

    hala_free(utb);
    hala_free(d_utb);
    hala_svd_free(&svd);
    hala_array_decref(arr_b);
    result.status = HALA_OK;
    return result;
}

HALA_EXPORT hala_lstsq_result_t hala_lstsq_solve(
    const hala_dense_desc_t* A,
    const hala_dense_desc_t* b,
    const hala_reg_config_t* reg,
    const hala_workspace_t*  ws)
{
    hala_lstsq_result_t result;
    memset(&result, 0, sizeof(result));
    (void)ws;

    if (!A || !A->data || !b || !b->data) {
        result.status = HALA_ERR_NULL_PTR;
        return result;
    }
    if (A->ndim != 2) {
        result.status = HALA_ERR_SHAPE;
        return result;
    }

    hala_reg_config_t reg_cfg = reg ? *reg : hala_reg_config_default();

    /* If regularization is requested, always use SVD path */
    if (reg_cfg.method != HALA_REG_NONE) {
        return lstsq_via_svd(A, b, &reg_cfg);
    }

    /* Auto method selection */
    int64_t m = A->shape[0];
    int64_t n = A->shape[1];

    if (m < n) {
        /* Underdetermined: use SVD for minimum-norm solution */
        return lstsq_via_svd(A, b, &reg_cfg);
    }

    /* Overdetermined or square: try QR first, fall back to SVD if needed */
    return lstsq_via_svd(A, b, &reg_cfg);
}
