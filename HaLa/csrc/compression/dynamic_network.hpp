#ifndef HALA_COMPRESSION_DYNAMIC_NETWORK_HPP
#define HALA_COMPRESSION_DYNAMIC_NETWORK_HPP

#include <vector>
#include <memory>
#include <string>
#include <unordered_map>
#include <cmath>
#include <algorithm>

namespace hala {
namespace compression {

// 动态深度 (SkipNet)
class DynamicDepth {
public:
    struct LayerDecision {
        bool execute;       // 是否执行该层
        float confidence;   // 决策置信度
    };

    struct SkipPolicy {
        std::vector<float> thresholds;  // 每层的跳过阈值
        float global_threshold = 0.5f;   // 全局阈值
        bool adaptive = true;            // 是否自适应调整
    };

private:
    SkipPolicy policy_;
    std::vector<LayerDecision> decisions_;
    std::vector<float> layer_costs_;  // 每层的计算成本

public:
    DynamicDepth(const SkipPolicy& policy = SkipPolicy())
        : policy_(policy) {}

    // 计算层的重要性分数
    float compute_layer_importance(
        const std::vector<float>& features,
        const std::vector<float>& gate_weights) {

        if (features.empty() || gate_weights.empty()) return 0.0f;

        float score = 0.0f;
        size_t min_size = std::min(features.size(), gate_weights.size());

        for (size_t i = 0; i < min_size; ++i) {
            score += features[i] * gate_weights[i];
        }

        // Sigmoid激活
        return 1.0f / (1.0f + std::exp(-score));
    }

    // 决策是否执行层
    LayerDecision decide_layer_execution(
        int layer_idx,
        const std::vector<float>& features,
        const std::vector<float>& gate_weights) {

        LayerDecision decision;
        decision.confidence = compute_layer_importance(features, gate_weights);

        float threshold = policy_.global_threshold;
        if (layer_idx < policy_.thresholds.size()) {
            threshold = policy_.thresholds[layer_idx];
        }

        decision.execute = decision.confidence > threshold;
        decisions_.push_back(decision);

        return decision;
    }

    // 自适应调整阈值
    void adapt_thresholds(float target_skip_rate) {
        if (!policy_.adaptive || decisions_.empty()) return;

        // 计算当前跳过率
        int skipped = 0;
        for (const auto& decision : decisions_) {
            if (!decision.execute) skipped++;
        }

        float current_skip_rate = static_cast<float>(skipped) / decisions_.size();

        // 调整全局阈值
        if (current_skip_rate < target_skip_rate) {
            policy_.global_threshold *= 0.95f;  // 降低阈值，增加跳过
        } else {
            policy_.global_threshold *= 1.05f;  // 提高阈值，减少跳过
        }

        policy_.global_threshold = std::max(0.1f, std::min(0.9f, policy_.global_threshold));
    }

    // 计算实际执行的层数
    int get_executed_layers() const {
        int count = 0;
        for (const auto& decision : decisions_) {
            if (decision.execute) count++;
        }
        return count;
    }

    // 计算节省的计算量
    float compute_savings() const {
        if (layer_costs_.empty()) return 0.0f;

        float total_cost = 0.0f;
        float saved_cost = 0.0f;

        for (size_t i = 0; i < decisions_.size() && i < layer_costs_.size(); ++i) {
            total_cost += layer_costs_[i];
            if (!decisions_[i].execute) {
                saved_cost += layer_costs_[i];
            }
        }

        return total_cost > 0 ? saved_cost / total_cost : 0.0f;
    }

    void set_layer_costs(const std::vector<float>& costs) {
        layer_costs_ = costs;
    }

    void reset() {
        decisions_.clear();
    }
};

// 动态宽度
class DynamicWidth {
public:
    struct WidthConfig {
        std::vector<float> width_ratios;  // 每层的宽度比例
        float min_ratio = 0.25f;
        float max_ratio = 1.0f;
    };

private:
    WidthConfig config_;
    std::vector<int> active_channels_;  // 每层激活的通道数

public:
    DynamicWidth(const WidthConfig& config = WidthConfig())
        : config_(config) {}

