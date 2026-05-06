#include "backends.h"
#include <filesystem>
#include <sstream>
#include <iomanip>

namespace hala {
namespace experiments {

// LocalFileBackend 实现
LocalFileBackend::LocalFileBackend(const std::string& base_path)
    : base_path_(base_path) {
    ensure_directory(base_path_);
}

void LocalFileBackend::log_experiment(const Experiment& experiment) {
    std::string exp_path = get_experiment_path(experiment.get_id());
    ensure_directory(exp_path);

    Json::Value data;
    data["id"] = experiment.get_id();
    data["name"] = experiment.get_name();
    data["status"] = static_cast<int>(experiment.get_status());

    auto config = experiment.get_config();
    data["description"] = config.description;
    data["version"] = config.version;

    write_json(exp_path + "/experiment.json", data);
}

void LocalFileBackend::log_metric(const std::string& experiment_id, const Metric& metric) {
    std::string exp_path = get_experiment_path(experiment_id);
    std::string metric_file = exp_path + "/metrics/" + metric.name + ".csv";

    ensure_directory(exp_path + "/metrics");

    if (metric_files_.find(metric_file) == metric_files_.end()) {
        metric_files_[metric_file].open(metric_file, std::ios::app);
        if (std::filesystem::file_size(metric_file) == 0) {
            metric_files_[metric_file] << "step,value,timestamp\n";
        }
    }

    auto& file = metric_files_[metric_file];
    auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        metric.timestamp.time_since_epoch()).count();

