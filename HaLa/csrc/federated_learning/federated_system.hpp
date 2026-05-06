#pragma once

#include "federated_types.hpp"
#include "algorithms.hpp"
#include "personalized.hpp"
#include "privacy.hpp"
#include "communication.hpp"
#include "security.hpp"
#include <memory>
#include <vector>
#include <map>
#include <chrono>

namespace hala {
namespace federated {

// 联邦学习服务器
class FederatedServer {
private:
    FederatedConfig config_;
    ServerState state_;
    std::unique_ptr<FederatedAlgorithm> algorithm_;
    std::unique_ptr<PersonalizedFL> personalization_;
    std::unique_ptr<privacy::DifferentialPrivacy> dp_mechanism_;
    std::unique_ptr<security::ByzantineRobustAggregation> robust_aggregator_;
    std::unique_ptr<security::AnomalyDetector> anomaly_detector_;
    std::unique_ptr<security::ClientSelector> client_selector_;
    std::unique_ptr<privacy::PrivacyBudgetManager> privacy_budget_;
    std::unique_ptr<communication::AdaptiveCommunication> comm_scheduler_;

public:
    explicit FederatedServer(const FederatedConfig& config)
        : config_(config) {
        initialize();
    }

    void initialize() {
        // 初始化算法
        if (config_.algorithm == "fedavg") {
            algorithm_ = std::make_unique<FedAvg>();
        } else if (config_.algorithm == "fedprox") {
            algorithm_ = std::make_unique<FedProx>(config_.momentum);
        } else if (config_.algorithm == "fedadam") {
            algorithm_ = std::make_unique<FedAdam>();
        } else if (config_.algorithm == "fedyogi") {
            algorithm_ = std::make_unique<FedYogi>();
        } else if (config_.algorithm == "fedbn") {
            algorithm_ = std::make_unique<FedBN>();
        } else if (config_.algorithm == "fednova") {
            algorithm_ = std::make_unique<FedNova>();
        } else if (config_.algorithm == "scaffold") {
            algorithm_ = std::make_unique<SCAFFOLD>();
        } else {
            algorithm_ = std::make_unique<FedAvg>(); // 默认
        }

        // 初始化个性化
        if (config_.personalized) {
            personalization_ = std::make_unique<PerFedAvg>(config_.personalization_alpha);
        }

        // 初始化差分隐私
        if (config_.use_dp) {
            if (config_.dp_config.mechanism == "gaussian") {
                dp_mechanism_ = std::make_unique<privacy::GaussianMechanism>();
            } else {
                dp_mechanism_ = std::make_unique<privacy::LaplaceMechanism>();
            }
            privacy_budget_ = std::make_unique<privacy::PrivacyBudgetManager>(
                config_.dp_config.budget
            );
        }

        // 初始化拜占庭鲁棒聚合
        if (config_.byzantine_robust) {
            robust_aggregator_ = std::make_unique<security::MultiKrum>(5);
            anomaly_detector_ = std::make_unique<security::StatisticalAnomalyDetector>();
        }

        // 初始化客户端选择
        if (config_.client_selection == "random") {
            client_selector_ = std::make_unique<security::RandomSelector>();
        } else if (config_.client_selection == "importance") {
            client_selector_ = std::make_unique<security::ImportanceSelector>();
        } else if (config_.client_selection == "fair") {
            client_selector_ = std::make_unique<security::FairSelector>();
        } else {
            client_selector_ = std::make_unique<security::RandomSelector>();
        }

        // 初始化通信调度
        comm_scheduler_ = std::make_unique<communication::AdaptiveCommunication>();

        // 初始化服务器状态
        state_.current_round = 0;
        state_.status = TrainingStatus::IDLE;
    }

    // 开始训练
    void start_training(const ModelParameters& initial_model) {
        state_.global_model = initial_model;
        state_.status = TrainingStatus::TRAINING;
        state_.current_round = 0;
    }

    // 选择客户端
    std::vector<ClientID> select_clients() {
        return client_selector_->select(state_.clients, config_.clients_per_round);
    }

    // 分发全局模型
    ModelParameters get_global_model(const ClientID& client_id) {
        if (config_.personalized && personalization_) {
            // 返回个性化模型
            ModelParameters local_model = state_.global_model; // 简化
            return personalization_->personalize(
                state_.global_model,
                local_model,
                client_id
            );
        }
        return state_.global_model;
    }

    // 接收客户端更新
    void receive_update(const ClientUpdate& update) {
        // 存储更新（实际实现中需要缓冲区）
    }

