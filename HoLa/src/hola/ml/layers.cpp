// hola/ml/layers.cpp - Neural network layers implementation
#include "hola/ml/layers.h"
#include "hola/ml/ops.h"
#include <cmath>
#include <algorithm>
#include <random>
#include <limits>

namespace hola::ml {

// ---- Conv2D ----

Result<Conv2D> Conv2D::create(const Conv2DParams& params) {
    if (params.in_channels <= 0 || params.out_channels <= 0)
        return Status::invalid_argument("Conv2D: channels must be positive", "ml");
    if (params.kernel_size <= 0)
        return Status::invalid_argument("Conv2D: kernel_size must be positive", "ml");
    if (params.stride <= 0)
        return Status::invalid_argument("Conv2D: stride must be positive", "ml");

    Conv2D layer;
    layer.params_ = params;
    layer.weights_ = Tensor::zeros({params.out_channels, params.in_channels,
                                     params.kernel_size, params.kernel_size});
    if (params.bias) {
        layer.bias_ = Tensor::zeros({params.out_channels});
    }

    // Xavier uniform initialization
    f32 fan_in = static_cast<f32>(params.in_channels * params.kernel_size * params.kernel_size);
    f32 fan_out = static_cast<f32>(params.out_channels * params.kernel_size * params.kernel_size);
    f32 limit = std::sqrt(6.0f / (fan_in + fan_out));
    std::mt19937 rng(42);
    std::uniform_real_distribution<f32> dist(-limit, limit);
    auto* w = layer.weights_.data_f32();
    for (i64 i = 0; i < layer.weights_.numel(); ++i) {
        w[i] = dist(rng);
    }

    return layer;
}

Result<Tensor> Conv2D::forward(const Tensor& input) const {
    if (input.dtype() != DataType::Float32)
        return Status::invalid_argument("Conv2D: input must be Float32", "ml");
    if (input.ndim() != 4)
        return Status::invalid_argument("Conv2D: input must be 4D [N,C,H,W]", "ml");
    if (input.dim(1) != params_.in_channels)
        return Status::invalid_argument("Conv2D: input channels mismatch", "ml");

    i32 N = input.dim(0);
    i32 C_in = params_.in_channels;
    i32 C_out = params_.out_channels;
    i32 K = params_.kernel_size;
    i32 S = params_.stride;
    i32 H_in = input.dim(2);
    i32 W_in = input.dim(3);

    // Compute effective padding
    i32 pad = params_.padding;
    if (pad == -1) {
        // "same" padding: output size = ceil(input / stride)
        i32 H_out_same = (H_in + S - 1) / S;
        i32 pad_total = std::max(0, (H_out_same - 1) * S + K - H_in);
        pad = pad_total / 2;
    }

    i32 H_out = (H_in + 2 * pad - K) / S + 1;
    i32 W_out = (W_in + 2 * pad - K) / S + 1;

    if (H_out <= 0 || W_out <= 0)
        return Status::invalid_argument("Conv2D: output dimensions non-positive", "ml");

    auto output = Tensor::zeros({N, C_out, H_out, W_out});
    const f32* in_ptr = input.data_f32();
    const f32* w_ptr = weights_.data_f32();
    f32* out_ptr = output.data_f32();

    // Naive 7-nested-loop convolution
    for (i32 n = 0; n < N; ++n) {
        for (i32 oc = 0; oc < C_out; ++oc) {
            for (i32 oh = 0; oh < H_out; ++oh) {
                for (i32 ow = 0; ow < W_out; ++ow) {
                    f32 val = 0.0f;
                    for (i32 ic = 0; ic < C_in; ++ic) {
                        for (i32 kh = 0; kh < K; ++kh) {
                            for (i32 kw = 0; kw < K; ++kw) {
                                i32 ih = oh * S - pad + kh;
                                i32 iw = ow * S - pad + kw;
                                if (ih >= 0 && ih < H_in && iw >= 0 && iw < W_in) {
                                    i64 in_idx = ((i64)n * C_in + ic) * H_in * W_in + ih * W_in + iw;
                                    i64 w_idx = ((i64)oc * C_in + ic) * K * K + kh * K + kw;
                                    val += in_ptr[in_idx] * w_ptr[w_idx];
                                }
                            }
                        }
                    }
                    i64 out_idx = ((i64)n * C_out + oc) * H_out * W_out + oh * W_out + ow;
                    out_ptr[out_idx] = val;
                }
            }
        }
    }

    // Add bias
    if (params_.bias) {
        const f32* b_ptr = bias_.data_f32();
        for (i32 n = 0; n < N; ++n) {
            for (i32 oc = 0; oc < C_out; ++oc) {
                f32 b = b_ptr[oc];
                for (i32 oh = 0; oh < H_out; ++oh) {
                    for (i32 ow = 0; ow < W_out; ++ow) {
                        i64 idx = ((i64)n * C_out + oc) * H_out * W_out + oh * W_out + ow;
                        out_ptr[idx] += b;
                    }
                }
            }
        }
    }

    return output;
}

// ---- Pooling ----

Result<Tensor> max_pool_2d(const Tensor& input, const MaxPool2DParams& params) {
    if (input.dtype() != DataType::Float32)
        return Status::invalid_argument("max_pool_2d: input must be Float32", "ml");
    if (input.ndim() != 4)
        return Status::invalid_argument("max_pool_2d: input must be 4D [N,C,H,W]", "ml");

    i32 N = input.dim(0);
    i32 C = input.dim(1);
    i32 H = input.dim(2);
    i32 W = input.dim(3);
    i32 K = params.kernel_size;
    i32 S = params.stride;

    i32 H_out = (H - K) / S + 1;
    i32 W_out = (W - K) / S + 1;

    if (H_out <= 0 || W_out <= 0)
        return Status::invalid_argument("max_pool_2d: output dimensions non-positive", "ml");

    auto output = Tensor::zeros({N, C, H_out, W_out});
    const f32* in_ptr = input.data_f32();
    f32* out_ptr = output.data_f32();

    for (i32 n = 0; n < N; ++n) {
        for (i32 c = 0; c < C; ++c) {
            for (i32 oh = 0; oh < H_out; ++oh) {
                for (i32 ow = 0; ow < W_out; ++ow) {
                    f32 mx = -std::numeric_limits<f32>::infinity();
                    for (i32 kh = 0; kh < K; ++kh) {
                        for (i32 kw = 0; kw < K; ++kw) {
                            i32 ih = oh * S + kh;
                            i32 iw = ow * S + kw;
                            i64 in_idx = ((i64)n * C + c) * H * W + ih * W + iw;
                            mx = std::max(mx, in_ptr[in_idx]);
                        }
                    }
                    i64 out_idx = ((i64)n * C + c) * H_out * W_out + oh * W_out + ow;
                    out_ptr[out_idx] = mx;
                }
            }
        }
    }

    return output;
}

Result<Tensor> avg_pool_2d(const Tensor& input, const MaxPool2DParams& params) {
    if (input.dtype() != DataType::Float32)
        return Status::invalid_argument("avg_pool_2d: input must be Float32", "ml");
    if (input.ndim() != 4)
        return Status::invalid_argument("avg_pool_2d: input must be 4D [N,C,H,W]", "ml");

    i32 N = input.dim(0);
    i32 C = input.dim(1);
    i32 H = input.dim(2);
    i32 W = input.dim(3);
    i32 K = params.kernel_size;
    i32 S = params.stride;

    i32 H_out = (H - K) / S + 1;
    i32 W_out = (W - K) / S + 1;

    if (H_out <= 0 || W_out <= 0)
        return Status::invalid_argument("avg_pool_2d: output dimensions non-positive", "ml");

    auto output = Tensor::zeros({N, C, H_out, W_out});
    const f32* in_ptr = input.data_f32();
    f32* out_ptr = output.data_f32();
    f32 inv_k2 = 1.0f / static_cast<f32>(K * K);

    for (i32 n = 0; n < N; ++n) {
        for (i32 c = 0; c < C; ++c) {
            for (i32 oh = 0; oh < H_out; ++oh) {
                for (i32 ow = 0; ow < W_out; ++ow) {
                    f32 s = 0.0f;
                    for (i32 kh = 0; kh < K; ++kh) {
                        for (i32 kw = 0; kw < K; ++kw) {
                            i32 ih = oh * S + kh;
                            i32 iw = ow * S + kw;
                            i64 in_idx = ((i64)n * C + c) * H * W + ih * W + iw;
                            s += in_ptr[in_idx];
                        }
                    }
                    i64 out_idx = ((i64)n * C + c) * H_out * W_out + oh * W_out + ow;
                    out_ptr[out_idx] = s * inv_k2;
                }
            }
        }
    }

    return output;
}

Result<Tensor> global_avg_pool(const Tensor& input) {
    if (input.dtype() != DataType::Float32)
        return Status::invalid_argument("global_avg_pool: input must be Float32", "ml");
    if (input.ndim() != 4)
        return Status::invalid_argument("global_avg_pool: input must be 4D [N,C,H,W]", "ml");

    i32 N = input.dim(0);
    i32 C = input.dim(1);
    i32 H = input.dim(2);
    i32 W = input.dim(3);
    f32 inv_hw = 1.0f / static_cast<f32>(H * W);

    auto output = Tensor::zeros({N, C, 1, 1});
    const f32* in_ptr = input.data_f32();
    f32* out_ptr = output.data_f32();

    for (i32 n = 0; n < N; ++n) {
        for (i32 c = 0; c < C; ++c) {
            f32 s = 0.0f;
            for (i32 h = 0; h < H; ++h) {
                for (i32 w = 0; w < W; ++w) {
                    i64 idx = ((i64)n * C + c) * H * W + h * W + w;
                    s += in_ptr[idx];
                }
            }
            i64 out_idx = ((i64)n * C + c);
            out_ptr[out_idx] = s * inv_hw;
        }
    }

    return output;
}

// ---- BatchNorm ----

Result<BatchNorm> BatchNorm::create(i32 num_features, f32 epsilon, f32 momentum) {
    if (num_features <= 0)
        return Status::invalid_argument("BatchNorm: num_features must be positive", "ml");

    BatchNorm bn;
    bn.num_features_ = num_features;
    bn.epsilon_ = epsilon;
    bn.momentum_ = momentum;
    bn.training_ = false;
    bn.gamma_ = Tensor::ones({num_features});
    bn.beta_ = Tensor::zeros({num_features});
    bn.running_mean_ = Tensor::zeros({num_features});
    bn.running_var_ = Tensor::ones({num_features});
    return bn;
}

Result<Tensor> BatchNorm::forward(const Tensor& input, bool training) {
    if (input.dtype() != DataType::Float32)
        return Status::invalid_argument("BatchNorm: input must be Float32", "ml");
    if (input.ndim() != 4)
        return Status::invalid_argument("BatchNorm: input must be 4D [N,C,H,W]", "ml");
    if (input.dim(1) != num_features_)
        return Status::invalid_argument("BatchNorm: channel count mismatch", "ml");

    i32 N = input.dim(0);
    i32 C = num_features_;
    i32 H = input.dim(2);
    i32 W = input.dim(3);
    i32 spatial = H * W;
    i32 count = N * spatial;

    const f32* in_ptr = input.data_f32();
    const f32* g = gamma_.data_f32();
    const f32* b = beta_.data_f32();

    auto output = Tensor::zeros(input.shape());
    f32* out_ptr = output.data_f32();

    if (training || training_) {
        // Compute batch mean and variance per channel
        for (i32 c = 0; c < C; ++c) {
            f32 ch_mean = 0.0f;
            for (i32 n = 0; n < N; ++n) {
                for (i32 s = 0; s < spatial; ++s) {
                    i64 idx = ((i64)n * C + c) * spatial + s;
                    ch_mean += in_ptr[idx];
                }
            }
            ch_mean /= static_cast<f32>(count);

            f32 ch_var = 0.0f;
            for (i32 n = 0; n < N; ++n) {
                for (i32 s = 0; s < spatial; ++s) {
                    i64 idx = ((i64)n * C + c) * spatial + s;
                    f32 diff = in_ptr[idx] - ch_mean;
                    ch_var += diff * diff;
                }
            }
            ch_var /= static_cast<f32>(count);

            // Update running stats
            f32* rm = running_mean_.data_f32();
            f32* rv = running_var_.data_f32();
            rm[c] = (1.0f - momentum_) * rm[c] + momentum_ * ch_mean;
            rv[c] = (1.0f - momentum_) * rv[c] + momentum_ * ch_var;

            // Normalize
            f32 inv_std = 1.0f / std::sqrt(ch_var + epsilon_);
            for (i32 n = 0; n < N; ++n) {
                for (i32 s = 0; s < spatial; ++s) {
                    i64 idx = ((i64)n * C + c) * spatial + s;
                    out_ptr[idx] = (in_ptr[idx] - ch_mean) * inv_std * g[c] + b[c];
                }
            }
        }
    } else {
        // Eval mode: use running stats
        const f32* rm = running_mean_.data_f32();
        const f32* rv = running_var_.data_f32();
        for (i32 c = 0; c < C; ++c) {
            f32 inv_std = 1.0f / std::sqrt(rv[c] + epsilon_);
            for (i32 n = 0; n < N; ++n) {
                for (i32 s = 0; s < spatial; ++s) {
                    i64 idx = ((i64)n * C + c) * spatial + s;
                    out_ptr[idx] = (in_ptr[idx] - rm[c]) * inv_std * g[c] + b[c];
                }
            }
        }
    }

    return output;
}

// ---- Linear ----

Result<Linear> Linear::create(i32 in_features, i32 out_features, bool bias) {
    if (in_features <= 0 || out_features <= 0)
        return Status::invalid_argument("Linear: features must be positive", "ml");

    Linear layer;
    layer.has_bias_ = bias;
    layer.weights_ = Tensor::zeros({out_features, in_features});
    if (bias) {
        layer.bias_ = Tensor::zeros({out_features});
    }

    // Xavier uniform initialization
    f32 limit = std::sqrt(6.0f / static_cast<f32>(in_features + out_features));
    std::mt19937 rng(42);
    std::uniform_real_distribution<f32> dist(-limit, limit);
    auto* w = layer.weights_.data_f32();
    for (i64 i = 0; i < layer.weights_.numel(); ++i) {
        w[i] = dist(rng);
    }

    return layer;
}

Result<Tensor> Linear::forward(const Tensor& input) const {
    if (input.dtype() != DataType::Float32)
        return Status::invalid_argument("Linear: input must be Float32", "ml");
    if (input.ndim() != 2)
        return Status::invalid_argument("Linear: input must be 2D [N, in_features]", "ml");

    i32 N = input.dim(0);
    i32 in_f = input.dim(1);
    i32 out_f = weights_.dim(0);

    if (in_f != weights_.dim(1))
        return Status::invalid_argument("Linear: input features mismatch", "ml");

    auto output = Tensor::zeros({N, out_f});
    const f32* in_ptr = input.data_f32();
    const f32* w_ptr = weights_.data_f32();
    f32* out_ptr = output.data_f32();

    // output = input * weights^T
    for (i32 n = 0; n < N; ++n) {
        for (i32 o = 0; o < out_f; ++o) {
            f32 val = 0.0f;
            for (i32 k = 0; k < in_f; ++k) {
                val += in_ptr[n * in_f + k] * w_ptr[o * in_f + k];
            }
            out_ptr[n * out_f + o] = val;
        }
    }

    // Add bias
    if (has_bias_) {
        const f32* b_ptr = bias_.data_f32();
        for (i32 n = 0; n < N; ++n) {
            for (i32 o = 0; o < out_f; ++o) {
                out_ptr[n * out_f + o] += b_ptr[o];
            }
        }
    }

    return output;
}

// ---- Dropout ----

Result<Tensor> dropout(const Tensor& input, f32 p, bool training) {
    if (input.dtype() != DataType::Float32)
        return Status::invalid_argument("dropout: input must be Float32", "ml");
    if (p < 0.0f || p >= 1.0f)
        return Status::invalid_argument("dropout: p must be in [0, 1)", "ml");

    auto output = input.clone();

    if (!training || p == 0.0f) {
        return output;
    }

    f32* out_ptr = output.data_f32();
    f32 scale = 1.0f / (1.0f - p);
    std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<f32> dist(0.0f, 1.0f);

    for (i64 i = 0; i < output.numel(); ++i) {
        if (dist(rng) < p) {
            out_ptr[i] = 0.0f;
        } else {
            out_ptr[i] *= scale;
        }
    }

    return output;
}

// ---- Flatten ----

Result<Tensor> flatten(const Tensor& input) {
    if (input.ndim() < 2)
        return Status::invalid_argument("flatten: input must have at least 2 dimensions", "ml");

    i32 N = input.dim(0);
    i64 flat_size = input.numel() / N;
    return input.reshape({N, static_cast<i32>(flat_size)});
}

} // namespace hola::ml
