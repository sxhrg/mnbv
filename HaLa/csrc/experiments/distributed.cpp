#include "distributed.h"
#include <algorithm>
#include <numeric>

namespace hala {
namespace experiments {

DistributedExperimentManager::DistributedExperimentManager(const DistributedConfig& config)
    : config_(config), initialized_(false) {
}

DistributedExperimentManager::~DistributedExperimentManager() {
    if (initialized_) {
        finalize();
    }
}

void DistributedExperimentManager::initialize() {
    if (initialized_) {
        return;
    }

    setup_communication();
    initialized_ = true;
}

void DistributedExperimentManager::finalize() {
    if (!initialized_) {
        return;
    }

    barrier();
    initialized_ = false;
}

void DistributedExperimentManager::sync_experiment(std::shared_ptr<Experiment> experiment) {
    if (!initialized_ || !experiment) {
        return;
    }

    std::lock_guard<std::mutex> lock(sync_mutex_);

    if (is_master()) {
        // Master广播实验配置
        broadcast_parameters(experiment);
    } else {
        // Worker接收实验配置
        // TODO: 实现接收逻辑
    }
}

void DistributedExperimentManager::broadcast_parameters(std::shared_ptr<Experiment> experiment) {
    if (!is_master()) {
        return;
    }

    auto params = experiment->get_all_parameters();

    // TODO: 序列化参数并广播到所有worker
    for (int rank = 1; rank < config_.world_size; ++rank) {
        // send_data(rank, serialized_params);
    }
}

void DistributedExperimentManager::gather_metrics(std::shared_ptr<Experiment> experiment,
                                                  const std::string& metric_name) {
    if (!is_master()) {
        return;
    }

    // TODO: 从所有worker收集指标
    std::vector<double> all_metrics;
    for (int rank = 1; rank < config_.world_size; ++rank) {
        // auto data = receive_data(rank);
        // all_metrics.push_back(deserialize_metric(data));
    }

    // 计算平均值并记录
    if (!all_metrics.empty()) {
        double mean = std::accumulate(all_metrics.begin(), all_metrics.end(), 0.0) / all_metrics.size();
        experiment->log_metric(metric_name + "_distributed", mean);
    }
}

void DistributedExperimentManager::log_metric_distributed(const std::string& name,
                                                          double value, double step) {
    // 聚合所有进程的指标
    double aggregated_value = reduce_metric(value, "mean");

    // 只在master上记录
    if (is_master()) {
        auto exp = ExperimentTracker::instance().get_current_experiment();
        if (exp) {
            exp->log_metric(name, aggregated_value, step);
        }
    }
}

void DistributedExperimentManager::log_metrics_distributed(
    const std::map<std::string, double>& metrics, double step) {

    for (const auto& [name, value] : metrics) {
        log_metric_distributed(name, value, step);
    }
}

double DistributedExperimentManager::reduce_metric(double local_value, const std::string& op) {
    if (!initialized_) {
        return local_value;
    }

    // TODO: 实现真正的分布式reduce操作
    // 这里是简化版本
    std::vector<double> all_values = all_gather_metric(local_value);

    if (op == "mean") {
        return std::accumulate(all_values.begin(), all_values.end(), 0.0) / all_values.size();
    } else if (op == "sum") {
        return std::accumulate(all_values.begin(), all_values.end(), 0.0);
    } else if (op == "min") {
        return *std::min_element(all_values.begin(), all_values.end());
    } else if (op == "max") {
        return *std::max_element(all_values.begin(), all_values.end());
    }

    return local_value;
}

std::vector<double> DistributedExperimentManager::all_gather_metric(double local_value) {
    std::vector<double> all_values(config_.world_size);

    if (!initialized_) {
        all_values[0] = local_value;
        return all_values;
    }

    // TODO: 实现真正的all_gather操作
    // 这里是简化版本
    all_values[config_.rank] = local_value;

    return all_values;
}

void DistributedExperimentManager::barrier() {
    if (!initialized_) {
        return;
    }

    // TODO: 实现真正的barrier同步
    std::unique_lock<std::mutex> lock(sync_mutex_);
    sync_cv_.wait(lock);
}

void DistributedExperimentManager::setup_communication() {
    // TODO: 根据backend设置通信
    // NCCL: GPU通信
    // Gloo: CPU通信
    // MPI: 通用消息传递
}

void DistributedExperimentManager::send_data(int dest, const std::vector<char>& data) {
    // TODO: 实现数据发送
}

std::vector<char> DistributedExperimentManager::receive_data(int source) {
    // TODO: 实现数据接收
    return {};
}

// DistributedTracker 实现
DistributedTracker& DistributedTracker::instance() {
    static DistributedTracker instance;
    return instance;
}

void DistributedTracker::set_distributed_config(const DistributedConfig& config) {
    manager_ = std::make_shared<DistributedExperimentManager>(config);
}

void DistributedTracker::enable_distributed_tracking() {
    if (manager_) {
        manager_->initialize();
        distributed_enabled_ = true;
    }
}

void DistributedTracker::disable_distributed_tracking() {
    if (manager_) {
        manager_->finalize();
    }
    distributed_enabled_ = false;
}

// 便捷函数
void init_distributed(const DistributedConfig& config) {
    DistributedTracker::instance().set_distributed_config(config);
    DistributedTracker::instance().enable_distributed_tracking();
}

void finalize_distributed() {
    DistributedTracker::instance().disable_distributed_tracking();
}

int get_rank() {
    auto manager = DistributedTracker::instance().get_manager();
    return manager ? manager->get_rank() : 0;
}

int get_world_size() {
    auto manager = DistributedTracker::instance().get_manager();
    return manager ? manager->get_world_size() : 1;
}

bool is_master() {
    auto manager = DistributedTracker::instance().get_manager();
    return manager ? manager->is_master() : true;
}

void barrier() {
    auto manager = DistributedTracker::instance().get_manager();
    if (manager) {
        manager->barrier();
    }
}

} // namespace experiments
} // namespace hala
