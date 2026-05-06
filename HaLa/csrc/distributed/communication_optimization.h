#ifndef HALA_DISTRIBUTED_COMMUNICATION_OPTIMIZATION_H
#define HALA_DISTRIBUTED_COMMUNICATION_OPTIMIZATION_H

#include "backend.h"
#include "../core/tensor.h"
#include <memory>
#include <vector>
#include <queue>
#include <unordered_map>
#include <chrono>

namespace hala {
namespace distributed {

// Communication Scheduler
class CommunicationScheduler {
public:
    enum class Priority {
        HIGH,
        MEDIUM,
        LOW
    };

    struct CommTask {
        int task_id;
        Tensor* tensor;
        ReduceOp op;
        Priority priority;
        std::chrono::system_clock::time_point deadline;
        std::function<void()> callback;
    };

    struct Config {
        int max_concurrent_ops;
        bool priority_scheduling;
        bool deadline_scheduling;
        size_t buffer_size_mb;
    };

    CommunicationScheduler(std::shared_ptr<Backend> backend, const Config& config);

    int schedule_all_reduce(Tensor& tensor, ReduceOp op, Priority priority = Priority::MEDIUM);
    int schedule_broadcast(Tensor& tensor, int root, Priority priority = Priority::MEDIUM);

    void set_deadline(int task_id, std::chrono::milliseconds deadline);
    void cancel_task(int task_id);

    void execute_scheduled_tasks();
    bool is_task_complete(int task_id) const;
    void wait_for_task(int task_id);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    std::priority_queue<CommTask> task_queue_;
    std::unordered_map<int, std::shared_ptr<CommunicationRequest>> active_tasks_;
    int next_task_id_;

    void execute_task(const CommTask& task);
    bool can_execute_more_tasks() const;
};

// Topology-Aware Communication
class TopologyAwareCommunication {
public:
    struct NodeInfo {
        int rank;
        int numa_node;
        int socket;
        int pcie_switch;
        std::vector<int> neighbors;
        float bandwidth_to_neighbor;
    };

    struct Config {
        bool auto_detect_topology;
        bool optimize_for_nvlink;
        bool optimize_for_infiniband;
        int num_numa_nodes;
    };

    TopologyAwareCommunication(std::shared_ptr<Backend> backend, const Config& config);

    void detect_topology();
    void build_communication_groups();

    void all_reduce_topology_aware(Tensor& tensor, ReduceOp op);
    void broadcast_topology_aware(Tensor& tensor, int root);

    const std::vector<NodeInfo>& get_topology() const { return topology_; }
    float estimate_communication_time(int src, int dst, size_t data_size);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    std::vector<NodeInfo> topology_;
    std::vector<std::vector<int>> communication_groups_;

    void detect_numa_topology();
    void detect_pcie_topology();
    void detect_network_topology();

    void optimize_ring_order(std::vector<int>& ring_order);
    void optimize_tree_structure(std::vector<std::vector<int>>& tree);
};

// NCCL Optimization
class NCCLOptimizer {
public:
    struct Config {
        bool use_graph_capture;
        bool use_kernel_fusion;
        int num_streams;
        size_t buffer_size;
        bool enable_p2p;
        bool enable_sharp;  // Scalable Hierarchical Aggregation and Reduction Protocol
    };

    NCCLOptimizer(std::shared_ptr<Backend> backend, const Config& config);

    void optimize_all_reduce(Tensor& tensor, ReduceOp op);
    void optimize_all_gather(const Tensor& send_tensor, std::vector<Tensor>& recv_tensors);

    void enable_graph_capture();
    void disable_graph_capture();

    void fuse_operations(const std::vector<Tensor*>& tensors, ReduceOp op);

    void tune_parameters();
    void benchmark_operations();

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    bool graph_capture_enabled_;

    struct PerformanceMetrics {
        float avg_latency_ms;
        float avg_bandwidth_gbps;
        int optimal_chunk_size;
    };

    PerformanceMetrics metrics_;

    void select_optimal_algorithm(size_t data_size);
    void configure_streams();
};

// Bandwidth-Adaptive Communication
class BandwidthAdaptiveCommunication {
public:
    struct Config {
        float target_bandwidth_gbps;
        bool auto_tune;
        int measurement_window;
        float adaptation_rate;
    };

    BandwidthAdaptiveCommunication(std::shared_ptr<Backend> backend, const Config& config);

    void all_reduce_adaptive(Tensor& tensor, ReduceOp op);

    void measure_bandwidth();
    float get_current_bandwidth() const { return current_bandwidth_; }

    void adjust_chunk_size(size_t data_size);
    void adjust_compression_ratio(float bandwidth_utilization);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    float current_bandwidth_;

    struct BandwidthMeasurement {
        std::chrono::system_clock::time_point timestamp;
        float bandwidth_gbps;
        size_t data_size;
    };

    std::vector<BandwidthMeasurement> measurements_;
    size_t current_chunk_size_;
    float current_compression_ratio_;

    void update_bandwidth_estimate();
    void adaptive_algorithm_selection(size_t data_size);
};

// Hierarchical Communication
class HierarchicalCommunication {
public:
    struct Config {
        int num_nodes;
        int ranks_per_node;
        bool intra_node_shared_memory;
        bool inter_node_compression;
    };

