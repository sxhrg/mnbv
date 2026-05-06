#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include <vector>
#include <cmath>
#include <algorithm>
#include <random>

namespace hala {
namespace federated {
namespace communication {

// 梯度压缩
template<typename T>
class GradientCompression {
public:
    virtual ~GradientCompression() = default;

    virtual Tensor<T> compress(const Tensor<T>& gradient) = 0;
    virtual Tensor<T> decompress(const Tensor<T>& compressed) = 0;
    virtual double compression_ratio() const = 0;
};

// Top-K稀疏化
template<typename T>
class TopKSparsification : public GradientCompression<T> {
public:
    TopKSparsification(double sparsity_ratio = 0.1)
        : sparsity_ratio_(sparsity_ratio) {}

    Tensor<T> compress(const Tensor<T>& gradient) override {
        size_t k = static_cast<size_t>(gradient.size() * sparsity_ratio_);
        if (k == 0) k = 1;

        // 找到Top-K最大的元素
        std::vector<std::pair<T, size_t>> abs_values;
        for (size_t i = 0; i < gradient.size(); ++i) {
            abs_values.push_back({std::abs(gradient[i]), i});
        }

        std::partial_sort(abs_values.begin(), abs_values.begin() + k,
                         abs_values.end(),
                         [](const auto& a, const auto& b) {
                             return a.first > b.first;
                         });

        // 创建稀疏梯度
        Tensor<T> compressed(gradient.shape(), 0.0);
        for (size_t i = 0; i < k; ++i) {
            size_t idx = abs_values[i].second;
            compressed[idx] = gradient[idx];
        }

        return compressed;
    }

    Tensor<T> decompress(const Tensor<T>& compressed) override {
        return compressed.clone();
    }

    double compression_ratio() const override {
        return sparsity_ratio_;
    }

private:
    double sparsity_ratio_;
};

// 随机稀疏化
template<typename T>
class RandomSparsification : public GradientCompression<T> {
public:
    RandomSparsification(double sparsity_ratio = 0.1)
        : sparsity_ratio_(sparsity_ratio), rng_(std::random_device{}()) {}

    Tensor<T> compress(const Tensor<T>& gradient) override {
        Tensor<T> compressed(gradient.shape(), 0.0);
        std::uniform_real_distribution<double> dist(0.0, 1.0);

        for (size_t i = 0; i < gradient.size(); ++i) {
            if (dist(rng_) < sparsity_ratio_) {
                compressed[i] = gradient[i] / sparsity_ratio_;
            }
        }

        return compressed;
    }

    Tensor<T> decompress(const Tensor<T>& compressed) override {
        return compressed.clone();
    }

    double compression_ratio() const override {
        return sparsity_ratio_;
    }

private:
    double sparsity_ratio_;
    std::mt19937 rng_;
};

// 量化
template<typename T>
class Quantization : public GradientCompression<T> {
public:
    Quantization(int num_bits = 8) : num_bits_(num_bits) {
        num_levels_ = (1 << num_bits_) - 1;
    }

    Tensor<T> compress(const Tensor<T>& gradient) override {
        // 找到最大最小值
        T min_val = gradient[0];
        T max_val = gradient[0];

        for (size_t i = 1; i < gradient.size(); ++i) {
            min_val = std::min(min_val, gradient[i]);
            max_val = std::max(max_val, gradient[i]);
        }

        // 量化
        Tensor<T> compressed(gradient.shape());
        T scale = (max_val - min_val) / num_levels_;

        for (size_t i = 0; i < gradient.size(); ++i) {
            int quantized = static_cast<int>((gradient[i] - min_val) / scale);
            quantized = std::max(0, std::min(num_levels_, quantized));
            compressed[i] = min_val + quantized * scale;
        }

        return compressed;
    }

    Tensor<T> decompress(const Tensor<T>& compressed) override {
        return compressed.clone();
    }

    double compression_ratio() const override {
        return static_cast<double>(num_bits_) / (sizeof(T) * 8);
    }

private:
    int num_bits_;
    int num_levels_;
};

// QSGD: 量化随机梯度下降
template<typename T>
class QSGD : public GradientCompression<T> {
public:
    QSGD(int num_levels = 256)
        : num_levels_(num_levels), rng_(std::random_device{}()) {}

    Tensor<T> compress(const Tensor<T>& gradient) override {
        T norm = gradient.norm();
        if (norm == 0) {
            return Tensor<T>(gradient.shape(), 0.0);
        }

        Tensor<T> compressed(gradient.shape());
        std::uniform_real_distribution<double> dist(0.0, 1.0);

        for (size_t i = 0; i < gradient.size(); ++i) {
            T normalized = gradient[i] / norm;
            T abs_val = std::abs(normalized);

            // 随机量化
            int level = static_cast<int>(abs_val * num_levels_);
            double prob = abs_val * num_levels_ - level;

            if (dist(rng_) < prob) {
                level++;
            }

            level = std::min(level, num_levels_);
            T quantized = static_cast<T>(level) / num_levels_;

            compressed[i] = (normalized >= 0 ? quantized : -quantized) * norm;
        }

        return compressed;
    }

    Tensor<T> decompress(const Tensor<T>& compressed) override {
        return compressed.clone();
    }

    double compression_ratio() const override {
        return std::log2(num_levels_) / (sizeof(T) * 8);
    }

private:
    int num_levels_;
    std::mt19937 rng_;
};

// 知识蒸馏压缩
template<typename T>
class KnowledgeDistillation {
public:
    KnowledgeDistillation(double temperature = 3.0, double alpha = 0.5)
        : temperature_(temperature), alpha_(alpha) {}

