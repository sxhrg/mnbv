/**
 * hala_nn_layers.h - Deep Learning Layers for HaLa
 *
 * Implements modern neural network layers with autograd integration:
 *   - Convolutional layers (Conv1D/2D/3D)
 *   - Pooling layers (Max/Average/Global)
 *   - Normalization layers (BatchNorm/LayerNorm/GroupNorm)
 *   - Activation functions (ReLU/GELU/Swish/Mish)
 *   - Dropout and regularization
 *   - Attention mechanisms (Self-Attention/Multi-Head)
 *   - Transformer blocks
 *
 * All layers support:
 *   - Forward and backward passes via autograd
 *   - Mixed precision training (FP16/FP32)
 *   - CUDA acceleration (when available)
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_NN_LAYERS_H
#define HALA_NN_LAYERS_H

#include "../autograd/hala_autograd.h"
#include "../include/hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Convolutional Layers                                               */
/* ================================================================== */

typedef struct {
    hala_tensor_t* weight;      /* [out_channels, in_channels, kernel_size] */
    hala_tensor_t* bias;        /* [out_channels] or NULL */
    int32_t in_channels;
    int32_t out_channels;
    int32_t kernel_size;
    int32_t stride;
    int32_t padding;
    int32_t dilation;
    int32_t groups;
    bool use_bias;
} hala_conv1d_t;

HALA_EXPORT hala_conv1d_t* hala_conv1d_create(
    int32_t in_channels,
    int32_t out_channels,
    int32_t kernel_size,
    int32_t stride,
    int32_t padding,
    int32_t dilation,
    int32_t groups,
    bool use_bias
);

HALA_EXPORT hala_tensor_t* hala_conv1d_forward(
    hala_conv1d_t* layer,
    hala_tensor_t* input    /* [batch, in_channels, length] */
);

HALA_EXPORT void hala_conv1d_destroy(hala_conv1d_t* layer);

/* ── Conv2D ────────────────────────────────────────────────────── */

typedef struct {
    hala_tensor_t* weight;      /* [out_channels, in_channels, kH, kW] */
    hala_tensor_t* bias;        /* [out_channels] or NULL */
    int32_t in_channels;
    int32_t out_channels;
    int32_t kernel_h;
    int32_t kernel_w;
    int32_t stride_h;
    int32_t stride_w;
    int32_t padding_h;
    int32_t padding_w;
    int32_t dilation_h;
    int32_t dilation_w;
    int32_t groups;
    bool use_bias;
} hala_conv2d_t;

HALA_EXPORT hala_conv2d_t* hala_conv2d_create(
    int32_t in_channels,
    int32_t out_channels,
    int32_t kernel_h,
    int32_t kernel_w,
    int32_t stride_h,
    int32_t stride_w,
    int32_t padding_h,
    int32_t padding_w,
    int32_t dilation_h,
    int32_t dilation_w,
    int32_t groups,
    bool use_bias
);

HALA_EXPORT hala_tensor_t* hala_conv2d_forward(
    hala_conv2d_t* layer,
    hala_tensor_t* input    /* [batch, in_channels, height, width] */
);

HALA_EXPORT void hala_conv2d_destroy(hala_conv2d_t* layer);

/* ── Conv3D ────────────────────────────────────────────────────── */

typedef struct {
    hala_tensor_t* weight;      /* [out_channels, in_channels, kD, kH, kW] */
    hala_tensor_t* bias;        /* [out_channels] or NULL */
    int32_t in_channels;
    int32_t out_channels;
    int32_t kernel_d, kernel_h, kernel_w;
    int32_t stride_d, stride_h, stride_w;
    int32_t padding_d, padding_h, padding_w;
    int32_t dilation_d, dilation_h, dilation_w;
    int32_t groups;
    bool use_bias;
} hala_conv3d_t;

