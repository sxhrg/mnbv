#ifndef HALA_EXPERIMENTS_EXPERIMENT_H
#define HALA_EXPERIMENTS_EXPERIMENT_H

#include <string>
#include <map>
#include <vector>
#include <memory>
#include <chrono>
#include <any>
#include <functional>

namespace hala {
namespace experiments {

// 实验状态
enum class ExperimentStatus {
    CREATED,
    RUNNING,
    COMPLETED,
    FAILED,
    STOPPED
};

// 指标类型
enum class MetricType {
    SCALAR,
    VECTOR,
    MATRIX,
    IMAGE,
    TEXT,
    HISTOGRAM
};

// 指标数据
struct Metric {
    std::string name;
    MetricType type;
    std::any value;
    double step;
    std::chrono::system_clock::time_point timestamp;
    std::map<std::string, std::string> tags;
};

// 参数信息
struct Parameter {
    std::string name;
    std::any value;
    std::string type;
    std::string description;
};

// 实验配置
struct ExperimentConfig {
    std::string name;
    std::string description;
    std::map<std::string, Parameter> parameters;
    std::map<std::string, std::string> tags;
    std::string parent_experiment_id;
    int version;
};

// 实验结果
struct ExperimentResult {
    std::string experiment_id;
    std::map<std::string, std::vector<Metric>> metrics;
    std::map<std::string, std::string> artifacts;
    std::chrono::system_clock::time_point start_time;
    std::chrono::system_clock::time_point end_time;
    ExperimentStatus status;
};

// 实验类
class Experiment {
public:
    Experiment(const std::string& name, const std::string& description = "");
    ~Experiment();

    // 实验管理
    void start();
    void stop();
    void finish();
    void fail(const std::string& reason);

    // 参数管理
    void set_parameter(const std::string& name, const std::any& value,
                      const std::string& type = "auto");
    void set_parameters(const std::map<std::string, std::any>& params);
    std::any get_parameter(const std::string& name) const;
    std::map<std::string, Parameter> get_all_parameters() const;

    // 指标记录
    void log_metric(const std::string& name, double value, double step = -1);
    void log_metrics(const std::map<std::string, double>& metrics, double step = -1);
    void log_vector(const std::string& name, const std::vector<double>& value, double step = -1);
    void log_text(const std::string& name, const std::string& text, double step = -1);

    // 标签管理
    void set_tag(const std::string& key, const std::string& value);
    void set_tags(const std::map<std::string, std::string>& tags);
    std::string get_tag(const std::string& key) const;

    // 工件管理
    void log_artifact(const std::string& name, const std::string& path);
    void log_model(const std::string& path, const std::map<std::string, std::any>& metadata = {});
    void log_checkpoint(const std::string& path, double step,
                       const std::map<std::string, double>& metrics = {});

    // 实验信息
    std::string get_id() const { return experiment_id_; }
    std::string get_name() const { return config_.name; }
    ExperimentStatus get_status() const { return status_; }
    ExperimentConfig get_config() const { return config_; }
    ExperimentResult get_result() const;

    // 版本控制
    void create_version(const std::string& description = "");
    std::string get_version_id() const;

private:
    std::string experiment_id_;
    ExperimentConfig config_;
    ExperimentStatus status_;
    std::chrono::system_clock::time_point start_time_;
    std::chrono::system_clock::time_point end_time_;

    std::map<std::string, std::vector<Metric>> metrics_;
    std::map<std::string, std::string> artifacts_;
    double current_step_;

    void generate_id();
    std::string infer_type(const std::any& value) const;
};

} // namespace experiments
} // namespace hala

#endif // HALA_EXPERIMENTS_EXPERIMENT_H
