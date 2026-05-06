#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include <vector>
#include <map>
#include <string>
#include <cmath>

namespace hala {
namespace federated {
namespace personalized {

// Per-FedAvg: 个性化联邦平均
template<typename T>
class PerFedAvg {
public:
    PerFedAvg(const FederatedConfig& config, double alpha = 0.01, double beta = 0.001)
        : config_(config), alpha_(alpha), beta_(beta) {}

    // 聚合客户端更新
    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        int total_samples = 0;
        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }

        for (const auto& update : updates) {
            double weight = static_cast<double>(update.num_samples) / total_samples;

            for (const auto& [name, param] : update.parameters.weights) {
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

    // 客户端个性化（MAML风格的元学习）
    ModelParameters<T> personalize(
        const ModelParameters<T>& global_model,
        const ClientData<T>& support_data,
        std::function<ModelParameters<T>(const ModelParameters<T>&,
                                        const ClientData<T>&, double)> adapt_fn
    ) {
        // 使用支持集进行快速适应
        return adapt_fn(global_model, support_data, alpha_);
    }

    // 元训练更新
    ModelParameters<T> meta_update(
        const ModelParameters<T>& global_model,
        const std::vector<ClientData<T>>& support_sets,
        const std::vector<ClientData<T>>& query_sets,
        std::function<double(const ModelParameters<T>&, const ClientData<T>&)> loss_fn,
        std::function<ModelParameters<T>(const ModelParameters<T>&,
                                        const ClientData<T>&, double)> adapt_fn
    ) {
        ModelParameters<T> meta_gradient;

        // 对每个任务计算元梯度
        for (size_t i = 0; i < support_sets.size(); ++i) {
            // 快速适应
            auto adapted_model = adapt_fn(global_model, support_sets[i], alpha_);

            // 在查询集上计算损失
            double query_loss = loss_fn(adapted_model, query_sets[i]);

            // 计算元梯度（简化版本）
            for (const auto& [name, param] : adapted_model.weights) {
                auto grad = global_model.weights.at(name) - param;

                if (meta_gradient.weights.find(name) == meta_gradient.weights.end()) {
                    meta_gradient.weights[name] = grad;
                } else {
                    meta_gradient.weights[name] += grad;
                }
            }
        }

        // 元更新
        ModelParameters<T> updated_model;
        for (const auto& [name, param] : global_model.weights) {
            auto avg_grad = meta_gradient.weights[name] * (1.0 / support_sets.size());
            updated_model.weights[name] = param - avg_grad * beta_;
        }

        updated_model.version = global_model.version + 1;
        return updated_model;
    }

private:
    FederatedConfig config_;
    double alpha_;  // 内循环学习率
    double beta_;   // 外循环学习率
};

// pFedMe: 个性化联邦学习
template<typename T>
class pFedMe {
public:
    pFedMe(const FederatedConfig& config, double lambda = 15.0, double K = 5)
        : config_(config), lambda_(lambda), K_(K) {}

    // 聚合客户端更新
    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        int total_samples = 0;
        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }

        for (const auto& update : updates) {
            double weight = static_cast<double>(update.num_samples) / total_samples;

            for (const auto& [name, param] : update.parameters.weights) {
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

    // 客户端本地训练（Moreau包络）
    std::pair<ModelParameters<T>, ModelParameters<T>> local_train(
        int client_id,
        const ModelParameters<T>& global_model,
        const ClientData<T>& data,
        std::function<double(const ModelParameters<T>&, const ClientData<T>&)> loss_fn
    ) {
        // 初始化个性化模型
        ModelParameters<T> theta = global_model;  // 个性化模型
        ModelParameters<T> omega = global_model;  // 全局模型的本地副本

        // K步个性化优化
        for (int k = 0; k < K_; ++k) {
            // 优化 theta: min L(theta) + lambda/2 * ||theta - omega||^2
            // 这里简化为梯度下降
            double loss = loss_fn(theta, data);

            // 计算正则化项的梯度
            for (const auto& [name, param] : theta.weights) {
                auto reg_grad = (param - omega.weights[name]) * lambda_;
                theta.weights[name] = param - reg_grad * config_.learning_rate;
            }
        }

        // 更新 omega
        for (const auto& [name, param] : theta.weights) {
            omega.weights[name] = param;
        }

        return {theta, omega};
    }

private:
    FederatedConfig config_;
    double lambda_;  // 正则化系数
    int K_;          // 个性化步数
};

// Ditto: 公平性感知的个性化联邦学习
template<typename T>
class Ditto {
public:
    Ditto(const FederatedConfig& config, double lambda = 1.0)
        : config_(config), lambda_(lambda) {}

    // 聚合客户端更新（全局模型）
    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        int total_samples = 0;
        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }

        for (const auto& update : updates) {
            double weight = static_cast<double>(update.num_samples) / total_samples;

            for (const auto& [name, param] : update.parameters.weights) {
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

    // 客户端训练（全局模型和个性化模型）
    std::pair<ModelParameters<T>, ModelParameters<T>> local_train(
        int client_id,
        const ModelParameters<T>& global_model,
        const ClientData<T>& data,
        std::function<ModelParameters<T>(const ModelParameters<T>&,
                                        const ClientData<T>&)> train_global_fn,
        std::function<ModelParameters<T>(const ModelParameters<T>&,
                                        const ClientData<T>&,
                                        const ModelParameters<T>&,
                                        double)> train_personal_fn
    ) {
        // 训练全局模型
        auto updated_global = train_global_fn(global_model, data);

        // 训练个性化模型（带正则化项）
        auto personal_model = train_personal_fn(
            global_model, data, updated_global, lambda_
        );

        return {updated_global, personal_model};
    }

private:
    FederatedConfig config_;
    double lambda_;  // 个性化正则化系数
};

// FedPer: 联邦个性化层
template<typename T>
class FedPer {
public:
    FedPer(const FederatedConfig& config) : config_(config) {
        // 默认最后一层是个性化层
        personal_layers_ = {"fc", "classifier", "output"};
    }

    // 聚合客户端更新（仅聚合共享层）
    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        int total_samples = 0;
        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }

        for (const auto& update : updates) {
            double weight = static_cast<double>(update.num_samples) / total_samples;

            for (const auto& [name, param] : update.parameters.weights) {
                // 跳过个性化层
                if (is_personal_layer(name)) {
                    continue;
                }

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

    // 添加个性化层模式
    void add_personal_layer(const std::string& pattern) {
        personal_layers_.insert(pattern);
    }

    // 检查是否是个性化层
    bool is_personal_layer(const std::string& layer_name) const {
        for (const auto& pattern : personal_layers_) {
            if (layer_name.find(pattern) != std::string::npos) {
                return true;
            }
        }
        return false;
    }

private:
    FederatedConfig config_;
    std::set<std::string> personal_layers_;
};

} // namespace personalized
} // namespace federated
} // namespace hala