HALA_EXPORT hala_conv3d_t* hala_conv3d_create(
    int32_t in_channels, int32_t out_channels,
    int32_t kernel_d, int32_t kernel_h, int32_t kernel_w,
    int32_t stride_d, int32_t stride_h, int32_t stride_w,
    int32_t padding_d, int32_t padding_h, int32_t padding_w,
    int32_t dilation_d, int32_t dilation_h, int32_t dilation_w,
    int32_t groups, bool use_bias
);

HALA_EXPORT hala_tensor_t* hala_conv3d_forward(
    hala_conv3d_t* layer,
    hala_tensor_t* input    /* [batch, in_channels, depth, height, width] */
);

HALA_EXPORT void hala_conv3d_destroy(hala_conv3d_t* layer);

/* ================================================================== */
/*  Pooling Layers                                                     */
/* ================================================================== */

typedef enum {
    HALA_POOL_MAX = 0,
    HALA_POOL_AVG = 1,
    HALA_POOL_GLOBAL_MAX = 2,
    HALA_POOL_GLOBAL_AVG = 3
} hala_pool_type_t;

typedef struct {
    hala_pool_type_t type;
    int32_t kernel_size;
    int32_t stride;
    int32_t padding;
} hala_pool1d_t;

HALA_EXPORT hala_pool1d_t* hala_pool1d_create(
    hala_pool_type_t type,
    int32_t kernel_size,
    int32_t stride,
    int32_t padding
);

HALA_EXPORT hala_tensor_t* hala_pool1d_forward(
    hala_pool1d_t* layer,
    hala_tensor_t* input    /* [batch, channels, length] */
);

HALA_EXPORT void hala_pool1d_destroy(hala_pool1d_t* layer);

/* ── Pool2D ────────────────────────────────────────────────────── */

typedef struct {
    hala_pool_type_t type;
    int32_t kernel_h, kernel_w;
    int32_t stride_h, stride_w;
    int32_t padding_h, padding_w;
} hala_pool2d_t;

HALA_EXPORT hala_pool2d_t* hala_pool2d_create(
    hala_pool_type_t type,
    int32_t kernel_h, int32_t kernel_w,
    int32_t stride_h, int32_t stride_w,
    int32_t padding_h, int32_t padding_w
);

HALA_EXPORT hala_tensor_t* hala_pool2d_forward(
    hala_pool2d_t* layer,
    hala_tensor_t* input    /* [batch, channels, height, width] */
);

HALA_EXPORT void hala_pool2d_destroy(hala_pool2d_t* layer);

/* ================================================================== */
/*  Normalization Layers                                               */
/* ================================================================== */

/* ── Batch Normalization ───────────────────────────────────────── */

typedef struct {
    int32_t num_features;
    double eps;
    double momentum;
    bool affine;
    bool track_running_stats;

    hala_tensor_t* weight;          /* [num_features] gamma */
    hala_tensor_t* bias;            /* [num_features] beta */
    hala_array_t* running_mean;     /* [num_features] */
    hala_array_t* running_var;      /* [num_features] */
    int64_t num_batches_tracked;
    bool training;
} hala_batchnorm_t;

HALA_EXPORT hala_batchnorm_t* hala_batchnorm_create(
    int32_t num_features,
    double eps,
    double momentum,
    bool affine,
    bool track_running_stats
);

HALA_EXPORT hala_tensor_t* hala_batchnorm_forward(
    hala_batchnorm_t* layer,
    hala_tensor_t* input    /* [batch, num_features, ...] */
);

HALA_EXPORT void hala_batchnorm_set_training(hala_batchnorm_t* layer, bool training);
HALA_EXPORT void hala_batchnorm_destroy(hala_batchnorm_t* layer);

/* ── Layer Normalization ───────────────────────────────────────── */

typedef struct {
    int32_t* normalized_shape;
    int32_t normalized_ndim;
    double eps;
    bool elementwise_affine;

    hala_tensor_t* weight;          /* [normalized_shape] */
    hala_tensor_t* bias;            /* [normalized_shape] */
} hala_layernorm_t;

