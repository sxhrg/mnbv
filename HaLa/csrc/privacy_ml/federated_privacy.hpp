#pragma once

#include "differential_privacy.hpp"
#include "secure_multiparty.hpp"
#include "homomorphic_encryption.hpp"
#include <vector>
#include <memory>

namespace hala {
namespace privacy_ml {
namespace federated {

// 联邦学习模型参数
struct FLModelParameters {
    std::vector<std::vector<double>> weights;
    std::vector<double> biases;
    int version;
};

// 安全聚合协议（用于联邦学习）
class SecureFederatedAggregation {
private:
    int num_clients_;
    int threshold_;
    std::unique_ptr<SecureAggregation> secure_agg_;
    std::unique_ptr<SecretSharing> secret_sharing_;

public:
    SecureFederatedAggregation(int num_clients, int threshold)
        : num_clients_(num_clients),
          threshold_(threshold),
          secure_agg_(std::make_unique<SecureAggregation>(num_clients, threshold)),
          secret_sharing_(std::make_unique<SecretSharing>()) {}

    // 客户端加密本地更新
    std::vector<std::vector<double>> encrypt_local_update(
        const FLModelParameters& local_model
    ) {
        // 展平模型参数
        std::vector<double> flat_params;
        for (const auto& layer : local_model.weights) {
            flat_params.insert(flat_params.end(), layer.begin(), layer.end());
        }
        flat_params.insert(flat_params.end(), local_model.biases.begin(), local_model.biases.end());

        // 使用秘密共享加密
        return secure_agg_->encrypt_update(flat_params);
    }

    // 服务器聚合加密更新
    FLModelParameters aggregate_updates(
        const std::vector<std::vector<std::vector<double>>>& encrypted_updates,
        const FLModelParameters& template_model
    ) {
        // 聚合
        auto aggregated = secure_agg_->aggregate_encrypted(encrypted_updates);

        // 重构模型参数
        FLModelParameters result = template_model;
        size_t idx = 0;

        for (auto& layer : result.weights) {
            for (auto& w : layer) {
                if (idx < aggregated.size()) {
                    w = aggregated[idx++] / num_clients_;
                }
            }
        }

        for (auto& b : result.biases) {
            if (idx < aggregated.size()) {
                b = aggregated[idx++] / num_clients_;
            }
        }

        result.version++;
        return result;
    }

    // 带验证的安全聚合
    FLModelParameters aggregate_with_verification(
        const std::vector<std::vector<std::vector<double>>>& encrypted_updates,
        const std::vector<bool>& client_status,
        const FLModelParameters& template_model
    ) {
        // 过滤活跃客户端
        std::vector<std::vector<std::vector<double>>> active_updates;
        int active_count = 0;

        for (size_t i = 0; i < encrypted_updates.size(); ++i) {
            if (i < client_status.size() && client_status[i]) {
                active_updates.push_back(encrypted_updates[i]);
                active_count++;
            }
        }

        if (active_count < threshold_) {
            throw std::runtime_error("Insufficient active clients");
        }

        // 聚合
        auto aggregated = secure_agg_->aggregate_encrypted(active_updates);

        // 重构模型
        FLModelParameters result = template_model;
        size_t idx = 0;

        for (auto& layer : result.weights) {
            for (auto& w : layer) {
                if (idx < aggregated.size()) {
                    w = aggregated[idx++] / active_count;
                }
            }
        }

        for (auto& b : result.biases) {
            if (idx < aggregated.size()) {
                b = aggregated[idx++] / active_count;
            }
        }

        result.version++;
        return result;
    }
};

// 差分隐私联邦学习
class DPFederatedLearning {
private:
    std::unique_ptr<DPSGD> dpsgd_;
    std::unique_ptr<PrivacyBudgetManager> budget_manager_;
    std::unique_ptr<SecureFederatedAggregation> secure_agg_;
    double clip_norm_;
    double noise_multiplier_;

public:
    DPFederatedLearning(
        int num_clients,
        int threshold,
        double clip_norm,
        double noise_multiplier,
        double epsilon,
        double delta,
        int batch_size
    ) : clip_norm_(clip_norm),
        noise_multiplier_(noise_multiplier),
        dpsgd_(std::make_unique<DPSGD>(clip_norm, noise_multiplier, epsilon, delta, batch_size)),
        secure_agg_(std::make_unique<SecureFederatedAggregation>(num_clients, threshold)) {

        PrivacyBudget budget;
        budget.epsilon = epsilon;
        budget.delta = delta;
        budget.sensitivity = clip_norm;
        budget.composition_rounds = 1000;
        budget_manager_ = std::make_unique<PrivacyBudgetManager>(budget);
    }