    HierarchicalCommunication(std::shared_ptr<Backend> backend, const Config& config);

    void hierarchical_all_reduce(Tensor& tensor, ReduceOp op);
    void hierarchical_broadcast(Tensor& tensor, int root);

    void create_node_groups();
    int get_node_id() const { return node_id_; }
    int get_local_rank() const { return local_rank_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int node_id_;
    int local_rank_;
    int global_rank_;

    std::vector<int> node_leaders_;
    std::vector<std::vector<int>> node_groups_;

    void intra_node_reduce(Tensor& tensor, ReduceOp op);
    void inter_node_reduce(Tensor& tensor, ReduceOp op);
    void intra_node_broadcast(Tensor& tensor);
};

// Overlap Communication and Computation
class OverlapOptimizer {
public:
    struct Config {
        bool enable_overlap;
        int num_compute_streams;
        int num_comm_streams;
        size_t pipeline_depth;
    };

    OverlapOptimizer(std::shared_ptr<Backend> backend, const Config& config);

    void register_computation(std::function<void()> compute_fn);
    void register_communication(std::function<void()> comm_fn);

    void execute_overlapped();

    void pipeline_forward(const std::vector<Tensor>& inputs,
                         std::function<Tensor(const Tensor&)> compute_fn,
                         std::function<void(Tensor&)> comm_fn);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    std::vector<std::function<void()>> compute_tasks_;
    std::vector<std::function<void()>> comm_tasks_;

    void schedule_overlapped_execution();
    void synchronize_streams();
};

// Communication Compression
class CommunicationCompressor {
public:
    enum class CompressionAlgorithm {
        NONE,
        FP16,
        INT8,
        SPARSIFICATION,
        QUANTIZATION,
        HUFFMAN,
        DELTA_ENCODING
    };

    struct Config {
        CompressionAlgorithm algorithm;
        float compression_ratio;
        bool adaptive_compression;
        float quality_threshold;
    };

    CommunicationCompressor(const Config& config);

    void compress(const Tensor& input, Tensor& compressed, std::vector<char>& metadata);
    void decompress(const Tensor& compressed, const std::vector<char>& metadata, Tensor& output);

    float get_actual_compression_ratio() const;
    void adapt_compression_level(float network_congestion);

private:
    Config config_;
    float actual_compression_ratio_;

    void compress_fp16(const Tensor& input, Tensor& compressed);
    void compress_int8(const Tensor& input, Tensor& compressed, std::vector<char>& metadata);
    void compress_sparsify(const Tensor& input, Tensor& compressed, std::vector<char>& metadata);
    void compress_quantize(const Tensor& input, Tensor& compressed, std::vector<char>& metadata);

    void decompress_fp16(const Tensor& compressed, Tensor& output);
    void decompress_int8(const Tensor& compressed, const std::vector<char>& metadata, Tensor& output);
    void decompress_sparsify(const Tensor& compressed, const std::vector<char>& metadata, Tensor& output);
    void decompress_quantize(const Tensor& compressed, const std::vector<char>& metadata, Tensor& output);
};

// Multi-Rail Communication
class MultiRailCommunication {
public:
    struct RailInfo {
        int rail_id;
        std::string interface_name;
        float bandwidth_gbps;
        float latency_us;
        bool is_active;
    };

    struct Config {
        int num_rails;
        bool load_balance;
        bool adaptive_routing;
    };

    MultiRailCommunication(std::shared_ptr<Backend> backend, const Config& config);

    void detect_rails();
    void all_reduce_multi_rail(Tensor& tensor, ReduceOp op);

    void split_across_rails(const Tensor& tensor, std::vector<Tensor>& chunks);
    void merge_from_rails(const std::vector<Tensor>& chunks, Tensor& tensor);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    std::vector<RailInfo> rails_;

    void balance_load_across_rails(const Tensor& tensor, std::vector<size_t>& chunk_sizes);
    void select_optimal_rails(size_t data_size, std::vector<int>& selected_rails);
};

// Communication Profiler
class CommunicationProfiler {
public:
    struct ProfileData {
        std::string operation;
        size_t data_size;
        float duration_ms;
        float bandwidth_gbps;
        int num_participants;
        std::chrono::system_clock::time_point timestamp;
    };

    CommunicationProfiler(std::shared_ptr<Backend> backend);

    void start_profiling();
    void stop_profiling();

    void record_operation(const std::string& op_name, size_t data_size, float duration_ms);

    std::vector<ProfileData> get_profile_data() const { return profile_data_; }
    void export_profile(const std::string& filename);

    void analyze_bottlenecks();
    void generate_recommendations();

private:
    std::shared_ptr<Backend> backend_;
    bool is_profiling_;
    std::vector<ProfileData> profile_data_;

    struct Bottleneck {
        std::string operation;
        float avg_duration_ms;
        float percentage_of_total;
        std::string recommendation;
    };

    std::vector<Bottleneck> identify_bottlenecks();
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_COMMUNICATION_OPTIMIZATION_H
