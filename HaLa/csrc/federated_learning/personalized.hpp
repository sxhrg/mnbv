#pragma once

#include "federated_types.hpp"
#include "algorithms.hpp"
#include <cmath>

namespace hala {
namespace federated {

// 个性化联邦学习基类
class PersonalizedFL {
public:
    virtual ~PersonalizedFL() = default;

    virtual ModelParameters personalize(
        const ModelParameters& global_model,
        const ModelParameters& local_model,
        const ClientID& client_id
    ) = 0;

    virtual std::string name() const = 0;
};

// Per-FedAvg - 个性化联邦平均
class PerFedAvg : public PersonalizedFL {
private:
    float alpha_; // 个性化率
    float beta_;  // 元学习率

public:
    PerFedAvg(float alpha = 0.5f, float beta = 0.01f)
        : alpha_(alpha), beta_(beta) {}

    ModelParameters personalize(
        const ModelParameters& global_model,
        const ModelParameters& local_model,
        const ClientID& client_id
    ) override {
        ModelParameters personalized = global_model;

        // 混合全局和本地模型
        for (size_t i = 0; i < global_model.weights.size(); ++i) {
            for (size_t j = 0; j < global_model.weights[i].size(); ++j) {
                personalized.weights[i][j] =
                    alpha_ * local_model.weights[i][j] +
                    (1 - alpha_) * global_model.weights[i][j];
            }
        }

        for (size_t i = 0; i < global_model.biases.size(); ++i) {
            for (size_t j = 0; j < global_model.biases[i].size(); ++j) {
                personalized.biases[i][j] =
                    alpha_ * local_model.biases[i][j] +
                    (1 - alpha_) * global_model.biases[i][j];
            }
        }

        return personalized;
    }

    std::string name() const override { return "Per-FedAvg"; }
};

// pFedMe - 个性化联邦学习与Moreau包络
class pFedMe : public PersonalizedFL {
private:
    float lambda_; // 正则化参数
    float learning_rate_;
    std::map<ClientID, ModelParameters> local_models_;

public:
    pFedMe(float lambda = 15.0f, float lr = 0.01f)
        : lambda_(lambda), learning_rate_(lr) {}

    ModelParameters personalize(
        const ModelParameters& global_model,
        const ModelParameters& local_model,
        const ClientID& client_id
    ) override {
        // 存储本地模型
        local_models_[client_id] = local_model;

        ModelParameters personalized = local_model;

        // Moreau包络优化
        for (size_t i = 0; i < global_model.weights.size(); ++i) {
            for (size_t j = 0; j < global_model.weights[i].size(); ++j) {
                float diff = local_model.weights[i][j] - global_model.weights[i][j];
                personalized.weights[i][j] = local_model.weights[i][j] -
                    learning_rate_ * lambda_ * diff;
            }
        }

        return personalized;
    }

    std::string name() const override { return "pFedMe"; }
};

// Ditto - 公平个性化联邦学习
class Ditto : public PersonalizedFL {
private:
    float lambda_; // 正则化强度
    std::map<ClientID, ModelParameters> personalized_models_;

public:
    explicit Ditto(float lambda = 1.0f) : lambda_(lambda) {}

    ModelParameters personalize(
        const ModelParameters& global_model,
        const ModelParameters& local_model,
        const ClientID& client_id
    ) override {
        // Ditto维护两个模型：全局模型和个性化模型
        if (personalized_models_.find(client_id) == personalized_models_.end()) {
            personalized_models_[client_id] = global_model;
        }

        ModelParameters& personalized = personalized_models_[client_id];

        // 使用正则化项连接全局和个性化模型
        for (size_t i = 0; i < global_model.weights.size(); ++i) {
            for (size_t j = 0; j < global_model.weights[i].size(); ++j) {
                float regularization = lambda_ *
                    (personalized.weights[i][j] - global_model.weights[i][j]);
                personalized.weights[i][j] = local_model.weights[i][j] - regularization;
            }
        }

        return personalized;
    }

    std::string name() const override { return "Ditto"; }
};

// FedPer - 联邦个性化层
class FedPer : public PersonalizedFL {
private:
    int num_personal_layers_; // 个性化层数量
    std::map<ClientID, std::vector<std::vector<float>>> personal_layers_;

public:
    explicit FedPer(int num_personal_layers = 2)
        : num_personal_layers_(num_personal_layers) {}

