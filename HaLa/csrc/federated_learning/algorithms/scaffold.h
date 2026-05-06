#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include <vector>
#include <map>
#include <string>

namespace hala {
namespace federated {
namespace algorithms {

// SCAFFOLD: 方差减少的联邦学习
template<typename T>
class SCAFFOLD {
public:
    SCAFFOLD(const FederatedConfig& config) : config_(config) {}

    // 初始化控制变量
    void initialize(const ModelParameters<T>& initial_model) {
        // 初始化全局控制变量为0
        for (const auto& [name, param] : initial_model.weights) {
            c_global_[name] = Tensor<T>(param.shape(), 0.0);
        }
    }

    // 聚合客户端更新
    ModelParameters<T> aggregate(
        const std::vector<ClientUpdate<T>>& updates,
        const std::vector<std::map<std::string, Tensor<T>>>& client_controls
    ) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        int total_samples = 0;
        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }

        // 聚合模型参数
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

        // 更新全局控制变量
        std::map<std::string, Tensor<T>> delta_c;
        for (size_t i = 0; i < client_controls.size(); ++i) {
            double weight = static_cast<double>(updates[i].num_samples) / total_samples;

            for (const auto& [name, c_client] : client_controls[i]) {
                if (c_global_.find(name) != c_global_.end()) {
                    auto delta = c_client - c_global_[name];

                    if (delta_c.find(name) == delta_c.end()) {
                        delta_c[name] = delta * weight;
                    } else {
                        delta_c[name] += delta * weight;
                    }
                }
            }
        }

        // 更新全局控制变量
        for (const auto& [name, delta] : delta_c) {
            c_global_[name] += delta;
        }

        global_model.version++;
        return global_model;
    }

    // 客户端本地训练
    std::pair<ClientUpdate<T>, std::map<std::string, Tensor<T>>> local_train(
        int client_id,
        const ModelParameters<T>& global_model,
        const ClientData<T>& data,
        const std::map<std::string, Tensor<T>>& c_client,
        std::function<ModelParameters<T>(const ModelParameters<T>&,
                                        const ClientData<T>&,
                                        const std::map<std::string, Tensor<T>>&,
                                        const std::map<std::string, Tensor<T>>&)> train_fn
    ) {
        ClientUpdate<T> update;
        update.client_id = client_id;
        update.num_samples = data.num_samples;

        // 本地训练，使用控制变量
        update.parameters = train_fn(global_model, data, c_client, c_global_);

        // 更新客户端控制变量
        std::map<std::string, Tensor<T>> new_c_client;
        for (const auto& [name, param] : update.parameters.weights) {
            if (global_model.weights.find(name) != global_model.weights.end()) {
                // c_i^+ = c_i - c + (x - y) / (K * lr)
                // 其中 x 是全局模型，y 是更新后的本地模型
                auto diff = global_model.weights.at(name) - param;
                double scale = 1.0 / (config_.local_epochs * config_.learning_rate);

                auto c_i = c_client.find(name) != c_client.end() ?
                          c_client.at(name) : Tensor<T>(param.shape(), 0.0);

                new_c_client[name] = c_i - c_global_[name] + diff * scale;
            }
        }

        return {update, new_c_client};
    }

    // 获取全局控制变量
    const std::map<std::string, Tensor<T>>& get_global_control() const {
        return c_global_;
    }

private:
    FederatedConfig config_;
    std::map<std::string, Tensor<T>> c_global_;  // 全局控制变量
};

} // namespace algorithms
} // namespace federated
} // namespace hala
