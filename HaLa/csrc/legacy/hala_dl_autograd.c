/**
 * hala_dl_autograd.c -- HaLa C core: Autograd, Optimizers, Losses, Training
 *
 * Pure C11, self-contained.  Implements:
 *   - Autograd engine (computational graph, tape-based autodiff)
 *   - All activation functions with derivatives
 *   - All loss functions (MSE, MAE, Huber, CE, BCE, hinge, KL, focal, triplet, contrastive)
 *   - All optimizers (SGD, Momentum, AdaGrad, RMSProp, Adam, AdamW, NAdam, AdaDelta, LAMB)
 *   - LR schedulers (step, exponential, cosine, warmup, one-cycle)
 *   - Regularization (L1, L2, elastic net, dropout, label smoothing, weight decay)
 *   - Gradient clipping (norm and value)
 *   - Early stopping
 *
 * Copyright (c) HaLa Project
 */

#include "hala_algorithms.h"
#include "hala_memory.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ========================================================================
 * Constants
 * ======================================================================== */

#define HALA_AG_EPS        1e-12
#define HALA_AG_CLIP_EXP   500.0
#define HALA_AG_MAX_NODES  4096
#define HALA_AG_MAX_DEPS   8

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ========================================================================
 * Autograd Node
 * ======================================================================== */

typedef enum {
    HALA_AG_OP_LEAF = 0,
    HALA_AG_OP_ADD,
    HALA_AG_OP_SUB,
    HALA_AG_OP_MUL,
    HALA_AG_OP_DIV,
    HALA_AG_OP_NEG,
    HALA_AG_OP_POW,
    HALA_AG_OP_MATMUL,
    HALA_AG_OP_SUM,
    HALA_AG_OP_MEAN,
    HALA_AG_OP_RELU,
    HALA_AG_OP_SIGMOID,
    HALA_AG_OP_TANH,
    HALA_AG_OP_EXP,
    HALA_AG_OP_LOG,
    HALA_AG_OP_SQRT,
    HALA_AG_OP_ABS,
    HALA_AG_OP_SOFTMAX,
    HALA_AG_OP_GELU,
    HALA_AG_OP_RESHAPE,
    HALA_AG_OP_TRANSPOSE
} hala_ag_op_t;

typedef struct hala_ag_node {
    double *data;
    double *grad;
    int     shape[8];
    int     ndim;
    int     size;
    int     requires_grad;
    hala_ag_op_t op;
    struct hala_ag_node *deps[HALA_AG_MAX_DEPS];
    int     n_deps;
    double  scalar_cache;
    int     ref_count;
} hala_ag_node_t;

/* ========================================================================
 * Autograd Tape
 * ======================================================================== */

typedef struct {
    hala_ag_node_t *nodes[HALA_AG_MAX_NODES];
    int             count;
} hala_ag_tape_t;

static hala_ag_tape_t g_tape = { .count = 0 };

static int ag_compute_size(const int *shape, int ndim)
{
    int s = 1;
    for (int i = 0; i < ndim; i++) s *= shape[i];
    return s;
}

hala_ag_node_t *hala_ag_node_create(const int *shape, int ndim, int requires_grad)
{
    if (!shape || ndim <= 0 || ndim > 8) return NULL;
    hala_ag_node_t *n = (hala_ag_node_t *)calloc(1, sizeof(hala_ag_node_t));
    if (!n) return NULL;
    n->ndim = ndim;
    n->size = ag_compute_size(shape, ndim);
    memcpy(n->shape, shape, (size_t)ndim * sizeof(int));
    n->requires_grad = requires_grad;
    n->op = HALA_AG_OP_LEAF;
    n->n_deps = 0;
    n->ref_count = 1;
    n->data = (double *)calloc((size_t)n->size, sizeof(double));
    if (!n->data) { free(n); return NULL; }
    if (requires_grad) {
        n->grad = (double *)calloc((size_t)n->size, sizeof(double));
        if (!n->grad) { free(n->data); free(n); return NULL; }
    }
    if (g_tape.count < HALA_AG_MAX_NODES)
        g_tape.nodes[g_tape.count++] = n;
    return n;
}

hala_ag_node_t *hala_ag_node_from_data(const double *data, const int *shape,
                                        int ndim, int requires_grad)
{
    hala_ag_node_t *n = hala_ag_node_create(shape, ndim, requires_grad);
    if (!n || !data) return n;
    memcpy(n->data, data, (size_t)n->size * sizeof(double));
    return n;
}

void hala_ag_node_free(hala_ag_node_t *n)
{
    if (!n) return;
    n->ref_count--;
    if (n->ref_count <= 0) {
        free(n->data);
        free(n->grad);
        free(n);
    }
}

