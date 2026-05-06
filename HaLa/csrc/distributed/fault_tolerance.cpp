#include "fault_tolerance.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <thread>
#include <filesystem>
#include <cstring>

namespace hala {
namespace distributed {

// CheckpointManager Implementation
CheckpointManager::CheckpointManager(std::shared_ptr<Backend> backend,
                                     const CheckpointConfig& config)
    : backend_(backend), config_(config) {

    // Create checkpoint directory if it doesn't exist
    std::filesystem::create_directories(config_.checkpoint_dir);
}

void CheckpointManager::save_checkpoint(int step, const std::vector<Tensor>& parameters,
                                       const std::unordered_map<std::string, Tensor>& optimizer_state) {
    int rank = backend_->get_rank();

    // Only rank 0 saves checkpoint (or all ranks for distributed checkpointing)
    if (rank != 0) return;

    std::string checkpoint_path = get_checkpoint_path(step);
    std::ofstream file(checkpoint_path, std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("Failed to open checkpoint file: " + checkpoint_path);
    }

    // Save number of parameters
    size_t num_params = parameters.size();
    file.write(reinterpret_cast<const char*>(&num_params), sizeof(num_params));

    // Save each parameter
    for (const auto& param : parameters) {
        auto shape = param.shape();
        size_t ndim = shape.size();
        file.write(reinterpret_cast<const char*>(&ndim), sizeof(ndim));
        file.write(reinterpret_cast<const char*>(shape.data()), ndim * sizeof(int));

        size_t size = param.size();
        file.write(reinterpret_cast<const char*>(param.data()), size * sizeof(float));
    }

    // Save optimizer state
    size_t num_states = optimizer_state.size();
    file.write(reinterpret_cast<const char*>(&num_states), sizeof(num_states));

    for (const auto& [name, tensor] : optimizer_state) {
        size_t name_len = name.size();
        file.write(reinterpret_cast<const char*>(&name_len), sizeof(name_len));
        file.write(name.data(), name_len);

        auto shape = tensor.shape();
        size_t ndim = shape.size();
        file.write(reinterpret_cast<const char*>(&ndim), sizeof(ndim));
        file.write(reinterpret_cast<const char*>(shape.data()), ndim * sizeof(int));

        size_t size = tensor.size();
        file.write(reinterpret_cast<const char*>(tensor.data()), size * sizeof(float));
    }

    file.close();

    // Cleanup old checkpoints
    cleanup_old_checkpoints();
}

bool CheckpointManager::load_checkpoint(int step, std::vector<Tensor>& parameters,
                                       std::unordered_map<std::string, Tensor>& optimizer_state) {
    std::string checkpoint_path = get_checkpoint_path(step);
    std::ifstream file(checkpoint_path, std::ios::binary);

    if (!file.is_open()) {
        return false;
    }

    // Load number of parameters
    size_t num_params;
    file.read(reinterpret_cast<char*>(&num_params), sizeof(num_params));

    parameters.resize(num_params);

    // Load each parameter
    for (size_t i = 0; i < num_params; ++i) {
        size_t ndim;
        file.read(reinterpret_cast<char*>(&ndim), sizeof(ndim));

        std::vector<int> shape(ndim);
        file.read(reinterpret_cast<char*>(shape.data()), ndim * sizeof(int));

        parameters[i] = Tensor(shape);
        size_t size = parameters[i].size();
        file.read(reinterpret_cast<char*>(parameters[i].data()), size * sizeof(float));
    }

    // Load optimizer state
    size_t num_states;
    file.read(reinterpret_cast<char*>(&num_states), sizeof(num_states));

    for (size_t i = 0; i < num_states; ++i) {
        size_t name_len;
        file.read(reinterpret_cast<char*>(&name_len), sizeof(name_len));

        std::string name(name_len, '\0');
        file.read(&name[0], name_len);

        size_t ndim;
        file.read(reinterpret_cast<char*>(&ndim), sizeof(ndim));

        std::vector<int> shape(ndim);
        file.read(reinterpret_cast<char*>(shape.data()), ndim * sizeof(int));

        Tensor tensor(shape);
        size_t size = tensor.size();
        file.read(reinterpret_cast<char*>(tensor.data()), size * sizeof(float));

        optimizer_state[name] = tensor;
    }

    file.close();

    // Broadcast to all ranks
    if (backend_->get_world_size() > 1) {
        for (auto& param : parameters) {
            backend_->broadcast(param, 0);
        }
    }

    return true;
}

int CheckpointManager::get_latest_checkpoint() const {
    auto checkpoints = list_checkpoints();
    if (checkpoints.empty()) {
        return -1;
    }
    return *std::max_element(checkpoints.begin(), checkpoints.end());
}

std::vector<int> CheckpointManager::list_checkpoints() const {
    std::vector<int> checkpoints;

    for (const auto& entry : std::filesystem::directory_iterator(config_.checkpoint_dir)) {
        if (entry.is_regular_file()) {
            std::string filename = entry.path().filename().string();
            if (filename.find("checkpoint_") == 0) {
                int step = std::stoi(filename.substr(11));
                checkpoints.push_back(step);
            }
        }
    }

    return checkpoints;
}

void CheckpointManager::cleanup_old_checkpoints() {
    auto checkpoints = list_checkpoints();

    if (checkpoints.size() <= static_cast<size_t>(config_.max_checkpoints)) {
        return;
    }

    std::sort(checkpoints.begin(), checkpoints.end());

    size_t num_to_delete = checkpoints.size() - config_.max_checkpoints;
    for (size_t i = 0; i < num_to_delete; ++i) {
        std::string path = get_checkpoint_path(checkpoints[i]);
        std::filesystem::remove(path);
    }
}

std::string CheckpointManager::get_checkpoint_path(int step) const {
    return config_.checkpoint_dir + "/checkpoint_" + std::to_string(step) + ".bin";
}

// FaultRecovery Implementation
FaultRecovery::FaultRecovery(std::shared_ptr<Backend> backend, const RecoveryConfig& config)
    : backend_(backend), config_(config), is_recovering_(false), retry_count_(0) {}

bool FaultRecovery::detect_fault() {
    // Simple fault detection - check if any rank is unresponsive
    try {
        backend_->barrier();
        return false;
    } catch (...) {
        return true;
    }
}

void FaultRecovery::handle_fault() {
    if (is_recovering_) return;

    is_recovering_ = true;

    while (retry_count_ < config_.max_retries) {
        try {
            execute_recovery();
            is_recovering_ = false;
            retry_count_ = 0;
            return;
        } catch (...) {
            retry_count_++;
            std::this_thread::sleep_for(std::chrono::milliseconds(config_.retry_delay_ms));
        }
    }

    throw std::runtime_error("Failed to recover after " + std::to_string(config_.max_retries) + " retries");
}

void FaultRecovery::register_recovery_callback(std::function<void()> callback) {
    recovery_callbacks_.push_back(callback);
}

void FaultRecovery::execute_recovery() {
    for (auto& callback : recovery_callbacks_) {
        callback();
    }
}

// ElasticTraining Implementation
ElasticTraining::ElasticTraining(std::shared_ptr<Backend> backend, const ElasticConfig& config)
    : backend_(backend), config_(config) {

    // Initialize with current world size
    for (int i = 0; i < backend_->get_world_size(); ++i) {
        active_workers_.push_back(i);
        worker_loads_[i] = 0.0f;
    }
}

void ElasticTraining::add_worker(int rank) {
    active_workers_.push_back(rank);
    worker_loads_[rank] = 0.0f;
    rebalance_workload();
}

void ElasticTraining::remove_worker(int rank) {
    auto it = std::find(active_workers_.begin(), active_workers_.end(), rank);
    if (it != active_workers_.end()) {
        active_workers_.erase(it);
        worker_loads_.erase(rank);
        rebalance_workload();
    }
}

void ElasticTraining::rebalance_workload() {
    redistribute_data();
    synchronize_state();
}

bool ElasticTraining::should_scale_up() const {
    if (!config_.auto_scale) return false;
    if (active_workers_.size() >= static_cast<size_t>(config_.max_workers)) return false;

    // Check if average load is above threshold
    float avg_load = 0.0f;
    for (int rank : active_workers_) {
        avg_load += worker_loads_.at(rank);
    }
    avg_load /= active_workers_.size();

    return avg_load > config_.scale_up_threshold;
}

bool ElasticTraining::should_scale_down() const {
    if (!config_.auto_scale) return false;
    if (active_workers_.size() <= static_cast<size_t>(config_.min_workers)) return false;

    // Check if average load is below threshold
    float avg_load = 0.0f;
    for (int rank : active_workers_) {
        avg_load += worker_loads_.at(rank);
    }
    avg_load /= active_workers_.size();

    return avg_load < config_.scale_down_threshold;
}

void ElasticTraining::redistribute_data() {
    // Redistribute data among active workers
}

void ElasticTraining::synchronize_state() {
    // Synchronize model state across all workers
    backend_->barrier();
}

// NodeHealthMonitor Implementation
NodeHealthMonitor::NodeHealthMonitor(std::shared_ptr<Backend> backend, const MonitorConfig& config)
    : backend_(backend), config_(config), is_monitoring_(false) {}

void NodeHealthMonitor::start_monitoring() {
    if (is_monitoring_) return;

    is_monitoring_ = true;
    std::thread(&NodeHealthMonitor::monitoring_loop, this).detach();
}

void NodeHealthMonitor::stop_monitoring() {
    is_monitoring_ = false;
}

bool NodeHealthMonitor::is_node_healthy(int rank) const {
    auto it = node_metrics_.find(rank);
    if (it == node_metrics_.end()) return false;

    const auto& metrics = it->second;

    // Check if node has exceeded thresholds
    if (metrics.cpu_usage > config_.cpu_threshold) return false;
    if (metrics.memory_usage > config_.memory_threshold) return false;
    if (metrics.gpu_usage > config_.gpu_threshold) return false;

    // Check if heartbeat is recent
    auto now = std::chrono::system_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - metrics.last_heartbeat).count();

