#pragma once

#include <vector>
#include <random>
#include <cmath>
#include <memory>
#include <algorithm>
#include <map>

namespace hala {
namespace privacy_ml {
namespace attacks {

// 成员推断攻击检测与防御
class MembershipInferenceDefense {
private:
    std::mt19937 rng_;
    double confidence_threshold_;

public:
    struct AttackResult {
        bool is_member;
        double confidence;
        std::vector<double> prediction_scores;
    };

    MembershipInferenceDefense(double confidence_threshold = 0.8)
        : rng_(std::random_device{}()),
          confidence_threshold_(confidence_threshold) {}

    // 检测成员推断攻击
    AttackResult detect_membership_attack(
        const std::vector<double>& model_output,
        const std::vector<double>& reference_outputs
    ) {
        AttackResult result;

        // 计算输出置信度
        double max_conf = *std::max_element(model_output.begin(), model_output.end());
        result.confidence = max_conf;
        result.prediction_scores = model_output;

        // 比较与参考输出的相似度
        double similarity = 0.0;
        for (size_t i = 0; i < model_output.size() && i < reference_outputs.size(); ++i) {
            similarity += std::abs(model_output[i] - reference_outputs[i]);
        }
        similarity /= model_output.size();

        // 判断是否为成员
        result.is_member = (max_conf > confidence_threshold_) && (similarity < 0.1);

        return result;
    }

    // 预测修改防御（降低置信度）
    std::vector<double> prediction_modification_defense(
        const std::vector<double>& predictions,
        double temperature = 2.0
    ) {
        std::vector<double> modified;
        modified.reserve(predictions.size());

        // 温度缩放
        double sum = 0.0;
        for (double p : predictions) {
            double scaled = std::exp(p / temperature);
            modified.push_back(scaled);
            sum += scaled;
        }

        // 归一化
        for (auto& p : modified) {
            p /= sum;
        }

        return modified;
    }

    // 正则化防御
    double regularization_defense(
        const std::vector<double>& model_params,
        double lambda = 0.01
    ) {
        double l2_norm = 0.0;
        for (double p : model_params) {
            l2_norm += p * p;
        }
        return lambda * l2_norm;
    }

    // 模型堆叠防御
    std::vector<double> model_stacking_defense(
        const std::vector<std::vector<double>>& ensemble_predictions
    ) {
        if (ensemble_predictions.empty()) return {};

        std::vector<double> averaged(ensemble_predictions[0].size(), 0.0);

        for (const auto& pred : ensemble_predictions) {
            for (size_t i = 0; i < pred.size(); ++i) {
                averaged[i] += pred[i];
            }
        }

        for (auto& a : averaged) {
            a /= ensemble_predictions.size();
        }

        return averaged;
    }

    // 差分隐私防御
    std::vector<double> differential_privacy_defense(
        const std::vector<double>& predictions,
        double epsilon = 1.0
    ) {
        std::vector<double> noisy_predictions;
        noisy_predictions.reserve(predictions.size());

        std::normal_distribution<double> noise(0.0, 1.0 / epsilon);

        for (double p : predictions) {
            noisy_predictions.push_back(p + noise(rng_));
        }

        return noisy_predictions;
    }
};

// 模型反演攻击防御
class ModelInversionDefense {
private:
    std::mt19937 rng_;

public:
    ModelInversionDefense() : rng_(std::random_device{}()) {}

    // 梯度裁剪防御
    std::vector<double> gradient_clipping_defense(
        const std::vector<double>& gradients,
        double clip_norm
    ) {
        double norm = 0.0;
        for (double g : gradients) {
            norm += g * g;
        }
        norm = std::sqrt(norm);

        if (norm > clip_norm) {
            std::vector<double> clipped;
            clipped.reserve(gradients.size());
            double scale = clip_norm / norm;
            for (double g : gradients) {
                clipped.push_back(g * scale);
            }
            return clipped;
        }

        return gradients;
    }

    // 梯度噪声添加
    std::vector<double> gradient_noise_defense(
        const std::vector<double>& gradients,
        double noise_scale
    ) {
        std::vector<double> noisy_gradients;
        noisy_gradients.reserve(gradients.size());

        std::normal_distribution<double> noise(0.0, noise_scale);

        for (double g : gradients) {
            noisy_gradients.push_back(g + noise(rng_));
        }

        return noisy_gradients;
    }

