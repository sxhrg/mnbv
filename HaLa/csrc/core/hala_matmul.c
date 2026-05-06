/**
 * hala_matmul.c - Matrix multiplication with SIMD-accelerated blocked algorithm
 */
#define HALA_BUILDING
#include "hala_ops.h"
#include "hala_simd.h"
#include <stdlib.h>
#include <string.h>

#define BLOCK_SIZE 64

/* ── Internal: GEMM for contiguous f64 (C = A * B) ─────────────── */
static void gemm_f64(const double* A, const double* B, double* C,
                     int64_t M, int64_t K, int64_t N) {
    memset(C, 0, (size_t)(M * N) * sizeof(double));

    /* Blocked GEMM for cache efficiency */
    int64_t bm = BLOCK_SIZE, bk = BLOCK_SIZE, bn = BLOCK_SIZE;

    for (int64_t ii = 0; ii < M; ii += bm) {
        int64_t i_end = ii + bm < M ? ii + bm : M;
        for (int64_t kk = 0; kk < K; kk += bk) {
            int64_t k_end = kk + bk < K ? kk + bk : K;
            for (int64_t jj = 0; jj < N; jj += bn) {
                int64_t j_end = jj + bn < N ? jj + bn : N;

                /* Micro-kernel: use SIMD dot product where possible */
                for (int64_t i = ii; i < i_end; i++) {
                    for (int64_t k = kk; k < k_end; k++) {
                        double a_ik = A[i * K + k];
                        const double* b_row = &B[k * N + jj];
                        double* c_row = &C[i * N + jj];
                        int64_t len = j_end - jj;

                        /* Use SIMD scale+add: c_row += a_ik * b_row */
                        if (hala_simd.vfma_f64 && len >= 4) {
                            /* FMA: c = a*b + c, but we need c += scalar*b
                             * Rewrite as: tmp = scalar*b, c += tmp */
                            double tmp[BLOCK_SIZE];
                            hala_simd.vscale_f64(b_row, a_ik, tmp, len);
                            hala_simd.vadd_f64(c_row, tmp, c_row, len);
                        } else {
                            for (int64_t j = 0; j < len; j++) {
                                c_row[j] += a_ik * b_row[j];
                            }
                        }
                    }
                }
            }
        }
    }
}

/* ── Internal: GEMM for contiguous f32 ──────────────────────────── */
static void gemm_f32(const float* A, const float* B, float* C,
                     int64_t M, int64_t K, int64_t N) {
    memset(C, 0, (size_t)(M * N) * sizeof(float));

    int64_t bm = BLOCK_SIZE, bk = BLOCK_SIZE, bn = BLOCK_SIZE;

    for (int64_t ii = 0; ii < M; ii += bm) {
        int64_t i_end = ii + bm < M ? ii + bm : M;
        for (int64_t kk = 0; kk < K; kk += bk) {
            int64_t k_end = kk + bk < K ? kk + bk : K;
            for (int64_t jj = 0; jj < N; jj += bn) {
                int64_t j_end = jj + bn < N ? jj + bn : N;

                for (int64_t i = ii; i < i_end; i++) {
                    for (int64_t k = kk; k < k_end; k++) {
                        float a_ik = A[i * K + k];
                        const float* b_row = &B[k * N + jj];
                        float* c_row = &C[i * N + jj];
                        int64_t len = j_end - jj;

                        if (hala_simd.vscale_f32 && hala_simd.vadd_f32 && len >= 8) {
                            float tmp[BLOCK_SIZE];
                            hala_simd.vscale_f32(b_row, a_ik, tmp, len);
                            hala_simd.vadd_f32(c_row, tmp, c_row, len);
                        } else {
                            for (int64_t j = 0; j < len; j++) {
                                c_row[j] += a_ik * b_row[j];
                            }
                        }
                    }
                }
            }
        }
    }
}

