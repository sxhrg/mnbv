/**
 * hala_dl_activations_losses.c -- Activation functions & loss functions
 *
 * Pure C11, self-contained.
 * Copyright (c) HaLa Project
 */

#include "hala_dl_full.h"
#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define EPS 1e-12

/* ================================================================== */
/*  Activation Functions                                               */
/* ================================================================== */

void hala_act_relu(const double *x, double *y, int n)
{
    for (int i = 0; i < n; i++)
        y[i] = x[i] > 0 ? x[i] : 0;
}

void hala_act_relu_deriv(const double *x, double *y, int n)
{
    for (int i = 0; i < n; i++)
        y[i] = x[i] > 0 ? 1.0 : 0.0;
}

void hala_act_leaky_relu(const double *x, double *y, int n, double alpha)
{
    for (int i = 0; i < n; i++)
        y[i] = x[i] > 0 ? x[i] : alpha * x[i];
}

void hala_act_leaky_relu_deriv(const double *x, double *y, int n, double alpha)
{
    for (int i = 0; i < n; i++)
        y[i] = x[i] > 0 ? 1.0 : alpha;
}

void hala_act_elu(const double *x, double *y, int n, double alpha)
{
    for (int i = 0; i < n; i++)
        y[i] = x[i] > 0 ? x[i] : alpha * (exp(x[i]) - 1.0);
}

void hala_act_elu_deriv(const double *x, double *y, int n, double alpha)
{
    for (int i = 0; i < n; i++)
        y[i] = x[i] > 0 ? 1.0 : alpha * exp(x[i]);
}

void hala_act_selu(const double *x, double *y, int n)
{
    const double lambda = 1.0507009873554805;
    const double alpha  = 1.6732632423543772;
    for (int i = 0; i < n; i++)
        y[i] = x[i] > 0 ? lambda * x[i] : lambda * alpha * (exp(x[i]) - 1.0);
}

void hala_act_selu_deriv(const double *x, double *y, int n)
{
    const double lambda = 1.0507009873554805;
    const double alpha  = 1.6732632423543772;
    for (int i = 0; i < n; i++)
        y[i] = x[i] > 0 ? lambda : lambda * alpha * exp(x[i]);
}

void hala_act_sigmoid(const double *x, double *y, int n)
{
    for (int i = 0; i < n; i++)
        y[i] = 1.0 / (1.0 + exp(-x[i]));
}

void hala_act_sigmoid_deriv(const double *x, double *y, int n)
{
    for (int i = 0; i < n; i++) {
        double s = 1.0 / (1.0 + exp(-x[i]));
        y[i] = s * (1.0 - s);
    }
}

void hala_act_hardsigmoid(const double *x, double *y, int n)
{
    for (int i = 0; i < n; i++) {
        double v = x[i] / 6.0 + 0.5;
        y[i] = v < 0 ? 0 : (v > 1 ? 1 : v);
    }
}

void hala_act_tanh_act(const double *x, double *y, int n)
{
    for (int i = 0; i < n; i++)
        y[i] = tanh(x[i]);
}

void hala_act_tanh_deriv(const double *x, double *y, int n)
{
    for (int i = 0; i < n; i++) {
        double t = tanh(x[i]);
        y[i] = 1.0 - t * t;
    }
}

void hala_act_hardtanh(const double *x, double *y, int n, double lo, double hi)
{
    for (int i = 0; i < n; i++)
        y[i] = x[i] < lo ? lo : (x[i] > hi ? hi : x[i]);
}

void hala_act_softmax(const double *x, double *y, int n)
{
    double max_val = x[0];
    for (int i = 1; i < n; i++)
        if (x[i] > max_val) max_val = x[i];

    double sum = 0;
    for (int i = 0; i < n; i++) {
        y[i] = exp(x[i] - max_val);
        sum += y[i];
    }
    for (int i = 0; i < n; i++)
        y[i] /= sum;
}

