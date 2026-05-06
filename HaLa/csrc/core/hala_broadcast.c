/**
 * hala_broadcast.c - Broadcasting engine
 *
 * Implements numpy-style broadcasting rules.
 */
#define HALA_BUILDING
#include "hala_ops.h"
#include "hala_simd.h"
#include <math.h>
#include <string.h>

hala_status_t hala_broadcast_shapes(
    const int64_t* shape_a, int32_t ndim_a,
    const int64_t* shape_b, int32_t ndim_b,
    int64_t* out_shape, int32_t* out_ndim)
{
    int32_t nd = ndim_a > ndim_b ? ndim_a : ndim_b;
    if (nd > HALA_MAX_NDIM) return HALA_ERR_SHAPE;
    *out_ndim = nd;

    for (int32_t i = 0; i < nd; i++) {
        int32_t ia = ndim_a - 1 - i;
        int32_t ib = ndim_b - 1 - i;
        int64_t da = (ia >= 0) ? shape_a[ia] : 1;
        int64_t db = (ib >= 0) ? shape_b[ib] : 1;

        if (da == db) {
            out_shape[nd - 1 - i] = da;
        } else if (da == 1) {
            out_shape[nd - 1 - i] = db;
        } else if (db == 1) {
            out_shape[nd - 1 - i] = da;
        } else {
            return HALA_ERR_SHAPE; /* incompatible */
        }
    }
    return HALA_OK;
}

/* ── Internal: compute broadcast strides ────────────────────────── */
/*
 * Given an array's shape/strides and the broadcast output shape,
 * compute effective strides (0 where dimension is broadcast).
 */
void hala_broadcast_strides(
    const int64_t* arr_shape, const int64_t* arr_strides, int32_t arr_ndim,
    const int64_t* out_shape, int32_t out_ndim,
    int64_t* eff_strides)
{
    (void)out_shape;
    for (int32_t i = 0; i < out_ndim; i++) {
        int32_t ai = arr_ndim - out_ndim + i;
        if (ai < 0 || arr_shape[ai] == 1) {
            eff_strides[i] = 0; /* broadcast this dim */
        } else {
            eff_strides[i] = arr_strides[ai];
        }
    }
}

/* ── Internal: iterate over broadcast shape ─────────────────────── */
/*
 * For each element in the output, compute the source pointers
 * using effective strides.
 */
typedef struct {
    const uint8_t* base_a;
    const uint8_t* base_b;
    uint8_t*       base_out;
    int64_t        strides_a[HALA_MAX_NDIM];
    int64_t        strides_b[HALA_MAX_NDIM];
    int64_t        strides_out[HALA_MAX_NDIM];
    int64_t        shape[HALA_MAX_NDIM];
    int32_t        ndim;
    size_t         elem_size;
} broadcast_iter_t;

typedef enum {
    HALA_BROADCAST_OP_ADD = 0,
    HALA_BROADCAST_OP_SUB = 1,
    HALA_BROADCAST_OP_MUL = 2,
    HALA_BROADCAST_OP_DIV = 3,
} hala_broadcast_op_t;

static void broadcast_iter_init(
    broadcast_iter_t* it,
    const hala_array_t* a, const hala_array_t* b, hala_array_t* out,
    const int64_t* out_shape, int32_t out_ndim)
{
    it->base_a = (const uint8_t*)a->data;
    it->base_b = (const uint8_t*)b->data;
    it->base_out = (uint8_t*)out->data;
    it->ndim = out_ndim;
    it->elem_size = hala_dtype_size(out->dtype);
    memcpy(it->shape, out_shape, out_ndim * sizeof(int64_t));

    hala_broadcast_strides(a->shape, a->strides, a->ndim, out_shape, out_ndim, it->strides_a);
    hala_broadcast_strides(b->shape, b->strides, b->ndim, out_shape, out_ndim, it->strides_b);
    memcpy(it->strides_out, out->strides, out_ndim * sizeof(int64_t));
}

/* ── Generic broadcast binary op ────────────────────────────────── */
typedef void (*binary_op_f64)(const double*, const double*, double*, int64_t);
typedef void (*binary_op_f32)(const float*, const float*, float*, int64_t);

/*
 * Fast path: both contiguous, same shape -> use SIMD vector ops.
 * Slow path: iterate with broadcast strides.
 */
