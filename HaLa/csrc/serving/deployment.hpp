#pragma once

#include "model_server.hpp"
#include <string>
#include <memory>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <random>
#include <algorithm>

namespace hala {
namespace serving {

// 部署策略
enum class DeploymentStrategy {
    REPLACE,        // 直接替换
    BLUE_GREEN,     // 蓝绿部署
    CANARY,         // 金丝雀发布
    AB_TEST,        // A/B测试
    ROLLING         // 滚动更新
};

// 流量分配
struct TrafficSplit {
    std::string version;
    double weight;  // 0.0 - 1.0
};

// 部署配置
struct DeploymentConfig {
    std::string model_name;
    std::string new_version;
    std::string old_version;
    DeploymentStrategy strategy;
    std::vector<TrafficSplit> traffic_splits;
    int rollout_duration_seconds = 3600;
    double canary_percentage = 0.1;
    std::unordered_map<std::string, std::string> metadata;
};

// 部署管理器
class DeploymentManager {
public:
    DeploymentManager(ModelManager* model_manager)
        : model_manager_(model_manager), rng_(std::random_device{}()) {}

    bool deploy(const DeploymentConfig& config) {
        std::lock_guard<std::mutex> lock(mutex_);

        switch (config.strategy) {
            case DeploymentStrategy::REPLACE:
                return deploy_replace(config);
            case DeploymentStrategy::BLUE_GREEN:
                return deploy_blue_green(config);
            case DeploymentStrategy::CANARY:
                return deploy_canary(config);
            case DeploymentStrategy::AB_TEST:
                return deploy_ab_test(config);
            case DeploymentStrategy::ROLLING:
                return deploy_rolling(config);
            default:
                return false;
        }
    }

    bool rollback(const std::string& model_name, const std::string& version) {
        std::lock_guard<std::mutex> lock(mutex_);

        // 激活指定版本
        return model_manager_->activate_version(model_name, version);
    }

    std::string select_version(const std::string& model_name,
                               const std::string& user_id = "") {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = deployments_.find(model_name);
        if (it == deployments_.end()) {
            // 没有部署配置，返回活跃版本
            auto model = model_manager_->get_active_version(model_name);
            return model ? model->get_version() : "";
        }

        const auto& config = it->second;

        switch (config.strategy) {
            case DeploymentStrategy::CANARY:
                return select_canary_version(config);
            case DeploymentStrategy::AB_TEST:
                return select_ab_test_version(config, user_id);
            case DeploymentStrategy::ROLLING:
                return select_rolling_version(config);
            default:
                return config.new_version;
        }
    }

    void update_traffic_split(const std::string& model_name,
                             const std::vector<TrafficSplit>& splits) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = deployments_.find(model_name);
        if (it != deployments_.end()) {
            it->second.traffic_splits = splits;
        }
    }

    std::vector<TrafficSplit> get_traffic_split(const std::string& model_name) const {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = deployments_.find(model_name);
        if (it != deployments_.end()) {
            return it->second.traffic_splits;
        }
        return {};
    }

    bool complete_deployment(const std::string& model_name) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = deployments_.find(model_name);
        if (it == deployments_.end()) return false;

        const auto& config = it->second;

        // 将所有流量切换到新版本
        bool success = model_manager_->activate_version(model_name, config.new_version);

        if (success) {
            // 卸载旧版本
            if (!config.old_version.empty()) {
                model_manager_->unload_version(model_name, config.old_version);
            }

            // 移除部署配置
            deployments_.erase(it);
        }

        return success;
    }

private:
    bool deploy_replace(const DeploymentConfig& config) {
        // 直接替换：激活新版本，卸载旧版本
        bool success = model_manager_->activate_version(config.model_name, config.new_version);

        if (success && !config.old_version.empty()) {
            model_manager_->unload_version(config.model_name, config.old_version);
        }

        return success;
    }

    bool deploy_blue_green(const DeploymentConfig& config) {
        // 蓝绿部署：新版本已加载，等待切换
        deployments_[config.model_name] = config;

        // 初始时所有流量指向旧版本
        deployments_[config.model_name].traffic_splits = {
            {config.old_version, 1.0},
            {config.new_version, 0.0}
        };

        return true;
    }

