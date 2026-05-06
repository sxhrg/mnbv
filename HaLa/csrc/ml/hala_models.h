/**
 * hala_models.h - Pre-built Model Architectures for HaLa
 *
 * Implements popular deep learning architectures:
 *   - ResNet (18, 34, 50, 101, 152)
 *   - VGG (11, 13, 16, 19)
 *   - MobileNet (V1, V2, V3)
 *   - EfficientNet (B0-B7)
 *   - Vision Transformer (ViT)
 *   - DenseNet
 *   - Inception
 *
 * All models support:
 *   - Pretrained weights loading
 *   - Transfer learning
 *   - Custom number of classes
 *   - Mixed precision training
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_MODELS_H
#define HALA_MODELS_H

#include "hala_nn_layers.h"
#include "../autograd/hala_autograd.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  ResNet Architecture                                                */
/* ================================================================== */

typedef enum {
    HALA_RESNET_18 = 0,
    HALA_RESNET_34,
    HALA_RESNET_50,
    HALA_RESNET_101,
    HALA_RESNET_152
} hala_resnet_variant_t;

typedef struct {
    hala_conv2d_t* conv;
    hala_batchnorm_t* bn;
    bool downsample;
    hala_conv2d_t* downsample_conv;
    hala_batchnorm_t* downsample_bn;
    int32_t stride;
} hala_resnet_block_t;

typedef struct {
    hala_resnet_variant_t variant;
    int32_t num_classes;

    /* Initial layers */
    hala_conv2d_t* conv1;
    hala_batchnorm_t* bn1;
    hala_pool2d_t* maxpool;

    /* Residual blocks */
    hala_resnet_block_t** layer1;
    hala_resnet_block_t** layer2;
    hala_resnet_block_t** layer3;
    hala_resnet_block_t** layer4;
    int32_t num_blocks_layer1;
    int32_t num_blocks_layer2;
    int32_t num_blocks_layer3;
    int32_t num_blocks_layer4;

    /* Final layers */
    hala_pool2d_t* avgpool;
    hala_linear_t* fc;
} hala_resnet_t;

HALA_EXPORT hala_resnet_t* hala_resnet_create(
    hala_resnet_variant_t variant,
    int32_t num_classes,
    bool pretrained
);

HALA_EXPORT hala_tensor_t* hala_resnet_forward(
    hala_resnet_t* model,
    hala_tensor_t* input    /* [batch, 3, 224, 224] */
);

HALA_EXPORT void hala_resnet_destroy(hala_resnet_t* model);

/* ================================================================== */
/*  VGG Architecture                                                   */
/* ================================================================== */

typedef enum {
    HALA_VGG_11 = 0,
    HALA_VGG_13,
    HALA_VGG_16,
    HALA_VGG_19
} hala_vgg_variant_t;

typedef struct {
    hala_vgg_variant_t variant;
    int32_t num_classes;
    bool batch_norm;

    /* Feature extraction layers */
    hala_conv2d_t** conv_layers;
    hala_batchnorm_t** bn_layers;
    hala_pool2d_t** pool_layers;
    int32_t num_conv_layers;
    int32_t num_pool_layers;

    /* Classifier */
    hala_linear_t* fc1;
    hala_linear_t* fc2;
    hala_linear_t* fc3;
    hala_dropout_t* dropout1;
    hala_dropout_t* dropout2;
} hala_vgg_t;

HALA_EXPORT hala_vgg_t* hala_vgg_create(
    hala_vgg_variant_t variant,
    int32_t num_classes,
    bool batch_norm,
    bool pretrained
);

HALA_EXPORT hala_tensor_t* hala_vgg_forward(
    hala_vgg_t* model,
    hala_tensor_t* input    /* [batch, 3, 224, 224] */
);

HALA_EXPORT void hala_vgg_destroy(hala_vgg_t* model);

/* ================================================================== */
/*  MobileNet Architecture                                             */
/* ================================================================== */

typedef enum {
    HALA_MOBILENET_V1 = 0,
    HALA_MOBILENET_V2,
    HALA_MOBILENET_V3_SMALL,
    HALA_MOBILENET_V3_LARGE
} hala_mobilenet_variant_t;

/* Depthwise Separable Convolution */
typedef struct {
    hala_conv2d_t* depthwise;
    hala_batchnorm_t* bn1;
    hala_conv2d_t* pointwise;
    hala_batchnorm_t* bn2;
} hala_depthwise_separable_conv_t;

/* Inverted Residual Block (MobileNetV2) */
typedef struct {
    hala_conv2d_t* expand;
    hala_batchnorm_t* bn1;
    hala_conv2d_t* depthwise;
    hala_batchnorm_t* bn2;
    hala_conv2d_t* project;
    hala_batchnorm_t* bn3;
    bool use_residual;
    int32_t expand_ratio;
} hala_inverted_residual_t;

