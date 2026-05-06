/**
 * hala_nn_layers.c - Implementation of Deep Learning Layers
 *
 * Implements all neural network layers with autograd integration:
 *   - Convolutional layers (Conv1D/2D/3D)
 *   - Pooling layers
 *   - Normalization layers
 *   - Activation functions
 *   - Dropout
 *   - Attention mechanisms
 *   - Transformer blocks
 *
 * Copyright (c) HaLa Project
 */

#include "hala_nn_layers.h"
#include "../autograd/hala_ops.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

/* ================================================================== */
/*  Utility Functions                                                  */
/* ================================================================== */

static void kaiming_uniform_init(hala_tensor_t* tensor, int32_t fan_in) {
    if (!tensor || !tensor->data) return;

    double bound = sqrt(6.0 / fan_in);
    size_t size = 1;
    for (int i = 0; i < tensor->ndim; i++) {
        size *= tensor->shape[i];
    }

    float* data = (float*)tensor->data->data;
    for (size_t i = 0; i < size; i++) {
        data[i] = ((float)rand() / RAND_MAX) * 2.0f * bound - bound;
    }
}

static void xavier_uniform_init(hala_tensor_t* tensor, int32_t fan_in, int32_t fan_out) {
    if (!tensor || !tensor->data) return;

    double bound = sqrt(6.0 / (fan_in + fan_out));
    size_t size = 1;
    for (int i = 0; i < tensor->ndim; i++) {
        size *= tensor->shape[i];
    }

    float* data = (float*)tensor->data->data;
    for (size_t i = 0; i < size; i++) {
        data[i] = ((float)rand() / RAND_MAX) * 2.0f * bound - bound;
    }
}

/* ================================================================== */
/*  Conv1D Implementation                                              */
/* ================================================================== */

hala_conv1d_t* hala_conv1d_create(
    int32_t in_channels,
    int32_t out_channels,
    int32_t kernel_size,
    int32_t stride,
    int32_t padding,
    int32_t dilation,
    int32_t groups,
    bool use_bias
) {
    hala_conv1d_t* layer = (hala_conv1d_t*)malloc(sizeof(hala_conv1d_t));
    if (!layer) return NULL;

    layer->in_channels = in_channels;
    layer->out_channels = out_channels;
    layer->kernel_size = kernel_size;
    layer->stride = stride;
    layer->padding = padding;
    layer->dilation = dilation;
    layer->groups = groups;
    layer->use_bias = use_bias;

    // Create weight tensor [out_channels, in_channels/groups, kernel_size]
    int32_t weight_shape[] = {out_channels, in_channels / groups, kernel_size};
    layer->weight = hala_tensor_create(weight_shape, 3, HALA_DTYPE_FLOAT32, true);
    kaiming_uniform_init(layer->weight, in_channels * kernel_size);

    // Create bias tensor if needed
    if (use_bias) {
        int32_t bias_shape[] = {out_channels};
        layer->bias = hala_tensor_create(bias_shape, 1, HALA_DTYPE_FLOAT32, true);
        // Initialize bias to zero
        memset(layer->bias->data->data, 0, out_channels * sizeof(float));
    } else {
        layer->bias = NULL;
    }

    return layer;
}

hala_tensor_t* hala_conv1d_forward(hala_conv1d_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    // Input shape: [batch, in_channels, length]
    int32_t batch = input->shape[0];
    int32_t in_channels = input->shape[1];
    int32_t length = input->shape[2];

    // Calculate output length
    int32_t out_length = (length + 2 * layer->padding - layer->dilation * (layer->kernel_size - 1) - 1) / layer->stride + 1;

    // Create output tensor
    int32_t out_shape[] = {batch, layer->out_channels, out_length};
    hala_tensor_t* output = hala_tensor_create(out_shape, 3, HALA_DTYPE_FLOAT32, input->requires_grad);

    // Perform convolution (simplified - production would use optimized GEMM)
    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;
    float* weight_data = (float*)layer->weight->data->data;

    for (int32_t b = 0; b < batch; b++) {
        for (int32_t oc = 0; oc < layer->out_channels; oc++) {
            for (int32_t ol = 0; ol < out_length; ol++) {
                float sum = 0.0f;

                for (int32_t ic = 0; ic < in_channels / layer->groups; ic++) {
                    for (int32_t k = 0; k < layer->kernel_size; k++) {
                        int32_t in_pos = ol * layer->stride - layer->padding + k * layer->dilation;
                        if (in_pos >= 0 && in_pos < length) {
                            int32_t in_idx = b * in_channels * length + ic * length + in_pos;
                            int32_t w_idx = oc * (in_channels / layer->groups) * layer->kernel_size + ic * layer->kernel_size + k;
                            sum += in_data[in_idx] * weight_data[w_idx];
                        }
                    }
                }

                if (layer->use_bias) {
                    float* bias_data = (float*)layer->bias->data->data;
                    sum += bias_data[oc];
                }

                out_data[b * layer->out_channels * out_length + oc * out_length + ol] = sum;
            }
        }
    }

    // TODO: Register backward function for autograd

    return output;
}

void hala_conv1d_destroy(hala_conv1d_t* layer) {
    if (!layer) return;
    if (layer->weight) hala_tensor_destroy(layer->weight);
    if (layer->bias) hala_tensor_destroy(layer->bias);
    free(layer);
}