    bool deploy_canary(const DeploymentConfig& config) {
        // 金丝雀发布：小部分流量到新版本
        deployments_[config.model_name] = config;

        deployments_[config.model_name].traffic_splits = {
            {config.old_version, 1.0 - config.canary_percentage},
            {config.new_version, config.canary_percentage}
        };

        return true;
    }

    bool deploy_ab_test(const DeploymentConfig& config) {
        // A/B测试：根据用户ID分配版本
        deployments_[config.model_name] = config;

        if (config.traffic_splits.empty()) {
            // 默认50/50分配
            deployments_[config.model_name].traffic_splits = {
                {config.old_version, 0.5},
                {config.new_version, 0.5}
            };
        }

        return true;
    }

    bool deploy_rolling(const DeploymentConfig& config) {
        // 滚动更新：逐步增加新版本流量
        deployments_[config.model_name] = config;

        // 初始流量分配
        deployments_[config.model_name].traffic_splits = {
            {config.old_version, 0.9},
            {config.new_version, 0.1}
        };

        return true;
    }

    std::string select_canary_version(const DeploymentConfig& config) {
        // 根据金丝雀百分比随机选择
        std::uniform_real_distribution<double> dist(0.0, 1.0);
        double rand_val = dist(rng_);

        double cumulative = 0.0;
        for (const auto& split : config.traffic_splits) {
            cumulative += split.weight;
            if (rand_val < cumulative) {
                return split.version;
            }
        }

        return config.new_version;
    }

    std::string select_ab_test_version(const DeploymentConfig& config,
                                       const std::string& user_id) {
        if (user_id.empty()) {
            // 没有用户ID，随机分配
            return select_canary_version(config);
        }

        // 基于用户ID的哈希进行一致性分配
        size_t hash = std::hash<std::string>{}(user_id);
        double hash_val = (hash % 10000) / 10000.0;

        double cumulative = 0.0;
        for (const auto& split : config.traffic_splits) {
            cumulative += split.weight;
            if (hash_val < cumulative) {
                return split.version;
            }
        }

        return config.new_version;
    }

    std::string select_rolling_version(const DeploymentConfig& config) {
        // 滚动更新：根据时间逐步增加新版本流量
        auto now = std::chrono::steady_clock::now();
        auto it = deployment_start_times_.find(config.model_name);

        if (it == deployment_start_times_.end()) {
            deployment_start_times_[config.model_name] = now;
            return config.old_version;
        }

        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            now - it->second).count();

        double progress = std::min(1.0,
            (double)elapsed / config.rollout_duration_seconds);

        // 更新流量分配
        auto& deployment = deployments_[config.model_name];
        deployment.traffic_splits = {
            {config.old_version, 1.0 - progress},
            {config.new_version, progress}
        };

        return select_canary_version(config);
    }

    ModelManager* model_manager_;
    std::unordered_map<std::string, DeploymentConfig> deployments_;
    std::unordered_map<std::string, std::chrono::steady_clock::time_point> deployment_start_times_;
    mutable std::mutex mutex_;
    std::mt19937 rng_;
};

// A/B测试管理器
class ABTestManager {
public:
    struct Experiment {
        std::string name;
        std::string model_name;
        std::vector<std::string> variants;
        std::unordered_map<std::string, double> variant_weights;
        std::chrono::system_clock::time_point start_time;
        std::chrono::system_clock::time_point end_time;
        bool active = true;
    };

    struct ExperimentResult {
        std::string variant;
        uint64_t request_count = 0;
        double avg_latency = 0.0;
        double success_rate = 0.0;
        std::unordered_map<std::string, double> custom_metrics;
    };

    void create_experiment(const Experiment& experiment) {
        std::lock_guard<std::mutex> lock(mutex_);
        experiments_[experiment.name] = experiment;
    }

    std::string assign_variant(const std::string& experiment_name,
                               const std::string& user_id) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = experiments_.find(experiment_name);
        if (it == experiments_.end() || !it->second.active) {
            return "";
        }

        const auto& experiment = it->second;