HALA_EXPORT hala_layernorm_t* hala_layernorm_create(
    const int32_t* normalized_shape,
    int32_t normalized_ndim,
    double eps,
    bool elementwise_affine
);

HALA_EXPORT hala_tensor_t* hala_layernorm_forward(
    hala_layernorm_t* layer,
    hala_tensor_t* input
);

HALA_EXPORT void hala_layernorm_destroy(hala_layernorm_t* layer);

/* ── Group Normalization ───────────────────────────────────────── */

typedef struct {
    int32_t num_groups;
    int32_t num_channels;
    double eps;
    bool affine;

    hala_tensor_t* weight;          /* [num_channels] */
    hala_tensor_t* bias;            /* [num_channels] */
} hala_groupnorm_t;

HALA_EXPORT hala_groupnorm_t* hala_groupnorm_create(
    int32_t num_groups,
    int32_t num_channels,
    double eps,
    bool affine
);

HALA_EXPORT hala_tensor_t* hala_groupnorm_forward(
    hala_groupnorm_t* layer,
    hala_tensor_t* input    /* [batch, num_channels, ...] */
);

HALA_EXPORT void hala_groupnorm_destroy(hala_groupnorm_t* layer);

/* ================================================================== */
/*  Activation Functions                                               */
/* ================================================================== */

HALA_EXPORT hala_tensor_t* hala_relu(hala_tensor_t* input);
HALA_EXPORT hala_tensor_t* hala_leaky_relu(hala_tensor_t* input, double negative_slope);
HALA_EXPORT hala_tensor_t* hala_gelu(hala_tensor_t* input);
HALA_EXPORT hala_tensor_t* hala_swish(hala_tensor_t* input);
HALA_EXPORT hala_tensor_t* hala_mish(hala_tensor_t* input);
HALA_EXPORT hala_tensor_t* hala_silu(hala_tensor_t* input);  /* Same as Swish */
HALA_EXPORT hala_tensor_t* hala_softmax(hala_tensor_t* input, int32_t dim);
HALA_EXPORT hala_tensor_t* hala_log_softmax(hala_tensor_t* input, int32_t dim);

/* ================================================================== */
/*  Dropout and Regularization                                         */
/* ================================================================== */

typedef struct {
    double p;               /* dropout probability */
    bool training;
    uint64_t seed;
} hala_dropout_t;

HALA_EXPORT hala_dropout_t* hala_dropout_create(double p);

HALA_EXPORT hala_tensor_t* hala_dropout_forward(
    hala_dropout_t* layer,
    hala_tensor_t* input
);

HALA_EXPORT void hala_dropout_set_training(hala_dropout_t* layer, bool training);
HALA_EXPORT void hala_dropout_destroy(hala_dropout_t* layer);

/* ================================================================== */
/*  Attention Mechanisms                                               */
/* ================================================================== */

/* ── Self-Attention ────────────────────────────────────────────── */

typedef struct {
    int32_t embed_dim;
    int32_t num_heads;
    double dropout;
    bool bias;

    hala_tensor_t* q_proj_weight;   /* [embed_dim, embed_dim] */
    hala_tensor_t* k_proj_weight;   /* [embed_dim, embed_dim] */
    hala_tensor_t* v_proj_weight;   /* [embed_dim, embed_dim] */
    hala_tensor_t* out_proj_weight; /* [embed_dim, embed_dim] */

    hala_tensor_t* q_proj_bias;     /* [embed_dim] or NULL */
    hala_tensor_t* k_proj_bias;     /* [embed_dim] or NULL */
    hala_tensor_t* v_proj_bias;     /* [embed_dim] or NULL */
    hala_tensor_t* out_proj_bias;   /* [embed_dim] or NULL */

    hala_dropout_t* attn_dropout;
    hala_dropout_t* out_dropout;
} hala_multihead_attention_t;

