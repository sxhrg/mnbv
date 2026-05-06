#include "anomaly_detection.hpp"
#include <iostream>
#include <vector>
#include <random>

using namespace hala::anomaly;

// 生成测试数据
std::vector<std::vector<double>> generate_normal_data(size_t n_samples, size_t n_features) {
    std::vector<std::vector<double>> data;
    std::mt19937 rng(42);
    std::normal_distribution<double> dist(0.0, 1.0);

    for (size_t i = 0; i < n_samples; ++i) {
        std::vector<double> sample;
        for (size_t j = 0; j < n_features; ++j) {
            sample.push_back(dist(rng));
        }
        data.push_back(sample);
    }

    return data;
}

std::vector<std::vector<double>> inject_anomalies(std::vector<std::vector<double>> data,
                                                   size_t n_anomalies) {
    std::mt19937 rng(123);
    std::uniform_int_distribution<size_t> idx_dist(0, data.size() - 1);
    std::uniform_real_distribution<double> anomaly_dist(5.0, 10.0);

    for (size_t i = 0; i < n_anomalies; ++i) {
        size_t idx = idx_dist(rng);
        for (auto& val : data[idx]) {
            val += anomaly_dist(rng);
        }
    }

    return data;
}

void test_statistical_detectors() {
    std::cout << "=== Testing Statistical Detectors ===\n\n";

    // 生成测试数据
    auto data = generate_normal_data(100, 3);
    data = inject_anomalies(data, 5);

    // Z-Score检测
    std::cout << "1. Z-Score Detector:\n";
    ZScoreDetector z_detector(3.0);
    auto z_result = z_detector.detect(data);
    std::cout << "   Detected " << z_result.anomaly_indices.size() << " anomalies\n";
    std::cout << "   Anomaly indices: ";
    for (size_t idx : z_result.anomaly_indices) {
        std::cout << idx << " ";
    }
    std::cout << "\n\n";

    // IQR检测
    std::cout << "2. IQR Detector:\n";
    IQRDetector iqr_detector(1.5);
    auto iqr_result = iqr_detector.detect(data);
    std::cout << "   Detected " << iqr_result.anomaly_indices.size() << " anomalies\n\n";

    // Grubbs检验
    std::cout << "3. Grubbs Test:\n";
    GrubbsDetector grubbs_detector(0.05);
    auto grubbs_result = grubbs_detector.detect(data);
    std::cout << "   Detected " << grubbs_result.anomaly_indices.size() << " anomalies\n\n";

    // Dixon检验
    std::cout << "4. Dixon Test:\n";
    DixonDetector dixon_detector(0.05);
    auto dixon_result = dixon_detector.detect(data);
    std::cout << "   Detected " << dixon_result.anomaly_indices.size() << " anomalies\n\n";

    // Mahalanobis距离
    std::cout << "5. Mahalanobis Distance Detector:\n";
    MahalanobisDetector maha_detector(3.0);
    maha_detector.fit(data);
    auto maha_result = maha_detector.detect(data);
    std::cout << "   Detected " << maha_result.anomaly_indices.size() << " anomalies\n\n";
}

void test_ml_detectors() {
    std::cout << "=== Testing Machine Learning Detectors ===\n\n";

    auto data = generate_normal_data(200, 5);
    data = inject_anomalies(data, 10);

    // Isolation Forest
    std::cout << "1. Isolation Forest:\n";
    IsolationForest iso_forest(100, 256, 10);
    iso_forest.set_contamination(0.05);
    auto iso_result = iso_forest.detect(data);
    std::cout << "   Detected " << iso_result.anomaly_indices.size() << " anomalies\n";
    std::cout << "   Threshold: " << iso_result.threshold << "\n\n";

    // One-Class SVM
    std::cout << "2. One-Class SVM:\n";
    OneClassSVM ocsvm(0.1, 0.1, 100);
    ocsvm.set_contamination(0.05);
    auto svm_result = ocsvm.detect(data);
    std::cout << "   Detected " << svm_result.anomaly_indices.size() << " anomalies\n\n";

    // LOF
    std::cout << "3. Local Outlier Factor (LOF):\n";
    LOFDetector lof_detector(20);
    lof_detector.set_contamination(0.05);
    auto lof_result = lof_detector.detect(data);
    std::cout << "   Detected " << lof_result.anomaly_indices.size() << " anomalies\n\n";

    // DBSCAN
    std::cout << "4. DBSCAN:\n";
    DBSCANDetector dbscan_detector(0.5, 5);
    auto dbscan_result = dbscan_detector.detect(data);
    std::cout << "   Detected " << dbscan_result.anomaly_indices.size() << " anomalies\n\n";

    // K-Means
    std::cout << "5. K-Means Anomaly Detection:\n";
    KMeansAnomalyDetector kmeans_detector(8, 100);
    kmeans_detector.set_contamination(0.05);
    auto kmeans_result = kmeans_detector.detect(data);
    std::cout << "   Detected " << kmeans_result.anomaly_indices.size() << " anomalies\n\n";
}

