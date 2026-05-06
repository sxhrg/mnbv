#ifndef HALA_COMPRESSION_PRUNING_HPP
#define HALA_COMPRESSION_PRUNING_HPP

#include <vector>
#include <memory>
#include <cmath>
#include <algorithm>
#include <unordered_set>
#include <functional>

namespace hala {
namespace compression {

// 剪枝类型
enum class PruningType {
    UNSTRUCTURED,   // 非结构化
    STRUCTURED,     // 结构化
    CHANNEL,        // 通道剪枝
    FILTER,         // 滤波器剪枝
    DYNAMIC         // 动态剪枝
};

// 剪枝策略
enum class PruningStrategy {
    MAGNITUDE,      // 幅度剪枝
    GRADIENT,       // 梯度剪枝
    SECOND_ORDER,   // 二阶剪枝
    AUTOMATIC,      // 自动剪枝
    PROGRESSIVE     // 渐进式剪枝
};

// 剪枝掩码
struct PruningMask {
    std::vector<bool> mask;
    float sparsity;
    size_t num_pruned;
    size_t total_params;

    PruningMask() : sparsity(0.0f), num_pruned(0), total_params(0) {}

    PruningMask(size_t size) : mask(size, true), sparsity(0.0f),
                                num_pruned(0), total_params(size) {}

    void update_stats() {
        num_pruned = 0;
        for (bool m : mask) {
            if (!m) num_pruned++;
        }
        total_params = mask.size();
        sparsity = total_params > 0 ? static_cast<float>(num_pruned) / total_params : 0.0f;
    }
};

// 剪枝器基类
class Pruner {
public:
    virtual ~Pruner() = default;

    virtual PruningMask compute_mask(const std::vector<float>& weights,
                                      float target_sparsity) = 0;

    virtual std::vector<float> apply_mask(const std::vector<float>& weights,
                                          const PruningMask& mask) {
        std::vector<float> pruned(weights.size());
        for (size_t i = 0; i < weights.size(); ++i) {
            pruned[i] = mask.mask[i] ? weights[i] : 0.0f;
        }
        return pruned;
    }

    virtual float get_sparsity(const PruningMask& mask) const {
        return mask.sparsity;
    }
};

// 幅度剪枝
class MagnitudePruner : public Pruner {
public:
    PruningMask compute_mask(const std::vector<float>& weights,
                            float target_sparsity) override {
        PruningMask mask(weights.size());

        if (target_sparsity <= 0.0f) {
            return mask;
        }

        // 计算阈值
        std::vector<float> abs_weights(weights.size());
        for (size_t i = 0; i < weights.size(); ++i) {
            abs_weights[i] = std::abs(weights[i]);
        }

        std::vector<float> sorted_weights = abs_weights;
        std::sort(sorted_weights.begin(), sorted_weights.end());

        size_t threshold_idx = static_cast<size_t>(target_sparsity * weights.size());
        float threshold = sorted_weights[threshold_idx];

        // 应用阈值
        for (size_t i = 0; i < weights.size(); ++i) {
            mask.mask[i] = abs_weights[i] > threshold;
        }

        mask.update_stats();
        return mask;
    }
};

// 梯度剪枝
class GradientPruner : public Pruner {
private:
    std::vector<float> gradients_;

public:
    void set_gradients(const std::vector<float>& gradients) {
        gradients_ = gradients;
    }

    PruningMask compute_mask(const std::vector<float>& weights,
                            float target_sparsity) override {
        PruningMask mask(weights.size());

        if (target_sparsity <= 0.0f || gradients_.empty()) {
            return mask;
        }

        // 计算重要性分数（权重 * 梯度）
        std::vector<float> importance(weights.size());
        for (size_t i = 0; i < weights.size(); ++i) {
            importance[i] = std::abs(weights[i] * gradients_[i]);
        }

        std::vector<float> sorted_importance = importance;
        std::sort(sorted_importance.begin(), sorted_importance.end());

        size_t threshold_idx = static_cast<size_t>(target_sparsity * weights.size());
        float threshold = sorted_importance[threshold_idx];

        for (size_t i = 0; i < weights.size(); ++i) {
            mask.mask[i] = importance[i] > threshold;
        }

        mask.update_stats();
        return mask;
    }
};

// 二阶剪枝（基于Hessian）
class SecondOrderPruner : public Pruner {
private:
    std::vector<float> hessian_diag_;

public:
    void set_hessian_diagonal(const std::vector<float>& hessian) {
        hessian_diag_ = hessian;
    }

