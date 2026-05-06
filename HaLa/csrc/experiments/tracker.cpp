#include "tracker.h"
#include <algorithm>

namespace hala {
namespace experiments {

ExperimentTracker& ExperimentTracker::instance() {
    static ExperimentTracker instance;
    return instance;
}

ExperimentTracker::ExperimentTracker()
    : batch_mode_(false), auto_save_enabled_(false), auto_save_interval_(60) {
}

ExperimentTracker::~ExperimentTracker() {
    disable_auto_save();
    flush();
}

void ExperimentTracker::add_backend(const std::string& name,
                                   std::shared_ptr<TrackerBackend> backend) {
    std::lock_guard<std::mutex> lock(mutex_);
    backends_[name] = backend;
    if (active_backend_.empty()) {
        active_backend_ = name;
    }
}

void ExperimentTracker::remove_backend(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    backends_.erase(name);
    if (active_backend_ == name) {
        active_backend_ = backends_.empty() ? "" : backends_.begin()->first;
    }
}

void ExperimentTracker::set_active_backend(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (backends_.find(name) != backends_.end()) {
        active_backend_ = name;
    }
}

std::shared_ptr<Experiment> ExperimentTracker::create_experiment(
    const std::string& name, const std::string& description) {
    auto experiment = std::make_shared<Experiment>(name, description);

    std::lock_guard<std::mutex> lock(mutex_);
    experiments_[experiment->get_id()] = experiment;

    if (!active_backend_.empty() && backends_.find(active_backend_) != backends_.end()) {
        execute_operation([this, experiment]() {
            backends_[active_backend_]->log_experiment(*experiment);
        });
    }

    return experiment;
}

std::shared_ptr<Experiment> ExperimentTracker::get_experiment(
    const std::string& experiment_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = experiments_.find(experiment_id);
    if (it != experiments_.end()) {
        return it->second;
    }
    return nullptr;
}

void ExperimentTracker::delete_experiment(const std::string& experiment_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    experiments_.erase(experiment_id);
}

std::vector<std::string> ExperimentTracker::list_experiments() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> ids;
    for (const auto& [id, exp] : experiments_) {
        ids.push_back(id);
    }
    return ids;
}

void ExperimentTracker::set_current_experiment(std::shared_ptr<Experiment> experiment) {
    std::lock_guard<std::mutex> lock(mutex_);
    current_experiment_ = experiment;
}

std::shared_ptr<Experiment> ExperimentTracker::get_current_experiment() {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_experiment_;
}

void ExperimentTracker::log_metric(const std::string& name, double value, double step) {
    auto exp = get_current_experiment();
    if (exp) {
        exp->log_metric(name, value, step);

        if (!active_backend_.empty() && backends_.find(active_backend_) != backends_.end()) {
            Metric metric;
            metric.name = name;
            metric.type = MetricType::SCALAR;
            metric.value = value;
            metric.step = step;
            metric.timestamp = std::chrono::system_clock::now();

            execute_operation([this, exp, metric]() {
                backends_[active_backend_]->log_metric(exp->get_id(), metric);
            });
        }
    }
}

void ExperimentTracker::log_metrics(const std::map<std::string, double>& metrics, double step) {
    for (const auto& [name, value] : metrics) {
        log_metric(name, value, step);
    }
}

void ExperimentTracker::log_parameter(const std::string& name, const std::any& value) {
    auto exp = get_current_experiment();
    if (exp) {
        exp->set_parameter(name, value);

        if (!active_backend_.empty() && backends_.find(active_backend_) != backends_.end()) {
            Parameter param;
            param.name = name;
            param.value = value;

            execute_operation([this, exp, param]() {
                backends_[active_backend_]->log_parameter(exp->get_id(), param);
            });
        }
    }
}

void ExperimentTracker::log_parameters(const std::map<std::string, std::any>& params) {
    for (const auto& [name, value] : params) {
        log_parameter(name, value);
    }
}

void ExperimentTracker::start_batch() {
    std::lock_guard<std::mutex> lock(mutex_);
    batch_mode_ = true;
}

void ExperimentTracker::end_batch() {
    std::lock_guard<std::mutex> lock(mutex_);
    batch_mode_ = false;
    flush();
}

void ExperimentTracker::flush() {
    std::lock_guard<std::mutex> lock(mutex_);
    while (!operation_queue_.empty()) {
        auto op = operation_queue_.front();
        operation_queue_.pop();
        op();
    }
}

void ExperimentTracker::enable_auto_save(int interval_seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!auto_save_enabled_) {
        auto_save_enabled_ = true;
        auto_save_interval_ = interval_seconds;
        auto_save_thread_ = std::thread(&ExperimentTracker::auto_save_loop, this);
    }
}

void ExperimentTracker::disable_auto_save() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto_save_enabled_ = false;
    }
    if (auto_save_thread_.joinable()) {
        auto_save_thread_.join();
    }
}

void ExperimentTracker::execute_operation(const std::function<void()>& op) {
    if (batch_mode_) {
        operation_queue_.push(op);
    } else {
        op();
    }
}

void ExperimentTracker::auto_save_loop() {
    while (auto_save_enabled_) {
        std::this_thread::sleep_for(std::chrono::seconds(auto_save_interval_));
        if (auto_save_enabled_) {
            flush();
        }
    }
}

// 全局便捷函数
std::shared_ptr<Experiment> create_experiment(const std::string& name,
                                             const std::string& description) {
    return ExperimentTracker::instance().create_experiment(name, description);
}

void set_experiment(std::shared_ptr<Experiment> experiment) {
    ExperimentTracker::instance().set_current_experiment(experiment);
}

void log_metric(const std::string& name, double value, double step) {
    ExperimentTracker::instance().log_metric(name, value, step);
}

void log_metrics(const std::map<std::string, double>& metrics, double step) {
    ExperimentTracker::instance().log_metrics(metrics, step);
}

void log_param(const std::string& name, const std::any& value) {
    ExperimentTracker::instance().log_parameter(name, value);
}

void log_params(const std::map<std::string, std::any>& params) {
    ExperimentTracker::instance().log_parameters(params);
}

} // namespace experiments
} // namespace hala