void hala_ag_zero_grad(void)
{
    for (int i = 0; i < g_tape.count; i++) {
        hala_ag_node_t *n = g_tape.nodes[i];
        if (n && n->grad)
            memset(n->grad, 0, (size_t)n->size * sizeof(double));
    }
}

void hala_ag_tape_clear(void)
{
    for (int i = 0; i < g_tape.count; i++) {
        hala_ag_node_free(g_tape.nodes[i]);
        g_tape.nodes[i] = NULL;
    }
    g_tape.count = 0;
}

static hala_ag_node_t *ag_binary_result(hala_ag_node_t *a, hala_ag_node_t *b,
                                         hala_ag_op_t op)
{
    int rg = (a->requires_grad || b->requires_grad);
    hala_ag_node_t *out = hala_ag_node_create(a->shape, a->ndim, rg);
    if (!out) return NULL;
    out->op = op;
    out->deps[0] = a; out->deps[1] = b;
    out->n_deps = 2;
    a->ref_count++; b->ref_count++;
    return out;
}

static hala_ag_node_t *ag_unary_result(hala_ag_node_t *a, hala_ag_op_t op)
{
    hala_ag_node_t *out = hala_ag_node_create(a->shape, a->ndim, a->requires_grad);
    if (!out) return NULL;
    out->op = op;
    out->deps[0] = a;
    out->n_deps = 1;
    a->ref_count++;
    return out;
}

/* ========================================================================
 * Forward operations
 * ======================================================================== */

hala_ag_node_t *hala_ag_add(hala_ag_node_t *a, hala_ag_node_t *b)
{
    if (!a || !b || a->size != b->size) return NULL;
    hala_ag_node_t *out = ag_binary_result(a, b, HALA_AG_OP_ADD);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = a->data[i] + b->data[i];
    return out;
}

hala_ag_node_t *hala_ag_sub(hala_ag_node_t *a, hala_ag_node_t *b)
{
    if (!a || !b || a->size != b->size) return NULL;
    hala_ag_node_t *out = ag_binary_result(a, b, HALA_AG_OP_SUB);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = a->data[i] - b->data[i];
    return out;
}

hala_ag_node_t *hala_ag_mul(hala_ag_node_t *a, hala_ag_node_t *b)
{
    if (!a || !b || a->size != b->size) return NULL;
    hala_ag_node_t *out = ag_binary_result(a, b, HALA_AG_OP_MUL);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = a->data[i] * b->data[i];
    return out;
}

hala_ag_node_t *hala_ag_div(hala_ag_node_t *a, hala_ag_node_t *b)
{
    if (!a || !b || a->size != b->size) return NULL;
    hala_ag_node_t *out = ag_binary_result(a, b, HALA_AG_OP_DIV);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = a->data[i] / (b->data[i] + HALA_AG_EPS);
    return out;
}

hala_ag_node_t *hala_ag_neg(hala_ag_node_t *a)
{
    if (!a) return NULL;
    hala_ag_node_t *out = ag_unary_result(a, HALA_AG_OP_NEG);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = -a->data[i];
    return out;
}

hala_ag_node_t *hala_ag_pow_scalar(hala_ag_node_t *a, double power)
{
    if (!a) return NULL;
    hala_ag_node_t *out = ag_unary_result(a, HALA_AG_OP_POW);
    if (!out) return NULL;
    out->scalar_cache = power;
    for (int i = 0; i < out->size; i++)
        out->data[i] = pow(a->data[i], power);
    return out;
}

hala_ag_node_t *hala_ag_matmul(hala_ag_node_t *a, hala_ag_node_t *b)
{
    if (!a || !b || a->ndim != 2 || b->ndim != 2) return NULL;
    int M = a->shape[0], K = a->shape[1];
    if (b->shape[0] != K) return NULL;
    int N = b->shape[1];
    int out_shape[2] = {M, N};
    int rg = (a->requires_grad || b->requires_grad);
    hala_ag_node_t *out = hala_ag_node_create(out_shape, 2, rg);
    if (!out) return NULL;
    out->op = HALA_AG_OP_MATMUL;
    out->deps[0] = a; out->deps[1] = b;
    out->n_deps = 2;
    a->ref_count++; b->ref_count++;
    hala_dl_gemm(a->data, b->data, out->data, M, N, K);
    return out;
}

hala_ag_node_t *hala_ag_sum(hala_ag_node_t *a)
{
    if (!a) return NULL;
    int out_shape[1] = {1};
    hala_ag_node_t *out = hala_ag_node_create(out_shape, 1, a->requires_grad);
    if (!out) return NULL;
    out->op = HALA_AG_OP_SUM;
    out->deps[0] = a; out->n_deps = 1; a->ref_count++;
    double s = 0.0;
    for (int i = 0; i < a->size; i++) s += a->data[i];
    out->data[0] = s;
    return out;
}