    PruningMask compute_mask(const std::vector<float>& weights,
                            float target_sparsity) override {
        PruningMask mask(weights.size());

        if (target_sparsity <= 0.0f || hessian_diag_.empty()) {
            return mask;
        }

        // 计算显著性分数（权重^2 * Hessian对角元素）
        std::vector<float> saliency(weights.size());
        for (size_t i = 0; i < weights.size(); ++i) {
            saliency[i] = weights[i] * weights[i] * hessian_diag_[i];
        }

        std::vector<float> sorted_saliency = saliency;
        std::sort(sorted_saliency.begin(), sorted_saliency.end());

        size_t threshold_idx = static_cast<size_t>(target_sparsity * weights.size());
        float threshold = sorted_saliency[threshold_idx];

        for (size_t i = 0; i < weights.size(); ++i) {
            mask.mask[i] = saliency[i] > threshold;
        }

        mask.update_stats();
        return mask;
    }
};

// 结构化剪枝
class StructuredPruner : public Pruner {
private:
    size_t group_size_;

public:
    StructuredPruner(size_t group_size = 4) : group_size_(group_size) {}

    PruningMask compute_mask(const std::vector<float>& weights,
                            float target_sparsity) override {
        PruningMask mask(weights.size());

        if (target_sparsity <= 0.0f) {
            return mask;
        }

        size_t num_groups = (weights.size() + group_size_ - 1) / group_size_;
        std::vector<float> group_norms(num_groups);

        // 计算每组的L2范数
        for (size_t g = 0; g < num_groups; ++g) {
            float norm = 0.0f;
            size_t start = g * group_size_;
            size_t end = std::min(start + group_size_, weights.size());

            for (size_t i = start; i < end; ++i) {
                norm += weights[i] * weights[i];
            }
            group_norms[g] = std::sqrt(norm);
        }

        // 确定要剪枝的组
        std::vector<float> sorted_norms = group_norms;
        std::sort(sorted_norms.begin(), sorted_norms.end());

        size_t num_groups_to_prune = static_cast<size_t>(target_sparsity * num_groups);
        float threshold = sorted_norms[num_groups_to_prune];

        // 应用掩码
        for (size_t g = 0; g < num_groups; ++g) {
            bool keep_group = group_norms[g] > threshold;
            size_t start = g * group_size_;
            size_t end = std::min(start + group_size_, weights.size());

            for (size_t i = start; i < end; ++i) {
                mask.mask[i] = keep_group;
            }
        }

        mask.update_stats();
        return mask;
    }
};

// 通道剪枝
class ChannelPruner : public Pruner {
private:
    size_t num_channels_;
    size_t channel_size_;

public:
    ChannelPruner(size_t num_channels, size_t channel_size)
        : num_channels_(num_channels), channel_size_(channel_size) {}

    PruningMask compute_mask(const std::vector<float>& weights,
                            float target_sparsity) override {
        PruningMask mask(weights.size());

        if (target_sparsity <= 0.0f) {
            return mask;
        }

        std::vector<float> channel_importance(num_channels_);

        // 计算每个通道的重要性
        for (size_t c = 0; c < num_channels_; ++c) {
            float importance = 0.0f;
            for (size_t i = 0; i < channel_size_; ++i) {
                size_t idx = c * channel_size_ + i;
                if (idx < weights.size()) {
                    importance += std::abs(weights[idx]);
                }
            }
            channel_importance[c] = importance;
        }

        // 确定要剪枝的通道
        std::vector<float> sorted_importance = channel_importance;
        std::sort(sorted_importance.begin(), sorted_importance.end());

        size_t num_channels_to_prune = static_cast<size_t>(target_sparsity * num_channels_);
        float threshold = sorted_importance[num_channels_to_prune];

        // 应用掩码
        for (size_t c = 0; c < num_channels_; ++c) {
            bool keep_channel = channel_importance[c] > threshold;
            for (size_t i = 0; i < channel_size_; ++i) {
                size_t idx = c * channel_size_ + i;
                if (idx < weights.size()) {
                    mask.mask[idx] = keep_channel;
                }
            }
        }

        mask.update_stats();
        return mask;
    }
};

// 渐进式剪枝
class ProgressivePruner {
private:
    std::unique_ptr<Pruner> base_pruner_;
    float initial_sparsity_;
    float final_sparsity_;
    size_t num_steps_;
    size_t current_step_;

public:
    ProgressivePruner(std::unique_ptr<Pruner> pruner,
                     float initial_sparsity,
                     float final_sparsity,
                     size_t num_steps)
        : base_pruner_(std::move(pruner)),
          initial_sparsity_(initial_sparsity),
          final_sparsity_(final_sparsity),
          num_steps_(num_steps),
          current_step_(0) {}

