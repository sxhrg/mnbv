#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include <vector>
#include <map>
#include <string>
#include <set>

namespace hala {
namespace federated {
namespace algorithms {

// FedBN: 联邦批归一化
// 在聚合时不聚合BatchNorm层的参数
template<typename T>
class FedBN {
public:
    FedBN(const FederatedConfig& config) : config_(config) {
        // 默认的BatchNorm层名称模式
        bn_patterns_ = {"bn", "batch_norm", "batchnorm", "norm"};
    }

    // 聚合客户端更新（跳过BatchNorm层）
    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        int total_samples = 0;
        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }

        // 加权平均（跳过BatchNorm层）
        for (const auto& update : updates) {
            double weight = static_cast<double>(update.num_samples) / total_samples;

            for (const auto& [name, param] : update.parameters.weights) {
                // 检查是否是BatchNorm层
                if (is_batch_norm_layer(name)) {
                    continue;  // 跳过BatchNorm层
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

    // 添加BatchNorm层名称模式
    void add_bn_pattern(const std::string& pattern) {
        bn_patterns_.insert(pattern);
    }

    // 检查是否是BatchNorm层
    bool is_batch_norm_layer(const std::string& layer_name) const {
        for (const auto& pattern : bn_patterns_) {
            if (layer_name.find(pattern) != std::string::npos) {
                return true;
            }
        }
        return false;
    }

private:
    FederatedConfig config_;
    std::set<std::string> bn_patterns_;
};

// FedNova: 归一化平均
template<typename T>
class FedNova {
public:
    FedNova(const FederatedConfig& config) : config_(config) {}

    // 聚合客户端更新（考虑本地步数归一化）
    ModelParameters<T> aggregate(
        const std::vector<ClientUpdate<T>>& updates,
        const std::vector<int>& local_steps  // 每个客户端的本地训练步数
    ) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        if (updates.size() != local_steps.size()) {
            throw std::runtime_error("Updates and local_steps size mismatch");
        }

        ModelParameters<T> global_model;

        // 计算归一化系数
        double total_tau = 0.0;
        for (size_t i = 0; i < updates.size(); ++i) {
            double tau_i = static_cast<double>(local_steps[i]);
            total_tau += tau_i * updates[i].num_samples;
        }

        // 归一化聚合
        for (size_t i = 0; i < updates.size(); ++i) {
            double tau_i = static_cast<double>(local_steps[i]);
            double weight = (tau_i * updates[i].num_samples) / total_tau;

            for (const auto& [name, param] : updates[i].parameters.weights) {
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

    // 计算有效步数
    double compute_effective_steps(
        const std::vector<ClientUpdate<T>>& updates,
        const std::vector<int>& local_steps
    ) {
        double total_tau = 0.0;
        int total_samples = 0;

        for (size_t i = 0; i < updates.size(); ++i) {
            total_tau += static_cast<double>(local_steps[i]) * updates[i].num_samples;
            total_samples += updates[i].num_samples;
        }

        return total_tau / total_samples;
    }

private:
    FederatedConfig config_;
};

} // namespace algorithms
} // namespace federated
} // namespace hala
