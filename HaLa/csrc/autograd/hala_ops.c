/**
 * hala_ops.c - Autograd operations for HaLa
 *
 * Implements forward computation + backward gradient propagation
 * for all differentiable operations. Built on csrc/core/ hala_array_t ops.
 *
 * C11, no external dependencies.
 */
#define HALA_BUILDING
#include "hala_ops.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ===================================================================
 *  Thread-local no_grad flag
 *
 *  Unified: delegate to hala_autograd.c's TLS counter so that
 *  hala_no_grad_begin() and hala_tensor_no_grad_begin() share state.
 * =================================================================== */

void hala_no_grad_begin(void) { hala_tensor_no_grad_begin(); }
void hala_no_grad_end(void)   { hala_tensor_no_grad_end(); }
bool hala_no_grad_active(void){ return !hala_tensor_is_grad_enabled(); }

/* ===================================================================
 *  GradFn lifecycle
 * =================================================================== */

HalaGradFn* hala_gradfn_create(hala_op_type_t op, hala_backward_fn backward) {
    HalaGradFn* fn = (HalaGradFn*)hala_calloc(1, sizeof(HalaGradFn));
    if (!fn) return NULL;
    fn->op_type = op;
    fn->backward_legacy = backward;
    fn->refcount = 1;
    return fn;
}

void hala_gradfn_destroy(HalaGradFn* fn) {
    /* Legacy destroy: just decref. The actual cleanup happens in
     * hala_grad_fn_decref (hala_autograd.c) when refcount hits zero.
     * This avoids double-free of saved_tensors. */
    if (fn) hala_grad_fn_decref(fn);
}

void hala_gradfn_add_input(HalaGradFn* fn, HalaTensor* t) {
    if (!fn || fn->num_inputs >= HALA_GRAD_MAX_INPUTS) return;
    fn->inputs[fn->num_inputs++] = t;
    if (t) hala_tensor_incref(t);  /* Match hala_grad_fn_decref which decrefs inputs */
}

void hala_gradfn_save_array(HalaGradFn* fn, hala_array_t* arr) {
    if (!fn || fn->num_saved >= HALA_GRAD_MAX_SAVED) return;
    if (arr) hala_array_incref(arr);
    fn->saved_tensors[fn->num_saved++] = arr;
}

/* ===================================================================
 *  Tensor lifecycle
 * =================================================================== */

HalaTensor* hala_tensor_create(hala_array_t* data, bool requires_grad) {
    if (!data) return NULL;
    HalaTensor* t = (HalaTensor*)hala_calloc(1, sizeof(HalaTensor));
    if (!t) return NULL;
    hala_array_incref(data);
    t->data = data;
    t->grad = NULL;
    t->grad_fn = NULL;
    t->requires_grad = requires_grad;
    t->is_leaf = true;
    t->retain_grad = false;
    t->version = 0;
    t->device = HALA_DEVICE_CPU;
    t->refcount = 1;
    return t;
}

static HalaTensor* tensor_from_array_legacy(hala_array_t* data, bool requires_grad) {
    return hala_tensor_create(data, requires_grad);
}

/* Note: hala_tensor_incref / hala_tensor_decref are now provided by
 * hala_autograd.c. The legacy decref used hala_gradfn_destroy; the new
 * one uses hala_grad_fn_decref which handles the refcount properly. */

/* ===================================================================
 *  Gradient accumulation
 * =================================================================== */

void hala_tensor_accumulate_grad(HalaTensor* t, hala_array_t* grad) {
    if (!t || !grad) return;
    if (!t->grad) {
        t->grad = hala_array_copy(grad);
    } else {
        hala_array_t* s = hala_add(t->grad, grad);
        hala_array_decref(t->grad);
        t->grad = s;
    }
}

/* Note: hala_tensor_zero_grad is now provided by hala_autograd.c */

/* ===================================================================
 *  Broadcast gradient reduction
 *
 *  When forward did broadcasting (e.g. [3,4]+[4] -> [3,4]),
 *  backward must sum grad along the broadcast dims so that
 *  grad shape matches the original input shape.
 * =================================================================== */

