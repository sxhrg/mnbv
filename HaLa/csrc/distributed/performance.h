#ifndef HALA_DISTRIBUTED_PERFORMANCE_H
#define HALA_DISTRIBUTED_PERFORMANCE_H

#include "backend.h"
#include "gradient_sync.h"
#include "../core/tensor.h"
#include <memory>
#include <vector>
#include <queue>
#include <functional>

namespace hala {
namespace distributed {

// Communication-Computation Overlap
class CommComputeOverlap {
public:
    CommComputeOverlap(std::shared_ptr<Backend> backend);

    void register_backward_hook(int layer_id, std::function<void(Tensor&)> hook);
    void overlap_backward_pass(std::vector<Tensor>& gradients);

    void enable_overlap(bool enable) { overlap_enabled_ = enable; }
    bool is_overlap_enabled() const { return overlap_enabled_; }

private:
    std::shared_ptr<Backend> backend_;
    bool overlap_enabled_;
    std::vector<std::function<void(Tensor&)>> backward_hooks_;
    std::vector<std::shared_ptr<CommunicationRequest>> pending_comms_;
};

// Gradient Bucketing for Efficient Communication
class EfficientGradientBucketing {
public:
    struct BucketConfig {
        size_t bucket_size_mb;
        bool reverse_order;  // Process in reverse for better overlap
        bool flatten_tensors;
    };

    EfficientGradientBucketing(std::shared_ptr<Backend> backend, const BucketConfig& config);

    void bucket_gradients(std::vector<Tensor>& gradients);
    void sync_buckets();
    void wait_all_buckets();

    size_t get_num_buckets() const { return buckets_.size(); }

private:
    std::shared_ptr<Backend> backend_;
    BucketConfig config_;

    struct Bucket {
        std::vector<Tensor> tensors;
        Tensor flattened;
        size_t total_size;
        std::shared_ptr<CommunicationRequest> comm_req;
    };

    std::vector<Bucket> buckets_;

    void flatten_bucket(Bucket& bucket);
    void unflatten_bucket(Bucket& bucket);
};

// Mixed Precision Training
class MixedPrecisionTraining {
public:
    struct MixedPrecisionConfig {
        bool enabled;
        float loss_scale;
        float loss_scale_window;
        float min_loss_scale;
        float max_loss_scale;
        bool dynamic_loss_scale;
    };

    MixedPrecisionTraining(std::shared_ptr<Backend> backend, const MixedPrecisionConfig& config);

    void scale_loss(Tensor& loss);
    void unscale_gradients(std::vector<Tensor>& gradients);
    void update_loss_scale();

    bool check_gradients_finite(const std::vector<Tensor>& gradients);

    float get_loss_scale() const { return current_loss_scale_; }

private:
    std::shared_ptr<Backend> backend_;
    MixedPrecisionConfig config_;
    float current_loss_scale_;
    int scale_window_counter_;
    int num_consecutive_overflows_;
};

// Dynamic Batch Size Adjustment
class DynamicBatchSize {
public:
    struct DynamicBatchConfig {
        int initial_batch_size;
        int min_batch_size;
        int max_batch_size;
        float target_memory_usage;
        float adjustment_factor;
        bool auto_adjust;
    };

    DynamicBatchSize(std::shared_ptr<Backend> backend, const DynamicBatchConfig& config);

    int get_current_batch_size() const { return current_batch_size_; }
    void adjust_batch_size(float current_memory_usage);

    bool should_increase_batch_size() const;
    bool should_decrease_batch_size() const;

private:
    std::shared_ptr<Backend> backend_;
    DynamicBatchConfig config_;
    int current_batch_size_;
    float current_memory_usage_;
};

// Gradient Accumulation with Overlap
class OverlappedGradientAccumulation {
public:
    OverlappedGradientAccumulation(std::shared_ptr<Backend> backend, int accumulation_steps);

    void accumulate_gradient(const Tensor& gradient, int param_id);
    bool should_sync() const;
    void sync_accumulated_gradients(std::vector<Tensor>& gradients);
    void reset();

private:
    std::shared_ptr<Backend> backend_;
    int accumulation_steps_;
    int current_step_;
    std::vector<Tensor> accumulated_gradients_;
    std::vector<std::shared_ptr<CommunicationRequest>> pending_syncs_;
};

// Hierarchical AllReduce
class HierarchicalAllReduce {
public:
    struct HierarchyConfig {
        int num_nodes;
        int ranks_per_node;
        bool use_intra_node_reduction;
        bool use_inter_node_reduction;
    };

