#pragma once

#include <vector>
#include <memory>
#include <string>
#include <map>
#include <functional>

namespace hala {
namespace federated {

// 前向声明
template<typename T> class Tensor;

// 联邦学习配置
struct FederatedConfig {
    int num_clients;
    int num_rounds;
    double learning_rate;
    int local_epochs;
    int batch_size;
    double client_fraction;  // 每轮参与的客户端比例

    // 隐私配置
    bool use_differential_privacy;
    double dp_epsilon;
    double dp_delta;
    double dp_clip_norm;

    // 通信优化
    bool use_compression;
    bool use_quantization;
    int quantization_bits;
    bool use_sparsification;
    double sparsification_ratio;

    FederatedConfig()
        : num_clients(10), num_rounds(100), learning_rate(0.01),
          local_epochs(5), batch_size(32), client_fraction(1.0),
          use_differential_privacy(false), dp_epsilon(1.0), dp_delta(1e-5),
          dp_clip_norm(1.0), use_compression(false), use_quantization(false),
          quantization_bits(8), use_sparsification(false), sparsification_ratio(0.1) {}
};

// 客户端数据
template<typename T>
struct ClientData {
    int client_id;
    std::vector<Tensor<T>> features;
    std::vector<Tensor<T>> labels;
    int num_samples;

    ClientData() : client_id(-1), num_samples(0) {}
};

// 模型参数
template<typename T>
struct ModelParameters {
    std::map<std::string, Tensor<T>> weights;
    int version;

    ModelParameters() : version(0) {}

    size_t size() const { return weights.size(); }
    bool empty() const { return weights.empty(); }
};

// 客户端更新
template<typename T>
struct ClientUpdate {
    int client_id;
    ModelParameters<T> parameters;
    int num_samples;
    double loss;
    std::vector<double> metrics;

    ClientUpdate() : client_id(-1), num_samples(0), loss(0.0) {}
};

// 聚合结果
template<typename T>
struct AggregationResult {
    ModelParameters<T> global_model;
    double avg_loss;
    std::vector<double> avg_metrics;
    int round;

    AggregationResult() : avg_loss(0.0), round(0) {}
};

// 隐私预算
struct PrivacyBudget {
    double epsilon;
    double delta;
    double spent_epsilon;
    int num_queries;

    PrivacyBudget(double eps = 1.0, double dlt = 1e-5)
        : epsilon(eps), delta(dlt), spent_epsilon(0.0), num_queries(0) {}

    bool is_exhausted() const { return spent_epsilon >= epsilon; }
    double remaining() const { return epsilon - spent_epsilon; }
};

// 安全聚合配置
struct SecureAggregationConfig {
    bool use_secure_aggregation;
    bool use_homomorphic_encryption;
    bool use_secret_sharing;
    int threshold;  // 秘密共享阈值
    bool byzantine_robust;

    SecureAggregationConfig()
        : use_secure_aggregation(false), use_homomorphic_encryption(false),
          use_secret_sharing(false), threshold(2), byzantine_robust(false) {}
};

// 通信统计
struct CommunicationStats {
    size_t bytes_sent;
    size_t bytes_received;
    double compression_ratio;
    int num_rounds;

    CommunicationStats()
        : bytes_sent(0), bytes_received(0), compression_ratio(1.0), num_rounds(0) {}
};

} // namespace federated
} // namespace hala