HALA_EXPORT hala_multihead_attention_t* hala_multihead_attention_create(
    int32_t embed_dim,
    int32_t num_heads,
    double dropout,
    bool bias
);

HALA_EXPORT hala_tensor_t* hala_multihead_attention_forward(
    hala_multihead_attention_t* layer,
    hala_tensor_t* query,       /* [batch, seq_len, embed_dim] */
    hala_tensor_t* key,         /* [batch, seq_len, embed_dim] */
    hala_tensor_t* value,       /* [batch, seq_len, embed_dim] */
    hala_tensor_t* attn_mask    /* [seq_len, seq_len] or NULL */
);

HALA_EXPORT void hala_multihead_attention_destroy(hala_multihead_attention_t* layer);

/* ================================================================== */
/*  Transformer Block                                                  */
/* ================================================================== */

typedef struct {
    int32_t d_model;
    int32_t nhead;
    int32_t dim_feedforward;
    double dropout;

    hala_multihead_attention_t* self_attn;
    hala_layernorm_t* norm1;
    hala_layernorm_t* norm2;

    hala_tensor_t* linear1_weight;  /* [dim_feedforward, d_model] */
    hala_tensor_t* linear1_bias;    /* [dim_feedforward] */
    hala_tensor_t* linear2_weight;  /* [d_model, dim_feedforward] */
    hala_tensor_t* linear2_bias;    /* [d_model] */

    hala_dropout_t* dropout1;
    hala_dropout_t* dropout2;
    hala_dropout_t* dropout3;
} hala_transformer_encoder_layer_t;

HALA_EXPORT hala_transformer_encoder_layer_t* hala_transformer_encoder_layer_create(
    int32_t d_model,
    int32_t nhead,
    int32_t dim_feedforward,
    double dropout
);

HALA_EXPORT hala_tensor_t* hala_transformer_encoder_layer_forward(
    hala_transformer_encoder_layer_t* layer,
    hala_tensor_t* src,         /* [batch, seq_len, d_model] */
    hala_tensor_t* src_mask     /* [seq_len, seq_len] or NULL */
);

HALA_EXPORT void hala_transformer_encoder_layer_destroy(hala_transformer_encoder_layer_t* layer);

/* ================================================================== */
/*  Linear Layer                                                       */
/* ================================================================== */

typedef struct {
    hala_tensor_t* weight;      /* [out_features, in_features] */
    hala_tensor_t* bias;        /* [out_features] or NULL */
    int32_t in_features;
    int32_t out_features;
    bool use_bias;
} hala_linear_t;

HALA_EXPORT hala_linear_t* hala_linear_create(
    int32_t in_features,
    int32_t out_features,
    bool use_bias
);

HALA_EXPORT hala_tensor_t* hala_linear_forward(
    hala_linear_t* layer,
    hala_tensor_t* input    /* [..., in_features] */
);

HALA_EXPORT void hala_linear_destroy(hala_linear_t* layer);

/* ================================================================== */
/*  Embedding Layer                                                    */
/* ================================================================== */

typedef struct {
    hala_tensor_t* weight;      /* [num_embeddings, embedding_dim] */
    int32_t num_embeddings;
    int32_t embedding_dim;
    int32_t padding_idx;        /* -1 if no padding */
} hala_embedding_t;

HALA_EXPORT hala_embedding_t* hala_embedding_create(
    int32_t num_embeddings,
    int32_t embedding_dim,
    int32_t padding_idx
);

HALA_EXPORT hala_tensor_t* hala_embedding_forward(
    hala_embedding_t* layer,
    hala_tensor_t* input    /* [...] integer indices */
);

HALA_EXPORT void hala_embedding_destroy(hala_embedding_t* layer);

#ifdef __cplusplus
}
#endif

#endif /* HALA_NN_LAYERS_H */
