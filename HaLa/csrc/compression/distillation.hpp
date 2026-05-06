#ifndef HALA_COMPRESSION_DISTILLATION_HPP
#define HALA_COMPRESSION_DISTILLATION_HPP

#include <vector>
#include <memory>
#include <cmath>
#include <algorithm>
#include <functional>

namespace hala {
namespace compression {

// 蒸馏类型
enum class DistillationType {
    RESPONSE,       // 响应蒸馏
    FEATURE,        // 特征蒸馏
    RELATION,       // 关系蒸馏
    SELF,           // 自蒸馏
    ATTENTION       // 注意力蒸馏
};

// 蒸馏损失
class DistillationLoss {
public:
    virtual ~DistillationLoss() = default;
    virtual float compute_loss(const std::vector<float>& student_output,
                               const std::vector<float>& teacher_output) = 0;
    virtual std::vector<float> compute_gradient(const std::vector<float>& student_output,
                                                const std::vector<float>& teacher_output) = 0;
};

// KL散度损失
class KLDivergenceLoss : public DistillationLoss {
private:
    float temperature_;

    std::vector<float> softmax(const std::vector<float>& logits, float temp) {
        std::vector<float> probs(logits.size());
        float max_logit = *std::max_element(logits.begin(), logits.end());

        float sum = 0.0f;
        for (size_t i = 0; i < logits.size(); ++i) {
            probs[i] = std::exp((logits[i] - max_logit) / temp);
            sum += probs[i];
        }

        for (size_t i = 0; i < probs.size(); ++i) {
            probs[i] /= sum;
        }

        return probs;
    }

public:
    KLDivergenceLoss(float temperature = 1.0f) : temperature_(temperature) {}

    float compute_loss(const std::vector<float>& student_logits,
                      const std::vector<float>& teacher_logits) override {
        auto student_probs = softmax(student_logits, temperature_);
        auto teacher_probs = softmax(teacher_logits, temperature_);

        float loss = 0.0f;
        for (size_t i = 0; i < student_probs.size(); ++i) {
            if (teacher_probs[i] > 1e-10f) {
                loss += teacher_probs[i] * std::log(teacher_probs[i] / (student_probs[i] + 1e-10f));
            }
        }

        return loss * temperature_ * temperature_;
    }

    std::vector<float> compute_gradient(const std::vector<float>& student_logits,
                                       const std::vector<float>& teacher_logits) override {
        auto student_probs = softmax(student_logits, temperature_);
        auto teacher_probs = softmax(teacher_logits, temperature_);

        std::vector<float> grad(student_probs.size());
        for (size_t i = 0; i < grad.size(); ++i) {
            grad[i] = (student_probs[i] - teacher_probs[i]) * temperature_;
        }

        return grad;
    }

    void set_temperature(float temp) { temperature_ = temp; }
};

// MSE损失
class MSELoss : public DistillationLoss {
public:
    float compute_loss(const std::vector<float>& student_output,
                      const std::vector<float>& teacher_output) override {
        float loss = 0.0f;
        for (size_t i = 0; i < student_output.size(); ++i) {
            float diff = student_output[i] - teacher_output[i];
            loss += diff * diff;
        }
        return loss / student_output.size();
    }

    std::vector<float> compute_gradient(const std::vector<float>& student_output,
                                       const std::vector<float>& teacher_output) override {
        std::vector<float> grad(student_output.size());
        for (size_t i = 0; i < grad.size(); ++i) {
            grad[i] = 2.0f * (student_output[i] - teacher_output[i]) / student_output.size();
        }
        return grad;
    }
};

// 余弦相似度损失
class CosineLoss : public DistillationLoss {
public:
    float compute_loss(const std::vector<float>& student_output,
                      const std::vector<float>& teacher_output) override {
        float dot_product = 0.0f;
        float student_norm = 0.0f;
        float teacher_norm = 0.0f;

        for (size_t i = 0; i < student_output.size(); ++i) {
            dot_product += student_output[i] * teacher_output[i];
            student_norm += student_output[i] * student_output[i];
            teacher_norm += teacher_output[i] * teacher_output[i];
        }

        student_norm = std::sqrt(student_norm);
        teacher_norm = std::sqrt(teacher_norm);

        float cosine_sim = dot_product / (student_norm * teacher_norm + 1e-10f);
        return 1.0f - cosine_sim;
    }

    std::vector<float> compute_gradient(const std::vector<float>& student_output,
                                       const std::vector<float>& teacher_output) override {
        // 简化的梯度计算
        std::vector<float> grad(student_output.size());
        for (size_t i = 0; i < grad.size(); ++i) {
            grad[i] = student_output[i] - teacher_output[i];
        }
        return grad;
    }
};

// 响应蒸馏
class ResponseDistillation {
private:
    std::unique_ptr<DistillationLoss> loss_fn_;
    float alpha_;  // 蒸馏损失权重
    float temperature_;

public:
    ResponseDistillation(float alpha = 0.5f, float temperature = 3.0f)
        : alpha_(alpha), temperature_(temperature) {
        loss_fn_ = std::make_unique<KLDivergenceLoss>(temperature);
    }

