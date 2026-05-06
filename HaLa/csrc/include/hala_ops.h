/**
 * hala_ops.h - Array operations (element-wise, reduction, broadcast, matmul)
 */
#ifndef HALA_OPS_H
#define HALA_OPS_H

#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Element-wise binary ops ────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_add(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_sub(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_mul(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_div(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_pow(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_mod(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_maximum(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_minimum(const hala_array_t* a, const hala_array_t* b);

/* ── Scalar binary ops ──────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_add_scalar(const hala_array_t* a, double s);
HALA_EXPORT hala_array_t* hala_sub_scalar(const hala_array_t* a, double s);
HALA_EXPORT hala_array_t* hala_mul_scalar(const hala_array_t* a, double s);
HALA_EXPORT hala_array_t* hala_div_scalar(const hala_array_t* a, double s);
HALA_EXPORT hala_array_t* hala_pow_scalar(const hala_array_t* a, double s);

/* ── Element-wise unary ops ─────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_neg(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_abs(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_sqrt(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_exp(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_log(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_log2(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_log10(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_sin(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_cos(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_tan(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_asin(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_acos(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_atan(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_sinh(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_cosh(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_tanh(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_ceil(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_floor(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_round(const hala_array_t* a);
HALA_EXPORT hala_array_t* hala_sign(const hala_array_t* a);

/* ── Comparison ops (return HALA_BOOL array) ────────────────────── */
HALA_EXPORT hala_array_t* hala_eq(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_ne(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_lt(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_le(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_gt(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_ge(const hala_array_t* a, const hala_array_t* b);

/* ── Reduction ops ──────────────────────────────────────────────── */
/* axis = -1 means reduce over all axes (return scalar array) */
HALA_EXPORT hala_array_t* hala_sum(const hala_array_t* a, int32_t axis, bool keepdims);
HALA_EXPORT hala_array_t* hala_prod(const hala_array_t* a, int32_t axis, bool keepdims);
HALA_EXPORT hala_array_t* hala_min_reduce(const hala_array_t* a, int32_t axis, bool keepdims);
HALA_EXPORT hala_array_t* hala_max_reduce(const hala_array_t* a, int32_t axis, bool keepdims);
HALA_EXPORT hala_array_t* hala_mean(const hala_array_t* a, int32_t axis, bool keepdims);
HALA_EXPORT hala_array_t* hala_var(const hala_array_t* a, int32_t axis, bool keepdims, int32_t ddof);
HALA_EXPORT hala_array_t* hala_std(const hala_array_t* a, int32_t axis, bool keepdims, int32_t ddof);

/* Argmin/Argmax (return HALA_I64 array) */
HALA_EXPORT hala_array_t* hala_argmin(const hala_array_t* a, int32_t axis);
HALA_EXPORT hala_array_t* hala_argmax(const hala_array_t* a, int32_t axis);

/* Scalar reductions (convenience) */
HALA_EXPORT double hala_sum_all(const hala_array_t* a);
HALA_EXPORT double hala_prod_all(const hala_array_t* a);
HALA_EXPORT double hala_min_all(const hala_array_t* a);
HALA_EXPORT double hala_max_all(const hala_array_t* a);
HALA_EXPORT double hala_mean_all(const hala_array_t* a);

/* ── Broadcasting ───────────────────────────────────────────────── */
HALA_EXPORT hala_status_t hala_broadcast_shapes(
    const int64_t* shape_a, int32_t ndim_a,
    const int64_t* shape_b, int32_t ndim_b,
    int64_t* out_shape, int32_t* out_ndim
);

/* ── Matrix operations ──────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_matmul(const hala_array_t* a, const hala_array_t* b);
HALA_EXPORT hala_array_t* hala_dot(const hala_array_t* a, const hala_array_t* b);

/* ── Concatenation / stacking ───────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_concat(const hala_array_t** arrays, int32_t count, int32_t axis);
HALA_EXPORT hala_array_t* hala_stack(const hala_array_t** arrays, int32_t count, int32_t axis);

/* ── Sorting ────────────────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_sort(const hala_array_t* a, int32_t axis);
HALA_EXPORT hala_array_t* hala_argsort(const hala_array_t* a, int32_t axis);

/* ── Clipping ───────────────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_clip(const hala_array_t* a, double lo, double hi);

/* ── Where (ternary select) ─────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_where(const hala_array_t* cond, const hala_array_t* x, const hala_array_t* y);

#ifdef __cplusplus
}
#endif

#endif /* HALA_OPS_H */