    ModelParameters personalize(
        const ModelParameters& global_model,
        const ModelParameters& local_model,
        const ClientID& client_id
    ) override {
        ModelParameters personalized = global_model;

        // 保留最后几层为个性化层
        int total_layers = global_model.weights.size();
        int shared_layers = total_layers - num_personal_layers_;

        // 共享层使用全局模型
        for (int i = 0; i < shared_layers; ++i) {
            personalized.weights[i] = global_model.weights[i];
            personalized.biases[i] = global_model.biases[i];
        }

        // 个性化层使用本地模型
        for (int i = shared_layers; i < total_layers; ++i) {
            personalized.weights[i] = local_model.weights[i];
            personalized.biases[i] = local_model.biases[i];
        }

        return personalized;
    }

    std::string name() const override { return "FedPer"; }
};

// MAML风格的元学习
class FedMAML : public PersonalizedFL {
private:
    float inner_lr_;  // 内循环学习率
    float outer_lr_;  // 外循环学习率
    int inner_steps_; // 内循环步数

public:
    FedMAML(float inner_lr = 0.01f, float outer_lr = 0.001f, int inner_steps = 5)
        : inner_lr_(inner_lr), outer_lr_(outer_lr), inner_steps_(inner_steps) {}

    ModelParameters personalize(
        const ModelParameters& global_model,
        const ModelParameters& local_model,
        const ClientID& client_id
    ) override {
        ModelParameters personalized = global_model;

        // 执行内循环适应
        for (int step = 0; step < inner_steps_; ++step) {
            for (size_t i = 0; i < global_model.weights.size(); ++i) {
                for (size_t j = 0; j < global_model.weights[i].size(); ++j) {
                    // 使用本地梯度进行快速适应
                    float gradient = global_model.weights[i][j] -
                                    local_model.weights[i][j];
                    personalized.weights[i][j] -= inner_lr_ * gradient;
                }
            }
        }

        return personalized;
    }

    std::string name() const override { return "FedMAML"; }
};

// Reptile风格的元学习
class FedReptile : public PersonalizedFL {
private:
    float meta_lr_;   // 元学习率
    int inner_steps_; // 内循环步数

public:
    FedReptile(float meta_lr = 0.01f, int inner_steps = 5)
        : meta_lr_(meta_lr), inner_steps_(inner_steps) {}

    ModelParameters personalize(
        const ModelParameters& global_model,
        const ModelParameters& local_model,
        const ClientID& client_id
    ) override {
        ModelParameters personalized = global_model;

        // Reptile更新：朝着本地优化后的模型移动
        for (size_t i = 0; i < global_model.weights.size(); ++i) {
            for (size_t j = 0; j < global_model.weights[i].size(); ++j) {
                float diff = local_model.weights[i][j] - global_model.weights[i][j];
                personalized.weights[i][j] = global_model.weights[i][j] +
                    meta_lr_ * diff;
            }
        }

        return personalized;
    }

    std::string name() const override { return "FedReptile"; }
};

// 混合个性化策略
class HybridPersonalization : public PersonalizedFL {
private:
    std::vector<std::unique_ptr<PersonalizedFL>> strategies_;
    std::vector<float> weights_;

public:
    void add_strategy(std::unique_ptr<PersonalizedFL> strategy, float weight) {
        strategies_.push_back(std::move(strategy));
        weights_.push_back(weight);
    }

    ModelParameters personalize(
        const ModelParameters& global_model,
        const ModelParameters& local_model,
        const ClientID& client_id
    ) override {
        if (strategies_.empty()) {
            return global_model;
        }

        // 归一化权重
        float total_weight = 0.0f;
        for (float w : weights_) total_weight += w;

        ModelParameters personalized = global_model;
        for (auto& layer : personalized.weights) {
            std::fill(layer.begin(), layer.end(), 0.0f);
        }

        // 加权组合多个策略
        for (size_t s = 0; s < strategies_.size(); ++s) {
            auto result = strategies_[s]->personalize(global_model, local_model, client_id);
            float weight = weights_[s] / total_weight;

            for (size_t i = 0; i < result.weights.size(); ++i) {
                for (size_t j = 0; j < result.weights[i].size(); ++j) {
                    personalized.weights[i][j] += weight * result.weights[i][j];
                }
            }
        }

        return personalized;
    }

    std::string name() const override { return "HybridPersonalization"; }
};

} // namespace federated
} // namespace hala
