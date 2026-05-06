#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include <vector>
#include <map>
#include <string>
#include <numeric>

namespace hala {
namespace federated {
namespace algorithms {

// FedAvg: 联邦平均算法
template<typename T>
class FedAvg {
public:
    FedAvg(const FederatedConfig& config) : config_(config) {}

    // 聚合客户端更新
    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        // 计算总样本数
        int total_samples = 0;
        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }

        // 加权平均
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

    // 客户端本地训练
    ClientUpdate<T> local_train(
        int client_id,
        const ModelParameters<T>& global_model,
        const ClientData<T>& data,
        std::function<double(const ModelParameters<T>&, const ClientData<T>&)> train_fn
    ) {
        ClientUpdate<T> update;
        update.client_id = client_id;
        update.num_samples = data.num_samples;

        // 复制全局模型
        update.parameters = global_model;

        // 本地训练
        update.loss = train_fn(update.parameters, data);

        return update;
    }

private:
    FederatedConfig config_;
};

} // namespace algorithms
} // namespace federated
} // namespace hala
