/**
 * deep_learning_cv.cpp - Deep learning layers and operations for computer vision
 *
 * Part of HaLa Image/CV/Video subsystem - Deep Learning Vision
 */
#define HALA_BUILDING
#include "hala_image.h"
#include "hala_filter.h"
#include "../include/hala_memory.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

extern "C" {

/* ======================================================================
 *  Convolutional Neural Network Layers
 * ====================================================================== */

typedef struct {
    int32_t in_channels;
    int32_t out_channels;
    int32_t kernel_size;
    int32_t stride;
    int32_t padding;
    hala_array_t* weights;  // [out_channels, in_channels, kernel_size, kernel_size]
    hala_array_t* bias;     // [out_channels]
} hala_conv2d_layer_t;

hala_conv2d_layer_t* hala_conv2d_layer_create(
    int32_t in_channels,
    int32_t out_channels,
    int32_t kernel_size,
    int32_t stride,
    int32_t padding)
{
    hala_conv2d_layer_t* layer = (hala_conv2d_layer_t*)malloc(sizeof(hala_conv2d_layer_t));
    if (!layer) return NULL;

    layer->in_channels = in_channels;
    layer->out_channels = out_channels;
    layer->kernel_size = kernel_size;
    layer->stride = stride;
    layer->padding = padding;

    // Initialize weights (Xavier initialization)
    int64_t weight_shape[] = { out_channels, in_channels, kernel_size, kernel_size };
    layer->weights = hala_array_empty(4, weight_shape, HALA_F64);

    int64_t bias_shape[] = { out_channels };
    layer->bias = hala_array_zeros(1, bias_shape, HALA_F64);

    if (!layer->weights || !layer->bias) {
        if (layer->weights) hala_array_decref(layer->weights);
        if (layer->bias) hala_array_decref(layer->bias);
        free(layer);
        return NULL;
    }

    // Xavier initialization
    double std = sqrt(2.0 / (in_channels * kernel_size * kernel_size));
    for (int64_t i = 0; i < layer->weights->size; i++) {
        double val = ((double)rand() / RAND_MAX - 0.5) * 2.0 * std;
        hala_array_set_f64(layer->weights, i, val);
    }

    return layer;
}

void hala_conv2d_layer_free(hala_conv2d_layer_t* layer) {
    if (layer) {
        if (layer->weights) hala_array_decref(layer->weights);
        if (layer->bias) hala_array_decref(layer->bias);
        free(layer);
    }
}

hala_array_t* hala_conv2d_layer_forward(
    const hala_conv2d_layer_t* layer,
    const hala_array_t* input)
{
    if (!layer || !input || input->ndim != 4) return NULL;
    // Input: [batch, in_channels, height, width]

    int64_t batch = input->shape[0];
    int64_t in_c = input->shape[1];
    int64_t in_h = input->shape[2];
    int64_t in_w = input->shape[3];

    if (in_c != layer->in_channels) return NULL;

    int64_t out_h = (in_h + 2 * layer->padding - layer->kernel_size) / layer->stride + 1;
    int64_t out_w = (in_w + 2 * layer->padding - layer->kernel_size) / layer->stride + 1;

    int64_t output_shape[] = { batch, layer->out_channels, out_h, out_w };
    hala_array_t* output = hala_array_zeros(4, output_shape, HALA_F64);
    if (!output) return NULL;

    // Perform convolution
    for (int64_t b = 0; b < batch; b++) {
        for (int32_t oc = 0; oc < layer->out_channels; oc++) {
            for (int64_t oh = 0; oh < out_h; oh++) {
                for (int64_t ow = 0; ow < out_w; ow++) {
                    double sum = 0.0;

                    for (int32_t ic = 0; ic < layer->in_channels; ic++) {
                        for (int32_t kh = 0; kh < layer->kernel_size; kh++) {
                            for (int32_t kw = 0; kw < layer->kernel_size; kw++) {
                                int64_t ih = oh * layer->stride + kh - layer->padding;
                                int64_t iw = ow * layer->stride + kw - layer->padding;

                                if (ih >= 0 && ih < in_h && iw >= 0 && iw < in_w) {
                                    int64_t input_idx[] = {b, ic, ih, iw};
                                    int64_t weight_idx[] = {oc, ic, kh, kw};

                                    double input_val, weight_val;
                                    hala_array_get_scalar(input, input_idx, &input_val);
                                    hala_array_get_scalar(layer->weights, weight_idx, &weight_val);

                                    sum += input_val * weight_val;
                                }
                            }
                        }
                    }

                    // Add bias
                    double bias_val = hala_array_get_f64(layer->bias, oc);
                    sum += bias_val;

                    int64_t output_idx[] = {b, oc, oh, ow};
                    hala_array_set_scalar(output, output_idx, &sum);
                }
            }
        }
    }

    return output;
}

/* ======================================================================
 *  Pooling Layers
 * ====================================================================== */

hala_array_t* hala_max_pool2d(
    const hala_array_t* input,
    int32_t kernel_size,
    int32_t stride)
{
    if (!input || input->ndim != 4) return NULL;
    // Input: [batch, channels, height, width]

    int64_t batch = input->shape[0];
    int64_t channels = input->shape[1];
    int64_t in_h = input->shape[2];
    int64_t in_w = input->shape[3];

    int64_t out_h = (in_h - kernel_size) / stride + 1;
    int64_t out_w = (in_w - kernel_size) / stride + 1;

    int64_t output_shape[] = { batch, channels, out_h, out_w };
    hala_array_t* output = hala_array_zeros(4, output_shape, HALA_F64);
    if (!output) return NULL;

    for (int64_t b = 0; b < batch; b++) {
        for (int64_t c = 0; c < channels; c++) {
            for (int64_t oh = 0; oh < out_h; oh++) {
                for (int64_t ow = 0; ow < out_w; ow++) {
                    double max_val = -1e9;

                    for (int32_t kh = 0; kh < kernel_size; kh++) {
                        for (int32_t kw = 0; kw < kernel_size; kw++) {
                            int64_t ih = oh * stride + kh;
                            int64_t iw = ow * stride + kw;

                            int64_t input_idx[] = {b, c, ih, iw};
                            double val;
                            hala_array_get_scalar(input, input_idx, &val);

                            if (val > max_val) max_val = val;
                        }
                    }

                    int64_t output_idx[] = {b, c, oh, ow};
                    hala_array_set_scalar(output, output_idx, &max_val);
                }
            }
        }
    }

    return output;
}

hala_array_t* hala_avg_pool2d(
    const hala_array_t* input,
    int32_t kernel_size,
    int32_t stride)
{
    if (!input || input->ndim != 4) return NULL;

    int64_t batch = input->shape[0];
    int64_t channels = input->shape[1];
    int64_t in_h = input->shape[2];
    int64_t in_w = input->shape[3];

    int64_t out_h = (in_h - kernel_size) / stride + 1;
    int64_t out_w = (in_w - kernel_size) / stride + 1;

    int64_t output_shape[] = { batch, channels, out_h, out_w };
    hala_array_t* output = hala_array_zeros(4, output_shape, HALA_F64);
    if (!output) return NULL;

    for (int64_t b = 0; b < batch; b++) {
        for (int64_t c = 0; c < channels; c++) {
            for (int64_t oh = 0; oh < out_h; oh++) {
                for (int64_t ow = 0; ow < out_w; ow++) {
                    double sum = 0.0;

                    for (int32_t kh = 0; kh < kernel_size; kh++) {
                        for (int32_t kw = 0; kw < kernel_size; kw++) {
                            int64_t ih = oh * stride + kh;
                            int64_t iw = ow * stride + kw;

                            int64_t input_idx[] = {b, c, ih, iw};
                            double val;
                            hala_array_get_scalar(input, input_idx, &val);
                            sum += val;
                        }
                    }

                    double avg = sum / (kernel_size * kernel_size);
                    int64_t output_idx[] = {b, c, oh, ow};
                    hala_array_set_scalar(output, output_idx, &avg);
                }
            }
        }
    }

    return output;
}

/* ======================================================================
 *  Activation Functions
 * ====================================================================== */

hala_array_t* hala_relu(const hala_array_t* input) {
    if (!input) return NULL;

    hala_array_t* output = hala_array_zeros(input->ndim, input->shape, HALA_F64);
    if (!output) return NULL;

    for (int64_t i = 0; i < input->size; i++) {
        double val = hala_array_get_f64(input, i);
        hala_array_set_f64(output, i, val > 0 ? val : 0);
    }

    return output;
}

hala_array_t* hala_leaky_relu(const hala_array_t* input, double alpha) {
    if (!input) return NULL;

    hala_array_t* output = hala_array_zeros(input->ndim, input->shape, HALA_F64);
    if (!output) return NULL;

    for (int64_t i = 0; i < input->size; i++) {
        double val = hala_array_get_f64(input, i);
        hala_array_set_f64(output, i, val > 0 ? val : alpha * val);
    }

    return output;
}

hala_array_t* hala_sigmoid(const hala_array_t* input) {
    if (!input) return NULL;

    hala_array_t* output = hala_array_zeros(input->ndim, input->shape, HALA_F64);
    if (!output) return NULL;

    for (int64_t i = 0; i < input->size; i++) {
        double val = hala_array_get_f64(input, i);
        hala_array_set_f64(output, i, 1.0 / (1.0 + exp(-val)));
    }

    return output;
}

hala_array_t* hala_softmax(const hala_array_t* input, int32_t axis) {
    if (!input) return NULL;

    hala_array_t* output = hala_array_zeros(input->ndim, input->shape, HALA_F64);
    if (!output) return NULL;

    // Simplified: assume axis = -1 (last dimension)
    if (input->ndim == 2) {
        int64_t rows = input->shape[0];
        int64_t cols = input->shape[1];

        for (int64_t r = 0; r < rows; r++) {
            // Find max for numerical stability
            double max_val = -1e9;
            for (int64_t c = 0; c < cols; c++) {
                int64_t idx[] = {r, c};
                double val;
                hala_array_get_scalar(input, idx, &val);
                if (val > max_val) max_val = val;
            }

            // Compute exp and sum
            double sum = 0.0;
            for (int64_t c = 0; c < cols; c++) {
                int64_t idx[] = {r, c};
                double val;
                hala_array_get_scalar(input, idx, &val);
                double exp_val = exp(val - max_val);
                hala_array_set_scalar(output, idx, &exp_val);
                sum += exp_val;
            }

            // Normalize
            for (int64_t c = 0; c < cols; c++) {
                int64_t idx[] = {r, c};
                double val;
                hala_array_get_scalar(output, idx, &val);
                hala_array_set_scalar(output, idx, &(val / sum));
            }
        }
    }

    return output;
}

/* ======================================================================
 *  Batch Normalization
 * ====================================================================== */

typedef struct {
    int32_t num_features;
    hala_array_t* gamma;  // Scale
    hala_array_t* beta;   // Shift
    hala_array_t* running_mean;
    hala_array_t* running_var;
    double momentum;
    double epsilon;
} hala_batch_norm2d_t;

hala_batch_norm2d_t* hala_batch_norm2d_create(int32_t num_features) {
    hala_batch_norm2d_t* bn = (hala_batch_norm2d_t*)malloc(sizeof(hala_batch_norm2d_t));
    if (!bn) return NULL;

    bn->num_features = num_features;
    bn->momentum = 0.1;
    bn->epsilon = 1e-5;

    int64_t shape[] = { num_features };
    bn->gamma = hala_array_ones(1, shape, HALA_F64);
    bn->beta = hala_array_zeros(1, shape, HALA_F64);
    bn->running_mean = hala_array_zeros(1, shape, HALA_F64);
    bn->running_var = hala_array_ones(1, shape, HALA_F64);

    if (!bn->gamma || !bn->beta || !bn->running_mean || !bn->running_var) {
        if (bn->gamma) hala_array_decref(bn->gamma);
        if (bn->beta) hala_array_decref(bn->beta);
        if (bn->running_mean) hala_array_decref(bn->running_mean);
        if (bn->running_var) hala_array_decref(bn->running_var);
        free(bn);
        return NULL;
    }

    return bn;
}

void hala_batch_norm2d_free(hala_batch_norm2d_t* bn) {
    if (bn) {
        if (bn->gamma) hala_array_decref(bn->gamma);
        if (bn->beta) hala_array_decref(bn->beta);
        if (bn->running_mean) hala_array_decref(bn->running_mean);
        if (bn->running_var) hala_array_decref(bn->running_var);
        free(bn);
    }
}

hala_array_t* hala_batch_norm2d_forward(
    hala_batch_norm2d_t* bn,
    const hala_array_t* input,
    bool training)
{
    if (!bn || !input || input->ndim != 4) return NULL;
    // Input: [batch, channels, height, width]

    int64_t batch = input->shape[0];
    int64_t channels = input->shape[1];
    int64_t height = input->shape[2];
    int64_t width = input->shape[3];

    if (channels != bn->num_features) return NULL;

    hala_array_t* output = hala_array_zeros(input->ndim, input->shape, HALA_F64);
    if (!output) return NULL;

    for (int64_t c = 0; c < channels; c++) {
        double mean = 0.0, var = 0.0;

        if (training) {
            // Compute batch statistics
            int64_t count = batch * height * width;
            for (int64_t b = 0; b < batch; b++) {
                for (int64_t h = 0; h < height; h++) {
                    for (int64_t w = 0; w < width; w++) {
                        int64_t idx[] = {b, c, h, w};
                        double val;
                        hala_array_get_scalar(input, idx, &val);
                        mean += val;
                    }
                }
            }
            mean /= count;

            for (int64_t b = 0; b < batch; b++) {
                for (int64_t h = 0; h < height; h++) {
                    for (int64_t w = 0; w < width; w++) {
                        int64_t idx[] = {b, c, h, w};
                        double val;
                        hala_array_get_scalar(input, idx, &val);
                        var += (val - mean) * (val - mean);
                    }
                }
            }
            var /= count;

            // Update running statistics
            double old_mean = hala_array_get_f64(bn->running_mean, c);
            double old_var = hala_array_get_f64(bn->running_var, c);
            hala_array_set_f64(bn->running_mean, c, (1 - bn->momentum) * old_mean + bn->momentum * mean);
            hala_array_set_f64(bn->running_var, c, (1 - bn->momentum) * old_var + bn->momentum * var);
        } else {
            // Use running statistics
            mean = hala_array_get_f64(bn->running_mean, c);
            var = hala_array_get_f64(bn->running_var, c);
        }

        // Normalize and scale
        double gamma = hala_array_get_f64(bn->gamma, c);
        double beta = hala_array_get_f64(bn->beta, c);
        double std = sqrt(var + bn->epsilon);

        for (int64_t b = 0; b < batch; b++) {
            for (int64_t h = 0; h < height; h++) {
                for (int64_t w = 0; w < width; w++) {
                    int64_t idx[] = {b, c, h, w};
                    double val;
                    hala_array_get_scalar(input, idx, &val);
                    double normalized = (val - mean) / std;
                    double scaled = gamma * normalized + beta;
                    hala_array_set_scalar(output, idx, &scaled);
                }
            }
        }
    }

    return output;
}

/* ======================================================================
 *  Dropout
 * ====================================================================== */

hala_array_t* hala_dropout(const hala_array_t* input, double p, bool training) {
    if (!input || p < 0.0 || p >= 1.0) return NULL;

    if (!training) {
        return hala_array_copy(input);
    }

    hala_array_t* output = hala_array_zeros(input->ndim, input->shape, HALA_F64);
    if (!output) return NULL;

    double scale = 1.0 / (1.0 - p);

    for (int64_t i = 0; i < input->size; i++) {
        double rand_val = (double)rand() / RAND_MAX;
        if (rand_val > p) {
            double val = hala_array_get_f64(input, i);
            hala_array_set_f64(output, i, val * scale);
        }
    }

    return output;
}

} /* extern "C" */
