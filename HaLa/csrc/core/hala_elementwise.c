/**
 * hala_elementwise.c - Unary element-wise operations
 */
#define HALA_BUILDING
#include "hala_ops.h"
#include "hala_simd.h"
#include <math.h>

/* ── Generic unary op macro ─────────────────────────────────────── */
#define DEFINE_UNARY_OP(name, f32_expr, f64_expr)                          \
hala_array_t* hala_##name(const hala_array_t* a) {                         \
    if (!a) return NULL;                                                    \
    hala_dtype_t dt = hala_dtype_is_float(a->dtype) ? a->dtype : HALA_F64; \
    hala_array_t* out = hala_array_empty(a->ndim, a->shape, dt);           \
    if (!out) return NULL;                                                  \
    if (dt == HALA_F32) {                                                   \
        const hala_array_t* ca = a;                                         \
        hala_array_t* tmp = NULL;                                           \
        if (a->dtype != HALA_F32) { tmp = hala_array_astype(a, HALA_F32); ca = tmp; } \
        if (hala_array_is_contiguous(ca)) {                                 \
            const float* sp = (const float*)ca->data;                       \
            float* dp = (float*)out->data;                                  \
            for (int64_t i = 0; i < out->size; i++) {                       \
                float x = sp[i]; dp[i] = (float)(f32_expr);                 \
            }                                                               \
        } else {                                                            \
            for (int64_t i = 0; i < out->size; i++) {                       \
                float x = (float)hala_array_get_f64(ca, i);                 \
                hala_array_set_f64(out, i, (double)(f32_expr));              \
            }                                                               \
        }                                                                   \
        if (tmp) hala_array_decref(tmp);                                    \
    } else {                                                                \
        const hala_array_t* ca = a;                                         \
        hala_array_t* tmp = NULL;                                           \
        if (a->dtype != HALA_F64) { tmp = hala_array_astype(a, HALA_F64); ca = tmp; } \
        if (hala_array_is_contiguous(ca)) {                                 \
            const double* sp = (const double*)ca->data;                     \
            double* dp = (double*)out->data;                                \
            for (int64_t i = 0; i < out->size; i++) {                       \
                double x = sp[i]; dp[i] = (f64_expr);                       \
            }                                                               \
        } else {                                                            \
            for (int64_t i = 0; i < out->size; i++) {                       \
                double x = hala_array_get_f64(ca, i);                       \
                hala_array_set_f64(out, i, (f64_expr));                      \
            }                                                               \
        }                                                                   \
        if (tmp) hala_array_decref(tmp);                                    \
    }                                                                       \
    return out;                                                             \
}

DEFINE_UNARY_OP(neg,   -x,          -x)
DEFINE_UNARY_OP(abs,   fabsf(x),    fabs(x))
DEFINE_UNARY_OP(sqrt,  sqrtf(x),    sqrt(x))
DEFINE_UNARY_OP(exp,   expf(x),     exp(x))
DEFINE_UNARY_OP(log,   logf(x),     log(x))
DEFINE_UNARY_OP(log2,  log2f(x),    log2(x))
DEFINE_UNARY_OP(log10, log10f(x),   log10(x))
DEFINE_UNARY_OP(sin,   sinf(x),     sin(x))
DEFINE_UNARY_OP(cos,   cosf(x),     cos(x))
DEFINE_UNARY_OP(tan,   tanf(x),     tan(x))
DEFINE_UNARY_OP(asin,  asinf(x),    asin(x))
DEFINE_UNARY_OP(acos,  acosf(x),    acos(x))
DEFINE_UNARY_OP(atan,  atanf(x),    atan(x))
DEFINE_UNARY_OP(sinh,  sinhf(x),    sinh(x))
DEFINE_UNARY_OP(cosh,  coshf(x),    cosh(x))
DEFINE_UNARY_OP(tanh,  tanhf(x),    tanh(x))
DEFINE_UNARY_OP(ceil,  ceilf(x),    ceil(x))
DEFINE_UNARY_OP(floor, floorf(x),   floor(x))
DEFINE_UNARY_OP(round, roundf(x),   round(x))
DEFINE_UNARY_OP(sign,  (x > 0.0f ? 1.0f : (x < 0.0f ? -1.0f : 0.0f)),
                       (x > 0.0  ? 1.0  : (x < 0.0  ? -1.0  : 0.0)))

/* ── Power (binary, element-wise) ───────────────────────────────── */
hala_array_t* hala_pow(const hala_array_t* a, const hala_array_t* b) {
    if (!a || !b) return NULL;
    hala_dtype_t dt = hala_dtype_promote(a->dtype, b->dtype);
    if (!hala_dtype_is_float(dt)) dt = HALA_F64;

    int64_t out_shape[HALA_MAX_NDIM];
    int32_t out_ndim;
    if (hala_broadcast_shapes(a->shape, a->ndim, b->shape, b->ndim, out_shape, &out_ndim) != HALA_OK)
        return NULL;

    hala_array_t* out = hala_array_empty(out_ndim, out_shape, dt);
    if (!out) return NULL;

    for (int64_t i = 0; i < out->size; i++) {
        /* Simple element-wise for now */
        double va = hala_array_get_f64(a, i % a->size);
        double vb = hala_array_get_f64(b, i % b->size);
        hala_array_set_f64(out, i, pow(va, vb));
    }
    return out;
}

