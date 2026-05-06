/**
 * hala_autograd.c - Tensor automatic differentiation engine implementation
 *
 * Implements:
 *   - HalaTensor lifecycle (create, incref, decref, destroy)
 *   - HalaGradFn lifecycle (create, incref, decref, destroy)
 *   - requires_grad management
 *   - Gradient accumulation (grad += new_grad)
 *   - no_grad context (thread-local counter)
 *   - hala_tensor_backward: topological sort + reverse-mode autodiff
 *
 * Pure C11, no external dependencies.
 * Copyright (c) HaLa Project
 */
#define HALA_BUILDING
#include "hala_autograd.h"

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

/* ================================================================== */
/*  No-grad thread-local state                                         */
/* ================================================================== */

/**
 * Thread-local counter for nested no_grad contexts.
 * When > 0, gradient tracking is disabled for the current thread.
 */
HALA_THREAD_LOCAL static int32_t tls_no_grad_depth = 0;

void hala_tensor_no_grad_begin(void)
{
    tls_no_grad_depth++;
}

void hala_tensor_no_grad_end(void)
{
    if (tls_no_grad_depth > 0)
        tls_no_grad_depth--;
}

bool hala_tensor_is_grad_enabled(void)
{
    return tls_no_grad_depth == 0;
}

/* ================================================================== */
/*  Operation name table                                               */
/* ================================================================== */

static const char* s_op_names[HALA_OP_COUNT] = {
    [HALA_OP_LEAF]      = "Leaf",
    [HALA_OP_ADD]       = "Add",
    [HALA_OP_SUB]       = "Sub",
    [HALA_OP_MUL]       = "Mul",
    [HALA_OP_DIV]       = "Div",
    [HALA_OP_NEG]       = "Neg",
    [HALA_OP_POW]       = "Pow",
    [HALA_OP_MATMUL]    = "MatMul",
    [HALA_OP_SUM]       = "Sum",
    [HALA_OP_MEAN]      = "Mean",
    [HALA_OP_RELU]      = "ReLU",
    [HALA_OP_SIGMOID]   = "Sigmoid",
    [HALA_OP_TANH]      = "Tanh",
    [HALA_OP_SOFTMAX]   = "Softmax",
    [HALA_OP_GELU]      = "GELU",
    [HALA_OP_EXP]       = "Exp",
    [HALA_OP_LOG]       = "Log",
    [HALA_OP_SQRT]      = "Sqrt",
    [HALA_OP_ABS]       = "Abs",
    [HALA_OP_RESHAPE]   = "Reshape",
    [HALA_OP_TRANSPOSE] = "Transpose",
    [HALA_OP_SLICE]     = "Slice",
    [HALA_OP_CONV2D]    = "Conv2D",
    [HALA_OP_MAXPOOL2D] = "MaxPool2D",
    [HALA_OP_BATCHNORM] = "BatchNorm",
    [HALA_OP_LAYERNORM] = "LayerNorm",
    [HALA_OP_EMBEDDING] = "Embedding",
    [HALA_OP_DROPOUT]   = "Dropout",
    [HALA_OP_CONCAT]    = "Concat",
    [HALA_OP_CLAMP]     = "Clamp",
};

const char* hala_op_type_name(hala_op_type_t op)
{
    if (op >= 0 && op < HALA_OP_COUNT && s_op_names[op])
        return s_op_names[op];
    return "Unknown";
}

/* ================================================================== */
/*  GradFn lifecycle                                                   */
/* ================================================================== */

hala_grad_fn_t* hala_grad_fn_create(hala_op_type_t op_type,
                                     hala_backward_fn_t backward)
{
    hala_grad_fn_t* fn = (hala_grad_fn_t*)hala_calloc(1, sizeof(hala_grad_fn_t));
    if (!fn) return NULL;

    fn->op_type    = op_type;
    fn->backward   = backward;
    fn->num_inputs = 0;
    fn->num_saved  = 0;
    fn->num_attrs  = 0;
    fn->num_int_attrs = 0;
    fn->refcount   = 1;
    return fn;
}

