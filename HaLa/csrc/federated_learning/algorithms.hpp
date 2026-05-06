#pragma once

#include "federated_types.hpp"
#include <random>
#include <algorithm>
#include <cmath>

namespace hala {
namespace federated {

// 基础联邦学习算法接口
class FederatedAlgorithm {
public:
    virtual ~FederatedAlgorithm() = default;

    virtual AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) = 0;

    virtual std::string name() const = 0;
};

// FedAvg - 联邦平均算法
class FedAvg : public FederatedAlgorithm {
public:
    FedAvg() = default;

    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) override {
        AggregationResult result;
        result.total_samples = 0;
        result.avg_loss = 0.0f;
        result.avg_accuracy = 0.0f;

        // 计算总样本数
        for (const auto& update : updates) {
            result.total_samples += update.num_samples;
            result.participating_clients.push_back(update.client_id);
        }

        if (result.total_samples == 0) {
            result.global_model = current_model;
            return result;
        }

        // 初始化全局模型
        result.global_model = current_model;

        // 权重聚合
        for (size_t i = 0; i < current_model.weights.size(); ++i) {
            std::fill(result.global_model.weights[i].begin(),
                     result.global_model.weights[i].end(), 0.0f);
        }
        for (size_t i = 0; i < current_model.biases.size(); ++i) {
            std::fill(result.global_model.biases[i].begin(),
                     result.global_model.biases[i].end(), 0.0f);
        }

        // 加权平均
        for (const auto& update : updates) {
            float weight = static_cast<float>(update.num_samples) / result.total_samples;

            // 聚合权重
            for (size_t i = 0; i < update.parameters.weights.size(); ++i) {
                for (size_t j = 0; j < update.parameters.weights[i].size(); ++j) {
                    result.global_model.weights[i][j] +=
                        weight * update.parameters.weights[i][j];
                }
            }

            // 聚合偏置
            for (size_t i = 0; i < update.parameters.biases.size(); ++i) {
                for (size_t j = 0; j < update.parameters.biases[i].size(); ++j) {
                    result.global_model.biases[i][j] +=
                        weight * update.parameters.biases[i][j];
                }
            }

            result.avg_loss += weight * update.loss;
            result.avg_accuracy += weight * update.accuracy;
        }

        return result;
    }

    std::string name() const override { return "FedAvg"; }
};

// FedProx - 近端联邦优化
class FedProx : public FederatedAlgorithm {
private:
    float mu_; // 近端项系数

public:
    explicit FedProx(float mu = 0.01f) : mu_(mu) {}

    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) override {
        // FedProx的聚合与FedAvg相同，差异在客户端训练
        FedAvg fedavg;
        return fedavg.aggregate(updates, current_model);
    }

    std::string name() const override { return "FedProx"; }
    float get_mu() const { return mu_; }
};

// FedAdam - 联邦自适应优化
class FedAdam : public FederatedAlgorithm {
private:
    float beta1_;
    float beta2_;
    float epsilon_;
    std::vector<std::vector<float>> m_; // 一阶矩估计
    std::vector<std::vector<float>> v_; // 二阶矩估计
    int t_; // 时间步

public:
    FedAdam(float beta1 = 0.9f, float beta2 = 0.999f, float epsilon = 1e-8f)
        : beta1_(beta1), beta2_(beta2), epsilon_(epsilon), t_(0) {}

    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) override {
        ++t_;

        // 首先使用FedAvg计算伪梯度
        FedAvg fedavg;
        auto result = fedavg.aggregate(updates, current_model);

        // 初始化动量
        if (m_.empty()) {
            m_ = current_model.weights;
            v_ = current_model.weights;
            for (auto& layer : m_) {
                std::fill(layer.begin(), layer.end(), 0.0f);
            }
            for (auto& layer : v_) {
                std::fill(layer.begin(), layer.end(), 0.0f);
            }
        }

        // 计算伪梯度
        for (size_t i = 0; i < current_model.weights.size(); ++i) {
            for (size_t j = 0; j < current_model.weights[i].size(); ++j) {
                float pseudo_grad = current_model.weights[i][j] -
                                   result.global_model.weights[i][j];

                // 更新一阶矩
                m_[i][j] = beta1_ * m_[i][j] + (1 - beta1_) * pseudo_grad;

                // 更新二阶矩
                v_[i][j] = beta2_ * v_[i][j] + (1 - beta2_) * pseudo_grad * pseudo_grad;

                // 偏差修正
                float m_hat = m_[i][j] / (1 - std::pow(beta1_, t_));
                float v_hat = v_[i][j] / (1 - std::pow(beta2_, t_));

                // Adam更新
                result.global_model.weights[i][j] = current_model.weights[i][j] -
                    m_hat / (std::sqrt(v_hat) + epsilon_);
            }
        }

        return result;
    }

    std::string name() const override { return "FedAdam"; }
};

