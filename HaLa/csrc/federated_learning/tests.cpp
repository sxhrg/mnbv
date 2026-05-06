#include "federated_learning.h"
#include <iostream>
#include <vector>
#include <cassert>
#include <cmath>

using namespace hala::federated;

// 简单的测试框架
#define TEST_ASSERT(condition, message) \
    if (!(condition)) { \
        std::cerr << "Test failed: " << message << std::endl; \
        return false; \
    }

#define RUN_TEST(test_func) \
    std::cout << "Running " << #test_func << "..." << std::endl; \
    if (test_func()) { \
        std::cout << "  PASSED" << std::endl; \
        passed++; \
    } else { \
        std::cout << "  FAILED" << std::endl; \
        failed++; \
    }


// 测试张量操作
bool test_tensor_operations() {
    Tensor<double> t1({3}, 1.0);
    Tensor<double> t2({3}, 2.0);

    auto t3 = t1 + t2;
    TEST_ASSERT(std::abs(t3[0] - 3.0) < 1e-6, "Tensor addition failed");

    auto t4 = t2 - t1;
    TEST_ASSERT(std::abs(t4[0] - 1.0) < 1e-6, "Tensor subtraction failed");

    auto t5 = t1 * 3.0;
    TEST_ASSERT(std::abs(t5[0] - 3.0) < 1e-6, "Tensor scalar multiplication failed");

    double norm = t1.norm();
    TEST_ASSERT(std::abs(norm - std::sqrt(3.0)) < 1e-6, "Tensor norm failed");

    return true;
}

// 测试FedAvg算法
bool test_fedavg() {
    FederatedConfig config;
    config.num_clients = 3;
    config.num_rounds = 1;

    auto fedavg = FederatedLearningFactory<double>::create_fedavg(config);

    // 创建模拟更新
    std::vector<ClientUpdate<double>> updates;
    for (int i = 0; i < 3; ++i) {
        ClientUpdate<double> update;
        update.client_id = i;
        update.num_samples = 100;
        update.parameters.weights["w"] = Tensor<double>({2}, static_cast<double>(i + 1));
        updates.push_back(update);
    }

    auto result = fedavg->aggregate(updates);

    // 平均值应该是 (1 + 2 + 3) / 3 = 2
    TEST_ASSERT(std::abs(result.weights["w"][0] - 2.0) < 1e-6, "FedAvg aggregation failed");

    return true;
}

// 测试差分隐私
bool test_differential_privacy() {
    auto dp = FederatedLearningFactory<double>::create_differential_privacy(1.0, 1e-5);

    Tensor<double> data({10}, 1.0);
    auto noisy_data = dp->add_gaussian_noise(data, 1.0);

    // 验证噪声已添加
    bool noise_added = false;
    for (size_t i = 0; i < data.size(); ++i) {
        if (std::abs(noisy_data[i] - data[i]) > 1e-6) {
            noise_added = true;
            break;
        }
    }

    TEST_ASSERT(noise_added, "Gaussian noise not added");

    // 测试梯度裁剪
    Tensor<double> gradient({2});
    gradient[0] = 3.0;
    gradient[1] = 4.0;  // 范数为5

    auto clipped = dp->clip_gradient(gradient, 2.0);
    double clipped_norm = clipped.norm();

    TEST_ASSERT(std::abs(clipped_norm - 2.0) < 1e-6, "Gradient clipping failed");

    return true;
}

// 测试秘密共享
bool test_secret_sharing() {
    auto ss = FederatedLearningFactory<double>::create_secret_sharing(5, 3);

    Tensor<double> secret({3});
    secret[0] = 1.0;
    secret[1] = 2.0;
    secret[2] = 3.0;

    auto shares = ss->share_secret(secret);
    TEST_ASSERT(shares.size() == 5, "Secret sharing failed to create shares");

    auto reconstructed = ss->reconstruct_secret(shares);
    TEST_ASSERT(reconstructed.size() == secret.size(), "Secret reconstruction size mismatch");

    return true;
}

// 测试通信压缩
bool test_compression() {
    // Top-K稀疏化
    auto topk = FederatedLearningFactory<double>::create_topk_sparsification(0.1);

    Tensor<double> gradient({100});
    for (size_t i = 0; i < gradient.size(); ++i) {
        gradient[i] = static_cast<double>(i) / 100.0;
    }

    auto compressed = topk->compress(gradient);
    TEST_ASSERT(compressed.size() == gradient.size(), "Compression size mismatch");

    double ratio = topk->compression_ratio();
    TEST_ASSERT(ratio > 0 && ratio <= 1.0, "Invalid compression ratio");

    // 量化
    auto quantizer = FederatedLearningFactory<double>::create_quantization(8);
    auto quantized = quantizer->compress(gradient);
    TEST_ASSERT(quantized.size() == gradient.size(), "Quantization size mismatch");

    return true;
}

