#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include "../privacy/privacy_mechanisms.h"
#include "../communication/compression.h"
#include <vector>
#include <memory>
#include <functional>

namespace hala {
namespace federated {

// 联邦学习客户端
template<typename T>
class FederatedClient {
public:
    FederatedClient(int client_id, const FederatedConfig& config)
        : client_id_(client_id), config_(config) {
        // 初始化通信优化器
        comm_optimizer_ = std::make_unique<communication::CommunicationOptimizer<T>>(config_);
    }

    // 设置客户端数据
    void set_data(const ClientData<T>& data) {
        data_ = data;
        data_.client_id = client_id_;
    }

    // 本地训练
    ClientUpdate<T> local_train(
        const ModelParameters<T>& global_model,
        std::function<double(ModelParameters<T>&, const ClientData<T>&, int)> train_fn
    ) {
        ClientUpdate<T> update;
        update.client_id = client_id_;
        update.num_samples = data_.num_samples;

        // 复制全局模型
        update.parameters = global_model;

        // 本地训练
        update.loss = train_fn(update.parameters, data_, config_.local_epochs);

        // 应用通信优化
        if (config_.use_compression || config_.use_quantization || config_.use_sparsification) {
            update.parameters = comm_optimizer_->compress(update.parameters);
        }

        return update;
    }

    // 带差分隐私的本地训练
    ClientUpdate<T> dp_local_train(
        const ModelParameters<T>& global_model,
        std::function<double(ModelParameters<T>&, const ClientData<T>&, int)> train_fn,
        double local_epsilon
    ) {
        ClientUpdate<T> update;
        update.client_id = client_id_;
        update.num_samples = data_.num_samples;

        // 复制全局模型
        update.parameters = global_model;

        // 本地训练
        update.loss = train_fn(update.parameters, data_, config_.local_epochs);

        // 应用本地差分隐私
        if (!dp_mechanism_) {
            dp_mechanism_ = std::make_unique<privacy::DifferentialPrivacy<T>>(
                local_epsilon, config_.dp_delta);
        }

        for (auto& [name, param] : update.parameters.weights) {
            // 裁剪梯度
            param = dp_mechanism_->clip_gradient(param, config_.dp_clip_norm);
            // 添加噪声
            param = dp_mechanism_->local_dp(param, local_epsilon);
        }

        return update;
    }

    // 个性化训练
    ModelParameters<T> personalized_train(
        const ModelParameters<T>& global_model,
        std::function<ModelParameters<T>(const ModelParameters<T>&,
                                        const ClientData<T>&, int)> train_fn
    ) {
        // 从全局模型开始
        ModelParameters<T> personal_model = global_model;

        // 在本地数据上微调
        train_fn(personal_model, data_, config_.local_epochs);

        return personal_model;
    }

    // 评估模型
    double evaluate(
        const ModelParameters<T>& model,
        std::function<double(const ModelParameters<T>&, const ClientData<T>&)> eval_fn
    ) {
        return eval_fn(model, data_);
    }

    // 获取客户端ID
    int get_client_id() const {
        return client_id_;
    }

    // 获取数据大小
    int get_data_size() const {
        return data_.num_samples;
    }

    // 加密模型参数
    std::map<std::string, std::vector<uint64_t>> encrypt_parameters(
        const ModelParameters<T>& model
    ) {
        if (!he_) {
            he_ = std::make_unique<privacy::HomomorphicEncryption<T>>();
        }

        std::map<std::string, std::vector<uint64_t>> encrypted;
        for (const auto& [name, param] : model.weights) {
            encrypted[name] = he_->encrypt(param);
        }

        return encrypted;
    }

    // 秘密共享模型参数
    std::map<std::string, std::vector<Tensor<T>>> share_parameters(
        const ModelParameters<T>& model,
        int num_parties,
        int threshold
    ) {
        privacy::SecretSharing<T> ss(num_parties, threshold);

        std::map<std::string, std::vector<Tensor<T>>> shares;
        for (const auto& [name, param] : model.weights) {
            shares[name] = ss.share_secret(param);
        }

        return shares;
    }

private:
    int client_id_;
    FederatedConfig config_;
    ClientData<T> data_;

    // 隐私机制
    std::unique_ptr<privacy::DifferentialPrivacy<T>> dp_mechanism_;
    std::unique_ptr<privacy::HomomorphicEncryption<T>> he_;

    // 通信优化
    std::unique_ptr<communication::CommunicationOptimizer<T>> comm_optimizer_;
};

// 客户端管理器
template<typename T>
class ClientManager {
public:
    ClientManager(const FederatedConfig& config) : config_(config) {
        // 创建所有客户端
        for (int i = 0; i < config_.num_clients; ++i) {
            clients_.push_back(std::make_unique<FederatedClient<T>>(i, config_));
        }
    }

    // 获取客户端
    FederatedClient<T>* get_client(int client_id) {
        if (client_id < 0 || client_id >= static_cast<int>(clients_.size())) {
            return nullptr;
        }
        return clients_[client_id].get();
    }

    // 获取所有客户端
    std::vector<FederatedClient<T>*> get_all_clients() {
        std::vector<FederatedClient<T>*> result;
        for (auto& client : clients_) {
            result.push_back(client.get());
        }
        return result;
    }

    // 获取选定的客户端
    std::vector<FederatedClient<T>*> get_selected_clients(
        const std::vector<int>& client_ids
    ) {
        std::vector<FederatedClient<T>*> result;
        for (int id : client_ids) {
            if (id >= 0 && id < static_cast<int>(clients_.size())) {
                result.push_back(clients_[id].get());
            }
        }
        return result;
    }

    // 分配数据到客户端
    void distribute_data(
        const std::vector<ClientData<T>>& data_list
    ) {
        if (data_list.size() != clients_.size()) {
            throw std::runtime_error("Data list size mismatch with number of clients");
        }

        for (size_t i = 0; i < clients_.size(); ++i) {
            clients_[i]->set_data(data_list[i]);
        }
    }

    // 获取客户端数量
    int get_num_clients() const {
        return clients_.size();
    }

private:
    FederatedConfig config_;
    std::vector<std::unique_ptr<FederatedClient<T>>> clients_;
};

} // namespace federated
} // namespace hala
