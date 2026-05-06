/**
 * hala_nn_ops.cu - CUDA Kernels for Neural Network Operations
 *
 * High-performance CUDA implementations for:
 *   - Convolution (im2col + GEMM)
 *   - Pooling operations
 *   - Batch normalization
 *   - Activation functions
 *   - Attention mechanisms
 *
 * Supports mixed precision (FP16/FP32) and optimized memory access patterns.
 *
 * Copyright (c) HaLa Project
 */
#ifdef HALA_ENABLE_CUDA

#include "hala_nn_layers.h"
#include <cuda_runtime.h>
#include <cuda_fp16.h>

/* ================================================================== */
/*  CUDA Utility Macros                                                */
/* ================================================================== */

#define CUDA_CHECK(call) \
    do { \
        cudaError_t err = call; \
        if (err != cudaSuccess) { \
            fprintf(stderr, "CUDA error at %s:%d: %s\n", \
                    __FILE__, __LINE__, cudaGetErrorString(err)); \
            return HALA_ERROR_CUDA; \
        } \
    } while(0)

#define CUDA_KERNEL_LOOP(i, n) \
    for (int i = blockIdx.x * blockDim.x + threadIdx.x; \
         i < (n); \
         i += blockDim.x * gridDim.x)

/* ================================================================== */
/*  Convolution Kernels                                                */
/* ================================================================== */

/**
 * Im2Col kernel for 2D convolution
 * Transforms input tensor into column matrix for GEMM-based convolution
 */
__global__ void im2col_2d_kernel(
    const float* data_im,
    int channels, int height, int width,
    int kernel_h, int kernel_w,
    int pad_h, int pad_w,
    int stride_h, int stride_w,
    int dilation_h, int dilation_w,
    int height_col, int width_col,
    float* data_col
) {
    CUDA_KERNEL_LOOP(index, channels * height_col * width_col) {
        int w_out = index % width_col;
        int h_out = (index / width_col) % height_col;
        int c_im = index / (width_col * height_col);

        int c_col = c_im * kernel_h * kernel_w;
        int h_offset = h_out * stride_h - pad_h;
        int w_offset = w_out * stride_w - pad_w;

        float* data_col_ptr = data_col + (c_col * height_col + h_out) * width_col + w_out;
        const float* data_im_ptr = data_im + (c_im * height + h_offset) * width + w_offset;

        for (int i = 0; i < kernel_h; ++i) {
            for (int j = 0; j < kernel_w; ++j) {
                int h_im = h_offset + i * dilation_h;
                int w_im = w_offset + j * dilation_w;

                *data_col_ptr = (h_im >= 0 && w_im >= 0 && h_im < height && w_im < width)
                    ? data_im_ptr[i * dilation_h * width + j * dilation_w]
                    : 0.0f;

                data_col_ptr += height_col * width_col;
            }
        }
    }
}

/**
 * Col2Im kernel for convolution backward pass
 */
__global__ void col2im_2d_kernel(
    const float* data_col,
    int channels, int height, int width,
    int kernel_h, int kernel_w,
    int pad_h, int pad_w,
    int stride_h, int stride_w,
    int dilation_h, int dilation_w,
    int height_col, int width_col,
    float* data_im
) {
    CUDA_KERNEL_LOOP(index, channels * height * width) {
        float val = 0;
        int w_im = index % width + pad_w;
        int h_im = (index / width) % height + pad_h;
        int c_im = index / (width * height);

        int kernel_extent_w = (kernel_w - 1) * dilation_w + 1;
        int kernel_extent_h = (kernel_h - 1) * dilation_h + 1;

        int w_col_start = (w_im < kernel_extent_w) ? 0 : (w_im - kernel_extent_w) / stride_w + 1;
        int w_col_end = min(w_im / stride_w + 1, width_col);
        int h_col_start = (h_im < kernel_extent_h) ? 0 : (h_im - kernel_extent_h) / stride_h + 1;
        int h_col_end = min(h_im / stride_h + 1, height_col);

        for (int h_col = h_col_start; h_col < h_col_end; ++h_col) {
            for (int w_col = w_col_start; w_col < w_col_end; ++w_col) {
                int h_k = (h_im - h_col * stride_h);
                int w_k = (w_im - w_col * stride_w);

                if (h_k % dilation_h == 0 && w_k % dilation_w == 0) {
                    h_k /= dilation_h;
                    w_k /= dilation_w;

                    if (h_k >= 0 && h_k < kernel_h && w_k >= 0 && w_k < kernel_w) {
                        int c_col = (c_im * kernel_h + h_k) * kernel_w + w_k;
                        val += data_col[(c_col * height_col + h_col) * width_col + w_col];
                    }
                }
            }
        }
        data_im[index] = val;
    }
}