    // 客户端本地训练（带差分隐私）
    FLModelParameters local_train_with_dp(
        const FLModelParameters& global_model,
        const std::vector<std::vector<double>>& local_data,
        const std::vector<std::vector<double>>& local_labels,
        int num_epochs
    ) {
        FLModelParameters local_model = global_model;

        for (int epoch = 0; epoch < num_epochs; ++epoch) {
            // 计算梯度
            std::vector<std::vector<double>> batch_gradients;
            for (size_t i = 0; i < local_data.size(); ++i) {
                // 简化的梯度计算
                std::vector<double> gradient = local_data[i];
                batch_gradients.push_back(gradient);
            }

            // 应用DP-SGD
            if (!batch_gradients.empty()) {
                auto noisy_gradient = dpsgd_->process_batch_gradients(batch_gradients);

                // 更新模型
                size_t idx = 0;
                for (auto& layer : local_model.weights) {
                    for (auto& w : layer) {
                        if (idx < noisy_gradient.size()) {
                            w -= 0.01 * noisy_gradient[idx++];
                        }
                    }
                }
            }
        }

        return local_model;
    }

    // 服务器聚合（带隐私预算管理）
    FLModelParameters aggregate_with_privacy_budget(
        const std::vector<FLModelParameters>& client_models,
        const FLModelParameters& template_model,
        double epsilon_per_round
    ) {
        // 检查隐私预算
        if (!budget_manager_->can_spend(epsilon_per_round, 1e-5)) {
            throw std::runtime_error("Privacy budget exhausted");
        }

        // 加密客户端更新
        std::vector<std::vector<std::vector<double>>> encrypted_updates;
        for (const auto& model : client_models) {
            encrypted_updates.push_back(secure_agg_->encrypt_local_update(model));
        }

        // 安全聚合
        auto aggregated = secure_agg_->aggregate_updates(encrypted_updates, template_model);

        // 消费隐私预算
        budget_manager_->spend(epsilon_per_round, 1e-5);

        return aggregated;
    }

    // 获取剩余隐私预算
    PrivacyBudget get_remaining_budget() const {
        return budget_manager_->get_remaining();
    }
};

// 同态加密联邦学习
class HEFederatedLearning {
private:
    std::unique_ptr<PaillierEncryption> paillier_;
    int num_clients_;

public:
    HEFederatedLearning(int num_clients)
        : paillier_(std::make_unique<PaillierEncryption>()),
          num_clients_(num_clients) {}

    // 客户端加密本地更新
    std::vector<std::vector<uint64_t>> encrypt_local_update(
        const FLModelParameters& local_model
    ) {
        std::vector<std::vector<uint64_t>> encrypted_model;

        for (const auto& layer : local_model.weights) {
            encrypted_model.push_back(paillier_->encrypt_vector(layer));
        }
        encrypted_model.push_back(paillier_->encrypt_vector(local_model.biases));

        return encrypted_model;
    }

