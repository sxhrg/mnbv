#ifndef HALA_DISTRIBUTED_FAULT_TOLERANCE_H
#define HALA_DISTRIBUTED_FAULT_TOLERANCE_H

#include "backend.h"
#include "../core/tensor.h"
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>
#include <chrono>
#include <functional>

namespace hala {
namespace distributed {

// Checkpoint Manager
class CheckpointManager {
public:
    struct CheckpointConfig {
        std::string checkpoint_dir;
        int save_interval;
        int max_checkpoints;
        bool async_save;
        bool compress;
    };

    CheckpointManager(std::shared_ptr<Backend> backend, const CheckpointConfig& config);

    void save_checkpoint(int step, const std::vector<Tensor>& parameters,
                        const std::unordered_map<std::string, Tensor>& optimizer_state);

    bool load_checkpoint(int step, std::vector<Tensor>& parameters,
                        std::unordered_map<std::string, Tensor>& optimizer_state);

    int get_latest_checkpoint() const;
    std::vector<int> list_checkpoints() const;
    void cleanup_old_checkpoints();

private:
    std::shared_ptr<Backend> backend_;
    CheckpointConfig config_;

    std::string get_checkpoint_path(int step) const;
    void save_metadata(int step, size_t num_params);
    bool load_metadata(int step, size_t& num_params);
};

// Fault Recovery
class FaultRecovery {
public:
    enum class RecoveryStrategy {
        RESTART,
        CHECKPOINT_RESTORE,
        REDUNDANT_COMPUTATION
    };

    struct RecoveryConfig {
        RecoveryStrategy strategy;
        int max_retries;
        int retry_delay_ms;
        bool auto_recovery;
    };

    FaultRecovery(std::shared_ptr<Backend> backend, const RecoveryConfig& config);

    bool detect_fault();
    void handle_fault();
    void register_recovery_callback(std::function<void()> callback);

    bool is_recovering() const { return is_recovering_; }
    int get_retry_count() const { return retry_count_; }

private:
    std::shared_ptr<Backend> backend_;
    RecoveryConfig config_;
    bool is_recovering_;
    int retry_count_;
    std::vector<std::function<void()>> recovery_callbacks_;

    void execute_recovery();
};

// Elastic Training
class ElasticTraining {
public:
    struct ElasticConfig {
        int min_workers;
        int max_workers;
        int scale_up_threshold;
        int scale_down_threshold;
        bool auto_scale;
    };

    ElasticTraining(std::shared_ptr<Backend> backend, const ElasticConfig& config);

    void add_worker(int rank);
    void remove_worker(int rank);
    void rebalance_workload();

    bool should_scale_up() const;
    bool should_scale_down() const;

    int get_num_workers() const { return active_workers_.size(); }
    const std::vector<int>& get_active_workers() const { return active_workers_; }

private:
    std::shared_ptr<Backend> backend_;
    ElasticConfig config_;
    std::vector<int> active_workers_;
    std::unordered_map<int, float> worker_loads_;

    void redistribute_data();
    void synchronize_state();
};

// Node Health Monitor
class NodeHealthMonitor {
public:
    struct HealthMetrics {
        float cpu_usage;
        float memory_usage;
        float gpu_usage;
        float network_bandwidth;
        int num_failures;
        std::chrono::system_clock::time_point last_heartbeat;
    };

    struct MonitorConfig {
        int heartbeat_interval_ms;
        int timeout_ms;
        float cpu_threshold;
        float memory_threshold;
        float gpu_threshold;
    };

    NodeHealthMonitor(std::shared_ptr<Backend> backend, const MonitorConfig& config);

    void start_monitoring();
    void stop_monitoring();

    bool is_node_healthy(int rank) const;
    HealthMetrics get_node_metrics(int rank) const;
    std::vector<int> get_unhealthy_nodes() const;

    void send_heartbeat();
    void receive_heartbeat(int rank);

private:
    std::shared_ptr<Backend> backend_;
    MonitorConfig config_;
    bool is_monitoring_;
    std::unordered_map<int, HealthMetrics> node_metrics_;

    void monitoring_loop();
    void collect_local_metrics();
    void check_node_timeouts();
};

// Redundant Computation
class RedundantComputation {
public:
    struct RedundancyConfig {
        int replication_factor;
        bool verify_results;
        float tolerance;
    };

    RedundantComputation(std::shared_ptr<Backend> backend, const RedundancyConfig& config);

    void replicate_computation(std::function<Tensor(const Tensor&)> compute_fn,
                              const Tensor& input, Tensor& output);

    bool verify_computation(const std::vector<Tensor>& results);

private:
    std::shared_ptr<Backend> backend_;
    RedundancyConfig config_;

    void assign_replicas(std::vector<int>& replica_ranks);
    Tensor aggregate_results(const std::vector<Tensor>& results);
};

// Checkpoint Compression
class CheckpointCompressor {
public:
    enum class CompressionType {
        NONE,
        GZIP,
        ZSTD,
        QUANTIZATION
    };

    CheckpointCompressor(CompressionType type);

    void compress(const std::vector<Tensor>& tensors, std::vector<char>& compressed);
    void decompress(const std::vector<char>& compressed, std::vector<Tensor>& tensors);

    size_t get_compressed_size() const { return compressed_size_; }
    size_t get_original_size() const { return original_size_; }
    float get_compression_ratio() const;

private:
    CompressionType type_;
    size_t compressed_size_;
    size_t original_size_;

    void compress_gzip(const std::vector<Tensor>& tensors, std::vector<char>& compressed);
    void compress_zstd(const std::vector<Tensor>& tensors, std::vector<char>& compressed);
    void compress_quantize(const std::vector<Tensor>& tensors, std::vector<char>& compressed);
};

// Distributed Snapshot
class DistributedSnapshot {
public:
    struct SnapshotConfig {
        std::string snapshot_dir;
        bool coordinated;
        bool incremental;
    };

    DistributedSnapshot(std::shared_ptr<Backend> backend, const SnapshotConfig& config);

    void take_snapshot(int step, const std::vector<Tensor>& parameters);
    bool restore_snapshot(int step, std::vector<Tensor>& parameters);

    void take_coordinated_snapshot(int step, const std::vector<Tensor>& parameters);
    void take_incremental_snapshot(int step, const std::vector<Tensor>& parameters);

private:
    std::shared_ptr<Backend> backend_;
    SnapshotConfig config_;
    std::unordered_map<int, std::vector<Tensor>> previous_snapshots_;

    void coordinate_snapshot();
    void compute_delta(const std::vector<Tensor>& current,
                      const std::vector<Tensor>& previous,
                      std::vector<Tensor>& delta);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_FAULT_TOLERANCE_H