/* ================================================================== */
/*  Pooling Kernels                                                    */
/* ================================================================== */

/**
 * Max Pooling 2D Forward
 */
__global__ void max_pool2d_forward_kernel(
    const float* input,
    int batch, int channels, int height, int width,
    int kernel_h, int kernel_w,
    int stride_h, int stride_w,
    int pad_h, int pad_w,
    int out_h, int out_w,
    float* output,
    int* mask  // For backward pass
) {
    CUDA_KERNEL_LOOP(index, batch * channels * out_h * out_w) {
        int pw = index % out_w;
        int ph = (index / out_w) % out_h;
        int c = (index / out_w / out_h) % channels;
        int n = index / out_w / out_h / channels;

        int hstart = ph * stride_h - pad_h;
        int wstart = pw * stride_w - pad_w;
        int hend = min(hstart + kernel_h, height);
        int wend = min(wstart + kernel_w, width);
        hstart = max(hstart, 0);
        wstart = max(wstart, 0);

        float maxval = -FLT_MAX;
        int maxidx = -1;
        const float* input_slice = input + (n * channels + c) * height * width;

        for (int h = hstart; h < hend; ++h) {
            for (int w = wstart; w < wend; ++w) {
                int idx = h * width + w;
                if (input_slice[idx] > maxval) {
                    maxval = input_slice[idx];
                    maxidx = idx;
                }
            }
        }

        output[index] = maxval;
        if (mask) mask[index] = maxidx;
    }
}

/**
 * Max Pooling 2D Backward
 */
__global__ void max_pool2d_backward_kernel(
    const float* grad_output,
    const int* mask,
    int batch, int channels, int height, int width,
    int out_h, int out_w,
    float* grad_input
) {
    CUDA_KERNEL_LOOP(index, batch * channels * out_h * out_w) {
        int pw = index % out_w;
        int ph = (index / out_w) % out_h;
        int c = (index / out_w / out_h) % channels;
        int n = index / out_w / out_h / channels;

        int maxidx = mask[index];
        if (maxidx >= 0) {
            atomicAdd(&grad_input[(n * channels + c) * height * width + maxidx],
                     grad_output[index]);
        }
    }
}

/**
 * Average Pooling 2D Forward
 */
__global__ void avg_pool2d_forward_kernel(
    const float* input,
    int batch, int channels, int height, int width,
    int kernel_h, int kernel_w,
    int stride_h, int stride_w,
    int pad_h, int pad_w,
    int out_h, int out_w,
    float* output
) {
    CUDA_KERNEL_LOOP(index, batch * channels * out_h * out_w) {
        int pw = index % out_w;
        int ph = (index / out_w) % out_h;
        int c = (index / out_w / out_h) % channels;
        int n = index / out_w / out_h / channels;

        int hstart = ph * stride_h - pad_h;
        int wstart = pw * stride_w - pad_w;
        int hend = min(hstart + kernel_h, height);
        int wend = min(wstart + kernel_w, width);
        hstart = max(hstart, 0);
        wstart = max(wstart, 0);

        float sum = 0.0f;
        int count = 0;
        const float* input_slice = input + (n * channels + c) * height * width;

        for (int h = hstart; h < hend; ++h) {
            for (int w = wstart; w < wend; ++w) {
                sum += input_slice[h * width + w];
                count++;
            }
        }

        output[index] = sum / count;
    }
}

/* ================================================================== */
/*  Batch Normalization Kernels                                        */
/* ================================================================== */

/**
 * Batch Normalization Forward (Training)
 */