    // 服务器聚合加密更新
    FLModelParameters aggregate_encrypted_updates(
        const std::vector<std::vector<std::vector<uint64_t>>>& encrypted_updates,
        const FLModelParameters& template_model
    ) {
        if (encrypted_updates.empty()) {
            return template_model;
        }

        FLModelParameters result = template_model;

        // 聚合每一层
        for (size_t layer_idx = 0; layer_idx < encrypted_updates[0].size(); ++layer_idx) {
            // 初始化为第一个客户端的加密更新
            std::vector<uint64_t> aggregated = encrypted_updates[0][layer_idx];

            // 同态加法聚合其他客户端
            for (size_t client_idx = 1; client_idx < encrypted_updates.size(); ++client_idx) {
                aggregated = paillier_->add_encrypted_vectors(
                    aggregated,
                    encrypted_updates[client_idx][layer_idx]
                );
            }

            // 同态平均（乘以1/n）
            double scale = 1.0 / num_clients_;
            aggregated = paillier_->multiply_plain_vector(aggregated, scale);

            // 解密并更新模型
            auto decrypted = paillier_->decrypt_vector(aggregated);

            if (layer_idx < result.weights.size()) {
                result.weights[layer_idx] = decrypted;
            } else {
                result.biases = decrypted;
            }
        }

        result.version++;
        return result;
    }

    // 加密梯度聚合
    std::vector<uint64_t> aggregate_encrypted_gradients(
        const std::vector<std::vector<uint64_t>>& encrypted_gradients
    ) {
        if (encrypted_gradients.empty()) {
            return {};
        }

        std::vector<uint64_t> aggregated = encrypted_gradients[0];

        for (size_t i = 1; i < encrypted_gradients.size(); ++i) {
            aggregated = paillier_->add_encrypted_vectors(aggregated, encrypted_gradients[i]);
        }

        // 平均
        double scale = 1.0 / encrypted_gradients.size();
        return paillier_->multiply_plain_vector(aggregated, scale);
    }
};

// 安全多方联邦学习
class SMPCFederatedLearning {
private:
    std::unique_ptr<SecretSharing> secret_sharing_;
    std::unique_ptr<SecureAggregation> secure_agg_;
    int num_clients_;
    int threshold_;

public:
    SMPCFederatedLearning(int num_clients, int threshold)
        : secret_sharing_(std::make_unique<SecretSharing>()),
          secure_agg_(std::make_unique<SecureAggregation>(num_clients, threshold)),
          num_clients_(num_clients),
          threshold_(threshold) {}

    // 分布式密钥生成
    std::vector<std::vector<double>> distributed_key_generation() {
        std::vector<double> master_key(128);
        std::mt19937 rng(std::random_device{}());
        std::uniform_real_distribution<double> dist(0.0, 1.0);

        for (auto& k : master_key) {
            k = dist(rng);
        }

        return secret_sharing_->shamir_share(master_key, num_clients_, threshold_);
    }

    // 安全模型聚合
    FLModelParameters secure_aggregate(
        const std::vector<FLModelParameters>& client_models,
        const std::vector<std::vector<double>>& client_keys
    ) {
        if (client_models.empty()) {
            throw std::invalid_argument("No client models provided");
        }

        FLModelParameters result = client_models[0];

        // 对每个参数进行安全聚合
        for (size_t layer_idx = 0; layer_idx < result.weights.size(); ++layer_idx) {
            for (size_t i = 0; i < result.weights[layer_idx].size(); ++i) {
                // 收集所有客户端的该参数
                std::vector<double> param_values;
                for (const auto& model : client_models) {
                    param_values.push_back(model.weights[layer_idx][i]);
                }

                // 使用秘密共享聚合
                auto shares = secret_sharing_->additive_share(param_values, num_clients_);
                auto aggregated = secret_sharing_->additive_reconstruct(shares);

                // 平均
                double sum = 0.0;
                for (double val : aggregated) {
                    sum += val;
                }
                result.weights[layer_idx][i] = sum / client_models.size();
            }
        }

        // 聚合偏置
        for (size_t i = 0; i < result.biases.size(); ++i) {
            std::vector<double> bias_values;
            for (const auto& model : client_models) {
                bias_values.push_back(model.biases[i]);
            }

            auto shares = secret_sharing_->additive_share(bias_values, num_clients_);
            auto aggregated = secret_sharing_->additive_reconstruct(shares);

            double sum = 0.0;
            for (double val : aggregated) {
                sum += val;
            }
            result.biases[i] = sum / client_models.size();
        }

        result.version++;
        return result;
    }