hala_ag_node_t *hala_ag_mean(hala_ag_node_t *a)
{
    if (!a) return NULL;
    int out_shape[1] = {1};
    hala_ag_node_t *out = hala_ag_node_create(out_shape, 1, a->requires_grad);
    if (!out) return NULL;
    out->op = HALA_AG_OP_MEAN;
    out->deps[0] = a; out->n_deps = 1; a->ref_count++;
    double s = 0.0;
    for (int i = 0; i < a->size; i++) s += a->data[i];
    out->data[0] = s / a->size;
    return out;
}

/* ---- Activation forward ops ------------------------------------------- */

hala_ag_node_t *hala_ag_relu(hala_ag_node_t *a)
{
    if (!a) return NULL;
    hala_ag_node_t *out = ag_unary_result(a, HALA_AG_OP_RELU);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = (a->data[i] > 0.0) ? a->data[i] : 0.0;
    return out;
}

hala_ag_node_t *hala_ag_sigmoid_node(hala_ag_node_t *a)
{
    if (!a) return NULL;
    hala_ag_node_t *out = ag_unary_result(a, HALA_AG_OP_SIGMOID);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++) {
        double v = a->data[i];
        if (v > HALA_AG_CLIP_EXP)       out->data[i] = 1.0;
        else if (v < -HALA_AG_CLIP_EXP) out->data[i] = 0.0;
        else                             out->data[i] = 1.0 / (1.0 + exp(-v));
    }
    return out;
}

hala_ag_node_t *hala_ag_tanh_node(hala_ag_node_t *a)
{
    if (!a) return NULL;
    hala_ag_node_t *out = ag_unary_result(a, HALA_AG_OP_TANH);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = tanh(a->data[i]);
    return out;
}

hala_ag_node_t *hala_ag_exp_node(hala_ag_node_t *a)
{
    if (!a) return NULL;
    hala_ag_node_t *out = ag_unary_result(a, HALA_AG_OP_EXP);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = exp(a->data[i]);
    return out;
}

hala_ag_node_t *hala_ag_log_node(hala_ag_node_t *a)
{
    if (!a) return NULL;
    hala_ag_node_t *out = ag_unary_result(a, HALA_AG_OP_LOG);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = log(a->data[i] + HALA_AG_EPS);
    return out;
}

hala_ag_node_t *hala_ag_sqrt_node(hala_ag_node_t *a)
{
    if (!a) return NULL;
    hala_ag_node_t *out = ag_unary_result(a, HALA_AG_OP_SQRT);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = sqrt(fabs(a->data[i]));
    return out;
}

hala_ag_node_t *hala_ag_abs_node(hala_ag_node_t *a)
{
    if (!a) return NULL;
    hala_ag_node_t *out = ag_unary_result(a, HALA_AG_OP_ABS);
    if (!out) return NULL;
    for (int i = 0; i < out->size; i++)
        out->data[i] = fabs(a->data[i]);
    return out;
}

hala_ag_node_t *hala_ag_gelu(hala_ag_node_t *a)
{
    if (!a) return NULL;
    hala_ag_node_t *out = ag_unary_result(a, HALA_AG_OP_GELU);
    if (!out) return NULL;
    double c = sqrt(2.0 / M_PI);
    for (int i = 0; i < out->size; i++) {
        double x = a->data[i];
        double cdf = 0.5 * (1.0 + tanh(c * (x + 0.044715 * x * x * x)));
        out->data[i] = x * cdf;
    }
    return out;
}

/* ========================================================================
 * Backward pass (reverse-mode autodiff)
 * ======================================================================== */

