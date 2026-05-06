#include "performance.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace hala {
namespace distributed {

// CommComputeOverlap Implementation
CommComputeOverlap::CommComputeOverlap(std::shared_ptr<Backend> backend)
    : backend_(backend), overlap_enabled_(true) {}

void CommComputeOverlap::register_backward_hook(int layer_id,
                                                std::function<void(Tensor&)> hook) {
    if (layer_id >= static_cast<int>(backward_hooks_.size())) {
        backward_hooks_.resize(layer_id + 1);
    }
    backward_hooks_[layer_id] = hook;
}

void CommComputeOverlap::overlap_backward_pass(std::vector<Tensor>& gradients) {
    if (!overlap_enabled_) {
        // No overlap, just sync all gradients
        for (auto& grad : gradients) {
            backend_->all_reduce(grad, ReduceOp::AVERAGE);
        }
        return;
    }

    // Process gradients in reverse order (from last layer to first)
    for (int i = gradients.size() - 1; i >= 0; --i) {
        // Start async communication for this gradient
        auto req = backend_->all_reduce_async(gradients[i], ReduceOp::AVERAGE);
        pending_comms_.push_back(req);

        // Execute backward hook for next layer while communication happens
        if (i > 0 && i - 1 < static_cast<int>(backward_hooks_.size())) {
            if (backward_hooks_[i - 1]) {
                backward_hooks_[i - 1](gradients[i - 1]);
            }
        }
    }

    // Wait for all communications to complete
    for (auto& req : pending_comms_) {
        backend_->wait(req);
    }
    pending_comms_.clear();
}

// EfficientGradientBucketing Implementation
EfficientGradientBucketing::EfficientGradientBucketing(std::shared_ptr<Backend> backend,
                                                       const BucketConfig& config)
    : backend_(backend), config_(config) {}

void EfficientGradientBucketing::bucket_gradients(std::vector<Tensor>& gradients) {
    buckets_.clear();

    size_t bucket_size_bytes = config_.bucket_size_mb * 1024 * 1024;
    Bucket current_bucket;
    current_bucket.total_size = 0;

    // Process gradients in specified order
    auto process_order = gradients;
    if (config_.reverse_order) {
        std::reverse(process_order.begin(), process_order.end());
    }

    for (auto& grad : process_order) {
        size_t grad_size = grad.size() * sizeof(float);

        if (current_bucket.total_size + grad_size > bucket_size_bytes &&
            !current_bucket.tensors.empty()) {
            if (config_.flatten_tensors) {
                flatten_bucket(current_bucket);
            }
            buckets_.push_back(current_bucket);
            current_bucket.tensors.clear();
            current_bucket.total_size = 0;
        }

        current_bucket.tensors.push_back(grad);
        current_bucket.total_size += grad_size;
    }

    if (!current_bucket.tensors.empty()) {
        if (config_.flatten_tensors) {
            flatten_bucket(current_bucket);
        }
        buckets_.push_back(current_bucket);
    }
}

void EfficientGradientBucketing::sync_buckets() {
    for (auto& bucket : buckets_) {
        if (config_.flatten_tensors) {
            auto req = backend_->all_reduce_async(bucket.flattened, ReduceOp::AVERAGE);
            bucket.comm_req = req;
        } else {
            for (auto& tensor : bucket.tensors) {
                auto req = backend_->all_reduce_async(tensor, ReduceOp::AVERAGE);
                bucket.comm_req = req;
            }
        }
    }
}

void EfficientGradientBucketing::wait_all_buckets() {
    for (auto& bucket : buckets_) {
        if (bucket.comm_req) {
            backend_->wait(bucket.comm_req);
        }

        if (config_.flatten_tensors) {
            unflatten_bucket(bucket);
        }
    }
}

void EfficientGradientBucketing::flatten_bucket(Bucket& bucket) {
    size_t total_elements = 0;
    for (const auto& tensor : bucket.tensors) {
        total_elements += tensor.size();
    }

    bucket.flattened = Tensor({static_cast<int>(total_elements)});
    float* flat_data = static_cast<float*>(bucket.flattened.data());

    size_t offset = 0;
    for (const auto& tensor : bucket.tensors) {
        size_t size = tensor.size();
        std::memcpy(flat_data + offset, tensor.data(), size * sizeof(float));
        offset += size;
    }
}

void EfficientGradientBucketing::unflatten_bucket(Bucket& bucket) {
    const float* flat_data = static_cast<const float*>(bucket.flattened.data());

    size_t offset = 0;
    for (auto& tensor : bucket.tensors) {
        size_t size = tensor.size();
        std::memcpy(tensor.data(), flat_data + offset, size * sizeof(float));
        offset += size;
    }
}

// MixedPrecisionTraining Implementation
MixedPrecisionTraining::MixedPrecisionTraining(std::shared_ptr<Backend> backend,
                                               const MixedPrecisionConfig& config)
    : backend_(backend), config_(config), current_loss_scale_(config.loss_scale),
      scale_window_counter_(0), num_consecutive_overflows_(0) {}

void MixedPrecisionTraining::scale_loss(Tensor& loss) {
    if (!config_.enabled) return;

    float* data = static_cast<float*>(loss.data());
    size_t size = loss.size();

    for (size_t i = 0; i < size; ++i) {
        data[i] *= current_loss_scale_;
    }
}

void MixedPrecisionTraining::unscale_gradients(std::vector<Tensor>& gradients) {
    if (!config_.enabled) return;

    float scale = 1.0f / current_loss_scale_;

    for (auto& grad : gradients) {
        float* data = static_cast<float*>(grad.data());
        size_t size = grad.size();

        for (size_t i = 0; i < size; ++i) {
            data[i] *= scale;
        }
    }
}

void MixedPrecisionTraining::update_loss_scale() {
    if (!config_.dynamic_loss_scale) return;

    scale_window_counter_++;

    if (scale_window_counter_ >= config_.loss_scale_window) {
        // Increase loss scale if no overflows
        current_loss_scale_ = std::min(current_loss_scale_ * 2.0f, config_.max_loss_scale);
        scale_window_counter_ = 0;
        num_consecutive_overflows_ = 0;
    }
}

bool MixedPrecisionTraining::check_gradients_finite(const std::vector<Tensor>& gradients) {
    for (const auto& grad : gradients) {
        const float* data = static_cast<const float*>(grad.data());
        size_t size = grad.size();

        for (size_t i = 0; i < size; ++i) {
            if (!std::isfinite(data[i])) {
                num_consecutive_overflows_++;
                current_loss_scale_ = std::max(current_loss_scale_ / 2.0f,
                                              config_.min_loss_scale);
                scale_window_counter_ = 0;
                return false;
            }
        }
    }

    return true;
}

// DynamicBatchSize Implementation
DynamicBatchSize::DynamicBatchSize(std::shared_ptr<Backend> backend,
                                   const DynamicBatchConfig& config)
    : backend_(backend), config_(config),
      current_batch_size_(config.initial_batch_size),
      current_memory_usage_(0.0f) {}

void DynamicBatchSize::adjust_batch_size(float current_memory_usage) {
    if (!config_.auto_adjust) return;

    current_memory_usage_ = current_memory_usage;

    if (should_increase_batch_size()) {
        current_batch_size_ = std::min(
            static_cast<int>(current_batch_size_ * config_.adjustment_factor),
            config_.max_batch_size);
    } else if (should_decrease_batch_size()) {
        current_batch_size_ = std::max(
            static_cast<int>(current_batch_size_ / config_.adjustment_factor),
            config_.min_batch_size);
    }
}

bool DynamicBatchSize::should_increase_batch_size() const {
    return current_memory_usage_ < config_.target_memory_usage * 0.8f &&
           current_batch_size_ < config_.max_batch_size;
}

bool DynamicBatchSize::should_decrease_batch_size() const {
    return current_memory_usage_ > config_.target_memory_usage &&
           current_batch_size_ > config_.min_batch_size;
}

// OverlappedGradientAccumulation Implementation
OverlappedGradientAccumulation::OverlappedGradientAccumulation(
    std::shared_ptr<Backend> backend, int accumulation_steps)
    : backend_(backend), accumulation_steps_(accumulation_steps), current_step_(0) {}

void OverlappedGradientAccumulation::accumulate_gradient(const Tensor& gradient, int param_id) {
    if (accumulated_gradients_.empty()) {
        accumulated_gradients_.resize(param_id + 1);
    }

    if (param_id >= static_cast<int>(accumulated_gradients_.size())) {
        accumulated_gradients_.resize(param_id + 1);
    }

    if (accumulated_gradients_[param_id].size() == 0) {
        accumulated_gradients_[param_id] = gradient;
    } else {
        float* acc_data = static_cast<float*>(accumulated_gradients_[param_id].data());
        const float* grad_data = static_cast<const float*>(gradient.data());
        size_t size = gradient.size();

        for (size_t i = 0; i < size; ++i) {
            acc_data[i] += grad_data[i];
        }
    }

    current_step_++;
}

bool OverlappedGradientAccumulation::should_sync() const {
    return current_step_ >= accumulation_steps_;
}

void OverlappedGradientAccumulation::sync_accumulated_gradients(std::vector<Tensor>& gradients) {
    gradients = accumulated_gradients_;

    // Average accumulated gradients
    float scale = 1.0f / accumulation_steps_;
    for (auto& grad : gradients) {
        float* data = static_cast<float*>(grad.data());
        size_t size = grad.size();
        for (size_t i = 0; i < size; ++i) {
            data[i] *= scale;
        }
    }

    // Async sync
    for (auto& grad : gradients) {
        auto req = backend_->all_reduce_async(grad, ReduceOp::AVERAGE);
        pending_syncs_.push_back(req);
    }

    // Wait for all syncs
    for (auto& req : pending_syncs_) {
        backend_->wait(req);
    }
    pending_syncs_.clear();
}

void OverlappedGradientAccumulation::reset() {
    current_step_ = 0;
    accumulated_gradients_.clear();
}

// HierarchicalAllReduce Implementation
HierarchicalAllReduce::HierarchicalAllReduce(std::shared_ptr<Backend> backend,
                                             const HierarchyConfig& config)
    : backend_(backend), config_(config) {
    int rank = backend_->get_rank();
    node_id_ = rank / config_.ranks_per_node;
    local_rank_ = rank % config_.ranks_per_node;
}

void HierarchicalAllReduce::all_reduce(Tensor& tensor, ReduceOp op) {
    if (config_.use_intra_node_reduction) {
        intra_node_reduce(tensor, op);
    }

    if (config_.use_inter_node_reduction) {
        inter_node_reduce(tensor, op);
    }

    if (!config_.use_intra_node_reduction && !config_.use_inter_node_reduction) {
        backend_->all_reduce(tensor, op);
    }
}

void HierarchicalAllReduce::all_reduce_async(Tensor& tensor, ReduceOp op) {
    backend_->all_reduce_async(tensor, op);
}

void HierarchicalAllReduce::intra_node_reduce(Tensor& tensor, ReduceOp op) {
    // Reduce within node
    // Simplified - would use node-local communicator
    backend_->all_reduce(tensor, op);
}

void HierarchicalAllReduce::inter_node_reduce(Tensor& tensor, ReduceOp op) {
    // Reduce across nodes
    // Simplified - would use inter-node communicator
    if (local_rank_ == 0) {
        backend_->all_reduce(tensor, op);
    }
    backend_->broadcast(tensor, node_id_ * config_.ranks_per_node);
}

// CommunicationScheduler Implementation
CommunicationScheduler::CommunicationScheduler(std::shared_ptr<Backend> backend)
    : backend_(backend) {}

void CommunicationScheduler::schedule_task(Priority priority, std::function<void()> task) {
    CommTask comm_task;
    comm_task.priority = priority;
    comm_task.task = task;
    task_queue_.push_back(comm_task);
}

void CommunicationScheduler::execute_scheduled_tasks() {
    sort_tasks_by_priority();

    for (auto& task : task_queue_) {
        task.task();
    }
}

void CommunicationScheduler::wait_all() {
    for (auto& task : task_queue_) {
        if (task.request) {
            backend_->wait(task.request);
        }
    }
    task_queue_.clear();
}

void CommunicationScheduler::sort_tasks_by_priority() {
    std::sort(task_queue_.begin(), task_queue_.end(),
             [](const CommTask& a, const CommTask& b) {
                 return a.priority < b.priority;
             });
}

// TensorFusion Implementation
TensorFusion::TensorFusion(std::shared_ptr<Backend> backend, size_t fusion_threshold_mb)
    : backend_(backend), fusion_threshold_bytes_(fusion_threshold_mb * 1024 * 1024) {}

void TensorFusion::add_tensor(const Tensor& tensor) {
    tensors_to_fuse_.push_back(tensor);
}

void TensorFusion::fuse_and_communicate(ReduceOp op) {
    if (tensors_to_fuse_.empty()) return;

    fuse_tensors();
    backend_->all_reduce(fused_tensor_, op);
}

void TensorFusion::unfuse_tensors(std::vector<Tensor>& tensors) {
    tensors = tensors_to_fuse_;

    const float* fused_data = static_cast<const float*>(fused_tensor_.data());
    size_t offset = 0;

    for (auto& tensor : tensors) {
        size_t size = tensor.size();
        std::memcpy(tensor.data(), fused_data + offset, size * sizeof(float));
        offset += size;
    }

    tensors_to_fuse_.clear();
}

void TensorFusion::fuse_tensors() {
    size_t total_size = 0;
    for (const auto& tensor : tensors_to_fuse_) {
        total_size += tensor.size();
    }

    fused_tensor_ = Tensor({static_cast<int>(total_size)});
    float* fused_data = static_cast<float*>(fused_tensor_.data());

    size_t offset = 0;
    for (const auto& tensor : tensors_to_fuse_) {
        size_t size = tensor.size();
        std::memcpy(fused_data + offset, tensor.data(), size * sizeof(float));
        offset += size;
    }
}

// BandwidthAwareComm Implementation
BandwidthAwareComm::BandwidthAwareComm(std::shared_ptr<Backend> backend,
                                       const BandwidthInfo& info)
    : backend_(backend), bandwidth_info_(info) {}

void BandwidthAwareComm::optimize_communication_pattern(std::vector<Tensor>& tensors) {
    group_by_size(tensors);
    reorder_for_bandwidth(tensors);
}

float BandwidthAwareComm::estimate_communication_time(size_t data_size, bool intra_node) {
    float bandwidth = intra_node ? bandwidth_info_.intra_node_bandwidth
                                 : bandwidth_info_.inter_node_bandwidth;
    return (data_size / bandwidth) + bandwidth_info_.network_latency;
}

void BandwidthAwareComm::group_by_size(std::vector<Tensor>& tensors) {
    std::sort(tensors.begin(), tensors.end(),
             [](const Tensor& a, const Tensor& b) {
                 return a.size() < b.size();
             });
}

void BandwidthAwareComm::reorder_for_bandwidth(std::vector<Tensor>& tensors) {
    // Reorder to maximize bandwidth utilization
}

// PipelineCommunication Implementation
PipelineCommunication::PipelineCommunication(std::shared_ptr<Backend> backend,
                                             const PipelineConfig& config)
    : backend_(backend), config_(config) {
    current_stage_ = backend_->get_rank() % config_.num_stages;
}

void PipelineCommunication::send_activation(const Tensor& activation, int dest_stage) {
    int dest_rank = dest_stage;
    backend_->send(activation, dest_rank, 0);
}

void PipelineCommunication::recv_activation(Tensor& activation, int src_stage) {
    int src_rank = src_stage;
    backend_->recv(activation, src_rank, 0);
}

void PipelineCommunication::send_gradient(const Tensor& gradient, int dest_stage) {
    int dest_rank = dest_stage;
    backend_->send(gradient, dest_rank, 1);
}

void PipelineCommunication::recv_gradient(Tensor& gradient, int src_stage) {
    int src_rank = src_stage;
    backend_->recv(gradient, src_rank, 1);
}

void PipelineCommunication::execute_1f1b_schedule() {
    // 1F1B: 1 Forward 1 Backward schedule
    // Simplified implementation
}

// AdaptiveCommunication Implementation
AdaptiveCommunication::AdaptiveCommunication(std::shared_ptr<Backend> backend)
    : backend_(backend), current_strategy_(Strategy::RING_ALLREDUCE) {}

void AdaptiveCommunication::all_reduce_adaptive(Tensor& tensor, ReduceOp op) {
    Strategy strategy = select_best_strategy(tensor.size());

    switch (strategy) {
        case Strategy::RING_ALLREDUCE:
            ring_allreduce(tensor, op);
            break;
        case Strategy::TREE_ALLREDUCE:
            tree_allreduce(tensor, op);
            break;
        case Strategy::BUTTERFLY_ALLREDUCE:
            butterfly_allreduce(tensor, op);
            break;
        case Strategy::HIERARCHICAL:
            backend_->all_reduce(tensor, op);
            break;
    }
}

AdaptiveCommunication::Strategy AdaptiveCommunication::select_best_strategy(size_t tensor_size) {
    int world_size = backend_->get_world_size();

    // Small tensors: use tree
    if (tensor_size < 1024 * 1024) {
        return Strategy::TREE_ALLREDUCE;
    }

    // Medium tensors: use ring
    if (tensor_size < 100 * 1024 * 1024) {
        return Strategy::RING_ALLREDUCE;
    }

    // Large tensors with many ranks: use hierarchical
    if (world_size > 16) {
        return Strategy::HIERARCHICAL;
    }

    return Strategy::RING_ALLREDUCE;
}

void AdaptiveCommunication::ring_allreduce(Tensor& tensor, ReduceOp op) {
    backend_->all_reduce(tensor, op);
}

void AdaptiveCommunication::tree_allreduce(Tensor& tensor, ReduceOp op) {
    backend_->all_reduce(tensor, op);
}

void AdaptiveCommunication::butterfly_allreduce(Tensor& tensor, ReduceOp op) {
    backend_->all_reduce(tensor, op);
}

}} // namespace hala::distributed