    // 聚合更新
    AggregationResult aggregate_updates(const std::vector<ClientUpdate>& updates) {
        state_.status = TrainingStatus::AGGREGATING;

        // 异常检测
        if (anomaly_detector_) {
            auto anomalies = anomaly_detector_->detect(updates, state_.global_model);

            // 过滤异常更新
            std::vector<ClientUpdate> filtered_updates;
            for (size_t i = 0; i < updates.size(); ++i) {
                if (!anomalies[i].is_anomalous) {
                    filtered_updates.push_back(updates[i]);
                }
            }

            // 使用过滤后的更新
            if (!filtered_updates.empty()) {
                return aggregate_filtered(filtered_updates);
            }
        }

        return aggregate_filtered(updates);
    }

private:
    AggregationResult aggregate_filtered(const std::vector<ClientUpdate>& updates) {
        AggregationResult result;

        // 拜占庭鲁棒聚合
        if (config_.byzantine_robust && robust_aggregator_) {
            result = robust_aggregator_->aggregate(
                updates,
                state_.global_model,
                config_.byzantine_ratio
            );
        } else {
            // 标准聚合
            result = algorithm_->aggregate(updates, state_.global_model);
        }

        // 应用差分隐私
        if (config_.use_dp && dp_mechanism_) {
            // 检查隐私预算
            double epsilon_per_round = config_.dp_config.budget.epsilon / config_.num_rounds;
            double delta_per_round = config_.dp_config.budget.delta / config_.num_rounds;

            if (privacy_budget_->can_spend(epsilon_per_round, delta_per_round)) {
                dp_mechanism_->add_noise(result.global_model, config_.dp_config);
                privacy_budget_->spend(epsilon_per_round, delta_per_round);
            }
        }

        // 更新全局模型
        state_.global_model = result.global_model;
        state_.loss_history.push_back(result.avg_loss);
        state_.accuracy_history.push_back(result.avg_accuracy);

        return result;
    }

public:
    // 完成一轮训练
    void complete_round() {
        state_.current_round++;

        if (state_.current_round >= config_.num_rounds) {
            state_.status = TrainingStatus::COMPLETED;
        } else {
            state_.status = TrainingStatus::TRAINING;
        }
    }

    // 评估模型
    void evaluate() {
        state_.status = TrainingStatus::EVALUATING;
        // 评估逻辑
    }

    // 获取服务器状态
    const ServerState& get_state() const {
        return state_;
    }

    // 获取隐私预算使用情况
    privacy::PrivacyBudget get_privacy_budget_usage() const {
        if (privacy_budget_) {
            return privacy_budget_->get_remaining();
        }
        return privacy::PrivacyBudget{0, 0, 0, 0};
    }

    // 更新客户端统计信息
    void update_client_stats(
        const ClientID& client_id,
        float bandwidth,
        float latency
    ) {
        if (comm_scheduler_) {
            comm_scheduler_->update_client_stats(client_id, bandwidth, latency);
        }
    }

    // 注册客户端
    void register_client(const ClientState& client) {
        state_.clients.push_back(client);
    }

    // 获取训练进度
    float get_progress() const {
        return static_cast<float>(state_.current_round) / config_.num_rounds;
    }

    // 是否完成训练
    bool is_training_complete() const {
        return state_.status == TrainingStatus::COMPLETED;
    }

    // 获取配置
    const FederatedConfig& get_config() const {
        return config_;
    }
};

// 联邦学习客户端
class FederatedClient {
private:
    ClientID client_id_;
    ClientState state_;
    ModelParameters local_model_;
    FederatedConfig config_;
    std::unique_ptr<privacy::DifferentialPrivacy> local_dp_;
    std::unique_ptr<communication::GradientCompressor> compressor_;

public:
    FederatedClient(const ClientID& id, const FederatedConfig& config)
        : client_id_(id), config_(config) {
        state_.id = id;
        state_.active = true;
        state_.num_samples = 0;
        state_.compute_capacity = 1.0f;
        state_.bandwidth = 100.0f; // MB/s

        // 初始化本地差分隐私
        if (config_.use_dp) {
            local_dp_ = std::make_unique<privacy::GaussianMechanism>();
        }

        // 初始化压缩器
        if (config_.use_compression) {
            if (config_.compression_config.method == "quantization") {
                compressor_ = std::make_unique<communication::QuantizationCompressor>(
                    config_.compression_config.num_bits
                );
            } else if (config_.compression_config.method == "sparsification") {
                compressor_ = std::make_unique<communication::SparsificationCompressor>(
                    config_.compression_config.sparsity
                );
            }
        }
    }