void hala_act_log_softmax(const double *x, double *y, int n)
{
    double max_val = x[0];
    for (int i = 1; i < n; i++)
        if (x[i] > max_val) max_val = x[i];

    double sum = 0;
    for (int i = 0; i < n; i++)
        sum += exp(x[i] - max_val);
    double log_sum = log(sum) + max_val;

    for (int i = 0; i < n; i++)
        y[i] = x[i] - log_sum;
}

void hala_act_softplus(const double *x, double *y, int n, double beta)
{
    for (int i = 0; i < n; i++) {
        double bx = beta * x[i];
        y[i] = (bx > 20.0) ? x[i] : log(1.0 + exp(bx)) / beta;
    }
}

void hala_act_mish(const double *x, double *y, int n)
{
    for (int i = 0; i < n; i++) {
        double sp = (x[i] > 20.0) ? x[i] : log(1.0 + exp(x[i]));
        y[i] = x[i] * tanh(sp);
    }
}

void hala_act_swish(const double *x, double *y, int n, double beta)
{
    for (int i = 0; i < n; i++)
        y[i] = x[i] / (1.0 + exp(-beta * x[i]));
}

void hala_act_silu(const double *x, double *y, int n)
{
    hala_act_swish(x, y, n, 1.0);
}

void hala_act_hardswish(const double *x, double *y, int n)
{
    for (int i = 0; i < n; i++) {
        double v = x[i] + 3.0;
        v = v < 0 ? 0 : (v > 6 ? 6 : v);
        y[i] = x[i] * v / 6.0;
    }
}

void hala_act_gelu(const double *x, double *y, int n)
{
    /* Approximate: 0.5 * x * (1 + tanh(sqrt(2/pi) * (x + 0.044715 * x^3))) */
    const double c = 0.7978845608028654; /* sqrt(2/pi) */
    for (int i = 0; i < n; i++) {
        double x3 = x[i] * x[i] * x[i];
        y[i] = 0.5 * x[i] * (1.0 + tanh(c * (x[i] + 0.044715 * x3)));
    }
}

void hala_act_gelu_deriv(const double *x, double *y, int n)
{
    const double c = 0.7978845608028654;
    for (int i = 0; i < n; i++) {
        double x3 = x[i] * x[i] * x[i];
        double inner = c * (x[i] + 0.044715 * x3);
        double t = tanh(inner);
        double sech2 = 1.0 - t * t;
        double d_inner = c * (1.0 + 3.0 * 0.044715 * x[i] * x[i]);
        y[i] = 0.5 * (1.0 + t) + 0.5 * x[i] * sech2 * d_inner;
    }
}

void hala_act_prelu(const double *x, double *y, int n, double alpha)
{
    hala_act_leaky_relu(x, y, n, alpha);
}

/* ================================================================== */
/*  Loss Functions                                                     */
/* ================================================================== */

double hala_loss_mse(const double *pred, const double *target, int n)
{
    double sum = 0;
    for (int i = 0; i < n; i++) {
        double d = pred[i] - target[i];
        sum += d * d;
    }
    return sum / n;
}

double hala_loss_mae(const double *pred, const double *target, int n)
{
    double sum = 0;
    for (int i = 0; i < n; i++)
        sum += fabs(pred[i] - target[i]);
    return sum / n;
}

double hala_loss_cross_entropy(const double *pred, const int *target,
                                int batch, int classes)
{
    double sum = 0;
    for (int b = 0; b < batch; b++) {
        int t = target[b];
        if (t >= 0 && t < classes) {
            double p = pred[b * classes + t];
            if (p < EPS) p = EPS;
            sum -= log(p);
        }
    }
    return sum / batch;
}

double hala_loss_bce(const double *pred, const double *target, int n)
{
    double sum = 0;
    for (int i = 0; i < n; i++) {
        double p = pred[i];
        if (p < EPS) p = EPS;
        if (p > 1.0 - EPS) p = 1.0 - EPS;
        sum -= target[i] * log(p) + (1.0 - target[i]) * log(1.0 - p);
    }
    return sum / n;
}