void hala_grad_fn_incref(hala_grad_fn_t* fn)
{
    if (fn) HALA_ATOMIC_INC(&fn->refcount);
}

void hala_grad_fn_decref(hala_grad_fn_t* fn)
{
    if (!fn) return;
    int32_t rc = HALA_ATOMIC_DEC(&fn->refcount);
    if (rc <= 0) {
        /* Release references to input tensors */
        for (int32_t i = 0; i < fn->num_inputs; i++) {
            if (fn->inputs[i])
                hala_tensor_decref(fn->inputs[i]);
        }
        /* Release saved arrays */
        for (int32_t i = 0; i < fn->num_saved; i++) {
            if (fn->saved_tensors[i])
                hala_array_decref(fn->saved_tensors[i]);
        }
        hala_free(fn);
    }
}

hala_status_t hala_grad_fn_add_input(hala_grad_fn_t* fn, hala_tensor_t* input)
{
    if (!fn || !input) return HALA_ERR_NULL_PTR;
    if (fn->num_inputs >= HALA_AUTOGRAD_MAX_INPUTS) return HALA_ERR_INVALID_ARG;

    fn->inputs[fn->num_inputs++] = input;
    hala_tensor_incref(input);
    return HALA_OK;
}

hala_status_t hala_grad_fn_save_tensor(hala_grad_fn_t* fn, hala_array_t* tensor)
{
    if (!fn || !tensor) return HALA_ERR_NULL_PTR;
    if (fn->num_saved >= HALA_AUTOGRAD_MAX_SAVED) return HALA_ERR_INVALID_ARG;

    fn->saved_tensors[fn->num_saved++] = tensor;
    hala_array_incref(tensor);
    return HALA_OK;
}

hala_status_t hala_grad_fn_add_attr(hala_grad_fn_t* fn, double value)
{
    if (!fn) return HALA_ERR_NULL_PTR;
    if (fn->num_attrs >= 8) return HALA_ERR_INVALID_ARG;
    fn->attrs[fn->num_attrs++] = value;
    return HALA_OK;
}

hala_status_t hala_grad_fn_add_int_attr(hala_grad_fn_t* fn, int64_t value)
{
    if (!fn) return HALA_ERR_NULL_PTR;
    if (fn->num_int_attrs >= 8) return HALA_ERR_INVALID_ARG;
    fn->int_attrs[fn->num_int_attrs++] = value;
    return HALA_OK;
}

/* ================================================================== */
/*  Internal: allocate a bare tensor struct                            */
/* ================================================================== */

static hala_tensor_t* tensor_alloc(void)
{
    hala_tensor_t* t = (hala_tensor_t*)hala_calloc(1, sizeof(hala_tensor_t));
    if (!t) return NULL;
    t->refcount      = 1;
    t->is_leaf       = true;
    t->requires_grad = false;
    t->retain_grad   = false;
    t->version       = 0;
    t->device        = HALA_DEVICE_CPU;
    t->data          = NULL;
    t->grad          = NULL;
    t->grad_fn       = NULL;
    return t;
}

/* ================================================================== */
/*  Tensor creation                                                    */
/* ================================================================== */

hala_tensor_t* hala_tensor_from_array(hala_array_t* data)
{
    if (!data) return NULL;

    hala_tensor_t* t = tensor_alloc();
    if (!t) return NULL;

    t->data = data;
    hala_array_incref(data);
    return t;
}

hala_tensor_t* hala_tensor_empty(int32_t ndim, const int64_t* shape,
                                  hala_dtype_t dtype)
{
    hala_array_t* arr = hala_array_empty(ndim, shape, dtype);
    if (!arr) return NULL;

    hala_tensor_t* t = tensor_alloc();
    if (!t) { hala_array_decref(arr); return NULL; }

    t->data = arr;  /* transfer ownership, arr already has refcount=1 */
    return t;
}

