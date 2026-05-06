/**
 * hala_reduce.c - Reduction operations (sum, prod, min, max, mean, var, etc.)
 */
#define HALA_BUILDING
#include "hala_ops.h"
#include "hala_simd.h"
#include <math.h>
#include <float.h>

/* ── Internal: reduce over all elements ─────────────────────────── */

double hala_sum_all(const hala_array_t* a) {
    if (!a) return 0.0;
    if (a->dtype == HALA_F64 && hala_array_is_contiguous(a) && hala_simd.vsum_f64) {
        return hala_simd.vsum_f64((const double*)a->data, a->size);
    }
    if (a->dtype == HALA_F32 && hala_array_is_contiguous(a) && hala_simd.vsum_f32) {
        return (double)hala_simd.vsum_f32((const float*)a->data, a->size);
    }
    double s = 0.0;
    for (int64_t i = 0; i < a->size; i++) s += hala_array_get_f64(a, i);
    return s;
}

double hala_prod_all(const hala_array_t* a) {
    if (!a) return 0.0;
    double s = 1.0;
    for (int64_t i = 0; i < a->size; i++) s *= hala_array_get_f64(a, i);
    return s;
}

double hala_min_all(const hala_array_t* a) {
    if (!a || a->size == 0) return 0.0;
    double m = hala_array_get_f64(a, 0);
    for (int64_t i = 1; i < a->size; i++) {
        double v = hala_array_get_f64(a, i);
        if (v < m) m = v;
    }
    return m;
}

double hala_max_all(const hala_array_t* a) {
    if (!a || a->size == 0) return 0.0;
    double m = hala_array_get_f64(a, 0);
    for (int64_t i = 1; i < a->size; i++) {
        double v = hala_array_get_f64(a, i);
        if (v > m) m = v;
    }
    return m;
}

double hala_mean_all(const hala_array_t* a) {
    if (!a || a->size == 0) return 0.0;
    return hala_sum_all(a) / (double)a->size;
}

/* ── Axis reduction helper ──────────────────────────────────────── */

/*
 * Reduce along a single axis. If axis == -1, reduce all.
 * Returns a new array with the axis removed (or kept if keepdims).
 */
typedef enum {
    REDUCE_SUM, REDUCE_PROD, REDUCE_MIN, REDUCE_MAX,
    REDUCE_MEAN, REDUCE_VAR, REDUCE_STD,
    REDUCE_ARGMIN, REDUCE_ARGMAX
} reduce_kind_t;

