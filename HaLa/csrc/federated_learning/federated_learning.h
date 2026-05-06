#pragma once

#include "federated_types.h"
#include "tensor.h"
#include "algorithms/fedavg.h"
#include "algorithms/fedprox.h"
#include "algorithms/fedadam.h"
#include "algorithms/fedbn.h"
#include "algorithms/scaffold.h"
#include "personalized/personalized_fl.h"
#include "privacy/privacy_mechanisms.h"
#include "communication/compression.h"
#include "security/secure_aggregation.h"
#include "server/federated_server.h"
#include "client/federated_client.h"
#include "coordinator/federated_coordinator.h"

namespace hala {
namespace federated {

// 联邦学习工厂类
template<typename T>
class FederatedLearningFactory {
public:
    // 创建标准联邦学习系统
    static std::unique_ptr<FederatedCoordinator<T>> create_federated_learning(
        const FederatedConfig& config
    ) {
        return std::make_unique<FederatedCoordinator<T>>(config);
    }

    // 创建带差分隐私的联邦学习
    static std::unique_ptr<FederatedCoordinator<T>> create_dp_federated_learning(
        int num_clients,
        int num_rounds,
        double epsilon,
        double delta,
        double clip_norm = 1.0
    ) {
        FederatedConfig config;
        config.num_clients = num_clients;
        config.num_rounds = num_rounds;
        config.use_differential_privacy = true;
        config.dp_epsilon = epsilon;
        config.dp_delta = delta;
        config.dp_clip_norm = clip_norm;

        return std::make_unique<FederatedCoordinator<T>>(config);
    }

    // 创建带通信优化的联邦学习
    static std::unique_ptr<FederatedCoordinator<T>> create_compressed_federated_learning(
        int num_clients,
        int num_rounds,
        bool use_quantization = true,
        int quantization_bits = 8
    ) {
        FederatedConfig config;
        config.num_clients = num_clients;
        config.num_rounds = num_rounds;
        config.use_compression = true;
        config.use_quantization = use_quantization;
        config.quantization_bits = quantization_bits;

        return std::make_unique<FederatedCoordinator<T>>(config);
    }

    // 创建FedAvg算法
    static std::unique_ptr<algorithms::FedAvg<T>> create_fedavg(
        const FederatedConfig& config
    ) {
        return std::make_unique<algorithms::FedAvg<T>>(config);
    }

    // 创建FedProx算法
    static std::unique_ptr<algorithms::FedProx<T>> create_fedprox(
        const FederatedConfig& config,
        double mu = 0.01
    ) {
        return std::make_unique<algorithms::FedProx<T>>(config, mu);
    }

    // 创建FedAdam算法
    static std::unique_ptr<algorithms::FedAdam<T>> create_fedadam(
        const FederatedConfig& config,
        double beta1 = 0.9,
        double beta2 = 0.999
    ) {
        return std::make_unique<algorithms::FedAdam<T>>(config, beta1, beta2);
    }

    // 创建FedYogi算法
    static std::unique_ptr<algorithms::FedYogi<T>> create_fedyogi(
        const FederatedConfig& config,
        double beta1 = 0.9,
        double beta2 = 0.999
    ) {
        return std::make_unique<algorithms::FedYogi<T>>(config, beta1, beta2);
    }

    // 创建FedBN算法
    static std::unique_ptr<algorithms::FedBN<T>> create_fedbn(
        const FederatedConfig& config
    ) {
        return std::make_unique<algorithms::FedBN<T>>(config);
    }

    // 创建SCAFFOLD算法
    static std::unique_ptr<algorithms::SCAFFOLD<T>> create_scaffold(
        const FederatedConfig& config
    ) {
        return std::make_unique<algorithms::SCAFFOLD<T>>(config);
    }

    // 创建个性化联邦学习算法
    static std::unique_ptr<personalized::PerFedAvg<T>> create_perfedavg(
        const FederatedConfig& config,
        double alpha = 0.01,
        double beta = 0.001
    ) {
        return std::make_unique<personalized::PerFedAvg<T>>(config, alpha, beta);
    }

    static std::unique_ptr<personalized::pFedMe<T>> create_pfedme(
        const FederatedConfig& config,
        double lambda = 15.0
    ) {
        return std::make_unique<personalized::pFedMe<T>>(config, lambda);
    }