    float compute_loss(const std::vector<float>& student_logits,
                      const std::vector<float>& teacher_logits,
                      const std::vector<float>& true_labels,
                      float ce_loss) {
        float distill_loss = loss_fn_->compute_loss(student_logits, teacher_logits);
        return alpha_ * distill_loss + (1.0f - alpha_) * ce_loss;
    }

    std::vector<float> compute_gradient(const std::vector<float>& student_logits,
                                       const std::vector<float>& teacher_logits) {
        return loss_fn_->compute_gradient(student_logits, teacher_logits);
    }
};

// 特征蒸馏
class FeatureDistillation {
private:
    std::vector<std::unique_ptr<DistillationLoss>> layer_losses_;
    std::vector<float> layer_weights_;

public:
    void add_layer(std::unique_ptr<DistillationLoss> loss, float weight = 1.0f) {
        layer_losses_.push_back(std::move(loss));
        layer_weights_.push_back(weight);
    }

    float compute_loss(const std::vector<std::vector<float>>& student_features,
                      const std::vector<std::vector<float>>& teacher_features) {
        float total_loss = 0.0f;

        for (size_t i = 0; i < layer_losses_.size() && i < student_features.size(); ++i) {
            float layer_loss = layer_losses_[i]->compute_loss(
                student_features[i], teacher_features[i]);
            total_loss += layer_weights_[i] * layer_loss;
        }

        return total_loss;
    }

    std::vector<std::vector<float>> compute_gradients(
        const std::vector<std::vector<float>>& student_features,
        const std::vector<std::vector<float>>& teacher_features) {

        std::vector<std::vector<float>> gradients;

        for (size_t i = 0; i < layer_losses_.size() && i < student_features.size(); ++i) {
            auto grad = layer_losses_[i]->compute_gradient(
                student_features[i], teacher_features[i]);

            // 应用权重
            for (auto& g : grad) {
                g *= layer_weights_[i];
            }

            gradients.push_back(grad);
        }

        return gradients;
    }
};

// 关系蒸馏
class RelationDistillation {
private:
    std::unique_ptr<DistillationLoss> loss_fn_;

    // 计算样本间的关系矩阵
    std::vector<float> compute_relation_matrix(const std::vector<std::vector<float>>& features) {
        size_t batch_size = features.size();
        std::vector<float> relations(batch_size * batch_size);

        for (size_t i = 0; i < batch_size; ++i) {
            for (size_t j = 0; j < batch_size; ++j) {
                float similarity = 0.0f;
                for (size_t k = 0; k < features[i].size(); ++k) {
                    similarity += features[i][k] * features[j][k];
                }
                relations[i * batch_size + j] = similarity;
            }
        }

        return relations;
    }

public:
    RelationDistillation() {
        loss_fn_ = std::make_unique<MSELoss>();
    }

    float compute_loss(const std::vector<std::vector<float>>& student_features,
                      const std::vector<std::vector<float>>& teacher_features) {
        auto student_relations = compute_relation_matrix(student_features);
        auto teacher_relations = compute_relation_matrix(teacher_features);

        return loss_fn_->compute_loss(student_relations, teacher_relations);
    }
};

// 注意力蒸馏
class AttentionDistillation {
private:
    std::unique_ptr<DistillationLoss> loss_fn_;

public:
    AttentionDistillation() {
        loss_fn_ = std::make_unique<MSELoss>();
    }

    float compute_loss(const std::vector<float>& student_attention,
                      const std::vector<float>& teacher_attention) {
        return loss_fn_->compute_loss(student_attention, teacher_attention);
    }

    std::vector<float> compute_gradient(const std::vector<float>& student_attention,
                                       const std::vector<float>& teacher_attention) {
        return loss_fn_->compute_gradient(student_attention, teacher_attention);
    }
};

// 自蒸馏
class SelfDistillation {
private:
    std::unique_ptr<DistillationLoss> loss_fn_;
    size_t num_branches_;

public:
    SelfDistillation(size_t num_branches = 2)
        : num_branches_(num_branches) {
        loss_fn_ = std::make_unique<KLDivergenceLoss>(3.0f);
    }