// FedYogi - 联邦Yogi优化
class FedYogi : public FederatedAlgorithm {
private:
    float beta1_;
    float beta2_;
    float epsilon_;
    std::vector<std::vector<float>> m_;
    std::vector<std::vector<float>> v_;
    int t_;

public:
    FedYogi(float beta1 = 0.9f, float beta2 = 0.999f, float epsilon = 1e-8f)
        : beta1_(beta1), beta2_(beta2), epsilon_(epsilon), t_(0) {}

    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) override {
        ++t_;

        FedAvg fedavg;
        auto result = fedavg.aggregate(updates, current_model);

        if (m_.empty()) {
            m_ = current_model.weights;
            v_ = current_model.weights;
            for (auto& layer : m_) {
                std::fill(layer.begin(), layer.end(), 0.0f);
            }
            for (auto& layer : v_) {
                std::fill(layer.begin(), layer.end(), 0.0f);
            }
        }

        for (size_t i = 0; i < current_model.weights.size(); ++i) {
            for (size_t j = 0; j < current_model.weights[i].size(); ++j) {
                float pseudo_grad = current_model.weights[i][j] -
                                   result.global_model.weights[i][j];

                m_[i][j] = beta1_ * m_[i][j] + (1 - beta1_) * pseudo_grad;

                // Yogi的二阶矩更新（与Adam不同）
                float grad_sq = pseudo_grad * pseudo_grad;
                v_[i][j] = v_[i][j] - (1 - beta2_) * grad_sq *
                          (v_[i][j] > grad_sq ? 1.0f : -1.0f);

                float m_hat = m_[i][j] / (1 - std::pow(beta1_, t_));
                float v_hat = v_[i][j] / (1 - std::pow(beta2_, t_));

                result.global_model.weights[i][j] = current_model.weights[i][j] -
                    m_hat / (std::sqrt(std::abs(v_hat)) + epsilon_);
            }
        }

        return result;
    }

    std::string name() const override { return "FedYogi"; }
};

// FedBN - 联邦批归一化
class FedBN : public FederatedAlgorithm {
public:
    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) override {
        // FedBN不聚合BN层参数，只聚合其他层
        FedAvg fedavg;
        auto result = fedavg.aggregate(updates, current_model);

        // 保留本地BN统计信息（在实际实现中需要标记BN层）
        // 这里简化处理
        return result;
    }

    std::string name() const override { return "FedBN"; }
};

// FedNova - 归一化平均
class FedNova : public FederatedAlgorithm {
public:
    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) override {
        AggregationResult result;
        result.total_samples = 0;

        // 计算归一化因子
        float total_tau = 0.0f;
        for (const auto& update : updates) {
            total_tau += update.num_samples * update.local_epochs;
            result.participating_clients.push_back(update.client_id);
        }

        if (total_tau == 0) {
            result.global_model = current_model;
            return result;
        }

        result.global_model = current_model;

        // 初始化
        for (size_t i = 0; i < current_model.weights.size(); ++i) {
            std::fill(result.global_model.weights[i].begin(),
                     result.global_model.weights[i].end(), 0.0f);
        }

        // 归一化聚合
        for (const auto& update : updates) {
            float weight = (update.num_samples * update.local_epochs) / total_tau;

            for (size_t i = 0; i < update.parameters.weights.size(); ++i) {
                for (size_t j = 0; j < update.parameters.weights[i].size(); ++j) {
                    result.global_model.weights[i][j] +=
                        weight * update.parameters.weights[i][j];
                }
            }

            result.avg_loss += weight * update.loss;
            result.avg_accuracy += weight * update.accuracy;
        }

        return result;
    }

    std::string name() const override { return "FedNova"; }
};

// SCAFFOLD - 方差减少
class SCAFFOLD : public FederatedAlgorithm {
private:
    std::vector<std::vector<float>> server_control_; // 服务器控制变量
    std::map<ClientID, std::vector<std::vector<float>>> client_controls_; // 客户端控制变量

public:
    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) override {
        // 初始化控制变量
        if (server_control_.empty()) {
            server_control_ = current_model.weights;
            for (auto& layer : server_control_) {
                std::fill(layer.begin(), layer.end(), 0.0f);
            }
        }

        AggregationResult result;
        result.total_samples = 0;

        for (const auto& update : updates) {
            result.total_samples += update.num_samples;
            result.participating_clients.push_back(update.client_id);
        }

        if (result.total_samples == 0) {
            result.global_model = current_model;
            return result;
        }

        result.global_model = current_model;

        // 聚合模型更新和控制变量
        std::vector<std::vector<float>> delta_control = server_control_;
        for (auto& layer : delta_control) {
            std::fill(layer.begin(), layer.end(), 0.0f);
        }

        for (const auto& update : updates) {
            float weight = static_cast<float>(update.num_samples) / result.total_samples;

            for (size_t i = 0; i < update.parameters.weights.size(); ++i) {
                for (size_t j = 0; j < update.parameters.weights[i].size(); ++j) {
                    float delta = update.parameters.weights[i][j] -
                                 current_model.weights[i][j];
                    result.global_model.weights[i][j] += weight * delta;

                    // 更新控制变量差异
                    if (client_controls_.count(update.client_id)) {
                        delta_control[i][j] += weight *
                            (client_controls_[update.client_id][i][j] - server_control_[i][j]);
                    }
                }
            }

            result.avg_loss += weight * update.loss;
            result.avg_accuracy += weight * update.accuracy;
        }

        // 更新服务器控制变量
        for (size_t i = 0; i < server_control_.size(); ++i) {
            for (size_t j = 0; j < server_control_[i].size(); ++j) {
                server_control_[i][j] += delta_control[i][j];
            }
        }

        return result;
    }

    std::string name() const override { return "SCAFFOLD"; }

    const std::vector<std::vector<float>>& get_server_control() const {
        return server_control_;
    }
};

} // namespace federated
} // namespace hala
