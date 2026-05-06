#pragma once

#include "anomaly_base.hpp"
#include "statistical_detectors.hpp"
#include "ml_detectors.hpp"
#include <map>
#include <fstream>
#include <sstream>

namespace hala {
namespace anomaly {
namespace applications {

// 网络入侵检测
class NetworkIntrusionDetector {
public:
    struct NetworkPacket {
        double duration;
        size_t protocol_type;
        size_t service;
        size_t flag;
        size_t src_bytes;
        size_t dst_bytes;
        bool land;
        size_t wrong_fragment;
        size_t urgent;
        // 更多特征...
    };

    NetworkIntrusionDetector() : detector_(100, 256, 10) {
        detector_.set_contamination(0.01); // 1%的异常率
    }

    void train(const std::vector<NetworkPacket>& normal_traffic) {
        auto features = extract_features(normal_traffic);
        detector_.fit(features);
    }

    AnomalyResult detect_intrusion(const std::vector<NetworkPacket>& traffic) {
        auto features = extract_features(traffic);
        return detector_.detect(features);
    }

    std::vector<NetworkPacket> get_intrusions(const std::vector<NetworkPacket>& traffic,
                                               const AnomalyResult& result) {
        std::vector<NetworkPacket> intrusions;
        for (size_t idx : result.anomaly_indices) {
            intrusions.push_back(traffic[idx]);
        }
        return intrusions;
    }

private:
    IsolationForest detector_;

    std::vector<std::vector<double>> extract_features(const std::vector<NetworkPacket>& packets) {
        std::vector<std::vector<double>> features;

        for (const auto& packet : packets) {
            std::vector<double> feature_vec = {
                packet.duration,
                static_cast<double>(packet.protocol_type),
                static_cast<double>(packet.service),
                static_cast<double>(packet.flag),
                static_cast<double>(packet.src_bytes),
                static_cast<double>(packet.dst_bytes),
                packet.land ? 1.0 : 0.0,
                static_cast<double>(packet.wrong_fragment),
                static_cast<double>(packet.urgent)
            };
            features.push_back(feature_vec);
        }

        return features;
    }
};

// 欺诈检测
class FraudDetector {
public:
    struct Transaction {
        double amount;
        double time;
        std::string merchant_category;
        double distance_from_home;
        double distance_from_last_transaction;
        size_t num_transactions_last_hour;
        size_t num_transactions_last_day;
        bool is_online;
        bool is_foreign;
    };

    FraudDetector() : detector_(20) {
        detector_.set_contamination(0.001); // 0.1%的欺诈率
    }

    void train(const std::vector<Transaction>& normal_transactions) {
        auto features = extract_features(normal_transactions);
        detector_.fit(features);
    }

    AnomalyResult detect_fraud(const std::vector<Transaction>& transactions) {
        auto features = extract_features(transactions);
        return detector_.detect(features);
    }

    std::vector<Transaction> get_fraudulent_transactions(
        const std::vector<Transaction>& transactions,
        const AnomalyResult& result) {

        std::vector<Transaction> frauds;
        for (size_t idx : result.anomaly_indices) {
            frauds.push_back(transactions[idx]);
        }
        return frauds;
    }

    double calculate_risk_score(const Transaction& transaction) {
        std::vector<Transaction> single_trans = {transaction};
        auto features = extract_features(single_trans);
        auto result = detector_.detect(features);
        return result.scores.empty() ? 0.0 : result.scores[0];
    }

private:
    LOFDetector detector_;

    std::vector<std::vector<double>> extract_features(const std::vector<Transaction>& transactions) {
        std::vector<std::vector<double>> features;

        for (const auto& trans : transactions) {
            std::vector<double> feature_vec = {
                std::log(trans.amount + 1.0),
                trans.time,
                static_cast<double>(std::hash<std::string>{}(trans.merchant_category) % 100),
                trans.distance_from_home,
                trans.distance_from_last_transaction,
                static_cast<double>(trans.num_transactions_last_hour),
                static_cast<double>(trans.num_transactions_last_day),
                trans.is_online ? 1.0 : 0.0,
                trans.is_foreign ? 1.0 : 0.0
            };
            features.push_back(feature_vec);
        }

        return features;
    }
};

// 设备故障检测
class EquipmentFailureDetector {
public:
    struct SensorReading {
        double timestamp;
        double temperature;
        double vibration;
        double pressure;
        double rotation_speed;
        double power_consumption;
        double noise_level;
    };