hala_array_t* hala_reduce_grad_for_broadcast(
    const hala_array_t* grad,
    const int64_t* target_shape, int32_t target_ndim)
{
    if (!grad) return NULL;

    /* If shapes already match, just copy */
    if (grad->ndim == target_ndim) {
        bool same = true;
        for (int32_t i = 0; i < target_ndim; i++) {
            if (grad->shape[i] != target_shape[i]) { same = false; break; }
        }
        if (same) return hala_array_copy(grad);
    }

    int32_t ndim_diff = grad->ndim - target_ndim;
    hala_array_t* result = hala_array_copy(grad);
    if (!result) return NULL;

    /* Sum over leading axes that were added by broadcasting */
    for (int32_t i = 0; i < ndim_diff; i++) {
        hala_array_t* reduced = hala_sum(result, 0, false);
        hala_array_decref(result);
        result = reduced;
        if (!result) return NULL;
    }

    /* Sum over axes where target had size 1 but grad does not */
    for (int32_t i = 0; i < target_ndim; i++) {
        if (target_shape[i] == 1 && result->ndim > i && result->shape[i] != 1) {
            hala_array_t* reduced = hala_sum(result, i, true);
            hala_array_decref(result);
            result = reduced;
            if (!result) return NULL;
        }
    }

    /* Final reshape to exact target shape if needed */
    if (result->ndim != target_ndim) {
        hala_array_t* reshaped = hala_array_reshape(result, target_ndim, target_shape);
        hala_array_decref(result);
        result = reshaped;
    } else {
        bool same = true;
        for (int32_t i = 0; i < target_ndim; i++) {
            if (result->shape[i] != target_shape[i]) { same = false; break; }
        }
        if (!same) {
            hala_array_t* reshaped = hala_array_reshape(result, target_ndim, target_shape);
            hala_array_decref(result);
            result = reshaped;
        }
    }

    return result;
}

/* ===================================================================
 *  Backward pass (topological sort + reverse execution)
 * =================================================================== */

#define TOPO_MAX 4096

typedef struct {
    HalaTensor* nodes[TOPO_MAX];
    int32_t     count;
} TopoList;

static void topo_visit(HalaTensor* t, HalaTensor** visited, int32_t* nvisited, TopoList* list) {
    if (!t || !t->grad_fn) return;

    for (int32_t i = 0; i < *nvisited; i++) {
        if (visited[i] == t) return;
    }
    if (*nvisited >= TOPO_MAX) return;
    visited[(*nvisited)++] = t;

    HalaGradFn* fn = t->grad_fn;
    for (int32_t i = 0; i < fn->num_inputs; i++) {
        topo_visit(fn->inputs[i], visited, nvisited, list);
    }

    if (list->count < TOPO_MAX) {
        list->nodes[list->count++] = t;
    }
}

void hala_tensor_backward_legacy(HalaTensor* t) {
    if (!t || !t->requires_grad) return;

    if (!t->grad) {
        t->grad = hala_array_ones(t->data->ndim, t->data->shape, t->data->dtype);
    }

    TopoList topo;
    topo.count = 0;
    HalaTensor* visited[TOPO_MAX];
    int32_t nvisited = 0;
    topo_visit(t, visited, &nvisited, &topo);

    for (int32_t i = topo.count - 1; i >= 0; i--) {
        HalaTensor* node = topo.nodes[i];
        if (node->grad_fn && node->grad_fn->backward_legacy && node->grad) {
            node->grad_fn->backward_legacy(node->grad_fn, node->grad);
        }
    }
}

/* ===================================================================
 *  Helpers
 * =================================================================== */

static bool needs_grad_1(HalaTensor* a) {
    return !hala_no_grad_active() && a->requires_grad;
}

static bool needs_grad_2(HalaTensor* a, HalaTensor* b) {
    return !hala_no_grad_active() && (a->requires_grad || b->requires_grad);
}

/* ===================================================================
 *  1. ADD: c = a + b
 *     backward: grad_a = grad_out, grad_b = grad_out
 * =================================================================== */

static void backward_add(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    HalaTensor* b = fn->inputs[1];

    if (a->requires_grad) {
        hala_array_t* ga = hala_reduce_grad_for_broadcast(
            grad_output, a->data->shape, a->data->ndim);
        hala_tensor_accumulate_grad(a, ga);
        hala_array_decref(ga);
    }
    if (b->requires_grad) {
        hala_array_t* gb = hala_reduce_grad_for_broadcast(
            grad_output, b->data->shape, b->data->ndim);
        hala_tensor_accumulate_grad(b, gb);
        hala_array_decref(gb);
    }
}

