/**
 * hala_ops.h - Autograd operations for HaLa
 *
 * Each forward op records a computation graph node so that backward()
 * can automatically compute gradients via reverse-mode autodiff.
 *
 * Built on top of hala_autograd.h (tensor/grad_fn types) and
 * csrc/core/ hala_array_t operations.
 *
 * C11, no external dependencies.
 */
#ifndef HALA_AUTOGRAD_OPS_H
#define HALA_AUTOGRAD_OPS_H

#include "hala_autograd.h"
#include "../include/hala_ops.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Legacy type aliases                                                */
/*                                                                     */
/*  The canonical types are now hala_tensor_t / hala_grad_fn_t /       */
/*  hala_op_type_t defined in hala_autograd.h.  These aliases keep     */
/*  existing code compiling during migration.                          */
/* ================================================================== */

typedef hala_tensor_t   HalaTensor;
typedef hala_grad_fn_t  HalaGradFn;
typedef hala_op_type_t  HalaOpType;

/* Legacy backward function signature (old style: fn + grad_output).
 * New code should use hala_backward_fn_t from hala_autograd.h. */
typedef void (*hala_backward_fn)(HalaGradFn* fn, hala_array_t* grad_output);

/* Legacy enum value aliases */
#define HALA_OP_NONE        HALA_OP_LEAF
#define HALA_OP_POW_SCALAR  HALA_OP_POW

/* Legacy max limits (mapped to new names) */
#define HALA_GRAD_MAX_INPUTS  HALA_AUTOGRAD_MAX_INPUTS
#define HALA_GRAD_MAX_SAVED   HALA_AUTOGRAD_MAX_SAVED

/* ================================================================== */
/*  Thread-local no_grad flag (legacy API)                             */
/* ================================================================== */

HALA_EXPORT void hala_no_grad_begin(void);
HALA_EXPORT void hala_no_grad_end(void);
HALA_EXPORT bool hala_no_grad_active(void);

/* ================================================================== */
/*  GradFn lifecycle (legacy API)                                      */
/* ================================================================== */

HALA_EXPORT HalaGradFn* hala_gradfn_create(hala_op_type_t op, hala_backward_fn backward);
HALA_EXPORT void        hala_gradfn_destroy(HalaGradFn* fn);
HALA_EXPORT void        hala_gradfn_add_input(HalaGradFn* fn, HalaTensor* t);
HALA_EXPORT void        hala_gradfn_save_array(HalaGradFn* fn, hala_array_t* arr);

/* ================================================================== */
/*  Tensor lifecycle (legacy API)                                      */
/* ================================================================== */

HALA_EXPORT HalaTensor* hala_tensor_create(hala_array_t* data, bool requires_grad);

/* Note: hala_tensor_from_array is declared in hala_autograd.h with
 * the new signature (single arg). The legacy 2-arg version is
 * provided as hala_tensor_create above. */

/* ================================================================== */
/*  Backward pass (legacy API)                                         */
/* ================================================================== */

/** Legacy backward: always uses all-ones seed, no retain_graph */
HALA_EXPORT void hala_tensor_backward_legacy(HalaTensor* t);

/* ================================================================== */
/*  Gradient helpers                                                   */
/* ================================================================== */

HALA_EXPORT void hala_tensor_accumulate_grad(HalaTensor* t, hala_array_t* grad);

/** Reduce gradient to match target shape after broadcasting */
HALA_EXPORT hala_array_t* hala_reduce_grad_for_broadcast(
    const hala_array_t* grad,
    const int64_t* target_shape, int32_t target_ndim);

/* ================================================================== */
/*  Autograd Operations (forward + graph recording)                    */
/* ================================================================== */

/* ── Arithmetic ────────────────────────────────────────────────── */
HALA_EXPORT HalaTensor* hala_tensor_add(HalaTensor* a, HalaTensor* b);
HALA_EXPORT HalaTensor* hala_tensor_sub(HalaTensor* a, HalaTensor* b);
HALA_EXPORT HalaTensor* hala_tensor_mul(HalaTensor* a, HalaTensor* b);
HALA_EXPORT HalaTensor* hala_tensor_div(HalaTensor* a, HalaTensor* b);
HALA_EXPORT HalaTensor* hala_tensor_neg(HalaTensor* a);
HALA_EXPORT HalaTensor* hala_tensor_pow_scalar(HalaTensor* a, double exponent);

/* ── Matrix ────────────────────────────────────────────────────── */
HALA_EXPORT HalaTensor* hala_tensor_matmul(HalaTensor* a, HalaTensor* b);

/* ── Reduction ─────────────────────────────────────────────────── */
HALA_EXPORT HalaTensor* hala_tensor_sum(HalaTensor* a, int32_t axis, bool keepdims);
HALA_EXPORT HalaTensor* hala_tensor_mean(HalaTensor* a, int32_t axis, bool keepdims);

/* ── Activations ───────────────────────────────────────────────── */
HALA_EXPORT HalaTensor* hala_tensor_relu(HalaTensor* a);
HALA_EXPORT HalaTensor* hala_tensor_sigmoid(HalaTensor* a);
HALA_EXPORT HalaTensor* hala_tensor_tanh_act(HalaTensor* a);
HALA_EXPORT HalaTensor* hala_tensor_softmax(HalaTensor* a, int32_t axis);
HALA_EXPORT HalaTensor* hala_tensor_gelu(HalaTensor* a);

/* ── Math functions ────────────────────────────────────────────── */
HALA_EXPORT HalaTensor* hala_tensor_exp(HalaTensor* a);
HALA_EXPORT HalaTensor* hala_tensor_log(HalaTensor* a);
HALA_EXPORT HalaTensor* hala_tensor_sqrt(HalaTensor* a);

/* ── Shape operations ──────────────────────────────────────────── */
HALA_EXPORT HalaTensor* hala_tensor_reshape(HalaTensor* a, int32_t ndim, const int64_t* new_shape);
HALA_EXPORT HalaTensor* hala_tensor_transpose(HalaTensor* a, const int32_t* axes);

#ifdef __cplusplus
}
#endif

#endif /* HALA_AUTOGRAD_OPS_H */
