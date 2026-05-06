#pragma once

#include <string>
#include <memory>
#include <vector>
#include <unordered_map>
#include <atomic>
#include <mutex>
#include <chrono>
#include <fstream>
#include <sstream>
#include <queue>
#include <thread>
#include <condition_variable>

namespace hala {
namespace serving {

// 性能指标
struct PerformanceMetrics {
    std::atomic<uint64_t> total_requests{0};
    std::atomic<uint64_t> successful_requests{0};
    std::atomic<uint64_t> failed_requests{0};
    std::atomic<double> total_latency{0.0};
    std::atomic<double> min_latency{std::numeric_limits<double>::max()};
    std::atomic<double> max_latency{0.0};
    std::atomic<uint64_t> total_bytes_in{0};
    std::atomic<uint64_t> total_bytes_out{0};

    double get_avg_latency() const {
        uint64_t total = total_requests.load();
        return total > 0 ? total_latency.load() / total : 0.0;
    }

    double get_success_rate() const {
        uint64_t total = total_requests.load();
        return total > 0 ? (double)successful_requests.load() / total : 0.0;
    }

    double get_qps() const {
        // 需要时间窗口计算
        return 0.0;
    }
};

// 模型指标
struct ModelMetrics {
    std::string model_name;
    std::string version;
    std::atomic<uint64_t> inference_count{0};
    std::atomic<double> avg_inference_time{0.0};
    std::atomic<size_t> memory_usage{0};
    std::atomic<double> gpu_utilization{0.0};
    std::atomic<double> cpu_utilization{0.0};
    std::chrono::steady_clock::time_point last_used;
};

// 监控器
class Monitor {
public:
    Monitor() : running_(false) {}

    ~Monitor() {
        stop();
    }

    void start() {
        running_ = true;
        worker_ = std::thread(&Monitor::collect_loop, this);
    }

    void stop() {
        running_ = false;
        cv_.notify_all();
        if (worker_.joinable()) {
            worker_.join();
        }
    }

    void record_request(const std::string& model_name, double latency, bool success) {
        metrics_.total_requests.fetch_add(1);

        if (success) {
            metrics_.successful_requests.fetch_add(1);
        } else {
            metrics_.failed_requests.fetch_add(1);
        }

        metrics_.total_latency.fetch_add(latency);

        // 更新最小延迟
        double current_min = metrics_.min_latency.load();
        while (latency < current_min &&
               !metrics_.min_latency.compare_exchange_weak(current_min, latency)) {}

        // 更新最大延迟
        double current_max = metrics_.max_latency.load();
        while (latency > current_max &&
               !metrics_.max_latency.compare_exchange_weak(current_max, latency)) {}

        // 更新模型指标
        std::lock_guard<std::mutex> lock(mutex_);
        auto& model_metrics = model_metrics_[model_name];
        model_metrics.model_name = model_name;
        model_metrics.inference_count.fetch_add(1);
        model_metrics.last_used = std::chrono::steady_clock::now();

        uint64_t count = model_metrics.inference_count.load();
        double current_avg = model_metrics.avg_inference_time.load();
        double new_avg = (current_avg * (count - 1) + latency) / count;
        model_metrics.avg_inference_time.store(new_avg);
    }

    void record_bytes(uint64_t bytes_in, uint64_t bytes_out) {
        metrics_.total_bytes_in.fetch_add(bytes_in);
        metrics_.total_bytes_out.fetch_add(bytes_out);
    }

    PerformanceMetrics get_metrics() const {
        return metrics_;
    }

    std::unordered_map<std::string, ModelMetrics> get_model_metrics() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return model_metrics_;
    }

    void update_model_resource_usage(const std::string& model_name,
                                     size_t memory, double gpu, double cpu) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto& metrics = model_metrics_[model_name];
        metrics.memory_usage.store(memory);
        metrics.gpu_utilization.store(gpu);
        metrics.cpu_utilization.store(cpu);
    }

