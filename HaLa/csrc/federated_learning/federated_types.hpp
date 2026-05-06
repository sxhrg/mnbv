#pragma once

#include <vector>
#include <string>
#include <memory>
#include <map>
#include <functional>
#include <cstdint>

namespace hala {
namespace federated {

// 客户端ID类型
using ClientID = std::string;

// 模型参数类型
struct ModelParameters {
    std::vector<std::vector<float>> weights;
    std::vector<std::vector<float>> biases;
    std::map<std::string, std::vector<float>> named_params;

    size_t total_size() const {
        size_t size = 0;
        for (const auto& w : weights) size += w.size();
        for (const auto& b : biases) size += b.size();
        for (const auto& [name, param] : named_params) size += param.size();
        return size;
    }
};

// 梯度类型
using Gradients = ModelParameters;

// 客户端更新
struct ClientUpdate {
    ClientID client_id;
    ModelParameters parameters;
    Gradients gradients;
    size_t num_samples;
    float loss;
    float accuracy;
    int local_epochs;
    double computation_time;
    double communication_time;
};

// 聚合结果
struct AggregationResult {
    ModelParameters global_model;
    float avg_loss;
    float avg_accuracy;
    size_t total_samples;
    std::vector<ClientID> participating_clients;
};

// 隐私预算
struct PrivacyBudget {
    double epsilon;      // 隐私参数
    double delta;        // 失败概率
    double sensitivity;  // 敏感度
    int composition_rounds; // 组合轮数
};

// 差分隐私配置
struct DPConfig {
    PrivacyBudget budget;
    double noise_multiplier;
    double clip_norm;
    std::string mechanism; // "gaussian", "laplace"
};

// 同态加密配置
struct HEConfig {
    std::string scheme; // "BFV", "CKKS", "Paillier"
    int poly_modulus_degree;
    std::vector<int> coeff_modulus;
    double scale;
};

// 安全多方计算配置
struct MPCConfig {
    std::string protocol; // "shamir", "additive", "replicated"
    int num_parties;
    int threshold;
    bool malicious_secure;
};

// 通信压缩配置
struct CompressionConfig {
    std::string method; // "quantization", "sparsification", "low_rank"
    int num_bits;       // 量化位数
    float sparsity;     // 稀疏度
    int rank;           // 低秩分解的秩
};

// 联邦学习配置
struct FederatedConfig {
    std::string algorithm; // "fedavg", "fedprox", "scaffold", etc.
    int num_rounds;
    int clients_per_round;
    int local_epochs;
    float learning_rate;
    float momentum;

    // 个性化参数
    bool personalized;
    float personalization_alpha;

    // 隐私保护
    bool use_dp;
    DPConfig dp_config;

    bool use_he;
    HEConfig he_config;

    bool use_mpc;
    MPCConfig mpc_config;

    // 通信优化
    bool use_compression;
    CompressionConfig compression_config;

    // 安全聚合
    bool secure_aggregation;
    bool byzantine_robust;
    float byzantine_ratio;

    // 客户端选择
    std::string client_selection; // "random", "importance", "fair"

    // 公平性
    bool enforce_fairness;
    std::map<std::string, float> fairness_weights;
};

// 训练状态
enum class TrainingStatus {
    IDLE,
    TRAINING,
    AGGREGATING,
    EVALUATING,
    COMPLETED,
    FAILED
};

// 客户端状态
struct ClientState {
    ClientID id;
    bool active;
    int num_samples;
    float compute_capacity;
    float bandwidth;
    std::vector<float> contribution_history;
    double last_update_time;
};

// 服务器状态
struct ServerState {
    int current_round;
    TrainingStatus status;
    ModelParameters global_model;
    std::vector<ClientState> clients;
    std::vector<float> loss_history;
    std::vector<float> accuracy_history;
    PrivacyBudget remaining_budget;
};

// 异常检测结果
struct AnomalyDetectionResult {
    ClientID client_id;
    bool is_anomalous;
    float anomaly_score;
    std::string reason;
};

// 公平性指标
struct FairnessMetrics {
    float demographic_parity;
    float equalized_odds;
    float individual_fairness;
    std::map<std::string, float> group_accuracies;
};

} // namespace federated
} // namespace hala