    EquipmentFailureDetector() : detector_(100, 256, 10) {
        detector_.set_contamination(0.05); // 5%的异常率
    }

    void train(const std::vector<SensorReading>& normal_readings) {
        auto features = extract_features(normal_readings);
        detector_.fit(features);
    }

    AnomalyResult detect_failures(const std::vector<SensorReading>& readings) {
        auto features = extract_features(readings);
        return detector_.detect(features);
    }

    struct FailureWarning {
        size_t reading_index;
        double timestamp;
        double anomaly_score;
        std::string severity;
        std::vector<std::string> abnormal_sensors;
    };

    std::vector<FailureWarning> get_warnings(const std::vector<SensorReading>& readings,
                                             const AnomalyResult& result) {
        std::vector<FailureWarning> warnings;

        for (size_t idx : result.anomaly_indices) {
            FailureWarning warning;
            warning.reading_index = idx;
            warning.timestamp = readings[idx].timestamp;
            warning.anomaly_score = result.scores[idx];

            // 确定严重程度
            if (warning.anomaly_score > 0.8) {
                warning.severity = "CRITICAL";
            } else if (warning.anomaly_score > 0.6) {
                warning.severity = "HIGH";
            } else if (warning.anomaly_score > 0.4) {
                warning.severity = "MEDIUM";
            } else {
                warning.severity = "LOW";
            }

            // 识别异常传感器
            warning.abnormal_sensors = identify_abnormal_sensors(readings[idx]);

            warnings.push_back(warning);
        }

        return warnings;
    }

private:
    IsolationForest detector_;

    std::vector<std::vector<double>> extract_features(const std::vector<SensorReading>& readings) {
        std::vector<std::vector<double>> features;

        for (const auto& reading : readings) {
            std::vector<double> feature_vec = {
                reading.temperature,
                reading.vibration,
                reading.pressure,
                reading.rotation_speed,
                reading.power_consumption,
                reading.noise_level
            };
            features.push_back(feature_vec);
        }

        return features;
    }

    std::vector<std::string> identify_abnormal_sensors(const SensorReading& reading) {
        std::vector<std::string> abnormal;

        // 简化的阈值检测
        if (reading.temperature > 80.0) abnormal.push_back("temperature");
        if (reading.vibration > 5.0) abnormal.push_back("vibration");
        if (reading.pressure > 100.0 || reading.pressure < 10.0) abnormal.push_back("pressure");
        if (reading.rotation_speed > 3000.0) abnormal.push_back("rotation_speed");
        if (reading.power_consumption > 1000.0) abnormal.push_back("power_consumption");
        if (reading.noise_level > 90.0) abnormal.push_back("noise_level");

        return abnormal;
    }
};

// 质量控制
class QualityControlDetector {
public:
    struct ProductMeasurement {
        double dimension1;
        double dimension2;
        double dimension3;
        double weight;
        double surface_roughness;
        double hardness;
        double color_deviation;
    };

    QualityControlDetector(double threshold = 3.0) : z_score_detector_(threshold) {}

    void set_specifications(const std::vector<ProductMeasurement>& reference_products) {
        auto features = extract_features(reference_products);

        // 计算规格范围
        size_t n_features = features[0].size();
        means_.resize(n_features);
        stds_.resize(n_features);

        for (size_t j = 0; j < n_features; ++j) {
            std::vector<double> feature_values;
            for (const auto& f : features) {
                feature_values.push_back(f[j]);
            }
            means_[j] = StatUtils::mean(feature_values);
            stds_[j] = StatUtils::std_dev(feature_values, means_[j]);
        }
    }

    AnomalyResult inspect_products(const std::vector<ProductMeasurement>& products) {
        auto features = extract_features(products);
        return z_score_detector_.detect(features);
    }

    struct DefectReport {
        size_t product_index;
        std::vector<std::string> defect_types;
        std::vector<double> deviation_scores;
        std::string quality_grade;
    };

