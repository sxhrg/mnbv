#include "parallel.h"
#include <stdexcept>
#include <algorithm>
#include <cmath>

namespace hala {
namespace distributed {

// DataParallel Implementation
DataParallel::DataParallel(std::shared_ptr<Backend> backend)
    : backend_(backend), bucket_size_(25 * 1024 * 1024) {} // 25MB default

void DataParallel::forward(Tensor& input) {
    // In data parallel, each rank processes its own batch
    // No communication needed in forward pass
}

void DataParallel::backward(Tensor& grad_output) {
    // Gradients will be synchronized after backward pass
}

void DataParallel::sync_gradients(std::vector<Tensor>& gradients) {
    // Bucket gradients for efficient communication
    std::vector<std::vector<Tensor>> buckets;
    size_t current_bucket_size = 0;
    std::vector<Tensor> current_bucket;

    for (auto& grad : gradients) {
        size_t grad_size = grad.size() * sizeof(float);

        if (current_bucket_size + grad_size > bucket_size_ && !current_bucket.empty()) {
            buckets.push_back(current_bucket);
            current_bucket.clear();
            current_bucket_size = 0;
        }

        current_bucket.push_back(grad);
        current_bucket_size += grad_size;
    }

    if (!current_bucket.empty()) {
        buckets.push_back(current_bucket);
    }

    // AllReduce each bucket
    for (auto& bucket : buckets) {
        for (auto& grad : bucket) {
            backend_->all_reduce(grad, ReduceOp::AVERAGE);
        }
    }
}

// ModelParallel Implementation
ModelParallel::ModelParallel(std::shared_ptr<Backend> backend, int num_partitions)
    : backend_(backend), num_partitions_(num_partitions) {
    partition_id_ = backend_->get_rank() % num_partitions_;
}

void ModelParallel::partition_model(std::vector<Tensor>& weights) {
    partition_weights_.clear();
    int weights_per_partition = (weights.size() + num_partitions_ - 1) / num_partitions_;

    int start_idx = partition_id_ * weights_per_partition;
    int end_idx = std::min(start_idx + weights_per_partition,
                          static_cast<int>(weights.size()));

    for (int i = start_idx; i < end_idx; ++i) {
        partition_weights_.push_back(weights[i]);
    }
}

void ModelParallel::forward_partition(const Tensor& input, Tensor& output, int partition_id) {
    if (partition_id == partition_id_) {
        // Compute forward pass for this partition
        output = input; // Simplified
    }

    // Broadcast result to next partition
    if (partition_id < num_partitions_ - 1) {
        backend_->send(output, partition_id + 1, 0);
    }

    if (partition_id > 0 && partition_id_ == partition_id) {
        backend_->recv(output, partition_id - 1, 0);
    }
}

void ModelParallel::backward_partition(const Tensor& grad_output, Tensor& grad_input,
                                       int partition_id) {
    if (partition_id == partition_id_) {
        // Compute backward pass for this partition
        grad_input = grad_output; // Simplified
    }

    // Send gradient to previous partition
    if (partition_id > 0) {
        backend_->send(grad_input, partition_id - 1, 1);
    }

    if (partition_id < num_partitions_ - 1 && partition_id_ == partition_id) {
        backend_->recv(grad_input, partition_id + 1, 1);
    }
}

// PipelineParallel Implementation
PipelineParallel::PipelineParallel(std::shared_ptr<Backend> backend, int num_stages)
    : backend_(backend), num_stages_(num_stages), num_microbatches_(4) {
    stage_id_ = backend_->get_rank() % num_stages_;
}

void PipelineParallel::add_stage(int stage_id,
                                 std::function<Tensor(const Tensor&)> forward_fn,
                                 std::function<Tensor(const Tensor&)> backward_fn) {
    Stage stage;
    stage.stage_id = stage_id;
    stage.forward_fn = forward_fn;
    stage.backward_fn = backward_fn;
    stages_.push_back(stage);
}

void PipelineParallel::forward(const Tensor& input, Tensor& output) {
    // Split input into microbatches
    std::vector<Tensor> microbatches;
    // Simplified: assume input can be split evenly
    for (int i = 0; i < num_microbatches_; ++i) {
        microbatches.push_back(input); // In real impl, would split
    }

    // Process microbatches in pipeline fashion
    for (int i = 0; i < num_microbatches_; ++i) {
        Tensor micro_output;
        forward_stage(microbatches[i], micro_output);

        if (stage_id_ == num_stages_ - 1) {
            output = micro_output; // Last stage
        }
    }
}

void PipelineParallel::backward(const Tensor& grad_output, Tensor& grad_input) {
    // Process gradients in reverse pipeline order
    for (int i = num_microbatches_ - 1; i >= 0; --i) {
        Tensor micro_grad_input;
        backward_stage(grad_output, micro_grad_input);

        if (stage_id_ == 0) {
            grad_input = micro_grad_input; // First stage
        }
    }
}

void PipelineParallel::forward_stage(const Tensor& input, Tensor& output) {
    if (stage_id_ < static_cast<int>(stages_.size())) {
        output = stages_[stage_id_].forward_fn(input);
    }

    // Send to next stage
    if (stage_id_ < num_stages_ - 1) {
        backend_->send(output, stage_id_ + 1, 0);
    }

    // Receive from previous stage
    if (stage_id_ > 0) {
        Tensor recv_input;
        backend_->recv(recv_input, stage_id_ - 1, 0);
        output = stages_[stage_id_].forward_fn(recv_input);
    }
}

void PipelineParallel::backward_stage(const Tensor& grad_output, Tensor& grad_input) {
    if (stage_id_ < static_cast<int>(stages_.size())) {
        grad_input = stages_[stage_id_].backward_fn(grad_output);
    }

    // Send to previous stage
    if (stage_id_ > 0) {
        backend_->send(grad_input, stage_id_ - 1, 1);
    }

    // Receive from next stage
    if (stage_id_ < num_stages_ - 1) {
        Tensor recv_grad;
        backend_->recv(recv_grad, stage_id_ + 1, 1);
        grad_input = stages_[stage_id_].backward_fn(recv_grad);
    }
}

// HybridParallel Implementation
HybridParallel::HybridParallel(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {
    setup_parallel_groups();

    if (config_.use_data_parallel) {
        data_parallel_ = std::make_unique<DataParallel>(backend_);
    }

    if (config_.use_model_parallel) {
        model_parallel_ = std::make_unique<ModelParallel>(backend_, config_.model_parallel_size);
    }

    if (config_.use_pipeline_parallel) {
        pipeline_parallel_ = std::make_unique<PipelineParallel>(backend_,
                                                                config_.pipeline_parallel_size);
    }
}

void HybridParallel::setup_parallel_groups() {
    // Setup communication groups for different parallel strategies
    // In real implementation, would create separate communicators
}

void HybridParallel::forward(const Tensor& input, Tensor& output) {
    Tensor current = input;

    // Apply pipeline parallel
    if (pipeline_parallel_) {
        Tensor pipeline_output;
        pipeline_parallel_->forward(current, pipeline_output);
        current = pipeline_output;
    }

    // Apply model parallel
    if (model_parallel_) {
        Tensor model_output;
        int partition_id = model_parallel_->get_partition_id();
        model_parallel_->forward_partition(current, model_output, partition_id);
        current = model_output;
    }

    // Data parallel doesn't change forward pass
    if (data_parallel_) {
        data_parallel_->forward(current);
    }

    output = current;
}

void HybridParallel::backward(const Tensor& grad_output, Tensor& grad_input) {
    Tensor current_grad = grad_output;

    // Data parallel backward
    if (data_parallel_) {
        data_parallel_->backward(current_grad);
    }

    // Model parallel backward
    if (model_parallel_) {
        Tensor model_grad;
        int partition_id = model_parallel_->get_partition_id();
        model_parallel_->backward_partition(current_grad, model_grad, partition_id);
        current_grad = model_grad;
    }

    // Pipeline parallel backward
    if (pipeline_parallel_) {
        Tensor pipeline_grad;
        pipeline_parallel_->backward(current_grad, pipeline_grad);
        current_grad = pipeline_grad;
    }

    grad_input = current_grad;
}

void HybridParallel::sync_gradients(std::vector<Tensor>& gradients) {
    if (data_parallel_) {
        data_parallel_->sync_gradients(gradients);
    }
}

// TensorParallel Implementation
TensorParallel::TensorParallel(std::shared_ptr<Backend> backend, PartitionStrategy strategy)
    : backend_(backend), strategy_(strategy) {}

void TensorParallel::partition_tensor(const Tensor& tensor, std::vector<Tensor>& partitions) {
    switch (strategy_) {
        case PartitionStrategy::ROW_WISE:
            partition_row_wise(tensor, partitions);
            break;
        case PartitionStrategy::COLUMN_WISE:
            partition_column_wise(tensor, partitions);
            break;
        case PartitionStrategy::BLOCK_WISE:
            partition_block_wise(tensor, partitions);
            break;
    }
}

void TensorParallel::gather_tensor(const std::vector<Tensor>& partitions, Tensor& tensor) {
    // Gather partitions back into single tensor
    backend_->all_gather(partitions[backend_->get_rank()],
                        const_cast<std::vector<Tensor>&>(partitions));
}

void TensorParallel::forward(const Tensor& input, const Tensor& weight, Tensor& output) {
    // Partition weight matrix and compute partial results
    std::vector<Tensor> weight_partitions;
    partition_tensor(weight, weight_partitions);

    // Compute local matmul
    // output = input @ weight_partitions[rank]
    output = input; // Simplified
}

void TensorParallel::backward(const Tensor& grad_output, Tensor& grad_input,
                              Tensor& grad_weight) {
    // Compute gradients for partitioned tensors
    grad_input = grad_output; // Simplified
    grad_weight = grad_output; // Simplified
}

void TensorParallel::partition_row_wise(const Tensor& tensor, std::vector<Tensor>& partitions) {
    int world_size = backend_->get_world_size();
    auto shape = tensor.shape();
    int rows_per_partition = (shape[0] + world_size - 1) / world_size;

    partitions.resize(world_size);
    for (int i = 0; i < world_size; ++i) {
        int start_row = i * rows_per_partition;
        int end_row = std::min(start_row + rows_per_partition, shape[0]);
        // Create partition (simplified)
        partitions[i] = tensor;
    }
}

void TensorParallel::partition_column_wise(const Tensor& tensor, std::vector<Tensor>& partitions) {
    int world_size = backend_->get_world_size();
    auto shape = tensor.shape();
    int cols_per_partition = (shape[1] + world_size - 1) / world_size;

    partitions.resize(world_size);
    for (int i = 0; i < world_size; ++i) {
        int start_col = i * cols_per_partition;
        int end_col = std::min(start_col + cols_per_partition, shape[1]);
        // Create partition (simplified)
        partitions[i] = tensor;
    }
}

void TensorParallel::partition_block_wise(const Tensor& tensor, std::vector<Tensor>& partitions) {
    int world_size = backend_->get_world_size();
    int grid_size = static_cast<int>(std::sqrt(world_size));

    partitions.resize(world_size);
    for (int i = 0; i < world_size; ++i) {
        // Create block partition (simplified)
        partitions[i] = tensor;
    }
}

}} // namespace hala::distributed