    PruningMask compute_mask(const std::vector<float>& weights) {
        float current_sparsity = compute_current_sparsity();
        auto mask = base_pruner_->compute_mask(weights, current_sparsity);
        current_step_++;
        return mask;
    }

    float compute_current_sparsity() const {
        if (current_step_ >= num_steps_) {
            return final_sparsity_;
        }

        // 多项式衰减
        float progress = static_cast<float>(current_step_) / num_steps_;
        float sparsity = initial_sparsity_ +
                        (final_sparsity_ - initial_sparsity_) *
                        (1.0f - std::pow(1.0f - progress, 3.0f));

        return sparsity;
    }

    void reset() {
        current_step_ = 0;
    }
};

// 自动剪枝（基于敏感度分析）
class AutomaticPruner {
private:
    struct LayerSensitivity {
        std::string name;
        float sensitivity;
        size_t num_params;
    };

    std::vector<LayerSensitivity> sensitivities_;

public:
    void add_layer_sensitivity(const std::string& name,
                               float sensitivity,
                               size_t num_params) {
        sensitivities_.push_back({name, sensitivity, num_params});
    }

    std::vector<float> compute_layer_sparsities(float global_sparsity) {
        std::vector<float> sparsities(sensitivities_.size());

        // 根据敏感度分配剪枝率
        float total_sensitivity = 0.0f;
        for (const auto& s : sensitivities_) {
            total_sensitivity += s.sensitivity;
        }

        for (size_t i = 0; i < sensitivities_.size(); ++i) {
            // 敏感度低的层剪枝更多
            float normalized_sensitivity = sensitivities_[i].sensitivity / total_sensitivity;
            sparsities[i] = global_sparsity * (1.0f - normalized_sensitivity);
            sparsities[i] = std::max(0.0f, std::min(0.95f, sparsities[i]));
        }

        return sparsities;
    }
};

// 动态剪枝
class DynamicPruner : public Pruner {
private:
    float threshold_ratio_;

public:
    DynamicPruner(float threshold_ratio = 0.01f)
        : threshold_ratio_(threshold_ratio) {}

    PruningMask compute_mask(const std::vector<float>& weights,
                            float target_sparsity) override {
        PruningMask mask(weights.size());

        // 计算动态阈值
        float max_abs = 0.0f;
        for (float w : weights) {
            max_abs = std::max(max_abs, std::abs(w));
        }

        float threshold = max_abs * threshold_ratio_;

        // 应用阈值
        for (size_t i = 0; i < weights.size(); ++i) {
            mask.mask[i] = std::abs(weights[i]) > threshold;
        }

        mask.update_stats();
        return mask;
    }

    void set_threshold_ratio(float ratio) {
        threshold_ratio_ = ratio;
    }
};

// 剪枝调度器
class PruningScheduler {
public:
    virtual ~PruningScheduler() = default;
    virtual float get_sparsity(size_t step) = 0;
};

// 线性调度
class LinearScheduler : public PruningScheduler {
private:
    float initial_sparsity_;
    float final_sparsity_;
    size_t num_steps_;

public:
    LinearScheduler(float initial, float final, size_t steps)
        : initial_sparsity_(initial), final_sparsity_(final), num_steps_(steps) {}

    float get_sparsity(size_t step) override {
        if (step >= num_steps_) return final_sparsity_;
        float progress = static_cast<float>(step) / num_steps_;
        return initial_sparsity_ + (final_sparsity_ - initial_sparsity_) * progress;
    }
};

// 多项式调度
class PolynomialScheduler : public PruningScheduler {
private:
    float initial_sparsity_;
    float final_sparsity_;
    size_t num_steps_;
    float power_;

public:
    PolynomialScheduler(float initial, float final, size_t steps, float power = 3.0f)
        : initial_sparsity_(initial), final_sparsity_(final),
          num_steps_(steps), power_(power) {}

    float get_sparsity(size_t step) override {
        if (step >= num_steps_) return final_sparsity_;
        float progress = static_cast<float>(step) / num_steps_;
        return initial_sparsity_ +
               (final_sparsity_ - initial_sparsity_) *
               std::pow(progress, power_);
    }
};

} // namespace compression
} // namespace hala

#endif // HALA_COMPRESSION_PRUNING_HPP