__global__ void batchnorm_forward_train_kernel(
    const float* input,
    const float* gamma,
    const float* beta,
    int batch, int channels, int spatial_size,
    float eps,
    float* output,
    float* mean,
    float* var
) {
    int c = blockIdx.x;

    // Compute mean
    float sum = 0.0f;
    for (int n = 0; n < batch; ++n) {
        for (int s = threadIdx.x; s < spatial_size; s += blockDim.x) {
            sum += input[(n * channels + c) * spatial_size + s];
        }
    }

    __shared__ float shared_sum[256];
    shared_sum[threadIdx.x] = sum;
    __syncthreads();

    // Reduce sum
    for (int stride = blockDim.x / 2; stride > 0; stride >>= 1) {
        if (threadIdx.x < stride) {
            shared_sum[threadIdx.x] += shared_sum[threadIdx.x + stride];
        }
        __syncthreads();
    }

    float channel_mean = shared_sum[0] / (batch * spatial_size);
    if (threadIdx.x == 0) {
        mean[c] = channel_mean;
    }
    __syncthreads();

    // Compute variance
    float var_sum = 0.0f;
    for (int n = 0; n < batch; ++n) {
        for (int s = threadIdx.x; s < spatial_size; s += blockDim.x) {
            float val = input[(n * channels + c) * spatial_size + s];
            float diff = val - channel_mean;
            var_sum += diff * diff;
        }
    }

    shared_sum[threadIdx.x] = var_sum;
    __syncthreads();

    // Reduce variance
    for (int stride = blockDim.x / 2; stride > 0; stride >>= 1) {
        if (threadIdx.x < stride) {
            shared_sum[threadIdx.x] += shared_sum[threadIdx.x + stride];
        }
        __syncthreads();
    }

    float channel_var = shared_sum[0] / (batch * spatial_size);
    if (threadIdx.x == 0) {
        var[c] = channel_var;
    }
    __syncthreads();

    // Normalize and scale
    float inv_std = rsqrtf(channel_var + eps);
    float scale = gamma[c];
    float shift = beta[c];

    for (int n = 0; n < batch; ++n) {
        for (int s = threadIdx.x; s < spatial_size; s += blockDim.x) {
            int idx = (n * channels + c) * spatial_size + s;
            float normalized = (input[idx] - channel_mean) * inv_std;
            output[idx] = normalized * scale + shift;
        }
    }
}

/* ================================================================== */
/*  Activation Function Kernels                                        */
/* ================================================================== */

/**
 * ReLU Forward
 */
__global__ void relu_forward_kernel(const float* input, float* output, int n) {
    CUDA_KERNEL_LOOP(i, n) {
        output[i] = fmaxf(0.0f, input[i]);
    }
}

/**
 * ReLU Backward
 */
__global__ void relu_backward_kernel(
    const float* grad_output,
    const float* input,
    float* grad_input,
    int n
) {
    CUDA_KERNEL_LOOP(i, n) {
        grad_input[i] = (input[i] > 0.0f) ? grad_output[i] : 0.0f;
    }
}

/**
 * GELU Forward (Gaussian Error Linear Unit)
 * GELU(x) = x * Φ(x) where Φ is the CDF of standard normal distribution
 * Approximation: GELU(x) ≈ 0.5 * x * (1 + tanh(√(2/π) * (x + 0.044715 * x³)))
 */
__global__ void gelu_forward_kernel(const float* input, float* output, int n) {
    const float sqrt_2_over_pi = 0.7978845608f;
    const float coeff = 0.044715f;

    CUDA_KERNEL_LOOP(i, n) {
        float x = input[i];
        float x_cubed = x * x * x;
        float inner = sqrt_2_over_pi * (x + coeff * x_cubed);
        output[i] = 0.5f * x * (1.0f + tanhf(inner));
    }
}

/**
 * Swish/SiLU Forward
 * Swish(x) = x * sigmoid(x)
 */
__global__ void swish_forward_kernel(const float* input, float* output, int n) {
    CUDA_KERNEL_LOOP(i, n) {
        float x = input[i];
        float sigmoid_x = 1.0f / (1.0f + expf(-x));
        output[i] = x * sigmoid_x;
    }
}

/**
 * Mish Forward
 * Mish(x) = x * tanh(softplus(x)) = x * tanh(ln(1 + e^x))
 */
__global__ void mish_forward_kernel(const float* input, float* output, int n) {
    CUDA_KERNEL_LOOP(i, n) {
        float x = input[i];
        float softplus = logf(1.0f + expf(x));
        output[i] = x * tanhf(softplus);
    }
}

/* ================================================================== */
/*  Softmax Kernels                                                    */
/* ================================================================== */

/**
 * Softmax Forward (numerically stable)
 */