HalaTensor* hala_tensor_add(HalaTensor* a, HalaTensor* b) {
    if (!a || !b) return NULL;
    hala_array_t* rd = hala_add(a->data, b->data);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_2(a, b)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_ADD, backward_add);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_add_input(fn, b);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  2. SUB: c = a - b
 *     backward: grad_a = grad_out, grad_b = -grad_out
 * =================================================================== */

static void backward_sub(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    HalaTensor* b = fn->inputs[1];

    if (a->requires_grad) {
        hala_array_t* ga = hala_reduce_grad_for_broadcast(
            grad_output, a->data->shape, a->data->ndim);
        hala_tensor_accumulate_grad(a, ga);
        hala_array_decref(ga);
    }
    if (b->requires_grad) {
        hala_array_t* ng = hala_neg(grad_output);
        hala_array_t* gb = hala_reduce_grad_for_broadcast(
            ng, b->data->shape, b->data->ndim);
        hala_tensor_accumulate_grad(b, gb);
        hala_array_decref(ng);
        hala_array_decref(gb);
    }
}

HalaTensor* hala_tensor_sub(HalaTensor* a, HalaTensor* b) {
    if (!a || !b) return NULL;
    hala_array_t* rd = hala_sub(a->data, b->data);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_2(a, b)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_SUB, backward_sub);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_add_input(fn, b);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  3. MUL: c = a * b
 *     backward: grad_a = grad_out * b, grad_b = grad_out * a
 * =================================================================== */

static void backward_mul(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    HalaTensor* b = fn->inputs[1];
    hala_array_t* a_data = fn->saved_tensors[0];
    hala_array_t* b_data = fn->saved_tensors[1];

    if (a->requires_grad) {
        hala_array_t* raw = hala_mul(grad_output, b_data);
        hala_array_t* ga = hala_reduce_grad_for_broadcast(
            raw, a_data->shape, a_data->ndim);
        hala_tensor_accumulate_grad(a, ga);
        hala_array_decref(raw);
        hala_array_decref(ga);
    }
    if (b->requires_grad) {
        hala_array_t* raw = hala_mul(grad_output, a_data);
        hala_array_t* gb = hala_reduce_grad_for_broadcast(
            raw, b_data->shape, b_data->ndim);
        hala_tensor_accumulate_grad(b, gb);
        hala_array_decref(raw);
        hala_array_decref(gb);
    }
}

HalaTensor* hala_tensor_mul(HalaTensor* a, HalaTensor* b) {
    if (!a || !b) return NULL;
    hala_array_t* rd = hala_mul(a->data, b->data);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_2(a, b)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_MUL, backward_mul);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_add_input(fn, b);
        hala_gradfn_save_array(fn, a->data);
        hala_gradfn_save_array(fn, b->data);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  4. DIV: c = a / b
 *     backward: grad_a = grad_out / b
 *               grad_b = -grad_out * a / (b*b)
 * =================================================================== */

static void backward_div(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    HalaTensor* b = fn->inputs[1];
    hala_array_t* a_data = fn->saved_tensors[0];
    hala_array_t* b_data = fn->saved_tensors[1];

    if (a->requires_grad) {
        hala_array_t* raw = hala_div(grad_output, b_data);
        hala_array_t* ga = hala_reduce_grad_for_broadcast(
            raw, a_data->shape, a_data->ndim);
        hala_tensor_accumulate_grad(a, ga);
        hala_array_decref(raw);
        hala_array_decref(ga);
    }
    if (b->requires_grad) {
        hala_array_t* ng = hala_neg(grad_output);
        hala_array_t* num = hala_mul(ng, a_data);
        hala_array_t* bsq = hala_mul(b_data, b_data);
        hala_array_t* raw = hala_div(num, bsq);
        hala_array_t* gb = hala_reduce_grad_for_broadcast(
            raw, b_data->shape, b_data->ndim);
        hala_tensor_accumulate_grad(b, gb);
        hala_array_decref(ng);
        hala_array_decref(num);
        hala_array_decref(bsq);
        hala_array_decref(raw);
        hala_array_decref(gb);
    }
}