        // 检查用户是否已分配
        std::string key = experiment_name + ":" + user_id;
        auto assignment_it = user_assignments_.find(key);
        if (assignment_it != user_assignments_.end()) {
            return assignment_it->second;
        }

        // 新用户，根据权重分配变体
        size_t hash = std::hash<std::string>{}(user_id);
        double hash_val = (hash % 10000) / 10000.0;

        double cumulative = 0.0;
        std::string assigned_variant;

        for (const auto& variant : experiment.variants) {
            double weight = experiment.variant_weights.count(variant) ?
                          experiment.variant_weights.at(variant) :
                          1.0 / experiment.variants.size();

            cumulative += weight;
            if (hash_val < cumulative) {
                assigned_variant = variant;
                break;
            }
        }

        if (assigned_variant.empty() && !experiment.variants.empty()) {
            assigned_variant = experiment.variants.back();
        }

        user_assignments_[key] = assigned_variant;
        return assigned_variant;
    }

    void record_result(const std::string& experiment_name,
                      const std::string& variant,
                      double latency, bool success) {
        std::lock_guard<std::mutex> lock(mutex_);

        std::string key = experiment_name + ":" + variant;
        auto& result = results_[key];
        result.variant = variant;
        result.request_count++;

        // 更新平均延迟
        result.avg_latency = (result.avg_latency * (result.request_count - 1) + latency)
                           / result.request_count;

        // 更新成功率
        uint64_t success_count = result.success_rate * (result.request_count - 1);
        if (success) success_count++;
        result.success_rate = (double)success_count / result.request_count;
    }

    std::unordered_map<std::string, ExperimentResult> get_results(
        const std::string& experiment_name) const {
        std::lock_guard<std::mutex> lock(mutex_);

        std::unordered_map<std::string, ExperimentResult> experiment_results;

        for (const auto& pair : results_) {
            if (pair.first.find(experiment_name + ":") == 0) {
                experiment_results[pair.second.variant] = pair.second;
            }
        }

        return experiment_results;
    }

    void end_experiment(const std::string& experiment_name) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = experiments_.find(experiment_name);
        if (it != experiments_.end()) {
            it->second.active = false;
            it->second.end_time = std::chrono::system_clock::now();
        }
    }

private:
    std::unordered_map<std::string, Experiment> experiments_;
    std::unordered_map<std::string, std::string> user_assignments_;
    std::unordered_map<std::string, ExperimentResult> results_;
    mutable std::mutex mutex_;
};

// 模型版本控制
class ModelVersionControl {
public:
    struct VersionInfo {
        std::string version;
        std::string path;
        std::string type;
        std::chrono::system_clock::time_point created_at;
        std::unordered_map<std::string, std::string> metadata;
        std::string commit_hash;
        std::string description;
    };

    void register_version(const std::string& model_name, const VersionInfo& info) {
        std::lock_guard<std::mutex> lock(mutex_);
        versions_[model_name].push_back(info);

        // 按时间排序
        std::sort(versions_[model_name].begin(), versions_[model_name].end(),
                 [](const VersionInfo& a, const VersionInfo& b) {
                     return a.created_at > b.created_at;
                 });
    }

    std::vector<VersionInfo> list_versions(const std::string& model_name) const {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = versions_.find(model_name);
        if (it != versions_.end()) {
            return it->second;
        }
        return {};
    }

    VersionInfo get_version(const std::string& model_name,
                           const std::string& version) const {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = versions_.find(model_name);
        if (it != versions_.end()) {
            for (const auto& info : it->second) {
                if (info.version == version) {
                    return info;
                }
            }
        }
        return VersionInfo{};
    }

    bool delete_version(const std::string& model_name, const std::string& version) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = versions_.find(model_name);
        if (it != versions_.end()) {
            auto& version_list = it->second;
            version_list.erase(
                std::remove_if(version_list.begin(), version_list.end(),
                    [&version](const VersionInfo& info) {
                        return info.version == version;
                    }),
                version_list.end());
            return true;
        }
        return false;
    }

private:
    std::unordered_map<std::string, std::vector<VersionInfo>> versions_;
    mutable std::mutex mutex_;
};

} // namespace serving
} // namespace hala
