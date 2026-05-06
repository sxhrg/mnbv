#pragma once

#include <string>
#include <vector>
#include <memory>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include <functional>
#include <algorithm>
#include <cmath>

namespace hala {
namespace serving {

// 服务器节点
struct ServerNode {
    std::string id;
    std::string address;
    int port;
    std::atomic<int> active_connections{0};
    std::atomic<int> total_requests{0};
    std::atomic<double> avg_latency{0.0};
    std::atomic<bool> healthy{true};
    int weight = 1;
    double cpu_usage = 0.0;
    double memory_usage = 0.0;
    double gpu_usage = 0.0;
};

// 负载均衡策略接口
class LoadBalancerStrategy {
public:
    virtual ~LoadBalancerStrategy() = default;
    virtual std::shared_ptr<ServerNode> select(
        const std::vector<std::shared_ptr<ServerNode>>& nodes) = 0;
    virtual void update_metrics(const std::string& node_id, double latency) = 0;
};

// 轮询策略
class RoundRobinStrategy : public LoadBalancerStrategy {
public:
    RoundRobinStrategy() : current_(0) {}

    std::shared_ptr<ServerNode> select(
        const std::vector<std::shared_ptr<ServerNode>>& nodes) override {
        if (nodes.empty()) return nullptr;

        std::vector<std::shared_ptr<ServerNode>> healthy_nodes;
        for (const auto& node : nodes) {
            if (node->healthy) {
                healthy_nodes.push_back(node);
            }
        }

        if (healthy_nodes.empty()) return nullptr;

        size_t idx = current_.fetch_add(1) % healthy_nodes.size();
        return healthy_nodes[idx];
    }

    void update_metrics(const std::string& node_id, double latency) override {
        // 轮询策略不需要更新指标
    }

private:
    std::atomic<size_t> current_;
};

// 最少连接策略
class LeastConnectionStrategy : public LoadBalancerStrategy {
public:
    std::shared_ptr<ServerNode> select(
        const std::vector<std::shared_ptr<ServerNode>>& nodes) override {
        if (nodes.empty()) return nullptr;

        std::shared_ptr<ServerNode> selected = nullptr;
        int min_connections = std::numeric_limits<int>::max();

        for (const auto& node : nodes) {
            if (!node->healthy) continue;

            int connections = node->active_connections.load();
            if (connections < min_connections) {
                min_connections = connections;
                selected = node;
            }
        }

        return selected;
    }

    void update_metrics(const std::string& node_id, double latency) override {
        // 最少连接策略不需要更新延迟指标
    }
};

// 加权轮询策略
class WeightedRoundRobinStrategy : public LoadBalancerStrategy {
public:
    std::shared_ptr<ServerNode> select(
        const std::vector<std::shared_ptr<ServerNode>>& nodes) override {
        if (nodes.empty()) return nullptr;

        std::lock_guard<std::mutex> lock(mutex_);

        // 初始化权重
        if (current_weights_.empty()) {
            for (const auto& node : nodes) {
                if (node->healthy) {
                    current_weights_[node->id] = 0;
                }
            }
        }

        std::shared_ptr<ServerNode> selected = nullptr;
        int max_weight = std::numeric_limits<int>::min();
        int total_weight = 0;

        for (const auto& node : nodes) {
            if (!node->healthy) continue;

            current_weights_[node->id] += node->weight;
            total_weight += node->weight;

            if (current_weights_[node->id] > max_weight) {
                max_weight = current_weights_[node->id];
                selected = node;
            }
        }

        if (selected) {
            current_weights_[selected->id] -= total_weight;
        }

        return selected;
    }

    void update_metrics(const std::string& node_id, double latency) override {
        // 加权轮询策略不需要更新延迟指标
    }

private:
    std::unordered_map<std::string, int> current_weights_;
    std::mutex mutex_;
};

// 一致性哈希策略
class ConsistentHashStrategy : public LoadBalancerStrategy {
public:
    ConsistentHashStrategy(int virtual_nodes = 150)
        : virtual_nodes_(virtual_nodes) {}

    void add_node(std::shared_ptr<ServerNode> node) {
        std::lock_guard<std::mutex> lock(mutex_);

        for (int i = 0; i < virtual_nodes_; ++i) {
            std::string virtual_key = node->id + "#" + std::to_string(i);
            size_t hash = std::hash<std::string>{}(virtual_key);
            ring_[hash] = node;
        }
    }

    void remove_node(const std::string& node_id) {
        std::lock_guard<std::mutex> lock(mutex_);

        for (int i = 0; i < virtual_nodes_; ++i) {
            std::string virtual_key = node_id + "#" + std::to_string(i);
            size_t hash = std::hash<std::string>{}(virtual_key);
            ring_.erase(hash);
        }
    }