HalaTensor* hala_tensor_div(HalaTensor* a, HalaTensor* b) {
    if (!a || !b) return NULL;
    hala_array_t* rd = hala_div(a->data, b->data);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_2(a, b)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_DIV, backward_div);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_add_input(fn, b);
        hala_gradfn_save_array(fn, a->data);
        hala_gradfn_save_array(fn, b->data);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  5. NEG: c = -a
 *     backward: grad_a = -grad_out
 * =================================================================== */

static void backward_neg(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (a->requires_grad) {
        hala_array_t* ga = hala_neg(grad_output);
        hala_tensor_accumulate_grad(a, ga);
        hala_array_decref(ga);
    }
}

HalaTensor* hala_tensor_neg(HalaTensor* a) {
    if (!a) return NULL;
    hala_array_t* rd = hala_neg(a->data);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_NEG, backward_neg);
        hala_gradfn_add_input(fn, a);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  6. POW_SCALAR: c = a^exp
 *     backward: grad_a = exp * a^(exp-1) * grad_out
 * =================================================================== */

static void backward_pow_scalar(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    double exponent = fn->scalar_params[0];
    hala_array_t* a_data = fn->saved_tensors[0];

    if (a->requires_grad) {
        hala_array_t* apow = hala_pow_scalar(a_data, exponent - 1.0);
        hala_array_t* scaled = hala_mul_scalar(apow, exponent);
        hala_array_t* ga = hala_mul(grad_output, scaled);
        hala_tensor_accumulate_grad(a, ga);
        hala_array_decref(apow);
        hala_array_decref(scaled);
        hala_array_decref(ga);
    }
}

HalaTensor* hala_tensor_pow_scalar(HalaTensor* a, double exponent) {
    if (!a) return NULL;
    hala_array_t* rd = hala_pow_scalar(a->data, exponent);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_POW_SCALAR, backward_pow_scalar);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_save_array(fn, a->data);
        fn->scalar_params[0] = exponent;
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  7. MATMUL: c = a @ b
 *     backward: grad_a = grad_out @ b^T, grad_b = a^T @ grad_out
 * =================================================================== */

static void backward_matmul(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    HalaTensor* b = fn->inputs[1];
    hala_array_t* a_data = fn->saved_tensors[0];
    hala_array_t* b_data = fn->saved_tensors[1];

    if (a->requires_grad) {
        /* grad_a = grad_out @ b^T */
        hala_array_t* bt = hala_array_transpose(b_data, NULL);
        hala_array_t* ga = hala_matmul(grad_output, bt);
        hala_tensor_accumulate_grad(a, ga);
        hala_array_decref(bt);
        hala_array_decref(ga);
    }
    if (b->requires_grad) {
        /* grad_b = a^T @ grad_out */
        hala_array_t* at = hala_array_transpose(a_data, NULL);
        hala_array_t* gb = hala_matmul(at, grad_output);
        hala_tensor_accumulate_grad(b, gb);
        hala_array_decref(at);
        hala_array_decref(gb);
    }
}

HalaTensor* hala_tensor_matmul(HalaTensor* a, HalaTensor* b) {
    if (!a || !b) return NULL;
    hala_array_t* rd = hala_matmul(a->data, b->data);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_2(a, b)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_MATMUL, backward_matmul);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_add_input(fn, b);
        hala_gradfn_save_array(fn, a->data);
        hala_gradfn_save_array(fn, b->data);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  8. SUM: c = sum(a, axis, keepdims)
 *     backward: grad_a = broadcast(grad_out, a.shape)
 * =================================================================== */