    // 计算通道重要性
    std::vector<float> compute_channel_importance(
        const std::vector<float>& features,
        const std::vector<size_t>& shape) {

        if (shape.empty()) return {};

        size_t num_channels = shape[0];
        size_t channel_size = 1;
        for (size_t i = 1; i < shape.size(); ++i) {
            channel_size *= shape[i];
        }

        std::vector<float> importance(num_channels, 0.0f);

        for (size_t c = 0; c < num_channels; ++c) {
            float sum = 0.0f;
            for (size_t i = 0; i < channel_size; ++i) {
                size_t idx = c * channel_size + i;
                if (idx < features.size()) {
                    sum += std::abs(features[idx]);
                }
            }
            importance[c] = sum;
        }

        return importance;
    }

    // 选择激活的通道
    std::vector<int> select_active_channels(
        const std::vector<float>& importance,
        float width_ratio) {

        width_ratio = std::max(config_.min_ratio, std::min(config_.max_ratio, width_ratio));

        int num_active = static_cast<int>(importance.size() * width_ratio);
        num_active = std::max(1, num_active);

        // 选择最重要的通道
        std::vector<std::pair<float, int>> sorted_importance;
        for (size_t i = 0; i < importance.size(); ++i) {
            sorted_importance.push_back({importance[i], i});
        }

        std::sort(sorted_importance.begin(), sorted_importance.end(),
            [](const auto& a, const auto& b) { return a.first > b.first; });

        std::vector<int> active_channels;
        for (int i = 0; i < num_active; ++i) {
            active_channels.push_back(sorted_importance[i].second);
        }

        std::sort(active_channels.begin(), active_channels.end());
        return active_channels;
    }

    // 应用动态宽度
    std::vector<float> apply_dynamic_width(
        const std::vector<float>& features,
        const std::vector<int>& active_channels,
        const std::vector<size_t>& shape) {

        if (shape.empty() || active_channels.empty()) return features;

        size_t num_channels = shape[0];
        size_t channel_size = 1;
        for (size_t i = 1; i < shape.size(); ++i) {
            channel_size *= shape[i];
        }

        std::vector<float> output;
        output.reserve(active_channels.size() * channel_size);

        for (int c : active_channels) {
            if (c >= 0 && c < num_channels) {
                for (size_t i = 0; i < channel_size; ++i) {
                    size_t idx = c * channel_size + i;
                    if (idx < features.size()) {
                        output.push_back(features[idx]);
                    }
                }
            }
        }

        return output;
    }

    // 计算宽度缩减比例
    float compute_width_reduction() const {
        if (active_channels_.empty()) return 0.0f;

        int total_active = 0;
        int total_channels = 0;

        for (int count : active_channels_) {
            total_active += count;
            total_channels += count;  // 假设原始通道数
        }

        return total_channels > 0 ? 1.0f - static_cast<float>(total_active) / total_channels : 0.0f;
    }
};

// 动态精度
class DynamicPrecision {
public:
    enum class PrecisionLevel {
        FP32,
        FP16,
        INT8,
        INT4
    };

    struct PrecisionPolicy {
        PrecisionLevel default_precision = PrecisionLevel::FP16;
        std::unordered_map<std::string, PrecisionLevel> layer_precision;
        bool adaptive = true;
    };

private:
    PrecisionPolicy policy_;
    std::unordered_map<std::string, PrecisionLevel> current_precision_;

public:
    DynamicPrecision(const PrecisionPolicy& policy = PrecisionPolicy())
        : policy_(policy) {}

    // 根据层的敏感度选择精度
    PrecisionLevel select_precision(const std::string& layer_name, float sensitivity) {
        // 检查是否有预设精度
        if (policy_.layer_precision.find(layer_name) != policy_.layer_precision.end()) {
            return policy_.layer_precision[layer_name];
        }

        // 根据敏感度自适应选择
        if (policy_.adaptive) {
            if (sensitivity > 0.8f) {
                return PrecisionLevel::FP32;
            } else if (sensitivity > 0.5f) {
                return PrecisionLevel::FP16;
            } else if (sensitivity > 0.2f) {
                return PrecisionLevel::INT8;
            } else {
                return PrecisionLevel::INT4;
            }
        }

        return policy_.default_precision;
    }