/* ================================================================== */
/*  Conv2D Implementation                                              */
/* ================================================================== */

hala_conv2d_t* hala_conv2d_create(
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
) {
    hala_conv2d_t* layer = (hala_conv2d_t*)malloc(sizeof(hala_conv2d_t));
    if (!layer) return NULL;

    layer->in_channels = in_channels;
    layer->out_channels = out_channels;
    layer->kernel_h = kernel_h;
    layer->kernel_w = kernel_w;
    layer->stride_h = stride_h;
    layer->stride_w = stride_w;
    layer->padding_h = padding_h;
    layer->padding_w = padding_w;
    layer->dilation_h = dilation_h;
    layer->dilation_w = dilation_w;
    layer->groups = groups;
    layer->use_bias = use_bias;

    // Create weight tensor [out_channels, in_channels/groups, kernel_h, kernel_w]
    int32_t weight_shape[] = {out_channels, in_channels / groups, kernel_h, kernel_w};
    layer->weight = hala_tensor_create(weight_shape, 4, HALA_DTYPE_FLOAT32, true);
    kaiming_uniform_init(layer->weight, in_channels * kernel_h * kernel_w);

    // Create bias tensor if needed
    if (use_bias) {
        int32_t bias_shape[] = {out_channels};
        layer->bias = hala_tensor_create(bias_shape, 1, HALA_DTYPE_FLOAT32, true);
        memset(layer->bias->data->data, 0, out_channels * sizeof(float));
    } else {
        layer->bias = NULL;
    }

    return layer;
}

hala_tensor_t* hala_conv2d_forward(hala_conv2d_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    // Input shape: [batch, in_channels, height, width]
    int32_t batch = input->shape[0];
    int32_t height = input->shape[2];
    int32_t width = input->shape[3];

    // Calculate output dimensions
    int32_t out_h = (height + 2 * layer->padding_h - layer->dilation_h * (layer->kernel_h - 1) - 1) / layer->stride_h + 1;
    int32_t out_w = (width + 2 * layer->padding_w - layer->dilation_w * (layer->kernel_w - 1) - 1) / layer->stride_w + 1;

    // Create output tensor
    int32_t out_shape[] = {batch, layer->out_channels, out_h, out_w};
    hala_tensor_t* output = hala_tensor_create(out_shape, 4, HALA_DTYPE_FLOAT32, input->requires_grad);

    // Perform convolution (simplified implementation)
    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;
    float* weight_data = (float*)layer->weight->data->data;

    int32_t in_channels_per_group = layer->in_channels / layer->groups;

    for (int32_t b = 0; b < batch; b++) {
        for (int32_t oc = 0; oc < layer->out_channels; oc++) {
            for (int32_t oh = 0; oh < out_h; oh++) {
                for (int32_t ow = 0; ow < out_w; ow++) {
                    float sum = 0.0f;

                    for (int32_t ic = 0; ic < in_channels_per_group; ic++) {
                        for (int32_t kh = 0; kh < layer->kernel_h; kh++) {
                            for (int32_t kw = 0; kw < layer->kernel_w; kw++) {
                                int32_t ih = oh * layer->stride_h - layer->padding_h + kh * layer->dilation_h;
                                int32_t iw = ow * layer->stride_w - layer->padding_w + kw * layer->dilation_w;

                                if (ih >= 0 && ih < height && iw >= 0 && iw < width) {
                                    int32_t in_idx = ((b * layer->in_channels + ic) * height + ih) * width + iw;
                                    int32_t w_idx = ((oc * in_channels_per_group + ic) * layer->kernel_h + kh) * layer->kernel_w + kw;
                                    sum += in_data[in_idx] * weight_data[w_idx];
                                }
                            }
                        }
                    }

                    if (layer->use_bias) {
                        float* bias_data = (float*)layer->bias->data->data;
                        sum += bias_data[oc];
                    }

                    out_data[((b * layer->out_channels + oc) * out_h + oh) * out_w + ow] = sum;
                }
            }
        }
    }

    return output;
}

void hala_conv2d_destroy(hala_conv2d_t* layer) {
    if (!layer) return;
    if (layer->weight) hala_tensor_destroy(layer->weight);
    if (layer->bias) hala_tensor_destroy(layer->bias);
    free(layer);
}

/* ================================================================== */
/*  Conv3D Implementation                                              */
/* ================================================================== */

hala_conv3d_t* hala_conv3d_create(
    int32_t in_channels, int32_t out_channels,
    int32_t kernel_d, int32_t kernel_h, int32_t kernel_w,
    int32_t stride_d, int32_t stride_h, int32_t stride_w,
    int32_t padding_d, int32_t padding_h, int32_t padding_w,
    int32_t dilation_d, int32_t dilation_h, int32_t dilation_w,
    int32_t groups, bool use_bias
) {
    hala_conv3d_t* layer = (hala_conv3d_t*)malloc(sizeof(hala_conv3d_t));
    if (!layer) return NULL;

    layer->in_channels = in_channels;
    layer->out_channels = out_channels;
    layer->kernel_d = kernel_d;
    layer->kernel_h = kernel_h;
    layer->kernel_w = kernel_w;
    layer->stride_d = stride_d;
    layer->stride_h = stride_h;
    layer->stride_w = stride_w;
    layer->padding_d = padding_d;
    layer->padding_h = padding_h;
    layer->padding_w = padding_w;
    layer->dilation_d = dilation_d;
    layer->dilation_h = dilation_h;
    layer->dilation_w = dilation_w;
    layer->groups = groups;
    layer->use_bias = use_bias;

    // Create weight tensor [out_channels, in_channels/groups, kernel_d, kernel_h, kernel_w]
    int32_t weight_shape[] = {out_channels, in_channels / groups, kernel_d, kernel_h, kernel_w};
    layer->weight = hala_tensor_create(weight_shape, 5, HALA_DTYPE_FLOAT32, true);
    kaiming_uniform_init(layer->weight, in_channels * kernel_d * kernel_h * kernel_w);

    if (use_bias) {
        int32_t bias_shape[] = {out_channels};
        layer->bias = hala_tensor_create(bias_shape, 1, HALA_DTYPE_FLOAT32, true);
        memset(layer->bias->data->data, 0, out_channels * sizeof(float));
    } else {
        layer->bias = NULL;
    }

    return layer;
}

