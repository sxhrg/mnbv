/**
 * hala_dl_full.h -- Comprehensive Deep Learning C API
 *
 * Covers: activations (24+), layers (Dense/Conv2d/LSTM/GRU/Dropout/
 * BatchNorm/LayerNorm/Embedding/MultiHeadAttention), losses (MSE/CE/
 * BCE/Huber/Focal), optimizers (SGD/Adam/AdamW/RMSprop/Adagrad),
 * weight init, learning rate schedulers.
 *
 * Pure C11, no external dependencies.
 * Copyright (c) HaLa Project
 */

#ifndef HALA_DL_FULL_H
#define HALA_DL_FULL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Activation Functions (element-wise, in-place safe)                 */
/* ================================================================== */

void hala_act_relu(const double *x, double *y, int n);
void hala_act_relu_deriv(const double *x, double *y, int n);
void hala_act_leaky_relu(const double *x, double *y, int n, double alpha);
void hala_act_leaky_relu_deriv(const double *x, double *y, int n, double alpha);
void hala_act_elu(const double *x, double *y, int n, double alpha);
void hala_act_elu_deriv(const double *x, double *y, int n, double alpha);
void hala_act_selu(const double *x, double *y, int n);
void hala_act_selu_deriv(const double *x, double *y, int n);
void hala_act_sigmoid(const double *x, double *y, int n);
void hala_act_sigmoid_deriv(const double *x, double *y, int n);
void hala_act_hardsigmoid(const double *x, double *y, int n);
void hala_act_tanh_act(const double *x, double *y, int n);
void hala_act_tanh_deriv(const double *x, double *y, int n);
void hala_act_hardtanh(const double *x, double *y, int n, double lo, double hi);
void hala_act_softmax(const double *x, double *y, int n);
void hala_act_log_softmax(const double *x, double *y, int n);
void hala_act_softplus(const double *x, double *y, int n, double beta);
void hala_act_mish(const double *x, double *y, int n);
void hala_act_swish(const double *x, double *y, int n, double beta);
void hala_act_silu(const double *x, double *y, int n);
void hala_act_hardswish(const double *x, double *y, int n);
void hala_act_gelu(const double *x, double *y, int n);
void hala_act_gelu_deriv(const double *x, double *y, int n);
void hala_act_prelu(const double *x, double *y, int n, double alpha);

/* ================================================================== */
/*  Loss Functions                                                     */
/* ================================================================== */

double hala_loss_mse(const double *pred, const double *target, int n);
double hala_loss_mae(const double *pred, const double *target, int n);
double hala_loss_cross_entropy(const double *pred, const int *target, int batch, int classes);
double hala_loss_bce(const double *pred, const double *target, int n);
double hala_loss_bce_logits(const double *logits, const double *target, int n);
double hala_loss_huber(const double *pred, const double *target, int n, double delta);
double hala_loss_smooth_l1(const double *pred, const double *target, int n, double beta);
double hala_loss_focal(const double *pred, const int *target, int batch, int classes,
                        double alpha, double gamma);
double hala_loss_kl_div(const double *log_p, const double *q, int n);
double hala_loss_cosine_embedding(const double *x1, const double *x2,
                                   const double *target, int n, int dim, double margin);
double hala_loss_hinge(const double *pred, const double *target, int n);

/* Loss gradients */
void hala_loss_mse_grad(const double *pred, const double *target, double *grad, int n);
void hala_loss_ce_grad(const double *pred, const int *target, double *grad,
                        int batch, int classes);
void hala_loss_bce_grad(const double *pred, const double *target, double *grad, int n);

/* ================================================================== */
/*  Layer Operations                                                   */
/* ================================================================== */

/* Dense / Linear */
void hala_layer_linear(const double *x, const double *w, const double *bias,
                        double *y, int batch, int in_dim, int out_dim);
void hala_layer_linear_backward(const double *x, const double *w,
                                 const double *grad_out,
                                 double *grad_x, double *grad_w, double *grad_b,
                                 int batch, int in_dim, int out_dim);

/* Conv2D (NCHW format) */
void hala_layer_conv2d(const double *x, const double *w, const double *bias,
                        double *y, int batch, int in_c, int out_c,
                        int h, int w_dim, int kh, int kw,
                        int stride, int padding);

/* Pooling */
void hala_layer_maxpool2d(const double *x, double *y, int *indices,
                           int batch, int channels, int h, int w,
                           int pool_h, int pool_w, int stride);
void hala_layer_avgpool2d(const double *x, double *y,
                           int batch, int channels, int h, int w,
                           int pool_h, int pool_w, int stride);
void hala_layer_global_avgpool(const double *x, double *y,
                                int batch, int channels, int h, int w);

/* Normalization */
void hala_layer_batchnorm(const double *x, double *y,
                           const double *gamma, const double *beta,
                           double *running_mean, double *running_var,
                           int batch, int features, double eps, double momentum,
                           int training);
void hala_layer_layernorm(const double *x, double *y,
                           const double *gamma, const double *beta,
                           int batch, int features, double eps);
void hala_layer_groupnorm(const double *x, double *y,
                           const double *gamma, const double *beta,
                           int batch, int channels, int spatial, int groups, double eps);