    // 特征混淆
    std::vector<double> feature_obfuscation(
        const std::vector<double>& features,
        double obfuscation_rate = 0.1
    ) {
        std::vector<double> obfuscated = features;
        std::uniform_real_distribution<double> uniform(0.0, 1.0);
        std::normal_distribution<double> noise(0.0, 0.1);

        for (auto& f : obfuscated) {
            if (uniform(rng_) < obfuscation_rate) {
                f += noise(rng_);
            }
        }

        return obfuscated;
    }

    // 输出扰动
    std::vector<double> output_perturbation(
        const std::vector<double>& outputs,
        double perturbation_scale
    ) {
        std::vector<double> perturbed;
        perturbed.reserve(outputs.size());

        std::normal_distribution<double> noise(0.0, perturbation_scale);

        for (double o : outputs) {
            perturbed.push_back(o + noise(rng_));
        }

        return perturbed;
    }

    // 知识蒸馏防御
    std::vector<double> knowledge_distillation_defense(
        const std::vector<double>& teacher_outputs,
        double temperature = 3.0
    ) {
        std::vector<double> soft_labels;
        soft_labels.reserve(teacher_outputs.size());

        double sum = 0.0;
        for (double o : teacher_outputs) {
            double scaled = std::exp(o / temperature);
            soft_labels.push_back(scaled);
            sum += scaled;
        }

        for (auto& s : soft_labels) {
            s /= sum;
        }

        return soft_labels;
    }

    // 检测反演攻击
    bool detect_inversion_attack(
        const std::vector<double>& query_pattern,
        int query_count,
        int threshold = 100
    ) {
        // 检测异常查询模式
        if (query_count > threshold) {
            return true;
        }

        // 检测重复查询
        std::map<int, int> query_freq;
        for (double q : query_pattern) {
            int key = static_cast<int>(q * 1000);
            query_freq[key]++;
        }

        for (const auto& pair : query_freq) {
            if (pair.second > 10) {
                return true;
            }
        }

        return false;
    }
};

// 属性推断攻击防御
class AttributeInferenceDefense {
private:
    std::mt19937 rng_;

public:
    AttributeInferenceDefense() : rng_(std::random_device{}()) {}

    // 属性隐藏
    std::vector<double> attribute_hiding(
        const std::vector<double>& features,
        const std::vector<int>& sensitive_indices
    ) {
        std::vector<double> hidden = features;

        for (int idx : sensitive_indices) {
            if (idx >= 0 && idx < static_cast<int>(hidden.size())) {
                hidden[idx] = 0.0; // 或使用平均值
            }
        }

        return hidden;
    }

    // 属性泛化
    std::vector<double> attribute_generalization(
        const std::vector<double>& features,
        const std::vector<int>& sensitive_indices,
        int generalization_level = 2
    ) {
        std::vector<double> generalized = features;

        for (int idx : sensitive_indices) {
            if (idx >= 0 && idx < static_cast<int>(generalized.size())) {
                // 量化到更粗的粒度
                double value = generalized[idx];
                double step = std::pow(10.0, -generalization_level);
                generalized[idx] = std::round(value / step) * step;
            }
        }

        return generalized;
    }

    // 属性抑制
    std::vector<double> attribute_suppression(
        const std::vector<double>& features,
        const std::vector<int>& sensitive_indices,
        double suppression_prob = 0.5
    ) {
        std::vector<double> suppressed = features;
        std::uniform_real_distribution<double> uniform(0.0, 1.0);

        for (int idx : sensitive_indices) {
            if (idx >= 0 && idx < static_cast<int>(suppressed.size())) {
                if (uniform(rng_) < suppression_prob) {
                    suppressed[idx] = 0.0;
                }
            }
        }

        return suppressed;
    }

    // 对抗性训练防御
    std::vector<double> adversarial_training_defense(
        const std::vector<double>& features,
        const std::vector<double>& adversarial_perturbation
    ) {
        std::vector<double> defended;
        defended.reserve(features.size());

        for (size_t i = 0; i < features.size(); ++i) {
            double pert = (i < adversarial_perturbation.size()) ?
                         adversarial_perturbation[i] : 0.0;
            defended.push_back(features[i] - pert);
        }

        return defended;
    }

