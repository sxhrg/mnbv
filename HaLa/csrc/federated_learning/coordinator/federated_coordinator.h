#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include "../server/federated_server.h"
#include "../client/federated_client.h"
#include <vector>
#include <memory>
#include <functional>
#include <iostream>
#include <chrono>

namespace hala {
namespace federated {

// 联邦学习协调器
template<typename T>
class FederatedCoordinator {
public:
    FederatedCoordinator(const FederatedConfig& config)
        : config_(config),
          server_(config),
          client_manager_(config) {}

    // 初始化
    void initialize(const ModelParameters<T>& initial_model) {
        server_.initialize(initial_model);
    }

    // 分配数据
    void distribute_data(const std::vector<ClientData<T>>& data_list) {
        client_manager_.distribute_data(data_list);
    }

    // 运行联邦学习
    std::vector<AggregationResult<T>> run(
        std::function<double(ModelParameters<T>&, const ClientData<T>&, int)> train_fn,
        std::function<double(const ModelParameters<T>&, const ClientData<T>&)> eval_fn = nullptr
    ) {
        std::vector<AggregationResult<T>> results;

        std::cout << "Starting Federated Learning..." << std::endl;
        std::cout << "Configuration:" << std::endl;
        std::cout << "  Clients: " << config_.num_clients << std::endl;
        std::cout << "  Rounds: " << config_.num_rounds << std::endl;
        std::cout << "  Client Fraction: " << config_.client_fraction << std::endl;
        std::cout << "  Local Epochs: " << config_.local_epochs << std::endl;
        std::cout << "  Learning Rate: " << config_.learning_rate << std::endl;

        for (int round = 0; round < config_.num_rounds; ++round) {
            auto start_time = std::chrono::high_resolution_clock::now();

            // 选择客户端
            auto selected_ids = server_.select_clients();

            std::cout << "\n=== Round " << (round + 1) << "/" << config_.num_rounds
                     << " ===" << std::endl;
            std::cout << "Selected " << selected_ids.size() << " clients" << std::endl;

            // 获取全局模型
            auto global_model = server_.get_global_model();

            // 客户端本地训练
            std::vector<ClientUpdate<T>> updates;
            for (int client_id : selected_ids) {
                auto client = client_manager_.get_client(client_id);
                if (client) {
                    auto update = client->local_train(global_model, train_fn);
                    updates.push_back(update);
                }
            }

            // 服务器聚合
            AggregationResult<T> result;
            if (config_.use_differential_privacy) {
                result = server_.dp_aggregate(updates);
            } else {
                result = server_.aggregate(updates);
            }

            // 评估
            if (eval_fn) {
                double total_loss = 0.0;
                int total_samples = 0;

                for (auto client : client_manager_.get_all_clients()) {
                    double loss = client->evaluate(result.global_model, eval_fn);
                    int samples = client->get_data_size();
                    total_loss += loss * samples;
                    total_samples += samples;
                }

                result.avg_loss = total_loss / total_samples;
            }

            results.push_back(result);

            auto end_time = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
                end_time - start_time).count();

            std::cout << "Average Loss: " << result.avg_loss << std::endl;
            std::cout << "Round Time: " << duration << " ms" << std::endl;

            // 检查隐私预算
            if (config_.use_differential_privacy) {
                const auto& budget = server_.get_privacy_budget();
                std::cout << "Privacy Budget: " << budget.spent_epsilon
                         << "/" << budget.epsilon << std::endl;

                if (budget.is_exhausted()) {
                    std::cout << "Privacy budget exhausted!" << std::endl;
                    break;
                }
            }
        }

        // 打印最终统计
        print_final_stats();

        return results;
    }

    // 运行安全联邦学习
    std::vector<AggregationResult<T>> run_secure(
        std::function<double(ModelParameters<T>&, const ClientData<T>&, int)> train_fn,
        const SecureAggregationConfig& sec_config
    ) {
        std::vector<AggregationResult<T>> results;

        std::cout << "Starting Secure Federated Learning..." << std::endl;

        for (int round = 0; round < config_.num_rounds; ++round) {
            auto selected_ids = server_.select_clients();
            auto global_model = server_.get_global_model();

            // 客户端本地训练
            std::vector<ClientUpdate<T>> updates;
            for (int client_id : selected_ids) {
                auto client = client_manager_.get_client(client_id);
                if (client) {
                    auto update = client->local_train(global_model, train_fn);
                    updates.push_back(update);
                }
            }

            // 安全聚合
            auto result = server_.secure_aggregate(updates, sec_config);
            results.push_back(result);

            std::cout << "Round " << (round + 1) << "/" << config_.num_rounds
                     << " - Loss: " << result.avg_loss << std::endl;
        }

        return results;
    }

    // 获取服务器
    FederatedServer<T>& get_server() {
        return server_;
    }

    // 获取客户端管理器
    ClientManager<T>& get_client_manager() {
        return client_manager_;
    }

    // 获取最终模型
    ModelParameters<T> get_final_model() const {
        return server_.get_global_model();
    }

private:
    void print_final_stats() {
        std::cout << "\n=== Training Complete ===" << std::endl;
        std::cout << "Total Rounds: " << server_.get_current_round() << std::endl;

        const auto& comm_stats = server_.get_communication_stats();
        std::cout << "Communication Statistics:" << std::endl;
        std::cout << "  Bytes Sent: " << comm_stats.bytes_sent << std::endl;
        std::cout << "  Bytes Received: " << comm_stats.bytes_received << std::endl;
        std::cout << "  Compression Ratio: " << comm_stats.compression_ratio << std::endl;

        if (config_.use_differential_privacy) {
            const auto& budget = server_.get_privacy_budget();
            std::cout << "Privacy Budget:" << std::endl;
            std::cout << "  Spent: " << budget.spent_epsilon << std::endl;
            std::cout << "  Total: " << budget.epsilon << std::endl;
            std::cout << "  Remaining: " << budget.remaining() << std::endl;
        }
    }

    FederatedConfig config_;
    FederatedServer<T> server_;
    ClientManager<T> client_manager_;
};

} // namespace federated
} // namespace hala