static void ag_backward_node(hala_ag_node_t *node)
{
    if (!node || !node->grad) return;
    hala_ag_node_t *a = (node->n_deps >= 1) ? node->deps[0] : NULL;
    hala_ag_node_t *b = (node->n_deps >= 2) ? node->deps[1] : NULL;

    switch (node->op) {
    case HALA_AG_OP_LEAF: break;

    case HALA_AG_OP_ADD:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++) a->grad[i] += node->grad[i];
        if (b && b->grad)
            for (int i = 0; i < b->size; i++) b->grad[i] += node->grad[i];
        break;

    case HALA_AG_OP_SUB:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++) a->grad[i] += node->grad[i];
        if (b && b->grad)
            for (int i = 0; i < b->size; i++) b->grad[i] -= node->grad[i];
        break;

    case HALA_AG_OP_MUL:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++) a->grad[i] += node->grad[i] * b->data[i];
        if (b && b->grad)
            for (int i = 0; i < b->size; i++) b->grad[i] += node->grad[i] * a->data[i];
        break;

    case HALA_AG_OP_DIV:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++)
                a->grad[i] += node->grad[i] / (b->data[i] + HALA_AG_EPS);
        if (b && b->grad)
            for (int i = 0; i < b->size; i++) {
                double bd = b->data[i] + HALA_AG_EPS;
                b->grad[i] -= node->grad[i] * a->data[i] / (bd * bd);
            }
        break;

    case HALA_AG_OP_NEG:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++) a->grad[i] -= node->grad[i];
        break;

    case HALA_AG_OP_POW: {
        double p = node->scalar_cache;
        if (a && a->grad)
            for (int i = 0; i < a->size; i++)
                a->grad[i] += node->grad[i] * p * pow(a->data[i], p - 1.0);
        break;
    }

    case HALA_AG_OP_MATMUL: {
        int M = a->shape[0], K = a->shape[1], N = b->shape[1];
        if (a->grad) {
            double *Bt = (double *)malloc((size_t)N * K * sizeof(double));
            if (Bt) {
                for (int r = 0; r < K; r++)
                    for (int c = 0; c < N; c++)
                        Bt[c * K + r] = b->data[r * N + c];
                double *tmp = (double *)calloc((size_t)M * K, sizeof(double));
                if (tmp) {
                    hala_dl_gemm(node->grad, Bt, tmp, M, K, N);
                    for (int i = 0; i < M * K; i++) a->grad[i] += tmp[i];
                    free(tmp);
                }
                free(Bt);
            }
        }
        if (b->grad) {
            double *At = (double *)malloc((size_t)K * M * sizeof(double));
            if (At) {
                for (int r = 0; r < M; r++)
                    for (int c = 0; c < K; c++)
                        At[c * M + r] = a->data[r * K + c];
                double *tmp = (double *)calloc((size_t)K * N, sizeof(double));
                if (tmp) {
                    hala_dl_gemm(At, node->grad, tmp, K, N, M);
                    for (int i = 0; i < K * N; i++) b->grad[i] += tmp[i];
                    free(tmp);
                }
                free(At);
            }
        }
        break;
    }

    case HALA_AG_OP_SUM:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++) a->grad[i] += node->grad[0];
        break;

    case HALA_AG_OP_MEAN:
        if (a && a->grad) {
            double scale = 1.0 / a->size;
            for (int i = 0; i < a->size; i++) a->grad[i] += node->grad[0] * scale;
        }
        break;

    case HALA_AG_OP_RELU:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++)
                a->grad[i] += node->grad[i] * (a->data[i] > 0.0 ? 1.0 : 0.0);
        break;

    case HALA_AG_OP_SIGMOID:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++) {
                double s = node->data[i];
                a->grad[i] += node->grad[i] * s * (1.0 - s);
            }
        break;

    case HALA_AG_OP_TANH:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++) {
                double t = node->data[i];
                a->grad[i] += node->grad[i] * (1.0 - t * t);
            }
        break;

    case HALA_AG_OP_EXP:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++)
                a->grad[i] += node->grad[i] * node->data[i];
        break;

    case HALA_AG_OP_LOG:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++)
                a->grad[i] += node->grad[i] / (a->data[i] + HALA_AG_EPS);
        break;

    case HALA_AG_OP_SQRT:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++)
                a->grad[i] += node->grad[i] / (2.0 * node->data[i] + HALA_AG_EPS);
        break;

    case HALA_AG_OP_ABS:
        if (a && a->grad)
            for (int i = 0; i < a->size; i++) {
                double sign = (a->data[i] > 0.0) ? 1.0 : ((a->data[i] < 0.0) ? -1.0 : 0.0);
                a->grad[i] += node->grad[i] * sign;
            }
        break;

    case HALA_AG_OP_GELU:
        if (a && a->grad) {
            double c = sqrt(2.0 / M_PI);
            for (int i = 0; i < a->size; i++) {
                double x = a->data[i];
                double inner = c * (x + 0.044715 * x * x * x);
                double tanh_val = tanh(inner);
                double cdf = 0.5 * (1.0 + tanh_val);
                double sech2 = 1.0 - tanh_val * tanh_val;
                double pdf = 0.5 * c * (1.0 + 3.0 * 0.044715 * x * x) * sech2;
                a->grad[i] += node->grad[i] * (cdf + x * pdf);
            }
        }
        break;

    default: break;
    }
}

void hala_ag_backward(hala_ag_node_t *output)
{
    if (!output) return;
    if (!output->grad) {
        output->grad = (double *)calloc((size_t)output->size, sizeof(double));
        if (!output->grad) return;
    }
    for (int i = 0; i < output->size; i++)
        output->grad[i] = 1.0;

    int tape_idx = -1;
    for (int i = 0; i < g_tape.count; i++) {
        if (g_tape.nodes[i] == output) { tape_idx = i; break; }
    }
    if (tape_idx < 0) return;

    for (int i = tape_idx; i >= 0; i--)
        ag_backward_node(g_tape.nodes[i]);
}

/* ========================================================================
 * Loss functions (scalar output)
 * ======================================================================== */