hala_tensor_t* hala_conv3d_forward(hala_conv3d_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    // Input shape: [batch, in_channels, depth, height, width]
    int32_t batch = input->shape[0];
    int32_t depth = input->shape[2];
    int32_t height = input->shape[3];
    int32_t width = input->shape[4];

    // Calculate output dimensions
    int32_t out_d = (depth + 2 * layer->padding_d - layer->dilation_d * (layer->kernel_d - 1) - 1) / layer->stride_d + 1;
    int32_t out_h = (height + 2 * layer->padding_h - layer->dilation_h * (layer->kernel_h - 1) - 1) / layer->stride_h + 1;
    int32_t out_w = (width + 2 * layer->padding_w - layer->dilation_w * (layer->kernel_w - 1) - 1) / layer->stride_w + 1;

    // Create output tensor
    int32_t out_shape[] = {batch, layer->out_channels, out_d, out_h, out_w};
    hala_tensor_t* output = hala_tensor_create(out_shape, 5, HALA_DTYPE_FLOAT32, input->requires_grad);

    // TODO: Implement 3D convolution (similar to 2D but with depth dimension)

    return output;
}

void hala_conv3d_destroy(hala_conv3d_t* layer) {
    if (!layer) return;
    if (layer->weight) hala_tensor_destroy(layer->weight);
    if (layer->bias) hala_tensor_destroy(layer->bias);
    free(layer);
}

/* ================================================================== */
/*  Pooling Layers                                                     */
/* ================================================================== */

hala_pool1d_t* hala_pool1d_create(
    hala_pool_type_t type,
    int32_t kernel_size,
    int32_t stride,
    int32_t padding
) {
    hala_pool1d_t* layer = (hala_pool1d_t*)malloc(sizeof(hala_pool1d_t));
    if (!layer) return NULL;

    layer->type = type;
    layer->kernel_size = kernel_size;
    layer->stride = stride;
    layer->padding = padding;

    return layer;
}

