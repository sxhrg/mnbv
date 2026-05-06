#pragma once

#include "anomaly_detection.hpp"
#include <iostream>
#include <iomanip>

namespace hala {
namespace anomaly {
namespace examples {

// 示例1: 使用统计方法检测异常
void example_statistical_detection() {
    std::cout << "=== Example 1: Statistical Anomaly Detection ===\n\n";

    // 生成测试数据（包含异常值）
    std::vector<double> data = {
        10.2, 10.5, 10.1, 10.3, 10.4, 10.2, 10.6, 10.3,
        25.0,  // 异常值
        10.4, 10.2, 10.5, 10.3, 10.1,
        -5.0,  // 异常值
        10.4, 10.3, 10.2
    };

    // Z-Score检测
    std::cout << "1. Z-Score Detection:\n";
    ZScoreDetector z_detector(3.0);
    auto z_result = z_detector.detect(data);
    std::cout << "   Anomalies found: " << z_result.anomaly_indices.size() << "\n";
    std::cout << "   Anomaly indices: ";
    for (size_t idx : z_result.anomaly_indices) {
        std::cout << idx << " (value: " << data[idx] << ") ";
    }
    std::cout << "\n\n";

    // IQR检测
    std::cout << "2. IQR Detection:\n";
    IQRDetector iqr_detector(1.5);
    auto iqr_result = iqr_detector.detect(data);
    std::cout << "   Anomalies found: " << iqr_result.anomaly_indices.size() << "\n";
    std::cout << "   Anomaly indices: ";
    for (size_t idx : iqr_result.anomaly_indices) {
        std::cout << idx << " (value: " << data[idx] << ") ";
    }
    std::cout << "\n\n";

    // Dixon检验
    std::cout << "3. Dixon Test:\n";
    DixonDetector dixon_detector(0.05);
    auto dixon_result = dixon_detector.detect(data);
    std::cout << "   Anomalies found: " << dixon_result.anomaly_indices.size() << "\n";
    std::cout << "   Anomaly indices: ";
    for (size_t idx : dixon_result.anomaly_indices) {
        std::cout << idx << " (value: " << data[idx] << ") ";
    }
    std::cout << "\n\n";
}

// 示例2: 使用机器学习方法检测异常
void example_ml_detection() {
    std::cout << "=== Example 2: Machine Learning Anomaly Detection ===\n\n";

    // 生成2D测试数据
    std::vector<std::vector<double>> data;

    // 正常数据（聚集在原点附近）
    for (int i = 0; i < 100; ++i) {
        double x = (rand() % 100) / 100.0 - 0.5;
        double y = (rand() % 100) / 100.0 - 0.5;
        data.push_back({x, y});
    }

    // 添加异常点
    data.push_back({5.0, 5.0});
    data.push_back({-4.0, 4.0});
    data.push_back({3.0, -3.0});

    // Isolation Forest
    std::cout << "1. Isolation Forest:\n";
    IsolationForest iforest(100, 50, 10);
    iforest.set_contamination(0.05);
    auto if_result = iforest.detect(data);
    std::cout << "   Anomalies found: " << if_result.anomaly_indices.size() << "\n";
    std::cout << "   Top 5 anomaly scores:\n";
    std::vector<std::pair<size_t, double>> scored_indices;
    for (size_t i = 0; i < if_result.scores.size(); ++i) {
        scored_indices.push_back({i, if_result.scores[i]});
    }
    std::sort(scored_indices.begin(), scored_indices.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });
    for (size_t i = 0; i < std::min(size_t(5), scored_indices.size()); ++i) {
        size_t idx = scored_indices[i].first;
        std::cout << "     Index " << idx << ": score=" << scored_indices[i].second
                  << " (" << data[idx][0] << ", " << data[idx][1] << ")\n";
    }
    std::cout << "\n";