static void backward_sum(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    int32_t axis = fn->int_params[0];
    bool keepdims = (bool)fn->int_params[1];
    int32_t orig_ndim = fn->saved_ndim;
    const int64_t* orig_shape = fn->saved_shape;

    hala_array_t* expanded = grad_output;
    hala_array_t* tmp_expand = NULL;

    /* If keepdims was false, we need to unsqueeze the reduced axis */
    if (!keepdims && axis >= 0) {
        int64_t new_shape[HALA_MAX_NDIM];
        int32_t new_ndim = 0;
        int32_t gi = 0;
        for (int32_t i = 0; i < orig_ndim; i++) {
            if (i == axis) {
                new_shape[new_ndim++] = 1;
            } else {
                new_shape[new_ndim++] = (gi < grad_output->ndim) ?
                    grad_output->shape[gi++] : 1;
            }
        }
        tmp_expand = hala_array_reshape(
            (hala_array_t*)grad_output, new_ndim, new_shape);
        expanded = tmp_expand;
    }

    /* Broadcast grad to original shape using add with zeros */
    hala_array_t* zeros = hala_array_zeros(orig_ndim, orig_shape,
        grad_output->dtype);
    hala_array_t* ga = hala_add(zeros, expanded);
    hala_tensor_accumulate_grad(a, ga);

    hala_array_decref(zeros);
    hala_array_decref(ga);
    if (tmp_expand) hala_array_decref(tmp_expand);
}

HalaTensor* hala_tensor_sum(HalaTensor* a, int32_t axis, bool keepdims) {
    if (!a) return NULL;
    hala_array_t* rd = hala_sum(a->data, axis, keepdims);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_SUM, backward_sum);
        hala_gradfn_add_input(fn, a);
        fn->int_params[0] = axis;
        fn->int_params[1] = (int32_t)keepdims;
        fn->saved_ndim = a->data->ndim;
        memcpy(fn->saved_shape, a->data->shape,
            a->data->ndim * sizeof(int64_t));
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  9. MEAN: c = mean(a, axis, keepdims)
 *     backward: grad_a = broadcast(grad_out / n, a.shape)
 * =================================================================== */

static void backward_mean(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    int32_t axis = fn->int_params[0];
    bool keepdims = (bool)fn->int_params[1];
    int32_t orig_ndim = fn->saved_ndim;
    const int64_t* orig_shape = fn->saved_shape;

    /* Compute n = number of elements reduced */
    double n;
    if (axis == -1) {
        n = 1.0;
        for (int32_t i = 0; i < orig_ndim; i++) n *= (double)orig_shape[i];
    } else {
        n = (double)orig_shape[axis];
    }

    /* Scale gradient by 1/n */
    hala_array_t* scaled = hala_div_scalar(grad_output, n);

    hala_array_t* expanded = scaled;
    hala_array_t* tmp_expand = NULL;

    if (!keepdims && axis >= 0) {
        int64_t new_shape[HALA_MAX_NDIM];
        int32_t new_ndim = 0;
        int32_t gi = 0;
        for (int32_t i = 0; i < orig_ndim; i++) {
            if (i == axis) {
                new_shape[new_ndim++] = 1;
            } else {
                new_shape[new_ndim++] = (gi < scaled->ndim) ?
                    scaled->shape[gi++] : 1;
            }
        }
        tmp_expand = hala_array_reshape(scaled, new_ndim, new_shape);
        expanded = tmp_expand;
    }

    hala_array_t* zeros = hala_array_zeros(orig_ndim, orig_shape,
        grad_output->dtype);
    hala_array_t* ga = hala_add(zeros, expanded);
    hala_tensor_accumulate_grad(a, ga);

    hala_array_decref(scaled);
    hala_array_decref(zeros);
    hala_array_decref(ga);
    if (tmp_expand) hala_array_decref(tmp_expand);
}

HalaTensor* hala_tensor_mean(HalaTensor* a, int32_t axis, bool keepdims) {
    if (!a) return NULL;
    hala_array_t* rd = hala_mean(a->data, axis, keepdims);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_MEAN, backward_mean);
        hala_gradfn_add_input(fn, a);
        fn->int_params[0] = axis;
        fn->int_params[1] = (int32_t)keepdims;
        fn->saved_ndim = a->data->ndim;
        memcpy(fn->saved_shape, a->data->shape,
            a->data->ndim * sizeof(int64_t));
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  10. RELU: c = max(0, a)
 *      backward: grad_a = grad_out * (a > 0)
 * =================================================================== */