    return elapsed < config_.timeout_ms;
}

NodeHealthMonitor::HealthMetrics NodeHealthMonitor::get_node_metrics(int rank) const {
    auto it = node_metrics_.find(rank);
    if (it != node_metrics_.end()) {
        return it->second;
    }
    return HealthMetrics{};
}

std::vector<int> NodeHealthMonitor::get_unhealthy_nodes() const {
    std::vector<int> unhealthy;

    for (int i = 0; i < backend_->get_world_size(); ++i) {
        if (!is_node_healthy(i)) {
            unhealthy.push_back(i);
        }
    }

    return unhealthy;
}

void NodeHealthMonitor::send_heartbeat() {
    collect_local_metrics();
}

void NodeHealthMonitor::receive_heartbeat(int rank) {
    node_metrics_[rank].last_heartbeat = std::chrono::system_clock::now();
}

void NodeHealthMonitor::monitoring_loop() {
    while (is_monitoring_) {
        send_heartbeat();
        check_node_timeouts();
        std::this_thread::sleep_for(std::chrono::milliseconds(config_.heartbeat_interval_ms));
    }
}

void NodeHealthMonitor::collect_local_metrics() {
    int rank = backend_->get_rank();
    auto& metrics = node_metrics_[rank];

    // Collect metrics (simplified)
    metrics.cpu_usage = 0.5f;
    metrics.memory_usage = 0.6f;
    metrics.gpu_usage = 0.7f;
    metrics.network_bandwidth = 1000.0f;
    metrics.last_heartbeat = std::chrono::system_clock::now();
}

void NodeHealthMonitor::check_node_timeouts() {
    auto now = std::chrono::system_clock::now();

    for (auto& [rank, metrics] : node_metrics_) {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - metrics.last_heartbeat).count();

        if (elapsed > config_.timeout_ms) {
            metrics.num_failures++;
        }
    }
}