    // 获取精度的位宽
    int get_precision_bits(PrecisionLevel level) const {
        switch (level) {
            case PrecisionLevel::FP32: return 32;
            case PrecisionLevel::FP16: return 16;
            case PrecisionLevel::INT8: return 8;
            case PrecisionLevel::INT4: return 4;
            default: return 32;
        }
    }

    // 计算平均精度
    float compute_average_precision() const {
        if (current_precision_.empty()) return 32.0f;

        float total_bits = 0.0f;
        for (const auto& [name, level] : current_precision_) {
            total_bits += get_precision_bits(level);
        }

        return total_bits / current_precision_.size();
    }

    // 更新层精度
    void update_layer_precision(const std::string& layer_name, PrecisionLevel level) {
        current_precision_[layer_name] = level;
    }
};

// 早退机制 (Early Exit)
class EarlyExit {
public:
    struct ExitPoint {
        int layer_idx;
        float threshold;
        std::vector<float> classifier_weights;
    };

    struct ExitDecision {
        bool should_exit;
        int exit_layer;
        float confidence;
        std::vector<float> predictions;
    };

private:
    std::vector<ExitPoint> exit_points_;
    std::vector<ExitDecision> exit_history_;

public:
    // 添加退出点
    void add_exit_point(int layer_idx, float threshold) {
        ExitPoint point;
        point.layer_idx = layer_idx;
        point.threshold = threshold;
        exit_points_.push_back(point);

        // 按层索引排序
        std::sort(exit_points_.begin(), exit_points_.end(),
            [](const ExitPoint& a, const ExitPoint& b) {
                return a.layer_idx < b.layer_idx;
            });
    }

    // 计算预测置信度
    float compute_confidence(const std::vector<float>& predictions) {
        if (predictions.empty()) return 0.0f;

        // 找到最大值
        float max_prob = *std::max_element(predictions.begin(), predictions.end());

        // 计算熵
        float entropy = 0.0f;
        for (float p : predictions) {
            if (p > 1e-7f) {
                entropy -= p * std::log(p);
            }
        }

        // 归一化熵
        float max_entropy = std::log(static_cast<float>(predictions.size()));
        float normalized_entropy = entropy / max_entropy;

        // 置信度 = 最大概率 * (1 - 归一化熵)
        return max_prob * (1.0f - normalized_entropy);
    }

    // 检查是否应该早退
    ExitDecision check_early_exit(
        int current_layer,
        const std::vector<float>& features) {

        ExitDecision decision;
        decision.should_exit = false;
        decision.exit_layer = -1;
        decision.confidence = 0.0f;

        // 查找当前层的退出点
        for (const auto& exit_point : exit_points_) {
            if (exit_point.layer_idx == current_layer) {
                // 简化的分类器（实际应该是完整的分类器）
                std::vector<float> predictions = simple_classifier(
                    features, exit_point.classifier_weights);

                decision.confidence = compute_confidence(predictions);
                decision.predictions = predictions;

                if (decision.confidence > exit_point.threshold) {
                    decision.should_exit = true;
                    decision.exit_layer = current_layer;
                }

                break;
            }
        }

        exit_history_.push_back(decision);
        return decision;
    }

    // 计算平均退出层
    float compute_average_exit_layer() const {
        if (exit_history_.empty()) return 0.0f;

        float sum = 0.0f;
        int count = 0;

        for (const auto& decision : exit_history_) {
            if (decision.should_exit) {
                sum += decision.exit_layer;
                count++;
            }
        }

        return count > 0 ? sum / count : 0.0f;
    }