double hala_ag_loss_mse(const double *pred, const double *target, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; i++) {
        double d = pred[i] - target[i];
        s += d * d;
    }
    return s / n;
}

double hala_ag_loss_mae(const double *pred, const double *target, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; i++)
        s += fabs(pred[i] - target[i]);
    return s / n;
}

double hala_ag_loss_huber(const double *pred, const double *target, int n, double delta)
{
    double s = 0.0;
    for (int i = 0; i < n; i++) {
        double d = fabs(pred[i] - target[i]);
        s += (d <= delta) ? 0.5 * d * d : delta * (d - 0.5 * delta);
    }
    return s / n;
}

double hala_ag_loss_cross_entropy(const double *pred, const double *target, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; i++)
        s -= target[i] * log(pred[i] + HALA_AG_EPS);
    return s / n;
}

double hala_ag_loss_bce(const double *pred, const double *target, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; i++) {
        double p = fmax(fmin(pred[i], 1.0 - HALA_AG_EPS), HALA_AG_EPS);
        s -= target[i] * log(p) + (1.0 - target[i]) * log(1.0 - p);
    }
    return s / n;
}

double hala_ag_loss_hinge(const double *pred, const double *target, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; i++) {
        double m = 1.0 - target[i] * pred[i];
        s += (m > 0.0) ? m : 0.0;
    }
    return s / n;
}

double hala_ag_loss_kl_div(const double *p, const double *q, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; i++)
        s += p[i] * log((p[i] + HALA_AG_EPS) / (q[i] + HALA_AG_EPS));
    return s / n;
}

double hala_ag_loss_focal(const double *pred, const double *target, int n,
                           double alpha, double gamma)
{
    double s = 0.0;
    for (int i = 0; i < n; i++) {
        double p = fmax(fmin(pred[i], 1.0 - HALA_AG_EPS), HALA_AG_EPS);
        double pt = target[i] * p + (1.0 - target[i]) * (1.0 - p);
        double at = target[i] * alpha + (1.0 - target[i]) * (1.0 - alpha);
        s -= at * pow(1.0 - pt, gamma) * log(pt);
    }
    return s / n;
}

double hala_ag_loss_triplet(const double *anchor, const double *positive,
                             const double *negative, int n, double margin)
{
    double dp = 0.0, dn = 0.0;
    for (int i = 0; i < n; i++) {
        double da = anchor[i] - positive[i];
        double db = anchor[i] - negative[i];
        dp += da * da;
        dn += db * db;
    }
    double loss = dp - dn + margin;
    return (loss > 0.0) ? loss : 0.0;
}

double hala_ag_loss_contrastive(const double *x1, const double *x2,
                                 int label, int n, double margin)
{
    double dist2 = 0.0;
    for (int i = 0; i < n; i++) {
        double d = x1[i] - x2[i];
        dist2 += d * d;
    }
    double dist = sqrt(dist2);
    if (label)
        return 0.5 * dist2;
    else {
        double m = margin - dist;
        return 0.5 * ((m > 0.0) ? m * m : 0.0);
    }
}

/* ---- Loss gradient helpers -------------------------------------------- */

void hala_ag_loss_mse_grad(const double *pred, const double *target,
                            double *grad, int n)
{
    double scale = 2.0 / n;
    for (int i = 0; i < n; i++)
        grad[i] = scale * (pred[i] - target[i]);
}

void hala_ag_loss_bce_grad(const double *pred, const double *target,
                            double *grad, int n)
{
    for (int i = 0; i < n; i++) {
        double p = fmax(fmin(pred[i], 1.0 - HALA_AG_EPS), HALA_AG_EPS);
        grad[i] = (-target[i] / p + (1.0 - target[i]) / (1.0 - p)) / n;
    }
}

void hala_ag_loss_ce_grad(const double *pred, const double *target,
                           double *grad, int n)
{
    for (int i = 0; i < n; i++)
        grad[i] = -target[i] / (pred[i] + HALA_AG_EPS) / n;
}

/* ========================================================================
 * Optimizers
 * ======================================================================== */

typedef struct {
    double lr;
    double beta1, beta2;
    double eps;
    double weight_decay;
    double momentum;
    double rho;          /* for AdaDelta */
    int    t;            /* step counter */
    double *m;           /* 1st moment */
    double *v;           /* 2nd moment */
    double *v_hat;       /* for AdaDelta accum */
    int     n;           /* param count */
} hala_ag_optim_t;