/* Dropout */
void hala_layer_dropout(const double *x, double *y, double *mask,
                         int n, double p, int training, uint64_t seed);

/* Embedding */
void hala_layer_embedding(const int *indices, const double *weight,
                           double *y, int n, int embed_dim);

/* RNN cells */
void hala_layer_lstm_cell(const double *x, const double *h_prev, const double *c_prev,
                           const double *Wih, const double *Whh,
                           const double *bias_ih, const double *bias_hh,
                           double *h_out, double *c_out,
                           int batch, int input_size, int hidden_size);

void hala_layer_gru_cell(const double *x, const double *h_prev,
                          const double *Wih, const double *Whh,
                          const double *bias_ih, const double *bias_hh,
                          double *h_out,
                          int batch, int input_size, int hidden_size);

/* Attention */
void hala_layer_scaled_dot_attention(const double *Q, const double *K, const double *V,
                                      double *out, int batch, int heads,
                                      int seq_len, int d_k, const double *mask);

void hala_layer_multihead_attention(const double *Q, const double *K, const double *V,
                                     const double *Wq, const double *Wk,
                                     const double *Wv, const double *Wo,
                                     double *out, int batch, int seq_len,
                                     int d_model, int n_heads);

/* ================================================================== */
/*  Optimizers                                                         */
/* ================================================================== */

typedef struct {
    double lr;
    double momentum;
    double dampening;
    double weight_decay;
    int nesterov;
    double *velocity;
    int n;
} HalaOptSGD;

typedef struct {
    double lr;
    double beta1, beta2, eps;
    double weight_decay;
    int amsgrad;
    double *m, *v, *v_hat_max;
    int t;
    int n;
} HalaOptAdam;

typedef struct {
    double lr;
    double beta1, beta2, eps;
    double weight_decay;
    double *m, *v;
    int t;
    int n;
} HalaOptAdamW;

typedef struct {
    double lr;
    double alpha, eps;
    double weight_decay;
    double momentum;
    double *sq_avg, *buf;
    int n;
} HalaOptRMSprop;

typedef struct {
    double lr;
    double lr_decay;
    double weight_decay;
    double eps;
    double *sum;
    int t;
    int n;
} HalaOptAdagrad;

int  hala_opt_sgd_init(HalaOptSGD *opt, int n, double lr, double momentum,
                        double weight_decay, int nesterov);
void hala_opt_sgd_step(HalaOptSGD *opt, double *params, const double *grads);
void hala_opt_sgd_free(HalaOptSGD *opt);

int  hala_opt_adam_init(HalaOptAdam *opt, int n, double lr,
                         double beta1, double beta2, double eps,
                         double weight_decay, int amsgrad);
void hala_opt_adam_step(HalaOptAdam *opt, double *params, const double *grads);
void hala_opt_adam_free(HalaOptAdam *opt);

int  hala_opt_adamw_init(HalaOptAdamW *opt, int n, double lr,
                          double beta1, double beta2, double eps, double weight_decay);
void hala_opt_adamw_step(HalaOptAdamW *opt, double *params, const double *grads);
void hala_opt_adamw_free(HalaOptAdamW *opt);

int  hala_opt_rmsprop_init(HalaOptRMSprop *opt, int n, double lr,
                            double alpha, double eps, double weight_decay, double momentum);
void hala_opt_rmsprop_step(HalaOptRMSprop *opt, double *params, const double *grads);
void hala_opt_rmsprop_free(HalaOptRMSprop *opt);

int  hala_opt_adagrad_init(HalaOptAdagrad *opt, int n, double lr,
                            double lr_decay, double weight_decay, double eps);
void hala_opt_adagrad_step(HalaOptAdagrad *opt, double *params, const double *grads);
void hala_opt_adagrad_free(HalaOptAdagrad *opt);

/* ================================================================== */
/*  Weight Initialization                                              */
/* ================================================================== */

void hala_init_zeros(double *w, int n);
void hala_init_ones(double *w, int n);
void hala_init_uniform(double *w, int n, double lo, double hi, uint64_t seed);
void hala_init_normal(double *w, int n, double mean, double std, uint64_t seed);
void hala_init_xavier_uniform(double *w, int fan_in, int fan_out, uint64_t seed);
void hala_init_xavier_normal(double *w, int fan_in, int fan_out, uint64_t seed);
void hala_init_kaiming_uniform(double *w, int fan_in, uint64_t seed);
void hala_init_kaiming_normal(double *w, int fan_in, uint64_t seed);

/* ================================================================== */
/*  Learning Rate Schedulers                                           */
/* ================================================================== */

double hala_lr_step(double base_lr, int epoch, int step_size, double gamma);
double hala_lr_exponential(double base_lr, int epoch, double gamma);
double hala_lr_cosine_annealing(double base_lr, int epoch, int t_max, double eta_min);
double hala_lr_linear_warmup(double base_lr, int step, int warmup_steps);
double hala_lr_cosine_warmup(double base_lr, int step, int warmup_steps,
                              int total_steps, double eta_min);

/* ================================================================== */
/*  Self-test                                                          */
/* ================================================================== */

void hala_dl_full_run_tests(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_DL_FULL_H */