typedef struct {
    hala_mobilenet_variant_t variant;
    int32_t num_classes;
    double width_mult;

    /* Initial layers */
    hala_conv2d_t* conv1;
    hala_batchnorm_t* bn1;

    /* Blocks */
    void** blocks;  /* Can be depthwise_separable or inverted_residual */
    int32_t num_blocks;

    /* Final layers */
    hala_pool2d_t* avgpool;
    hala_linear_t* fc;
} hala_mobilenet_t;

HALA_EXPORT hala_mobilenet_t* hala_mobilenet_create(
    hala_mobilenet_variant_t variant,
    int32_t num_classes,
    double width_mult,
    bool pretrained
);

HALA_EXPORT hala_tensor_t* hala_mobilenet_forward(
    hala_mobilenet_t* model,
    hala_tensor_t* input    /* [batch, 3, 224, 224] */
);

HALA_EXPORT void hala_mobilenet_destroy(hala_mobilenet_t* model);

/* ================================================================== */
/*  EfficientNet Architecture                                          */
/* ================================================================== */

typedef enum {
    HALA_EFFICIENTNET_B0 = 0,
    HALA_EFFICIENTNET_B1,
    HALA_EFFICIENTNET_B2,
    HALA_EFFICIENTNET_B3,
    HALA_EFFICIENTNET_B4,
    HALA_EFFICIENTNET_B5,
    HALA_EFFICIENTNET_B6,
    HALA_EFFICIENTNET_B7
} hala_efficientnet_variant_t;

/* MBConv Block with Squeeze-and-Excitation */
typedef struct {
    hala_conv2d_t* expand;
    hala_batchnorm_t* bn1;
    hala_conv2d_t* depthwise;
    hala_batchnorm_t* bn2;

    /* Squeeze-and-Excitation */
    hala_pool2d_t* se_pool;
    hala_conv2d_t* se_reduce;
    hala_conv2d_t* se_expand;

    hala_conv2d_t* project;
    hala_batchnorm_t* bn3;

    bool use_residual;
    int32_t expand_ratio;
    double se_ratio;
} hala_mbconv_block_t;

typedef struct {
    hala_efficientnet_variant_t variant;
    int32_t num_classes;
    double width_mult;
    double depth_mult;
    int32_t resolution;

    /* Initial layers */
    hala_conv2d_t* conv_stem;
    hala_batchnorm_t* bn_stem;

    /* MBConv blocks */
    hala_mbconv_block_t** blocks;
    int32_t num_blocks;

    /* Head */
    hala_conv2d_t* conv_head;
    hala_batchnorm_t* bn_head;
    hala_pool2d_t* avgpool;
    hala_dropout_t* dropout;
    hala_linear_t* fc;
} hala_efficientnet_t;

HALA_EXPORT hala_efficientnet_t* hala_efficientnet_create(
    hala_efficientnet_variant_t variant,
    int32_t num_classes,
    bool pretrained
);

HALA_EXPORT hala_tensor_t* hala_efficientnet_forward(
    hala_efficientnet_t* model,
    hala_tensor_t* input    /* [batch, 3, resolution, resolution] */
);

HALA_EXPORT void hala_efficientnet_destroy(hala_efficientnet_t* model);

/* ================================================================== */
/*  Vision Transformer (ViT)                                           */
/* ================================================================== */

typedef enum {
    HALA_VIT_TINY = 0,      /* Tiny: 5M params */
    HALA_VIT_SMALL,         /* Small: 22M params */
    HALA_VIT_BASE,          /* Base: 86M params */
    HALA_VIT_LARGE,         /* Large: 307M params */
    HALA_VIT_HUGE           /* Huge: 632M params */
} hala_vit_variant_t;

typedef struct {
    hala_vit_variant_t variant;
    int32_t num_classes;
    int32_t image_size;
    int32_t patch_size;
    int32_t num_layers;
    int32_t hidden_dim;
    int32_t mlp_dim;
    int32_t num_heads;
    double dropout;

    /* Patch embedding */
    hala_conv2d_t* patch_embed;

    /* Position embedding */
    hala_tensor_t* pos_embedding;   /* [1, num_patches + 1, hidden_dim] */
    hala_tensor_t* cls_token;       /* [1, 1, hidden_dim] */

    /* Transformer encoder */
    hala_transformer_encoder_layer_t** encoder_layers;

    /* Classification head */
    hala_layernorm_t* norm;
    hala_linear_t* head;
} hala_vit_t;

HALA_EXPORT hala_vit_t* hala_vit_create(
    hala_vit_variant_t variant,
    int32_t num_classes,
    int32_t image_size,
    int32_t patch_size,
    bool pretrained
);

HALA_EXPORT hala_tensor_t* hala_vit_forward(
    hala_vit_t* model,
    hala_tensor_t* input    /* [batch, 3, image_size, image_size] */
);