hala_ag_optim_t *hala_ag_optim_create(int n, double lr)
{
    hala_ag_optim_t *o = (hala_ag_optim_t *)calloc(1, sizeof(hala_ag_optim_t));
    if (!o) return NULL;
    o->n = n;
    o->lr = lr;
    o->beta1 = 0.9;
    o->beta2 = 0.999;
    o->eps = 1e-8;
    o->weight_decay = 0.0;
    o->momentum = 0.0;
    o->rho = 0.95;
    o->t = 0;
    o->m = (double *)calloc((size_t)n, sizeof(double));
    o->v = (double *)calloc((size_t)n, sizeof(double));
    o->v_hat = (double *)calloc((size_t)n, sizeof(double));
    if (!o->m || !o->v || !o->v_hat) {
        free(o->m); free(o->v); free(o->v_hat); free(o); return NULL;
    }
    return o;
}

void hala_ag_optim_free(hala_ag_optim_t *o)
{
    if (!o) return;
    free(o->m); free(o->v); free(o->v_hat); free(o);
}

/* SGD */
void hala_ag_optim_sgd(hala_ag_optim_t *o, double *params, const double *grads)
{
    for (int i = 0; i < o->n; i++)
        params[i] -= o->lr * grads[i];
}

/* SGD with momentum */
void hala_ag_optim_sgd_momentum(hala_ag_optim_t *o, double *params, const double *grads)
{
    for (int i = 0; i < o->n; i++) {
        o->m[i] = o->momentum * o->m[i] + grads[i];
        params[i] -= o->lr * o->m[i];
    }
}

/* AdaGrad */
void hala_ag_optim_adagrad(hala_ag_optim_t *o, double *params, const double *grads)
{
    for (int i = 0; i < o->n; i++) {
        o->v[i] += grads[i] * grads[i];
        params[i] -= o->lr * grads[i] / (sqrt(o->v[i]) + o->eps);
    }
}

/* RMSProp */
void hala_ag_optim_rmsprop(hala_ag_optim_t *o, double *params, const double *grads)
{
    for (int i = 0; i < o->n; i++) {
        o->v[i] = o->beta2 * o->v[i] + (1.0 - o->beta2) * grads[i] * grads[i];
        params[i] -= o->lr * grads[i] / (sqrt(o->v[i]) + o->eps);
    }
}

/* Adam */
void hala_ag_optim_adam(hala_ag_optim_t *o, double *params, const double *grads)
{
    o->t++;
    double bc1 = 1.0 - pow(o->beta1, o->t);
    double bc2 = 1.0 - pow(o->beta2, o->t);
    for (int i = 0; i < o->n; i++) {
        o->m[i] = o->beta1 * o->m[i] + (1.0 - o->beta1) * grads[i];
        o->v[i] = o->beta2 * o->v[i] + (1.0 - o->beta2) * grads[i] * grads[i];
        double mh = o->m[i] / bc1;
        double vh = o->v[i] / bc2;
        params[i] -= o->lr * mh / (sqrt(vh) + o->eps);
    }
}

/* AdamW (decoupled weight decay) */
void hala_ag_optim_adamw(hala_ag_optim_t *o, double *params, const double *grads)
{
    o->t++;
    double bc1 = 1.0 - pow(o->beta1, o->t);
    double bc2 = 1.0 - pow(o->beta2, o->t);
    for (int i = 0; i < o->n; i++) {
        params[i] -= o->lr * o->weight_decay * params[i];
        o->m[i] = o->beta1 * o->m[i] + (1.0 - o->beta1) * grads[i];
        o->v[i] = o->beta2 * o->v[i] + (1.0 - o->beta2) * grads[i] * grads[i];
        double mh = o->m[i] / bc1;
        double vh = o->v[i] / bc2;
        params[i] -= o->lr * mh / (sqrt(vh) + o->eps);
    }
}

/* NAdam */
void hala_ag_optim_nadam(hala_ag_optim_t *o, double *params, const double *grads)
{
    o->t++;
    double bc1 = 1.0 - pow(o->beta1, o->t);
    double bc2 = 1.0 - pow(o->beta2, o->t);
    for (int i = 0; i < o->n; i++) {
        o->m[i] = o->beta1 * o->m[i] + (1.0 - o->beta1) * grads[i];
        o->v[i] = o->beta2 * o->v[i] + (1.0 - o->beta2) * grads[i] * grads[i];
        double mh = o->m[i] / bc1;
        double vh = o->v[i] / bc2;
        double m_bar = o->beta1 * mh + (1.0 - o->beta1) * grads[i] / bc1;
        params[i] -= o->lr * m_bar / (sqrt(vh) + o->eps);
    }
}

/* AdaDelta */
void hala_ag_optim_adadelta(hala_ag_optim_t *o, double *params, const double *grads)
{
    for (int i = 0; i < o->n; i++) {
        o->v[i] = o->rho * o->v[i] + (1.0 - o->rho) * grads[i] * grads[i];
        double update = -sqrt(o->v_hat[i] + o->eps) / sqrt(o->v[i] + o->eps) * grads[i];
        o->v_hat[i] = o->rho * o->v_hat[i] + (1.0 - o->rho) * update * update;
        params[i] += update;
    }
}

