#pragma once

#include "federated_types.hpp"
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <chrono>
#include <iomanip>

namespace hala {
namespace federated {
namespace monitoring {

// 训练指标
struct TrainingMetrics {
    int round;
    float loss;
    float accuracy;
    float learning_rate;
    size_t num_clients;
    size_t total_samples;
    double round_time;
    double communication_time;
    double computation_time;
};

// 隐私指标
struct PrivacyMetrics {
    double epsilon_spent;
    double delta_spent;
    double epsilon_remaining;
    double delta_remaining;
    int rounds_remaining;
};

// 通信指标
struct CommunicationMetrics {
    size_t bytes_sent;
    size_t bytes_received;
    double compression_ratio;
    double average_latency;
    double average_bandwidth;
};

// 安全指标
struct SecurityMetrics {
    int num_anomalies_detected;
    int num_byzantine_clients;
    float average_anomaly_score;
    std::vector<std::string> anomalous_clients;
};

// 公平性指标记录
struct FairnessMetricsRecord {
    int round;
    FairnessMetrics metrics;
};

// 监控器
class FederatedMonitor {
private:
    std::vector<TrainingMetrics> training_history_;
    std::vector<PrivacyMetrics> privacy_history_;
    std::vector<CommunicationMetrics> communication_history_;
    std::vector<SecurityMetrics> security_history_;
    std::vector<FairnessMetricsRecord> fairness_history_;
    std::string log_dir_;

public:
    explicit FederatedMonitor(const std::string& log_dir = "./logs")
        : log_dir_(log_dir) {}

    // 记录训练指标
    void log_training_metrics(const TrainingMetrics& metrics) {
        training_history_.push_back(metrics);
    }

    // 记录隐私指标
    void log_privacy_metrics(const PrivacyMetrics& metrics) {
        privacy_history_.push_back(metrics);
    }

    // 记录通信指标
    void log_communication_metrics(const CommunicationMetrics& metrics) {
        communication_history_.push_back(metrics);
    }

    // 记录安全指标
    void log_security_metrics(const SecurityMetrics& metrics) {
        security_history_.push_back(metrics);
    }

    // 记录公平性指标
    void log_fairness_metrics(int round, const FairnessMetrics& metrics) {
        FairnessMetricsRecord record;
        record.round = round;
        record.metrics = metrics;
        fairness_history_.push_back(record);
    }

    // 保存日志到文件
    void save_logs() {
        save_training_logs();
        save_privacy_logs();
        save_communication_logs();
        save_security_logs();
        save_fairness_logs();
    }

private:
    void save_training_logs() {
        std::ofstream file(log_dir_ + "/training_metrics.csv");
        if (!file.is_open()) return;

        file << "Round,Loss,Accuracy,LearningRate,NumClients,TotalSamples,"
             << "RoundTime,CommunicationTime,ComputationTime\n";

        for (const auto& m : training_history_) {
            file << m.round << ","
                 << m.loss << ","
                 << m.accuracy << ","
                 << m.learning_rate << ","
                 << m.num_clients << ","
                 << m.total_samples << ","
                 << m.round_time << ","
                 << m.communication_time << ","
                 << m.computation_time << "\n";
        }

        file.close();
    }

    void save_privacy_logs() {
        std::ofstream file(log_dir_ + "/privacy_metrics.csv");
        if (!file.is_open()) return;

        file << "EpsilonSpent,DeltaSpent,EpsilonRemaining,DeltaRemaining,RoundsRemaining\n";

        for (const auto& m : privacy_history_) {
            file << m.epsilon_spent << ","
                 << m.delta_spent << ","
                 << m.epsilon_remaining << ","
                 << m.delta_remaining << ","
                 << m.rounds_remaining << "\n";
        }

        file.close();
    }

    void save_communication_logs() {
        std::ofstream file(log_dir_ + "/communication_metrics.csv");
        if (!file.is_open()) return;

        file << "BytesSent,BytesReceived,CompressionRatio,AverageLatency,AverageBandwidth\n";

        for (const auto& m : communication_history_) {
            file << m.bytes_sent << ","
                 << m.bytes_received << ","
                 << m.compression_ratio << ","
                 << m.average_latency << ","
                 << m.average_bandwidth << "\n";
        }

        file.close();
    }