    HierarchicalAllReduce(std::shared_ptr<Backend> backend, const HierarchyConfig& config);

    void all_reduce(Tensor& tensor, ReduceOp op);
    void all_reduce_async(Tensor& tensor, ReduceOp op);

private:
    std::shared_ptr<Backend> backend_;
    HierarchyConfig config_;
    int node_id_;
    int local_rank_;

    void intra_node_reduce(Tensor& tensor, ReduceOp op);
    void inter_node_reduce(Tensor& tensor, ReduceOp op);
};

// Communication Scheduler
class CommunicationScheduler {
public:
    enum class Priority {
        HIGH,
        MEDIUM,
        LOW
    };

    struct CommTask {
        Priority priority;
        std::function<void()> task;
        std::shared_ptr<CommunicationRequest> request;
    };

    CommunicationScheduler(std::shared_ptr<Backend> backend);

    void schedule_task(Priority priority, std::function<void()> task);
    void execute_scheduled_tasks();
    void wait_all();

    size_t get_pending_tasks() const { return task_queue_.size(); }

private:
    std::shared_ptr<Backend> backend_;
    std::vector<CommTask> task_queue_;

    void sort_tasks_by_priority();
};

// Tensor Fusion
class TensorFusion {
public:
    TensorFusion(std::shared_ptr<Backend> backend, size_t fusion_threshold_mb);

    void add_tensor(const Tensor& tensor);
    void fuse_and_communicate(ReduceOp op);
    void unfuse_tensors(std::vector<Tensor>& tensors);

    size_t get_num_fused_tensors() const { return tensors_to_fuse_.size(); }

private:
    std::shared_ptr<Backend> backend_;
    size_t fusion_threshold_bytes_;
    std::vector<Tensor> tensors_to_fuse_;
    Tensor fused_tensor_;

    void fuse_tensors();
};

// Bandwidth-Aware Communication
class BandwidthAwareComm {
public:
    struct BandwidthInfo {
        float intra_node_bandwidth;
        float inter_node_bandwidth;
        float network_latency;
    };

    BandwidthAwareComm(std::shared_ptr<Backend> backend, const BandwidthInfo& info);

    void optimize_communication_pattern(std::vector<Tensor>& tensors);
    float estimate_communication_time(size_t data_size, bool intra_node);

private:
    std::shared_ptr<Backend> backend_;
    BandwidthInfo bandwidth_info_;

    void group_by_size(std::vector<Tensor>& tensors);
    void reorder_for_bandwidth(std::vector<Tensor>& tensors);
};

// Pipeline Communication
class PipelineCommunication {
public:
    struct PipelineConfig {
        int num_stages;
        int num_microbatches;
        bool enable_1f1b;  // 1 Forward 1 Backward
    };

    PipelineCommunication(std::shared_ptr<Backend> backend, const PipelineConfig& config);

    void send_activation(const Tensor& activation, int dest_stage);
    void recv_activation(Tensor& activation, int src_stage);
    void send_gradient(const Tensor& gradient, int dest_stage);
    void recv_gradient(Tensor& gradient, int src_stage);

    void execute_1f1b_schedule();

private:
    std::shared_ptr<Backend> backend_;
    PipelineConfig config_;
    int current_stage_;

    std::queue<Tensor> activation_queue_;
    std::queue<Tensor> gradient_queue_;
};

// Adaptive Communication Strategy
class AdaptiveCommunication {
public:
    enum class Strategy {
        RING_ALLREDUCE,
        TREE_ALLREDUCE,
        BUTTERFLY_ALLREDUCE,
        HIERARCHICAL
    };

    AdaptiveCommunication(std::shared_ptr<Backend> backend);

    void all_reduce_adaptive(Tensor& tensor, ReduceOp op);
    Strategy select_best_strategy(size_t tensor_size);

    void set_strategy(Strategy strategy) { current_strategy_ = strategy; }
    Strategy get_strategy() const { return current_strategy_; }

private:
    std::shared_ptr<Backend> backend_;
    Strategy current_strategy_;

    void ring_allreduce(Tensor& tensor, ReduceOp op);
    void tree_allreduce(Tensor& tensor, ReduceOp op);
    void butterfly_allreduce(Tensor& tensor, ReduceOp op);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_PERFORMANCE_H