    // 公平性约束
    double fairness_constraint(
        const std::vector<double>& predictions,
        const std::vector<int>& sensitive_groups
    ) {
        if (predictions.size() != sensitive_groups.size()) {
            return 0.0;
        }

        // 计算不同组的平均预测
        std::map<int, std::pair<double, int>> group_stats;

        for (size_t i = 0; i < predictions.size(); ++i) {
            int group = sensitive_groups[i];
            group_stats[group].first += predictions[i];
            group_stats[group].second++;
        }

        // 计算组间差异
        std::vector<double> group_means;
        for (auto& pair : group_stats) {
            group_means.push_back(pair.second.first / pair.second.second);
        }

        if (group_means.size() < 2) return 0.0;

        double max_diff = 0.0;
        for (size_t i = 0; i < group_means.size(); ++i) {
            for (size_t j = i + 1; j < group_means.size(); ++j) {
                max_diff = std::max(max_diff, std::abs(group_means[i] - group_means[j]));
            }
        }

        return max_diff;
    }
};

// 后门攻击防御
class BackdoorDefense {
private:
    std::mt19937 rng_;

public:
    BackdoorDefense() : rng_(std::random_device{}()) {}

    // 激活聚类检测
    bool detect_backdoor_by_activation(
        const std::vector<std::vector<double>>& activations,
        double threshold = 0.8
    ) {
        if (activations.size() < 2) return false;

        // 计算激活模式的相似度
        for (size_t i = 0; i < activations.size(); ++i) {
            for (size_t j = i + 1; j < activations.size(); ++j) {
                double similarity = 0.0;
                for (size_t k = 0; k < activations[i].size() && k < activations[j].size(); ++k) {
                    similarity += activations[i][k] * activations[j][k];
                }
                similarity /= activations[i].size();

                if (similarity > threshold) {
                    return true; // 检测到异常相似的激活模式
                }
            }
        }

        return false;
    }

    // 神经元剪枝防御
    std::vector<double> neuron_pruning_defense(
        const std::vector<double>& weights,
        double pruning_rate = 0.1
    ) {
        std::vector<double> pruned = weights;

        // 计算权重的绝对值
        std::vector<std::pair<double, size_t>> abs_weights;
        for (size_t i = 0; i < weights.size(); ++i) {
            abs_weights.push_back({std::abs(weights[i]), i});
        }

        // 排序
        std::sort(abs_weights.begin(), abs_weights.end());

        // 剪枝最小的权重
        size_t num_prune = static_cast<size_t>(weights.size() * pruning_rate);
        for (size_t i = 0; i < num_prune && i < abs_weights.size(); ++i) {
            pruned[abs_weights[i].second] = 0.0;
        }

        return pruned;
    }

    // 微调防御
    std::vector<double> fine_tuning_defense(
        const std::vector<double>& model_params,
        const std::vector<double>& clean_gradients,
        double learning_rate = 0.001
    ) {
        std::vector<double> fine_tuned;
        fine_tuned.reserve(model_params.size());

        for (size_t i = 0; i < model_params.size(); ++i) {
            double grad = (i < clean_gradients.size()) ? clean_gradients[i] : 0.0;
            fine_tuned.push_back(model_params[i] - learning_rate * grad);
        }

        return fine_tuned;
    }

    // 输入过滤
    std::vector<double> input_filtering(
        const std::vector<double>& input,
        double min_val = -1.0,
        double max_val = 1.0
    ) {
        std::vector<double> filtered;
        filtered.reserve(input.size());

        for (double val : input) {
            filtered.push_back(std::clamp(val, min_val, max_val));
        }

        return filtered;
    }

    // 触发器检测
    bool detect_trigger(
        const std::vector<double>& input,
        const std::vector<std::vector<double>>& known_triggers,
        double similarity_threshold = 0.9
    ) {
        for (const auto& trigger : known_triggers) {
            double similarity = 0.0;
            size_t min_size = std::min(input.size(), trigger.size());

            for (size_t i = 0; i < min_size; ++i) {
                similarity += std::abs(input[i] - trigger[i]);
            }
            similarity = 1.0 - (similarity / min_size);

            if (similarity > similarity_threshold) {
                return true;
            }
        }

        return false;
    }