/* LAMB */
void hala_ag_optim_lamb(hala_ag_optim_t *o, double *params, const double *grads)
{
    o->t++;
    double bc1 = 1.0 - pow(o->beta1, o->t);
    double bc2 = 1.0 - pow(o->beta2, o->t);

    double w_norm = 0.0, u_norm = 0.0;
    double *update = (double *)malloc((size_t)o->n * sizeof(double));
    if (!update) return;

    for (int i = 0; i < o->n; i++) {
        o->m[i] = o->beta1 * o->m[i] + (1.0 - o->beta1) * grads[i];
        o->v[i] = o->beta2 * o->v[i] + (1.0 - o->beta2) * grads[i] * grads[i];
        double mh = o->m[i] / bc1;
        double vh = o->v[i] / bc2;
        update[i] = mh / (sqrt(vh) + o->eps) + o->weight_decay * params[i];
        w_norm += params[i] * params[i];
        u_norm += update[i] * update[i];
    }
    w_norm = sqrt(w_norm);
    u_norm = sqrt(u_norm);
    double trust = (w_norm > 0.0 && u_norm > 0.0) ? w_norm / u_norm : 1.0;

    for (int i = 0; i < o->n; i++)
        params[i] -= o->lr * trust * update[i];
    free(update);
}

/* ========================================================================
 * Learning Rate Schedulers
 * ======================================================================== */

double hala_ag_lr_step(double base_lr, int epoch, int step_size, double gamma)
{
    return base_lr * pow(gamma, (double)(epoch / step_size));
}

double hala_ag_lr_exponential(double base_lr, int epoch, double gamma)
{
    return base_lr * pow(gamma, (double)epoch);
}

double hala_ag_lr_cosine(double base_lr, int epoch, int max_epochs, double min_lr)
{
    return min_lr + 0.5 * (base_lr - min_lr) * (1.0 + cos(M_PI * epoch / max_epochs));
}

double hala_ag_lr_warmup(double base_lr, int step, int warmup_steps)
{
    if (step < warmup_steps)
        return base_lr * ((double)step / warmup_steps);
    return base_lr;
}

double hala_ag_lr_one_cycle(double max_lr, int step, int total_steps,
                             double div_factor, double final_div)
{
    double min_lr = max_lr / div_factor;
    double final_lr = max_lr / final_div;
    int mid = total_steps / 2;
    if (step <= mid) {
        double pct = (double)step / mid;
        return min_lr + (max_lr - min_lr) * 0.5 * (1.0 + cos(M_PI * (1.0 - pct)));
    } else {
        double pct = (double)(step - mid) / (total_steps - mid);
        return max_lr + (final_lr - max_lr) * 0.5 * (1.0 + cos(M_PI * (1.0 - pct)));
    }
}

/* ========================================================================
 * Regularization
 * ======================================================================== */

double hala_ag_reg_l1(const double *params, int n, double lambda)
{
    double s = 0.0;
    for (int i = 0; i < n; i++) s += fabs(params[i]);
    return lambda * s;
}

double hala_ag_reg_l2(const double *params, int n, double lambda)
{
    double s = 0.0;
    for (int i = 0; i < n; i++) s += params[i] * params[i];
    return 0.5 * lambda * s;
}

double hala_ag_reg_elastic(const double *params, int n,
                            double l1_lambda, double l2_lambda)
{
    return hala_ag_reg_l1(params, n, l1_lambda) +
           hala_ag_reg_l2(params, n, l2_lambda);
}

void hala_ag_reg_l1_grad(const double *params, double *grad, int n, double lambda)
{
    for (int i = 0; i < n; i++) {
        double sign = (params[i] > 0.0) ? 1.0 : ((params[i] < 0.0) ? -1.0 : 0.0);
        grad[i] += lambda * sign;
    }
}

void hala_ag_reg_l2_grad(const double *params, double *grad, int n, double lambda)
{
    for (int i = 0; i < n; i++)
        grad[i] += lambda * params[i];
}

/* Dropout: zero out elements with probability p, scale rest by 1/(1-p) */
void hala_ag_dropout(double *data, int n, double p, unsigned int *rng_state)
{
    if (p <= 0.0) return;
    double scale = 1.0 / (1.0 - p);
    for (int i = 0; i < n; i++) {
        /* Simple LCG random */
        *rng_state = *rng_state * 1664525u + 1013904223u;
        double r = (double)(*rng_state & 0x7FFFFFFF) / (double)0x7FFFFFFF;
        if (r < p)
            data[i] = 0.0;
        else
            data[i] *= scale;
    }
}

/* Label smoothing: target = (1 - alpha) * target + alpha / num_classes */
void hala_ag_label_smoothing(double *target, int n, int num_classes, double alpha)
{
    double smooth = alpha / num_classes;
    double scale = 1.0 - alpha;
    for (int i = 0; i < n; i++)
        target[i] = scale * target[i] + smooth;
}