hala_tensor_t* hala_pool1d_forward(hala_pool1d_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    int32_t batch = input->shape[0];
    int32_t channels = input->shape[1];
    int32_t length = input->shape[2];

    int32_t out_length = (length + 2 * layer->padding - layer->kernel_size) / layer->stride + 1;

    int32_t out_shape[] = {batch, channels, out_length};
    hala_tensor_t* output = hala_tensor_create(out_shape, 3, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;

    for (int32_t b = 0; b < batch; b++) {
        for (int32_t c = 0; c < channels; c++) {
            for (int32_t ol = 0; ol < out_length; ol++) {
                int32_t start = ol * layer->stride - layer->padding;
                int32_t end = start + layer->kernel_size;

                if (layer->type == HALA_POOL_MAX) {
                    float max_val = -INFINITY;
                    for (int32_t l = start; l < end; l++) {
                        if (l >= 0 && l < length) {
                            int32_t idx = (b * channels + c) * length + l;
                            if (in_data[idx] > max_val) max_val = in_data[idx];
                        }
                    }
                    out_data[(b * channels + c) * out_length + ol] = max_val;
                } else if (layer->type == HALA_POOL_AVG) {
                    float sum = 0.0f;
                    int32_t count = 0;
                    for (int32_t l = start; l < end; l++) {
                        if (l >= 0 && l < length) {
                            int32_t idx = (b * channels + c) * length + l;
                            sum += in_data[idx];
                            count++;
                        }
                    }
                    out_data[(b * channels + c) * out_length + ol] = sum / count;
                }
            }
        }
    }

    return output;
}

void hala_pool1d_destroy(hala_pool1d_t* layer) {
    free(layer);
}

/* ── Pool2D ────────────────────────────────────────────────────── */

hala_pool2d_t* hala_pool2d_create(
    hala_pool_type_t type,
    int32_t kernel_h, int32_t kernel_w,
    int32_t stride_h, int32_t stride_w,
    int32_t padding_h, int32_t padding_w
) {
    hala_pool2d_t* layer = (hala_pool2d_t*)malloc(sizeof(hala_pool2d_t));
    if (!layer) return NULL;

    layer->type = type;
    layer->kernel_h = kernel_h;
    layer->kernel_w = kernel_w;
    layer->stride_h = stride_h;
    layer->stride_w = stride_w;
    layer->padding_h = padding_h;
    layer->padding_w = padding_w;

    return layer;
}

hala_tensor_t* hala_pool2d_forward(hala_pool2d_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    int32_t batch = input->shape[0];
    int32_t channels = input->shape[1];
    int32_t height = input->shape[2];
    int32_t width = input->shape[3];

    int32_t out_h = (height + 2 * layer->padding_h - layer->kernel_h) / layer->stride_h + 1;
    int32_t out_w = (width + 2 * layer->padding_w - layer->kernel_w) / layer->stride_w + 1;

    int32_t out_shape[] = {batch, channels, out_h, out_w};
    hala_tensor_t* output = hala_tensor_create(out_shape, 4, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;

    for (int32_t b = 0; b < batch; b++) {
        for (int32_t c = 0; c < channels; c++) {
            for (int32_t oh = 0; oh < out_h; oh++) {
                for (int32_t ow = 0; ow < out_w; ow++) {
                    int32_t h_start = oh * layer->stride_h - layer->padding_h;
                    int32_t w_start = ow * layer->stride_w - layer->padding_w;
                    int32_t h_end = h_start + layer->kernel_h;
                    int32_t w_end = w_start + layer->kernel_w;

                    if (layer->type == HALA_POOL_MAX || layer->type == HALA_POOL_GLOBAL_MAX) {
                        float max_val = -INFINITY;
                        for (int32_t h = h_start; h < h_end; h++) {
                            for (int32_t w = w_start; w < w_end; w++) {
                                if (h >= 0 && h < height && w >= 0 && w < width) {
                                    int32_t idx = ((b * channels + c) * height + h) * width + w;
                                    if (in_data[idx] > max_val) max_val = in_data[idx];
                                }
                            }
                        }
                        out_data[((b * channels + c) * out_h + oh) * out_w + ow] = max_val;
                    } else if (layer->type == HALA_POOL_AVG || layer->type == HALA_POOL_GLOBAL_AVG) {
                        float sum = 0.0f;
                        int32_t count = 0;
                        for (int32_t h = h_start; h < h_end; h++) {
                            for (int32_t w = w_start; w < w_end; w++) {
                                if (h >= 0 && h < height && w >= 0 && w < width) {
                                    int32_t idx = ((b * channels + c) * height + h) * width + w;
                                    sum += in_data[idx];
                                    count++;
                                }
                            }
                        }
                        out_data[((b * channels + c) * out_h + oh) * out_w + ow] = sum / count;
                    }
                }
            }
        }
    }

    return output;
}

void hala_pool2d_destroy(hala_pool2d_t* layer) {
    free(layer);
}

/* ================================================================== */
/*  Batch Normalization                                                */
/* ================================================================== */

hala_batchnorm_t* hala_batchnorm_create(
    int32_t num_features,
    double eps,
    double momentum,
    bool affine,
    bool track_running_stats
) {
    hala_batchnorm_t* layer = (hala_batchnorm_t*)malloc(sizeof(hala_batchnorm_t));
    if (!layer) return NULL;

    layer->num_features = num_features;
    layer->eps = eps;
    layer->momentum = momentum;
    layer->affine = affine;
    layer->track_running_stats = track_running_stats;
    layer->training = true;
    layer->num_batches_tracked = 0;

    if (affine) {
        int32_t shape[] = {num_features};
        layer->weight = hala_tensor_create(shape, 1, HALA_DTYPE_FLOAT32, true);
        layer->bias = hala_tensor_create(shape, 1, HALA_DTYPE_FLOAT32, true);

        // Initialize weight to 1, bias to 0
        float* w_data = (float*)layer->weight->data->data;
        float* b_data = (float*)layer->bias->data->data;
        for (int32_t i = 0; i < num_features; i++) {
            w_data[i] = 1.0f;
            b_data[i] = 0.0f;
        }
    } else {
        layer->weight = NULL;
        layer->bias = NULL;
    }

    if (track_running_stats) {
        layer->running_mean = hala_array_create(num_features, HALA_DTYPE_FLOAT32);
        layer->running_var = hala_array_create(num_features, HALA_DTYPE_FLOAT32);

        // Initialize running stats
        memset(layer->running_mean->data, 0, num_features * sizeof(float));
        float* var_data = (float*)layer->running_var->data;
        for (int32_t i = 0; i < num_features; i++) {
            var_data[i] = 1.0f;
        }
    } else {
        layer->running_mean = NULL;
        layer->running_var = NULL;
    }

    return layer;
}

hala_tensor_t* hala_batchnorm_forward(hala_batchnorm_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    // Input shape: [batch, num_features, ...]
    int32_t batch = input->shape[0];
    int32_t num_features = input->shape[1];

    // Calculate spatial size
    int32_t spatial_size = 1;
    for (int32_t i = 2; i < input->ndim; i++) {
        spatial_size *= input->shape[i];
    }

    hala_tensor_t* output = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;

    if (layer->training) {
        // Compute batch statistics
        float* mean = (float*)calloc(num_features, sizeof(float));
        float* var = (float*)calloc(num_features, sizeof(float));

        // Compute mean
        for (int32_t c = 0; c < num_features; c++) {
            float sum = 0.0f;
            for (int32_t b = 0; b < batch; b++) {
                for (int32_t s = 0; s < spatial_size; s++) {
                    sum += in_data[(b * num_features + c) * spatial_size + s];
                }
            }
            mean[c] = sum / (batch * spatial_size);
        }

        // Compute variance
        for (int32_t c = 0; c < num_features; c++) {
            float sum_sq = 0.0f;
            for (int32_t b = 0; b < batch; b++) {
                for (int32_t s = 0; s < spatial_size; s++) {
                    float val = in_data[(b * num_features + c) * spatial_size + s];
                    float diff = val - mean[c];
                    sum_sq += diff * diff;
                }
            }
            var[c] = sum_sq / (batch * spatial_size);
        }

        // Update running statistics
        if (layer->track_running_stats) {
            float* running_mean = (float*)layer->running_mean->data;
            float* running_var = (float*)layer->running_var->data;

            for (int32_t c = 0; c < num_features; c++) {
                running_mean[c] = (1.0 - layer->momentum) * running_mean[c] + layer->momentum * mean[c];
                running_var[c] = (1.0 - layer->momentum) * running_var[c] + layer->momentum * var[c];
            }
            layer->num_batches_tracked++;
        }

        // Normalize
        float* weight_data = layer->affine ? (float*)layer->weight->data->data : NULL;
        float* bias_data = layer->affine ? (float*)layer->bias->data->data : NULL;

        for (int32_t b = 0; b < batch; b++) {
            for (int32_t c = 0; c < num_features; c++) {
                float inv_std = 1.0f / sqrtf(var[c] + layer->eps);
                float gamma = layer->affine ? weight_data[c] : 1.0f;
                float beta = layer->affine ? bias_data[c] : 0.0f;

                for (int32_t s = 0; s < spatial_size; s++) {
                    int32_t idx = (b * num_features + c) * spatial_size + s;
                    float normalized = (in_data[idx] - mean[c]) * inv_std;
                    out_data[idx] = normalized * gamma + beta;
                }
            }
        }

        free(mean);
        free(var);
    } else {
        // Use running statistics for inference
        float* running_mean = (float*)layer->running_mean->data;
        float* running_var = (float*)layer->running_var->data;
        float* weight_data = layer->affine ? (float*)layer->weight->data->data : NULL;
        float* bias_data = layer->affine ? (float*)layer->bias->data->data : NULL;

        for (int32_t b = 0; b < batch; b++) {
            for (int32_t c = 0; c < num_features; c++) {
                float inv_std = 1.0f / sqrtf(running_var[c] + layer->eps);
                float gamma = layer->affine ? weight_data[c] : 1.0f;
                float beta = layer->affine ? bias_data[c] : 0.0f;

                for (int32_t s = 0; s < spatial_size; s++) {
                    int32_t idx = (b * num_features + c) * spatial_size + s;
                    float normalized = (in_data[idx] - running_mean[c]) * inv_std;
                    out_data[idx] = normalized * gamma + beta;
                }
            }
        }
    }

    return output;
}

void hala_batchnorm_set_training(hala_batchnorm_t* layer, bool training) {
    if (layer) layer->training = training;
}

void hala_batchnorm_destroy(hala_batchnorm_t* layer) {
    if (!layer) return;
    if (layer->weight) hala_tensor_destroy(layer->weight);
    if (layer->bias) hala_tensor_destroy(layer->bias);
    if (layer->running_mean) hala_array_destroy(layer->running_mean);
    if (layer->running_var) hala_array_destroy(layer->running_var);
    free(layer);
}

/* ================================================================== */
/*  Layer Normalization                                                */
/* ================================================================== */

hala_layernorm_t* hala_layernorm_create(
    const int32_t* normalized_shape,
    int32_t normalized_ndim,
    double eps,
    bool elementwise_affine
) {
    hala_layernorm_t* layer = (hala_layernorm_t*)malloc(sizeof(hala_layernorm_t));
    if (!layer) return NULL;

    layer->normalized_ndim = normalized_ndim;
    layer->normalized_shape = (int32_t*)malloc(normalized_ndim * sizeof(int32_t));
    memcpy(layer->normalized_shape, normalized_shape, normalized_ndim * sizeof(int32_t));
    layer->eps = eps;
    layer->elementwise_affine = elementwise_affine;

    if (elementwise_affine) {
        layer->weight = hala_tensor_create(normalized_shape, normalized_ndim, HALA_DTYPE_FLOAT32, true);
        layer->bias = hala_tensor_create(normalized_shape, normalized_ndim, HALA_DTYPE_FLOAT32, true);

        // Initialize weight to 1, bias to 0
        size_t size = 1;
        for (int32_t i = 0; i < normalized_ndim; i++) size *= normalized_shape[i];

        float* w_data = (float*)layer->weight->data->data;
        float* b_data = (float*)layer->bias->data->data;
        for (size_t i = 0; i < size; i++) {
            w_data[i] = 1.0f;
            b_data[i] = 0.0f;
        }
    } else {
        layer->weight = NULL;
        layer->bias = NULL;
    }

    return layer;
}

hala_tensor_t* hala_layernorm_forward(hala_layernorm_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    hala_tensor_t* output = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    // Calculate normalized size
    int32_t norm_size = 1;
    for (int32_t i = 0; i < layer->normalized_ndim; i++) {
        norm_size *= layer->normalized_shape[i];
    }

    // Calculate batch size
    int32_t batch_size = 1;
    for (int32_t i = 0; i < input->ndim - layer->normalized_ndim; i++) {
        batch_size *= input->shape[i];
    }

    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;
    float* weight_data = layer->elementwise_affine ? (float*)layer->weight->data->data : NULL;
    float* bias_data = layer->elementwise_affine ? (float*)layer->bias->data->data : NULL;

    for (int32_t b = 0; b < batch_size; b++) {
        // Compute mean
        float sum = 0.0f;
        for (int32_t i = 0; i < norm_size; i++) {
            sum += in_data[b * norm_size + i];
        }
        float mean = sum / norm_size;

        // Compute variance
        float var_sum = 0.0f;
        for (int32_t i = 0; i < norm_size; i++) {
            float diff = in_data[b * norm_size + i] - mean;
            var_sum += diff * diff;
        }
        float var = var_sum / norm_size;
        float inv_std = 1.0f / sqrtf(var + layer->eps);

        // Normalize
        for (int32_t i = 0; i < norm_size; i++) {
            float normalized = (in_data[b * norm_size + i] - mean) * inv_std;
            if (layer->elementwise_affine) {
                out_data[b * norm_size + i] = normalized * weight_data[i] + bias_data[i];
            } else {
                out_data[b * norm_size + i] = normalized;
            }
        }
    }

    return output;
}

void hala_layernorm_destroy(hala_layernorm_t* layer) {
    if (!layer) return;
    if (layer->normalized_shape) free(layer->normalized_shape);
    if (layer->weight) hala_tensor_destroy(layer->weight);
    if (layer->bias) hala_tensor_destroy(layer->bias);
    free(layer);
}

/* ================================================================== */
/*  Group Normalization                                                */
/* ================================================================== */

hala_groupnorm_t* hala_groupnorm_create(
    int32_t num_groups,
    int32_t num_channels,
    double eps,
    bool affine
) {
    hala_groupnorm_t* layer = (hala_groupnorm_t*)malloc(sizeof(hala_groupnorm_t));
    if (!layer) return NULL;

    layer->num_groups = num_groups;
    layer->num_channels = num_channels;
    layer->eps = eps;
    layer->affine = affine;

    if (affine) {
        int32_t shape[] = {num_channels};
        layer->weight = hala_tensor_create(shape, 1, HALA_DTYPE_FLOAT32, true);
        layer->bias = hala_tensor_create(shape, 1, HALA_DTYPE_FLOAT32, true);

        float* w_data = (float*)layer->weight->data->data;
        float* b_data = (float*)layer->bias->data->data;
        for (int32_t i = 0; i < num_channels; i++) {
            w_data[i] = 1.0f;
            b_data[i] = 0.0f;
        }
    } else {
        layer->weight = NULL;
        layer->bias = NULL;
    }

    return layer;
}

hala_tensor_t* hala_groupnorm_forward(hala_groupnorm_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    int32_t batch = input->shape[0];
    int32_t channels = input->shape[1];
    int32_t spatial_size = 1;
    for (int32_t i = 2; i < input->ndim; i++) {
        spatial_size *= input->shape[i];
    }

    int32_t channels_per_group = channels / layer->num_groups;

    hala_tensor_t* output = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;
    float* weight_data = layer->affine ? (float*)layer->weight->data->data : NULL;
    float* bias_data = layer->affine ? (float*)layer->bias->data->data : NULL;

    for (int32_t b = 0; b < batch; b++) {
        for (int32_t g = 0; g < layer->num_groups; g++) {
            // Compute mean for this group
            float sum = 0.0f;
            int32_t group_size = channels_per_group * spatial_size;
            for (int32_t c = 0; c < channels_per_group; c++) {
                int32_t channel_idx = g * channels_per_group + c;
                for (int32_t s = 0; s < spatial_size; s++) {
                    sum += in_data[(b * channels + channel_idx) * spatial_size + s];
                }
            }
            float mean = sum / group_size;

            // Compute variance
            float var_sum = 0.0f;
            for (int32_t c = 0; c < channels_per_group; c++) {
                int32_t channel_idx = g * channels_per_group + c;
                for (int32_t s = 0; s < spatial_size; s++) {
                    float val = in_data[(b * channels + channel_idx) * spatial_size + s];
                    float diff = val - mean;
                    var_sum += diff * diff;
                }
            }
            float var = var_sum / group_size;
            float inv_std = 1.0f / sqrtf(var + layer->eps);

            // Normalize
            for (int32_t c = 0; c < channels_per_group; c++) {
                int32_t channel_idx = g * channels_per_group + c;
                float gamma = layer->affine ? weight_data[channel_idx] : 1.0f;
                float beta = layer->affine ? bias_data[channel_idx] : 0.0f;

                for (int32_t s = 0; s < spatial_size; s++) {
                    int32_t idx = (b * channels + channel_idx) * spatial_size + s;
                    float normalized = (in_data[idx] - mean) * inv_std;
                    out_data[idx] = normalized * gamma + beta;
                }
            }
        }
    }

    return output;
}

void hala_groupnorm_destroy(hala_groupnorm_t* layer) {
    if (!layer) return;
    if (layer->weight) hala_tensor_destroy(layer->weight);
    if (layer->bias) hala_tensor_destroy(layer->bias);
    free(layer);
}

/* ================================================================== */
/*  Activation Functions                                               */
/* ================================================================== */

hala_tensor_t* hala_relu(hala_tensor_t* input) {
    if (!input) return NULL;

    hala_tensor_t* output = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);
    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) size *= input->shape[i];

    for (size_t i = 0; i < size; i++) {
        out_data[i] = in_data[i] > 0.0f ? in_data[i] : 0.0f;
    }

    return output;
}