    std::string get_metrics_json() const {
        std::ostringstream oss;
        oss << "{\n";
        oss << "  \"total_requests\": " << metrics_.total_requests.load() << ",\n";
        oss << "  \"successful_requests\": " << metrics_.successful_requests.load() << ",\n";
        oss << "  \"failed_requests\": " << metrics_.failed_requests.load() << ",\n";
        oss << "  \"avg_latency_ms\": " << metrics_.get_avg_latency() << ",\n";
        oss << "  \"min_latency_ms\": " << metrics_.min_latency.load() << ",\n";
        oss << "  \"max_latency_ms\": " << metrics_.max_latency.load() << ",\n";
        oss << "  \"success_rate\": " << metrics_.get_success_rate() << ",\n";
        oss << "  \"total_bytes_in\": " << metrics_.total_bytes_in.load() << ",\n";
        oss << "  \"total_bytes_out\": " << metrics_.total_bytes_out.load() << "\n";
        oss << "}";
        return oss.str();
    }

private:
    void collect_loop() {
        while (running_) {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait_for(lock, std::chrono::seconds(10),
                        [this] { return !running_; });

            if (!running_) break;

            // 定期收集系统指标
            collect_system_metrics();
        }
    }

    void collect_system_metrics() {
        // 收集CPU、内存、GPU等系统指标
        // 实际实现需要系统API
    }

    PerformanceMetrics metrics_;
    std::unordered_map<std::string, ModelMetrics> model_metrics_;
    mutable std::mutex mutex_;
    std::atomic<bool> running_;
    std::condition_variable cv_;
    std::thread worker_;
};

// 日志级别
enum class LogLevel {
    DEBUG,
    INFO,
    WARNING,
    ERROR,
    CRITICAL
};

// 日志记录
struct LogRecord {
    LogLevel level;
    std::string message;
    std::string logger_name;
    std::chrono::system_clock::time_point timestamp;
    std::unordered_map<std::string, std::string> context;
};

// 日志处理器
class LogHandler {
public:
    virtual ~LogHandler() = default;
    virtual void handle(const LogRecord& record) = 0;
};

// 文件日志处理器
class FileLogHandler : public LogHandler {
public:
    FileLogHandler(const std::string& filename)
        : filename_(filename) {
        file_.open(filename_, std::ios::app);
    }

    ~FileLogHandler() {
        if (file_.is_open()) {
            file_.close();
        }
    }

    void handle(const LogRecord& record) override {
        std::lock_guard<std::mutex> lock(mutex_);

        if (!file_.is_open()) return;

        auto time_t = std::chrono::system_clock::to_time_t(record.timestamp);
        char time_str[100];
        std::strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S",
                     std::localtime(&time_t));

        file_ << "[" << time_str << "] "
              << "[" << level_to_string(record.level) << "] "
              << "[" << record.logger_name << "] "
              << record.message << "\n";

        file_.flush();
    }

private:
    std::string level_to_string(LogLevel level) const {
        switch (level) {
            case LogLevel::DEBUG: return "DEBUG";
            case LogLevel::INFO: return "INFO";
            case LogLevel::WARNING: return "WARNING";
            case LogLevel::ERROR: return "ERROR";
            case LogLevel::CRITICAL: return "CRITICAL";
            default: return "UNKNOWN";
        }
    }

    std::string filename_;
    std::ofstream file_;
    std::mutex mutex_;
};

// 控制台日志处理器
class ConsoleLogHandler : public LogHandler {
public:
    void handle(const LogRecord& record) override {
        std::lock_guard<std::mutex> lock(mutex_);

        auto time_t = std::chrono::system_clock::to_time_t(record.timestamp);
        char time_str[100];
        std::strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S",
                     std::localtime(&time_t));

        std::cout << "[" << time_str << "] "
                  << "[" << level_to_string(record.level) << "] "
                  << "[" << record.logger_name << "] "
                  << record.message << std::endl;
    }

private:
    std::string level_to_string(LogLevel level) const {
        switch (level) {
            case LogLevel::DEBUG: return "DEBUG";
            case LogLevel::INFO: return "INFO";
            case LogLevel::WARNING: return "WARNING";
            case LogLevel::ERROR: return "ERROR";
            case LogLevel::CRITICAL: return "CRITICAL";
            default: return "UNKNOWN";
        }
    }

    std::mutex mutex_;
};

// 日志器
class Logger {
public:
    Logger(const std::string& name) : name_(name), level_(LogLevel::INFO) {}

    void set_level(LogLevel level) {
        level_ = level;
    }

    void add_handler(std::shared_ptr<LogHandler> handler) {
        std::lock_guard<std::mutex> lock(mutex_);
        handlers_.push_back(handler);
    }

