/**
 * hala_dl_layers.c -- Layer operations (Linear, Conv2D, Pooling,
 *                     Normalization, Dropout, Embedding, RNN, Attention)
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

/* ================================================================== */
/*  Internal RNG (xoshiro256**)                                        */
/* ================================================================== */

static uint64_t _dl_rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

static uint64_t _dl_splitmix(uint64_t *st)
{
    uint64_t z = (*st += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static double _dl_uniform(uint64_t s[4])
{
    uint64_t result = _dl_rotl(s[1] * 5, 7) * 9;
    uint64_t t = s[1] << 17;
    s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3];
    s[2] ^= t; s[3] = _dl_rotl(s[3], 45);
    return (double)(result >> 11) / (double)(1ULL << 53);
}

static void _dl_seed_rng(uint64_t s[4], uint64_t seed)
{
    s[0] = _dl_splitmix(&seed); s[1] = _dl_splitmix(&seed);
    s[2] = _dl_splitmix(&seed); s[3] = _dl_splitmix(&seed);
}

/* ================================================================== */
/*  Dense / Linear                                                     */
/* ================================================================== */

void hala_layer_linear(const double *x, const double *w, const double *bias,
                        double *y, int batch, int in_dim, int out_dim)
{
    /* y[b][j] = sum_i x[b][i] * w[j][i] + bias[j] */
    for (int b = 0; b < batch; b++) {
        for (int j = 0; j < out_dim; j++) {
            double sum = bias ? bias[j] : 0.0;
            for (int i = 0; i < in_dim; i++)
                sum += x[b * in_dim + i] * w[j * in_dim + i];
            y[b * out_dim + j] = sum;
        }
    }
}

void hala_layer_linear_backward(const double *x, const double *w,
                                 const double *grad_out,
                                 double *grad_x, double *grad_w, double *grad_b,
                                 int batch, int in_dim, int out_dim)
{
    /* grad_x[b][i] = sum_j grad_out[b][j] * w[j][i] */
    if (grad_x) {
        memset(grad_x, 0, batch * in_dim * sizeof(double));
        for (int b = 0; b < batch; b++)
            for (int j = 0; j < out_dim; j++)
                for (int i = 0; i < in_dim; i++)
                    grad_x[b * in_dim + i] += grad_out[b * out_dim + j] * w[j * in_dim + i];
    }

    /* grad_w[j][i] = sum_b grad_out[b][j] * x[b][i] */
    if (grad_w) {
        memset(grad_w, 0, out_dim * in_dim * sizeof(double));
        for (int b = 0; b < batch; b++)
            for (int j = 0; j < out_dim; j++)
                for (int i = 0; i < in_dim; i++)
                    grad_w[j * in_dim + i] += grad_out[b * out_dim + j] * x[b * in_dim + i];
    }

    /* grad_b[j] = sum_b grad_out[b][j] */
    if (grad_b) {
        memset(grad_b, 0, out_dim * sizeof(double));
        for (int b = 0; b < batch; b++)
            for (int j = 0; j < out_dim; j++)
                grad_b[j] += grad_out[b * out_dim + j];
    }
}

/* ================================================================== */
/*  Conv2D (NCHW, im2col approach)                                     */
/* ================================================================== */

void hala_layer_conv2d(const double *x, const double *w, const double *bias,
                        double *y, int batch, int in_c, int out_c,
                        int h, int w_dim, int kh, int kw,
                        int stride, int padding)
{
    int oh = (h + 2 * padding - kh) / stride + 1;
    int ow = (w_dim + 2 * padding - kw) / stride + 1;

    for (int b = 0; b < batch; b++) {
        for (int oc = 0; oc < out_c; oc++) {
            for (int i = 0; i < oh; i++) {
                for (int j = 0; j < ow; j++) {
                    double sum = bias ? bias[oc] : 0.0;
                    for (int ic = 0; ic < in_c; ic++) {
                        for (int ki = 0; ki < kh; ki++) {
                            for (int kj = 0; kj < kw; kj++) {
                                int ih = i * stride + ki - padding;
                                int iw = j * stride + kj - padding;
                                if (ih >= 0 && ih < h && iw >= 0 && iw < w_dim) {
                                    int x_idx = ((b * in_c + ic) * h + ih) * w_dim + iw;
                                    int w_idx = ((oc * in_c + ic) * kh + ki) * kw + kj;
                                    sum += x[x_idx] * w[w_idx];
                                }
                            }
                        }
                    }
                    y[((b * out_c + oc) * oh + i) * ow + j] = sum;
                }
            }
        }
    }
}

/* ================================================================== */
/*  Pooling                                                            */
/* ================================================================== */

void hala_layer_maxpool2d(const double *x, double *y, int *indices,
                           int batch, int channels, int h, int w,
                           int pool_h, int pool_w, int stride)
{
    int oh = (h - pool_h) / stride + 1;
    int ow = (w - pool_w) / stride + 1;

    for (int b = 0; b < batch; b++) {
        for (int c = 0; c < channels; c++) {
            for (int i = 0; i < oh; i++) {
                for (int j = 0; j < ow; j++) {
                    double max_val = -DBL_MAX;
                    int max_idx = 0;
                    for (int pi = 0; pi < pool_h; pi++) {
                        for (int pj = 0; pj < pool_w; pj++) {
                            int ih = i * stride + pi;
                            int iw = j * stride + pj;
                            int idx = ((b * channels + c) * h + ih) * w + iw;
                            if (x[idx] > max_val) {
                                max_val = x[idx];
                                max_idx = idx;
                            }
                        }
                    }
                    int out_idx = ((b * channels + c) * oh + i) * ow + j;
                    y[out_idx] = max_val;
                    if (indices) indices[out_idx] = max_idx;
                }
            }
        }
    }
}

void hala_layer_avgpool2d(const double *x, double *y,
                           int batch, int channels, int h, int w,
                           int pool_h, int pool_w, int stride)
{
    int oh = (h - pool_h) / stride + 1;
    int ow = (w - pool_w) / stride + 1;
    double inv = 1.0 / (pool_h * pool_w);

    for (int b = 0; b < batch; b++) {
        for (int c = 0; c < channels; c++) {
            for (int i = 0; i < oh; i++) {
                for (int j = 0; j < ow; j++) {
                    double sum = 0;
                    for (int pi = 0; pi < pool_h; pi++)
                        for (int pj = 0; pj < pool_w; pj++)
                            sum += x[((b * channels + c) * h + i * stride + pi) * w + j * stride + pj];
                    y[((b * channels + c) * oh + i) * ow + j] = sum * inv;
                }
            }
        }
    }
}

void hala_layer_global_avgpool(const double *x, double *y,
                                int batch, int channels, int h, int w)
{
    int spatial = h * w;
    double inv = 1.0 / spatial;
    for (int b = 0; b < batch; b++) {
        for (int c = 0; c < channels; c++) {
            double sum = 0;
            const double *ptr = x + (b * channels + c) * spatial;
            for (int i = 0; i < spatial; i++)
                sum += ptr[i];
            y[b * channels + c] = sum * inv;
        }
    }
}

/* ================================================================== */
/*  Normalization                                                      */
/* ================================================================== */

void hala_layer_batchnorm(const double *x, double *y,
                           const double *gamma, const double *beta,
                           double *running_mean, double *running_var,
                           int batch, int features, double eps, double momentum,
                           int training)
{
    if (training) {
        for (int f = 0; f < features; f++) {
            /* Compute mean */
            double mean = 0;
            for (int b = 0; b < batch; b++)
                mean += x[b * features + f];
            mean /= batch;

            /* Compute variance */
            double var = 0;
            for (int b = 0; b < batch; b++) {
                double d = x[b * features + f] - mean;
                var += d * d;
            }
            var /= batch;

            /* Normalize */
            double inv_std = 1.0 / sqrt(var + eps);
            for (int b = 0; b < batch; b++) {
                double xhat = (x[b * features + f] - mean) * inv_std;
                y[b * features + f] = gamma[f] * xhat + beta[f];
            }

            /* Update running stats */
            if (running_mean && running_var) {
                running_mean[f] = (1.0 - momentum) * running_mean[f] + momentum * mean;
                running_var[f]  = (1.0 - momentum) * running_var[f]  + momentum * var;
            }
        }
    } else {
        /* Use running stats */
        for (int f = 0; f < features; f++) {
            double inv_std = 1.0 / sqrt((running_var ? running_var[f] : 1.0) + eps);
            double m = running_mean ? running_mean[f] : 0.0;
            for (int b = 0; b < batch; b++) {
                double xhat = (x[b * features + f] - m) * inv_std;
                y[b * features + f] = gamma[f] * xhat + beta[f];
            }
        }
    }
}

void hala_layer_layernorm(const double *x, double *y,
                           const double *gamma, const double *beta,
                           int batch, int features, double eps)
{
    for (int b = 0; b < batch; b++) {
        const double *row = x + b * features;
        double *out = y + b * features;

        double mean = 0;
        for (int i = 0; i < features; i++) mean += row[i];
        mean /= features;

        double var = 0;
        for (int i = 0; i < features; i++) {
            double d = row[i] - mean;
            var += d * d;
        }
        var /= features;

        double inv_std = 1.0 / sqrt(var + eps);
        for (int i = 0; i < features; i++) {
            double xhat = (row[i] - mean) * inv_std;
            out[i] = (gamma ? gamma[i] : 1.0) * xhat + (beta ? beta[i] : 0.0);
        }
    }
}

void hala_layer_groupnorm(const double *x, double *y,
                           const double *gamma, const double *beta,
                           int batch, int channels, int spatial, int groups, double eps)
{
    int cpg = channels / groups; /* channels per group */
    for (int b = 0; b < batch; b++) {
        for (int g = 0; g < groups; g++) {
            int count = cpg * spatial;
            double mean = 0;
            for (int c = g * cpg; c < (g + 1) * cpg; c++)
                for (int s = 0; s < spatial; s++)
                    mean += x[(b * channels + c) * spatial + s];
            mean /= count;

            double var = 0;
            for (int c = g * cpg; c < (g + 1) * cpg; c++)
                for (int s = 0; s < spatial; s++) {
                    double d = x[(b * channels + c) * spatial + s] - mean;
                    var += d * d;
                }
            var /= count;

            double inv_std = 1.0 / sqrt(var + eps);
            for (int c = g * cpg; c < (g + 1) * cpg; c++)
                for (int s = 0; s < spatial; s++) {
                    int idx = (b * channels + c) * spatial + s;
                    double xhat = (x[idx] - mean) * inv_std;
                    y[idx] = (gamma ? gamma[c] : 1.0) * xhat + (beta ? beta[c] : 0.0);
                }
        }
    }
}

/* ================================================================== */
/*  Dropout                                                            */
/* ================================================================== */

void hala_layer_dropout(const double *x, double *y, double *mask,
                         int n, double p, int training, uint64_t seed)
{
    if (!training || p <= 0) {
        memcpy(y, x, n * sizeof(double));
        if (mask) for (int i = 0; i < n; i++) mask[i] = 1.0;
        return;
    }

    uint64_t s[4];
    _dl_seed_rng(s, seed);
    double scale = 1.0 / (1.0 - p);

    for (int i = 0; i < n; i++) {
        double r = _dl_uniform(s);
        if (r < p) {
            y[i] = 0;
            if (mask) mask[i] = 0;
        } else {
            y[i] = x[i] * scale;
            if (mask) mask[i] = scale;
        }
    }
}

/* ================================================================== */
/*  Embedding                                                          */
/* ================================================================== */

void hala_layer_embedding(const int *indices, const double *weight,
                           double *y, int n, int embed_dim)
{
    for (int i = 0; i < n; i++)
        memcpy(y + i * embed_dim, weight + indices[i] * embed_dim,
               embed_dim * sizeof(double));
}

/* ================================================================== */
/*  LSTM Cell                                                          */
/* ================================================================== */

static void _sigmoid_vec(double *v, int n)
{
    for (int i = 0; i < n; i++)
        v[i] = 1.0 / (1.0 + exp(-v[i]));
}

static void _tanh_vec(double *v, int n)
{
    for (int i = 0; i < n; i++)
        v[i] = tanh(v[i]);
}

void hala_layer_lstm_cell(const double *x, const double *h_prev, const double *c_prev,
                           const double *Wih, const double *Whh,
                           const double *bias_ih, const double *bias_hh,
                           double *h_out, double *c_out,
                           int batch, int input_size, int hidden_size)
{
    /* gates: i, f, g, o  (4 * hidden_size) */
    int gs = 4 * hidden_size;
    double *gates = (double *)calloc(batch * gs, sizeof(double));
    if (!gates) return;

    for (int b = 0; b < batch; b++) {
        double *g = gates + b * gs;

        /* g = Wih @ x + bias_ih + Whh @ h + bias_hh */
        for (int j = 0; j < gs; j++) {
            double sum = 0;
            if (bias_ih) sum += bias_ih[j];
            if (bias_hh) sum += bias_hh[j];
            for (int i = 0; i < input_size; i++)
                sum += Wih[j * input_size + i] * x[b * input_size + i];
            for (int i = 0; i < hidden_size; i++)
                sum += Whh[j * hidden_size + i] * h_prev[b * hidden_size + i];
            g[j] = sum;
        }

        /* Split into i, f, g, o */
        double *gi = g;
        double *gf = g + hidden_size;
        double *gg = g + 2 * hidden_size;
        double *go = g + 3 * hidden_size;

        _sigmoid_vec(gi, hidden_size);
        _sigmoid_vec(gf, hidden_size);
        _tanh_vec(gg, hidden_size);
        _sigmoid_vec(go, hidden_size);

        for (int i = 0; i < hidden_size; i++) {
            c_out[b * hidden_size + i] = gf[i] * c_prev[b * hidden_size + i] + gi[i] * gg[i];
            h_out[b * hidden_size + i] = go[i] * tanh(c_out[b * hidden_size + i]);
        }
    }

    free(gates);
}

/* ================================================================== */
/*  GRU Cell                                                           */
/* ================================================================== */

void hala_layer_gru_cell(const double *x, const double *h_prev,
                          const double *Wih, const double *Whh,
                          const double *bias_ih, const double *bias_hh,
                          double *h_out,
                          int batch, int input_size, int hidden_size)
{
    /* gates: r, z, n  (3 * hidden_size) */
    int gs = 3 * hidden_size;

    for (int b = 0; b < batch; b++) {
        double *ih_gates = (double *)calloc(gs, sizeof(double));
        double *hh_gates = (double *)calloc(gs, sizeof(double));
        if (!ih_gates || !hh_gates) { free(ih_gates); free(hh_gates); return; }

        /* ih_gates = Wih @ x + bias_ih */
        for (int j = 0; j < gs; j++) {
            double sum = bias_ih ? bias_ih[j] : 0;
            for (int i = 0; i < input_size; i++)
                sum += Wih[j * input_size + i] * x[b * input_size + i];
            ih_gates[j] = sum;
        }

        /* hh_gates = Whh @ h + bias_hh */
        for (int j = 0; j < gs; j++) {
            double sum = bias_hh ? bias_hh[j] : 0;
            for (int i = 0; i < hidden_size; i++)
                sum += Whh[j * hidden_size + i] * h_prev[b * hidden_size + i];
            hh_gates[j] = sum;
        }

        /* r = sigmoid(ih_r + hh_r), z = sigmoid(ih_z + hh_z) */
        double *r = (double *)malloc(hidden_size * sizeof(double));
        double *z = (double *)malloc(hidden_size * sizeof(double));
        if (!r || !z) { free(ih_gates); free(hh_gates); free(r); free(z); return; }

        for (int i = 0; i < hidden_size; i++) {
            r[i] = 1.0 / (1.0 + exp(-(ih_gates[i] + hh_gates[i])));
            z[i] = 1.0 / (1.0 + exp(-(ih_gates[hidden_size + i] + hh_gates[hidden_size + i])));
        }

        /* n = tanh(ih_n + r * hh_n) */
        for (int i = 0; i < hidden_size; i++) {
            double n = tanh(ih_gates[2 * hidden_size + i] +
                           r[i] * hh_gates[2 * hidden_size + i]);
            h_out[b * hidden_size + i] = (1.0 - z[i]) * n + z[i] * h_prev[b * hidden_size + i];
        }

        free(ih_gates); free(hh_gates); free(r); free(z);
    }
}

/* ================================================================== */
/*  Scaled Dot-Product Attention                                       */
/* ================================================================== */

void hala_layer_scaled_dot_attention(const double *Q, const double *K, const double *V,
                                      double *out, int batch, int heads,
                                      int seq_len, int d_k, const double *mask)
{
    double scale = 1.0 / sqrt((double)d_k);
    int bh = batch * heads;

    for (int bhi = 0; bhi < bh; bhi++) {
        const double *q = Q + bhi * seq_len * d_k;
        const double *k = K + bhi * seq_len * d_k;
        const double *v = V + bhi * seq_len * d_k;
        double *o = out + bhi * seq_len * d_k;

        /* Attention scores: QK^T / sqrt(d_k) */
        double *scores = (double *)malloc(seq_len * seq_len * sizeof(double));
        if (!scores) return;

        for (int i = 0; i < seq_len; i++) {
            for (int j = 0; j < seq_len; j++) {
                double dot = 0;
                for (int d = 0; d < d_k; d++)
                    dot += q[i * d_k + d] * k[j * d_k + d];
                scores[i * seq_len + j] = dot * scale;
            }
        }

        /* Apply mask */
        if (mask) {
            for (int i = 0; i < seq_len * seq_len; i++)
                if (mask[i] == 0) scores[i] = -1e9;
        }

        /* Softmax per row */
        for (int i = 0; i < seq_len; i++) {
            double *row = scores + i * seq_len;
            double max_val = row[0];
            for (int j = 1; j < seq_len; j++)
                if (row[j] > max_val) max_val = row[j];
            double sum = 0;
            for (int j = 0; j < seq_len; j++) {
                row[j] = exp(row[j] - max_val);
                sum += row[j];
            }
            for (int j = 0; j < seq_len; j++)
                row[j] /= sum;
        }

        /* Output = scores @ V */
        for (int i = 0; i < seq_len; i++) {
            for (int d = 0; d < d_k; d++) {
                double sum = 0;
                for (int j = 0; j < seq_len; j++)
                    sum += scores[i * seq_len + j] * v[j * d_k + d];
                o[i * d_k + d] = sum;
            }
        }

        free(scores);
    }
}

/* ================================================================== */
/*  Multi-Head Attention                                               */
/* ================================================================== */

void hala_layer_multihead_attention(const double *Q, const double *K, const double *V,
                                     const double *Wq, const double *Wk,
                                     const double *Wv, const double *Wo,
                                     double *out, int batch, int seq_len,
                                     int d_model, int n_heads)
{
    int d_k = d_model / n_heads;
    int total = batch * seq_len * d_model;

    double *Qp = (double *)malloc(total * sizeof(double));
    double *Kp = (double *)malloc(total * sizeof(double));
    double *Vp = (double *)malloc(total * sizeof(double));
    double *attn_out = (double *)malloc(total * sizeof(double));
    if (!Qp || !Kp || !Vp || !attn_out) {
        free(Qp); free(Kp); free(Vp); free(attn_out);
        return;
    }

    /* Project: Qp = Q @ Wq^T, etc. */
    for (int b = 0; b < batch; b++) {
        for (int s = 0; s < seq_len; s++) {
            const double *qi = Q + (b * seq_len + s) * d_model;
            const double *ki = K + (b * seq_len + s) * d_model;
            const double *vi = V + (b * seq_len + s) * d_model;
            double *qo = Qp + (b * seq_len + s) * d_model;
            double *ko = Kp + (b * seq_len + s) * d_model;
            double *vo = Vp + (b * seq_len + s) * d_model;
            for (int j = 0; j < d_model; j++) {
                double sq = 0, sk = 0, sv = 0;
                for (int i = 0; i < d_model; i++) {
                    sq += qi[i] * Wq[j * d_model + i];
                    sk += ki[i] * Wk[j * d_model + i];
                    sv += vi[i] * Wv[j * d_model + i];
                }
                qo[j] = sq; ko[j] = sk; vo[j] = sv;
            }
        }
    }

    /* Reshape to (batch*heads, seq_len, d_k) and apply attention */
    /* For simplicity, we treat the projected data as already in head format */
    hala_layer_scaled_dot_attention(Qp, Kp, Vp, attn_out,
                                    batch, n_heads, seq_len, d_k, NULL);

    /* Output projection: out = attn_out @ Wo^T */
    for (int b = 0; b < batch; b++) {
        for (int s = 0; s < seq_len; s++) {
            const double *ai = attn_out + (b * seq_len + s) * d_model;
            double *oi = out + (b * seq_len + s) * d_model;
            for (int j = 0; j < d_model; j++) {
                double sum = 0;
                for (int i = 0; i < d_model; i++)
                    sum += ai[i] * Wo[j * d_model + i];
                oi[j] = sum;
            }
        }
    }

    free(Qp); free(Kp); free(Vp); free(attn_out);
}
