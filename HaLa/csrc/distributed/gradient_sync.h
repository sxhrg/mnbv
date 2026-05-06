#ifndef HALA_DISTRIBUTED_GRADIENT_SYNC_H
#define HALA_DISTRIBUTED_GRADIENT_SYNC_H

#include "backend.h"
#include "../core/tensor.h"
#include <memory>
#include <vector>
#include <queue>

namespace hala {
namespace distributed {

// Gradient Accumulation
class GradientAccumulator {
public:
    GradientAccumulator(int accumulation_steps);

    void accumulate(const std::vector<Tensor>& gradients);
    bool should_sync() const;
    void get_accumulated_gradients(std::vector<Tensor>& gradients);
    void reset();

    int get_current_step() const { return current_step_; }
    int get_accumulation_steps() const { return accumulation_steps_; }

private:
    int accumulation_steps_;
    int current_step_;
    std::vector<Tensor> accumulated_gradients_;
};

// Gradient Compression
class GradientCompressor {
public:
    enum class CompressionType {
        NONE,
        TOP_K,
        THRESHOLD,
        QUANTIZATION,
        POWER_SGD
    };

    struct CompressionConfig {
        CompressionType type;
        float compression_ratio;  // For top-k
        float threshold;          // For threshold compression
        int num_bits;            // For quantization
    };

    GradientCompressor(const CompressionConfig& config);

    void compress(const Tensor& gradient, Tensor& compressed, std::vector<int>& indices);
    void decompress(const Tensor& compressed, const std::vector<int>& indices, Tensor& gradient);

    float get_compression_ratio() const;

private:
    CompressionConfig config_;

    void compress_top_k(const Tensor& gradient, Tensor& compressed, std::vector<int>& indices);
    void compress_threshold(const Tensor& gradient, Tensor& compressed, std::vector<int>& indices);
    void compress_quantize(const Tensor& gradient, Tensor& compressed);
    void compress_power_sgd(const Tensor& gradient, Tensor& compressed);
};

// AllReduce Synchronization
class AllReduceSync {
public:
    AllReduceSync(std::shared_ptr<Backend> backend);

    void sync_gradients(std::vector<Tensor>& gradients, ReduceOp op = ReduceOp::AVERAGE);
    void sync_gradients_async(std::vector<Tensor>& gradients, ReduceOp op = ReduceOp::AVERAGE);
    void wait_all();

    void set_bucket_size(size_t size) { bucket_size_ = size; }
    size_t get_bucket_size() const { return bucket_size_; }

private:
    std::shared_ptr<Backend> backend_;
    size_t bucket_size_;
    std::vector<std::shared_ptr<CommunicationRequest>> pending_requests_;

    void bucket_and_reduce(std::vector<Tensor>& gradients, ReduceOp op);
};

// Gradient Bucketing
class GradientBucketing {
public:
    struct Bucket {
        std::vector<Tensor> tensors;
        size_t total_size;
        bool is_ready;
    };

    GradientBucketing(size_t bucket_size_mb);

    void add_gradient(const Tensor& gradient);
    std::vector<Bucket> get_buckets();
    void reset();

    size_t get_num_buckets() const { return buckets_.size(); }

private:
    size_t bucket_size_bytes_;
    std::vector<Bucket> buckets_;
    Bucket current_bucket_;
};

// Asynchronous Gradient Update
class AsyncGradientUpdater {
public:
    AsyncGradientUpdater(std::shared_ptr<Backend> backend);

    void push_gradient(const Tensor& gradient, int param_id);
    bool pull_gradient(Tensor& gradient, int param_id);

    void start_background_sync();
    void stop_background_sync();

    bool is_syncing() const { return is_syncing_; }

private:
    std::shared_ptr<Backend> backend_;
    bool is_syncing_;

    struct GradientBuffer {
        Tensor gradient;
        bool is_ready;
        int version;
    };

    std::vector<GradientBuffer> gradient_buffers_;
    std::queue<int> pending_params_;

    void background_sync_worker();
};

// Communication-Computation Overlap
class OverlapScheduler {
public:
    OverlapScheduler(std::shared_ptr<Backend> backend);

    void schedule_gradient_sync(std::vector<Tensor>& gradients);
    void schedule_computation(std::function<void()> compute_fn);

    void execute();
    void wait_all();

private:
    std::shared_ptr<Backend> backend_;

    struct Task {
        enum Type { COMMUNICATION, COMPUTATION };
        Type type;
        std::function<void()> fn;
        std::shared_ptr<CommunicationRequest> comm_req;
    };

    std::vector<Task> tasks_;
    std::vector<std::shared_ptr<CommunicationRequest>> pending_comms_;
};

// Gradient Clipping (for distributed training)
class DistributedGradientClipper {
public:
    enum class ClipType {
        NORM,
        VALUE
    };

    DistributedGradientClipper(std::shared_ptr<Backend> backend, ClipType type, float max_value);

    void clip_gradients(std::vector<Tensor>& gradients);
    float compute_global_norm(const std::vector<Tensor>& gradients);

private:
    std::shared_ptr<Backend> backend_;
    ClipType type_;
    float max_value_;

    void clip_by_norm(std::vector<Tensor>& gradients);
    void clip_by_value(std::vector<Tensor>& gradients);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_GRADIENT_SYNC_H