static void backward_relu(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    hala_array_t* a_data = fn->saved_tensors[0];
    /* Create mask: (a > 0) ? 1.0 : 0.0 */
    hala_array_t* mask = hala_array_empty(
        a_data->ndim, a_data->shape, a_data->dtype);
    for (int64_t i = 0; i < a_data->size; i++) {
        double v = hala_array_get_f64(a_data, i);
        hala_array_set_f64(mask, i, v > 0.0 ? 1.0 : 0.0);
    }
    hala_array_t* ga = hala_mul(grad_output, mask);
    hala_tensor_accumulate_grad(a, ga);
    hala_array_decref(mask);
    hala_array_decref(ga);
}

HalaTensor* hala_tensor_relu(HalaTensor* a) {
    if (!a) return NULL;

    /* Forward: max(0, a) */
    hala_array_t* rd = hala_array_empty(
        a->data->ndim, a->data->shape, a->data->dtype);
    if (!rd) return NULL;
    for (int64_t i = 0; i < a->data->size; i++) {
        double v = hala_array_get_f64(a->data, i);
        hala_array_set_f64(rd, i, v > 0.0 ? v : 0.0);
    }

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_RELU, backward_relu);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_save_array(fn, a->data);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  11. SIGMOID: c = 1 / (1 + exp(-a))
 *      backward: grad_a = grad_out * sig * (1 - sig)
 * =================================================================== */

static void backward_sigmoid(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    /* saved[0] = sigmoid output */
    hala_array_t* sig = fn->saved_tensors[0];
    /* sig * (1 - sig) */
    hala_array_t* ones = hala_array_ones(
        sig->ndim, sig->shape, sig->dtype);
    hala_array_t* one_minus = hala_sub(ones, sig);
    hala_array_t* deriv = hala_mul(sig, one_minus);
    hala_array_t* ga = hala_mul(grad_output, deriv);
    hala_tensor_accumulate_grad(a, ga);

    hala_array_decref(ones);
    hala_array_decref(one_minus);
    hala_array_decref(deriv);
    hala_array_decref(ga);
}

HalaTensor* hala_tensor_sigmoid(HalaTensor* a) {
    if (!a) return NULL;

    /* Forward: 1 / (1 + exp(-x)) */
    hala_array_t* rd = hala_array_empty(
        a->data->ndim, a->data->shape, a->data->dtype);
    if (!rd) return NULL;
    for (int64_t i = 0; i < a->data->size; i++) {
        double x = hala_array_get_f64(a->data, i);
        double s = 1.0 / (1.0 + exp(-x));
        hala_array_set_f64(rd, i, s);
    }

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_SIGMOID, backward_sigmoid);
        hala_gradfn_add_input(fn, a);
        /* Save sigmoid output for backward */
        hala_gradfn_save_array(fn, r->data);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  12. TANH: c = tanh(a)
 *      backward: grad_a = grad_out * (1 - tanh(a)^2)
 * =================================================================== */

static void backward_tanh_act(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    /* saved[0] = tanh output */
    hala_array_t* th = fn->saved_tensors[0];
    hala_array_t* th_sq = hala_mul(th, th);
    hala_array_t* ones = hala_array_ones(
        th->ndim, th->shape, th->dtype);
    hala_array_t* deriv = hala_sub(ones, th_sq);
    hala_array_t* ga = hala_mul(grad_output, deriv);
    hala_tensor_accumulate_grad(a, ga);

    hala_array_decref(th_sq);
    hala_array_decref(ones);
    hala_array_decref(deriv);
    hala_array_decref(ga);
}

HalaTensor* hala_tensor_tanh_act(HalaTensor* a) {
    if (!a) return NULL;
    hala_array_t* rd = hala_tanh(a->data);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_TANH, backward_tanh_act);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_save_array(fn, r->data);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  13. SOFTMAX: c = softmax(a, axis)
 *      backward: grad_a = softmax * (grad_out - sum(grad_out * softmax, axis))
 * =================================================================== */

static void backward_softmax(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    int32_t axis = fn->int_params[0];
    /* saved[0] = softmax output */
    hala_array_t* sm = fn->saved_tensors[0];

    /* dot = grad_out * softmax */
    hala_array_t* dot = hala_mul(grad_output, sm);
    /* s = sum(dot, axis, keepdims=true) */
    hala_array_t* s = hala_sum(dot, axis, true);
    /* grad_out - s (broadcast) */
    hala_array_t* diff = hala_sub(grad_output, s);
    /* ga = softmax * diff */
    hala_array_t* ga = hala_mul(sm, diff);
    hala_tensor_accumulate_grad(a, ga);

    hala_array_decref(dot);
    hala_array_decref(s);
    hala_array_decref(diff);
    hala_array_decref(ga);
}

