#include "federated_learning.h"
#include <iostream>
#include <vector>
#include <random>
#include <cmath>

using namespace hala::federated;

// 简单的线性回归模型训练函数
template<typename T>
double train_linear_regression(
    ModelParameters<T>& model,
    const ClientData<T>& data,
    int epochs
) {
    double learning_rate = 0.01;
    double total_loss = 0.0;

    for (int epoch = 0; epoch < epochs; ++epoch) {
        double epoch_loss = 0.0;

        for (size_t i = 0; i < data.features.size(); ++i) {
            // 前向传播
            auto& x = data.features[i];
            auto& y = data.labels[i];

            // y_pred = w * x + b
            T y_pred = 0;
            if (model.weights.find("w") != model.weights.end()) {
                auto& w = model.weights["w"];
                for (size_t j = 0; j < x.size(); ++j) {
                    y_pred += w[j] * x[j];
                }
            }

            if (model.weights.find("b") != model.weights.end()) {
                y_pred += model.weights["b"][0];
            }

            // 计算损失 (MSE)
            T error = y_pred - y[0];
            epoch_loss += error * error;

            // 反向传播和更新
            if (model.weights.find("w") != model.weights.end()) {
                auto& w = model.weights["w"];
                for (size_t j = 0; j < x.size(); ++j) {
                    w[j] -= learning_rate * 2 * error * x[j];
                }
            }

            if (model.weights.find("b") != model.weights.end()) {
                model.weights["b"][0] -= learning_rate * 2 * error;
            }
        }

        total_loss = epoch_loss / data.features.size();
    }

    return total_loss;
}

// 评估函数
template<typename T>
double evaluate_model(
    const ModelParameters<T>& model,
    const ClientData<T>& data
) {
    double total_loss = 0.0;

    for (size_t i = 0; i < data.features.size(); ++i) {
        auto& x = data.features[i];
        auto& y = data.labels[i];

        T y_pred = 0;
        if (model.weights.find("w") != model.weights.end()) {
            auto& w = model.weights.at("w");
            for (size_t j = 0; j < x.size(); ++j) {
                y_pred += w[j] * x[j];
            }
        }

        if (model.weights.find("b") != model.weights.end()) {
            y_pred += model.weights.at("b")[0];
        }

        T error = y_pred - y[0];
        total_loss += error * error;
    }

    return total_loss / data.features.size();
}

// 生成合成数据
template<typename T>
std::vector<ClientData<T>> generate_synthetic_data(
    int num_clients,
    int samples_per_client,
    int num_features
) {
    std::vector<ClientData<T>> data_list;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<T> dist(0.0, 1.0);

    // 真实权重
    std::vector<T> true_weights(num_features);
    for (int i = 0; i < num_features; ++i) {
        true_weights[i] = dist(gen);
    }
    T true_bias = dist(gen);

    for (int client = 0; client < num_clients; ++client) {
        ClientData<T> data;
        data.client_id = client;
        data.num_samples = samples_per_client;

        for (int i = 0; i < samples_per_client; ++i) {
            // 生成特征
            Tensor<T> x({static_cast<size_t>(num_features)});
            for (int j = 0; j < num_features; ++j) {
                x[j] = dist(gen);
            }

            // 生成标签
            T y_val = true_bias;
            for (int j = 0; j < num_features; ++j) {
                y_val += true_weights[j] * x[j];
            }
            y_val += dist(gen) * 0.1;  // 添加噪声

            Tensor<T> y({1});
            y[0] = y_val;

            data.features.push_back(x);
            data.labels.push_back(y);
        }

        data_list.push_back(data);
    }

    return data_list;
}

void example_basic_federated_learning() {
    std::cout << "\n=== Example 1: Basic Federated Learning (FedAvg) ===" << std::endl;

    // 配置
    FederatedConfig config;
    config.num_clients = 10;
    config.num_rounds = 20;
    config.learning_rate = 0.01;
    config.local_epochs = 5;
    config.client_fraction = 0.5;

    // 创建联邦学习系统
    auto fl_system = FederatedLearningFactory<double>::create_federated_learning(config);

    // 初始化模型
    ModelParameters<double> initial_model;
    initial_model.weights["w"] = Tensor<double>({5}, 0.0);
    initial_model.weights["b"] = Tensor<double>({1}, 0.0);

    fl_system->initialize(initial_model);

    // 生成数据
    auto data_list = generate_synthetic_data<double>(10, 100, 5);
    fl_system->distribute_data(data_list);

    // 运行联邦学习
    auto results = fl_system->run(train_linear_regression<double>, evaluate_model<double>);

    std::cout << "\nFinal Loss: " << results.back().avg_loss << std::endl;
}