void test_deep_learning_detectors() {
    std::cout << "=== Testing Deep Learning Detectors ===\n\n";

    auto data = generate_normal_data(150, 4);
    data = inject_anomalies(data, 8);

    // Autoencoder
    std::cout << "1. Autoencoder:\n";
    AutoencoderDetector ae_detector(10, 50, 0.01);
    ae_detector.set_contamination(0.05);
    ae_detector.fit(data);
    auto ae_result = ae_detector.detect(data);
    std::cout << "   Detected " << ae_result.anomaly_indices.size() << " anomalies\n";
    std::cout << "   Threshold: " << ae_result.threshold << "\n\n";

    // VAE
    std::cout << "2. Variational Autoencoder (VAE):\n";
    VAEDetector vae_detector(10, 50, 0.01);
    vae_detector.set_contamination(0.05);
    vae_detector.fit(data);
    auto vae_result = vae_detector.detect(data);
    std::cout << "   Detected " << vae_result.anomaly_indices.size() << " anomalies\n\n";

    // GAN
    std::cout << "3. GAN Anomaly Detection:\n";
    GANDetector gan_detector(10, 50, 0.001);
    gan_detector.set_contamination(0.05);
    gan_detector.fit(data);
    auto gan_result = gan_detector.detect(data);
    std::cout << "   Detected " << gan_result.anomaly_indices.size() << " anomalies\n\n";

    // LSTM
    std::cout << "4. LSTM Detector:\n";
    LSTMDetector lstm_detector(20, 10, 50);
    lstm_detector.set_contamination(0.05);
    lstm_detector.fit(data);
    auto lstm_result = lstm_detector.detect(data);
    std::cout << "   Detected " << lstm_result.anomaly_indices.size() << " anomalies\n\n";

    // Transformer
    std::cout << "5. Transformer Detector:\n";
    TransformerDetector transformer_detector(32, 4, 10);
    transformer_detector.set_contamination(0.05);
    transformer_detector.fit(data);
    auto transformer_result = transformer_detector.detect(data);
    std::cout << "   Detected " << transformer_result.anomaly_indices.size() << " anomalies\n\n";
}

void test_timeseries_detectors() {
    std::cout << "=== Testing Time Series Detectors ===\n\n";

    // 生成时间序列数据
    std::vector<double> ts_data;
    std::mt19937 rng(42);
    std::normal_distribution<double> noise(0.0, 0.1);

    for (size_t i = 0; i < 200; ++i) {
        double trend = 0.05 * i;
        double seasonal = 2.0 * std::sin(2.0 * M_PI * i / 24.0);
        double value = trend + seasonal + noise(rng);
        ts_data.push_back(value);
    }

    // 注入异常
    ts_data[50] += 5.0;
    ts_data[100] += -4.0;
    ts_data[150] += 6.0;

    // 时间序列异常检测
    std::cout << "1. Time Series Anomaly Detector:\n";
    TimeSeriesAnomalyDetector ts_detector(24, 3.0);
    auto ts_result = ts_detector.detect(ts_data);
    std::cout << "   Detected " << ts_result.anomaly_indices.size() << " anomalies\n";
    std::cout << "   Anomaly indices: ";
    for (size_t idx : ts_result.anomaly_indices) {
        std::cout << idx << " ";
    }
    std::cout << "\n\n";

    // 变点检测
    std::cout << "2. Changepoint Detection:\n";
    ChangepointDetector cp_detector(2.0, 10);
    auto changepoints = cp_detector.detect(ts_data);
    std::cout << "   Detected " << changepoints.size() << " changepoints\n";
    std::cout << "   Changepoint indices: ";
    for (size_t idx : changepoints) {
        std::cout << idx << " ";
    }
    std::cout << "\n\n";

    // 周期异常检测
    std::cout << "3. Periodic Anomaly Detector:\n";
    PeriodicAnomalyDetector periodic_detector(24, 3.0);
    auto periodic_result = periodic_detector.detect(ts_data);
    std::cout << "   Detected " << periodic_result.anomaly_indices.size() << " anomalies\n\n";
}