    if (metric.type == MetricType::SCALAR) {
        double value = std::any_cast<double>(metric.value);
        file << metric.step << "," << value << "," << timestamp << "\n";
        file.flush();
    }
}

void LocalFileBackend::log_parameter(const std::string& experiment_id, const Parameter& param) {
    std::string exp_path = get_experiment_path(experiment_id);
    std::string param_file = exp_path + "/parameters.json";

    Json::Value params;
    if (std::filesystem::exists(param_file)) {
        params = read_json(param_file);
    }

    Json::Value param_data;
    param_data["name"] = param.name;
    param_data["type"] = param.type;

    if (param.type == "int") {
        param_data["value"] = std::any_cast<int>(param.value);
    } else if (param.type == "double") {
        param_data["value"] = std::any_cast<double>(param.value);
    } else if (param.type == "string") {
        param_data["value"] = std::any_cast<std::string>(param.value);
    } else if (param.type == "bool") {
        param_data["value"] = std::any_cast<bool>(param.value);
    }

    params[param.name] = param_data;
    write_json(param_file, params);
}

void LocalFileBackend::log_artifact(const std::string& experiment_id,
                                   const std::string& name, const std::string& path) {
    std::string exp_path = get_experiment_path(experiment_id);
    std::string artifact_file = exp_path + "/artifacts.json";

    Json::Value artifacts;
    if (std::filesystem::exists(artifact_file)) {
        artifacts = read_json(artifact_file);
    }

    artifacts[name] = path;
    write_json(artifact_file, artifacts);
}

void LocalFileBackend::update_status(const std::string& experiment_id, ExperimentStatus status) {
    std::string exp_path = get_experiment_path(experiment_id);
    std::string exp_file = exp_path + "/experiment.json";

    if (std::filesystem::exists(exp_file)) {
        Json::Value data = read_json(exp_file);
        data["status"] = static_cast<int>(status);
        write_json(exp_file, data);
    }
}

std::vector<std::string> LocalFileBackend::list_experiments() {
    std::vector<std::string> experiments;
    for (const auto& entry : std::filesystem::directory_iterator(base_path_)) {
        if (entry.is_directory()) {
            experiments.push_back(entry.path().filename().string());
        }
    }
    return experiments;
}

ExperimentResult LocalFileBackend::get_experiment(const std::string& experiment_id) {
    ExperimentResult result;
    result.experiment_id = experiment_id;

    std::string exp_path = get_experiment_path(experiment_id);
    std::string exp_file = exp_path + "/experiment.json";

    if (std::filesystem::exists(exp_file)) {
        Json::Value data = read_json(exp_file);
        result.status = static_cast<ExperimentStatus>(data["status"].asInt());
    }

    return result;
}

std::string LocalFileBackend::get_experiment_path(const std::string& experiment_id) const {
    return base_path_ + "/" + experiment_id;
}

void LocalFileBackend::ensure_directory(const std::string& path) {
    std::filesystem::create_directories(path);
}

void LocalFileBackend::write_json(const std::string& path, const Json::Value& data) {
    std::ofstream file(path);
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "  ";
    file << Json::writeString(writer, data);
}

Json::Value LocalFileBackend::read_json(const std::string& path) {
    std::ifstream file(path);
    Json::Value data;
    Json::CharReaderBuilder reader;
    std::string errors;
    Json::parseFromStream(reader, file, &data, &errors);
    return data;
}

// TensorBoardBackend 实现
TensorBoardBackend::TensorBoardBackend(const std::string& log_dir)
    : log_dir_(log_dir) {
    std::filesystem::create_directories(log_dir_);
}

void TensorBoardBackend::log_experiment(const Experiment& experiment) {
    std::string exp_dir = log_dir_ + "/" + experiment.get_id();
    std::filesystem::create_directories(exp_dir);
}

void TensorBoardBackend::log_metric(const std::string& experiment_id, const Metric& metric) {
    if (metric.type == MetricType::SCALAR) {
        double value = std::any_cast<double>(metric.value);
        write_scalar(experiment_id, metric.name, value, static_cast<int64_t>(metric.step));
    } else if (metric.type == MetricType::TEXT) {
        std::string text = std::any_cast<std::string>(metric.value);
        write_text(experiment_id, metric.name, text, static_cast<int64_t>(metric.step));
    }
}

void TensorBoardBackend::log_parameter(const std::string& experiment_id, const Parameter& param) {
    // TensorBoard通过文本记录参数
    std::stringstream ss;
    ss << param.name << ": " << param.type;
    write_text(experiment_id, "parameters", ss.str(), 0);
}

void TensorBoardBackend::log_artifact(const std::string& experiment_id,
                                     const std::string& name, const std::string& path) {
    // TensorBoard不直接支持artifacts，记录路径
    write_text(experiment_id, "artifacts/" + name, path, 0);
}

void TensorBoardBackend::update_status(const std::string& experiment_id, ExperimentStatus status) {
    std::string status_str;
    switch (status) {
        case ExperimentStatus::CREATED: status_str = "CREATED"; break;
        case ExperimentStatus::RUNNING: status_str = "RUNNING"; break;
        case ExperimentStatus::COMPLETED: status_str = "COMPLETED"; break;
        case ExperimentStatus::FAILED: status_str = "FAILED"; break;
        case ExperimentStatus::STOPPED: status_str = "STOPPED"; break;
    }
    write_text(experiment_id, "status", status_str, 0);
}

std::vector<std::string> TensorBoardBackend::list_experiments() {
    std::vector<std::string> experiments;
    for (const auto& entry : std::filesystem::directory_iterator(log_dir_)) {
        if (entry.is_directory()) {
            experiments.push_back(entry.path().filename().string());
        }
    }
    return experiments;
}

ExperimentResult TensorBoardBackend::get_experiment(const std::string& experiment_id) {
    ExperimentResult result;
    result.experiment_id = experiment_id;
    return result;
}

void TensorBoardBackend::write_scalar(const std::string& experiment_id, const std::string& tag,
                                     double value, int64_t step) {
    std::string exp_dir = log_dir_ + "/" + experiment_id;
    std::string event_file = exp_dir + "/events.csv";

    if (event_files_.find(event_file) == event_files_.end()) {
        event_files_[event_file].open(event_file, std::ios::app);
        if (std::filesystem::file_size(event_file) == 0) {
            event_files_[event_file] << "step,tag,value\n";
        }
    }

    event_files_[event_file] << step << "," << tag << "," << value << "\n";
    event_files_[event_file].flush();
}

void TensorBoardBackend::write_text(const std::string& experiment_id, const std::string& tag,
                                   const std::string& text, int64_t step) {
    std::string exp_dir = log_dir_ + "/" + experiment_id;
    std::string text_file = exp_dir + "/text_" + tag + ".txt";

    std::ofstream file(text_file, std::ios::app);
    file << "[Step " << step << "] " << text << "\n";
}

// MemoryBackend 实现
void MemoryBackend::log_experiment(const Experiment& experiment) {
    experiments_[experiment.get_id()] = experiment.get_result();
}

void MemoryBackend::log_metric(const std::string& experiment_id, const Metric& metric) {
    experiments_[experiment_id].metrics[metric.name].push_back(metric);
}

void MemoryBackend::log_parameter(const std::string& experiment_id, const Parameter& param) {
    parameters_[experiment_id][param.name] = param;
}

void MemoryBackend::log_artifact(const std::string& experiment_id,
                                const std::string& name, const std::string& path) {
    experiments_[experiment_id].artifacts[name] = path;
}

void MemoryBackend::update_status(const std::string& experiment_id, ExperimentStatus status) {
    experiments_[experiment_id].status = status;
}

std::vector<std::string> MemoryBackend::list_experiments() {
    std::vector<std::string> ids;
    for (const auto& [id, _] : experiments_) {
        ids.push_back(id);
    }
    return ids;
}

ExperimentResult MemoryBackend::get_experiment(const std::string& experiment_id) {
    return experiments_[experiment_id];
}

void MemoryBackend::clear() {
    experiments_.clear();
    parameters_.clear();
}

// MLflow和WandB后端的占位实现
MLflowBackend::MLflowBackend(const std::string& tracking_uri)
    : tracking_uri_(tracking_uri) {}

void MLflowBackend::log_experiment(const Experiment& experiment) {
    run_ids_[experiment.get_id()] = create_run(experiment.get_name());
}

void MLflowBackend::log_metric(const std::string& experiment_id, const Metric& metric) {}
void MLflowBackend::log_parameter(const std::string& experiment_id, const Parameter& param) {}
void MLflowBackend::log_artifact(const std::string& experiment_id,
                                const std::string& name, const std::string& path) {}
void MLflowBackend::update_status(const std::string& experiment_id, ExperimentStatus status) {}
std::vector<std::string> MLflowBackend::list_experiments() { return {}; }
ExperimentResult MLflowBackend::get_experiment(const std::string& experiment_id) { return {}; }
std::string MLflowBackend::create_run(const std::string& experiment_name) { return ""; }
void MLflowBackend::send_request(const std::string& endpoint, const Json::Value& data) {}
Json::Value MLflowBackend::get_request(const std::string& endpoint) { return {}; }

WandBBackend::WandBBackend(const std::string& project, const std::string& entity)
    : project_(project), entity_(entity) {}

void WandBBackend::log_experiment(const Experiment& experiment) {
    init_run(experiment.get_id(), experiment.get_name());
}

void WandBBackend::log_metric(const std::string& experiment_id, const Metric& metric) {}
void WandBBackend::log_parameter(const std::string& experiment_id, const Parameter& param) {}
void WandBBackend::log_artifact(const std::string& experiment_id,
                               const std::string& name, const std::string& path)
void WandBBackend::update_status(const std::string& experiment_id, ExperimentStatus status) {}
std::vector<std::string> WandBBackend::list_experiments() { return {}; }
ExperimentResult WandBBackend::get_experiment(const std::string& experiment_id) { return {}; }
void WandBBackend::init_run(const std::string& experiment_id, const std::string& name) {}
void WandBBackend::send_metrics(const std::string& run_id, const Json::Value& metrics) {}

} // namespace experiments
} // namespace hala
