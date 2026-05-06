#include "distributed.hpp"
#include <algorithm>
#include <random>
#include <mutex>
#include <condition_variable>

namespace hala {
namespace network {

Task::Task(TaskId id, TaskFunction func, TaskPriority priority)
    : id_(id), func_(func), priority_(priority), status_(TaskStatus::PENDING),
      created_time_(std::chrono::steady_clock::now()) {
}

void Task::execute() {
    status_ = TaskStatus::RUNNING;
    start_time_ = std::chrono::steady_clock::now();

    try {
        func_();
        status_ = TaskStatus::COMPLETED;
    } catch (const std::exception& e) {
        status_ = TaskStatus::FAILED;
        error_ = e.what();
    }

    end_time_ = std::chrono::steady_clock::now();
}

void Task::cancel() {
    if (status_ == TaskStatus::PENDING || status_ == TaskStatus::RUNNING) {
        status_ = TaskStatus::CANCELLED;
    }
}

WorkerNode::WorkerNode(const NodeId& id, const std::string& address, uint16_t port)
    : id_(id), address_(address), port_(port), alive_(true),
      current_load_(0), capacity_(100),
      last_heartbeat_(std::chrono::steady_clock::now()) {
}

void WorkerNode::updateHeartbeat() {
    last_heartbeat_ = std::chrono::steady_clock::now();
    alive_ = true;
}

LoadBalancer::LoadBalancer(Strategy strategy)
    : strategy_(strategy), round_robin_index_(0) {
}

void LoadBalancer::addNode(std::shared_ptr<WorkerNode> node) {
    nodes_.push_back(node);
}

void LoadBalancer::removeNode(const WorkerNode::NodeId& id) {
    nodes_.erase(
        std::remove_if(nodes_.begin(), nodes_.end(),
                      [&id](const auto& node) { return node->getId() == id; }),
        nodes_.end()
    );
}

std::shared_ptr<WorkerNode> LoadBalancer::selectNode() {
    if (nodes_.empty()) {
        return nullptr;
    }

    std::vector<std::shared_ptr<WorkerNode>> alive_nodes;
    for (const auto& node : nodes_) {
        if (node->isAlive()) {
            alive_nodes.push_back(node);
        }
    }

    if (alive_nodes.empty()) {
        return nullptr;
    }

    switch (strategy_) {
        case Strategy::ROUND_ROBIN: {
            auto node = alive_nodes[round_robin_index_ % alive_nodes.size()];
            round_robin_index_++;
            return node;
        }

        case Strategy::LEAST_CONNECTIONS: {
            return *std::min_element(alive_nodes.begin(), alive_nodes.end(),
                [](const auto& a, const auto& b) {
                    return a->getLoad() < b->getLoad();
                });
        }

        case Strategy::RANDOM: {
            static std::random_device rd;
            static std::mt19937 gen(rd());
            std::uniform_int_distribution<> dis(0, alive_nodes.size() - 1);
            return alive_nodes[dis(gen)];
        }

        case Strategy::WEIGHTED_ROUND_ROBIN: {
            return *std::min_element(alive_nodes.begin(), alive_nodes.end(),
                [](const auto& a, const auto& b) {
                    double load_a = static_cast<double>(a->getLoad()) / a->getCapacity();
                    double load_b = static_cast<double>(b->getLoad()) / b->getCapacity();
                    return load_a < load_b;
                });
        }

        default:
            return alive_nodes[0];
    }
}

void LoadBalancer::updateNodeLoad(const WorkerNode::NodeId& id, size_t load) {
    for (auto& node : nodes_) {
        if (node->getId() == id) {
            node->setLoad(load);
            break;
        }
    }
}

TaskScheduler::TaskScheduler()
    : running_(false), max_workers_(std::thread::hardware_concurrency()), next_task_id_(1) {
}

TaskScheduler::~TaskScheduler() {
    stop();
}

Task::TaskId TaskScheduler::submitTask(Task::TaskFunction func, TaskPriority priority) {
    Task::TaskId id = next_task_id_++;
    auto task = std::make_shared<Task>(id, func, priority);
    tasks_[id] = task;
    pending_tasks_.push_back(task);

    std::sort(pending_tasks_.begin(), pending_tasks_.end(),
        [](const auto& a, const auto& b) {
            return static_cast<int>(a->getPriority()) > static_cast<int>(b->getPriority());
        });

    return id;
}

bool TaskScheduler::cancelTask(Task::TaskId id) {
    auto it = tasks_.find(id);
    if (it != tasks_.end()) {
        it->second->cancel();
        return true;
    }
    return false;
}

TaskStatus TaskScheduler::getTaskStatus(Task::TaskId id) {
    auto it = tasks_.find(id);
    return (it != tasks_.end()) ? it->second->getStatus() : TaskStatus::FAILED;
}

std::string TaskScheduler::getTaskResult(Task::TaskId id) {
    auto it = tasks_.find(id);
    return (it != tasks_.end()) ? it->second->getResult() : "";
}

void TaskScheduler::start() {
    running_ = true;
    for (size_t i = 0; i < max_workers_; ++i) {
        workers_.emplace_back(&TaskScheduler::workerThread, this);
    }
}

void TaskScheduler::stop() {
    running_ = false;
    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
    workers_.clear();
}

void TaskScheduler::waitAll() {
    while (!pending_tasks_.empty() || getRunningTaskCount() > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

size_t TaskScheduler::getPendingTaskCount() const {
    return pending_tasks_.size();
}

size_t TaskScheduler::getRunningTaskCount() const {
    size_t count = 0;
    for (const auto& [id, task] : tasks_) {
        if (task->getStatus() == TaskStatus::RUNNING) {
            count++;
        }
    }
    return count;
}

void TaskScheduler::workerThread() {
    while (running_) {
        auto task = getNextTask();
        if (task) {
            task->execute();
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
}

std::shared_ptr<Task> TaskScheduler::getNextTask() {
    if (pending_tasks_.empty()) {
        return nullptr;
    }

    auto task = pending_tasks_.front();
    pending_tasks_.erase(pending_tasks_.begin());
    return task;
}

DistributedScheduler::DistributedScheduler()
    : running_(false),
      load_balancer_(std::make_unique<LoadBalancer>()),
      local_scheduler_(std::make_unique<TaskScheduler>()),
      heartbeat_interval_(std::chrono::seconds(5)),
      heartbeat_timeout_(std::chrono::seconds(15)) {
}

DistributedScheduler::~DistributedScheduler() {
    stop();
}

void DistributedScheduler::addWorkerNode(const std::string& id, const std::string& address, uint16_t port) {
    auto node = std::make_shared<WorkerNode>(id, address, port);
    nodes_[id] = node;
    load_balancer_->addNode(node);
}

void DistributedScheduler::removeWorkerNode(const std::string& id) {
    load_balancer_->removeNode(id);
    nodes_.erase(id);
}

Task::TaskId DistributedScheduler::submitTask(Task::TaskFunction func, TaskPriority priority) {
    auto node = load_balancer_->selectNode();
    if (node) {
        // In a real implementation, send task to remote node
        // For now, execute locally
        return local_scheduler_->submitTask(func, priority);
    }
    return local_scheduler_->submitTask(func, priority);
}

bool DistributedScheduler::cancelTask(Task::TaskId id) {
    return local_scheduler_->cancelTask(id);
}

TaskStatus DistributedScheduler::getTaskStatus(Task::TaskId id) {
    return local_scheduler_->getTaskStatus(id);
}

std::string DistributedScheduler::getTaskResult(Task::TaskId id) {
    return local_scheduler_->getTaskResult(id);
}

void DistributedScheduler::start() {
    running_ = true;
    local_scheduler_->start();
    heartbeat_thread_ = std::thread(&DistributedScheduler::heartbeatThread, this);
}

void DistributedScheduler::stop() {
    running_ = false;
    if (heartbeat_thread_.joinable()) {
        heartbeat_thread_.join();
    }
    local_scheduler_->stop();
}

void DistributedScheduler::setLoadBalancerStrategy(LoadBalancer::Strategy strategy) {
    load_balancer_ = std::make_unique<LoadBalancer>(strategy);
    for (const auto& [id, node] : nodes_) {
        load_balancer_->addNode(node);
    }
}

void DistributedScheduler::heartbeatThread() {
    while (running_) {
        checkNodeHealth();
        std::this_thread::sleep_for(heartbeat_interval_);
    }
}

void DistributedScheduler::checkNodeHealth() {
    auto now = std::chrono::steady_clock::now();
    for (auto& [id, node] : nodes_) {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - node->getLastHeartbeat());
        if (elapsed > heartbeat_timeout_) {
            node->setAlive(false);
            redistributeTasks();
        }
    }
}

void DistributedScheduler::redistributeTasks() {
    // In a real implementation, redistribute tasks from failed nodes
}

ResultAggregator::ResultAggregator() = default;

void ResultAggregator::addResult(Task::TaskId task_id, const std::string& result) {
    results_[task_id] = result;
}

std::string ResultAggregator::aggregate(const std::vector<Task::TaskId>& task_ids,
                                       AggregateFunction func) {
    std::vector<std::string> results;
    for (auto id : task_ids) {
        auto it = results_.find(id);
        if (it != results_.end()) {
            results.push_back(it->second);
        }
    }
    return func(results);
}

void ResultAggregator::clear() {
    results_.clear();
}

} // namespace network
} // namespace hala
