#include "data_parallel_strategies.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace hala {
namespace distributed {

// ============================================================================
// SyncDataParallel Implementation
// ============================================================================

SyncDataParallel::SyncDataParallel(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {}

void SyncDataParallel::forward(const Tensor& input, Tensor& output) {
    // Forward pass is local, no communication needed
    output = input;
}

void SyncDataParallel::backward(const Tensor& grad_output) {
    // Backward pass computation is local
}

void SyncDataParallel::sync_gradients(std::vector<Tensor>& gradients) {
    if (buckets_.empty()) {
        create_buckets(gradients);
    }

    // Apply pre-hooks
    for (auto& hook : pre_hooks_) {
        for (auto& grad : gradients) {
            hook(grad);
        }
    }

    // Reduce each bucket
    for (auto& bucket : buckets_) {
        reduce_bucket(bucket);
    }

    // Apply post-hooks
    for (auto& hook : post_hooks_) {
        for (auto& grad : gradients) {
            hook(grad);
        }
    }
}

void SyncDataParallel::create_buckets(std::vector<Tensor>& gradients) {
    size_t bucket_size_bytes = config_.bucket_size_mb * 1024 * 1024;
    Bucket current_bucket;
    current_bucket.total_size = 0;
    current_bucket.is_ready = false;

    for (auto& grad : gradients) {
        size_t grad_size = grad.size() * sizeof(float);

        if (current_bucket.total_size + grad_size > bucket_size_bytes &&
            !current_bucket.gradients.empty()) {
            buckets_.push_back(current_bucket);
            current_bucket.gradients.clear();
            current_bucket.total_size = 0;
        }

        current_bucket.gradients.push_back(grad);
        current_bucket.total_size += grad_size;
    }

    if (!current_bucket.gradients.empty()) {
        buckets_.push_back(current_bucket);
    }
}

void SyncDataParallel::reduce_bucket(Bucket& bucket) {
    for (auto& grad : bucket.gradients) {
        backend_->all_reduce(grad, ReduceOp::AVERAGE);
    }
    bucket.is_ready = true;
}

void SyncDataParallel::overlap_communication_computation() {
    // Overlap gradient communication with backward computation
    std::vector<std::shared_ptr<CommunicationRequest>> requests;

    for (auto& bucket : buckets_) {
        for (auto& grad : bucket.gradients) {
            auto req = backend_->all_reduce_async(grad, ReduceOp::AVERAGE);
            requests.push_back(req);
        }
    }

    // Wait for all communications to complete
    for (auto& req : requests) {
        backend_->wait(req);
    }
}

void SyncDataParallel::register_hook(std::function<void(Tensor&)> pre_hook,
                                     std::function<void(Tensor&)> post_hook) {
    if (pre_hook) pre_hooks_.push_back(pre_hook);
    if (post_hook) post_hooks_.push_back(post_hook);
}

// ============================================================================
// AsyncDataParallel Implementation
// ============================================================================

AsyncDataParallel::AsyncDataParallel(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config), staleness_(0) {}

void AsyncDataParallel::forward(const Tensor& input, Tensor& output) {
    output = input;
}

void AsyncDataParallel::backward(const Tensor& grad_output) {
    // Backward computation is local
}

void AsyncDataParallel::async_update(std::vector<Tensor>& parameters,
                                     std::vector<Tensor>& gradients) {
    // Push gradients to async buffer
    push_gradients(gradients);

    // Try to pop and apply gradients
    std::vector<Tensor> buffered_gradients;
    if (pop_gradients(buffered_gradients)) {
        if (config_.use_momentum_correction) {
            apply_momentum_correction(buffered_gradients);
        }

        // Apply gradients to parameters
        for (size_t i = 0; i < parameters.size(); ++i) {
            // parameters[i] -= learning_rate * buffered_gradients[i]
            // Actual implementation would use proper tensor operations
        }

        staleness_++;
        if (staleness_ > config_.staleness_threshold) {
            // Force synchronization
            backend_->barrier();
            staleness_ = 0;
        }
    }
}

void AsyncDataParallel::push_gradients(const std::vector<Tensor>& gradients) {
    std::lock_guard<std::mutex> lock(buffer_.mutex);
    buffer_.gradient_queue.push(gradients);
    buffer_.cv.notify_one();
}

bool AsyncDataParallel::pop_gradients(std::vector<Tensor>& gradients) {
    std::lock_guard<std::mutex> lock(buffer_.mutex);
    if (buffer_.gradient_queue.empty()) {
        return false;
    }
    gradients = buffer_.gradient_queue.front();
    buffer_.gradient_queue.pop();
    return true;
}

void AsyncDataParallel::apply_momentum_correction(std::vector<Tensor>& gradients) {
    // Apply momentum correction to compensate for staleness
    float correction_factor = 1.0f / (1.0f + staleness_ * 0.1f);
    for (auto& grad : gradients) {
        // grad *= correction_factor
        // Actual implementation would use proper tensor operations
    }
}

// ============================================================================
// LocalSGD Implementation
// ============================================================================

LocalSGD::LocalSGD(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config), current_step_(0) {}

void LocalSGD::local_update(std::vector<Tensor>& parameters,
                           std::vector<Tensor>& gradients) {
    // Perform local SGD update without communication
    for (size_t i = 0; i < parameters.size(); ++i) {
        // parameters[i] -= learning_rate * gradients[i]
        // Actual implementation would use proper tensor operations
    }
    current_step_++;
}

void LocalSGD::global_sync(std::vector<Tensor>& parameters) {
    // Average parameters across all workers
    for (auto& param : parameters) {
        backend_->all_reduce(param, ReduceOp::AVERAGE);
    }
    current_step_ = 0;
}

bool LocalSGD::should_sync() const {
    if (current_step_ < config_.warmup_steps) {
        return true; // Sync every step during warmup
    }
    return current_step_ >= config_.local_steps;
}

void LocalSGD::compute_adaptive_period() {
    // Adaptively adjust local_steps based on convergence
    // This is a simplified version
    if (config_.adaptive_period) {
        // Increase period if training is stable
        config_.local_steps = std::min(config_.local_steps + 1, 100);
    }
}

void LocalSGD::weighted_average(std::vector<Tensor>& parameters) {
    for (auto& param : parameters) {
        // Apply weighted averaging
        backend_->all_reduce(param, ReduceOp::AVERAGE);
        // param *= config_.averaging_weight
    }
}

// ============================================================================
// GradientCompressor Implementation
// ============================================================================

GradientCompressor::GradientCompressor(const Config& config)
    : config_(config) {}

void GradientCompressor::compress(const Tensor& gradient, Tensor& compressed,
                                 std::vector<int>& indices) {
    switch (config_.type) {
        case CompressionType::TOP_K:
            compress_top_k(gradient, compressed, indices);
            break;
        case CompressionType::THRESHOLD:
            compress_threshold(gradient, compressed, indices);
            break;
        case CompressionType::QUANTIZATION:
            compress_quantize(gradient, compressed);
            break;
        case CompressionType::POWER_SGD:
            compress_power_sgd(gradient, compressed);
            break;
        default:
            compressed = gradient;
            break;
    }
}

void GradientCompressor::decompress(const Tensor& compressed,
                                   const std::vector<int>& indices,
                                   Tensor& gradient) {
    // Initialize gradient to zero
    gradient = Tensor(gradient.shape());

    // Restore compressed values at specified indices
    for (size_t i = 0; i < indices.size(); ++i) {
        // gradient[indices[i]] = compressed[i]
        // Actual implementation would use proper tensor operations
    }
}

void GradientCompressor::compress_top_k(const Tensor& gradient, Tensor& compressed,
                                       std::vector<int>& indices) {
    // Select top-k largest magnitude elements
    std::vector<std::pair<float, int>> values;
    // for each element in gradient:
    //     values.push_back({abs(element), index})

    // Sort by magnitude
    std::sort(values.begin(), values.end(),
              [](const auto& a, const auto& b) { return std::abs(a.first) > std::abs(b.first); });

    // Keep only top-k
    int k = std::min(config_.top_k, static_cast<int>(values.size()));
    compressed = Tensor({k});
    indices.resize(k);

    for (int i = 0; i < k; ++i) {
        // compressed[i] = values[i].first
        indices[i] = values[i].second;
    }
}

void GradientCompressor::compress_threshold(const Tensor& gradient, Tensor& compressed,
                                           std::vector<int>& indices) {
    // Keep only elements above threshold
    std::vector<float> values;
    indices.clear();

    // for each element in gradient:
    //     if abs(element) > threshold:
    //         values.push_back(element)
    //         indices.push_back(index)

    compressed = Tensor({static_cast<int>(values.size())});
    // Copy values to compressed tensor
}

void GradientCompressor::compress_quantize(const Tensor& gradient, Tensor& compressed) {
    // Quantize gradient to fewer bits
    int num_levels = 1 << config_.quantization_bits;

    // Find min and max values
    float min_val = 0.0f; // gradient.min()
    float max_val = 1.0f; // gradient.max()
    float scale = (max_val - min_val) / num_levels;

    compressed = Tensor(gradient.shape());
    // for each element:
    //     quantized = round((element - min_val) / scale)
    //     compressed[i] = quantized * scale + min_val
}

void GradientCompressor::compress_power_sgd(const Tensor& gradient, Tensor& compressed) {
    // PowerSGD: low-rank approximation
    // This is a simplified version
    int rank = std::max(1, static_cast<int>(gradient.size() * config_.compression_ratio));

    // Perform low-rank decomposition
    // gradient ≈ P * Q^T where P and Q are low-rank matrices
    compressed = Tensor({rank});
}

float GradientCompressor::get_compression_ratio() const {
    return config_.compression_ratio;
}

void GradientCompressor::accumulate_error(const Tensor& error) {
    if (config_.error_feedback) {
        error_feedback_.push_back(error);
    }
}

// ============================================================================
// GradientAccumulator Implementation
// ============================================================================

GradientAccumulator::GradientAccumulator(std::shared_ptr<Backend> backend,
                                         const Config& config)
    : backend_(backend), config_(config), current_step_(0) {}

void GradientAccumulator::accumulate(const std::vector<Tensor>& gradients) {
    if (accumulated_gradients_.empty()) {
        accumulated_gradients_ = gradients;
    } else {
        for (size_t i = 0; i < gradients.size(); ++i) {
            // accumulated_gradients_[i] += gradients[i]
            // Actual implementation would use proper tensor operations
        }
    }
    current_step_++;
}

bool GradientAccumulator::should_update() const {
    return current_step_ >= config_.accumulation_steps;
}

void GradientAccumulator::get_accumulated_gradients(std::vector<Tensor>& gradients) {
    gradients = accumulated_gradients_;

    if (config_.normalize_gradients) {
        normalize(gradients);
    }

    if (config_.sync_on_accumulation) {
        for (auto& grad : gradients) {
            backend_->all_reduce(grad, ReduceOp::AVERAGE);
        }
    }
}

void GradientAccumulator::reset() {
    accumulated_gradients_.clear();
    current_step_ = 0;
}

void GradientAccumulator::normalize(std::vector<Tensor>& gradients) {
    float scale = 1.0f / config_.accumulation_steps;
    for (auto& grad : gradients) {
        // grad *= scale
        // Actual implementation would use proper tensor operations
    }
}

// ============================================================================
// AllReduceStrategy Implementation
// ============================================================================

AllReduceStrategy::AllReduceStrategy(std::shared_ptr<Backend> backend, const Config& config)
    : backend_(backend), config_(config) {}

void AllReduceStrategy::all_reduce(Tensor& tensor, ReduceOp op) {
    switch (config_.algorithm) {
        case Algorithm::RING:
            all_reduce_ring(tensor, op);
            break;
        case Algorithm::TREE:
            all_reduce_tree(tensor, op);
            break;
        case Algorithm::BUTTERFLY:
            all_reduce_butterfly(tensor, op);
            break;
        default:
            backend_->all_reduce(tensor, op);
            break;
    }
}

void AllReduceStrategy::all_reduce_ring(Tensor& tensor, ReduceOp op) {
    // Ring all-reduce algorithm
    int rank = backend_->get_rank();
    int world_size = backend_->get_world_size();

    // Reduce-scatter phase
    reduce_scatter_ring(tensor, op);

    // All-gather phase
    all_gather_ring(tensor);
}

void AllReduceStrategy::reduce_scatter_ring(Tensor& tensor, ReduceOp op) {
    int rank = backend_->get_rank();
    int world_size = backend_->get_world_size();
    int chunk_size = (tensor.size() + world_size - 1) / world_size;

    for (int step = 0; step < world_size - 1; ++step) {
        int send_rank = (rank - step + world_size) % world_size;
        int recv_rank = (rank - step - 1 + world_size) % world_size;

        // Send chunk to next rank and receive from previous rank
        int send_offset = send_rank * chunk_size;
        int recv_offset = recv_rank * chunk_size;

        // Create chunk tensors
        // Tensor send_chunk = tensor.slice(send_offset, chunk_size);
        // Tensor recv_chunk = tensor.slice(recv_offset, chunk_size);

        // Send and receive
        int next_rank = (rank + 1) % world_size;
        int prev_rank = (rank - 1 + world_size) % world_size;

        // backend_->send(send_chunk, next_rank, step);
        // backend_->recv(recv_chunk, prev_rank, step);

        // Reduce received chunk
        // tensor.slice(recv_offset, chunk_size) += recv_chunk;
    }
}

void AllReduceStrategy::all_gather_ring(Tensor& tensor) {
    int rank = backend_->get_rank();
    int world_size = backend_->get_world_size();
    int chunk_size = (tensor.size() + world_size - 1) / world_size;

    for (int step = 0; step < world_size - 1; ++step) {
        int send_rank = (rank - step + 1 + world_size) % world_size;
        int recv_rank = (rank - step + world_size) % world_size;

        int send_offset = send_rank * chunk_size;
        int recv_offset = recv_rank * chunk_size;

        int next_rank = (rank + 1) % world_size;
        int prev_rank = (rank - 1 + world_size) % world_size;

        // Send and receive chunks
        // backend_->send(tensor.slice(send_offset, chunk_size), next_rank, step);
        // backend_->recv(tensor.slice(recv_offset, chunk_size), prev_rank, step);
    }
}

void AllReduceStrategy::all_reduce_tree(Tensor& tensor, ReduceOp op) {
    // Tree-based all-reduce
    std::vector<std::vector<int>> tree;
    build_tree_topology(tree);

    int rank = backend_->get_rank();

    // Reduce phase (bottom-up)
    for (int level = tree.size() - 1; level >= 0; --level) {
        for (int node : tree[level]) {
            if (node == rank) {
                // Receive from children and reduce
                // Send to parent
            }
        }
    }

    // Broadcast phase (top-down)
    for (size_t level = 0; level < tree.size(); ++level) {
        for (int node : tree[level]) {
            if (node == rank) {
                // Receive from parent
                // Send to children
            }
        }
    }
}

void AllReduceStrategy::all_reduce_butterfly(Tensor& tensor, ReduceOp op) {
    // Butterfly all-reduce algorithm
    int rank = backend_->get_rank();
    int world_size = backend_->get_world_size();

    int num_steps = static_cast<int>(std::log2(world_size));

    for (int step = 0; step < num_steps; ++step) {
        int partner = rank ^ (1 << step);

        if (partner < world_size) {
            // Exchange and reduce with partner
            Tensor recv_tensor(tensor.shape());

            // Send to partner
            backend_->send(tensor, partner, step);
            // Receive from partner
            backend_->recv(recv_tensor, partner, step);

            // Reduce
            // tensor += recv_tensor (or other reduce operation)
        }
    }
}

void AllReduceStrategy::build_tree_topology(std::vector<std::vector<int>>& tree) {
    int world_size = backend_->get_world_size();
    int height = static_cast<int>(std::log2(world_size)) + 1;

    tree.resize(height);

    // Build binary tree
    for (int rank = 0; rank < world_size; ++rank) {
        int level = 0;
        int temp = rank;
        while (temp > 0) {
            temp /= 2;
            level++;
        }
        tree[level].push_back(rank);
    }
}

}} // namespace hala::distributed
