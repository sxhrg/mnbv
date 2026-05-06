#include "gan_base.hpp"
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <cmath>

namespace hala {
namespace gan {

// Tensor实现
Tensor::Tensor(const std::vector<size_t>& shape) : shape(shape) {
    size_t total_size = 1;
    for (auto dim : shape) total_size *= dim;
    data.resize(total_size, 0.0f);
}

Tensor::Tensor(const std::vector<float>& data, const std::vector<size_t>& shape)
    : data(data), shape(shape) {}

size_t Tensor::size() const {
    size_t total = 1;
    for (auto dim : shape) total *= dim;
    return total;
}

void Tensor::reshape(const std::vector<size_t>& new_shape) {
    size_t new_size = 1;
    for (auto dim : new_shape) new_size *= dim;
    if (new_size != size()) {
        throw std::runtime_error("Reshape size mismatch");
    }
    shape = new_shape;
}

Tensor Tensor::clone() const {
    return Tensor(data, shape);
}

Tensor Tensor::operator+(const Tensor& other) const {
    if (shape != other.shape) {
        throw std::runtime_error("Shape mismatch in addition");
    }
    Tensor result(shape);
    for (size_t i = 0; i < data.size(); ++i) {
        result.data[i] = data[i] + other.data[i];
    }
    return result;
}

Tensor Tensor::operator-(const Tensor& other) const {
    if (shape != other.shape) {
        throw std::runtime_error("Shape mismatch in subtraction");
    }
    Tensor result(shape);
    for (size_t i = 0; i < data.size(); ++i) {
        result.data[i] = data[i] - other.data[i];
    }
    return result;
}

Tensor Tensor::operator*(const Tensor& other) const {
    if (shape != other.shape) {
        throw std::runtime_error("Shape mismatch in multiplication");
    }
    Tensor result(shape);
    for (size_t i = 0; i < data.size(); ++i) {
        result.data[i] = data[i] * other.data[i];
    }
    return result;
}

Tensor Tensor::operator*(float scalar) const {
    Tensor result(shape);
    for (size_t i = 0; i < data.size(); ++i) {
        result.data[i] = data[i] * scalar;
    }
    return result;
}

float Tensor::mean() const {
    float sum = 0.0f;
    for (float val : data) sum += val;
    return sum / data.size();
}

float Tensor::std() const {
    float m = mean();
    float variance = 0.0f;
    for (float val : data) {
        float diff = val - m;
        variance += diff * diff;
    }
    return std::sqrt(variance / data.size());
}

Tensor Tensor::normalize() const {
    float m = mean();
    float s = std();
    Tensor result(shape);
    for (size_t i = 0; i < data.size(); ++i) {
        result.data[i] = (data[i] - m) / (s + 1e-8f);
    }
    return result;
}

// AdamOptimizer实现
AdamOptimizer::AdamOptimizer(float lr, float b1, float b2, float eps)
    : learning_rate(lr), beta1(b1), beta2(b2), epsilon(eps), t(0) {}

void AdamOptimizer::step(std::vector<Tensor>& params, const std::vector<Tensor>& grads) {
    if (m.empty()) {
        m.resize(params.size());
        v.resize(params.size());
        for (size_t i = 0; i < params.size(); ++i) {
            m[i] = Tensor(params[i].shape);
            v[i] = Tensor(params[i].shape);
        }
    }

    t++;
    for (size_t i = 0; i < params.size(); ++i) {
        // 更新一阶矩估计
        for (size_t j = 0; j < m[i].data.size(); ++j) {
            m[i].data[j] = beta1 * m[i].data[j] + (1 - beta1) * grads[i].data[j];
        }

        // 更新二阶矩估计
        for (size_t j = 0; j < v[i].data.size(); ++j) {
            v[i].data[j] = beta2 * v[i].data[j] + (1 - beta2) * grads[i].data[j] * grads[i].data[j];
        }

        // 偏差修正
        float m_hat_coef = 1.0f / (1.0f - std::pow(beta1, t));
        float v_hat_coef = 1.0f / (1.0f - std::pow(beta2, t));

        // 更新参数
        for (size_t j = 0; j < params[i].data.size(); ++j) {
            float m_hat = m[i].data[j] * m_hat_coef;
            float v_hat = v[i].data[j] * v_hat_coef;
            params[i].data[j] -= learning_rate * m_hat / (std::sqrt(v_hat) + epsilon);
        }
    }
}

void AdamOptimizer::zero_grad() {
    // Adam优化器不需要显式清零梯度
}

// RMSpropOptimizer实现
RMSpropOptimizer::RMSpropOptimizer(float lr, float alpha, float eps)
    : learning_rate(lr), alpha(alpha), epsilon(eps) {}

void RMSpropOptimizer::step(std::vector<Tensor>& params, const std::vector<Tensor>& grads) {
    if (v.empty()) {
        v.resize(params.size());
        for (size_t i = 0; i < params.size(); ++i) {
            v[i] = Tensor(params[i].shape);
        }
    }

    for (size_t i = 0; i < params.size(); ++i) {
        for (size_t j = 0; j < v[i].data.size(); ++j) {
            v[i].data[j] = alpha * v[i].data[j] + (1 - alpha) * grads[i].data[j] * grads[i].data[j];
            params[i].data[j] -= learning_rate * grads[i].data[j] / (std::sqrt(v[i].data[j]) + epsilon);
        }
    }
}

void RMSpropOptimizer::zero_grad() {
    // RMSprop优化器不需要显式清零梯度
}

// LinearLayer实现
LinearLayer::LinearLayer(size_t in_features, size_t out_features)
    : in_features(in_features), out_features(out_features) {
    weights = Tensor({out_features, in_features});
    bias = Tensor({out_features});
    grad_weights = Tensor({out_features, in_features});
    grad_bias = Tensor({out_features});
    initialize_weights();
}

void LinearLayer::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float std = std::sqrt(2.0f / in_features);
    std::normal_distribution<float> dist(0.0f, std);