    // 计算蒸馏损失
    double distillation_loss(
        const Tensor<T>& student_logits,
        const Tensor<T>& teacher_logits,
        const Tensor<T>& true_labels
    ) {
        // 软目标损失
        auto soft_student = softmax(student_logits, temperature_);
        auto soft_teacher = softmax(teacher_logits, temperature_);

        double soft_loss = kl_divergence(soft_student, soft_teacher);

        // 硬目标损失
        auto hard_student = softmax(student_logits, 1.0);
        double hard_loss = cross_entropy(hard_student, true_labels);

        // 组合损失
        return alpha_ * soft_loss * temperature_ * temperature_ +
               (1.0 - alpha_) * hard_loss;
    }

    // 压缩模型（通过蒸馏）
    ModelParameters<T> compress_model(
        const ModelParameters<T>& teacher_model,
        const ModelParameters<T>& student_model,
        const std::vector<ClientData<T>>& data,
        std::function<ModelParameters<T>(const ModelParameters<T>&,
                                        const ModelParameters<T>&,
                                        const std::vector<ClientData<T>>&,
                                        double, double)> distill_fn
    ) {
        return distill_fn(teacher_model, student_model, data, temperature_, alpha_);
    }

private:
    Tensor<T> softmax(const Tensor<T>& logits, double temperature) {
        Tensor<T> result(logits.shape());
        T max_logit = logits[0];

        for (size_t i = 1; i < logits.size(); ++i) {
            max_logit = std::max(max_logit, logits[i]);
        }

        T sum = 0;
        for (size_t i = 0; i < logits.size(); ++i) {
            result[i] = std::exp((logits[i] - max_logit) / temperature);
            sum += result[i];
        }

        for (size_t i = 0; i < result.size(); ++i) {
            result[i] /= sum;
        }

        return result;
    }

    double kl_divergence(const Tensor<T>& p, const Tensor<T>& q) {
        double kl = 0.0;
        for (size_t i = 0; i < p.size(); ++i) {
            if (p[i] > 0 && q[i] > 0) {
                kl += p[i] * std::log(p[i] / q[i]);
            }
        }
        return kl;
    }

    double cross_entropy(const Tensor<T>& pred, const Tensor<T>& target) {
        double ce = 0.0;
        for (size_t i = 0; i < pred.size(); ++i) {
            if (pred[i] > 0) {
                ce -= target[i] * std::log(pred[i]);
            }
        }
        return ce;
    }

    double temperature_;
    double alpha_;
};

// 分层聚合
template<typename T>
class HierarchicalAggregation {
public:
    HierarchicalAggregation(int num_levels = 2) : num_levels_(num_levels) {}

    // 分层聚合
    ModelParameters<T> aggregate(
        const std::vector<ClientUpdate<T>>& updates,
        const std::vector<int>& hierarchy  // 客户端的层级分组
    ) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        // 按层级分组
        std::map<int, std::vector<size_t>> groups;
        for (size_t i = 0; i < hierarchy.size(); ++i) {
            groups[hierarchy[i]].push_back(i);
        }

        // 逐层聚合
        std::vector<ModelParameters<T>> level_models;

        for (const auto& [level, indices] : groups) {
            ModelParameters<T> level_model;
            int total_samples = 0;

            for (size_t idx : indices) {
                total_samples += updates[idx].num_samples;
            }

            for (size_t idx : indices) {
                double weight = static_cast<double>(updates[idx].num_samples) / total_samples;

                for (const auto& [name, param] : updates[idx].parameters.weights) {
                    if (level_model.weights.find(name) == level_model.weights.end()) {
                        level_model.weights[name] = param * weight;
                    } else {
                        level_model.weights[name] += param * weight;
                    }
                }
            }

            level_models.push_back(level_model);
        }

        // 聚合所有层级的模型
        ModelParameters<T> global_model;
        for (const auto& level_model : level_models) {
            double weight = 1.0 / level_models.size();

            for (const auto& [name, param] : level_model.weights) {
                if (global_model.weights.find(name) == global_model.weights.end()) {
                    global_model.weights[name] = param * weight;
                } else {
                    global_model.weights[name] += param * weight;
                }
            }
        }

        global_model.version++;
        return global_model;
    }

private:
    int num_levels_;
};

// 通信优化器
template<typename T>
class CommunicationOptimizer {
public:
    CommunicationOptimizer(const FederatedConfig& config)
        : config_(config) {
        if (config_.use_compression) {
            if (config_.use_quantization) {
                compressor_ = std::make_unique<Quantization<T>>(config_.quantization_bits);
            } else if (config_.use_sparsification) {
                compressor_ = std::make_unique<TopKSparsification<T>>(
                    config_.sparsification_ratio);
            }
        }
    }

    // 压缩模型参数
    ModelParameters<T> compress(const ModelParameters<T>& model) {
        if (!compressor_) {
            return model;
        }

        ModelParameters<T> compressed;
        compressed.version = model.version;

        for (const auto& [name, param] : model.weights) {
            compressed.weights[name] = compressor_->compress(param);
        }

        return compressed;
    }

    // 解压缩模型参数
    ModelParameters<T> decompress(const ModelParameters<T>& compressed) {
        if (!compressor_) {
            return compressed;
        }

        ModelParameters<T> decompressed;
        decompressed.version = compressed.version;

        for (const auto& [name, param] : compressed.weights) {
            decompressed.weights[name] = compressor_->decompress(param);
        }

        return decompressed;
    }

    // 获取压缩率
    double get_compression_ratio() const {
        if (compressor_) {
            return compressor_->compression_ratio();
        }
        return 1.0;
    }

private:
    FederatedConfig config_;
    std::unique_ptr<GradientCompression<T>> compressor_;
};

} // namespace communication
} // namespace federated
} // namespace hala
