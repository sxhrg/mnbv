#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include <vector>
#include <map>
#include <string>

namespace hala {
namespace federated {
namespace algorithms {

// FedProx: 近端联邦优化
template<typename T>
class FedProx {
public:
    FedProx(const FederatedConfig& config, double mu = 0.01)
        : config_(config), mu_(mu) {}

    // 聚合客户端更新（与FedAvg相同）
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

    // 客户端本地训练（带近端项）
    ClientUpdate<T> local_train(
        int client_id,
        const ModelParameters<T>& global_model,
        const ClientData<T>& data,
        std::function<double(const ModelParameters<T>&, const ClientData<T>&,
                           const ModelParameters<T>&, double)> train_fn
    ) {
        ClientUpdate<T> update;
        update.client_id = client_id;
        update.num_samples = data.num_samples;

        // 复制全局模型
        update.parameters = global_model;

        // 本地训练，带近端正则化项: mu/2 * ||w - w_global||^2
        update.loss = train_fn(update.parameters, data, global_model, mu_);

        return update;
    }

    // 计算近端项
    double compute_proximal_term(
        const ModelParameters<T>& local_model,
        const ModelParameters<T>& global_model
    ) {
        double prox_term = 0.0;

        for (const auto& [name, local_param] : local_model.weights) {
            if (global_model.weights.find(name) != global_model.weights.end()) {
                auto diff = local_param - global_model.weights.at(name);
                prox_term += diff.norm() * diff.norm();
            }
        }

        return (mu_ / 2.0) * prox_term;
    }

    void set_mu(double mu) { mu_ = mu; }
    double get_mu() const { return mu_; }

private:
    FederatedConfig config_;
    double mu_;  // 近端项系数
};

} // namespace algorithms
} // namespace federated
} // namespace hala