    static std::unique_ptr<personalized::Ditto<T>> create_ditto(
        const FederatedConfig& config,
        double lambda = 1.0
    ) {
        return std::make_unique<personalized::Ditto<T>>(config, lambda);
    }

    static std::unique_ptr<personalized::FedPer<T>> create_fedper(
        const FederatedConfig& config
    ) {
        return std::make_unique<personalized::FedPer<T>>(config);
    }

    // 创建隐私机制
    static std::unique_ptr<privacy::DifferentialPrivacy<T>> create_differential_privacy(
        double epsilon,
        double delta,
        double sensitivity = 1.0
    ) {
        return std::make_unique<privacy::DifferentialPrivacy<T>>(epsilon, delta, sensitivity);
    }

    static std::unique_ptr<privacy::HomomorphicEncryption<T>> create_homomorphic_encryption(
        int key_size = 2048
    ) {
        return std::make_unique<privacy::HomomorphicEncryption<T>>(key_size);
    }

    static std::unique_ptr<privacy::SecretSharing<T>> create_secret_sharing(
        int num_parties,
        int threshold
    ) {
        return std::make_unique<privacy::SecretSharing<T>>(num_parties, threshold);
    }

    static std::unique_ptr<privacy::SecureMultiPartyComputation<T>> create_mpc(
        int num_parties
    ) {
        return std::make_unique<privacy::SecureMultiPartyComputation<T>>(num_parties);
    }

    // 创建通信优化器
    static std::unique_ptr<communication::TopKSparsification<T>> create_topk_sparsification(
        double sparsity_ratio = 0.1
    ) {
        return std::make_unique<communication::TopKSparsification<T>>(sparsity_ratio);
    }

    static std::unique_ptr<communication::Quantization<T>> create_quantization(
        int num_bits = 8
    ) {
        return std::make_unique<communication::Quantization<T>>(num_bits);
    }

    static std::unique_ptr<communication::QSGD<T>> create_qsgd(
        int num_levels = 256
    ) {
        return std::make_unique<communication::QSGD<T>>(num_levels);
    }

    static std::unique_ptr<communication::KnowledgeDistillation<T>> create_knowledge_distillation(
        double temperature = 3.0,
        double alpha = 0.5
    ) {
        return std::make_unique<communication::KnowledgeDistillation<T>>(temperature, alpha);
    }

    // 创建安全聚合器
    static std::unique_ptr<security::Krum<T>> create_krum(
        int num_byzantine = 0
    ) {
        return std::make_unique<security::Krum<T>>(num_byzantine);
    }

    static std::unique_ptr<security::MultiKrum<T>> create_multikrum(
        int num_byzantine = 0,
        int num_selected = 1
    ) {
        return std::make_unique<security::MultiKrum<T>>(num_byzantine, num_selected);
    }

    static std::unique_ptr<security::TrimmedMean<T>> create_trimmed_mean(
        double trim_ratio = 0.1
    ) {
        return std::make_unique<security::TrimmedMean<T>>(trim_ratio);
    }

    static std::unique_ptr<security::MedianAggregation<T>> create_median_aggregation() {
        return std::make_unique<security::MedianAggregation<T>>();
    }

    static std::unique_ptr<security::AnomalyDetection<T>> create_anomaly_detection(
        double threshold = 3.0
    ) {
        return std::make_unique<security::AnomalyDetection<T>>(threshold);
    }

    static std::unique_ptr<security::ClientSelection<T>> create_client_selection(
        double selection_ratio = 1.0
    ) {
        return std::make_unique<security::ClientSelection<T>>(selection_ratio);
    }

    static std::unique_ptr<security::FairnessGuarantee<T>> create_fairness_guarantee(
        double fairness_weight = 0.1
    ) {
        return std::make_unique<security::FairnessGuarantee<T>>(fairness_weight);
    }
};

// 便捷函数
template<typename T>
std::unique_ptr<FederatedCoordinator<T>> create_federated_learning(
    int num_clients,
    int num_rounds,
    double learning_rate = 0.01,
    int local_epochs = 5
) {
    FederatedConfig config;
    config.num_clients = num_clients;
    config.num_rounds = num_rounds;
    config.learning_rate = learning_rate;
    config.local_epochs = local_epochs;

    return FederatedLearningFactory<T>::create_federated_learning(config);
}

} // namespace federated
} // namespace hala