    for (auto& w : weights.data) w = dist(gen);
    for (auto& b : bias.data) b = 0.0f;
}

Tensor LinearLayer::forward(const Tensor& input) {
    last_input = input.clone();
    size_t batch_size = input.shape[0];
    Tensor output({batch_size, out_features});

    // 矩阵乘法: output = input * weights^T + bias
    for (size_t b = 0; b < batch_size; ++b) {
        for (size_t o = 0; o < out_features; ++o) {
            float sum = bias.data[o];
            for (size_t i = 0; i < in_features; ++i) {
                sum += input.data[b * in_features + i] * weights.data[o * in_features + i];
            }
            output.data[b * out_features + o] = sum;
        }
    }

    return output;
}

Tensor LinearLayer::backward(const Tensor& grad_output) {
    size_t batch_size = grad_output.shape[0];
    Tensor grad_input({batch_size, in_features});

    // 计算输入梯度
    for (size_t b = 0; b < batch_size; ++b) {
        for (size_t i = 0; i < in_features; ++i) {
            float sum = 0.0f;
            for (size_t o = 0; o < out_features; ++o) {
                sum += grad_output.data[b * out_features + o] * weights.data[o * in_features + i];
            }
            grad_input.data[b * in_features + i] = sum;
        }
    }

    // 计算权重梯度
    for (size_t o = 0; o < out_features; ++o) {
        for (size_t i = 0; i < in_features; ++i) {
            float sum = 0.0f;
            for (size_t b = 0; b < batch_size; ++b) {
                sum += grad_output.data[b * out_features + o] * last_input.data[b * in_features + i];
            }
            grad_weights.data[o * in_features + i] = sum / batch_size;
        }
    }

    // 计算偏置梯度
    for (size_t o = 0; o < out_features; ++o) {
        float sum = 0.0f;
        for (size_t b = 0; b < batch_size; ++b) {
            sum += grad_output.data[b * out_features + o];
        }
        grad_bias.data[o] = sum / batch_size;
    }

    return grad_input;
}

std::vector<Tensor> LinearLayer::parameters() const {
    return {weights, bias};
}

std::vector<Tensor> LinearLayer::gradients() const {
    return {grad_weights, grad_bias};
}

// ActivationLayer实现
ActivationLayer::ActivationLayer(ActivationType type, float alpha)
    : type(type), alpha(alpha) {}

Tensor ActivationLayer::forward(const Tensor& input) {
    last_input = input.clone();
    Tensor output(input.shape);

    switch (type) {
        case ActivationType::RELU:
            for (size_t i = 0; i < input.data.size(); ++i) {
                output.data[i] = std::max(0.0f, input.data[i]);
            }
            break;
        case ActivationType::LEAKY_RELU:
            for (size_t i = 0; i < input.data.size(); ++i) {
                output.data[i] = input.data[i] > 0 ? input.data[i] : alpha * input.data[i];
            }
            break;
        case ActivationType::TANH:
            for (size_t i = 0; i < input.data.size(); ++i) {
                output.data[i] = std::tanh(input.data[i]);
            }
            break;
        case ActivationType::SIGMOID:
            for (size_t i = 0; i < input.data.size(); ++i) {
                output.data[i] = 1.0f / (1.0f + std::exp(-input.data[i]));
            }
            break;
        case ActivationType::NONE:
            output = input.clone();
            break;
    }

    return output;
}

Tensor ActivationLayer::backward(const Tensor& grad_output) {
    Tensor grad_input(grad_output.shape);

    switch (type) {
        case ActivationType::RELU:
            for (size_t i = 0; i < grad_output.data.size(); ++i) {
                grad_input.data[i] = last_input.data[i] > 0 ? grad_output.data[i] : 0.0f;
            }
            break;
        case ActivationType::LEAKY_RELU:
            for (size_t i = 0; i < grad_output.data.size(); ++i) {
                grad_input.data[i] = last_input.data[i] > 0 ? grad_output.data[i] : alpha * grad_output.data[i];
            }
            break;
        case ActivationType::TANH:
            for (size_t i = 0; i < grad_output.data.size(); ++i) {
                float tanh_val = std::tanh(last_input.data[i]);
                grad_input.data[i] = grad_output.data[i] * (1.0f - tanh_val * tanh_val);
            }
            break;
        case ActivationType::SIGMOID:
            for (size_t i = 0; i < grad_output.data.size(); ++i) {
                float sig = 1.0f / (1.0f + std::exp(-last_input.data[i]));
                grad_input.data[i] = grad_output.data[i] * sig * (1.0f - sig);
            }
            break;
        case ActivationType::NONE:
            grad_input = grad_output.clone();
            break;
    }

    return grad_input;
}

// GANBase实现
GANBase::GANBase(const GANConfig& config) : config(config) {
    std::random_device rd;
    rng.seed(rd());

    optimizer_g = std::make_unique<AdamOptimizer>(
        config.learning_rate_g, config.beta1, config.beta2);
    optimizer_d = std::make_unique<AdamOptimizer>(
        config.learning_rate_d, config.beta1, config.beta2);
}

Tensor GANBase::sample_noise(size_t batch_size) {
    std::normal_distribution<float> dist(0.0f, 1.0f);
    Tensor noise({batch_size, config.latent_dim});
    for (auto& val : noise.data) {
        val = dist(rng);
    }
    return noise;
}

void GANBase::train(const std::vector<Tensor>& dataset) {
    for (size_t epoch = 0; epoch < config.num_epochs; ++epoch) {
        auto batches = utils::create_mini_batches(dataset, config.batch_size);

        float epoch_g_loss = 0.0f;
        float epoch_d_loss = 0.0f;

        for (const auto& batch : batches) {
            train_step(batch);
            epoch_g_loss += g_losses.back();
            epoch_d_loss += d_losses.back();
        }

        epoch_g_loss /= batches.size();
        epoch_d_loss /= batches.size();

        if ((epoch + 1) % config.save_interval == 0) {
            save_checkpoint(config.checkpoint_dir + "/epoch_" + std::to_string(epoch + 1) + ".ckpt");
        }
    }
}

void GANBase::save_checkpoint(const std::string& path) {
    // 简化的检查点保存实现
}

void GANBase::load_checkpoint(const std::string& path) {
    // 简化的检查点加载实现
}

// GANLoss实现
float GANLoss::binary_cross_entropy(const Tensor& pred, const Tensor& target) {
    float loss = 0.0f;
    for (size_t i = 0; i < pred.data.size(); ++i) {
        float p = std::max(1e-7f, std::min(1.0f - 1e-7f, pred.data[i]));
        loss += -(target.data[i] * std::log(p) + (1 - target.data[i]) * std::log(1 - p));
    }
    return loss / pred.data.size();
}

Tensor GANLoss::binary_cross_entropy_grad(const Tensor& pred, const Tensor& target) {
    Tensor grad(pred.shape);
    for (size_t i = 0; i < pred.data.size(); ++i) {
        float p = std::max(1e-7f, std::min(1.0f - 1e-7f, pred.data[i]));
        grad.data[i] = -(target.data[i] / p - (1 - target.data[i]) / (1 - p));
    }
    return grad;
}

float GANLoss::mean_squared_error(const Tensor& pred, const Tensor& target) {
    float loss = 0.0f;
    for (size_t i = 0; i < pred.data.size(); ++i) {
        float diff = pred.data[i] - target.data[i];
        loss += diff * diff;
    }
    return loss / pred.data.size();
}

Tensor GANLoss::mean_squared_error_grad(const Tensor& pred, const Tensor& target) {
    Tensor grad(pred.shape);
    for (size_t i = 0; i < pred.data.size(); ++i) {
        grad.data[i] = 2.0f * (pred.data[i] - target.data[i]) / pred.data.size();
    }
    return grad;
}

float GANLoss::wasserstein_loss(const Tensor& pred, bool real) {
    float loss = 0.0f;
    float sign = real ? -1.0f : 1.0f;
    for (float val : pred.data) {
        loss += sign * val;
    }
    return loss / pred.data.size();
}

Tensor GANLoss::wasserstein_loss_grad(const Tensor& pred, bool real) {
    Tensor grad(pred.shape);
    float sign = real ? -1.0f : 1.0f;
    for (size_t i = 0; i < grad.data.size(); ++i) {
        grad.data[i] = sign / pred.data.size();
    }
    return grad;
}

// 工具函数实现
namespace utils {

void initialize_weights_normal(Tensor& tensor, float mean, float std) {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<float> dist(mean, std);
    for (auto& val : tensor.data) {
        val = dist(gen);
    }
}

void initialize_weights_xavier(Tensor& tensor) {
    std::random_device rd;
    std::mt19937 gen(rd());
    float limit = std::sqrt(6.0f / (tensor.shape[0] + tensor.shape[1]));
    std::uniform_real_distribution<float> dist(-limit, limit);
    for (auto& val : tensor.data) {
        val = dist(gen);
    }
}

void initialize_weights_he(Tensor& tensor) {
    std::random_device rd;
    std::mt19937 gen(rd());
    float std = std::sqrt(2.0f / tensor.shape[0]);
    std::normal_distribution<float> dist(0.0f, std);
    for (auto& val : tensor.data) {
        val = dist(gen);
    }
}

std::vector<Tensor> create_mini_batches(const std::vector<Tensor>& dataset, size_t batch_size) {
    std::vector<Tensor> batches;
    for (size_t i = 0; i < dataset.size(); i += batch_size) {
        size_t end = std::min(i + batch_size, dataset.size());
        std::vector<Tensor> batch_data(dataset.begin() + i, dataset.begin() + end);
        // 简化：直接返回第一个张量
        if (!batch_data.empty()) {
            batches.push_back(batch_data[0]);
        }
    }
    return batches;
}

} // namespace utils

} // namespace gan
} // namespace hala