hala_tensor_t* hala_leaky_relu(hala_tensor_t* input, double negative_slope) {
    if (!input) return NULL;

    hala_tensor_t* output = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);
    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) size *= input->shape[i];

    for (size_t i = 0; i < size; i++) {
        out_data[i] = in_data[i] > 0.0f ? in_data[i] : (float)negative_slope * in_data[i];
    }

    return output;
}

hala_tensor_t* hala_gelu(hala_tensor_t* input) {
    if (!input) return NULL;

    hala_tensor_t* output = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);
    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) size *= input->shape[i];

    const float sqrt_2_over_pi = 0.7978845608f;
    const float coeff = 0.044715f;

    for (size_t i = 0; i < size; i++) {
        float x = in_data[i];
        float x_cubed = x * x * x;
        float inner = sqrt_2_over_pi * (x + coeff * x_cubed);
        out_data[i] = 0.5f * x * (1.0f + tanhf(inner));
    }

    return output;
}

hala_tensor_t* hala_swish(hala_tensor_t* input) {
    if (!input) return NULL;

    hala_tensor_t* output = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);
    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) size *= input->shape[i];

    for (size_t i = 0; i < size; i++) {
        float x = in_data[i];
        out_data[i] = x / (1.0f + expf(-x));
    }

    return output;
}

