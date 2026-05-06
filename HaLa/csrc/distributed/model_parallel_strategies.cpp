#include "model_parallel_strategies.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace hala {
namespace distributed {

// ============================================================================
// TensorParallel Implementation
// ============================================================================

TensorParallel::TensorParallel(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {
    rank_ = backend_->get_rank();
    world_size_ = backend_->get_world_size();
}

void TensorParallel::column_parallel_linear(const Tensor& input, const Tensor& weight,
                                           Tensor& output, bool gather_output) {
    // Weight is partitioned along output dimension (columns)
    // Each rank computes: output_local = input @ weight_local

    // Local matrix multiplication
    // output_local = matmul(input, weight_partition)

    if (gather_output) {
        // All-gather outputs from all ranks
        std::vector<Tensor> gathered_outputs;
        backend_->all_gather(output, gathered_outputs);

        // Concatenate along output dimension
        // output = concatenate(gathered_outputs, dim=1)
    }
}

void TensorParallel::row_parallel_linear(const Tensor& input, const Tensor& weight,
                                        Tensor& output, bool scatter_input) {
    Tensor local_input = input;

    if (scatter_input) {
        // Scatter input across ranks
        // Each rank gets a portion of the input
        // local_input = input.chunk(world_size_)[rank_]
    }

    // Local matrix multiplication
    // output_local = matmul(local_input, weight_partition)

    // All-reduce to sum partial results
    backend_->all_reduce(output, ReduceOp::SUM);
}

void TensorParallel::parallel_attention(const Tensor& query, const Tensor& key,
                                       const Tensor& value, Tensor& output) {
    // Partition attention heads across ranks
    int num_heads = 8; // Example value
    int heads_per_rank = num_heads / world_size_;

    // Each rank computes attention for its subset of heads
    // local_output = attention(query_local, key_local, value_local)

    // All-gather outputs from all ranks
    std::vector<Tensor> gathered_outputs;
    backend_->all_gather(output, gathered_outputs);

    // Concatenate along head dimension
    // output = concatenate(gathered_outputs, dim=1)
}

void TensorParallel::parallel_embedding(const Tensor& input, const Tensor& weight,
                                       Tensor& output) {
    // Partition embedding table across ranks
    int vocab_size = weight.shape()[0];
    int vocab_per_rank = (vocab_size + world_size_ - 1) / world_size_;

    int vocab_start = rank_ * vocab_per_rank;
    int vocab_end = std::min((rank_ + 1) * vocab_per_rank, vocab_size);

    // Each rank handles a portion of the vocabulary
    // For tokens in local range, compute embedding
    // For tokens outside range, output zeros

    // All-reduce to combine results
    backend_->all_reduce(output, ReduceOp::SUM);
}

void TensorParallel::partition_tensor(const Tensor& tensor, std::vector<Tensor>& partitions) {
    int partition_size = (tensor.size() + world_size_ - 1) / world_size_;

    partitions.resize(world_size_);
    for (int i = 0; i < world_size_; ++i) {
        int start = i * partition_size;
        int end = std::min((i + 1) * partition_size, static_cast<int>(tensor.size()));
        // partitions[i] = tensor.slice(start, end - start)
    }
}

void TensorParallel::gather_tensor(const std::vector<Tensor>& partitions, Tensor& tensor) {
    // Concatenate all partitions
    size_t total_size = 0;
    for (const auto& part : partitions) {
        total_size += part.size();
    }

    tensor = Tensor({static_cast<int>(total_size)});
    // Copy each partition into the output tensor
}

void TensorParallel::all_gather_along_dim(const Tensor& input, Tensor& output, int dim) {
    std::vector<Tensor> gathered;
    backend_->all_gather(input, gathered);

    // Concatenate along specified dimension
    // output = concatenate(gathered, dim=dim)
}

void TensorParallel::reduce_scatter_along_dim(const Tensor& input, Tensor& output, int dim) {
    // Split input along dimension
    std::vector<Tensor> chunks;
    // chunks = input.chunk(world_size_, dim=dim)

    // Reduce-scatter
    backend_->reduce_scatter(chunks, output, ReduceOp::SUM);
}

// ============================================================================
// PipelineParallel Implementation
// ============================================================================

PipelineParallel::PipelineParallel(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {
    stage_id_ = backend_->get_rank();
    num_stages_ = backend_->get_world_size();
}

void PipelineParallel::add_stage(const StageConfig& stage_config) {
    Stage stage;
    stage.id = stage_config.stage_id;
    stages_[stage_config.stage_id] = stage;
}

void PipelineParallel::set_stage_forward(int stage_id,
                                        std::function<Tensor(const Tensor&)> forward_fn) {
    if (stages_.find(stage_id) != stages_.end()) {
        stages_[stage_id].forward_fn = forward_fn;
    }
}

void PipelineParallel::set_stage_backward(int stage_id,
                                         std::function<Tensor(const Tensor&)> backward_fn) {
    if (stages_.find(stage_id) != stages_.end()) {
        stages_[stage_id].backward_fn = backward_fn;
    }
}

void PipelineParallel::forward_pass(const Tensor& input, Tensor& output) {
    if (config_.interleaved_schedule) {
        interleaved_schedule(input, output);
    } else {
        gpipe_schedule(input, output);
    }
}

void PipelineParallel::backward_pass(const Tensor& grad_output, Tensor& grad_input) {
    // Backward pass through pipeline stages
    if (stage_id_ == num_stages_ - 1) {
        // Last stage: start backward pass
        grad_input = grad_output;
    } else {
        // Receive gradient from next stage
        recv_gradient(grad_input, stage_id_ + 1);
    }

    // Compute local backward
    if (stages_.find(stage_id_) != stages_.end()) {
        auto& stage = stages_[stage_id_];
        if (stage.backward_fn) {
            grad_input = stage.backward_fn(grad_input);
        }
    }

    // Send gradient to previous stage
    if (stage_id_ > 0) {
        send_gradient(grad_input, stage_id_ - 1);
    }
}

void PipelineParallel::gpipe_schedule(const Tensor& input, Tensor& output) {
    // GPipe: Fill pipeline, then drain
    split_into_microbatches(input, microbatch_inputs_);

    microbatch_outputs_.resize(microbatch_inputs_.size());

    // Forward pass for all microbatches
    for (size_t i = 0; i < microbatch_inputs_.size(); ++i) {
        Tensor microbatch_input = microbatch_inputs_[i];
        Tensor microbatch_output;

        if (stage_id_ == 0) {
            // First stage: use input directly
            microbatch_output = microbatch_input;
        } else {
            // Receive from previous stage
            recv_activation(microbatch_input, stage_id_ - 1);
        }

        // Compute forward for this stage
        if (stages_.find(stage_id_) != stages_.end()) {
            auto& stage = stages_[stage_id_];
            if (stage.forward_fn) {
                microbatch_output = stage.forward_fn(microbatch_input);
                stage.activations.push_back(microbatch_output);
            }
        }

        // Send to next stage
        if (stage_id_ < num_stages_ - 1) {
            send_activation(microbatch_output, stage_id_ + 1);
        }

        microbatch_outputs_[i] = microbatch_output;
    }

    // Merge microbatches
    if (stage_id_ == num_stages_ - 1) {
        merge_microbatches(microbatch_outputs_, output);
    }
}

void PipelineParallel::one_f_one_b_schedule(const Tensor& input, Tensor& output) {
    // 1F1B: Interleave forward and backward passes
    split_into_microbatches(input, microbatch_inputs_);

    int warmup_steps = num_stages_ - stage_id_ - 1;
    int num_microbatches = microbatch_inputs_.size();

    // Warmup phase: forward only
    for (int i = 0; i < warmup_steps && i < num_microbatches; ++i) {
        Tensor microbatch_input = microbatch_inputs_[i];
        Tensor microbatch_output;

        if (stage_id_ > 0) {
            recv_activation(microbatch_input, stage_id_ - 1);
        }

        if (stages_.find(stage_id_) != stages_.end()) {
            auto& stage = stages_[stage_id_];
            if (stage.forward_fn) {
                microbatch_output = stage.forward_fn(microbatch_input);
                stage.activations.push_back(microbatch_output);
            }
        }

        if (stage_id_ < num_stages_ - 1) {
            send_activation(microbatch_output, stage_id_ + 1);
        }
    }

    // Steady state: 1 forward, 1 backward
    for (int i = warmup_steps; i < num_microbatches; ++i) {
        // Forward pass
        Tensor microbatch_input = microbatch_inputs_[i];
        Tensor microbatch_output;

        if (stage_id_ > 0) {
            recv_activation(microbatch_input, stage_id_ - 1);
        }

        if (stages_.find(stage_id_) != stages_.end()) {
            auto& stage = stages_[stage_id_];
            if (stage.forward_fn) {
                microbatch_output = stage.forward_fn(microbatch_input);
                stage.activations.push_back(microbatch_output);
            }
        }

        if (stage_id_ < num_stages_ - 1) {
            send_activation(microbatch_output, stage_id_ + 1);
        }

        // Backward pass
        Tensor grad_output, grad_input;
        if (stage_id_ < num_stages_ - 1) {
            recv_gradient(grad_output, stage_id_ + 1);
        }

        if (stages_.find(stage_id_) != stages_.end()) {
            auto& stage = stages_[stage_id_];
            if (stage.backward_fn) {
                grad_input = stage.backward_fn(grad_output);
            }
        }

        if (stage_id_ > 0) {
            send_gradient(grad_input, stage_id_ - 1);
        }
    }

    // Cooldown phase: backward only
    for (int i = 0; i < warmup_steps; ++i) {
        Tensor grad_output, grad_input;
        if (stage_id_ < num_stages_ - 1) {
            recv_gradient(grad_output, stage_id_ + 1);
        }

        if (stages_.find(stage_id_) != stages_.end()) {
            auto& stage = stages_[stage_id_];
            if (stage.backward_fn) {
                grad_input = stage.backward_fn(grad_output);
            }
        }

        if (stage_id_ > 0) {
            send_gradient(grad_input, stage_id_ - 1);
        }
    }
}

void PipelineParallel::interleaved_schedule(const Tensor& input, Tensor& output) {
    // Interleaved 1F1B with virtual pipeline stages
    // Each device handles multiple model chunks
    int chunks_per_device = config_.num_model_chunks;

    for (int chunk = 0; chunk < chunks_per_device; ++chunk) {
        // Process this chunk with 1F1B schedule
        one_f_one_b_schedule(input, output);
    }
}

void PipelineParallel::split_into_microbatches(const Tensor& input,
                                              std::vector<Tensor>& microbatches) {
    int batch_size = input.shape()[0];
    int microbatch_size = (batch_size + config_.num_microbatches - 1) / config_.num_microbatches;

    microbatches.clear();
    for (int i = 0; i < config_.num_microbatches; ++i) {
        int start = i * microbatch_size;
        int end = std::min((i + 1) * microbatch_size, batch_size);
        if (start < end) {
            // microbatches.push_back(input.slice(start, end))
        }
    }
}

void PipelineParallel::merge_microbatches(const std::vector<Tensor>& microbatches,
                                         Tensor& output) {
    // Concatenate microbatches along batch dimension
    // output = concatenate(microbatches, dim=0)
}

void PipelineParallel::send_activation(const Tensor& activation, int dest_stage) {
    backend_->send(activation, dest_stage, 0);
}

void PipelineParallel::recv_activation(Tensor& activation, int src_stage) {
    backend_->recv(activation, src_stage, 0);
}

void PipelineParallel::send_gradient(const Tensor& gradient, int dest_stage) {
    backend_->send(gradient, dest_stage, 1);
}

void PipelineParallel::recv_gradient(Tensor& gradient, int src_stage) {
    backend_->recv(gradient, src_stage, 1);
}

// ============================================================================
// SequenceParallel Implementation
// ============================================================================

SequenceParallel::SequenceParallel(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {
    rank_ = backend_->get_rank();
    world_size_ = backend_->get_world_size();
}

void SequenceParallel::forward(const Tensor& input, Tensor& output) {
    // Split sequence across devices
    std::vector<Tensor> chunks;
    split_sequence(input, chunks);

    // Each device processes its chunk
    Tensor local_chunk = chunks[rank_];

    // All-to-all to redistribute
    all_to_all(local_chunk, output);
}

void SequenceParallel::backward(const Tensor& grad_output, Tensor& grad_input) {
    // Reverse all-to-all
    Tensor local_grad;
    all_to_all(grad_output, local_grad);

    // Gather gradients
    std::vector<Tensor> grad_chunks;
    backend_->all_gather(local_grad, grad_chunks);

    gather_sequence(grad_chunks, grad_input);
}

void SequenceParallel::all_to_all(const Tensor& input, Tensor& output) {
    // All-to-all communication pattern
    int seq_len = input.shape()[1];
    int chunk_size = (seq_len + world_size_ - 1) / world_size_;

    std::vector<Tensor> send_chunks;
    split_sequence(input, send_chunks);

    std::vector<Tensor> recv_chunks(world_size_);

    // Send and receive chunks
    for (int i = 0; i < world_size_; ++i) {
        if (i == rank_) {
            recv_chunks[i] = send_chunks[i];
        } else {
            backend_->send(send_chunks[i], i, 0);
            backend_->recv(recv_chunks[i], i, 0);
        }
    }

    gather_sequence(recv_chunks, output);
}

void SequenceParallel::split_sequence(const Tensor& input, std::vector<Tensor>& chunks) {
    int seq_len = input.shape()[1];
    int chunk_size = (seq_len + world_size_ - 1) / world_size_;

    chunks.resize(world_size_);
    for (int i = 0; i < world_size_; ++i) {
        int start = i * chunk_size;
        int end = std::min((i + 1) * chunk_size, seq_len);
        // chunks[i] = input.slice(start, end, dim=1)
    }
}

void SequenceParallel::gather_sequence(const std::vector<Tensor>& chunks, Tensor& output) {
    // Concatenate chunks along sequence dimension
    // output = concatenate(chunks, dim=1)
}

// ============================================================================
// ExpertParallel Implementation
// ============================================================================

ExpertParallel::ExpertParallel(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {
    rank_ = backend_->get_rank();
    world_size_ = backend_->get_world_size();
}

void ExpertParallel::forward(const Tensor& input, const Tensor& router_logits,
                            Tensor& output) {
    // Route tokens to experts
    std::vector<ExpertAssignment> assignments;
    route_tokens(router_logits, assignments);

    // Balance load if enabled
    if (config_.load_balancing) {
        std::vector<int> expert_ids;
        for (auto& assignment : assignments) {
            expert_ids.push_back(assignment.expert_id);
        }
        balance_expert_load(expert_ids);
    }

    // All-to-all dispatch tokens to experts
    Tensor dispatched;
    all_to_all_dispatch(input, assignments, dispatched);

    // Each rank processes its local experts
    Tensor expert_output = dispatched; // Process with local experts

    // All-to-all combine results
    all_to_all_combine(expert_output, output);
}

void ExpertParallel::backward(const Tensor& grad_output, Tensor& grad_input) {
    // Reverse the all-to-all operations
    Tensor dispatched_grad;
    all_to_all_dispatch(grad_output, assignments_, dispatched_grad);

    // Compute gradients for local experts
    Tensor expert_grad = dispatched_grad;

    // All-to-all combine gradients
    all_to_all_combine(expert_grad, grad_input);
}

void ExpertParallel::compute_load_balance_loss(const Tensor& router_logits, float& loss) {
    // Compute load balancing loss to encourage uniform expert usage
    int num_tokens = router_logits.shape()[0];

    std::vector<float> expert_counts(config_.num_experts, 0.0f);
    // Count tokens assigned to each expert

    // Compute variance
    float mean = num_tokens / static_cast<float>(config_.num_experts);
    float variance = 0.0f;
    for (float count : expert_counts) {
        variance += (count - mean) * (count - mean);
    }
    variance /= config_.num_experts;

    loss = variance / (mean * mean); // Coefficient of variation squared
}

void ExpertParallel::balance_expert_load(std::vector<int>& expert_assignments) {
    // Rebalance expert assignments to ensure uniform load
    std::vector<int> expert_counts(config_.num_experts, 0);
    for (int expert_id : expert_assignments) {
        expert_counts[expert_id]++;
    }

    int capacity = static_cast<int>(expert_assignments.size() * config_.capacity_factor /
                                    config_.num_experts);

    // Reassign tokens from overloaded experts to underloaded ones
    for (size_t i = 0; i < expert_assignments.size(); ++i) {
        int expert_id = expert_assignments[i];
        if (expert_counts[expert_id] > capacity) {
            // Find underloaded expert
            for (int j = 0; j < config_.num_experts; ++j) {
                if (expert_counts[j] < capacity) {
                    expert_assignments[i] = j;
                    expert_counts[expert_id]--;
                    expert_counts[j]++;
                    break;
                }
            }
        }
    }
}

void ExpertParallel::route_tokens(const Tensor& router_logits,
                                 std::vector<ExpertAssignment>& assignments) {
    // Route each token to top-k experts
    int num_tokens = router_logits.shape()[0];

    assignments.clear();
    assignments.resize(config_.num_experts);

    for (int i = 0; i < num_tokens; ++i) {
        // Get top-k expert indices for this token
        // std::vector<int> top_k_experts = router_logits[i].topk(config_.top_k_experts)

        // Assign token to experts
        // for (int expert_id : top_k_experts) {
        //     assignments[expert_id].token_ids.push_back(i);
        // }
    }
}

void ExpertParallel::all_to_all_dispatch(const Tensor& input,
                                        const std::vector<ExpertAssignment>& assignments,
                                        Tensor& dispatched) {
    // All-to-all to send tokens to their assigned experts
    std::vector<Tensor> send_tensors;
    // Prepare tensors to send to each rank

    std::vector<Tensor> recv_tensors(world_size_);
    // Perform all-to-all communication

    // Concatenate received tensors
    // dispatched = concatenate(recv_tensors)
}

void ExpertParallel::all_to_all_combine(const Tensor& expert_output, Tensor& output) {
    // All-to-all to return expert outputs to original tokens
    std::vector<Tensor> send_tensors;
    // Prepare expert outputs to send back

    std::vector<Tensor> recv_tensors(world_size_);
    // Perform all-to-all communication

    // Combine received tensors
    // output = combine(recv_tensors)
}

// ============================================================================
// ThreeDParallel Implementation
// ============================================================================

ThreeDParallel::ThreeDParallel(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {
    global_rank_ = backend_->get_rank();
    compute_parallel_ranks();
    create_process_groups();

    // Create sub-parallelism instances
    TensorParallel::Config tp_config;
    tp_config.tensor_parallel_size = config_.tensor_parallel_size;
    tensor_parallel_ = std::make_unique<TensorParallel>(backend_, tp_config);

    PipelineParallel::Config pp_config;
    pp_config.pipeline_parallel_size = config_.pipeline_parallel_size;
    pipeline_parallel_ = std::make_unique<PipelineParallel>(backend_, pp_config);
}

void ThreeDParallel::forward(const Tensor& input, Tensor& output) {
    // Apply pipeline parallel
    Tensor pp_output;
    pipeline_parallel_->forward_pass(input, pp_output);

    // Apply tensor parallel within each pipeline stage
    output = pp_output;
}

void ThreeDParallel::backward(const Tensor& grad_output, Tensor& grad_input) {
    // Backward through tensor parallel
    Tensor tp_grad = grad_output;

    // Backward through pipeline parallel
    pipeline_parallel_->backward_pass(tp_grad, grad_input);
}

void ThreeDParallel::sync_gradients(std::vector<Tensor>& gradients) {
    // Sync gradients within data parallel group
    for (auto& grad : gradients) {
        backend_->all_reduce(grad, ReduceOp::AVERAGE);
    }
}

void ThreeDParallel::create_process_groups() {
    // Create separate process groups for DP, TP, and PP
    // This is a simplified version
}

void ThreeDParallel::compute_parallel_ranks() {
    // Compute ranks in each parallel dimension
    int tp_size = config_.tensor_parallel_size;
    int pp_size = config_.pipeline_parallel_size;
    int dp_size = config_.data_parallel_size;

    pp_rank_ = global_rank_ / (tp_size * dp_size);
    tp_rank_ = (global_rank_ / dp_size) % tp_size;
    dp_rank_ = global_rank_ % dp_size;
}

// ============================================================================
// ContextParallel Implementation
// ============================================================================

ContextParallel::ContextParallel(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {
    rank_ = backend_->get_rank();
    world_size_ = backend_->get_world_size();
}

void ContextParallel::ring_attention(const Tensor& query, const Tensor& key,
                                    const Tensor& value, Tensor& output) {
    // Split KV across devices
    std::vector<Tensor> kv_blocks;
    split_context(key, kv_blocks);

    Tensor local_key = kv_blocks[rank_];
    Tensor local_value;
    split_context(value, kv_blocks);
    local_value = kv_blocks[rank_];

    // Initialize output
    output = Tensor(query.shape());

    // Ring exchange: each device computes attention with different KV blocks
    for (int step = 0; step < world_size_; ++step) {
        // Compute attention with current KV block
        Tensor block_output;
        compute_attention_block(query, local_key, local_value, block_output);

        // Accumulate output
        // output += block_output

        // Exchange KV blocks in ring
        if (step < world_size_ - 1) {
            std::vector<Tensor> kv_to_exchange = {local_key, local_value};
            ring_exchange(kv_to_exchange);
            local_key = kv_to_exchange[0];
            local_value = kv_to_exchange[1];
        }
    }
}

void ContextParallel::forward(const Tensor& input, Tensor& output) {
    // Split long context across devices
    std::vector<Tensor> blocks;
    split_context(input, blocks);

    // Process local block
    Tensor local_output = blocks[rank_];

    // Gather results
    std::vector<Tensor> all_outputs;
    backend_->all_gather(local_output, all_outputs);

    // Concatenate
    // output = concatenate(all_outputs, dim=1)
}

void ContextParallel::backward(const Tensor& grad_output, Tensor& grad_input) {
    // Split gradient
    std::vector<Tensor> grad_blocks;
    split_context(grad_output, grad_blocks);

    // Process local gradient
    Tensor local_grad = grad_blocks[rank_];

    // Gather gradients
    std::vector<Tensor> all_grads;
    backend_->all_gather(local_grad, all_grads);

    // Concatenate
    // grad_input = concatenate(all_grads, dim=1)
}

void ContextParallel::split_context(const Tensor& input, std::vector<Tensor>& blocks) {
    int seq_len = input.shape()[1];
    int block_size = (seq_len + world_size_ - 1) / world_size_;

    blocks.resize(world_size_);
    for (int i = 0; i < world_size_; ++i) {
        int start = i * block_size;
        int end = std::min((i + 1) * block_size, seq_len);
        // blocks[i] = input.slice(start, end, dim=1)
    }
}

void ContextParallel::ring_exchange(std::vector<Tensor>& blocks) {
    // Send to next rank, receive from previous rank
    int next_rank = (rank_ + 1) % world_size_;
    int prev_rank = (rank_ - 1 + world_size_) % world_size_;

    for (auto& block : blocks) {
        Tensor recv_block(block.shape());
        backend_->send(block, next_rank, 0);
        backend_->recv(recv_block, prev_rank, 0);
        block = recv_block;
    }
}

void ContextParallel::compute_attention_block(const Tensor& q_block, const Tensor& k_block,
                                             const Tensor& v_block, Tensor& output_block) {
    // Compute attention: softmax(Q @ K^T / sqrt(d)) @ V
    // This is a simplified version
    // scores = matmul(q_block, k_block.transpose())
    // scores /= sqrt(d_k)
    // attention_weights = softmax(scores)
    // output_block = matmul(attention_weights, v_block)
}

// ============================================================================
// AutoModelParallel Implementation
// ============================================================================

AutoModelParallel::AutoModelParallel(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {}

void AutoModelParallel::analyze_model(const std::vector<Tensor>& parameters) {
    layer_info_.clear();

    for (size_t i = 0; i < parameters.size(); ++i) {
        LayerInfo info;
        info.layer_id = i;
        info.memory_size = parameters[i].size() * sizeof(float);
        info.computation_cost = parameters[i].size(); // Simplified

        layer_info_.push_back(info);
    }

    if (config_.profile_based) {
        profile_layers();
    }
}

void AutoModelParallel::partition_model(std::vector<std::vector<int>>& device_assignments) {
    device_assignments.resize(config_.num_devices);

    if (config_.optimize_communication) {
        optimize_partitioning();
    } else {
        // Simple greedy partitioning
        size_t memory_per_device = config_.memory_limit_per_device;
        int current_device = 0;
        size_t current_memory = 0;

        for (const auto& layer : layer_info_) {
            if (current_memory + layer.memory_size > memory_per_device &&
                current_device < config_.num_devices - 1) {
                current_device++;
                current_memory = 0;
            }

            device_assignments[current_device].push_back(layer.layer_id);
            current_memory += layer.memory_size;
        }
    }
}

float AutoModelParallel::estimate_communication_cost(
    const std::vector<std::vector<int>>& assignments) {
    float total_cost = 0.0f;

    // Estimate communication between devices
    for (size_t device = 0; device < assignments.size() - 1; ++device) {
        // Communication cost between consecutive devices
        const auto& current_layers = assignments[device];
        const auto& next_layers = assignments[device + 1];

        if (!current_layers.empty() && !next_layers.empty()) {
            int last_layer = current_layers.back();
            // Estimate activation size to transfer
            float activation_size = layer_info_[last_layer].memory_size * 0.1f;
            total_cost += activation_size;
        }
    }

    return total_cost;
}

float AutoModelParallel::estimate_memory_usage(const std::vector<int>& layer_assignment,
                                              int device) {
    float total_memory = 0.0f;

    for (int layer_id : layer_assignment) {
        if (layer_id < static_cast<int>(layer_info_.size())) {
            total_memory += layer_info_[layer_id].memory_size;
        }
    }

    return total_memory;
}

void AutoModelParallel::profile_layers() {
    // Profile actual execution time and memory usage
    // This would require running the model
    for (auto& layer : layer_info_) {
        // Measure actual computation cost
        layer.computation_cost = layer.memory_size; // Placeholder
    }
}

void AutoModelParallel::optimize_partitioning() {
    // Use dynamic programming to find optimal partitioning
    std::vector<std::vector<int>> assignments;
    dynamic_programming_partition(assignments);
}

void AutoModelParallel::dynamic_programming_partition(
    std::vector<std::vector<int>>& assignments) {
    int num_layers = layer_info_.size();
    int num_devices = config_.num_devices;

    // DP table: dp[i][j] = minimum cost to partition first i layers onto j devices
    std::vector<std::vector<float>> dp(num_layers + 1,
                                       std::vector<float>(num_devices + 1,
                                                         std::numeric_limits<float>::max()));
    std::vector<std::vector<int>> split_points(num_layers + 1,
                                               std::vector<int>(num_devices + 1, -1));

    dp[0][0] = 0.0f;

    for (int i = 1; i <= num_layers; ++i) {
        for (int j = 1; j <= num_devices && j <= i; ++j) {
            // Try all possible split points
            for (int k = j - 1; k < i; ++k) {
                // Assign layers [k, i) to device j-1
                std::vector<int> device_layers;
                for (int l = k; l < i; ++l) {
                    device_layers.push_back(l);
                }

                float memory = estimate_memory_usage(device_layers, j - 1);
                if (memory > config_.memory_limit_per_device) {
                    continue; // Invalid partition
                }

                float cost = dp[k][j - 1] + memory;
                if (cost < dp[i][j]) {
                    dp[i][j] = cost;
                    split_points[i][j] = k;
                }
            }
        }
    }

    // Reconstruct partition
    assignments.resize(num_devices);
    int current_layer = num_layers;
    for (int device = num_devices; device > 0; --device) {
        int split = split_points[current_layer][device];
        for (int l = split; l < current_layer; ++l) {
            assignments[device - 1].push_back(l);
        }
        current_layer = split;
    }
}

}} // namespace hala::distributed
