/**
 * hala_dl_optim_init.c -- Optimizers, weight initialization,
 *                         LR schedulers, and self-tests
 *
 * Pure C11, self-contained.
 * Copyright (c) HaLa Project
 */

#include "hala_dl_full.h"
#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/*  Internal RNG                                                       */
/* ================================================================== */

static uint64_t _oi_rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

static uint64_t _oi_splitmix(uint64_t *st)
{
    uint64_t z = (*st += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static double _oi_uniform(uint64_t s[4])
{
    uint64_t result = _oi_rotl(s[1] * 5, 7) * 9;
    uint64_t t = s[1] << 17;
    s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3];
    s[2] ^= t; s[3] = _oi_rotl(s[3], 45);
    return (double)(result >> 11) / (double)(1ULL << 53);
}

static double _oi_normal(uint64_t s[4])
{
    double u1 = _oi_uniform(s);
    double u2 = _oi_uniform(s);
    while (u1 < 1e-30) u1 = _oi_uniform(s);
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

static void _oi_seed(uint64_t s[4], uint64_t seed)
{
    s[0] = _oi_splitmix(&seed); s[1] = _oi_splitmix(&seed);
    s[2] = _oi_splitmix(&seed); s[3] = _oi_splitmix(&seed);
}

/* ================================================================== */
/*  SGD Optimizer                                                      */
/* ================================================================== */

int hala_opt_sgd_init(HalaOptSGD *opt, int n, double lr, double momentum,
                       double weight_decay, int nesterov)
{
    opt->lr = lr;
    opt->momentum = momentum;
    opt->dampening = 0;
    opt->weight_decay = weight_decay;
    opt->nesterov = nesterov;
    opt->n = n;
    opt->velocity = (double *)calloc(n, sizeof(double));
    return opt->velocity ? 0 : -1;
}

void hala_opt_sgd_step(HalaOptSGD *opt, double *params, const double *grads)
{
    for (int i = 0; i < opt->n; i++) {
        double g = grads[i];
        if (opt->weight_decay > 0)
            g += opt->weight_decay * params[i];

        if (opt->momentum > 0) {
            opt->velocity[i] = opt->momentum * opt->velocity[i] + g;
            if (opt->nesterov)
                g = g + opt->momentum * opt->velocity[i];
            else
                g = opt->velocity[i];
        }
        params[i] -= opt->lr * g;
    }
}

void hala_opt_sgd_free(HalaOptSGD *opt)
{
    free(opt->velocity);
    opt->velocity = NULL;
}

/* ================================================================== */
/*  Adam Optimizer                                                     */
/* ================================================================== */

int hala_opt_adam_init(HalaOptAdam *opt, int n, double lr,
                        double beta1, double beta2, double eps,
                        double weight_decay, int amsgrad)
{
    opt->lr = lr;
    opt->beta1 = beta1;
    opt->beta2 = beta2;
    opt->eps = eps;
    opt->weight_decay = weight_decay;
    opt->amsgrad = amsgrad;
    opt->t = 0;
    opt->n = n;
    opt->m = (double *)calloc(n, sizeof(double));
    opt->v = (double *)calloc(n, sizeof(double));
    opt->v_hat_max = amsgrad ? (double *)calloc(n, sizeof(double)) : NULL;
    return (opt->m && opt->v) ? 0 : -1;
}

void hala_opt_adam_step(HalaOptAdam *opt, double *params, const double *grads)
{
    opt->t++;
    double bc1 = 1.0 - pow(opt->beta1, opt->t);
    double bc2 = 1.0 - pow(opt->beta2, opt->t);

    for (int i = 0; i < opt->n; i++) {
        double g = grads[i];
        if (opt->weight_decay > 0)
            g += opt->weight_decay * params[i];

        opt->m[i] = opt->beta1 * opt->m[i] + (1.0 - opt->beta1) * g;
        opt->v[i] = opt->beta2 * opt->v[i] + (1.0 - opt->beta2) * g * g;

        double m_hat = opt->m[i] / bc1;
        double v_hat = opt->v[i] / bc2;

        if (opt->amsgrad && opt->v_hat_max) {
            if (v_hat > opt->v_hat_max[i]) opt->v_hat_max[i] = v_hat;
            v_hat = opt->v_hat_max[i];
        }

        params[i] -= opt->lr * m_hat / (sqrt(v_hat) + opt->eps);
    }
}

void hala_opt_adam_free(HalaOptAdam *opt)
{
    free(opt->m); free(opt->v); free(opt->v_hat_max);
    opt->m = opt->v = opt->v_hat_max = NULL;
}

/* ================================================================== */
/*  AdamW Optimizer                                                    */
/* ================================================================== */

int hala_opt_adamw_init(HalaOptAdamW *opt, int n, double lr,
                         double beta1, double beta2, double eps, double weight_decay)
{
    opt->lr = lr;
    opt->beta1 = beta1;
    opt->beta2 = beta2;
    opt->eps = eps;
    opt->weight_decay = weight_decay;
    opt->t = 0;
    opt->n = n;
    opt->m = (double *)calloc(n, sizeof(double));
    opt->v = (double *)calloc(n, sizeof(double));
    return (opt->m && opt->v) ? 0 : -1;
}

void hala_opt_adamw_step(HalaOptAdamW *opt, double *params, const double *grads)
{
    opt->t++;
    double bc1 = 1.0 - pow(opt->beta1, opt->t);
    double bc2 = 1.0 - pow(opt->beta2, opt->t);

    for (int i = 0; i < opt->n; i++) {
        /* Decoupled weight decay */
        params[i] -= opt->lr * opt->weight_decay * params[i];

        double g = grads[i];
        opt->m[i] = opt->beta1 * opt->m[i] + (1.0 - opt->beta1) * g;
        opt->v[i] = opt->beta2 * opt->v[i] + (1.0 - opt->beta2) * g * g;

        double m_hat = opt->m[i] / bc1;
        double v_hat = opt->v[i] / bc2;

        params[i] -= opt->lr * m_hat / (sqrt(v_hat) + opt->eps);
    }
}

void hala_opt_adamw_free(HalaOptAdamW *opt)
{
    free(opt->m); free(opt->v);
    opt->m = opt->v = NULL;
}

/* ================================================================== */
/*  RMSprop Optimizer                                                  */
/* ================================================================== */

int hala_opt_rmsprop_init(HalaOptRMSprop *opt, int n, double lr,
                           double alpha, double eps, double weight_decay, double momentum)
{
    opt->lr = lr;
    opt->alpha = alpha;
    opt->eps = eps;
    opt->weight_decay = weight_decay;
    opt->momentum = momentum;
    opt->n = n;
    opt->sq_avg = (double *)calloc(n, sizeof(double));
    opt->buf = momentum > 0 ? (double *)calloc(n, sizeof(double)) : NULL;
    return opt->sq_avg ? 0 : -1;
}

void hala_opt_rmsprop_step(HalaOptRMSprop *opt, double *params, const double *grads)
{
    for (int i = 0; i < opt->n; i++) {
        double g = grads[i];
        if (opt->weight_decay > 0)
            g += opt->weight_decay * params[i];

        opt->sq_avg[i] = opt->alpha * opt->sq_avg[i] + (1.0 - opt->alpha) * g * g;
        double avg = sqrt(opt->sq_avg[i]) + opt->eps;

        if (opt->momentum > 0 && opt->buf) {
            opt->buf[i] = opt->momentum * opt->buf[i] + g / avg;
            params[i] -= opt->lr * opt->buf[i];
        } else {
            params[i] -= opt->lr * g / avg;
        }
    }
}

void hala_opt_rmsprop_free(HalaOptRMSprop *opt)
{
    free(opt->sq_avg); free(opt->buf);
    opt->sq_avg = opt->buf = NULL;
}

/* ================================================================== */
/*  Adagrad Optimizer                                                  */
/* ================================================================== */

int hala_opt_adagrad_init(HalaOptAdagrad *opt, int n, double lr,
                           double lr_decay, double weight_decay, double eps)
{
    opt->lr = lr;
    opt->lr_decay = lr_decay;
    opt->weight_decay = weight_decay;
    opt->eps = eps;
    opt->t = 0;
    opt->n = n;
    opt->sum = (double *)calloc(n, sizeof(double));
    return opt->sum ? 0 : -1;
}

void hala_opt_adagrad_step(HalaOptAdagrad *opt, double *params, const double *grads)
{
    opt->t++;
    double clr = opt->lr / (1.0 + (opt->t - 1) * opt->lr_decay);

    for (int i = 0; i < opt->n; i++) {
        double g = grads[i];
        if (opt->weight_decay > 0)
            g += opt->weight_decay * params[i];

        opt->sum[i] += g * g;
        params[i] -= clr * g / (sqrt(opt->sum[i]) + opt->eps);
    }
}

void hala_opt_adagrad_free(HalaOptAdagrad *opt)
{
    free(opt->sum);
    opt->sum = NULL;
}

/* ================================================================== */
/*  Weight Initialization                                              */
/* ================================================================== */

void hala_init_zeros(double *w, int n)
{
    memset(w, 0, n * sizeof(double));
}

void hala_init_ones(double *w, int n)
{
    for (int i = 0; i < n; i++) w[i] = 1.0;
}

void hala_init_uniform(double *w, int n, double lo, double hi, uint64_t seed)
{
    uint64_t s[4];
    _oi_seed(s, seed);
    for (int i = 0; i < n; i++)
        w[i] = lo + (hi - lo) * _oi_uniform(s);
}

void hala_init_normal(double *w, int n, double mean, double std, uint64_t seed)
{
    uint64_t s[4];
    _oi_seed(s, seed);
    for (int i = 0; i < n; i++)
        w[i] = mean + std * _oi_normal(s);
}

void hala_init_xavier_uniform(double *w, int fan_in, int fan_out, uint64_t seed)
{
    double a = sqrt(6.0 / (fan_in + fan_out));
    hala_init_uniform(w, fan_in * fan_out, -a, a, seed);
}

void hala_init_xavier_normal(double *w, int fan_in, int fan_out, uint64_t seed)
{
    double std = sqrt(2.0 / (fan_in + fan_out));
    hala_init_normal(w, fan_in * fan_out, 0, std, seed);
}

void hala_init_kaiming_uniform(double *w, int fan_in, uint64_t seed)
{
    double a = sqrt(6.0 / fan_in);
    hala_init_uniform(w, fan_in, -a, a, seed);
}

void hala_init_kaiming_normal(double *w, int fan_in, uint64_t seed)
{
    double std = sqrt(2.0 / fan_in);
    hala_init_normal(w, fan_in, 0, std, seed);
}

/* ================================================================== */
/*  Learning Rate Schedulers                                           */
/* ================================================================== */

double hala_lr_step(double base_lr, int epoch, int step_size, double gamma)
{
    int n = epoch / step_size;
    return base_lr * pow(gamma, n);
}

double hala_lr_exponential(double base_lr, int epoch, double gamma)
{
    return base_lr * pow(gamma, epoch);
}

double hala_lr_cosine_annealing(double base_lr, int epoch, int t_max, double eta_min)
{
    return eta_min + 0.5 * (base_lr - eta_min) * (1.0 + cos(M_PI * epoch / t_max));
}

double hala_lr_linear_warmup(double base_lr, int step, int warmup_steps)
{
    if (warmup_steps <= 0) return base_lr;
    if (step >= warmup_steps) return base_lr;
    return base_lr * step / warmup_steps;
}

double hala_lr_cosine_warmup(double base_lr, int step, int warmup_steps,
                              int total_steps, double eta_min)
{
    if (step < warmup_steps)
        return base_lr * step / warmup_steps;
    int decay_steps = total_steps - warmup_steps;
    int s = step - warmup_steps;
    return eta_min + 0.5 * (base_lr - eta_min) * (1.0 + cos(M_PI * s / decay_steps));
}

/* ================================================================== */
/*  Self-Tests                                                         */
/* ================================================================== */

void hala_dl_full_run_tests(void)
{
    int pass = 0, fail = 0;

    /* Test activations */
    {
        double x[] = {-2, -1, 0, 1, 2};
        double y[5];

        hala_act_relu(x, y, 5);
        if (y[0] == 0 && y[1] == 0 && y[2] == 0 && y[3] == 1 && y[4] == 2)
            pass++; else { fail++; fprintf(stderr, "FAIL: relu\n"); }

        hala_act_sigmoid(x, y, 5);
        if (fabs(y[2] - 0.5) < 1e-10 && y[4] > 0.88)
            pass++; else { fail++; fprintf(stderr, "FAIL: sigmoid\n"); }

        hala_act_softmax(x, y, 5);
        double sum = 0;
        for (int i = 0; i < 5; i++) sum += y[i];
        if (fabs(sum - 1.0) < 1e-10)
            pass++; else { fail++; fprintf(stderr, "FAIL: softmax sum=%.6f\n", sum); }

        hala_act_gelu(x, y, 5);
        if (fabs(y[2]) < 1e-10 && y[4] > 1.9)
            pass++; else { fail++; fprintf(stderr, "FAIL: gelu\n"); }
    }

    /* Test losses */
    {
        double pred[] = {1, 2, 3, 4};
        double target[] = {1, 2, 3, 4};
        double mse = hala_loss_mse(pred, target, 4);
        if (fabs(mse) < 1e-10)
            pass++; else { fail++; fprintf(stderr, "FAIL: mse=%.6f\n", mse); }

        double pred2[] = {0.7, 0.2, 0.1};
        int tgt2[] = {0};
        double ce = hala_loss_cross_entropy(pred2, tgt2, 1, 3);
        if (fabs(ce - (-log(0.7))) < 1e-6)
            pass++; else { fail++; fprintf(stderr, "FAIL: ce=%.6f\n", ce); }
    }

    /* Test linear layer */
    {
        double x[] = {1, 2};
        double w[] = {1, 0, 0, 1}; /* 2x2 identity */
        double b[] = {0, 0};
        double y[2];
        hala_layer_linear(x, w, b, y, 1, 2, 2);
        if (fabs(y[0] - 1.0) < 1e-10 && fabs(y[1] - 2.0) < 1e-10)
            pass++; else { fail++; fprintf(stderr, "FAIL: linear\n"); }
    }

    /* Test batchnorm */
    {
        double x[] = {1, 2, 3, 4}; /* batch=2, features=2 */
        double y[4];
        double gamma[] = {1, 1};
        double beta[] = {0, 0};
        double rm[] = {0, 0}, rv[] = {1, 1};
        hala_layer_batchnorm(x, y, gamma, beta, rm, rv, 2, 2, 1e-5, 0.1, 1);
        /* After normalization, each feature should have mean~0 */
        double mean_f0 = (y[0] + y[2]) / 2;
        if (fabs(mean_f0) < 1e-6)
            pass++; else { fail++; fprintf(stderr, "FAIL: batchnorm mean=%.6f\n", mean_f0); }
    }

    /* Test SGD optimizer */
    {
        HalaOptSGD sgd;
        hala_opt_sgd_init(&sgd, 2, 0.1, 0, 0, 0);
        double params[] = {1.0, 2.0};
        double grads[] = {1.0, 1.0};
        hala_opt_sgd_step(&sgd, params, grads);
        if (fabs(params[0] - 0.9) < 1e-10 && fabs(params[1] - 1.9) < 1e-10)
            pass++; else { fail++; fprintf(stderr, "FAIL: sgd\n"); }
        hala_opt_sgd_free(&sgd);
    }

    /* Test Adam optimizer */
    {
        HalaOptAdam adam;
        hala_opt_adam_init(&adam, 2, 0.001, 0.9, 0.999, 1e-8, 0, 0);
        double params[] = {1.0, 2.0};
        double grads[] = {0.5, 0.5};
        hala_opt_adam_step(&adam, params, grads);
        /* Params should decrease */
        if (params[0] < 1.0 && params[1] < 2.0)
            pass++; else { fail++; fprintf(stderr, "FAIL: adam\n"); }
        hala_opt_adam_free(&adam);
    }

    /* Test weight init */
    {
        double w[100];
        hala_init_xavier_uniform(w, 10, 10, 42);
        double a = sqrt(6.0 / 20.0);
        int ok = 1;
        for (int i = 0; i < 100; i++)
            if (w[i] < -a - 0.01 || w[i] > a + 0.01) ok = 0;
        if (ok) pass++; else { fail++; fprintf(stderr, "FAIL: xavier_uniform\n"); }
    }

    /* Test LR schedulers */
    {
        double lr = hala_lr_step(0.1, 10, 5, 0.5);
        if (fabs(lr - 0.025) < 1e-10)
            pass++; else { fail++; fprintf(stderr, "FAIL: lr_step=%.6f\n", lr); }

        double lr2 = hala_lr_cosine_annealing(0.1, 50, 100, 0.001);
        if (lr2 > 0.001 && lr2 < 0.1)
            pass++; else { fail++; fprintf(stderr, "FAIL: lr_cosine=%.6f\n", lr2); }
    }

    /* Test dropout */
    {
        double x[100], y[100], mask[100];
        for (int i = 0; i < 100; i++) x[i] = 1.0;
        hala_layer_dropout(x, y, mask, 100, 0.5, 1, 12345);
        int zeros = 0;
        for (int i = 0; i < 100; i++) if (y[i] == 0) zeros++;
        /* Roughly 50% should be zero */
        if (zeros > 20 && zeros < 80)
            pass++; else { fail++; fprintf(stderr, "FAIL: dropout zeros=%d\n", zeros); }
    }

    /* Test embedding */
    {
        double weight[] = {0.1, 0.2, 0.3, 0.4, 0.5, 0.6}; /* 3 x 2 */
        int indices[] = {2, 0};
        double y[4];
        hala_layer_embedding(indices, weight, y, 2, 2);
        if (fabs(y[0] - 0.5) < 1e-10 && fabs(y[1] - 0.6) < 1e-10 &&
            fabs(y[2] - 0.1) < 1e-10 && fabs(y[3] - 0.2) < 1e-10)
            pass++; else { fail++; fprintf(stderr, "FAIL: embedding\n"); }
    }

    fprintf(stderr, "hala_dl_full: %d passed, %d failed\n", pass, fail);
}
