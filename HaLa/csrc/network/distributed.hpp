#pragma once

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <map>
#include <chrono>

namespace hala {
namespace network {

enum class TaskStatus {
    PENDING,
    RUNNING,
    COMPLETED,
    FAILED,
    CANCELLED
};

enum class TaskPriority {
    LOW,
    NORMAL,
    HIGH,
    CRITICAL
};

class Task {
public:
    using TaskId = uint64_t;
    using TaskFunction = std::function<void()>;

    Task(TaskId id, TaskFunction func, TaskPriority priority = TaskPriority::NORMAL);

    TaskId getId() const { return id_; }
    TaskStatus getStatus() const { return status_; }
    TaskPriority getPriority() const { return priority_; }
    const std::string& getResult() const { return result_; }
    const std::string& getError() const { return error_; }

    void execute();
    void cancel();

    void setResult(const std::string& result) { result_ = result; }
    void setError(const std::string& error) { error_ = error; }

private:
    TaskId id_;
    TaskFunction func_;
    TaskPriority priority_;
    TaskStatus status_;
    std::string result_;
    std::string error_;
    std::chrono::steady_clock::time_point created_time_;
    std::chrono::steady_clock::time_point start_time_;
    std::chrono::steady_clock::time_point end_time_;
};

class WorkerNode {
public:
    using NodeId = std::string;

    WorkerNode(const NodeId& id, const std::string& address, uint16_t port);

    const NodeId& getId() const { return id_; }
    const std::string& getAddress() const { return address_; }
    uint16_t getPort() const { return port_; }
    bool isAlive() const { return alive_; }
    size_t getLoad() const { return current_load_; }
    size_t getCapacity() const { return capacity_; }

    void setAlive(bool alive) { alive_ = alive; }
    void setLoad(size_t load) { current_load_ = load; }
    void setCapacity(size_t capacity) { capacity_ = capacity; }
    void updateHeartbeat();

    std::chrono::steady_clock::time_point getLastHeartbeat() const { return last_heartbeat_; }

private:
    NodeId id_;
    std::string address_;
    uint16_t port_;
    bool alive_;
    size_t current_load_;
    size_t capacity_;
    std::chrono::steady_clock::time_point last_heartbeat_;
};

class LoadBalancer {
public:
    enum class Strategy {
        ROUND_ROBIN,
        LEAST_CONNECTIONS,
        WEIGHTED_ROUND_ROBIN,
        RANDOM
    };

    LoadBalancer(Strategy strategy = Strategy::LEAST_CONNECTIONS);

    void addNode(std::shared_ptr<WorkerNode> node);
    void removeNode(const WorkerNode::NodeId& id);
    std::shared_ptr<WorkerNode> selectNode();
    void updateNodeLoad(const WorkerNode::NodeId& id, size_t load);

    size_t getNodeCount() const { return nodes_.size(); }

private:
    Strategy strategy_;
    std::vector<std::shared_ptr<WorkerNode>> nodes_;
    size_t round_robin_index_;
};

class TaskScheduler {
public:
    TaskScheduler();
    ~TaskScheduler();

    Task::TaskId submitTask(Task::TaskFunction func, TaskPriority priority = TaskPriority::NORMAL);
    bool cancelTask(Task::TaskId id);
    TaskStatus getTaskStatus(Task::TaskId id);
    std::string getTaskResult(Task::TaskId id);

    void start();
    void stop();
    void waitAll();

    void setMaxWorkers(size_t count) { max_workers_ = count; }
    size_t getPendingTaskCount() const;
    size_t getRunningTaskCount() const;

private:
    void workerThread();
    std::shared_ptr<Task> getNextTask();

    bool running_;
    size_t max_workers_;
    Task::TaskId next_task_id_;
    std::map<Task::TaskId, std::shared_ptr<Task>> tasks_;
    std::vector<std::shared_ptr<Task>> pending_tasks_;
    std::vector<std::thread> workers_;
};

class DistributedScheduler {
public:
    DistributedScheduler();
    ~DistributedScheduler();

    void addWorkerNode(const std::string& id, const std::string& address, uint16_t port);
    void removeWorkerNode(const std::string& id);

    Task::TaskId submitTask(Task::TaskFunction func, TaskPriority priority = TaskPriority::NORMAL);
    bool cancelTask(Task::TaskId id);
    TaskStatus getTaskStatus(Task::TaskId id);
    std::string getTaskResult(Task::TaskId id);

    void start();
    void stop();

    void setLoadBalancerStrategy(LoadBalancer::Strategy strategy);
    void setHeartbeatInterval(std::chrono::milliseconds interval) { heartbeat_interval_ = interval; }
    void setHeartbeatTimeout(std::chrono::milliseconds timeout) { heartbeat_timeout_ = timeout; }

private:
    void heartbeatThread();
    void checkNodeHealth();
    void redistributeTasks();

    bool running_;
    std::unique_ptr<LoadBalancer> load_balancer_;
    std::unique_ptr<TaskScheduler> local_scheduler_;
    std::map<std::string, std::shared_ptr<WorkerNode>> nodes_;
    std::chrono::milliseconds heartbeat_interval_;
    std::chrono::milliseconds heartbeat_timeout_;
    std::thread heartbeat_thread_;
};

class ResultAggregator {
public:
    using AggregateFunction = std::function<std::string(const std::vector<std::string>&)>;

    ResultAggregator();

    void addResult(Task::TaskId task_id, const std::string& result);
    std::string aggregate(const std::vector<Task::TaskId>& task_ids, AggregateFunction func);
    void clear();

private:
    std::map<Task::TaskId, std::string> results_;
};

} // namespace network
} // namespace hala
