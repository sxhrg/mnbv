#include "gradient_sync.h"
#include <algorithm>
#include <cmath>
#include <thread>
#include <stdexcept>

namespace hala {
namespace distributed {

// GradientAccumulator Implementation
GradientAccumulator::GradientAccumulator(int accumulation_steps)
    : accumulation_steps_(accumulation_steps), current_step_(0) {}

void GradientAccumulator::accumulate(const std::vector<Tensor>& gradients) {
    if (accumulated_gradients_.empty()) {
        accumulated_gradients_ = gradients;
    } else {
        for (size_t i = 0; i < gradients.size(); ++i) {
            float* acc_data = static_cast<float*>(accumulated_gradients_[i].data());
            const float* grad_data = static_cast<const float*>(gradients[i].data());
            size_t size = gradients[i].size();

            for (size_t j = 0; j < size; ++j) {
                acc_data[j] += grad_data[j];
            }
        }
    }
    current_step_++;
}

bool GradientAccumulator::should_sync() const {
    return current_step_ >= accumulation_steps_;
}

void GradientAccumulator::get_accumulated_gradients(std::vector<Tensor>& gradients) {
    gradients = accumulated_gradients_;

    // Average the accumulated gradients
    float scale = 1.0f / accumulation_steps_;
    for (auto& grad : gradients) {
        float* data = static_cast<float*>(grad.data());
        size_t size = grad.size();
        for (size_t i = 0; i < size; ++i) {
            data[i] *= scale;
        }
    }
}

void GradientAccumulator::reset() {
    current_step_ = 0;
    accumulated_gradients_.clear();
}

// GradientCompressor Implementation
GradientCompressor::GradientCompressor(const CompressionConfig& config)
    : config_(config) {}

void GradientCompressor::compress(const Tensor& gradient, Tensor& compressed,
                                  std::vector<int>& indices) {
    switch (config_.type) {
        case CompressionType::NONE:
            compressed = gradient;
            break;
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
    }
}

void GradientCompressor::decompress(const Tensor& compressed, const std::vector<int>& indices,
                                    Tensor& gradient) {
    if (config_.type == CompressionType::NONE) {
        gradient = compressed;
        return;
    }

    // Initialize gradient to zero
    float* grad_data = static_cast<float*>(gradient.data());
    std::fill(grad_data, grad_data + gradient.size(), 0.0f);

    // Fill in compressed values
    const float* comp_data = static_cast<const float*>(compressed.data());
    for (size_t i = 0; i < indices.size(); ++i) {
        grad_data[indices[i]] = comp_data[i];
    }
}

void GradientCompressor::compress_top_k(const Tensor& gradient, Tensor& compressed,
                                        std::vector<int>& indices) {
    const float* data = static_cast<const float*>(gradient.data());
    size_t size = gradient.size();
    int k = static_cast<int>(size * config_.compression_ratio);

    // Find top-k elements by magnitude
    std::vector<std::pair<float, int>> values;
    for (size_t i = 0; i < size; ++i) {
        values.push_back({std::abs(data[i]), i});
    }

    std::partial_sort(values.begin(), values.begin() + k, values.end(),
                     [](const auto& a, const auto& b) { return a.first > b.first; });

    // Store top-k values and indices
    std::vector<float> top_k_values(k);
    indices.resize(k);
    for (int i = 0; i < k; ++i) {
        indices[i] = values[i].second;
        top_k_values[i] = data[indices[i]];
    }

    compressed = Tensor({k});
    std::memcpy(compressed.data(), top_k_values.data(), k * sizeof(float));
}

void GradientCompressor::compress_threshold(const Tensor& gradient, Tensor& compressed,
                                            std::vector<int>& indices) {
    const float* data = static_cast<const float*>(gradient.data());
    size_t size = gradient.size();

    std::vector<float> values;
    indices.clear();

    for (size_t i = 0; i < size; ++i) {
        if (std::abs(data[i]) > config_.threshold) {
            values.push_back(data[i]);
            indices.push_back(i);
        }
    }

    compressed = Tensor({static_cast<int>(values.size())});
    std::memcpy(compressed.data(), values.data(), values.size() * sizeof(float));
}

void GradientCompressor::compress_quantize(const Tensor& gradient, Tensor& compressed) {
    const float* data = static_cast<const float*>(gradient.data());
    size_t size = gradient.size();

    // Find min and max for quantization
    float min_val = *std::min_element(data, data + size);
    float max_val = *std::max_element(data, data + size);

    int num_levels = (1 << config_.num_bits) - 1;
    float scale = (max_val - min_val) / num_levels;

    compressed = Tensor({static_cast<int>(size)});
    float* comp_data = static_cast<float*>(compressed.data());

    for (size_t i = 0; i < size; ++i) {
        int quantized = static_cast<int>((data[i] - min_val) / scale);
        comp_data[i] = min_val + quantized * scale;
    }
}

void GradientCompressor::compress_power_sgd(const Tensor& gradient, Tensor& compressed) {
    // Simplified PowerSGD implementation
    compressed = gradient;
}

float GradientCompressor::get_compression_ratio() const {
    return config_.compression_ratio;
}

// AllReduceSync Implementation
AllReduceSync::AllReduceSync(std::shared_ptr<Backend> backend)
    : backend_(backend), bucket_size_(25 * 1024 * 1024) {}

void AllReduceSync::sync_gradients(std::vector<Tensor>& gradients, ReduceOp op) {
    bucket_and_reduce(gradients, op);
}

void AllReduceSync::sync_gradients_async(std::vector<Tensor>& gradients, ReduceOp op) {
    for (auto& grad : gradients) {
        auto req = backend_->all_reduce_async(grad, op);
        pending_requests_.push_back(req);
    }
}

void AllReduceSync::wait_all() {
    for (auto& req : pending_requests_) {
        backend_->wait(req);
    }
    pending_requests_.clear();
}

void AllReduceSync::bucket_and_reduce(std::vector<Tensor>& gradients, ReduceOp op) {
    GradientBucketing bucketing(bucket_size_ / (1024 * 1024));

    for (auto& grad : gradients) {
        bucketing.add_gradient(grad);
    }

    auto buckets = bucketing.get_buckets();
    for (auto& bucket : buckets) {
        for (auto& tensor : bucket.tensors) {
            backend_->all_reduce(tensor, op);
        }
    }
}

// GradientBucketing Implementation
GradientBucketing::GradientBucketing(size_t bucket_size_mb)
    : bucket_size_bytes_(bucket_size_mb * 1024 * 1024) {
    current_bucket_.total_size = 0;
    current_bucket_.is_ready = false;
}

void GradientBucketing::add_gradient(const Tensor& gradient) {
    size_t grad_size = gradient.size() * sizeof(float);

    if (current_bucket_.total_size + grad_size > bucket_size_bytes_ &&
        !current_bucket_.tensors.empty()) {
        current_bucket_.is_ready = true;
        buckets_.push_back(current_bucket_);
        current_bucket_.tensors.clear();
        current_bucket_.total_size = 0;
        current_bucket_.is_ready = false;
    }

    current_bucket_.tensors.push_back(gradient);
    current_bucket_.total_size += grad_size;
}

std::vector<GradientBucketing::Bucket> GradientBucketing::get_buckets() {
    if (!current_bucket_.tensors.empty()) {
        current_bucket_.is_ready = true;
        buckets_.push_back(current_bucket_);
    }
    return buckets_;
}

void GradientBucketing::reset() {
    buckets_.clear();
    current_bucket_.tensors.clear();
    current_bucket_.total_size = 0;
    current_bucket_.is_ready = false;
}

// AsyncGradientUpdater Implementation
AsyncGradientUpdater::AsyncGradientUpdater(std::shared_ptr<Backend> backend)
    : backend_(backend), is_syncing_(false) {}

void AsyncGradientUpdater::push_gradient(const Tensor& gradient, int param_id) {
    if (param_id >= static_cast<int>(gradient_buffers_.size())) {
        gradient_buffers_.resize(param_id + 1);
    }

    gradient_buffers_[param_id].gradient = gradient;
    gradient_buffers_[param_id].is_ready = true;
    gradient_buffers_[param_id].version++;

    pending_params_.push(param_id);
}

bool AsyncGradientUpdater::pull_gradient(Tensor& gradient, int param_id) {
    if (param_id >= static_cast<int>(gradient_buffers_.size())) {
        return false;
    }

    if (gradient_buffers_[param_id].is_ready) {
        gradient = gradient_buffers_[param_id].gradient;
        return true;
    }

    return false;
}

void AsyncGradientUpdater::start_background_sync() {
    is_syncing_ = true;
    std::thread(&AsyncGradientUpdater::background_sync_worker, this).detach();
}

void AsyncGradientUpdater::stop_background_sync() {
    is_syncing_ = false;
}

void AsyncGradientUpdater::background_sync_worker() {
    while (is_syncing_) {
        if (!pending_params_.empty()) {
            int param_id = pending_params_.front();
            pending_params_.pop();

            if (param_id < static_cast<int>(gradient_buffers_.size())) {
                backend_->all_reduce(gradient_buffers_[param_id].gradient, ReduceOp::AVERAGE);
            }
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

// OverlapScheduler Implementation
OverlapScheduler::OverlapScheduler(std::shared_ptr<Backend> backend)
    : backend_(backend) {}

void OverlapScheduler::schedule_gradient_sync(std::vector<Tensor>& gradients) {
    for (auto& grad : gradients) {
        Task task;
        task.type = Task::COMMUNICATION;
        task.fn = [this, &grad]() {
            auto req = backend_->all_reduce_async(grad, ReduceOp::AVERAGE);
            pending_comms_.push_back(req);
        };
        tasks_.push_back(task);
    }
}

void OverlapScheduler::schedule_computation(std::function<void()> compute_fn) {
    Task task;
    task.type = Task::COMPUTATION;
    task.fn = compute_fn;
    tasks_.push_back(task);
}

void OverlapScheduler::execute() {
    for (auto& task : tasks_) {
        task.fn();
    }
}

void OverlapScheduler::wait_all() {
    for (auto& req : pending_comms_) {
        backend_->wait(req);
    }
    pending_comms_.clear();
    tasks_.clear();
}

// DistributedGradientClipper Implementation
DistributedGradientClipper::DistributedGradientClipper(std::shared_ptr<Backend> backend,
                                                       ClipType type, float max_value)
    : backend_(backend), type_(type), max_value_(max_value) {}

void DistributedGradientClipper::clip_gradients(std::vector<Tensor>& gradients) {
    switch (type_) {
        case ClipType::NORM:
            clip_by_norm(gradients);
            break;
        case ClipType::VALUE:
            clip_by_value(gradients);
            break;
    }
}

float DistributedGradientClipper::compute_global_norm(const std::vector<Tensor>& gradients) {
    float local_norm_sq = 0.0f;

    for (const auto& grad : gradients) {
        const float* data = static_cast<const float*>(grad.data());
        size_t size = grad.size();

        for (size_t i = 0; i < size; ++i) {
            local_norm_sq += data[i] * data[i];
        }
    }

    // AllReduce to get global norm
    Tensor norm_tensor({1});
    float* norm_data = static_cast<float*>(norm_tensor.data());
    norm_data[0] = local_norm_sq;

    backend_->all_reduce(norm_tensor, ReduceOp::SUM);

    return std::sqrt(norm_data[0]);
}

void DistributedGradientClipper::clip_by_norm(std::vector<Tensor>& gradients) {
    float global_norm = compute_global_norm(gradients);

    if (global_norm > max_value_) {
        float scale = max_value_ / global_norm;

        for (auto& grad : gradients) {
            float* data = static_cast<float*>(grad.data());
            size_t size = grad.size();

            for (size_t i = 0; i < size; ++i) {
                data[i] *= scale;
            }
        }
    }
}

void DistributedGradientClipper::clip_by_value(std::vector<Tensor>& gradients) {
    for (auto& grad : gradients) {
        float* data = static_cast<float*>(grad.data());
        size_t size = grad.size();

        for (size_t i = 0; i < size; ++i) {
            data[i] = std::max(-max_value_, std::min(max_value_, data[i]));
        }
    }
}

}} // namespace hala::distributed
