#ifndef HALA_EXPERIMENTS_TRACKER_H
#define HALA_EXPERIMENTS_TRACKER_H

#include "experiment.h"
#include <memory>
#include <mutex>
#include <thread>
#include <queue>

namespace hala {
namespace experiments {

// 追踪后端接口
class TrackerBackend {
public:
    virtual ~TrackerBackend() = default;

    virtual void log_experiment(const Experiment& experiment) = 0;
    virtual void log_metric(const std::string& experiment_id, const Metric& metric) = 0;
    virtual void log_parameter(const std::string& experiment_id, const Parameter& param) = 0;
    virtual void log_artifact(const std::string& experiment_id,
                             const std::string& name, const std::string& path) = 0;
    virtual void update_status(const std::string& experiment_id, ExperimentStatus status) = 0;

    virtual std::vector<std::string> list_experiments() = 0;
    virtual ExperimentResult get_experiment(const std::string& experiment_id) = 0;
};

// 实验追踪器
class ExperimentTracker {
public:
    static ExperimentTracker& instance();

    // 后端管理
    void add_backend(const std::string& name, std::shared_ptr<TrackerBackend> backend);
    void remove_backend(const std::string& name);
    void set_active_backend(const std::string& name);

    // 实验管理
    std::shared_ptr<Experiment> create_experiment(const std::string& name,
                                                  const std::string& description = "");
    std::shared_ptr<Experiment> get_experiment(const std::string& experiment_id);
    void delete_experiment(const std::string& experiment_id);
    std::vector<std::string> list_experiments();

    // 当前实验
    void set_current_experiment(std::shared_ptr<Experiment> experiment);
    std::shared_ptr<Experiment> get_current_experiment();

    // 快速记录（使用当前实验）
    void log_metric(const std::string& name, double value, double step = -1);
    void log_metrics(const std::map<std::string, double>& metrics, double step = -1);
    void log_parameter(const std::string& name, const std::any& value);
    void log_parameters(const std::map<std::string, std::any>& params);

    // 批量操作
    void start_batch();
    void end_batch();
    void flush();

    // 自动保存
    void enable_auto_save(int interval_seconds = 60);
    void disable_auto_save();

private:
    ExperimentTracker();
    ~ExperimentTracker();

    std::map<std::string, std::shared_ptr<TrackerBackend>> backends_;
    std::string active_backend_;
    std::map<std::string, std::shared_ptr<Experiment>> experiments_;
    std::shared_ptr<Experiment> current_experiment_;

    std::mutex mutex_;
    std::queue<std::function<void()>> operation_queue_;
    bool batch_mode_;

    std::thread auto_save_thread_;
    bool auto_save_enabled_;
    int auto_save_interval_;

    void execute_operation(const std::function<void()>& op);
    void auto_save_loop();
};

// 全局便捷函数
std::shared_ptr<Experiment> create_experiment(const std::string& name,
                                             const std::string& description = "");
void set_experiment(std::shared_ptr<Experiment> experiment);
void log_metric(const std::string& name, double value, double step = -1);
void log_metrics(const std::map<std::string, double>& metrics, double step = -1);
void log_param(const std::string& name, const std::any& value);
void log_params(const std::map<std::string, std::any>& params);

} // namespace experiments
} // namespace hala

#endif // HALA_EXPERIMENTS_TRACKER_H