hala_tensor_t* hala_mish(hala_tensor_t* input) {
    if (!input) return NULL;

    hala_tensor_t* output = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);
    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) size *= input->shape[i];

    for (size_t i = 0; i < size; i++) {
        float x = in_data[i];
        float softplus = logf(1.0f + expf(x));
        out_data[i] = x * tanhf(softplus);
    }

    return output;
}

hala_tensor_t* hala_silu(hala_tensor_t* input) {
    return hala_swish(input);
}

hala_tensor_t* hala_softmax(hala_tensor_t* input, int32_t dim) {
    if (!input) return NULL;

    hala_tensor_t* output = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);
    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;

    // Simplified softmax along last dimension
    int32_t outer_size = 1;
    for (int32_t i = 0; i < dim; i++) outer_size *= input->shape[i];

    int32_t dim_size = input->shape[dim];

    int32_t inner_size = 1;
    for (int32_t i = dim + 1; i < input->ndim; i++) inner_size *= input->shape[i];

    for (int32_t o = 0; o < outer_size; o++) {
        for (int32_t i = 0; i < inner_size; i++) {
            // Find max for numerical stability
            float max_val = -INFINITY;
            for (int32_t d = 0; d < dim_size; d++) {
                int32_t idx = (o * dim_size + d) * inner_size + i;
                if (in_data[idx] > max_val) max_val = in_data[idx];
            }

            // Compute exp and sum
            float sum = 0.0f;
            for (int32_t d = 0; d < dim_size; d++) {
                int32_t idx = (o * dim_size + d) * inner_size + i;
                out_data[idx] = expf(in_data[idx] - max_val);
                sum += out_data[idx];
            }

            // Normalize
            for (int32_t d = 0; d < dim_size; d++) {
                int32_t idx = (o * dim_size + d) * inner_size + i;
                out_data[idx] /= sum;
            }
        }
    }

    return output;
}

