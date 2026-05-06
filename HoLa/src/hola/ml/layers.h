// hola/ml/layers.h - Neural network layers
#pragma once

#include "hola/ml/tensor.h"
#include "hola/core/status.h"
#include <memory>

namespace hola::ml {

// 2D Convolution (NCHW format: batch, channels, height, width)
struct Conv2DParams {
    i32 in_channels = 1;
    i32 out_channels = 1;
    i32 kernel_size = 3;
    i32 stride = 1;
    i32 padding = 0;        // 0 = valid, -1 = same (auto-compute)
    bool bias = true;
};

class Conv2D {
public:
    static Result<Conv2D> create(const Conv2DParams& params);

    // Forward pass: input [N, C_in, H, W] -> output [N, C_out, H_out, W_out]
    Result<Tensor> forward(const Tensor& input) const;

    // Access weights and bias for initialization
    Tensor& weights() { return weights_; }
    Tensor& bias_tensor() { return bias_; }
    const Conv2DParams& params() const { return params_; }

private:
    Conv2DParams params_;
    Tensor weights_;    // [C_out, C_in, K, K]
    Tensor bias_;       // [C_out]
};

// Max Pooling 2D
struct MaxPool2DParams {
    i32 kernel_size = 2;
    i32 stride = 2;     // default = kernel_size
};

Result<Tensor> max_pool_2d(const Tensor& input, const MaxPool2DParams& params = {});

// Average Pooling 2D
Result<Tensor> avg_pool_2d(const Tensor& input, const MaxPool2DParams& params = {});

// Global Average Pooling (reduce H,W to 1,1)
Result<Tensor> global_avg_pool(const Tensor& input);

// Batch Normalization
class BatchNorm {
public:
    static Result<BatchNorm> create(i32 num_features, f32 epsilon = 1e-5f, f32 momentum = 0.1f);

    // Forward pass (training mode: compute running stats; eval mode: use running stats)
    Result<Tensor> forward(const Tensor& input, bool training = false);

    // Access parameters
    Tensor& gamma() { return gamma_; }
    Tensor& beta() { return beta_; }

    void set_eval_mode() { training_ = false; }
    void set_train_mode() { training_ = true; }

private:
    i32 num_features_ = 0;
    f32 epsilon_ = 1e-5f;
    f32 momentum_ = 0.1f;
    bool training_ = false;
    Tensor gamma_;          // scale [C]
    Tensor beta_;           // shift [C]
    Tensor running_mean_;   // [C]
    Tensor running_var_;    // [C]
};

// Linear (fully connected) layer
class Linear {
public:
    static Result<Linear> create(i32 in_features, i32 out_features, bool bias = true);

    // Forward: input [N, in_features] -> output [N, out_features]
    Result<Tensor> forward(const Tensor& input) const;

    Tensor& weights() { return weights_; }
    Tensor& bias_tensor() { return bias_; }

private:
    Tensor weights_;    // [out_features, in_features]
    Tensor bias_;       // [out_features]
    bool has_bias_ = true;
};

// Dropout (training only)
Result<Tensor> dropout(const Tensor& input, f32 p = 0.5f, bool training = true);

// Flatten (reshape to [N, -1])
Result<Tensor> flatten(const Tensor& input);

} // namespace hola::ml