static hala_array_t* broadcast_binary_op(
    const hala_array_t* a, const hala_array_t* b,
    hala_broadcast_op_t kind,
    binary_op_f32 op_f32, binary_op_f64 op_f64)
{
    if (!a || !b) return NULL;

    /* Determine output dtype and shape */
    hala_dtype_t out_dtype = hala_dtype_promote(a->dtype, b->dtype);
    int64_t out_shape[HALA_MAX_NDIM];
    int32_t out_ndim;

    hala_status_t st = hala_broadcast_shapes(
        a->shape, a->ndim, b->shape, b->ndim, out_shape, &out_ndim);
    if (st != HALA_OK) return NULL;

    hala_array_t* out = hala_array_empty(out_ndim, out_shape, out_dtype);
    if (!out) return NULL;

    /* Cast inputs if needed */
    const hala_array_t* ca = a;
    const hala_array_t* cb = b;
    hala_array_t* tmp_a = NULL;
    hala_array_t* tmp_b = NULL;

    if (a->dtype != out_dtype) { tmp_a = hala_array_astype(a, out_dtype); ca = tmp_a; }
    if (b->dtype != out_dtype) { tmp_b = hala_array_astype(b, out_dtype); cb = tmp_b; }

    if (!ca || !cb) {
        hala_array_decref(out);
        out = NULL;
        goto cleanup;
    }

    /* Fast path: same shape, both contiguous */
    bool same_shape = (ca->ndim == cb->ndim);
    if (same_shape) {
        for (int32_t i = 0; i < ca->ndim; i++) {
            if (ca->shape[i] != cb->shape[i]) { same_shape = false; break; }
        }
    }

    if (same_shape && hala_array_is_contiguous(ca) && hala_array_is_contiguous(cb)) {
        if (out_dtype == HALA_F64 && op_f64) {
            op_f64((const double*)ca->data, (const double*)cb->data, (double*)out->data, out->size);
        } else if (out_dtype == HALA_F32 && op_f32) {
            op_f32((const float*)ca->data, (const float*)cb->data, (float*)out->data, out->size);
        } else {
            goto slow_path;
        }
        goto cleanup;
    }

slow_path:;
    /* Slow path: element-by-element with broadcast */
    broadcast_iter_t it;
    broadcast_iter_init(&it, ca, cb, out, out_shape, out_ndim);

    int64_t indices[HALA_MAX_NDIM] = {0};
    for (int64_t i = 0; i < out->size; i++) {
        /* Compute offsets */
        int64_t off_a = 0, off_b = 0, off_out = 0;
        for (int32_t d = 0; d < out_ndim; d++) {
            off_a   += indices[d] * it.strides_a[d];
            off_b   += indices[d] * it.strides_b[d];
            off_out += indices[d] * it.strides_out[d];
        }

        double va = 0.0, vb = 0.0, vr = 0.0;
        /* Read */
        const uint8_t* pa = it.base_a + off_a;
        const uint8_t* pb = it.base_b + off_b;
        uint8_t* po = it.base_out + off_out;

        if (out_dtype == HALA_F64) {
            va = *(const double*)pa;
            vb = *(const double*)pb;
        } else if (out_dtype == HALA_F32) {
            va = (double)*(const float*)pa;
            vb = (double)*(const float*)pb;
        } else if (out_dtype == HALA_I64) {
            va = (double)*(const int64_t*)pa;
            vb = (double)*(const int64_t*)pb;
        } else if (out_dtype == HALA_I32) {
            va = (double)*(const int32_t*)pa;
            vb = (double)*(const int32_t*)pb;
        }

        switch (kind) {
            case HALA_BROADCAST_OP_ADD:
                vr = va + vb;
                break;
            case HALA_BROADCAST_OP_SUB:
                vr = va - vb;
                break;
            case HALA_BROADCAST_OP_MUL:
                vr = va * vb;
                break;
            case HALA_BROADCAST_OP_DIV:
                vr = va / vb;
                break;
            default:
                vr = 0.0;
                break;
        }

        if (out_dtype == HALA_F64) {
            *(double*)po = vr;
        } else if (out_dtype == HALA_F32) {
            *(float*)po = (float)vr;
        } else {
            hala_array_set_f64(out, i, vr);
        }

        /* Increment indices */
        for (int32_t d = out_ndim - 1; d >= 0; d--) {
            indices[d]++;
            if (indices[d] < out_shape[d]) break;
            indices[d] = 0;
        }
    }

cleanup:
    if (tmp_a) hala_array_decref(tmp_a);
    if (tmp_b) hala_array_decref(tmp_b);
    return out;
}