    std::shared_ptr<ServerNode> select(
        const std::vector<std::shared_ptr<ServerNode>>& nodes) override {
        std::lock_guard<std::mutex> lock(mutex_);

        if (ring_.empty()) return nullptr;

        // 使用请求ID作为哈希键
        size_t hash = std::hash<std::string>{}(std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));

        auto it = ring_.lower_bound(hash);
        if (it == ring_.end()) {
            it = ring_.begin();
        }

        return it->second;
    }

    void update_metrics(const std::string& node_id, double latency) override {
        // 一致性哈希策略不需要更新延迟指标
    }

private:
    int virtual_nodes_;
    std::map<size_t, std::shared_ptr<ServerNode>> ring_;
    std::mutex mutex_;
};

// 动态负载均衡策略
class DynamicLoadBalancerStrategy : public LoadBalancerStrategy {
public:
    std::shared_ptr<ServerNode> select(
        const std::vector<std::shared_ptr<ServerNode>>& nodes) override {
        if (nodes.empty()) return nullptr;

        std::shared_ptr<ServerNode> selected = nullptr;
        double min_score = std::numeric_limits<double>::max();

        for (const auto& node : nodes) {
            if (!node->healthy) continue;

            // 计算综合负载分数
            double score = calculate_load_score(node);

            if (score < min_score) {
                min_score = score;
                selected = node;
            }
        }

        return selected;
    }

    void update_metrics(const std::string& node_id, double latency) override {
        std::lock_guard<std::mutex> lock(mutex_);

        auto& metrics = node_metrics_[node_id];
        metrics.latency_sum += latency;
        metrics.request_count++;

        // 计算移动平均延迟
        if (metrics.request_count > 0) {
            metrics.avg_latency = metrics.latency_sum / metrics.request_count;
        }
    }

private:
    struct NodeMetrics {
        double latency_sum = 0.0;
        int request_count = 0;
        double avg_latency = 0.0;
    };

    double calculate_load_score(std::shared_ptr<ServerNode> node) {
        std::lock_guard<std::mutex> lock(mutex_);

        double connection_score = node->active_connections.load() * 0.3;
        double latency_score = node->avg_latency.load() * 0.3;
        double cpu_score = node->cpu_usage * 0.2;
        double memory_score = node->memory_usage * 0.1;
        double gpu_score = node->gpu_usage * 0.1;

        return connection_score + latency_score + cpu_score +
               memory_score + gpu_score;
    }

    std::unordered_map<std::string, NodeMetrics> node_metrics_;
    std::mutex mutex_;
};

// 负载均衡器
class LoadBalancer {
public:
    enum class Strategy {
        ROUND_ROBIN,
        LEAST_CONNECTION,
        WEIGHTED_ROUND_ROBIN,
        CONSISTENT_HASH,
        DYNAMIC
    };

    LoadBalancer(Strategy strategy = Strategy::ROUND_ROBIN) {
        set_strategy(strategy);
    }

    void set_strategy(Strategy strategy) {
        switch (strategy) {
            case Strategy::ROUND_ROBIN:
                strategy_ = std::make_unique<RoundRobinStrategy>();
                break;
            case Strategy::LEAST_CONNECTION:
                strategy_ = std::make_unique<LeastConnectionStrategy>();
                break;
            case Strategy::WEIGHTED_ROUND_ROBIN:
                strategy_ = std::make_unique<WeightedRoundRobinStrategy>();
                break;
            case Strategy::CONSISTENT_HASH:
                strategy_ = std::make_unique<ConsistentHashStrategy>();
                break;
            case Strategy::DYNAMIC:
                strategy_ = std::make_unique<DynamicLoadBalancerStrategy>();
                break;
        }
    }

    void add_node(std::shared_ptr<ServerNode> node) {
        std::lock_guard<std::mutex> lock(mutex_);
        nodes_.push_back(node);
    }

    void remove_node(const std::string& node_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        nodes_.erase(
            std::remove_if(nodes_.begin(), nodes_.end(),
                [&node_id](const std::shared_ptr<ServerNode>& node) {
                    return node->id == node_id;
                }),
            nodes_.end());
    }

    std::shared_ptr<ServerNode> select_node() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!strategy_) return nullptr;
        return strategy_->select(nodes_);
    }

    void update_node_metrics(const std::string& node_id, double latency) {
        if (strategy_) {
            strategy_->update_metrics(node_id, latency);
        }
    }

    std::vector<std::shared_ptr<ServerNode>> get_nodes() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return nodes_;
    }

private:
    std::vector<std::shared_ptr<ServerNode>> nodes_;
    std::unique_ptr<LoadBalancerStrategy> strategy_;
    mutable std::mutex mutex_;
};

} // namespace serving
} // namespace hala
