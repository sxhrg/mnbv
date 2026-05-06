#ifndef HALA_DISTRIBUTED_PERFORMANCE_OPTIMIZATION_H
#define HALA_DISTRIBUTED_PERFORMANCE_OPTIMIZATION_H

#include "backend.h"
#include "../core/tensor.h"
#include <memory>
#include <vector>
#include <unordered_map>
#include <string>

namespace hala {
namespace distributed {

// Mixed Precision Training
class MixedPrecisionTraining {
public:
    enum class PrecisionMode {
        FP32,
        FP16,
        BF16,
        MIXED_FP16,
        MIXED_BF16,
        DYNAMIC
    };

    struct Config {
        PrecisionMode mode;
        float loss_scale;
        bool dynamic_loss_scaling;
        int loss_scale_window;
        float min_loss_scale;
        float max_loss_scale;
        bool master_weights;
    };

    MixedPrecisionTraining(std::shared_ptr<Backend> backend, const Config& config);

    void convert_to_fp16(Tensor& tensor);
    void convert_to_fp32(Tensor& tensor);
    void convert_to_bf16(Tensor& tensor);

    void scale_loss(Tensor& loss);
    void unscale_gradients(std::vector<Tensor>& gradients);

    void update_loss_scale();
    bool check_gradients_finite(const std::vector<Tensor>& gradients);

    float get_loss_scale() const { return current_loss_scale_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    float current_loss_scale_;
    int scale_window_counter_;
    int consecutive_overflows_;

    void increase_loss_scale();
    void decrease_loss_scale();
};

// Activation Checkpointing
class ActivationCheckpointing {
public:
    struct Config {
        int checkpoint_every_n_layers;
        bool selective_checkpointing;
        size_t memory_budget_mb;
        bool cpu_offload;
    };

    ActivationCheckpointing(const Config& config);

    void checkpoint_forward(std::function<Tensor(const Tensor&)> forward_fn,
                           const Tensor& input, Tensor& output);

    void recompute_forward(std::function<Tensor(const Tensor&)> forward_fn,
                          const Tensor& input, Tensor& output);

    bool should_checkpoint_layer(int layer_id) const;
    void set_checkpoint_layers(const std::vector<int>& layer_ids);

    size_t estimate_memory_savings() const;

private:
    Config config_;
    std::vector<int> checkpoint_layers_;
    std::unordered_map<int, Tensor> checkpointed_activations_;

    void save_activation(int layer_id, const Tensor& activation);
    bool load_activation(int layer_id, Tensor& activation);
    void offload_to_cpu(const Tensor& activation);
};

// Memory Optimization
class MemoryOptimizer {
public:
    struct Config {
        bool enable_memory_pool;
        size_t pool_size_mb;
        bool enable_defragmentation;
        bool enable_swapping;
        std::string swap_device;
    };

    MemoryOptimizer(const Config& config);

    void* allocate(size_t size);
    void deallocate(void* ptr);

    void defragment();
    void swap_to_device(const Tensor& tensor, const std::string& device);

    size_t get_allocated_memory() const { return allocated_memory_; }
    size_t get_peak_memory() const { return peak_memory_; }
    float get_fragmentation_ratio() const;

private:
    Config config_;
    size_t allocated_memory_;
    size_t peak_memory_;

    struct MemoryBlock {
        void* ptr;
        size_t size;
        bool is_free;
    };

    std::vector<MemoryBlock> memory_blocks_;
    std::unordered_map<void*, size_t> allocation_map_;

    void merge_free_blocks();
    MemoryBlock* find_free_block(size_t size);
};

// Computation Graph Optimization
class ComputationGraphOptimizer {
public:
    struct Node {
        int node_id;
        std::string op_type;
        std::vector<int> inputs;
        std::vector<int> outputs;
        std::unordered_map<std::string, float> attributes;
    };

    struct Config {
        bool enable_fusion;
        bool enable_reordering;
        bool enable_constant_folding;
        bool enable_dead_code_elimination;
    };

    ComputationGraphOptimizer(const Config& config);

    void add_node(const Node& node);
    void optimize_graph();

    std::vector<Node> get_optimized_graph() const { return optimized_graph_; }

private:
    Config config_;
    std::vector<Node> original_graph_;
    std::vector<Node> optimized_graph_;

    void fuse_operations();
    void reorder_operations();
    void fold_constants();
    void eliminate_dead_code();

    bool can_fuse(const Node& node1, const Node& node2);
    Node create_fused_node(const Node& node1, const Node& node2);
};

// Dynamic Batching
class DynamicBatcher {
public:
    struct Config {
        int min_batch_size;
        int max_batch_size;
        int timeout_ms;
        bool pad_to_max;
        bool sort_by_length;
    };

    DynamicBatcher(const Config& config);

    void add_sample(const Tensor& sample);
    bool get_batch(std::vector<Tensor>& batch);

    void set_batch_size(int size);
    int get_current_batch_size() const { return current_batch_.size(); }

private:
    Config config_;
    std::vector<Tensor> current_batch_;
    std::chrono::system_clock::time_point batch_start_time_;

    bool should_flush_batch() const;
    void sort_batch_by_length();
    void pad_batch(std::vector<Tensor>& batch);
};

// Kernel Fusion
class KernelFusion {
public:
    enum class FusionPattern {
        ELEMENTWISE,
        REDUCTION,
        MATMUL_BIAS,
        CONV_BATCHNORM,
        ATTENTION
    };