/* ── Scalar binary ops helper ───────────────────────────────────── */
static void scalar_add_f64(const double* a, const double* b, double* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] + b[i];
}
static void scalar_sub_f64(const double* a, const double* b, double* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] - b[i];
}
static void scalar_mul_f64(const double* a, const double* b, double* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] * b[i];
}
static void scalar_div_f64(const double* a, const double* b, double* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] / b[i];
}
static void scalar_add_f32(const float* a, const float* b, float* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] + b[i];
}
static void scalar_sub_f32(const float* a, const float* b, float* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] - b[i];
}
static void scalar_mul_f32(const float* a, const float* b, float* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] * b[i];
}
static void scalar_div_f32(const float* a, const float* b, float* c, int64_t n) {
    for (int64_t i = 0; i < n; i++) c[i] = a[i] / b[i];
}

/* ── Public API ─────────────────────────────────────────────────── */

hala_array_t* hala_add(const hala_array_t* a, const hala_array_t* b) {
    return broadcast_binary_op(
        a,
        b,
        HALA_BROADCAST_OP_ADD,
        hala_simd.vadd_f32 ? hala_simd.vadd_f32 : scalar_add_f32,
        hala_simd.vadd_f64 ? hala_simd.vadd_f64 : scalar_add_f64
    );
}

hala_array_t* hala_sub(const hala_array_t* a, const hala_array_t* b) {
    return broadcast_binary_op(
        a,
        b,
        HALA_BROADCAST_OP_SUB,
        hala_simd.vsub_f32 ? hala_simd.vsub_f32 : scalar_sub_f32,
        hala_simd.vsub_f64 ? hala_simd.vsub_f64 : scalar_sub_f64
    );
}

hala_array_t* hala_mul(const hala_array_t* a, const hala_array_t* b) {
    return broadcast_binary_op(
        a,
        b,
        HALA_BROADCAST_OP_MUL,
        hala_simd.vmul_f32 ? hala_simd.vmul_f32 : scalar_mul_f32,
        hala_simd.vmul_f64 ? hala_simd.vmul_f64 : scalar_mul_f64
    );
}

hala_array_t* hala_div(const hala_array_t* a, const hala_array_t* b) {
    return broadcast_binary_op(
        a,
        b,
        HALA_BROADCAST_OP_DIV,
        hala_simd.vdiv_f32 ? hala_simd.vdiv_f32 : scalar_div_f32,
        hala_simd.vdiv_f64 ? hala_simd.vdiv_f64 : scalar_div_f64
    );
}

/* ── Scalar ops ─────────────────────────────────────────────────── */

hala_array_t* hala_add_scalar(const hala_array_t* a, double s) {
    if (!a) return NULL;
    int64_t shape[1] = {1};
    hala_array_t* sb = hala_array_full(1, shape, a->dtype, NULL);
    if (!sb) return NULL;
    hala_array_set_f64(sb, 0, s);
    hala_array_t* result = hala_add(a, sb);
    hala_array_decref(sb);
    return result;
}

hala_array_t* hala_sub_scalar(const hala_array_t* a, double s) {
    if (!a) return NULL;
    int64_t shape[1] = {1};
    hala_array_t* sb = hala_array_full(1, shape, a->dtype, NULL);
    if (!sb) return NULL;
    hala_array_set_f64(sb, 0, s);
    hala_array_t* result = hala_sub(a, sb);
    hala_array_decref(sb);
    return result;
}

hala_array_t* hala_mul_scalar(const hala_array_t* a, double s) {
    if (!a) return NULL;
    int64_t shape[1] = {1};
    hala_array_t* sb = hala_array_full(1, shape, a->dtype, NULL);
    if (!sb) return NULL;
    hala_array_set_f64(sb, 0, s);
    hala_array_t* result = hala_mul(a, sb);
    hala_array_decref(sb);
    return result;
}

hala_array_t* hala_div_scalar(const hala_array_t* a, double s) {
    if (!a) return NULL;
    int64_t shape[1] = {1};
    hala_array_t* sb = hala_array_full(1, shape, a->dtype, NULL);
    if (!sb) return NULL;
    hala_array_set_f64(sb, 0, s);
    hala_array_t* result = hala_div(a, sb);
    hala_array_decref(sb);
    return result;
}

hala_array_t* hala_pow_scalar(const hala_array_t* a, double s) {
    if (!a) return NULL;
    hala_dtype_t dt = hala_dtype_is_float(a->dtype) ? a->dtype : HALA_F64;
    hala_array_t* out = hala_array_empty(a->ndim, a->shape, dt);
    if (!out) return NULL;
    for (int64_t i = 0; i < a->size; i++) {
        double v = hala_array_get_f64(a, i);
        hala_array_set_f64(out, i, pow(v, s));
    }
    return out;
}