    void log(LogLevel level, const std::string& message,
            const std::unordered_map<std::string, std::string>& context = {}) {
        if (level < level_) return;

        LogRecord record;
        record.level = level;
        record.message = message;
        record.logger_name = name_;
        record.timestamp = std::chrono::system_clock::now();
        record.context = context;

        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& handler : handlers_) {
            handler->handle(record);
        }
    }

    void debug(const std::string& message) {
        log(LogLevel::DEBUG, message);
    }

    void info(const std::string& message) {
        log(LogLevel::INFO, message);
    }

    void warning(const std::string& message) {
        log(LogLevel::WARNING, message);
    }

    void error(const std::string& message) {
        log(LogLevel::ERROR, message);
    }

    void critical(const std::string& message) {
        log(LogLevel::CRITICAL, message);
    }

private:
    std::string name_;
    LogLevel level_;
    std::vector<std::shared_ptr<LogHandler>> handlers_;
    std::mutex mutex_;
};

// 错误追踪器
class ErrorTracker {
public:
    struct ErrorInfo {
        std::string error_type;
        std::string error_message;
        std::string stack_trace;
        std::chrono::system_clock::time_point timestamp;
        std::unordered_map<std::string, std::string> context;
    };

    void track_error(const ErrorInfo& error) {
        std::lock_guard<std::mutex> lock(mutex_);
        errors_.push_back(error);

        // 限制错误历史大小
        if (errors_.size() > max_errors_) {
            errors_.erase(errors_.begin());
        }

        // 更新错误统计
        error_counts_[error.error_type]++;
    }

    std::vector<ErrorInfo> get_recent_errors(size_t count = 10) const {
        std::lock_guard<std::mutex> lock(mutex_);
        size_t start = errors_.size() > count ? errors_.size() - count : 0;
        return std::vector<ErrorInfo>(errors_.begin() + start, errors_.end());
    }

    std::unordered_map<std::string, uint64_t> get_error_counts() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return error_counts_;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        errors_.clear();
        error_counts_.clear();
    }

private:
    std::vector<ErrorInfo> errors_;
    std::unordered_map<std::string, uint64_t> error_counts_;
    mutable std::mutex mutex_;
    size_t max_errors_ = 1000;
};

// 告警规则
struct AlertRule {
    std::string name;
    std::function<bool(const PerformanceMetrics&)> condition;
    std::function<void(const std::string&)> action;
    int cooldown_seconds = 300;
    std::chrono::steady_clock::time_point last_triggered;
};

// 告警系统
class AlertSystem {
public:
    AlertSystem(Monitor* monitor) : monitor_(monitor), running_(false) {}

    ~AlertSystem() {
        stop();
    }

    void start() {
        running_ = true;
        worker_ = std::thread(&AlertSystem::check_loop, this);
    }

    void stop() {
        running_ = false;
        cv_.notify_all();
        if (worker_.joinable()) {
            worker_.join();
        }
    }

    void add_rule(const AlertRule& rule) {
        std::lock_guard<std::mutex> lock(mutex_);
        rules_.push_back(rule);
    }

    void add_default_rules() {
        // 高错误率告警
        AlertRule high_error_rate;
        high_error_rate.name = "high_error_rate";
        high_error_rate.condition = [](const PerformanceMetrics& metrics) {
            return metrics.get_success_rate() < 0.95;
        };
        high_error_rate.action = [](const std::string& message) {
            std::cout << "ALERT: " << message << std::endl;
        };
        add_rule(high_error_rate);

        // 高延迟告警
        AlertRule high_latency;
        high_latency.name = "high_latency";
        high_latency.condition = [](const PerformanceMetrics& metrics) {
            return metrics.get_avg_latency() > 1000.0; // 1秒
        };
        high_latency.action = [](const std::string& message) {
            std::cout << "ALERT: " << message << std::endl;
        };
        add_rule(high_latency);
    }

private:
    void check_loop() {
        while (running_) {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait_for(lock, std::chrono::seconds(30),
                        [this] { return !running_; });

            if (!running_) break;

            auto metrics = monitor_->get_metrics();

            for (auto& rule : rules_) {
                if (rule.condition(metrics)) {
                    auto now = std::chrono::steady_clock::now();
                    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                        now - rule.last_triggered).count();

                    if (elapsed >= rule.cooldown_seconds) {
                        rule.action("Alert triggered: " + rule.name);
                        rule.last_triggered = now;
                    }
                }
            }
        }
    }

    Monitor* monitor_;
    std::vector<AlertRule> rules_;
    std::atomic<bool> running_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::thread worker_;
};

} // namespace serving
} // namespace hala