    // 模型验证
    double model_validation(
        const std::vector<double>& predictions,
        const std::vector<double>& expected_predictions
    ) {
        if (predictions.size() != expected_predictions.size()) {
            return 1.0; // 最大误差
        }

        double error = 0.0;
        for (size_t i = 0; i < predictions.size(); ++i) {
            error += std::abs(predictions[i] - expected_predictions[i]);
        }

        return error / predictions.size();
    }

    // 集成防御
    std::vector<double> ensemble_defense(
        const std::vector<std::vector<double>>& model_predictions
    ) {
        if (model_predictions.empty()) return {};

        std::vector<double> ensemble(model_predictions[0].size(), 0.0);

        // 投票或平均
        for (const auto& pred : model_predictions) {
            for (size_t i = 0; i < pred.size() && i < ensemble.size(); ++i) {
                ensemble[i] += pred[i];
            }
        }

        for (auto& e : ensemble) {
            e /= model_predictions.size();
        }

        return ensemble;
    }
};

// 综合隐私攻击防御系统
class ComprehensivePrivacyDefense {
private:
    std::unique_ptr<MembershipInferenceDefense> mi_defense_;
    std::unique_ptr<ModelInversionDefense> inv_defense_;
    std::unique_ptr<AttributeInferenceDefense> attr_defense_;
    std::unique_ptr<BackdoorDefense> backdoor_defense_;

public:
    ComprehensivePrivacyDefense()
        : mi_defense_(std::make_unique<MembershipInferenceDefense>()),
          inv_defense_(std::make_unique<ModelInversionDefense>()),
          attr_defense_(std::make_unique<AttributeInferenceDefense>()),
          backdoor_defense_(std::make_unique<BackdoorDefense>()) {}

    // 多层防御
    std::vector<double> multi_layer_defense(
        const std::vector<double>& input,
        const std::vector<double>& model_output,
        const std::vector<int>& sensitive_indices
    ) {
        // 1. 输入过滤
        auto filtered = backdoor_defense_->input_filtering(input);

        // 2. 属性隐藏
        auto hidden = attr_defense_->attribute_hiding(filtered, sensitive_indices);

        // 3. 输出扰动
        auto perturbed = inv_defense_->output_perturbation(model_output, 0.01);

        // 4. 预测修改
        auto modified = mi_defense_->prediction_modification_defense(perturbed, 2.0);

        return modified;
    }

    // 自适应防御
    std::vector<double> adaptive_defense(
        const std::vector<double>& input,
        const std::vector<double>& model_output,
        double threat_level
    ) {
        if (threat_level < 0.3) {
            // 低威胁：轻量级防御
            return mi_defense_->prediction_modification_defense(model_output, 1.5);
        } else if (threat_level < 0.7) {
            // 中等威胁：标准防御
            auto perturbed = inv_defense_->output_perturbation(model_output, 0.05);
            return mi_defense_->prediction_modification_defense(perturbed, 2.0);
        } else {
            // 高威胁：强化防御
            auto perturbed = inv_defense_->output_perturbation(model_output, 0.1);
            auto modified = mi_defense_->prediction_modification_defense(perturbed, 3.0);
            return mi_defense_->differential_privacy_defense(modified, 0.5);
        }
    }

    // 威胁评估
    double assess_threat_level(
        const std::vector<double>& query_pattern,
        int query_count,
        const std::vector<std::vector<double>>& activations
    ) {
        double threat = 0.0;

        // 检查反演攻击
        if (inv_defense_->detect_inversion_attack(query_pattern, query_count)) {
            threat += 0.3;
        }

        // 检查后门攻击
        if (backdoor_defense_->detect_backdoor_by_activation(activations)) {
            threat += 0.4;
        }

        // 检查查询频率
        if (query_count > 1000) {
            threat += 0.3;
        }

        return std::min(threat, 1.0);
    }
};

} // namespace attacks
} // namespace privacy_ml
} // namespace hala