HalaTensor* hala_tensor_softmax(HalaTensor* a, int32_t axis) {
    if (!a) return NULL;

    /* Forward: softmax along axis */
    /* max for numerical stability */
    hala_array_t* mx = hala_max_reduce(a->data, axis, true);
    hala_array_t* shifted = hala_sub(a->data, mx);
    hala_array_t* ex = hala_exp(shifted);
    hala_array_t* s = hala_sum(ex, axis, true);
    hala_array_t* rd = hala_div(ex, s);

    hala_array_decref(mx);
    hala_array_decref(shifted);
    hala_array_decref(ex);
    hala_array_decref(s);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_SOFTMAX, backward_softmax);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_save_array(fn, r->data);
        fn->int_params[0] = axis;
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  14. GELU: c = 0.5 * x * (1 + tanh(sqrt(2/pi) * (x + 0.044715*x^3)))
 *      backward: uses GELU derivative
 * =================================================================== */

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define GELU_SQRT_2_OVER_PI 0.7978845608028654   /* sqrt(2/pi) */
#define GELU_COEFF          0.044715

static void backward_gelu(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    hala_array_t* x = fn->saved_tensors[0];

    /*
     * GELU'(x) = 0.5*(1+tanh(k*(x+c*x^3)))
     *          + 0.5*x*sech^2(k*(x+c*x^3))*k*(1+3*c*x^2)
     * where k = sqrt(2/pi), c = 0.044715
     */
    hala_array_t* ga = hala_array_empty(x->ndim, x->shape, x->dtype);
    if (!ga) return;

    for (int64_t i = 0; i < x->size; i++) {
        double xi = hala_array_get_f64(x, i);
        double x3 = xi * xi * xi;
        double inner = GELU_SQRT_2_OVER_PI * (xi + GELU_COEFF * x3);
        double th = tanh(inner);
        double sech2 = 1.0 - th * th;
        double d_inner = GELU_SQRT_2_OVER_PI * (1.0 + 3.0 * GELU_COEFF * xi * xi);
        double deriv = 0.5 * (1.0 + th) + 0.5 * xi * sech2 * d_inner;
        double go = hala_array_get_f64(grad_output, i);
        hala_array_set_f64(ga, i, go * deriv);
    }

    hala_tensor_accumulate_grad(a, ga);
    hala_array_decref(ga);
}

HalaTensor* hala_tensor_gelu(HalaTensor* a) {
    if (!a) return NULL;

    /* Forward: 0.5 * x * (1 + tanh(sqrt(2/pi) * (x + 0.044715*x^3))) */
    hala_array_t* rd = hala_array_empty(
        a->data->ndim, a->data->shape, a->data->dtype);
    if (!rd) return NULL;

    for (int64_t i = 0; i < a->data->size; i++) {
        double x = hala_array_get_f64(a->data, i);
        double inner = GELU_SQRT_2_OVER_PI * (x + GELU_COEFF * x * x * x);
        double val = 0.5 * x * (1.0 + tanh(inner));
        hala_array_set_f64(rd, i, val);
    }

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_GELU, backward_gelu);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_save_array(fn, a->data);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  15. EXP: c = exp(a)
 *      backward: grad_a = grad_out * exp(a)
 * =================================================================== */

static void backward_exp(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    /* saved[0] = exp(a) = output */
    hala_array_t* exp_a = fn->saved_tensors[0];
    hala_array_t* ga = hala_mul(grad_output, exp_a);
    hala_tensor_accumulate_grad(a, ga);
    hala_array_decref(ga);
}

HalaTensor* hala_tensor_exp(HalaTensor* a) {
    if (!a) return NULL;
    hala_array_t* rd = hala_exp(a->data);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_EXP, backward_exp);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_save_array(fn, r->data);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  16. LOG: c = log(a)
 *      backward: grad_a = grad_out / a
 * =================================================================== */

static void backward_log(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    hala_array_t* a_data = fn->saved_tensors[0];
    hala_array_t* ga = hala_div(grad_output, a_data);
    hala_tensor_accumulate_grad(a, ga);
    hala_array_decref(ga);
}