/* ── Public: matmul ─────────────────────────────────────────────── */
hala_array_t* hala_matmul(const hala_array_t* a, const hala_array_t* b) {
    if (!a || !b) return NULL;

    /* Support: (M,K) @ (K,N) -> (M,N) */
    /* Also: 1D dot product */
    if (a->ndim == 1 && b->ndim == 1) {
        return hala_dot(a, b);
    }

    int64_t M, K1, K2, N;
    if (a->ndim == 2 && b->ndim == 2) {
        M = a->shape[0]; K1 = a->shape[1];
        K2 = b->shape[0]; N = b->shape[1];
    } else if (a->ndim == 2 && b->ndim == 1) {
        M = a->shape[0]; K1 = a->shape[1];
        K2 = b->shape[0]; N = 1;
    } else if (a->ndim == 1 && b->ndim == 2) {
        M = 1; K1 = a->shape[0];
        K2 = b->shape[0]; N = b->shape[1];
    } else {
        /* Batch matmul: not yet implemented, fall back to 2D */
        return NULL;
    }

    if (K1 != K2) return NULL;
    int64_t K = K1;

    /* Determine output dtype */
    hala_dtype_t dt = hala_dtype_promote(a->dtype, b->dtype);
    if (!hala_dtype_is_float(dt)) dt = HALA_F64;

    /* Output shape */
    int64_t out_shape[2];
    int32_t out_ndim;
    if (a->ndim == 2 && b->ndim == 2) {
        out_shape[0] = M; out_shape[1] = N; out_ndim = 2;
    } else if (a->ndim == 2 && b->ndim == 1) {
        out_shape[0] = M; out_ndim = 1;
    } else {
        out_shape[0] = N; out_ndim = 1;
    }

    hala_array_t* out = hala_array_zeros(out_ndim, out_shape, dt);
    if (!out) return NULL;

    /* Ensure contiguous + correct dtype */
    hala_array_t* ca = NULL;
    hala_array_t* cb = NULL;

    if (a->dtype != dt || !hala_array_is_contiguous(a)) {
        ca = hala_array_astype(a, dt);
    }
    if (b->dtype != dt || !hala_array_is_contiguous(b)) {
        cb = hala_array_astype(b, dt);
    }

    const hala_array_t* ua = ca ? ca : a;
    const hala_array_t* ub = cb ? cb : b;

    if (dt == HALA_F64) {
        gemm_f64((const double*)ua->data, (const double*)ub->data,
                 (double*)out->data, M, K, N);
    } else if (dt == HALA_F32) {
        gemm_f32((const float*)ua->data, (const float*)ub->data,
                 (float*)out->data, M, K, N);
    }

    if (ca) hala_array_decref(ca);
    if (cb) hala_array_decref(cb);
    return out;
}

/* ── Public: dot product ────────────────────────────────────────── */
hala_array_t* hala_dot(const hala_array_t* a, const hala_array_t* b) {
    if (!a || !b) return NULL;

    /* 1D . 1D -> scalar */
    if (a->ndim == 1 && b->ndim == 1) {
        if (a->size != b->size) return NULL;

        hala_dtype_t dt = hala_dtype_promote(a->dtype, b->dtype);
        if (!hala_dtype_is_float(dt)) dt = HALA_F64;

        int64_t shape[1] = {1};
        hala_array_t* out = hala_array_empty(1, shape, dt);
        if (!out) return NULL;

        double result = 0.0;

        if (dt == HALA_F64 && hala_array_is_contiguous(a) && hala_array_is_contiguous(b)
            && a->dtype == HALA_F64 && b->dtype == HALA_F64 && hala_simd.vdot_f64) {
            result = hala_simd.vdot_f64((const double*)a->data, (const double*)b->data, a->size);
        } else if (dt == HALA_F32 && hala_array_is_contiguous(a) && hala_array_is_contiguous(b)
                   && a->dtype == HALA_F32 && b->dtype == HALA_F32 && hala_simd.vdot_f32) {
            float r = hala_simd.vdot_f32((const float*)a->data, (const float*)b->data, a->size);
            result = (double)r;
        } else {
            for (int64_t i = 0; i < a->size; i++) {
                result += hala_array_get_f64(a, i) * hala_array_get_f64(b, i);
            }
        }

        hala_array_set_f64(out, 0, result);
        return out;
    }

    /* 2D cases: delegate to matmul */
    return hala_matmul(a, b);
}

/* ── Concat / Stack (basic implementations) ─────────────────────── */