    float compute_loss(const std::vector<std::vector<float>>& branch_outputs) {
        if (branch_outputs.size() < 2) return 0.0f;

        float total_loss = 0.0f;
        size_t num_pairs = 0;

        // 计算所有分支对之间的蒸馏损失
        for (size_t i = 0; i < branch_outputs.size(); ++i) {
            for (size_t j = i + 1; j < branch_outputs.size(); ++j) {
                total_loss += loss_fn_->compute_loss(
                    branch_outputs[i], branch_outputs[j]);
                num_pairs++;
            }
        }

        return num_pairs > 0 ? total_loss / num_pairs : 0.0f;
    }
};

// 在线蒸馏
class OnlineDistillation {
private:
    std::vector<std::unique_ptr<DistillationLoss>> peer_losses_;
    size_t num_peers_;

public:
    OnlineDistillation(size_t num_peers) : num_peers_(num_peers) {
        for (size_t i = 0; i < num_peers; ++i) {
            peer_losses_.push_back(std::make_unique<KLDivergenceLoss>(3.0f));
        }
    }

    std::vector<float> compute_losses(
        const std::vector<std::vector<float>>& peer_outputs) {

        std::vector<float> losses(num_peers_, 0.0f);

        // 每个peer从其他所有peer学习
        for (size_t i = 0; i < num_peers_; ++i) {
            for (size_t j = 0; j < num_peers_; ++j) {
                if (i != j) {
                    losses[i] += peer_losses_[i]->compute_loss(
                        peer_outputs[i], peer_outputs[j]);
                }
            }
            losses[i] /= (num_peers_ - 1);
        }

        return losses;
    }
};

// 渐进式蒸馏
class ProgressiveDistillation {
private:
    std::vector<std::unique_ptr<DistillationLoss>> stage_losses_;
    size_t current_stage_;
    size_t num_stages_;

public:
    ProgressiveDistillation(size_t num_stages)
        : current_stage_(0), num_stages_(num_stages) {
        for (size_t i = 0; i < num_stages; ++i) {
            stage_losses_.push_back(std::make_unique<KLDivergenceLoss>(3.0f));
        }
    }

    float compute_loss(const std::vector<float>& student_output,
                      const std::vector<float>& teacher_output) {
        if (current_stage_ >= num_stages_) {
            current_stage_ = num_stages_ - 1;
        }

        return stage_losses_[current_stage_]->compute_loss(
            student_output, teacher_output);
    }

    void advance_stage() {
        if (current_stage_ < num_stages_ - 1) {
            current_stage_++;
        }
    }

    void reset() {
        current_stage_ = 0;
    }

    size_t get_current_stage() const {
        return current_stage_;
    }
};

// 多教师蒸馏
class MultiTeacherDistillation {
private:
    std::vector<std::unique_ptr<DistillationLoss>> teacher_losses_;
    std::vector<float> teacher_weights_;

public:
    void add_teacher(std::unique_ptr<DistillationLoss> loss, float weight = 1.0f) {
        teacher_losses_.push_back(std::move(loss));
        teacher_weights_.push_back(weight);
    }

    float compute_loss(const std::vector<float>& student_output,
                      const std::vector<std::vector<float>>& teacher_outputs) {
        float total_loss = 0.0f;
        float total_weight = 0.0f;

        for (size_t i = 0; i < teacher_losses_.size() && i < teacher_outputs.size(); ++i) {
            float loss = teacher_losses_[i]->compute_loss(
                student_output, teacher_outputs[i]);
            total_loss += teacher_weights_[i] * loss;
            total_weight += teacher_weights_[i];
        }

        return total_weight > 0.0f ? total_loss / total_weight : 0.0f;
    }
};

// 蒸馏训练器
class DistillationTrainer {
private:
    std::unique_ptr<ResponseDistillation> response_distill_;
    std::unique_ptr<FeatureDistillation> feature_distill_;
    float response_weight_;
    float feature_weight_;

public:
    DistillationTrainer(float response_weight = 0.5f, float feature_weight = 0.5f)
        : response_weight_(response_weight), feature_weight_(feature_weight) {
        response_distill_ = std::make_unique<ResponseDistillation>();
        feature_distill_ = std::make_unique<FeatureDistillation>();
    }

    float compute_total_loss(
        const std::vector<float>& student_logits,
        const std::vector<float>& teacher_logits,
        const std::vector<std::vector<float>>& student_features,
        const std::vector<std::vector<float>>& teacher_features,
        float ce_loss) {

        float response_loss = response_distill_->compute_loss(
            student_logits, teacher_logits, {}, ce_loss);

        float feature_loss = feature_distill_->compute_loss(
            student_features, teacher_features);

        return response_weight_ * response_loss + feature_weight_ * feature_loss;
    }

    void set_weights(float response_weight, float feature_weight) {
        response_weight_ = response_weight;
        feature_weight_ = feature_weight;
    }
};

} // namespace compression
} // namespace hala

#endif // HALA_COMPRESSION_DISTILLATION_HPP