    // 安全比较（用于选择最佳模型）
    int secure_model_selection(
        const std::vector<double>& model_scores
    ) {
        if (model_scores.empty()) return -1;

        // 使用安全比较找到最高分数
        double max_score = model_scores[0];
        int max_idx = 0;

        for (size_t i = 1; i < model_scores.size(); ++i) {
            if (SecureComparison::secure_greater_than(
                model_scores[i], max_score, *secret_sharing_)) {
                max_score = model_scores[i];
                max_idx = i;
            }
        }

        return max_idx;
    }

    // 验证客户端贡献
    bool verify_client_contribution(
        const FLModelParameters& client_model,
        const FLModelParameters& previous_model,
        double threshold
    ) {
        // 计算模型差异
        double diff = 0.0;
        for (size_t i = 0; i < client_model.weights.size(); ++i) {
            for (size_t j = 0; j < client_model.weights[i].size(); ++j) {
                double d = client_model.weights[i][j] - previous_model.weights[i][j];
                diff += d * d;
            }
        }

        return std::sqrt(diff) > threshold;
    }
};

// 混合隐私保护联邦学习
class HybridPrivacyFL {
private:
    std::unique_ptr<DPFederatedLearning> dp_fl_;
    std::unique_ptr<HEFederatedLearning> he_fl_;
    std::unique_ptr<SMPCFederatedLearning> smpc_fl_;

public:
    enum PrivacyMode {
        DIFFERENTIAL_PRIVACY,
        HOMOMORPHIC_ENCRYPTION,
        SECURE_MULTIPARTY,
        HYBRID
    };

    HybridPrivacyFL(
        int num_clients,
        int threshold,
        double clip_norm,
        double noise_multiplier,
        double epsilon,
        double delta,
        int batch_size
    ) : dp_fl_(std::make_unique<DPFederatedLearning>(
            num_clients, threshold, clip_norm, noise_multiplier,
            epsilon, delta, batch_size)),
        he_fl_(std::make_unique<HEFederatedLearning>(num_clients)),
        smpc_fl_(std::make_unique<SMPCFederatedLearning>(num_clients, threshold)) {}

    // 自适应隐私保护聚合
    FLModelParameters adaptive_aggregate(
        const std::vector<FLModelParameters>& client_models,
        const FLModelParameters& template_model,
        PrivacyMode mode
    ) {
        switch (mode) {
            case DIFFERENTIAL_PRIVACY:
                return dp_fl_->aggregate_with_privacy_budget(
                    client_models, template_model, 0.1);

            case HOMOMORPHIC_ENCRYPTION: {
                std::vector<std::vector<std::vector<uint64_t>>> encrypted;
                for (const auto& model : client_models) {
                    encrypted.push_back(he_fl_->encrypt_local_update(model));
                }
                return he_fl_->aggregate_encrypted_updates(encrypted, template_model);
            }

            case SECURE_MULTIPARTY: {
                std::vector<std::vector<double>> keys = smpc_fl_->distributed_key_generation();
                return smpc_fl_->secure_aggregate(client_models, keys);
            }

            case HYBRID: {
                // 组合多种隐私保护技术
                auto dp_result = dp_fl_->aggregate_with_privacy_budget(
                    client_models, template_model, 0.05);

                std::vector<std::vector<std::vector<uint64_t>>> encrypted;
                for (const auto& model : client_models) {
                    encrypted.push_back(he_fl_->encrypt_local_update(model));
                }
                auto he_result = he_fl_->aggregate_encrypted_updates(encrypted, template_model);

                // 融合结果
                FLModelParameters hybrid_result = dp_result;
                for (size_t i = 0; i < hybrid_result.weights.size(); ++i) {
                    for (size_t j = 0; j < hybrid_result.weights[i].size(); ++j) {
                        hybrid_result.weights[i][j] =
                            0.5 * dp_result.weights[i][j] + 0.5 * he_result.weights[i][j];
                    }
                }

                return hybrid_result;
            }
        }

        return template_model;
    }
};

} // namespace federated
} // namespace privacy_ml
} // namespace hala