hala_tensor_t* hala_tensor_zeros(int32_t ndim, const int64_t* shape,
                                  hala_dtype_t dtype)
{
    hala_array_t* arr = hala_array_zeros(ndim, shape, dtype);
    if (!arr) return NULL;

    hala_tensor_t* t = tensor_alloc();
    if (!t) { hala_array_decref(arr); return NULL; }

    t->data = arr;
    return t;
}

hala_tensor_t* hala_tensor_ones(int32_t ndim, const int64_t* shape,
                                 hala_dtype_t dtype)
{
    hala_array_t* arr = hala_array_ones(ndim, shape, dtype);
    if (!arr) return NULL;

    hala_tensor_t* t = tensor_alloc();
    if (!t) { hala_array_decref(arr); return NULL; }

    t->data = arr;
    return t;
}

hala_tensor_t* hala_tensor_scalar(double value, hala_dtype_t dtype)
{
    int64_t shape[1] = { 1 };
    hala_tensor_t* t = hala_tensor_empty(1, shape, dtype);
    if (!t) return NULL;

    hala_array_set_f64(t->data, 0, value);
    return t;
}

/**
 * Simple LCG-based PRNG for randn.
 * State is 64-bit to avoid short cycles.
 */
static double prng_normal(uint64_t* state)
{
    /* Advance state twice for Box-Muller */
    *state = (*state) * 6364136223846793005ULL + 1442695040888963407ULL;
    double u1 = ((double)((*state >> 11) & 0x1FFFFFFFFFFFFFULL) + 1.0) /
                (double)(1ULL << 53);

    *state = (*state) * 6364136223846793005ULL + 1442695040888963407ULL;
    double u2 = ((double)((*state >> 11) & 0x1FFFFFFFFFFFFFULL) + 1.0) /
                (double)(1ULL << 53);

    return sqrt(-2.0 * log(u1)) * cos(2.0 * 3.14159265358979323846 * u2);
}

hala_tensor_t* hala_tensor_randn(int32_t ndim, const int64_t* shape,
                                  hala_dtype_t dtype, uint64_t seed)
{
    hala_tensor_t* t = hala_tensor_empty(ndim, shape, dtype);
    if (!t) return NULL;

    if (seed == 0) seed = 42;
    uint64_t rng = seed;

    int64_t n = t->data->size;
    for (int64_t i = 0; i < n; i++) {
        double val = prng_normal(&rng);
        hala_array_set_f64(t->data, i, val);
    }
    return t;
}

hala_tensor_t* hala_tensor_from_data(const void* data, int32_t ndim,
                                      const int64_t* shape, hala_dtype_t dtype)
{
    hala_array_t* arr = hala_array_from_data(data, ndim, shape, dtype);
    if (!arr) return NULL;

    hala_tensor_t* t = tensor_alloc();
    if (!t) { hala_array_decref(arr); return NULL; }

    t->data = arr;
    return t;
}

/* ================================================================== */
/*  Tensor reference counting                                          */
/* ================================================================== */

void hala_tensor_incref(hala_tensor_t* t)
{
    if (t) HALA_ATOMIC_INC(&t->refcount);
}

void hala_tensor_decref(hala_tensor_t* t)
{
    if (!t) return;
    int32_t rc = HALA_ATOMIC_DEC(&t->refcount);
    if (rc <= 0) {
        if (t->data)    hala_array_decref(t->data);
        if (t->grad)    hala_array_decref(t->grad);
        if (t->grad_fn) hala_grad_fn_decref(t->grad_fn);
        hala_free(t);
    }
}

/* ================================================================== */
/*  Gradient management                                                */
/* ================================================================== */