    // 计算早退率
    float compute_exit_rate() const {
        if (exit_history_.empty()) return 0.0f;

        int exit_count = 0;
        for (const auto& decision : exit_history_) {
            if (decision.should_exit) exit_count++;
        }

        return static_cast<float>(exit_count) / exit_history_.size();
    }

    void reset() {
        exit_history_.clear();
    }

private:
    // 简化的分类器
    std::vector<float> simple_classifier(
        const std::vector<float>& features,
        const std::vector<float>& weights) {

        // 简单的线性分类器 + softmax
        size_t num_classes = 10;  // 假设10个类别
        std::vector<float> logits(num_classes, 0.0f);

        for (size_t i = 0; i < num_classes && i < features.size(); ++i) {
            logits[i] = features[i];
        }

        // Softmax
        float max_logit = *std::max_element(logits.begin(), logits.end());
        float sum_exp = 0.0f;

        for (float& logit : logits) {
            logit = std::exp(logit - max_logit);
            sum_exp += logit;
        }

        for (float& logit : logits) {
            logit /= sum_exp;
        }

        return logits;
    }
};

// 动态网络管理器
class DynamicNetworkManager {
private:
    DynamicDepth depth_controller_;
    DynamicWidth width_controller_;
    DynamicPrecision precision_controller_;
    EarlyExit early_exit_;

public:
    struct DynamicConfig {
        bool enable_dynamic_depth = false;
        bool enable_dynamic_width = false;
        bool enable_dynamic_precision = false;
        bool enable_early_exit = false;

        float target_skip_rate = 0.3f;
        float target_width_ratio = 0.75f;
    };

private:
    DynamicConfig config_;

public:
    DynamicNetworkManager(const DynamicConfig& config = DynamicConfig())
        : config_(config) {}

    // 处理层的动态执行
    struct LayerOutput {
        std::vector<float> features;
        bool executed;
        bool early_exit;
        float computation_saved;
    };

    LayerOutput process_layer(
        int layer_idx,
        const std::vector<float>& input_features,
        const std::vector<float>& layer_weights,
        const std::vector<size_t>& shape) {

        LayerOutput output;
        output.features = input_features;
        output.executed = true;
        output.early_exit = false;
        output.computation_saved = 0.0f;

        // 检查早退
        if (config_.enable_early_exit) {
            auto exit_decision = early_exit_.check_early_exit(layer_idx, input_features);
            if (exit_decision.should_exit) {
                output.early_exit = true;
                output.features = exit_decision.predictions;
                return output;
            }
        }

        // 动态深度
        if (config_.enable_dynamic_depth) {
            auto decision = depth_controller_.decide_layer_execution(
                layer_idx, input_features, layer_weights);

            if (!decision.execute) {
                output.executed = false;
                output.computation_saved = 1.0f;
                return output;
            }
        }

        // 动态宽度
        if (config_.enable_dynamic_width) {
            auto importance = width_controller_.compute_channel_importance(
                input_features, shape);
            auto active_channels = width_controller_.select_active_channels(
                importance, config_.target_width_ratio);
            output.features = width_controller_.apply_dynamic_width(
                input_features, active_channels, shape);
            output.computation_saved = 1.0f - config_.target_width_ratio;
        }

        return output;
    }

    // 获取统计信息
    struct DynamicStats {
        float average_depth_reduction;
        float average_width_reduction;
        float average_precision;
        float early_exit_rate;
        float total_computation_saved;
    };

    DynamicStats get_stats() const {
        DynamicStats stats;
        stats.average_depth_reduction = depth_controller_.compute_savings();
        stats.average_width_reduction = width_controller_.compute_width_reduction();
        stats.average_precision = precision_controller_.compute_average_precision();
        stats.early_exit_rate = early_exit_.compute_exit_rate();
        stats.total_computation_saved = (stats.average_depth_reduction +
                                         stats.average_width_reduction +
                                         stats.early_exit_rate) / 3.0f;
        return stats;
    }

    void reset() {
        depth_controller_.reset();
        early_exit_.reset();
    }
};

} // namespace compression
} // namespace hala

#endif // HALA_COMPRESSION_DYNAMIC_NETWORK_HPP