// RedundantComputation Implementation
RedundantComputation::RedundantComputation(std::shared_ptr<Backend> backend,
                                           const RedundancyConfig& config)
    : backend_(backend), config_(config) {}

void RedundantComputation::replicate_computation(
    std::function<Tensor(const Tensor&)> compute_fn,
    const Tensor& input, Tensor& output) {

    std::vector<int> replica_ranks;
    assign_replicas(replica_ranks);

    std::vector<Tensor> results;

    // Each replica computes the result
    for (int rank : replica_ranks) {
        if (backend_->get_rank() == rank) {
            Tensor result = compute_fn(input);
            results.push_back(result);
        }
    }

    // Verify and aggregate results
    if (config_.verify_results) {
        if (!verify_computation(results)) {
            throw std::runtime_error("Computation verification failed");
        }
    }

    output = aggregate_results(results);
}

bool RedundantComputation::verify_computation(const std::vector<Tensor>& results) {
    if (results.size() < 2) return true;

    const Tensor& reference = results[0];
    const float* ref_data = static_cast<const float*>(reference.data());
    size_t size = reference.size();

    for (size_t i = 1; i < results.size(); ++i) {
        const float* data = static_cast<const float*>(results[i].data());

        for (size_t j = 0; j < size; ++j) {
            if (std::abs(ref_data[j] - data[j]) > config_.tolerance) {
                return false;
            }
        }
    }

    return true;
}

void RedundantComputation::assign_replicas(std::vector<int>& replica_ranks) {
    int world_size = backend_->get_world_size();
    int num_replicas = std::min(config_.replication_factor, world_size);

    for (int i = 0; i < num_replicas; ++i) {
        replica_ranks.push_back(i);
    }
}

Tensor RedundantComputation::aggregate_results(const std::vector<Tensor>& results) {
    if (results.empty()) {
        throw std::runtime_error("No results to aggregate");
    }

    // Simple averaging
    Tensor output = results[0];
    float* out_data = static_cast<float*>(output.data());
    size_t size = output.size();

    for (size_t i = 1; i < results.size(); ++i) {
        const float* data = static_cast<const float*>(results[i].data());
        for (size_t j = 0; j < size; ++j) {
            out_data[j] += data[j];
        }
    }

    float scale = 1.0f / results.size();
    for (size_t i = 0; i < size; ++i) {
        out_data[i] *= scale;
    }

    return output;
}