double hala_loss_bce_logits(const double *logits, const double *target, int n)
{
    double sum = 0;
    for (int i = 0; i < n; i++) {
        double x = logits[i];
        /* log(1 + exp(-|x|)) + max(x, 0) - x*t */
        double mx = x > 0 ? x : 0;
        sum += mx - x * target[i] + log(1.0 + exp(-fabs(x)));
    }
    return sum / n;
}

double hala_loss_huber(const double *pred, const double *target, int n, double delta)
{
    double sum = 0;
    for (int i = 0; i < n; i++) {
        double d = fabs(pred[i] - target[i]);
        sum += (d <= delta) ? 0.5 * d * d : delta * (d - 0.5 * delta);
    }
    return sum / n;
}

double hala_loss_smooth_l1(const double *pred, const double *target, int n, double beta)
{
    if (beta <= 0) beta = 1.0;
    double sum = 0;
    for (int i = 0; i < n; i++) {
        double d = fabs(pred[i] - target[i]);
        sum += (d < beta) ? 0.5 * d * d / beta : d - 0.5 * beta;
    }
    return sum / n;
}

double hala_loss_focal(const double *pred, const int *target, int batch, int classes,
                        double alpha, double gamma)
{
    double sum = 0;
    for (int b = 0; b < batch; b++) {
        int t = target[b];
        if (t >= 0 && t < classes) {
            double p = pred[b * classes + t];
            if (p < EPS) p = EPS;
            sum -= alpha * pow(1.0 - p, gamma) * log(p);
        }
    }
    return sum / batch;
}

double hala_loss_kl_div(const double *log_p, const double *q, int n)
{
    double sum = 0;
    for (int i = 0; i < n; i++)
        sum += q[i] * (log(q[i] + EPS) - log_p[i]);
    return sum / n;
}

double hala_loss_cosine_embedding(const double *x1, const double *x2,
                                   const double *target, int n, int dim, double margin)
{
    double sum = 0;
    for (int i = 0; i < n; i++) {
        const double *a = x1 + i * dim;
        const double *b = x2 + i * dim;
        double dot = 0, na = 0, nb = 0;
        for (int j = 0; j < dim; j++) {
            dot += a[j] * b[j];
            na += a[j] * a[j];
            nb += b[j] * b[j];
        }
        double cos_sim = dot / (sqrt(na) * sqrt(nb) + EPS);
        if (target[i] > 0)
            sum += 1.0 - cos_sim;
        else {
            double v = cos_sim - margin;
            sum += v > 0 ? v : 0;
        }
    }
    return sum / n;
}

double hala_loss_hinge(const double *pred, const double *target, int n)
{
    double sum = 0;
    for (int i = 0; i < n; i++) {
        double v = 1.0 - target[i] * pred[i];
        sum += v > 0 ? v : 0;
    }
    return sum / n;
}

/* ================================================================== */
/*  Loss Gradients                                                     */
/* ================================================================== */

void hala_loss_mse_grad(const double *pred, const double *target, double *grad, int n)
{
    double scale = 2.0 / n;
    for (int i = 0; i < n; i++)
        grad[i] = scale * (pred[i] - target[i]);
}

void hala_loss_ce_grad(const double *pred, const int *target, double *grad,
                        int batch, int classes)
{
    memset(grad, 0, batch * classes * sizeof(double));
    for (int b = 0; b < batch; b++) {
        int t = target[b];
        if (t >= 0 && t < classes) {
            /* grad = pred - one_hot (for softmax + CE) */
            for (int c = 0; c < classes; c++)
                grad[b * classes + c] = pred[b * classes + c] / batch;
            grad[b * classes + t] -= 1.0 / batch;
        }
    }
}

void hala_loss_bce_grad(const double *pred, const double *target, double *grad, int n)
{
    for (int i = 0; i < n; i++) {
        double p = pred[i];
        if (p < EPS) p = EPS;
        if (p > 1.0 - EPS) p = 1.0 - EPS;
        grad[i] = (-target[i] / p + (1.0 - target[i]) / (1.0 - p)) / n;
    }
}