    void save_security_logs() {
        std::ofstream file(log_dir_ + "/security_metrics.csv");
        if (!file.is_open()) return;

        file << "NumAnomalies,NumByzantine,AverageAnomalyScore,AnomalousClients\n";

        for (const auto& m : security_history_) {
            file << m.num_anomalies_detected << ","
                 << m.num_byzantine_clients << ","
                 << m.average_anomaly_score << ",\"";

            for (size_t i = 0; i < m.anomalous_clients.size(); ++i) {
                file << m.anomalous_clients[i];
                if (i < m.anomalous_clients.size() - 1) file << ";";
            }
            file << "\"\n";
        }

        file.close();
    }

    void save_fairness_logs() {
        std::ofstream file(log_dir_ + "/fairness_metrics.csv");
        if (!file.is_open()) return;

        file << "Round,DemographicParity,EqualizedOdds,IndividualFairness\n";

        for (const auto& record : fairness_history_) {
            file << record.round << ","
                 << record.metrics.demographic_parity << ","
                 << record.metrics.equalized_odds << ","
                 << record.metrics.individual_fairness << "\n";
        }

        file.close();
    }

public:
    // 获取训练历史
    const std::vector<TrainingMetrics>& get_training_history() const {
        return training_history_;
    }

    // 获取最新指标
    TrainingMetrics get_latest_training_metrics() const {
        if (training_history_.empty()) {
            return TrainingMetrics{};
        }
        return training_history_.back();
    }

    // 计算平均损失
    float get_average_loss() const {
        if (training_history_.empty()) return 0.0f;

        float sum = 0.0f;
        for (const auto& m : training_history_) {
            sum += m.loss;
        }
        return sum / training_history_.size();
    }

    // 计算平均准确率
    float get_average_accuracy() const {
        if (training_history_.empty()) return 0.0f;

        float sum = 0.0f;
        for (const auto& m : training_history_) {
            sum += m.accuracy;
        }
        return sum / training_history_.size();
    }

    // 生成摘要报告
    std::string generate_summary() const {
        std::ostringstream oss;

        oss << "=== Federated Learning Training Summary ===\n\n";

        // 训练指标
        if (!training_history_.empty()) {
            oss << "Training Metrics:\n";
            oss << "  Total Rounds: " << training_history_.size() << "\n";
            oss << "  Final Loss: " << training_history_.back().loss << "\n";
            oss << "  Final Accuracy: " << training_history_.back().accuracy << "\n";
            oss << "  Average Loss: " << get_average_loss() << "\n";
            oss << "  Average Accuracy: " << get_average_accuracy() << "\n\n";
        }

        // 隐私指标
        if (!privacy_history_.empty()) {
            const auto& latest = privacy_history_.back();
            oss << "Privacy Metrics:\n";
            oss << "  Epsilon Spent: " << latest.epsilon_spent << "\n";
            oss << "  Delta Spent: " << latest.delta_spent << "\n";
            oss << "  Epsilon Remaining: " << latest.epsilon_remaining << "\n";
            oss << "  Delta Remaining: " << latest.delta_remaining << "\n\n";
        }

        // 通信指标
        if (!communication_history_.empty()) {
            size_t total_sent = 0;
            size_t total_received = 0;
            double avg_compression = 0.0;

            for (const auto& m : communication_history_) {
                total_sent += m.bytes_sent;
                total_received += m.bytes_received;
                avg_compression += m.compression_ratio;
            }

            oss << "Communication Metrics:\n";
            oss << "  Total Bytes Sent: " << total_sent << "\n";
            oss << "  Total Bytes Received: " << total_received << "\n";
            oss << "  Average Compression Ratio: "
                << (avg_compression / communication_history_.size()) << "\n\n";
        }

        // 安全指标
        if (!security_history_.empty()) {
            int total_anomalies = 0;
            int total_byzantine = 0;

            for (const auto& m : security_history_) {
                total_anomalies += m.num_anomalies_detected;
                total_byzantine += m.num_byzantine_clients;
            }

            oss << "Security Metrics:\n";
            oss << "  Total Anomalies Detected: " << total_anomalies << "\n";
            oss << "  Total Byzantine Clients: " << total_byzantine << "\n\n";
        }

        return oss.str();
    }