static hala_array_t* reduce_axis(const hala_array_t* a, int32_t axis, bool keepdims,
                                  reduce_kind_t kind, int32_t ddof) {
    if (!a) return NULL;

    /* Reduce all */
    if (axis == -1) {
        double result = 0.0;
        switch (kind) {
            case REDUCE_SUM:  result = hala_sum_all(a); break;
            case REDUCE_PROD: result = hala_prod_all(a); break;
            case REDUCE_MIN:  result = hala_min_all(a); break;
            case REDUCE_MAX:  result = hala_max_all(a); break;
            case REDUCE_MEAN: result = hala_mean_all(a); break;
            case REDUCE_VAR: {
                double mean = hala_mean_all(a);
                double var = 0.0;
                for (int64_t i = 0; i < a->size; i++) {
                    double d = hala_array_get_f64(a, i) - mean;
                    var += d * d;
                }
                result = var / (double)(a->size - ddof);
                break;
            }
            case REDUCE_STD: {
                double mean = hala_mean_all(a);
                double var = 0.0;
                for (int64_t i = 0; i < a->size; i++) {
                    double d = hala_array_get_f64(a, i) - mean;
                    var += d * d;
                }
                result = sqrt(var / (double)(a->size - ddof));
                break;
            }
            case REDUCE_ARGMIN: {
                double m = hala_array_get_f64(a, 0);
                int64_t idx = 0;
                for (int64_t i = 1; i < a->size; i++) {
                    double v = hala_array_get_f64(a, i);
                    if (v < m) { m = v; idx = i; }
                }
                result = (double)idx;
                break;
            }
            case REDUCE_ARGMAX: {
                double m = hala_array_get_f64(a, 0);
                int64_t idx = 0;
                for (int64_t i = 1; i < a->size; i++) {
                    double v = hala_array_get_f64(a, i);
                    if (v > m) { m = v; idx = i; }
                }
                result = (double)idx;
                break;
            }
        }

        hala_dtype_t out_dt = (kind == REDUCE_ARGMIN || kind == REDUCE_ARGMAX) ? HALA_I64 : HALA_F64;
        if (keepdims) {
            int64_t ones[HALA_MAX_NDIM];
            for (int32_t i = 0; i < a->ndim; i++) ones[i] = 1;
            hala_array_t* out = hala_array_empty(a->ndim, ones, out_dt);
            if (out) hala_array_set_f64(out, 0, result);
            return out;
        } else {
            int64_t shape[1] = {1};
            hala_array_t* out = hala_array_empty(1, shape, out_dt);
            if (out) hala_array_set_f64(out, 0, result);
            return out;
        }
    }

    /* Reduce along specific axis */
    if (axis < 0 || axis >= a->ndim) return NULL;

    /* Compute output shape */
    int64_t out_shape[HALA_MAX_NDIM];
    int32_t out_ndim = 0;
    for (int32_t i = 0; i < a->ndim; i++) {
        if (i == axis) {
            if (keepdims) out_shape[out_ndim++] = 1;
        } else {
            out_shape[out_ndim++] = a->shape[i];
        }
    }
    if (out_ndim == 0) { out_shape[0] = 1; out_ndim = 1; }

    hala_dtype_t out_dt = (kind == REDUCE_ARGMIN || kind == REDUCE_ARGMAX) ? HALA_I64 : HALA_F64;
    hala_array_t* out = hala_array_empty(out_ndim, out_shape, out_dt);
    if (!out) return NULL;

    int64_t axis_len = a->shape[axis];

    /* Iterate over all output positions */
    int64_t out_indices[HALA_MAX_NDIM] = {0};
    int64_t in_indices[HALA_MAX_NDIM] = {0};

    for (int64_t oi = 0; oi < out->size; oi++) {
        /* Map output indices to input indices (skip reduced axis) */
        int32_t od = 0;
        for (int32_t d = 0; d < a->ndim; d++) {
            if (d == axis) {
                in_indices[d] = 0; /* will iterate */
            } else {
                in_indices[d] = out_indices[od++];
            }
        }

        /* Reduce along axis */
        double accum = 0.0;
        int64_t best_idx = 0;
        double best_val = 0.0;

        for (int64_t k = 0; k < axis_len; k++) {
            in_indices[axis] = k;
            void* ptr = hala_array_ptr_at(a, in_indices);
            double v = 0.0;
            switch (a->dtype) {
                case HALA_F64: v = *(double*)ptr; break;
                case HALA_F32: v = (double)*(float*)ptr; break;
                case HALA_I64: v = (double)*(int64_t*)ptr; break;
                case HALA_I32: v = (double)*(int32_t*)ptr; break;
                case HALA_U8:  v = (double)*(uint8_t*)ptr; break;
                case HALA_BOOL:v = (double)*(uint8_t*)ptr; break;
                default: break;
            }

            switch (kind) {
                case REDUCE_SUM:
                case REDUCE_MEAN:
                    accum += v;
                    break;
                case REDUCE_PROD:
                    accum = (k == 0) ? v : accum * v;
                    break;
                case REDUCE_MIN:
                    if (k == 0 || v < accum) {
                        accum = v;
                    }
                    break;
                case REDUCE_MAX:
                    if (k == 0 || v > accum) {
                        accum = v;
                    }
                    break;
                case REDUCE_VAR:
                case REDUCE_STD:
                    accum += v; /* first pass: sum */
                    break;
                case REDUCE_ARGMIN:
                    if (k == 0 || v < best_val) {
                        best_val = v;
                        best_idx = k;
                    }
                    break;
                case REDUCE_ARGMAX:
                    if (k == 0 || v > best_val) {
                        best_val = v;
                        best_idx = k;
                    }
                    break;
            }
        }

        /* Post-process */
        double result = accum;
        if (kind == REDUCE_MEAN) {
            result = accum / (double)axis_len;
        } else if (kind == REDUCE_VAR || kind == REDUCE_STD) {
            double mean = accum / (double)axis_len;
            double var = 0.0;
            for (int64_t k = 0; k < axis_len; k++) {
                in_indices[axis] = k;
                void* ptr = hala_array_ptr_at(a, in_indices);
                double v = 0.0;
                switch (a->dtype) {
                    case HALA_F64: v = *(double*)ptr; break;
                    case HALA_F32: v = (double)*(float*)ptr; break;
                    case HALA_I64: v = (double)*(int64_t*)ptr; break;
                    case HALA_I32: v = (double)*(int32_t*)ptr; break;
                    default: break;
                }
                double d = v - mean;
                var += d * d;
            }
            result = var / (double)(axis_len - ddof);
            if (kind == REDUCE_STD) result = sqrt(result);
        } else if (kind == REDUCE_ARGMIN || kind == REDUCE_ARGMAX) {
            result = (double)best_idx;
        }

        hala_array_set_f64(out, oi, result);

        /* Increment output indices */
        for (int32_t d = out_ndim - 1; d >= 0; d--) {
            out_indices[d]++;
            if (out_indices[d] < out_shape[d]) break;
            out_indices[d] = 0;
        }
    }

    return out;
}

/* ── Public API ─────────────────────────────────────────────────── */

hala_array_t* hala_sum(const hala_array_t* a, int32_t axis, bool keepdims) {
    return reduce_axis(a, axis, keepdims, REDUCE_SUM, 0);
}
hala_array_t* hala_prod(const hala_array_t* a, int32_t axis, bool keepdims) {
    return reduce_axis(a, axis, keepdims, REDUCE_PROD, 0);
}
hala_array_t* hala_min_reduce(const hala_array_t* a, int32_t axis, bool keepdims) {
    return reduce_axis(a, axis, keepdims, REDUCE_MIN, 0);
}
hala_array_t* hala_max_reduce(const hala_array_t* a, int32_t axis, bool keepdims) {
    return reduce_axis(a, axis, keepdims, REDUCE_MAX, 0);
}
hala_array_t* hala_mean(const hala_array_t* a, int32_t axis, bool keepdims) {
    return reduce_axis(a, axis, keepdims, REDUCE_MEAN, 0);
}
hala_array_t* hala_var(const hala_array_t* a, int32_t axis, bool keepdims, int32_t ddof) {
    return reduce_axis(a, axis, keepdims, REDUCE_VAR, ddof);
}
hala_array_t* hala_std(const hala_array_t* a, int32_t axis, bool keepdims, int32_t ddof) {
    return reduce_axis(a, axis, keepdims, REDUCE_STD, ddof);
}
hala_array_t* hala_argmin(const hala_array_t* a, int32_t axis) {
    return reduce_axis(a, axis, false, REDUCE_ARGMIN, 0);
}
hala_array_t* hala_argmax(const hala_array_t* a, int32_t axis) {
    return reduce_axis(a, axis, false, REDUCE_ARGMAX, 0);
}