    // 接收全局模型
    void receive_global_model(const ModelParameters& global_model) {
        local_model_ = global_model;
    }

    // 本地训练
    ClientUpdate local_train(
        const std::vector<std::vector<float>>& train_data,
        const std::vector<float>& train_labels
    ) {
        auto start_time = std::chrono::high_resolution_clock::now();

        ClientUpdate update;
        update.client_id = client_id_;
        update.num_samples = train_data.size();
        update.local_epochs = config_.local_epochs;

        // 执行本地训练（简化）
        // 实际实现需要完整的训练循环
        for (int epoch = 0; epoch < config_.local_epochs; ++epoch) {
            // 训练逻辑
            // 计算梯度
            // 更新本地模型
        }

        update.parameters = local_model_;

        // 计算梯度
        update.gradients = compute_gradients();

        // 应用梯度裁剪
        if (config_.use_dp) {
            privacy::GradientClipper::clip_gradients(
                update.gradients,
                config_.dp_config.clip_norm
            );

            // 添加本地噪声
            if (local_dp_) {
                local_dp_->add_noise(update.gradients, config_.dp_config);
            }
        }

        // 计算损失和准确率
        update.loss = compute_loss(train_data, train_labels);
        update.accuracy = compute_accuracy(train_data, train_labels);

        auto end_time = std::chrono::high_resolution_clock::now();
        update.computation_time = std::chrono::duration<double>(
            end_time - start_time
        ).count();

        return update;
    }

    // 压缩更新
    std::vector<uint8_t> compress_update(const ClientUpdate& update) {
        if (compressor_) {
            return compressor_->compress(update.gradients, config_.compression_config);
        }
        return std::vector<uint8_t>();
    }

    // 获取客户端状态
    const ClientState& get_state() const {
        return state_;
    }

    // 设置数据量
    void set_num_samples(int num_samples) {
        state_.num_samples = num_samples;
    }

private:
    Gradients compute_gradients() {
        // 计算梯度（简化）
        return local_model_;
    }

    float compute_loss(
        const std::vector<std::vector<float>>& data,
        const std::vector<float>& labels
    ) {
        // 计算损失（简化）
        return 0.5f;
    }

    float compute_accuracy(
        const std::vector<std::vector<float>>& data,
        const std::vector<float>& labels
    ) {
        // 计算准确率（简化）
        return 0.8f;
    }
};

// 联邦学习协调器
class FederatedCoordinator {
private:
    std::unique_ptr<FederatedServer> server_;
    std::map<ClientID, std::unique_ptr<FederatedClient>> clients_;
    FederatedConfig config_;

public:
    explicit FederatedCoordinator(const FederatedConfig& config)
        : config_(config) {
        server_ = std::make_unique<FederatedServer>(config);
    }

    // 注册客户端
    void register_client(const ClientID& client_id, int num_samples) {
        auto client = std::make_unique<FederatedClient>(client_id, config_);
        client->set_num_samples(num_samples);

        ClientState state = client->get_state();
        server_->register_client(state);

        clients_[client_id] = std::move(client);
    }

    // 运行联邦学习
    void run(const ModelParameters& initial_model) {
        server_->start_training(initial_model);

        for (int round = 0; round < config_.num_rounds; ++round) {
            // 选择客户端
            auto selected_clients = server_->select_clients();

            // 收集客户端更新
            std::vector<ClientUpdate> updates;

            for (const auto& client_id : selected_clients) {
                if (clients_.count(client_id) == 0) continue;

                auto& client = clients_[client_id];

                // 分发全局模型
                auto global_model = server_->get_global_model(client_id);
                client->receive_global_model(global_model);

                // 本地训练（需要实际数据）
                std::vector<std::vector<float>> train_data;
                std::vector<float> train_labels;
                auto update = client->local_train(train_data, train_labels);

                updates.push_back(update);
            }

            // 聚合更新
            auto result = server_->aggregate_updates(updates);

            // 完成本轮
            server_->complete_round();

            // 打印进度
            printf("Round %d/%d - Loss: %.4f, Accuracy: %.4f\n",
                   round + 1, config_.num_rounds,
                   result.avg_loss, result.avg_accuracy);
        }
    }

    // 获取最终模型
    ModelParameters get_final_model() const {
        return server_->get_state().global_model;
    }

    // 获取训练历史
    std::vector<float> get_loss_history() const {
        return server_->get_state().loss_history;
    }

    std::vector<float> get_accuracy_history() const {
        return server_->get_state().accuracy_history;
    }
};

} // namespace federated
} // namespace hala