// CheckpointCompressor Implementation
CheckpointCompressor::CheckpointCompressor(CompressionType type)
    : type_(type), compressed_size_(0), original_size_(0) {}

void CheckpointCompressor::compress(const std::vector<Tensor>& tensors,
                                    std::vector<char>& compressed) {
    switch (type_) {
        case CompressionType::NONE:
            // No compression
            break;
        case CompressionType::GZIP:
            compress_gzip(tensors, compressed);
            break;
        case CompressionType::ZSTD:
            compress_zstd(tensors, compressed);
            break;
        case CompressionType::QUANTIZATION:
            compress_quantize(tensors, compressed);
            break;
    }
}

void CheckpointCompressor::decompress(const std::vector<char>& compressed,
                                      std::vector<Tensor>& tensors) {
    // Decompression implementation
}

float CheckpointCompressor::get_compression_ratio() const {
    if (original_size_ == 0) return 1.0f;
    return static_cast<float>(compressed_size_) / original_size_;
}

void CheckpointCompressor::compress_gzip(const std::vector<Tensor>& tensors,
                                         std::vector<char>& compressed) {
    // Simplified - would use actual gzip library
}

void CheckpointCompressor::compress_zstd(const std::vector<Tensor>& tensors,
                                         std::vector<char>& compressed) {
    // Simplified - would use actual zstd library
}

void CheckpointCompressor::compress_quantize(const std::vector<Tensor>& tensors,
                                             std::vector<char>& compressed) {
    // Simplified quantization
}

// DistributedSnapshot Implementation
DistributedSnapshot::DistributedSnapshot(std::shared_ptr<Backend> backend,
                                         const SnapshotConfig& config)
    : backend_(backend), config_(config) {
    std::filesystem::create_directories(config_.snapshot_dir);
}

void DistributedSnapshot::take_snapshot(int step, const std::vector<Tensor>& parameters) {
    if (config_.coordinated) {
        take_coordinated_snapshot(step, parameters);
    } else if (config_.incremental) {
        take_incremental_snapshot(step, parameters);
    } else {
        // Regular snapshot
        take_coordinated_snapshot(step, parameters);
    }
}

bool DistributedSnapshot::restore_snapshot(int step, std::vector<Tensor>& parameters) {
    // Restore snapshot implementation
    return true;
}

void DistributedSnapshot::take_coordinated_snapshot(int step,
                                                    const std::vector<Tensor>& parameters) {
    coordinate_snapshot();

    // Each rank saves its portion
    int rank = backend_->get_rank();
    std::string path = config_.snapshot_dir + "/snapshot_" + std::to_string(step) +
                      "_rank_" + std::to_string(rank) + ".bin";

    std::ofstream file(path, std::ios::binary);
    for (const auto& param : parameters) {
        size_t size = param.size();
        file.write(reinterpret_cast<const char*>(param.data()), size * sizeof(float));
    }
    file.close();
}

void DistributedSnapshot::take_incremental_snapshot(int step,
                                                    const std::vector<Tensor>& parameters) {
    if (previous_snapshots_.find(step - 1) != previous_snapshots_.end()) {
        std::vector<Tensor> delta;
        compute_delta(parameters, previous_snapshots_[step - 1], delta);

        // Save delta
        int rank = backend_->get_rank();
        std::string path = config_.snapshot_dir + "/delta_" + std::to_string(step) +
                          "_rank_" + std::to_string(rank) + ".bin";

        std::ofstream file(path, std::ios::binary);
        for (const auto& d : delta) {
            size_t size = d.size();
            file.write(reinterpret_cast<const char*>(d.data()), size * sizeof(float));
        }
        file.close();
    } else {
        take_coordinated_snapshot(step, parameters);
    }

    previous_snapshots_[step] = parameters;
}

void DistributedSnapshot::coordinate_snapshot() {
    backend_->barrier();
}

void DistributedSnapshot::compute_delta(const std::vector<Tensor>& current,
                                        const std::vector<Tensor>& previous,
                                        std::vector<Tensor>& delta) {
    delta.resize(current.size());

    for (size_t i = 0; i < current.size(); ++i) {
        delta[i] = Tensor(current[i].shape());

        const float* curr_data = static_cast<const float*>(current[i].data());
        const float* prev_data = static_cast<const float*>(previous[i].data());
        float* delta_data = static_cast<float*>(delta[i].data());

        size_t size = current[i].size();
        for (size_t j = 0; j < size; ++j) {
            delta_data[j] = curr_data[j] - prev_data[j];
        }
    }
}

}} // namespace hala::distributed
