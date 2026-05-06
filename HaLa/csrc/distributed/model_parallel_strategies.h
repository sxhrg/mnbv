#ifndef HALA_DISTRIBUTED_MODEL_PARALLEL_STRATEGIES_H
#define HALA_DISTRIBUTED_MODEL_PARALLEL_STRATEGIES_H

#include "backend.h"
#include "../core/tensor.h"
#include <memory>
#include <vector>
#include <unordered_map>
#include <functional>

namespace hala {
namespace distributed {

// Tensor Parallel (Megatron-LM style)
class TensorParallel {
public:
    enum class PartitionDim {
        ROW,      // Row-wise partitioning
        COLUMN,   // Column-wise partitioning
        DEPTH     // Depth-wise partitioning
    };

    struct Config {
        int tensor_parallel_size;
        PartitionDim partition_dim;
        bool sequence_parallel;
        bool async_communication;
    };

    TensorParallel(std::shared_ptr<Backend> backend, const Config& config);

    // Linear layer operations
    void column_parallel_linear(const Tensor& input, const Tensor& weight,
                               Tensor& output, bool gather_output = true);
    void row_parallel_linear(const Tensor& input, const Tensor& weight,
                            Tensor& output, bool scatter_input = true);

    // Attention operations
    void parallel_attention(const Tensor& query, const Tensor& key, const Tensor& value,
                           Tensor& output);

    // Embedding operations
    void parallel_embedding(const Tensor& input, const Tensor& weight, Tensor& output);

    // Utility functions
    void partition_tensor(const Tensor& tensor, std::vector<Tensor>& partitions);
    void gather_tensor(const std::vector<Tensor>& partitions, Tensor& tensor);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int rank_;
    int world_size_;

    void all_gather_along_dim(const Tensor& input, Tensor& output, int dim);
    void reduce_scatter_along_dim(const Tensor& input, Tensor& output, int dim);
};

// Pipeline Parallel (GPipe style)
class PipelineParallel {
public:
    struct StageConfig {
        int stage_id;
        int num_layers;
        std::vector<int> layer_ids;
    };

    struct Config {
        int pipeline_parallel_size;
        int num_microbatches;
        bool interleaved_schedule;  // 1F1B vs GPipe
        bool virtual_pipeline;
        int num_model_chunks;
    };

    PipelineParallel(std::shared_ptr<Backend> backend, const Config& config);

    // Stage management
    void add_stage(const StageConfig& stage_config);
    void set_stage_forward(int stage_id, std::function<Tensor(const Tensor&)> forward_fn);
    void set_stage_backward(int stage_id, std::function<Tensor(const Tensor&)> backward_fn);

    // Execution
    void forward_pass(const Tensor& input, Tensor& output);
    void backward_pass(const Tensor& grad_output, Tensor& grad_input);

    // Scheduling
    void gpipe_schedule(const Tensor& input, Tensor& output);
    void one_f_one_b_schedule(const Tensor& input, Tensor& output);
    void interleaved_schedule(const Tensor& input, Tensor& output);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int stage_id_;
    int num_stages_;

    struct Stage {
        int id;
        std::function<Tensor(const Tensor&)> forward_fn;
        std::function<Tensor(const Tensor&)> backward_fn;
        std::vector<Tensor> activations;
    };

    std::unordered_map<int, Stage> stages_;
    std::vector<Tensor> microbatch_inputs_;
    std::vector<Tensor> microbatch_outputs_;

    void split_into_microbatches(const Tensor& input, std::vector<Tensor>& microbatches);
    void merge_microbatches(const std::vector<Tensor>& microbatches, Tensor& output);

    void send_activation(const Tensor& activation, int dest_stage);
    void recv_activation(Tensor& activation, int src_stage);
    void send_gradient(const Tensor& gradient, int dest_stage);
    void recv_gradient(Tensor& gradient, int src_stage);
};

// Sequence Parallel
class SequenceParallel {
public:
    struct Config {
        int sequence_parallel_size;
        bool overlap_communication;
        int chunk_size;
    };

    SequenceParallel(std::shared_ptr<Backend> backend, const Config& config);

    // Split sequence across devices
    void forward(const Tensor& input, Tensor& output);
    void backward(const Tensor& grad_output, Tensor& grad_input);

    // All-to-all communication for sequence parallelism
    void all_to_all(const Tensor& input, Tensor& output);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int rank_;
    int world_size_;