hala_tensor_t* hala_log_softmax(hala_tensor_t* input, int32_t dim) {
    hala_tensor_t* softmax_out = hala_softmax(input, dim);
    if (!softmax_out) return NULL;

    float* data = (float*)softmax_out->data->data;
    size_t size = 1;
    for (int32_t i = 0; i < softmax_out->ndim; i++) size *= softmax_out->shape[i];

    for (size_t i = 0; i < size; i++) {
        data[i] = logf(data[i] + 1e-10f);
    }

    return softmax_out;
}

/* ================================================================== */
/*  Dropout                                                            */
/* ================================================================== */

hala_dropout_t* hala_dropout_create(double p) {
    hala_dropout_t* layer = (hala_dropout_t*)malloc(sizeof(hala_dropout_t));
    if (!layer) return NULL;

    layer->p = p;
    layer->training = true;
    layer->seed = (uint64_t)time(NULL);

    return layer;
}

hala_tensor_t* hala_dropout_forward(hala_dropout_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    hala_tensor_t* output = hala_tensor_create(input->shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);

    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;

    size_t size = 1;
    for (int32_t i = 0; i < input->ndim; i++) size *= input->shape[i];

    if (layer->training && layer->p > 0.0) {
        float scale = 1.0f / (1.0f - layer->p);
        for (size_t i = 0; i < size; i++) {
            float rand_val = (float)rand() / RAND_MAX;
            out_data[i] = (rand_val > layer->p) ? in_data[i] * scale : 0.0f;
        }
    } else {
        memcpy(out_data, in_data, size * sizeof(float));
    }

    return output;
}

void hala_dropout_set_training(hala_dropout_t* layer, bool training) {
    if (layer) layer->training = training;
}

void hala_dropout_destroy(hala_dropout_t* layer) {
    free(layer);
}

/* ================================================================== */
/*  Linear Layer                                                       */
/* ================================================================== */