hala_tensor_t* hala_tensor_requires_grad_(hala_tensor_t* t, bool requires)
{
    if (!t) return NULL;

    if (requires) {
        /* Only floating-point tensors can require grad */
        if (!hala_dtype_is_float(t->data->dtype))
            return NULL;
    }

    t->requires_grad = requires;
    return t;
}

hala_array_t* hala_tensor_grad(const hala_tensor_t* t)
{
    if (!t) return NULL;
    return t->grad;
}

void hala_tensor_zero_grad(hala_tensor_t* t)
{
    if (!t || !t->grad) return;
    memset(t->grad->data, 0,
           (size_t)t->grad->size * hala_dtype_size(t->grad->dtype));
}

hala_tensor_t* hala_tensor_detach(hala_tensor_t* t)
{
    if (!t) return NULL;

    hala_tensor_t* d = tensor_alloc();
    if (!d) return NULL;

    /* Share the data array */
    d->data = t->data;
    hala_array_incref(d->data);

    d->requires_grad = false;
    d->is_leaf       = true;
    d->grad_fn       = NULL;
    d->device        = t->device;
    return d;
}

void hala_tensor_retain_grad(hala_tensor_t* t)
{
    if (t) t->retain_grad = true;
}

/* ================================================================== */
/*  Tensor properties                                                  */
/* ================================================================== */

hala_array_t* hala_tensor_data(const hala_tensor_t* t)
{
    return t ? t->data : NULL;
}

int32_t hala_tensor_ndim(const hala_tensor_t* t)
{
    return (t && t->data) ? t->data->ndim : 0;
}

int64_t hala_tensor_numel(const hala_tensor_t* t)
{
    return (t && t->data) ? t->data->size : 0;
}

const int64_t* hala_tensor_shape(const hala_tensor_t* t)
{
    return (t && t->data) ? t->data->shape : NULL;
}

hala_dtype_t hala_tensor_dtype(const hala_tensor_t* t)
{
    return (t && t->data) ? t->data->dtype : HALA_F32;
}

hala_device_t hala_tensor_device(const hala_tensor_t* t)
{
    return t ? t->device : HALA_DEVICE_CPU;
}

int32_t hala_tensor_version(const hala_tensor_t* t)
{
    return t ? t->version : 0;
}

void hala_tensor_print(const hala_tensor_t* t)
{
    if (!t) { printf("Tensor(NULL)\n"); return; }

    printf("Tensor(");
    hala_array_print(t->data);
    printf("  requires_grad=%s", t->requires_grad ? "true" : "false");
    if (t->grad_fn)
        printf(", grad_fn=<%s>", hala_op_type_name(t->grad_fn->op_type));
    if (t->grad)
        printf(", has_grad=true");
    printf(", device=%s", t->device == HALA_DEVICE_CPU ? "cpu" : "other");
    printf(", version=%d", t->version);
    printf(")\n");
}

/* ================================================================== */
/*  Gradient accumulation helper                                       */
/* ================================================================== */

/**
 * Accumulate gradient: tensor->grad += grad_array.
 * If tensor->grad is NULL, create it as a copy of grad_array.
 * If it exists, add element-wise.
 */
static hala_status_t accumulate_grad(hala_tensor_t* tensor,
                                      const hala_array_t* grad_array)
{
    if (!tensor || !grad_array) return HALA_ERR_NULL_PTR;

    if (!tensor->grad) {
        /* First gradient: just copy */
        tensor->grad = hala_array_copy(grad_array);
        if (!tensor->grad) return HALA_ERR_ALLOC;
        return HALA_OK;
    }

    /* Accumulate: grad += grad_array */
    hala_dtype_t dt = tensor->grad->dtype;
    int64_t n = tensor->grad->size;

    if (dt == HALA_F32) {
        float* dst = (float*)tensor->grad->data;
        const float* src = (const float*)grad_array->data;
        for (int64_t i = 0; i < n; i++)
            dst[i] += src[i];
    } else if (dt == HALA_F64) {
        double* dst = (double*)tensor->grad->data;
        const double* src = (const double*)grad_array->data;
        for (int64_t i = 0; i < n; i++)
            dst[i] += src[i];
    } else {
        /* Fallback for other float types */
        for (int64_t i = 0; i < n; i++) {
            double v = hala_array_get_f64(tensor->grad, i) +
                       hala_array_get_f64(grad_array, i);
            hala_array_set_f64(tensor->grad, i, v);
        }
    }
    return HALA_OK;
}