void example_differential_privacy() {
    std::cout << "\n=== Example 2: Federated Learning with Differential Privacy ===" << std::endl;

    // 创建带差分隐私的联邦学习
    auto fl_system = FederatedLearningFactory<double>::create_dp_federated_learning(
        10,    // num_clients
        20,    // num_rounds
        1.0,   // epsilon
        1e-5,  // delta
        1.0    // clip_norm
    );

    // 初始化模型
    ModelParameters<double> initial_model;
    initial_model.weights["w"] = Tensor<double>({5}, 0.0);
    initial_model.weights["b"] = Tensor<double>({1}, 0.0);

    fl_system->initialize(initial_model);

    // 生成数据
    auto data_list = generate_synthetic_data<double>(10, 100, 5);
    fl_system->distribute_data(data_list);

    // 运行联邦学习
    auto results = fl_system->run(train_linear_regression<double>, evaluate_model<double>);

    std::cout << "\nFinal Loss: " << results.back().avg_loss << std::endl;
}

void example_communication_optimization() {
    std::cout << "\n=== Example 3: Federated Learning with Communication Optimization ===" << std::endl;

    // 创建带通信优化的联邦学习
    auto fl_system = FederatedLearningFactory<double>::create_compressed_federated_learning(
        10,    // num_clients
        20,    // num_rounds
        true,  // use_quantization
        8      // quantization_bits
    );

    // 初始化模型
    ModelParameters<double> initial_model;
    initial_model.weights["w"] = Tensor<double>({5}, 0.0);
    initial_model.weights["b"] = Tensor<double>({1}, 0.0);

    fl_system->initialize(initial_model);

    // 生成数据
    auto data_list = generate_synthetic_data<double>(10, 100, 5);
    fl_system->distribute_data(data_list);

    // 运行联邦学习
    auto results = fl_system->run(train_linear_regression<double>, evaluate_model<double>);

    std::cout << "\nFinal Loss: " << results.back().avg_loss << std::endl;
}

void example_fedprox() {
    std::cout << "\n=== Example 4: FedProx Algorithm ===" << std::endl;

    FederatedConfig config;
    config.num_clients = 10;
    config.num_rounds = 20;
    config.learning_rate = 0.01;
    config.local_epochs = 5;

    auto fl_system = FederatedLearningFactory<double>::create_federated_learning(config);

    // 初始化模型
    ModelParameters<double> initial_model;
    initial_model.weights["w"] = Tensor<double>({5}, 0.0);
    initial_model.weights["b"] = Tensor<double>({1}, 0.0);

    fl_system->initialize(initial_model);

    // 生成数据
    auto data_list = generate_synthetic_data<double>(10, 100, 5);
    fl_system->distribute_data(data_list);

    // 创建FedProx聚合器
    auto fedprox = FederatedLearningFactory<double>::create_fedprox(config, 0.01);

    std::cout << "Using FedProx with mu=0.01" << std::endl;
}

void example_secure_aggregation() {
    std::cout << "\n=== Example 5: Secure Aggregation ===" << std::endl;

    FederatedConfig config;
    config.num_clients = 10;
    config.num_rounds = 20;

    auto fl_system = FederatedLearningFactory<double>::create_federated_learning(config);

    // 初始化模型
    ModelParameters<double> initial_model;
    initial_model.weights["w"] = Tensor<double>({5}, 0.0);
    initial_model.weights["b"] = Tensor<double>({1}, 0.0);

    fl_system->initialize(initial_model);

    // 生成数据
    auto data_list = generate_synthetic_data<double>(10, 100, 5);
    fl_system->distribute_data(data_list);

    // 配置安全聚合
    SecureAggregationConfig sec_config;
    sec_config.use_secure_aggregation = true;
    sec_config.byzantine_robust = true;

    // 运行安全联邦学习
    auto results = fl_system->run_secure(train_linear_regression<double>, sec_config);

    std::cout << "\nFinal Loss: " << results.back().avg_loss << std::endl;
}

