#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include "../algorithms/fedavg.h"
#include "../privacy/privacy_mechanisms.h"
#include "../communication/compression.h"
#include "../security/secure_aggregation.h"
#include <vector>
#include <memory>
#include <functional>

namespace hala {
namespace federated {

// 联邦学习服务器
template<typename T>
class FederatedServer {
public:
    FederatedServer(const FederatedConfig& config)
        : config_(config), current_round_(0) {
        // 初始化隐私预算
        if (config_.use_differential_privacy) {
            privacy_budget_ = PrivacyBudget(config_.dp_epsilon, config_.dp_delta);
        }

        // 初始化通信优化器
        comm_optimizer_ = std::make_unique<communication::CommunicationOptimizer<T>>(config_);
    }

    // 初始化全局模型
    void initialize(const ModelParameters<T>& initial_model) {
        global_model_ = initial_model;
        global_model_.version = 0;
    }

    // 获取全局模型
    ModelParameters<T> get_global_model() const {
        return global_model_;
    }

    // 选择客户端
    std::vector<int> select_clients() {
        int num_selected = static_cast<int>(config_.num_clients * config_.client_fraction);
        if (num_selected == 0) num_selected = 1;

        if (!client_selector_) {
            client_selector_ = std::make_unique<security::ClientSelection<T>>(
                config_.client_fraction);
        }

        return client_selector_->random_selection(config_.num_clients);
    }

    // 聚合客户端更新
    AggregationResult<T> aggregate(
        const std::vector<ClientUpdate<T>>& updates,
        std::unique_ptr<algorithms::FedAvg<T>> aggregator = nullptr
    ) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        AggregationResult<T> result;

        // 异常检测
        if (anomaly_detector_) {
            auto anomalies = anomaly_detector_->detect_anomalies(updates);
            std::vector<ClientUpdate<T>> filtered_updates;

            for (size_t i = 0; i < updates.size(); ++i) {
                if (!anomalies[i]) {
                    filtered_updates.push_back(updates[i]);
                }
            }

            if (filtered_updates.empty()) {
                throw std::runtime_error("All updates detected as anomalies");
            }

            // 使用过滤后的更新
            if (!aggregator) {
                aggregator = std::make_unique<algorithms::FedAvg<T>>(config_);
            }
            result.global_model = aggregator->aggregate(filtered_updates);
        } else {
            // 直接聚合
            if (!aggregator) {
                aggregator = std::make_unique<algorithms::FedAvg<T>>(config_);
            }
            result.global_model = aggregator->aggregate(updates);
        }

        // 计算平均损失和指标
        result.avg_loss = 0.0;
        for (const auto& update : updates) {
            result.avg_loss += update.loss * update.num_samples;
        }

        int total_samples = 0;
        for (const auto& update : updates) {
            total_samples += update.num_samples;
        }
        result.avg_loss /= total_samples;

        result.round = current_round_;
        global_model_ = result.global_model;
        current_round_++;

        // 更新通信统计
        update_communication_stats(updates);

        return result;
    }

    // 差分隐私聚合
    AggregationResult<T> dp_aggregate(const std::vector<ClientUpdate<T>>& updates) {
        if (!config_.use_differential_privacy) {
            throw std::runtime_error("Differential privacy not enabled");
        }

        if (!dp_mechanism_) {
            dp_mechanism_ = std::make_unique<privacy::DifferentialPrivacy<T>>(
                config_.dp_epsilon, config_.dp_delta);
        }

        AggregationResult<T> result;
        result.global_model = dp_mechanism_->dp_aggregate(
            updates, config_.dp_clip_norm, privacy_budget_);

        // 计算平均损失
        result.avg_loss = 0.0;
        int total_samples = 0;
        for (const auto& update : updates) {
            result.avg_loss += update.loss * update.num_samples;
            total_samples += update.num_samples;
        }
        result.avg_loss /= total_samples;

        result.round = current_round_;
        global_model_ = result.global_model;
        current_round_++;

        return result;
    }

    // 安全聚合
    AggregationResult<T> secure_aggregate(
        const std::vector<ClientUpdate<T>>& updates,
        const SecureAggregationConfig& sec_config
    ) {
        AggregationResult<T> result;

        if (sec_config.byzantine_robust) {
            // 使用拜占庭鲁棒聚合
            if (!byzantine_aggregator_) {
                byzantine_aggregator_ = std::make_unique<security::MultiKrum<T>>(
                    config_.num_clients / 4, config_.num_clients / 2);
            }
            result.global_model = byzantine_aggregator_->aggregate(updates);
        } else if (sec_config.use_secret_sharing) {
            // 使用秘密共享
            if (!mpc_) {
                mpc_ = std::make_unique<privacy::SecureMultiPartyComputation<T>>(
                    config_.num_clients);
            }
            result.global_model = mpc_->secure_aggregate(updates);
        } else {
            // 普通聚合
            auto aggregator = std::make_unique<algorithms::FedAvg<T>>(config_);
            result.global_model = aggregator->aggregate(updates);
        }

        result.round = current_round_;
        global_model_ = result.global_model;
        current_round_++;

        return result;
    }

    // 启用异常检测
    void enable_anomaly_detection(double threshold = 3.0) {
        anomaly_detector_ = std::make_unique<security::AnomalyDetection<T>>(threshold);
    }

    // 获取隐私预算
    const PrivacyBudget& get_privacy_budget() const {
        return privacy_budget_;
    }

    // 获取通信统计
    const CommunicationStats& get_communication_stats() const {
        return comm_stats_;
    }

    // 获取当前轮次
    int get_current_round() const {
        return current_round_;
    }

    // 检查是否完成
    bool is_finished() const {
        return current_round_ >= config_.num_rounds;
    }

private:
    void update_communication_stats(const std::vector<ClientUpdate<T>>& updates) {
        // 估算通信量
        size_t bytes_per_update = 0;
        if (!updates.empty() && !updates[0].parameters.weights.empty()) {
            for (const auto& [name, param] : updates[0].parameters.weights) {
                bytes_per_update += param.size() * sizeof(T);
            }
        }

        comm_stats_.bytes_received += bytes_per_update * updates.size();
        comm_stats_.bytes_sent += bytes_per_update * updates.size();
        comm_stats_.compression_ratio = comm_optimizer_->get_compression_ratio();
        comm_stats_.num_rounds = current_round_;
    }

    FederatedConfig config_;
    ModelParameters<T> global_model_;
    int current_round_;

    // 隐私和安全
    PrivacyBudget privacy_budget_;
    std::unique_ptr<privacy::DifferentialPrivacy<T>> dp_mechanism_;
    std::unique_ptr<privacy::SecureMultiPartyComputation<T>> mpc_;
    std::unique_ptr<security::AnomalyDetection<T>> anomaly_detector_;
    std::unique_ptr<security::ByzantineRobustAggregation<T>> byzantine_aggregator_;
    std::unique_ptr<security::ClientSelection<T>> client_selector_;

    // 通信优化
    std::unique_ptr<communication::CommunicationOptimizer<T>> comm_optimizer_;
    CommunicationStats comm_stats_;
};

} // namespace federated
} // namespace hala
