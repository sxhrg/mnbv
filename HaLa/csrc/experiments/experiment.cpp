#include "experiment.h"
#include <sstream>
#include <iomanip>
#include <random>
#include <ctime>

namespace hala {
namespace experiments {

Experiment::Experiment(const std::string& name, const std::string& description)
    : status_(ExperimentStatus::CREATED), current_step_(0.0) {
    generate_id();
    config_.name = name;
    config_.description = description;
    config_.version = 1;
}

Experiment::~Experiment() {
    if (status_ == ExperimentStatus::RUNNING) {
        stop();
    }
}

void Experiment::generate_id() {
    auto now = std::chrono::system_clock::now();
    auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(1000, 9999);

    std::stringstream ss;
    ss << "exp_" << timestamp << "_" << dis(gen);
    experiment_id_ = ss.str();
}

void Experiment::start() {
    status_ = ExperimentStatus::RUNNING;
    start_time_ = std::chrono::system_clock::now();
}

void Experiment::stop() {
    status_ = ExperimentStatus::STOPPED;
    end_time_ = std::chrono::system_clock::now();
}

void Experiment::finish() {
    status_ = ExperimentStatus::COMPLETED;
    end_time_ = std::chrono::system_clock::now();
}

void Experiment::fail(const std::string& reason) {
    status_ = ExperimentStatus::FAILED;
    end_time_ = std::chrono::system_clock::now();
    set_tag("failure_reason", reason);
}

void Experiment::set_parameter(const std::string& name, const std::any& value,
                               const std::string& type) {
    Parameter param;
    param.name = name;
    param.value = value;
    param.type = (type == "auto") ? infer_type(value) : type;
    config_.parameters[name] = param;
}

void Experiment::set_parameters(const std::map<std::string, std::any>& params) {
    for (const auto& [name, value] : params) {
        set_parameter(name, value);
    }
}

std::any Experiment::get_parameter(const std::string& name) const {
    auto it = config_.parameters.find(name);
    if (it != config_.parameters.end()) {
        return it->second.value;
    }
    return std::any();
}

std::map<std::string, Parameter> Experiment::get_all_parameters() const {
    return config_.parameters;
}

void Experiment::log_metric(const std::string& name, double value, double step) {
    Metric metric;
    metric.name = name;
    metric.type = MetricType::SCALAR;
    metric.value = value;
    metric.step = (step < 0) ? current_step_ : step;
    metric.timestamp = std::chrono::system_clock::now();

    metrics_[name].push_back(metric);

    if (step >= 0) {
        current_step_ = step;
    }
}

void Experiment::log_metrics(const std::map<std::string, double>& metrics, double step) {
    for (const auto& [name, value] : metrics) {
        log_metric(name, value, step);
    }
    if (step >= 0) {
        current_step_ = step;
    }
}

void Experiment::log_vector(const std::string& name, const std::vector<double>& value, double step) {
    Metric metric;
    metric.name = name;
    metric.type = MetricType::VECTOR;
    metric.value = value;
    metric.step = (step < 0) ? current_step_ : step;
    metric.timestamp = std::chrono::system_clock::now();

    metrics_[name].push_back(metric);
}

void Experiment::log_text(const std::string& name, const std::string& text, double step) {
    Metric metric;
    metric.name = name;
    metric.type = MetricType::TEXT;
    metric.value = text;
    metric.step = (step < 0) ? current_step_ : step;
    metric.timestamp = std::chrono::system_clock::now();

    metrics_[name].push_back(metric);
}

void Experiment::set_tag(const std::string& key, const std::string& value) {
    config_.tags[key] = value;
}

void Experiment::set_tags(const std::map<std::string, std::string>& tags) {
    for (const auto& [key, value] : tags) {
        config_.tags[key] = value;
    }
}

std::string Experiment::get_tag(const std::string& key) const {
    auto it = config_.tags.find(key);
    if (it != config_.tags.end()) {
        return it->second;
    }
    return "";
}

void Experiment::log_artifact(const std::string& name, const std::string& path) {
    artifacts_[name] = path;
}

void Experiment::log_model(const std::string& path, const std::map<std::string, std::any>& metadata) {
    artifacts_["model"] = path;
    for (const auto& [key, value] : metadata) {
        set_tag("model_" + key, std::any_cast<std::string>(value));
    }
}

void Experiment::log_checkpoint(const std::string& path, double step,
                               const std::map<std::string, double>& metrics) {
    std::stringstream ss;
    ss << "checkpoint_" << std::fixed << std::setprecision(0) << step;
    artifacts_[ss.str()] = path;

    for (const auto& [name, value] : metrics) {
        log_metric("checkpoint_" + name, value, step);
    }
}

ExperimentResult Experiment::get_result() const {
    ExperimentResult result;
    result.experiment_id = experiment_id_;
    result.metrics = metrics_;
    result.artifacts = artifacts_;
    result.start_time = start_time_;
    result.end_time = end_time_;
    result.status = status_;
    return result;
}

void Experiment::create_version(const std::string& description) {
    config_.parent_experiment_id = experiment_id_;
    config_.version++;
    generate_id();
    if (!description.empty()) {
        config_.description = description;
    }
}

std::string Experiment::get_version_id() const {
    return experiment_id_;
}

std::string Experiment::infer_type(const std::any& value) const {
    if (value.type() == typeid(int)) return "int";
    if (value.type() == typeid(double)) return "double";
    if (value.type() == typeid(float)) return "float";
    if (value.type() == typeid(std::string)) return "string";
    if (value.type() == typeid(bool)) return "bool";
    return "unknown";
}

} // namespace experiments
} // namespace hala