    // 打印实时状态
    void print_status(int current_round, int total_rounds) const {
        if (training_history_.empty()) return;

        const auto& latest = training_history_.back();

        std::cout << "\r[Round " << current_round << "/" << total_rounds << "] "
                  << "Loss: " << std::fixed << std::setprecision(4) << latest.loss
                  << " | Acc: " << std::setprecision(2) << (latest.accuracy * 100) << "%"
                  << " | Clients: " << latest.num_clients
                  << " | Time: " << std::setprecision(2) << latest.round_time << "s"
                  << std::flush;
    }
};

// 日志记录器
class Logger {
private:
    std::ofstream log_file_;
    std::string log_level_;

public:
    enum class Level {
        DEBUG,
        INFO,
        WARNING,
        ERROR
    };

    Logger(const std::string& filename, Level level = Level::INFO) {
        log_file_.open(filename, std::ios::app);
        set_level(level);
    }

    ~Logger() {
        if (log_file_.is_open()) {
            log_file_.close();
        }
    }

    void set_level(Level level) {
        switch (level) {
            case Level::DEBUG: log_level_ = "DEBUG"; break;
            case Level::INFO: log_level_ = "INFO"; break;
            case Level::WARNING: log_level_ = "WARNING"; break;
            case Level::ERROR: log_level_ = "ERROR"; break;
        }
    }

    void log(Level level, const std::string& message) {
        if (!log_file_.is_open()) return;

        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);

        std::string level_str;
        switch (level) {
            case Level::DEBUG: level_str = "DEBUG"; break;
            case Level::INFO: level_str = "INFO"; break;
            case Level::WARNING: level_str = "WARNING"; break;
            case Level::ERROR: level_str = "ERROR"; break;
        }

        log_file_ << "[" << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S")
                  << "] [" << level_str << "] " << message << std::endl;
    }

    void debug(const std::string& message) { log(Level::DEBUG, message); }
    void info(const std::string& message) { log(Level::INFO, message); }
    void warning(const std::string& message) { log(Level::WARNING, message); }
    void error(const std::string& message) { log(Level::ERROR, message); }
};

// 性能分析器
class Profiler {
private:
    struct TimingInfo {
        std::string name;
        std::chrono::high_resolution_clock::time_point start;
        std::chrono::high_resolution_clock::time_point end;
        double duration_ms;
    };

    std::vector<TimingInfo> timings_;
    std::map<std::string, std::vector<double>> timing_stats_;

public:
    class Timer {
    private:
        Profiler* profiler_;
        std::string name_;
        std::chrono::high_resolution_clock::time_point start_;

    public:
        Timer(Profiler* profiler, const std::string& name)
            : profiler_(profiler), name_(name) {
            start_ = std::chrono::high_resolution_clock::now();
        }

        ~Timer() {
            auto end = std::chrono::high_resolution_clock::now();
            double duration = std::chrono::duration<double, std::milli>(
                end - start_
            ).count();
            profiler_->record_timing(name_, duration);
        }
    };

    Timer start_timer(const std::string& name) {
        return Timer(this, name);
    }

    void record_timing(const std::string& name, double duration_ms) {
        timing_stats_[name].push_back(duration_ms);
    }

    std::string generate_report() const {
        std::ostringstream oss;

        oss << "=== Performance Profile ===\n\n";

        for (const auto& [name, durations] : timing_stats_) {
            if (durations.empty()) continue;

            double total = 0.0;
            double min_val = durations[0];
            double max_val = durations[0];

            for (double d : durations) {
                total += d;
                min_val = std::min(min_val, d);
                max_val = std::max(max_val, d);
            }

            double avg = total / durations.size();

            oss << name << ":\n";
            oss << "  Count: " << durations.size() << "\n";
            oss << "  Total: " << std::fixed << std::setprecision(2) << total << " ms\n";
            oss << "  Average: " << avg << " ms\n";
            oss << "  Min: " << min_val << " ms\n";
            oss << "  Max: " << max_val << " ms\n\n";
        }

        return oss.str();
    }
};

} // namespace monitoring
} // namespace federated
} // namespace hala