void example_privacy_mechanisms() {
    std::cout << "\n=== Example 6: Privacy Mechanisms ===" << std::endl;

    // 差分隐私
    auto dp = FederatedLearningFactory<double>::create_differential_privacy(1.0, 1e-5);
    Tensor<double> data({10}, 1.0);
    auto noisy_data = dp->add_gaussian_noise(data, 1.0);
    std::cout << "Added Gaussian noise to data" << std::endl;

    // 同态加密
    auto he = FederatedLearningFactory<double>::create_homomorphic_encryption(2048);
    auto encrypted = he->encrypt(data);
    std::cout << "Encrypted data with homomorphic encryption" << std::endl;

    // 秘密共享
    auto ss = FederatedLearningFactory<double>::create_secret_sharing(5, 3);
    auto shares = ss->share_secret(data);
    std::cout << "Created " << shares.size() << " secret shares" << std::endl;

    // 重构秘密
    auto reconstructed = ss->reconstruct_secret(shares);
    std::cout << "Reconstructed secret from shares" << std::endl;
}

void example_compression_techniques() {
    std::cout << "\n=== Example 7: Compression Techniques ===" << std::endl;

    Tensor<double> gradient({100});
    for (size_t i = 0; i < gradient.size(); ++i) {
        gradient[i] = static_cast<double>(i) / 100.0;
    }

    // Top-K稀疏化
    auto topk = FederatedLearningFactory<double>::create_topk_sparsification(0.1);
    auto sparse_grad = topk->compress(gradient);
    std::cout << "Top-K Sparsification - Compression Ratio: "
              << topk->compression_ratio() << std::endl;

    // 量化
    auto quantizer = FederatedLearningFactory<double>::create_quantization(8);
    auto quantized_grad = quantizer->compress(gradient);
    std::cout << "Quantization - Compression Ratio: "
              << quantizer->compression_ratio() << std::endl;

    // QSGD
    auto qsgd = FederatedLearningFactory<double>::create_qsgd(256);
    auto qsgd_grad = qsgd->compress(gradient);
    std::cout << "QSGD - Compression Ratio: "
              << qsgd->compression_ratio() << std::endl;
}

void example_byzantine_robust() {
    std::cout << "\n=== Example 8: Byzantine-Robust Aggregation ===" << std::endl;

    // 创建一些模拟的客户端更新
    std::vector<ClientUpdate<double>> updates;

    for (int i = 0; i < 10; ++i) {
        ClientUpdate<double> update;
        update.client_id = i;
        update.num_samples = 100;
        update.parameters.weights["w"] = Tensor<double>({5}, 1.0);
        update.loss = 0.5;
        updates.push_back(update);
    }

    // Krum
    auto krum = FederatedLearningFactory<double>::create_krum(2);
    auto krum_result = krum->aggregate(updates);
    std::cout << "Krum aggregation completed" << std::endl;

    // Multi-Krum
    auto multikrum = FederatedLearningFactory<double>::create_multikrum(2, 5);
    auto multikrum_result = multikrum->aggregate(updates);
    std::cout << "Multi-Krum aggregation completed" << std::endl;

    // Trimmed Mean
    auto trimmed_mean = FederatedLearningFactory<double>::create_trimmed_mean(0.1);
    auto trimmed_result = trimmed_mean->aggregate(updates);
    std::cout << "Trimmed Mean aggregation completed" << std::endl;

    // Median
    auto median = FederatedLearningFactory<double>::create_median_aggregation();
    auto median_result = median->aggregate(updates);
    std::cout << "Median aggregation completed" << std::endl;
}

int main() {
    std::cout << "==================================================" << std::endl;
    std::cout << "  HaLa Federated Learning Examples" << std::endl;
    std::cout << "==================================================" << std::endl;

    try {
        example_basic_federated_learning();
        example_differential_privacy();
        example_communication_optimization();
        example_fedprox();
        example_secure_aggregation();
        example_privacy_mechanisms();
        example_compression_techniques();
        example_byzantine_robust();

        std::cout << "\n==================================================" << std::endl;
        std::cout << "  All examples completed successfully!" << std::endl;
        std::cout << "==================================================" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