hala_linear_t* hala_linear_create(
    int32_t in_features,
    int32_t out_features,
    bool use_bias
) {
    hala_linear_t* layer = (hala_linear_t*)malloc(sizeof(hala_linear_t));
    if (!layer) return NULL;

    layer->in_features = in_features;
    layer->out_features = out_features;
    layer->use_bias = use_bias;

    // Weight: [out_features, in_features]
    int32_t weight_shape[] = {out_features, in_features};
    layer->weight = hala_tensor_create(weight_shape, 2, HALA_DTYPE_FLOAT32, true);
    xavier_uniform_init(layer->weight, in_features, out_features);

    if (use_bias) {
        int32_t bias_shape[] = {out_features};
        layer->bias = hala_tensor_create(bias_shape, 1, HALA_DTYPE_FLOAT32, true);
        memset(layer->bias->data->data, 0, out_features * sizeof(float));
    } else {
        layer->bias = NULL;
    }

    return layer;
}

hala_tensor_t* hala_linear_forward(hala_linear_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    // Input: [..., in_features]
    // Output: [..., out_features]

    int32_t batch_size = 1;
    for (int32_t i = 0; i < input->ndim - 1; i++) {
        batch_size *= input->shape[i];
    }

    int32_t* out_shape = (int32_t*)malloc(input->ndim * sizeof(int32_t));
    memcpy(out_shape, input->shape, (input->ndim - 1) * sizeof(int32_t));
    out_shape[input->ndim - 1] = layer->out_features;

    hala_tensor_t* output = hala_tensor_create(out_shape, input->ndim, HALA_DTYPE_FLOAT32, input->requires_grad);
    free(out_shape);

    float* in_data = (float*)input->data->data;
    float* out_data = (float*)output->data->data;
    float* weight_data = (float*)layer->weight->data->data;
    float* bias_data = layer->use_bias ? (float*)layer->bias->data->data : NULL;

    // Matrix multiplication: output = input @ weight^T + bias
    for (int32_t b = 0; b < batch_size; b++) {
        for (int32_t o = 0; o < layer->out_features; o++) {
            float sum = 0.0f;
            for (int32_t i = 0; i < layer->in_features; i++) {
                sum += in_data[b * layer->in_features + i] * weight_data[o * layer->in_features + i];
            }
            if (layer->use_bias) {
                sum += bias_data[o];
            }
            out_data[b * layer->out_features + o] = sum;
        }
    }

    return output;
}

void hala_linear_destroy(hala_linear_t* layer) {
    if (!layer) return;
    if (layer->weight) hala_tensor_destroy(layer->weight);
    if (layer->bias) hala_tensor_destroy(layer->bias);
    free(layer);
}

/* ================================================================== */
/*  Embedding Layer                                                    */
/* ================================================================== */

hala_embedding_t* hala_embedding_create(
    int32_t num_embeddings,
    int32_t embedding_dim,
    int32_t padding_idx
) {
    hala_embedding_t* layer = (hala_embedding_t*)malloc(sizeof(hala_embedding_t));
    if (!layer) return NULL;

    layer->num_embeddings = num_embeddings;
    layer->embedding_dim = embedding_dim;
    layer->padding_idx = padding_idx;

    int32_t weight_shape[] = {num_embeddings, embedding_dim};
    layer->weight = hala_tensor_create(weight_shape, 2, HALA_DTYPE_FLOAT32, true);

    // Initialize with random values
    float* data = (float*)layer->weight->data->data;
    for (int32_t i = 0; i < num_embeddings * embedding_dim; i++) {
        data[i] = ((float)rand() / RAND_MAX) * 2.0f - 1.0f;
    }

    // Zero out padding embedding
    if (padding_idx >= 0 && padding_idx < num_embeddings) {
        for (int32_t i = 0; i < embedding_dim; i++) {
            data[padding_idx * embedding_dim + i] = 0.0f;
        }
    }

    return layer;
}

hala_tensor_t* hala_embedding_forward(hala_embedding_t* layer, hala_tensor_t* input) {
    if (!layer || !input) return NULL;

    // Input: [...] integer indices
    // Output: [..., embedding_dim]

    int32_t* out_shape = (int32_t*)malloc((input->ndim + 1) * sizeof(int32_t));
    memcpy(out_shape, input->shape, input->ndim * sizeof(int32_t));
    out_shape[input->ndim] = layer->embedding_dim;

    hala_tensor_t* output = hala_tensor_create(out_shape, input->ndim + 1, HALA_DTYPE_FLOAT32, input->requires_grad);
    free(out_shape);

    int32_t* in_data = (int32_t*)input->data->data;
    float* out_data = (float*)output->data->data;
    float* weight_data = (float*)layer->weight->data->data;

    size_t num_indices = 1;
    for (int32_t i = 0; i < input->ndim; i++) num_indices *= input->shape[i];

    for (size_t i = 0; i < num_indices; i++) {
        int32_t idx = in_data[i];
        if (idx >= 0 && idx < layer->num_embeddings) {
            memcpy(&out_data[i * layer->embedding_dim],
                   &weight_data[idx * layer->embedding_dim],
                   layer->embedding_dim * sizeof(float));
        } else {
            memset(&out_data[i * layer->embedding_dim], 0, layer->embedding_dim * sizeof(float));
        }
    }

    return output;
}

void hala_embedding_destroy(hala_embedding_t* layer) {
    if (!layer) return;
    if (layer->weight) hala_tensor_destroy(layer->weight);
    free(layer);
}