    std::vector<DefectReport> generate_defect_reports(
        const std::vector<ProductMeasurement>& products,
        const AnomalyResult& result) {

        std::vector<DefectReport> reports;
        std::vector<std::string> feature_names = {
            "dimension1", "dimension2", "dimension3",
            "weight", "surface_roughness", "hardness", "color_deviation"
        };

        for (size_t idx : result.anomaly_indices) {
            DefectReport report;
            report.product_index = idx;

            auto features = extract_features({products[idx]})[0];

            for (size_t j = 0; j < features.size(); ++j) {
                double z_score = std::abs((features[j] - means_[j]) / (stds_[j] + 1e-10));
                if (z_score > 2.0) {
                    report.defect_types.push_back(feature_names[j]);
                    report.deviation_scores.push_back(z_score);
                }
            }

            // 质量等级
            double max_deviation = *std::max_element(report.deviation_scores.begin(),
                                                     report.deviation_scores.end());
            if (max_deviation > 4.0) {
                report.quality_grade = "REJECT";
            } else if (max_deviation > 3.0) {
                report.quality_grade = "REWORK";
            } else {
                report.quality_grade = "MARGINAL";
            }

            reports.push_back(report);
        }

        return reports;
    }

private:
    ZScoreDetector z_score_detector_;
    std::vector<double> means_;
    std::vector<double> stds_;

    std::vector<std::vector<double>> extract_features(
        const std::vector<ProductMeasurement>& products) {

        std::vector<std::vector<double>> features;

        for (const auto& product : products) {
            std::vector<double> feature_vec = {
                product.dimension1,
                product.dimension2,
                product.dimension3,
                product.weight,
                product.surface_roughness,
                product.hardness,
                product.color_deviation
            };
            features.push_back(feature_vec);
        }

        return features;
    }
};

// 日志异常检测
class LogAnomalyDetector {
public:
    struct LogEntry {
        double timestamp;
        std::string level;
        std::string source;
        std::string message;
        size_t response_time;
        size_t error_code;
    };

    LogAnomalyDetector() : detector_(0.5, 5) {
        detector_.set_contamination(0.02); // 2%的异常率
    }

    void train(const std::vector<LogEntry>& normal_logs) {
        auto features = extract_features(normal_logs);
        detector_.fit(features);
    }

    AnomalyResult detect_anomalies(const std::vector<LogEntry>& logs) {
        auto features = extract_features(logs);
        return detector_.detect(features);
    }

    struct AnomalousLog {
        LogEntry entry;
        double anomaly_score;
        std::string anomaly_type;
        std::string description;
    };

    std::vector<AnomalousLog> get_anomalous_logs(const std::vector<LogEntry>& logs,
                                                  const AnomalyResult& result) {
        std::vector<AnomalousLog> anomalies;

        for (size_t idx : result.anomaly_indices) {
            AnomalousLog anom;
            anom.entry = logs[idx];
            anom.anomaly_score = result.scores[idx];

            // 分类异常类型
            if (logs[idx].level == "ERROR" || logs[idx].level == "CRITICAL") {
                anom.anomaly_type = "ERROR_SPIKE";
                anom.description = "Unusual error occurrence";
            } else if (logs[idx].response_time > 5000) {
                anom.anomaly_type = "PERFORMANCE";
                anom.description = "Abnormal response time";
            } else if (logs[idx].error_code >= 500) {
                anom.anomaly_type = "SERVER_ERROR";
                anom.description = "Server error detected";
            } else {
                anom.anomaly_type = "PATTERN";
                anom.description = "Unusual log pattern";
            }

            anomalies.push_back(anom);
        }

        return anomalies;
    }

    std::map<std::string, size_t> get_anomaly_statistics(
        const std::vector<AnomalousLog>& anomalies) {

        std::map<std::string, size_t> stats;

        for (const auto& anom : anomalies) {
            stats[anom.anomaly_type]++;
        }

        return stats;
    }

private:
    DBSCANDetector detector_;

    std::vector<std::vector<double>> extract_features(const std::vector<LogEntry>& logs) {
        std::vector<std::vector<double>> features;

        // 构建词汇表
        std::map<std::string, size_t> level_map = {
            {"DEBUG", 0}, {"INFO", 1}, {"WARNING", 2}, {"ERROR", 3}, {"CRITICAL", 4}
        };

        for (const auto& log : logs) {
            std::vector<double> feature_vec = {
                log.timestamp,
                static_cast<double>(level_map[log.level]),
                static_cast<double>(std::hash<std::string>{}(log.source) % 100),
                static_cast<double>(log.response_time),
                static_cast<double>(log.error_code),
                static_cast<double>(log.message.length())
            };
            features.push_back(feature_vec);
        }

        return features;
    }
};

} // namespace applications
} // namespace anomaly
} // namespace hala