    void split_sequence(const Tensor& input, std::vector<Tensor>& chunks);
    void gather_sequence(const std::vector<Tensor>& chunks, Tensor& output);
};

// Expert Parallel (for Mixture of Experts)
class ExpertParallel {
public:
    struct Config {
        int num_experts;
        int expert_parallel_size;
        int top_k_experts;
        bool load_balancing;
        float capacity_factor;
    };

    ExpertParallel(std::shared_ptr<Backend> backend, const Config& config);

    // Route tokens to experts
    void forward(const Tensor& input, const Tensor& router_logits, Tensor& output);
    void backward(const Tensor& grad_output, Tensor& grad_input);

    // Load balancing
    void compute_load_balance_loss(const Tensor& router_logits, float& loss);
    void balance_expert_load(std::vector<int>& expert_assignments);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int rank_;
    int world_size_;

    struct ExpertAssignment {
        int expert_id;
        std::vector<int> token_ids;
        float load;
    };

    std::vector<ExpertAssignment> assignments_;

    void route_tokens(const Tensor& router_logits, std::vector<ExpertAssignment>& assignments);
    void all_to_all_dispatch(const Tensor& input, const std::vector<ExpertAssignment>& assignments,
                            Tensor& dispatched);
    void all_to_all_combine(const Tensor& expert_output, Tensor& output);
};

// 3D Parallel (combines data, tensor, and pipeline parallelism)
class ThreeDParallel {
public:
    struct Config {
        int data_parallel_size;
        int tensor_parallel_size;
        int pipeline_parallel_size;
        bool zero_optimization;
        int zero_stage;
    };

    ThreeDParallel(std::shared_ptr<Backend> backend, const Config& config);

    void forward(const Tensor& input, Tensor& output);
    void backward(const Tensor& grad_output, Tensor& grad_input);
    void sync_gradients(std::vector<Tensor>& gradients);

    // Process group management
    void create_process_groups();
    int get_data_parallel_rank() const { return dp_rank_; }
    int get_tensor_parallel_rank() const { return tp_rank_; }
    int get_pipeline_parallel_rank() const { return pp_rank_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    int global_rank_;
    int dp_rank_;
    int tp_rank_;
    int pp_rank_;

    std::unique_ptr<TensorParallel> tensor_parallel_;
    std::unique_ptr<PipelineParallel> pipeline_parallel_;

    void compute_parallel_ranks();
};

// Context Parallel (for long sequences)
class ContextParallel {
public:
    struct Config {
        int context_parallel_size;
        int sequence_length;
        bool use_ring_attention;
        int block_size;
    };

    ContextParallel(std::shared_ptr<Backend> backend, const Config& config);

    // Ring attention for long sequences
    void ring_attention(const Tensor& query, const Tensor& key, const Tensor& value,
                       Tensor& output);

    // Split long context across devices
    void forward(const Tensor& input, Tensor& output);
    void backward(const Tensor& grad_output, Tensor& grad_input);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int rank_;
    int world_size_;

    void split_context(const Tensor& input, std::vector<Tensor>& blocks);
    void ring_exchange(std::vector<Tensor>& blocks);
    void compute_attention_block(const Tensor& q_block, const Tensor& k_block,
                                const Tensor& v_block, Tensor& output_block);
};

// Automatic Model Parallelism
class AutoModelParallel {
public:
    struct Config {
        int num_devices;
        size_t memory_limit_per_device;
        bool optimize_communication;
        bool profile_based;
    };

    AutoModelParallel(std::shared_ptr<Backend> backend, const Config& config);

    // Analyze model and determine optimal partitioning
    void analyze_model(const std::vector<Tensor>& parameters);
    void partition_model(std::vector<std::vector<int>>& device_assignments);

    // Cost estimation
    float estimate_communication_cost(const std::vector<std::vector<int>>& assignments);
    float estimate_memory_usage(const std::vector<int>& layer_assignment, int device);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    struct LayerInfo {
        int layer_id;
        size_t memory_size;
        size_t computation_cost;
        std::vector<int> dependencies;
    };

    std::vector<LayerInfo> layer_info_;

    void profile_layers();
    void optimize_partitioning();
    void dynamic_programming_partition(std::vector<std::vector<int>>& assignments);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_MODEL_PARALLEL_STRATEGIES_H