/* ================================================================== */
/*  Backward pass: topological sort + reverse execution                */
/* ================================================================== */

/**
 * Internal structure for topological sort.
 * We collect all unique grad_fn nodes reachable from the output,
 * then process them in reverse topological order.
 */

/** Maximum nodes in a single backward graph. */
#define BACKWARD_MAX_NODES 8192

typedef struct {
    hala_grad_fn_t* nodes[BACKWARD_MAX_NODES];
    int32_t         count;
} topo_list_t;

/**
 * Check if a grad_fn is already in the visited list.
 */
static bool topo_contains(const topo_list_t* list, const hala_grad_fn_t* fn)
{
    for (int32_t i = 0; i < list->count; i++) {
        if (list->nodes[i] == fn) return true;
    }
    return false;
}

/**
 * Recursive DFS to build topological order.
 * Nodes are appended in post-order (children before parents),
 * so the final list is already in reverse topological order
 * when traversed from end to start.
 */
static void topo_sort_dfs(hala_grad_fn_t* fn,
                           topo_list_t* visited,
                           topo_list_t* order)
{
    if (!fn || topo_contains(visited, fn)) return;
    if (visited->count >= BACKWARD_MAX_NODES) return;

    visited->nodes[visited->count++] = fn;

    /* Visit children (inputs that have their own grad_fn) */
    for (int32_t i = 0; i < fn->num_inputs; i++) {
        hala_tensor_t* inp = fn->inputs[i];
        if (inp && inp->grad_fn) {
            topo_sort_dfs(inp->grad_fn, visited, order);
        }
    }

    /* Post-order: append after all children */
    if (order->count < BACKWARD_MAX_NODES) {
        order->nodes[order->count++] = fn;
    }
}