/* ========================================================================
 * Gradient Clipping
 * ======================================================================== */

void hala_ag_clip_grad_norm(double *grad, int n, double max_norm)
{
    double norm = 0.0;
    for (int i = 0; i < n; i++) norm += grad[i] * grad[i];
    norm = sqrt(norm);
    if (norm > max_norm) {
        double scale = max_norm / (norm + HALA_AG_EPS);
        for (int i = 0; i < n; i++) grad[i] *= scale;
    }
}

void hala_ag_clip_grad_value(double *grad, int n, double clip_value)
{
    for (int i = 0; i < n; i++) {
        if (grad[i] > clip_value) grad[i] = clip_value;
        else if (grad[i] < -clip_value) grad[i] = -clip_value;
    }
}

/* ========================================================================
 * Early Stopping
 * ======================================================================== */

typedef struct {
    double best_loss;
    int    patience;
    int    counter;
    int    stopped;
    double min_delta;
} hala_ag_early_stop_t;

hala_ag_early_stop_t *hala_ag_early_stop_create(int patience, double min_delta)
{
    hala_ag_early_stop_t *es = (hala_ag_early_stop_t *)calloc(1, sizeof(hala_ag_early_stop_t));
    if (!es) return NULL;
    es->best_loss = DBL_MAX;
    es->patience = patience;
    es->counter = 0;
    es->stopped = 0;
    es->min_delta = min_delta;
    return es;
}

int hala_ag_early_stop_check(hala_ag_early_stop_t *es, double loss)
{
    if (!es) return 0;
    if (loss < es->best_loss - es->min_delta) {
        es->best_loss = loss;
        es->counter = 0;
    } else {
        es->counter++;
        if (es->counter >= es->patience) {
            es->stopped = 1;
            return 1;
        }
    }
    return 0;
}

void hala_ag_early_stop_free(hala_ag_early_stop_t *es)
{
    free(es);
}

/* ========================================================================
 * Training loop helper
 * ======================================================================== */

typedef struct {
    double epoch_loss;
    int    epoch;
    int    batch_count;
} hala_ag_train_state_t;

void hala_ag_train_state_init(hala_ag_train_state_t *ts)
{
    if (!ts) return;
    ts->epoch_loss = 0.0;
    ts->epoch = 0;
    ts->batch_count = 0;
}

void hala_ag_train_state_update(hala_ag_train_state_t *ts, double batch_loss)
{
    if (!ts) return;
    ts->epoch_loss += batch_loss;
    ts->batch_count++;
}

double hala_ag_train_state_avg_loss(const hala_ag_train_state_t *ts)
{
    if (!ts || ts->batch_count == 0) return 0.0;
    return ts->epoch_loss / ts->batch_count;
}

void hala_ag_train_state_next_epoch(hala_ag_train_state_t *ts)
{
    if (!ts) return;
    ts->epoch++;
    ts->epoch_loss = 0.0;
    ts->batch_count = 0;
}

/* ========================================================================
 * Softmax (standalone, not autograd-tracked)
 * ======================================================================== */

void hala_ag_softmax(const double *input, double *output, int n)
{
    double max_val = input[0];
    for (int i = 1; i < n; i++)
        if (input[i] > max_val) max_val = input[i];

    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        output[i] = exp(input[i] - max_val);
        sum += output[i];
    }
    for (int i = 0; i < n; i++)
        output[i] /= (sum + HALA_AG_EPS);
}

/* ========================================================================
 * Weight initialization helpers
 * ======================================================================== */

static double ag_rand_normal(unsigned int *state)
{
    /* Box-Muller transform */
    *state = *state * 1664525u + 1013904223u;
    double u1 = ((double)(*state & 0x7FFFFFFF) + 1.0) / (double)0x80000000;
    *state = *state * 1664525u + 1013904223u;
    double u2 = ((double)(*state & 0x7FFFFFFF) + 1.0) / (double)0x80000000;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

void hala_ag_init_xavier(double *w, int fan_in, int fan_out, unsigned int *rng)
{
    double std = sqrt(2.0 / (fan_in + fan_out));
    int n = fan_in * fan_out;
    for (int i = 0; i < n; i++)
        w[i] = ag_rand_normal(rng) * std;
}

void hala_ag_init_he(double *w, int fan_in, int count, unsigned int *rng)
{
    double std = sqrt(2.0 / fan_in);
    for (int i = 0; i < count; i++)
        w[i] = ag_rand_normal(rng) * std;
}

void hala_ag_init_lecun(double *w, int fan_in, int count, unsigned int *rng)
{
    double std = sqrt(1.0 / fan_in);
    for (int i = 0; i < count; i++)
        w[i] = ag_rand_normal(rng) * std;
}