__global__ void softmax_forward_kernel(
    const float* input,
    float* output,
    int batch,
    int dim,
    int stride
) {
    extern __shared__ float shared_data[];

    int b = blockIdx.x;
    const float* input_row = input + b * stride;
    float* output_row = output + b * stride;

    // Find max for numerical stability
    float max_val = -FLT_MAX;
    for (int i = threadIdx.x; i < dim; i += blockDim.x) {
        max_val = fmaxf(max_val, input_row[i]);
    }

    shared_data[threadIdx.x] = max_val;
    __syncthreads();

    // Reduce max
    for (int stride = blockDim.x / 2; stride > 0; stride >>= 1) {
        if (threadIdx.x < stride) {
            shared_data[threadIdx.x] = fmaxf(shared_data[threadIdx.x],
                                             shared_data[threadIdx.x + stride]);
        }
        __syncthreads();
    }

    max_val = shared_data[0];
    __syncthreads();

    // Compute exp and sum
    float sum = 0.0f;
    for (int i = threadIdx.x; i < dim; i += blockDim.x) {
        float exp_val = expf(input_row[i] - max_val);
        output_row[i] = exp_val;
        sum += exp_val;
    }

    shared_data[threadIdx.x] = sum;
    __syncthreads();

    // Reduce sum
    for (int stride = blockDim.x / 2; stride > 0; stride >>= 1) {
        if (threadIdx.x < stride) {
            shared_data[threadIdx.x] += shared_data[threadIdx.x + stride];
        }
        __syncthreads();
    }

    sum = shared_data[0];

    // Normalize
    for (int i = threadIdx.x; i < dim; i += blockDim.x) {
        output_row[i] /= sum;
    }
}

/* ================================================================== */
/*  Attention Kernels                                                  */
/* ================================================================== */

/**
 * Scaled Dot-Product Attention
 * Attention(Q, K, V) = softmax(QK^T / √d_k)V
 */
__global__ void scaled_dot_product_attention_kernel(
    const float* query,     // [batch, num_heads, seq_len, head_dim]
    const float* key,       // [batch, num_heads, seq_len, head_dim]
    const float* value,     // [batch, num_heads, seq_len, head_dim]
    const float* mask,      // [seq_len, seq_len] or NULL
    int batch, int num_heads, int seq_len, int head_dim,
    float scale,
    float* output           // [batch, num_heads, seq_len, head_dim]
) {
    // This is a simplified version - production code would use more optimized approach
    int b = blockIdx.x / num_heads;
    int h = blockIdx.x % num_heads;
    int i = threadIdx.x;  // query position

    if (i >= seq_len) return;

    const float* q = query + (b * num_heads + h) * seq_len * head_dim + i * head_dim;
    const float* k_base = key + (b * num_heads + h) * seq_len * head_dim;
    const float* v_base = value + (b * num_heads + h) * seq_len * head_dim;
    float* out = output + (b * num_heads + h) * seq_len * head_dim + i * head_dim;

    // Compute attention scores
    extern __shared__ float scores[];
    for (int j = 0; j < seq_len; ++j) {
        const float* k = k_base + j * head_dim;
        float score = 0.0f;
        for (int d = 0; d < head_dim; ++d) {
            score += q[d] * k[d];
        }
        score *= scale;

        if (mask && mask[i * seq_len + j] == 0.0f) {
            score = -FLT_MAX;
        }
        scores[j] = score;
    }

    // Softmax
    float max_score = -FLT_MAX;
    for (int j = 0; j < seq_len; ++j) {
        max_score = fmaxf(max_score, scores[j]);
    }

    float sum = 0.0f;
    for (int j = 0; j < seq_len; ++j) {
        scores[j] = expf(scores[j] - max_score);
        sum += scores[j];
    }

    for (int j = 0; j < seq_len; ++j) {
        scores[j] /= sum;
    }

    // Weighted sum of values
    for (int d = 0; d < head_dim; ++d) {
        float result = 0.0f;
        for (int j = 0; j < seq_len; ++j) {
            const float* v = v_base + j * head_dim;
            result += scores[j] * v[d];
        }
        out[d] = result;
    }
}

/* ================================================================== */
/*  Mixed Precision Kernels (FP16)                                     */
/* ================================================================== */

#if __CUDA_ARCH__ >= 530

/**
 * FP16 Matrix Multiplication using Tensor Cores (if available)
 */
__global__ void fp16_matmul_kernel(
    const __half* A,
    const __half* B,
    __half* C,
    int M, int N, int K,
    float alpha, float beta
) {
    // Simplified version - production would use wmma API for Tensor Cores
    int row = blockIdx.y * blockDim.y + threadIdx.y;
    int col = blockIdx.x * blockDim.x + threadIdx.x;

    if (row < M && col < N) {
        float sum = 0.0f;
        for (int k = 0; k < K; ++k) {
            sum += __half2float(A[row * K + k]) * __half2float(B[k * N + col]);
        }

        float c_val = __half2float(C[row * N + col]);
        C[row * N + col] = __float2half(alpha * sum + beta * c_val);
    }
}

#endif // __CUDA_ARCH__ >= 530

#endif // HALA_ENABLE_CUDA