HalaTensor* hala_tensor_log(HalaTensor* a) {
    if (!a) return NULL;
    hala_array_t* rd = hala_log(a->data);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_LOG, backward_log);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_save_array(fn, a->data);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  17. SQRT: c = sqrt(a)
 *      backward: grad_a = grad_out / (2 * sqrt(a))
 * =================================================================== */

static void backward_sqrt(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    /* saved[0] = sqrt(a) = output */
    hala_array_t* sq = fn->saved_tensors[0];
    hala_array_t* two_sq = hala_mul_scalar(sq, 2.0);
    hala_array_t* ga = hala_div(grad_output, two_sq);
    hala_tensor_accumulate_grad(a, ga);
    hala_array_decref(two_sq);
    hala_array_decref(ga);
}

HalaTensor* hala_tensor_sqrt(HalaTensor* a) {
    if (!a) return NULL;
    hala_array_t* rd = hala_sqrt(a->data);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_SQRT, backward_sqrt);
        hala_gradfn_add_input(fn, a);
        hala_gradfn_save_array(fn, r->data);
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  18. RESHAPE: c = reshape(a, new_shape)
 *      backward: grad_a = reshape(grad_out, a.shape)
 * =================================================================== */

static void backward_reshape(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    hala_array_t* ga = hala_array_reshape(
        (hala_array_t*)grad_output, fn->saved_ndim, fn->saved_shape);
    if (ga) {
        hala_tensor_accumulate_grad(a, ga);
        hala_array_decref(ga);
    }
}

HalaTensor* hala_tensor_reshape(HalaTensor* a, int32_t ndim,
                                 const int64_t* new_shape)
{
    if (!a) return NULL;
    hala_array_t* rd = hala_array_reshape(a->data, ndim, new_shape);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(HALA_OP_RESHAPE, backward_reshape);
        hala_gradfn_add_input(fn, a);
        /* Save original shape for backward */
        fn->saved_ndim = a->data->ndim;
        memcpy(fn->saved_shape, a->data->shape,
            a->data->ndim * sizeof(int64_t));
        r->grad_fn = fn;
    }
    return r;
}

/* ===================================================================
 *  19. TRANSPOSE: c = transpose(a, axes)
 *      backward: grad_a = transpose(grad_out, inverse_axes)
 * =================================================================== */

static void backward_transpose(HalaGradFn* fn, hala_array_t* grad_output) {
    HalaTensor* a = fn->inputs[0];
    if (!a->requires_grad) return;

    int32_t naxes = fn->saved_naxes;

    if (naxes == 0) {
        /* Default transpose (reverse): just transpose again */
        hala_array_t* ga = hala_array_transpose(
            (hala_array_t*)grad_output, NULL);
        if (ga) {
            hala_tensor_accumulate_grad(a, ga);
            hala_array_decref(ga);
        }
    } else {
        /* Compute inverse permutation */
        int32_t inv_axes[HALA_MAX_NDIM];
        for (int32_t i = 0; i < naxes; i++) {
            inv_axes[fn->saved_axes[i]] = i;
        }
        hala_array_t* ga = hala_array_transpose(
            (hala_array_t*)grad_output, inv_axes);
        if (ga) {
            hala_tensor_accumulate_grad(a, ga);
            hala_array_decref(ga);
        }
    }
}

HalaTensor* hala_tensor_transpose(HalaTensor* a, const int32_t* axes) {
    if (!a) return NULL;
    hala_array_t* rd = hala_array_transpose(a->data, axes);
    if (!rd) return NULL;

    HalaTensor* r = tensor_from_array_legacy(rd, false);
    hala_array_decref(rd);
    if (!r) return NULL;
    r->is_leaf = false;

    if (needs_grad_1(a)) {
        r->requires_grad = true;
        HalaGradFn* fn = hala_gradfn_create(
            HALA_OP_TRANSPOSE, backward_transpose);
        hala_gradfn_add_input(fn, a);
        if (axes) {
            fn->saved_naxes = a->data->ndim;
            memcpy(fn->saved_axes, axes,
                a->data->ndim * sizeof(int32_t));
        } else {
            fn->saved_naxes = 0;
        }
        r->grad_fn = fn;
    }
    return r;
}