    // LOF
    std::cout << "2. Local Outlier Factor (LOF):\n";
    LOFDetector lof(20);
    lof.set_contamination(0.05);
    auto lof_result = lof.detect(data);
    std::cout << "   Anomalies found: " << lof_result.anomaly_indices.size() << "\n";
    std::cout << "\n";

    // DBSCAN
    std::cout << "3. DBSCAN:\n";
    DBSCANDetector dbscan(0.5, 5);
    auto dbscan_result = dbscan.detect(data);
    std::cout << "   Anomalies found: " << dbscan_result.anomaly_indices.size() << "\n";
    std::cout << "\n";

    // One-Class SVM
    std::cout << "4. One-Class SVM:\n";
    OneClassSVM ocsvm(0.1, 0.1, 100);
    ocsvm.set_contamination(0.05);
    auto svm_result = ocsvm.detect(data);
    std::cout << "   Anomalies found: " << svm_result.anomaly_indices.size() << "\n";
    std::cout << "\n";
}

// 示例3: 使用深度学习方法检测异常
void example_deep_learning_detection() {
    std::cout << "=== Example 3: Deep Learning Anomaly Detection ===\n\n";

    // 生成测试数据
    std::vector<std::vector<double>> data;
    for (int i = 0; i < 100; ++i) {
        std::vector<double> sample(10);
        for (int j = 0; j < 10; ++j) {
            sample[j] = (rand() % 100) / 100.0;
        }
        data.push_back(sample);
    }

    // 添加异常样本
    for (int i = 0; i < 5; ++i) {
        std::vector<double> anomaly(10, 5.0);
        data.push_back(anomaly);
    }

    // Autoencoder
    std::cout << "1. Autoencoder:\n";
    AutoencoderDetector autoencoder(5, 50, 0.01);
    autoencoder.set_contamination(0.1);
    auto ae_result = autoencoder.detect(data);
    std::cout << "   Anomalies found: " << ae_result.anomaly_indices.size() << "\n";
    std::cout << "   Threshold: " << ae_result.threshold << "\n\n";

    // VAE
    std::cout << "2. Variational Autoencoder (VAE):\n";
    VAEDetector vae(5, 50, 0.01);
    vae.set_contamination(0.1);
    auto vae_result = vae.detect(data);
    std::cout << "   Anomalies found: " << vae_result.anomaly_indices.size() << "\n";
    std::cout << "   Threshold: " << vae_result.threshold << "\n\n";

    // GAN
    std::cout << "3. GAN Anomaly Detection:\n";
    GANDetector gan(10, 50, 0.001);
    gan.set_contamination(0.1);
    auto gan_result = gan.detect(data);
    std::cout << "   Anomalies found: " << gan_result.anomaly_indices.size() << "\n";
    std::cout << "   Threshold: " << gan_result.threshold << "\n\n";
}

// 示例4: 时间序列异常检测
void example_timeseries_detection() {
    std::cout << "=== Example 4: Time Series Anomaly Detection ===\n\n";

    // 生成时间序列数据（带季节性和趋势）
    std::vector<double> timeseries;
    for (int i = 0; i < 200; ++i) {
        double trend = 0.1 * i;
        double seasonal = 10.0 * std::sin(2.0 * M_PI * i / 24.0);
        double noise = (rand() % 100) / 100.0 - 0.5;
        timeseries.push_back(trend + seasonal + noise);
    }

    // 添加异常点
    timeseries[50] += 20.0;
    timeseries[100] -= 15.0;
    timeseries[150] += 25.0;

    // 综合时间序列检测
    std::cout << "1. Time Series Anomaly Detection:\n";
    TimeSeriesAnomalyDetector ts_detector(24, 3.0);
    auto ts_result = ts_detector.detect(timeseries);
    std::cout << "   Anomalies found: " << ts_result.anomaly_indices.size() << "\n";
    std::cout << "   Anomaly indices: ";
    for (size_t idx : ts_result.anomaly_indices) {
        std::cout << idx << " ";
    }
    std::cout << "\n\n";

    // 变点检测
    std::cout << "2. Changepoint Detection:\n";
    ChangepointDetector cp_detector(2.0, 10);
    auto changepoints = cp_detector.detect(timeseries);
    std::cout << "   Changepoints found: " << changepoints.size() << "\n";
    std::cout << "   Changepoint indices: ";
    for (size_t idx : changepoints) {
        std::cout << idx << " ";
    }
    std::cout << "\n\n";

    // 趋势异常检测
    std::cout << "3. Trend Anomaly Detection:\n";
    TrendAnomalyDetector trend_detector(20, 2.0);
    auto trend_result = trend_detector.detect(timeseries);
    std::cout << "   Anomalies found: " << trend_result.anomaly_indices.size() << "\n\n";

    // 周期异常检测
    std::cout << "4. Periodic Anomaly Detection:\n";
    PeriodicAnomalyDetector periodic_detector(24, 2.0);
    auto periodic_result = periodic_detector.detect(timeseries);
    std::cout << "   Anomalies found: " << periodic_result.anomaly_indices.size() << "\n\n";
}

// 示例5: 集成检测器
void example_ensemble_detection() {
    std::cout << "=== Example 5: Ensemble Anomaly Detection ===\n\n";

    // 生成测试数据
    std::vector<std::vector<double>> data;
    for (int i = 0; i < 100; ++i) {
        double x = (rand() % 100) / 100.0;
        double y = (rand() % 100) / 100.0;
        data.push_back({x, y});
    }
    data.push_back({5.0, 5.0});
    data.push_back({-4.0, 4.0});

    // 创建集成检测器
    EnsembleAnomalyDetector ensemble;
    ensemble.set_contamination(0.05);

    // 添加多个检测器
    auto iforest = std::make_unique<IsolationForest>(100, 50, 10);
    auto lof = std::make_unique<LOFDetector>(20);
    auto dbscan = std::make_unique<DBSCANDetector>(0.5, 5);

    ensemble.add_detector(std::move(iforest), 1.0);
    ensemble.add_detector(std::move(lof), 1.0);
    ensemble.add_detector(std::move(dbscan), 0.5);

    // 使用不同的投票策略
    std::cout << "1. Majority Voting:\n";
    ensemble.set_voting_strategy("majority");
    auto result1 = ensemble.detect(data);
    std::cout << "   Anomalies found: " << result1.anomaly_indices.size() << "\n\n";

    std::cout << "2. Weighted Average:\n";
    ensemble.set_voting_strategy("weighted_average");
    auto result2 = ensemble.detect(data);
    std::cout << "   Anomalies found: " << result2.anomaly_indices.size() << "\n\n";

    std::cout << "3. Max Score:\n";
    ensemble.set_voting_strategy("max");
    auto result3 = ensemble.detect(data);
    std::cout << "   Anomalies found: " << result3.anomaly_indices.size() << "\n\n";
}

// 示例6: 应用场景
void example_applications() {
    std::cout << "=== Example 6: Real-World Applications ===\n\n";

    // 网络入侵检测
    std::cout << "1. Network Intrusion Detection:\n";
    applications::NetworkIntrusionDetector nid;
    std::vector<applications::NetworkIntrusionDetector::NetworkPacket> packets;

    // 正常流量
    for (int i = 0; i < 100; ++i) {
        applications::NetworkIntrusionDetector::NetworkPacket packet;
        packet.duration = 0.1 + (rand() % 100) / 1000.0;
        packet.protocol_type = rand() % 3;
        packet.service = rand() % 10;
        packet.flag = 0;
        packet.src_bytes = 100 + rand() % 1000;
        packet.dst_bytes = 100 + rand() % 1000;
        packet.land = false;
        packet.wrong_fragment = 0;
        packet.urgent = 0;
        packets.push_back(packet);
    }

    // 异常流量
    applications::NetworkIntrusionDetector::NetworkPacket attack;
    attack.duration = 10.0;
    attack.src_bytes = 100000;
    attack.dst_bytes = 0;
    attack.land = true;
    attack.wrong_fragment = 100;
    packets.push_back(attack);

    nid.train(packets);
    auto intrusion_result = nid.detect_intrusion(packets);
    std::cout << "   Intrusions detected: " << intrusion_result.anomaly_indices.size() << "\n\n";

    // 欺诈检测
    std::cout << "2. Fraud Detection:\n";
    applications::FraudDetector fraud_detector;
    std::vector<applications::FraudDetector::Transaction> transactions;

    for (int i = 0; i < 100; ++i) {
        applications::FraudDetector::Transaction trans;
        trans.amount = 10.0 + (rand() % 1000) / 10.0;
        trans.time = i * 3600.0;
        trans.merchant_category = "retail";
        trans.distance_from_home = (rand() % 100) / 10.0;
        trans.distance_from_last_transaction = (rand() % 50) / 10.0;
        trans.num_transactions_last_hour = rand() % 5;
        trans.num_transactions_last_day = rand() % 20;
        trans.is_online = false;
        trans.is_foreign = false;
        transactions.push_back(trans);
    }

    // 可疑交易
    applications::FraudDetector::Transaction suspicious;
    suspicious.amount = 10000.0;
    suspicious.is_foreign = true;
    suspicious.distance_from_home = 5000.0;
    transactions.push_back(suspicious);

    fraud_detector.train(transactions);
    auto fraud_result = fraud_detector.detect_fraud(transactions);
    std::cout << "   Fraudulent transactions detected: " << fraud_result.anomaly_indices.size() << "\n\n";

    // 设备故障检测
    std::cout << "3. Equipment Failure Detection:\n";
    applications::EquipmentFailureDetector efd;
    std::vector<applications::EquipmentFailureDetector::SensorReading> readings;

    for (int i = 0; i < 100; ++i) {
        applications::EquipmentFailureDetector::SensorReading reading;
        reading.timestamp = i * 60.0;
        reading.temperature = 50.0 + (rand() % 100) / 10.0;
        reading.vibration = 1.0 + (rand() % 50) / 100.0;
        reading.pressure = 50.0 + (rand() % 100) / 10.0;
        reading.rotation_speed = 1500.0 + rand() % 100;
        reading.power_consumption = 500.0 + rand() % 100;
        reading.noise_level = 60.0 + rand() % 10;
        readings.push_back(reading);
    }

    // 故障状态
    applications::EquipmentFailureDetector::SensorReading failure;
    failure.temperature = 95.0;
    failure.vibration = 8.0;
    failure.pressure = 120.0;
    readings.push_back(failure);

    efd.train(readings);
    auto failure_result = efd.detect_failures(readings);
    auto warnings = efd.get_warnings(readings, failure_result);
    std::cout << "   Failure warnings: " << warnings.size() << "\n";
    for (const auto& warning : warnings) {
        std::cout << "     Severity: " << warning.severity
                  << ", Score: " << warning.anomaly_score << "\n";
    }
    std::cout << "\n";
}

// 运行所有示例
void run_all_examples() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════════════════╗\n";
    std::cout << "║     HaLa Anomaly Detection Module - Examples              ║\n";
    std::cout << "╚════════════════════════════════════════════════════════════╝\n";
    std::cout << "\n";

    example_statistical_detection();
    std::cout << "\n" << std::string(60, '=') << "\n\n";

    example_ml_detection();
    std::cout << "\n" << std::string(60, '=') << "\n\n";

    example_deep_learning_detection();
    std::cout << "\n" << std::string(60, '=') << "\n\n";

    example_timeseries_detection();
    std::cout << "\n" << std::string(60, '=') << "\n\n";

    example_ensemble_detection();
    std::cout << "\n" << std::string(60, '=') << "\n\n";

    example_applications();
    std::cout << "\n" << std::string(60, '=') << "\n\n";

    std::cout << "All examples completed successfully!\n\n";
}

} // namespace examples
} // namespace anomaly
} // namespace hala