hala_array_t* hala_mod(const hala_array_t* a, const hala_array_t* b) {
    if (!a || !b) return NULL;
    hala_dtype_t dt = hala_dtype_promote(a->dtype, b->dtype);

    int64_t out_shape[HALA_MAX_NDIM];
    int32_t out_ndim;
    if (hala_broadcast_shapes(a->shape, a->ndim, b->shape, b->ndim, out_shape, &out_ndim) != HALA_OK)
        return NULL;

    hala_array_t* out = hala_array_empty(out_ndim, out_shape, dt);
    if (!out) return NULL;

    for (int64_t i = 0; i < out->size; i++) {
        double va = hala_array_get_f64(a, i % a->size);
        double vb = hala_array_get_f64(b, i % b->size);
        hala_array_set_f64(out, i, fmod(va, vb));
    }
    return out;
}

hala_array_t* hala_maximum(const hala_array_t* a, const hala_array_t* b) {
    if (!a || !b) return NULL;
    hala_dtype_t dt = hala_dtype_promote(a->dtype, b->dtype);

    int64_t out_shape[HALA_MAX_NDIM];
    int32_t out_ndim;
    if (hala_broadcast_shapes(a->shape, a->ndim, b->shape, b->ndim, out_shape, &out_ndim) != HALA_OK)
        return NULL;

    hala_array_t* out = hala_array_empty(out_ndim, out_shape, dt);
    if (!out) return NULL;

    for (int64_t i = 0; i < out->size; i++) {
        double va = hala_array_get_f64(a, i % a->size);
        double vb = hala_array_get_f64(b, i % b->size);
        hala_array_set_f64(out, i, va > vb ? va : vb);
    }
    return out;
}

hala_array_t* hala_minimum(const hala_array_t* a, const hala_array_t* b) {
    if (!a || !b) return NULL;
    hala_dtype_t dt = hala_dtype_promote(a->dtype, b->dtype);

    int64_t out_shape[HALA_MAX_NDIM];
    int32_t out_ndim;
    if (hala_broadcast_shapes(a->shape, a->ndim, b->shape, b->ndim, out_shape, &out_ndim) != HALA_OK)
        return NULL;

    hala_array_t* out = hala_array_empty(out_ndim, out_shape, dt);
    if (!out) return NULL;

    for (int64_t i = 0; i < out->size; i++) {
        double va = hala_array_get_f64(a, i % a->size);
        double vb = hala_array_get_f64(b, i % b->size);
        hala_array_set_f64(out, i, va < vb ? va : vb);
    }
    return out;
}

/* ── Comparison ops ─────────────────────────────────────────────── */
#define DEFINE_CMP_OP(name, op)                                             \
hala_array_t* hala_##name(const hala_array_t* a, const hala_array_t* b) {   \
    if (!a || !b) return NULL;                                              \
    int64_t out_shape[HALA_MAX_NDIM];                                       \
    int32_t out_ndim;                                                       \
    if (hala_broadcast_shapes(a->shape, a->ndim, b->shape, b->ndim,        \
                              out_shape, &out_ndim) != HALA_OK) return NULL;\
    hala_array_t* out = hala_array_empty(out_ndim, out_shape, HALA_BOOL);   \
    if (!out) return NULL;                                                  \
    for (int64_t i = 0; i < out->size; i++) {                               \
        double va = hala_array_get_f64(a, i % a->size);                     \
        double vb = hala_array_get_f64(b, i % b->size);                     \
        ((uint8_t*)out->data)[i] = (va op vb) ? 1 : 0;                     \
    }                                                                       \
    return out;                                                             \
}

DEFINE_CMP_OP(eq, ==)
DEFINE_CMP_OP(ne, !=)
DEFINE_CMP_OP(lt, <)
DEFINE_CMP_OP(le, <=)
DEFINE_CMP_OP(gt, >)
DEFINE_CMP_OP(ge, >=)

/* ── Clip ───────────────────────────────────────────────────────── */
hala_array_t* hala_clip(const hala_array_t* a, double lo, double hi) {
    if (!a) return NULL;
    hala_array_t* out = hala_array_copy(a);
    if (!out) return NULL;
    for (int64_t i = 0; i < out->size; i++) {
        double v = hala_array_get_f64(out, i);
        if (v < lo) v = lo;
        if (v > hi) v = hi;
        hala_array_set_f64(out, i, v);
    }
    return out;
}

/* ── Where ──────────────────────────────────────────────────────── */
hala_array_t* hala_where(const hala_array_t* cond, const hala_array_t* x, const hala_array_t* y) {
    if (!cond || !x || !y) return NULL;
    hala_dtype_t dt = hala_dtype_promote(x->dtype, y->dtype);
    hala_array_t* out = hala_array_empty(x->ndim, x->shape, dt);
    if (!out) return NULL;
    for (int64_t i = 0; i < out->size; i++) {
        double c = hala_array_get_f64(cond, i % cond->size);
        double vx = hala_array_get_f64(x, i % x->size);
        double vy = hala_array_get_f64(y, i % y->size);
        hala_array_set_f64(out, i, c != 0.0 ? vx : vy);
    }
    return out;
}
