#ifndef HALA_EXPERIMENTS_DISTRIBUTED_H
#define HALA_EXPERIMENTS_DISTRIBUTED_H

#include "experiment.h"
#include <thread>
#include <atomic>
#include <condition_variable>

namespace hala {
namespace experiments {

// 分布式训练角色
enum class DistributedRole {
    MASTER,
    WORKER
};

// 分布式配置
struct DistributedConfig {
    DistributedRole role;
    int rank;
    int world_size;
    std::string master_addr;
    int master_port;
    std::string backend; // "nccl", "gloo", "mpi"
};

// 分布式实验管理器
class DistributedExperimentManager {
public:
    DistributedExperimentManager(const DistributedConfig& config);
    ~DistributedExperimentManager();

    // 初始化和清理
    void initialize();
    void finalize();

    // 实验同步
    void sync_experiment(std::shared_ptr<Experiment> experiment);
    void broadcast_parameters(std::shared_ptr<Experiment> experiment);
    void gather_metrics(std::shared_ptr<Experiment> experiment,
                       const std::string& metric_name);

    // 分布式记录
    void log_metric_distributed(const std::string& name, double value, double step = -1);
    void log_metrics_distributed(const std::map<std::string, double>& metrics, double step = -1);

    // 聚合操作
    double reduce_metric(double local_value, const std::string& op = "mean");
    std::vector<double> all_gather_metric(double local_value);
    void barrier();

    // 配置信息
    int get_rank() const { return config_.rank; }
    int get_world_size() const { return config_.world_size; }
    bool is_master() const { return config_.role == DistributedRole::MASTER; }

private:
    DistributedConfig config_;
    bool initialized_;
    std::mutex sync_mutex_;
    std::condition_variable sync_cv_;

    void setup_communication();
    void send_data(int dest, const std::vector<char>& data);
    std::vector<char> receive_data(int source);
};

// 分布式追踪器
class DistributedTracker {
public:
    static DistributedTracker& instance();

    void set_distributed_config(const DistributedConfig& config);
    void enable_distributed_tracking();
    void disable_distributed_tracking();

    bool is_distributed() const { return distributed_enabled_; }
    std::shared_ptr<DistributedExperimentManager> get_manager() const { return manager_; }

private:
    DistributedTracker() : distributed_enabled_(false) {}

    bool distributed_enabled_;
    std::shared_ptr<DistributedExperimentManager> manager_;
};

// 便捷函数
void init_distributed(const DistributedConfig& config);
void finalize_distributed();
int get_rank();
int get_world_size();
bool is_master();
void barrier();

} // namespace experiments
} // namespace hala

#endif // HALA_EXPERIMENTS_DISTRIBUTED_H