HALA_EXPORT void hala_vit_destroy(hala_vit_t* model);

/* ================================================================== */
/*  DenseNet Architecture                                              */
/* ================================================================== */

typedef enum {
    HALA_DENSENET_121 = 0,
    HALA_DENSENET_169,
    HALA_DENSENET_201,
    HALA_DENSENET_264
} hala_densenet_variant_t;

typedef struct {
    hala_batchnorm_t* bn;
    hala_conv2d_t* conv;
    int32_t growth_rate;
} hala_dense_layer_t;

typedef struct {
    hala_dense_layer_t** layers;
    int32_t num_layers;
    int32_t growth_rate;
} hala_dense_block_t;

typedef struct {
    hala_batchnorm_t* bn;
    hala_conv2d_t* conv;
    hala_pool2d_t* pool;
} hala_transition_layer_t;

typedef struct {
    hala_densenet_variant_t variant;
    int32_t num_classes;
    int32_t growth_rate;

    /* Initial layers */
    hala_conv2d_t* conv1;
    hala_batchnorm_t* bn1;
    hala_pool2d_t* maxpool;

    /* Dense blocks and transitions */
    hala_dense_block_t** dense_blocks;
    hala_transition_layer_t** transitions;
    int32_t num_blocks;

    /* Final layers */
    hala_batchnorm_t* bn_final;
    hala_pool2d_t* avgpool;
    hala_linear_t* fc;
} hala_densenet_t;

HALA_EXPORT hala_densenet_t* hala_densenet_create(
    hala_densenet_variant_t variant,
    int32_t num_classes,
    bool pretrained
);

HALA_EXPORT hala_tensor_t* hala_densenet_forward(
    hala_densenet_t* model,
    hala_tensor_t* input    /* [batch, 3, 224, 224] */
);

HALA_EXPORT void hala_densenet_destroy(hala_densenet_t* model);

/* ================================================================== */
/*  Inception Architecture                                             */
/* ================================================================== */

typedef struct {
    /* 1x1 branch */
    hala_conv2d_t* branch1_conv;
    hala_batchnorm_t* branch1_bn;

    /* 1x1 -> 3x3 branch */
    hala_conv2d_t* branch2_conv1;
    hala_batchnorm_t* branch2_bn1;
    hala_conv2d_t* branch2_conv2;
    hala_batchnorm_t* branch2_bn2;

    /* 1x1 -> 5x5 branch */
    hala_conv2d_t* branch3_conv1;
    hala_batchnorm_t* branch3_bn1;
    hala_conv2d_t* branch3_conv2;
    hala_batchnorm_t* branch3_bn2;

    /* 3x3 pool -> 1x1 branch */
    hala_pool2d_t* branch4_pool;
    hala_conv2d_t* branch4_conv;
    hala_batchnorm_t* branch4_bn;
} hala_inception_module_t;

typedef struct {
    int32_t num_classes;

    /* Initial layers */
    hala_conv2d_t* conv1;
    hala_batchnorm_t* bn1;
    hala_pool2d_t* maxpool1;

    hala_conv2d_t* conv2;
    hala_batchnorm_t* bn2;
    hala_conv2d_t* conv3;
    hala_batchnorm_t* bn3;
    hala_pool2d_t* maxpool2;

    /* Inception modules */
    hala_inception_module_t** inception_modules;
    int32_t num_modules;

    /* Final layers */
    hala_pool2d_t* avgpool;
    hala_dropout_t* dropout;
    hala_linear_t* fc;
} hala_inception_v3_t;

HALA_EXPORT hala_inception_v3_t* hala_inception_v3_create(
    int32_t num_classes,
    bool pretrained
);

HALA_EXPORT hala_tensor_t* hala_inception_v3_forward(
    hala_inception_v3_t* model,
    hala_tensor_t* input    /* [batch, 3, 299, 299] */
);

HALA_EXPORT void hala_inception_v3_destroy(hala_inception_v3_t* model);

/* ================================================================== */
/*  Model Utilities                                                    */
/* ================================================================== */

/**
 * Load pretrained weights from file
 */
HALA_EXPORT hala_status_t hala_model_load_weights(
    void* model,
    const char* filepath
);

/**
 * Save model weights to file
 */
HALA_EXPORT hala_status_t hala_model_save_weights(
    const void* model,
    const char* filepath
);

/**
 * Set model to training mode
 */
HALA_EXPORT void hala_model_train(void* model);

/**
 * Set model to evaluation mode
 */
HALA_EXPORT void hala_model_eval(void* model);

/**
 * Get all trainable parameters from a model
 */
HALA_EXPORT hala_status_t hala_model_parameters(
    void* model,
    hala_tensor_t*** params_out,
    int32_t* num_params_out
);

/**
 * Count total number of parameters
 */
HALA_EXPORT int64_t hala_model_count_parameters(
    void* model,
    bool trainable_only
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_MODELS_H */