void test_applications() {
    std::cout << "=== Testing Application Scenarios ===\n\n";

    // 网络入侵检测
    std::cout << "1. Network Intrusion Detection:\n";
    applications::NetworkIntrusionDetector nid;

    std::vector<applications::NetworkIntrusionDetector::NetworkPacket> packets;
    std::mt19937 rng(42);
    std::uniform_real_distribution<double> duration_dist(0.0, 1.0);
    std::uniform_int_distribution<size_t> bytes_dist(0, 10000);

    for (size_t i = 0; i < 100; ++i) {
        applications::NetworkIntrusionDetector::NetworkPacket packet;
        packet.duration = duration_dist(rng);
        packet.protocol_type = i % 3;
        packet.service = i % 10;
        packet.flag = 0;
        packet.src_bytes = bytes_dist(rng);
        packet.dst_bytes = bytes_dist(rng);
        packet.land = false;
        packet.wrong_fragment = 0;
        packet.urgent = 0;
        packets.push_back(packet);
    }

    // 注入异常流量
    packets[50].src_bytes = 100000;
    packets[75].wrong_fragment = 100;

    nid.train(packets);
    auto nid_result = nid.detect_intrusion(packets);
    std::cout << "   Detected " << nid_result.anomaly_indices.size() << " intrusions\n\n";

    // 设备故障检测
    std::cout << "2. Equipment Failure Detection:\n";
    applications::EquipmentFailureDetector efd;

    std::vector<applications::EquipmentFailureDetector::SensorReading> readings;
    std::normal_distribution<double> temp_dist(50.0, 5.0);
    std::normal_distribution<double> vib_dist(1.0, 0.2);

    for (size_t i = 0; i < 100; ++i) {
        applications::EquipmentFailureDetector::SensorReading reading;
        reading.timestamp = static_cast<double>(i);
        reading.temperature = temp_dist(rng);
        reading.vibration = vib_dist(rng);
        reading.pressure = 50.0;
        reading.rotation_speed = 1500.0;
        reading.power_consumption = 500.0;
        reading.noise_level = 60.0;
        readings.push_back(reading);
    }

    // 注入故障
    readings[60].temperature = 95.0;
    readings[60].vibration = 8.0;

    efd.train(readings);
    auto efd_result = efd.detect_failures(readings);
    auto warnings = efd.get_warnings(readings, efd_result);
    std::cout << "   Detected " << warnings.size() << " potential failures\n";
    for (const auto& warning : warnings) {
        std::cout << "   - Warning at index " << warning.reading_index
                  << ", severity: " << warning.severity << "\n";
    }
    std::cout << "\n";
}

void test_ensemble_detector() {
    std::cout << "=== Testing Ensemble Detector ===\n\n";

    auto data = generate_normal_data(150, 4);
    data = inject_anomalies(data, 8);

    EnsembleAnomalyDetector ensemble;
    ensemble.add_detector(std::make_unique<ZScoreDetector>(3.0), 1.0);
    ensemble.add_detector(std::make_unique<IQRDetector>(1.5), 1.0);
    ensemble.add_detector(std::make_unique<IsolationForest>(50, 128, 8), 2.0);
    ensemble.set_contamination(0.05);

    ensemble.fit(data);
    auto ensemble_result = ensemble.detect(data);

    std::cout << "Ensemble Detector Results:\n";
    std::cout << "  Detected " << ensemble_result.anomaly_indices.size() << " anomalies\n";
    std::cout << "  Threshold: " << ensemble_result.threshold << "\n\n";
}

void test_pipeline() {
    std::cout << "=== Testing Anomaly Detection Pipeline ===\n\n";

    auto data = generate_normal_data(200, 5);
    data = inject_anomalies(data, 10);

    AnomalyDetectionPipeline::PipelineConfig config;
    config.normalize = true;
    config.use_ensemble = true;
    config.detector_types = {
        AnomalyDetectorFactory::DetectorType::ISOLATION_FOREST,
        AnomalyDetectorFactory::DetectorType::LOF,
        AnomalyDetectorFactory::DetectorType::KMEANS
    };

    AnomalyDetectionPipeline pipeline(config);
    pipeline.train(data);
    auto result = pipeline.detect(data);

    std::cout << "Pipeline Results:\n";
    std::cout << "  Detected " << result.anomaly_indices.size() << " anomalies\n";
    std::cout << "  Method: " << result.method << "\n\n";
}

int main() {
    std::cout << "HaLa Anomaly Detection Module - Comprehensive Test\n";
    std::cout << "==================================================\n\n";

    try {
        test_statistical_detectors();
        test_ml_detectors();
        test_deep_learning_detectors();
        test_timeseries_detectors();
        test_applications();
        test_ensemble_detector();
        test_pipeline();

        std::cout << "All tests completed successfully!\n";

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