// 测试拜占庭鲁棒聚合
bool test_byzantine_robust() {
    // 创建模拟更新
    std::vector<ClientUpdate<double>> updates;

    // 正常更新
    for (int i = 0; i < 8; ++i) {
        ClientUpdate<double> update;
        update.client_id = i;
        update.num_samples = 100;
        update.parameters.weights["w"] = Tensor<double>({3}, 1.0);
        updates.push_back(update);
    }

    // 恶意更新
    for (int i = 8; i < 10; ++i) {
        ClientUpdate<double> update;
        update.client_id = i;
        update.num_samples = 100;
        update.parameters.weights["w"] = Tensor<double>({3}, 100.0);
        updates.push_back(update);
    }

    // Krum
    auto krum = FederatedLearningFactory<double>::create_krum(2);
    auto krum_result = krum->aggregate(updates);
    TEST_ASSERT(!krum_result.weights.empty(), "Krum aggregation failed");

    // Trimmed Mean
    auto trimmed = FederatedLearningFactory<double>::create_trimmed_mean(0.2);
    auto trimmed_result = trimmed->aggregate(updates);
    TEST_ASSERT(!trimmed_result.weights.empty(), "Trimmed mean aggregation failed");

    return true;
}

// 测试异常检测
bool test_anomaly_detection() {
    auto detector = FederatedLearningFactory<double>::create_anomaly_detection(3.0);

    std::vector<ClientUpdate<double>> updates;

    // 正常更新
    for (int i = 0; i < 9; ++i) {
        ClientUpdate<double> update;
        update.client_id = i;
        update.num_samples = 100;
        update.parameters.weights["w"] = Tensor<double>({3}, 1.0);
        update.loss = 0.5;
        updates.push_back(update);
    }

    // 异常更新
    ClientUpdate<double> anomaly;
    anomaly.client_id = 9;
    anomaly.num_samples = 100;
    anomaly.parameters.weights["w"] = Tensor<double>({3}, 100.0);
    anomaly.loss = 10.0;
    updates.push_back(anomaly);

    auto anomalies = detector->detect_anomalies(updates);
    TEST_ASSERT(anomalies.size() == 10, "Anomaly detection size mismatch");
    TEST_ASSERT(anomalies[9] == true, "Failed to detect anomaly");

    return true;
}

// 测试客户端选择
bool test_client_selection() {
    auto selector = FederatedLearningFactory<double>::create_client_selection(0.5);

    auto selected = selector->random_selection(10);
    TEST_ASSERT(selected.size() > 0 && selected.size() <= 10, "Client selection failed");

    std::vector<int> data_sizes = {100, 200, 300, 400, 500, 600, 700, 800, 900, 1000};
    auto data_based = selector->data_based_selection(data_sizes, 5);
    TEST_ASSERT(data_based.size() == 5, "Data-based selection failed");

    return true;
}

// 测试FedProx
bool test_fedprox() {
    FederatedConfig config;
    config.num_clients = 3;

    auto fedprox = FederatedLearningFactory<double>::create_fedprox(config, 0.01);

    std::vector<ClientUpdate<double>> updates;
    for (int i = 0; i < 3; ++i) {
        ClientUpdate<double> update;
        update.client_id = i;
        update.num_samples = 100;
        update.parameters.weights["w"] = Tensor<double>({2}, static_cast<double>(i + 1));
        updates.push_back(update);
    }

    auto result = fedprox->aggregate(updates);
    TEST_ASSERT(!result.weights.empty(), "FedProx aggregation failed");

    return true;
}

// 测试SCAFFOLD
bool test_scaffold() {
    FederatedConfig config;
    config.num_clients = 3;
    config.local_epochs = 5;
    config.learning_rate = 0.01;

    auto scaffold = FederatedLearningFactory<double>::create_scaffold(config);

    ModelParameters<double> initial_model;
    initial_model.weights["w"] = Tensor<double>({2}, 0.0);
    scaffold->initialize(initial_model);

    auto control = scaffold->get_global_control();
    TEST_ASSERT(!control.empty(), "SCAFFOLD initialization failed");

    return true;
}

int main() {
    std::cout << "==================================================" << std::endl;
    std::cout << "  HaLa Federated Learning Tests" << std::endl;
    std::cout << "==================================================" << std::endl;

    int passed = 0;
    int failed = 0;

    RUN_TEST(test_tensor_operations);
    RUN_TEST(test_fedavg);
    RUN_TEST(test_differential_privacy);
    RUN_TEST(test_secret_sharing);
    RUN_TEST(test_compression);
    RUN_TEST(test_byzantine_robust);
    RUN_TEST(test_anomaly_detection);
    RUN_TEST(test_client_selection);
    RUN_TEST(test_fedprox);
    RUN_TEST(test_scaffold);

    std::cout << "\n==================================================" << std::endl;
    std::cout << "  Test Results: " << passed << " passed, " << failed << " failed" << std::endl;
    std::cout << "==================================================" << std::endl;

    return (failed == 0) ? 0 : 1;
}
