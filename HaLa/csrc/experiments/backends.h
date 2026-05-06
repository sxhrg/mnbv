#ifndef HALA_EXPERIMENTS_BACKENDS_H
#define HALA_EXPERIMENTS_BACKENDS_H

#include "tracker.h"
#include <fstream>
#include <json/json.h>

namespace hala {
namespace experiments {

// 本地文件后端
class LocalFileBackend : public TrackerBackend {
public:
    explicit LocalFileBackend(const std::string& base_path);
    ~LocalFileBackend() override = default;

    void log_experiment(const Experiment& experiment) override;
    void log_metric(const std::string& experiment_id, const Metric& metric) override;
    void log_parameter(const std::string& experiment_id, const Parameter& param) override;
    void log_artifact(const std::string& experiment_id,
                     const std::string& name, const std::string& path) override;
    void update_status(const std::string& experiment_id, ExperimentStatus status) override;

    std::vector<std::string> list_experiments() override;
    ExperimentResult get_experiment(const std::string& experiment_id) override;

private:
    std::string base_path_;
    std::map<std::string, std::ofstream> metric_files_;

    std::string get_experiment_path(const std::string& experiment_id) const;
    void ensure_directory(const std::string& path);
    void write_json(const std::string& path, const Json::Value& data);
    Json::Value read_json(const std::string& path);
};

// TensorBoard后端
class TensorBoardBackend : public TrackerBackend {
public:
    explicit TensorBoardBackend(const std::string& log_dir);
    ~TensorBoardBackend() override = default;

    void log_experiment(const Experiment& experiment) override;
    void log_metric(const std::string& experiment_id, const Metric& metric) override;
    void log_parameter(const std::string& experiment_id, const Parameter& param) override;
    void log_artifact(const std::string& experiment_id,
                     const std::string& name, const std::string& path) override;
    void update_status(const std::string& experiment_id, ExperimentStatus status) override;

    std::vector<std::string> list_experiments() override;
    ExperimentResult get_experiment(const std::string& experiment_id) override;

private:
    std::string log_dir_;
    std::map<std::string, std::ofstream> event_files_;

    void write_scalar(const std::string& experiment_id, const std::string& tag,
                     double value, int64_t step);
    void write_text(const std::string& experiment_id, const std::string& tag,
                   const std::string& text, int64_t step);
};

// MLflow后端
class MLflowBackend : public TrackerBackend {
public:
    explicit MLflowBackend(const std::string& tracking_uri);
    ~MLflowBackend() override = default;

    void log_experiment(const Experiment& experiment) override;
    void log_metric(const std::string& experiment_id, const Metric& metric) override;
    void log_parameter(const std::string& experiment_id, const Parameter& param) override;
    void log_artifact(const std::string& experiment_id,
                     const std::string& name, const std::string& path) override;
    void update_status(const std::string& experiment_id, ExperimentStatus status) override;

    std::vector<std::string> list_experiments() override;
    ExperimentResult get_experiment(const std::string& experiment_id) override;

private:
    std::string tracking_uri_;
    std::map<std::string, std::string> run_ids_;

    std::string create_run(const std::string& experiment_name);
    void send_request(const std::string& endpoint, const Json::Value& data);
    Json::Value get_request(const std::string& endpoint);
};

// Weights & Biases后端
class WandBBackend : public TrackerBackend {
public:
    WandBBackend(const std::string& project, const std::string& entity = "");
    ~WandBBackend() override = default;

    void log_experiment(const Experiment& experiment) override;
    void log_metric(const std::string& experiment_id, const Metric& metric) override;
    void log_parameter(const std::string& experiment_id, const Parameter& param) override;
    void log_artifact(const std::string& experiment_id,
                     const std::string& name, const std::string& path) override;
    void update_status(const std::string& experiment_id, ExperimentStatus status) override;

    std::vector<std::string> list_experiments() override;
    ExperimentResult get_experiment(const std::string& experiment_id) override;

private:
    std::string project_;
    std::string entity_;
    std::string api_key_;
    std::map<std::string, std::string> run_ids_;

    void init_run(const std::string& experiment_id, const std::string& name);
    void send_metrics(const std::string& run_id, const Json::Value& metrics);
};

// 内存后端（用于测试）
class MemoryBackend : public TrackerBackend {
public:
    MemoryBackend() = default;
    ~MemoryBackend() override = default;

    void log_experiment(const Experiment& experiment) override;
    void log_metric(const std::string& experiment_id, const Metric& metric) override;
    void log_parameter(const std::string& experiment_id, const Parameter& param) override;
    void log_artifact(const std::string& experiment_id,
                     const std::string& name, const std::string& path) override;
    void update_status(const std::string& experiment_id, ExperimentStatus status) override;

    std::vector<std::string> list_experiments() override;
    ExperimentResult get_experiment(const std::string& experiment_id) override;

    void clear();

private:
    std::map<std::string, ExperimentResult> experiments_;
    std::map<std::string, std::map<std::string, Parameter>> parameters_;
};

} // namespace experiments
} // namespace hala

#endif // HALA_EXPERIMENTS_BACKENDS_H