    struct Config {
        bool enable_auto_fusion;
        std::vector<FusionPattern> enabled_patterns;
        int max_fusion_depth;
    };

    KernelFusion(const Config& config);

    void register_fusion_pattern(FusionPattern pattern,
                                 std::function<void()> fused_kernel);

    void fuse_elementwise_ops(const std::vector<Tensor*>& tensors,
                             const std::vector<std::string>& ops);

    void fuse_matmul_bias(const Tensor& input, const Tensor& weight,
                         const Tensor& bias, Tensor& output);

    void fuse_conv_batchnorm(const Tensor& input, const Tensor& weight,
                            const Tensor& bn_weight, const Tensor& bn_bias,
                            Tensor& output);

private:
    Config config_;
    std::unordered_map<FusionPattern, std::function<void()>> fusion_kernels_;

    bool can_fuse_pattern(FusionPattern pattern);
    void analyze_fusion_opportunities();
};

// Gradient Accumulation Optimizer
class GradientAccumulationOptimizer {
public:
    struct Config {
        int accumulation_steps;
        bool normalize_gradients;
        bool use_fp16_accumulation;
        bool overlap_with_backward;
    };

    GradientAccumulationOptimizer(std::shared_ptr<Backend> backend, const Config& config);

    void accumulate_gradients(const std::vector<Tensor>& gradients);
    void get_accumulated_gradients(std::vector<Tensor>& gradients);
    void reset_accumulation();

    bool should_update() const;
    int get_accumulation_step() const { return current_step_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int current_step_;
    std::vector<Tensor> accumulated_gradients_;
    std::vector<Tensor> fp16_buffers_;

    void normalize(std::vector<Tensor>& gradients);
    void convert_precision(const std::vector<Tensor>& src, std::vector<Tensor>& dst);
};

// Asynchronous Data Loading
class AsyncDataLoader {
public:
    struct Config {
        int num_workers;
        int prefetch_factor;
        bool pin_memory;
        int queue_size;
    };

    AsyncDataLoader(const Config& config);

    void start();
    void stop();

    void enqueue_batch(const std::vector<Tensor>& batch);
    bool dequeue_batch(std::vector<Tensor>& batch);

    int get_queue_size() const;
    bool is_queue_full() const;

private:
    Config config_;
    bool is_running_;

    struct DataQueue {
        std::vector<std::vector<Tensor>> queue;
        std::mutex mutex;
        std::condition_variable cv;
    };

    DataQueue data_queue_;

    void worker_thread();
    void prefetch_data();
};

// Distributed Batch Normalization
class DistributedBatchNorm {
public:
    struct Config {
        float momentum;
        float epsilon;
        bool sync_stats;
        int sync_interval;
    };

    DistributedBatchNorm(std::shared_ptr<Backend> backend, const Config& config);

    void forward(const Tensor& input, const Tensor& weight, const Tensor& bias,
                Tensor& output);

    void backward(const Tensor& grad_output, Tensor& grad_input,
                 Tensor& grad_weight, Tensor& grad_bias);

    void sync_statistics();

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    Tensor running_mean_;
    Tensor running_var_;
    int num_batches_tracked_;

    void compute_local_stats(const Tensor& input, Tensor& mean, Tensor& var);
    void sync_stats_across_ranks(Tensor& mean, Tensor& var);
};

// Tensor Parallelism Optimizer
class TensorParallelismOptimizer {
public:
    struct Config {
        int tensor_parallel_size;
        bool optimize_memory;
        bool optimize_communication;
        bool use_sequence_parallel;
    };

    TensorParallelismOptimizer(std::shared_ptr<Backend> backend, const Config& config);

    void optimize_linear_layer(const Tensor& input, const Tensor& weight,
                               Tensor& output, bool is_column_parallel);

    void optimize_attention(const Tensor& query, const Tensor& key,
                           const Tensor& value, Tensor& output);

    void optimize_embedding(const Tensor& input, const Tensor& weight,
                           Tensor& output);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int rank_;
    int world_size_;

    void partition_activations(const Tensor& input, std::vector<Tensor>& partitions);
    void gather_activations(const std::vector<Tensor>& partitions, Tensor& output);
};

// Performance Monitor
class PerformanceMonitor {
public:
    struct Metrics {
        float throughput_samples_per_sec;
        float avg_iteration_time_ms;
        float communication_time_ms;
        float computation_time_ms;
        float memory_usage_mb;
        float gpu_utilization;
        float network_bandwidth_gbps;
    };

    PerformanceMonitor(std::shared_ptr<Backend> backend);

    void start_iteration();
    void end_iteration();

    void record_communication_time(float time_ms);
    void record_computation_time(float time_ms);

    Metrics get_metrics() const { return metrics_; }
    void print_metrics() const;
    void export_metrics(const std::string& filename) const;

private:
    std::shared_ptr<Backend> backend_;
    Metrics metrics_;

    std::chrono::system_clock::time_point iteration_start_;
    std::vector<float> iteration_times_;

    void update_metrics();
    void collect_system_metrics();
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_PERFORMANCE_OPTIMIZATION_H