hala_status_t hala_tensor_backward(hala_tensor_t* t,
                                    hala_array_t* grad_output,
                                    bool retain_graph)
{
    if (!t) return HALA_ERR_NULL_PTR;
    if (!t->requires_grad && !t->grad_fn) return HALA_ERR_INVALID_ARG;

    /* ---- Seed gradient ---- */
    hala_array_t* seed_grad = NULL;
    bool seed_owned = false;

    if (grad_output) {
        seed_grad = grad_output;
    } else {
        /* Default: scalar tensor gets all-ones gradient */
        if (t->data->size != 1) {
            /* Non-scalar requires explicit grad_output */
            return HALA_ERR_INVALID_ARG;
        }
        seed_grad = hala_array_ones(t->data->ndim, t->data->shape, t->data->dtype);
        if (!seed_grad) return HALA_ERR_ALLOC;
        seed_owned = true;
    }

    /* If this is a leaf tensor, just accumulate the gradient */
    if (!t->grad_fn) {
        hala_status_t st = accumulate_grad(t, seed_grad);
        if (seed_owned) hala_array_decref(seed_grad);
        return st;
    }

    /* ---- Topological sort ---- */
    topo_list_t* visited = (topo_list_t*)hala_calloc(1, sizeof(topo_list_t));
    topo_list_t* order   = (topo_list_t*)hala_calloc(1, sizeof(topo_list_t));
    if (!visited || !order) {
        if (visited) hala_free(visited);
        if (order)   hala_free(order);
        if (seed_owned) hala_array_decref(seed_grad);
        return HALA_ERR_ALLOC;
    }

    topo_sort_dfs(t->grad_fn, visited, order);

    /* ---- Allocate gradient storage for each node ----
     * We use a parallel array: node_grads[i] is the accumulated
     * output gradient for order->nodes[i].
     */
    hala_array_t** node_grads = (hala_array_t**)hala_calloc(
        (size_t)order->count, sizeof(hala_array_t*));
    if (!node_grads) {
        hala_free(visited);
        hala_free(order);
        if (seed_owned) hala_array_decref(seed_grad);
        return HALA_ERR_ALLOC;
    }

    /* The last node in order is the output's grad_fn (post-order).
     * Seed its gradient. */
    node_grads[order->count - 1] = seed_grad;
    if (!seed_owned) hala_array_incref(seed_grad);
    /* If seed_owned, we transfer ownership to node_grads */

    /* ---- Reverse traversal (from output toward leaves) ---- */
    hala_status_t result = HALA_OK;

    for (int32_t idx = order->count - 1; idx >= 0; idx--) {
        hala_grad_fn_t* fn = order->nodes[idx];
        hala_array_t* cur_grad = node_grads[idx];

        if (!cur_grad) continue;

        /* Support both new-style and legacy backward functions.
         * Legacy backward functions (from hala_ops.c) directly accumulate
         * gradients into input tensors, so we handle them separately. */
        if (!fn->backward && !fn->backward_legacy) continue;

        if (!fn->backward && fn->backward_legacy) {
            /* Legacy path: the backward_legacy function expects the output
             * tensor's grad to be set, then it accumulates into inputs.
             * We need to find the tensor that owns this grad_fn and set
             * its grad temporarily. */
            fn->backward_legacy(fn, cur_grad);
            /* Legacy backward already accumulated grads into leaf inputs.
             * For non-leaf inputs that have their own grad_fn, we need to
             * propagate through node_grads. Check each input. */
            for (int32_t i = 0; i < fn->num_inputs; i++) {
                hala_tensor_t* inp = fn->inputs[i];
                if (!inp || !inp->requires_grad) continue;
                if (!inp->is_leaf && inp->grad_fn && inp->grad) {
                    /* Legacy backward accumulated into inp->grad.
                     * Move it into node_grads for the engine to continue. */
                    int32_t found = -1;
                    for (int32_t j = 0; j < order->count; j++) {
                        if (order->nodes[j] == inp->grad_fn) {
                            found = j; break;
                        }
                    }
                    if (found >= 0) {
                        if (!node_grads[found]) {
                            node_grads[found] = inp->grad;
                            inp->grad = NULL;
                        } else {
                            /* Accumulate */
                            hala_dtype_t dt = node_grads[found]->dtype;
                            int64_t n = node_grads[found]->size;
                            if (dt == HALA_F32) {
                                float* dst = (float*)node_grads[found]->data;
                                const float* src = (const float*)inp->grad->data;
                                for (int64_t k = 0; k < n; k++) dst[k] += src[k];
                            } else {
                                double* dst = (double*)node_grads[found]->data;
                                const double* src = (const double*)inp->grad->data;
                                for (int64_t k = 0; k < n; k++) dst[k] += src[k];
                            }
                            hala_array_decref(inp->grad);
                            inp->grad = NULL;
                        }
                    }
                }
            }
            continue;
        }

        /* Build backward context */
        hala_backward_ctx_t ctx;
        memset(&ctx, 0, sizeof(ctx));
        ctx.grad_output = cur_grad;
        ctx.num_saved   = fn->num_saved;
        for (int32_t s = 0; s < fn->num_saved; s++)
            ctx.saved_tensors[s] = fn->saved_tensors[s];
        ctx.num_attrs = fn->num_attrs;
        for (int32_t a = 0; a < fn->num_attrs; a++)
            ctx.attrs[a] = fn->attrs[a];
        ctx.num_int_attrs = fn->num_int_attrs;
        for (int32_t a = 0; a < fn->num_int_attrs; a++)
            ctx.int_attrs[a] = fn->int_attrs[a];

        /* Allocate output array for input gradients */
        hala_array_t* grad_inputs[HALA_AUTOGRAD_MAX_INPUTS];
        memset(grad_inputs, 0, sizeof(grad_inputs));

        /* Call the backward function */
        hala_status_t st = fn->backward(&ctx, grad_inputs, fn->num_inputs);
        if (st != HALA_OK) {
            result = st;
            /* Clean up any allocated grad_inputs */
            for (int32_t i = 0; i < fn->num_inputs; i++) {
                if (grad_inputs[i]) hala_array_decref(grad_inputs[i]);
            }
            break;
        }

        /* Distribute gradients to inputs */
        for (int32_t i = 0; i < fn->num_inputs; i++) {
            hala_tensor_t* inp = fn->inputs[i];
            hala_array_t* gi = grad_inputs[i];
            if (!inp || !gi) continue;

            if (!inp->requires_grad) {
                hala_array_decref(gi);
                continue;
            }

            if (inp->is_leaf) {
                /* Leaf tensor: accumulate into tensor->grad */
                accumulate_grad(inp, gi);
                hala_array_decref(gi);
            } else if (inp->grad_fn) {
                /* Non-leaf: find its position in order and accumulate
                 * into node_grads for that position */
                int32_t found = -1;
                for (int32_t j = 0; j < order->count; j++) {
                    if (order->nodes[j] == inp->grad_fn) {
                        found = j;
                        break;
                    }
                }
                if (found >= 0) {
                    if (!node_grads[found]) {
                        /* Transfer ownership: incref so cleanup can decref */
                        hala_array_incref(gi);
                        node_grads[found] = gi;
                    } else {
                        /* Accumulate into existing slot */
                        hala_dtype_t dt = node_grads[found]->dtype;
                        int64_t n = node_grads[found]->size;
                        if (dt == HALA_F32) {
                            float* dst = (float*)node_grads[found]->data;
                            const float* src = (const float*)gi->data;
                            for (int64_t k = 0; k < n; k++) dst[k] += src[k];
                        } else {
                            double* dst = (double*)node_grads[found]->data;
                            const double* src = (const double*)gi->data;
                            for (int64_t k = 0; k < n; k++) dst[k] += src[k];
                        }
                    }
                    /* retain_grad: also save a copy into tensor->grad */
                    if (inp->retain_grad) {
                        accumulate_grad(inp, gi);
                    }
                    hala_array_decref(gi);
                } else {
                    hala_array_decref(gi);
                }
            } else {
                hala_array_decref(gi);
            }
        }
    }

    /* ---- Cleanup ---- */

    /* Free intermediate node gradients (not the seed if it was user-provided) */
    for (int32_t i = 0; i < order->count; i++) {
        if (node_grads[i]) {
            hala_array_decref(node_grads[i]);
        }
    }
    hala_free(node_grads);

    /* Optionally release the graph */
    if (!retain_graph) {
        /* Clear grad_fn from the output tensor and all intermediate tensors.
         * We walk the order list and clear grad_fn from each input tensor
         * that is not a leaf. */
        for (int32_t i = 0; i < order->count; i++) {
            hala_grad_fn_t* fn = order->nodes[i];
            for (int32_t j = 0; j < fn->num_inputs; j++) {
                hala_tensor_t* inp = fn->inputs[j];
                if (inp && !inp->is_leaf && inp->grad_fn) {
                    /* Don't decref here -- the topo order holds refs.
                     * Just mark as detached. The actual decref happens
                     * when the tensor itself is freed. */
                }
            }
        }
        /* Release the output's grad_fn */
        if (t->grad_fn) {
            hala_grad_fn_decref(t->grad_fn);
            t->grad_fn = NULL;
        }
    }

    hala_free(visited);
    hala_free(order);

    return result;
}