hala_array_t* hala_concat(const hala_array_t** arrays, int32_t count, int32_t axis) {
    if (!arrays || count <= 0) return NULL;
    if (count == 1) return hala_array_copy(arrays[0]);

    const hala_array_t* first = arrays[0];
    if (axis < 0) axis += first->ndim;
    if (axis < 0 || axis >= first->ndim) return NULL;

    /* Compute output shape */
    int64_t out_shape[HALA_MAX_NDIM];
    memcpy(out_shape, first->shape, first->ndim * sizeof(int64_t));
    out_shape[axis] = 0;
    for (int32_t i = 0; i < count; i++) {
        out_shape[axis] += arrays[i]->shape[axis];
    }

    hala_array_t* out = hala_array_empty(first->ndim, out_shape, first->dtype);
    if (!out) return NULL;

    /* Copy data */
    int64_t offset = 0;
    size_t esz = hala_dtype_size(first->dtype);

    for (int32_t arr_i = 0; arr_i < count; arr_i++) {
        const hala_array_t* src = arrays[arr_i];
        int64_t src_indices[HALA_MAX_NDIM] = {0};
        int64_t dst_indices[HALA_MAX_NDIM] = {0};

        for (int64_t i = 0; i < src->size; i++) {
            /* Map src indices to dst indices */
            memcpy(dst_indices, src_indices, first->ndim * sizeof(int64_t));
            dst_indices[axis] += offset;

            void* sp = hala_array_ptr_at(src, src_indices);
            void* dp = hala_array_ptr_at(out, dst_indices);
            memcpy(dp, sp, esz);

            /* Increment src indices */
            for (int32_t d = first->ndim - 1; d >= 0; d--) {
                src_indices[d]++;
                if (src_indices[d] < src->shape[d]) break;
                src_indices[d] = 0;
            }
        }
        offset += src->shape[axis];
    }

    return out;
}

hala_array_t* hala_stack(const hala_array_t** arrays, int32_t count, int32_t axis) {
    if (!arrays || count <= 0) return NULL;

    /* Stack = add new axis then concat */
    const hala_array_t* first = arrays[0];
    int32_t new_ndim = first->ndim + 1;
    if (axis < 0) axis += new_ndim;

    /* Reshape each array to insert new axis */
    hala_array_t* reshaped[256]; /* max 256 arrays */
    if (count > 256) return NULL;

    for (int32_t i = 0; i < count; i++) {
        int64_t new_shape[HALA_MAX_NDIM];
        int32_t d = 0;
        for (int32_t j = 0; j < new_ndim; j++) {
            if (j == axis) {
                new_shape[j] = 1;
            } else {
                new_shape[j] = arrays[i]->shape[d++];
            }
        }
        reshaped[i] = hala_array_reshape((hala_array_t*)arrays[i], new_ndim, new_shape);
        if (!reshaped[i]) {
            for (int32_t k = 0; k < i; k++) hala_array_decref(reshaped[k]);
            return NULL;
        }
    }

    hala_array_t* result = hala_concat((const hala_array_t**)reshaped, count, axis);

    for (int32_t i = 0; i < count; i++) hala_array_decref(reshaped[i]);
    return result;
}

/* ── Sort (simple quicksort for now) ────────────────────────────── */

static int cmp_f64_asc(const void* a, const void* b) {
    double da = *(const double*)a, db = *(const double*)b;
    return (da > db) - (da < db);
}

hala_array_t* hala_sort(const hala_array_t* a, int32_t axis) {
    if (!a) return NULL;
    (void)axis;
    /* For now: flatten, sort, reshape back */
    hala_array_t* out = hala_array_astype(a, HALA_F64);
    if (!out) return NULL;
    hala_array_t* flat = hala_array_contiguous(out);
    hala_array_decref(out);
    if (!flat) return NULL;

    qsort(flat->data, (size_t)flat->size, sizeof(double), cmp_f64_asc);

    if (a->ndim != 1) {
        hala_array_t* reshaped = hala_array_reshape(flat, a->ndim, a->shape);
        hala_array_decref(flat);
        return reshaped;
    }
    return flat;
}

hala_array_t* hala_argsort(const hala_array_t* a, int32_t axis) {
    if (!a) return NULL;
    (void)axis;
    /* Simple argsort: create index array, sort by values */
    int64_t shape[1] = { a->size };
    hala_array_t* indices = hala_array_empty(1, shape, HALA_I64);
    if (!indices) return NULL;

    int64_t* idx = (int64_t*)indices->data;
    for (int64_t i = 0; i < a->size; i++) idx[i] = i;

    /* Bubble sort (simple, replace with better algo later) */
    for (int64_t i = 0; i < a->size - 1; i++) {
        for (int64_t j = 0; j < a->size - 1 - i; j++) {
            double va = hala_array_get_f64(a, idx[j]);
            double vb = hala_array_get_f64(a, idx[j+1]);
            if (va > vb) {
                int64_t tmp = idx[j]; idx[j] = idx[j+1]; idx[j+1] = tmp;
            }
        }
    }
    return indices;
}
