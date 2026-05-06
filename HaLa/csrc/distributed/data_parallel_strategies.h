#ifndef HALA_DISTRIBUTED_DATA_PARALLEL_STRATEGIES_H
#define HALA_DISTRIBUTED_DATA_PARALLEL_STRATEGIES_H

#include "backend.h"
#include "../core/tensor.h"
#include <memory>
#include <vector>
#include <queue>
#include <mutex>
#include <condition_variable>

namespace hala {
namespace distributed {

// Synchronous Data Parallel
class SyncDataParallel {
public:
    struct Config {
        size_t bucket_size_mb;
        bool overlap_communication;
        bool gradient_as_bucket_view;
        int num_buckets;
    };

    SyncDataParallel(std::shared_ptr<Backend> backend, const Config& config);

    void forward(const Tensor& input, Tensor& output);
    void backward(const Tensor& grad_output);
    void sync_gradients(std::vector<Tensor>& gradients);

    void register_hook(std::function<void(Tensor&)> pre_hook,
                      std::function<void(Tensor&)> post_hook);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    struct Bucket {
        std::vector<Tensor> gradients;
        size_t total_size;
        bool is_ready;
    };

    std::vector<Bucket> buckets_;
    std::vector<std::function<void(Tensor&)>> pre_hooks_;
    std::vector<std::function<void(Tensor&)>> post_hooks_;

    void create_buckets(std::vector<Tensor>& gradients);
    void reduce_bucket(Bucket& bucket);
    void overlap_communication_computation();
};

// Asynchronous Data Parallel
class AsyncDataParallel {
public:
    struct Config {
        int staleness_threshold;
        bool use_momentum_correction;
        float learning_rate_scaling;
        int async_buffer_size;
    };

    AsyncDataParallel(std::shared_ptr<Backend> backend, const Config& config);

    void forward(const Tensor& input, Tensor& output);
    void backward(const Tensor& grad_output);
    void async_update(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients);

    int get_staleness() const { return staleness_; }
    void set_staleness_threshold(int threshold) { config_.staleness_threshold = threshold; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int staleness_;

    struct AsyncBuffer {
        std::queue<std::vector<Tensor>> gradient_queue;
        std::mutex mutex;
        std::condition_variable cv;
    };

    AsyncBuffer buffer_;
    std::vector<Tensor> parameter_cache_;

    void push_gradients(const std::vector<Tensor>& gradients);
    bool pop_gradients(std::vector<Tensor>& gradients);
    void apply_momentum_correction(std::vector<Tensor>& gradients);
};

// Local SGD (Periodic Averaging)
class LocalSGD {
public:
    struct Config {
        int local_steps;
        float averaging_weight;
        bool adaptive_period;
        int warmup_steps;
    };

    LocalSGD(std::shared_ptr<Backend> backend, const Config& config);

    void local_update(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients);
    void global_sync(std::vector<Tensor>& parameters);

    bool should_sync() const;
    void reset_step_counter() { current_step_ = 0; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int current_step_;
    std::vector<Tensor> parameter_snapshot_;

    void compute_adaptive_period();
    void weighted_average(std::vector<Tensor>& parameters);
};

// Gradient Compression
class GradientCompressor {
public:
    enum class CompressionType {
        NONE,
        TOP_K,
        THRESHOLD,
        QUANTIZATION,
        POWER_SGD,
        RANDOMIZED_HADAMARD
    };

    struct Config {
        CompressionType type;
        float compression_ratio;
        float threshold;
        int top_k;
        int quantization_bits;
        bool error_feedback;
    };

    GradientCompressor(const Config& config);

    void compress(const Tensor& gradient, Tensor& compressed, std::vector<int>& indices);
    void decompress(const Tensor& compressed, const std::vector<int>& indices, Tensor& gradient);

    float get_compression_ratio() const;
    void accumulate_error(const Tensor& error);

private:
    Config config_;
    std::vector<Tensor> error_feedback_;

    void compress_top_k(const Tensor& gradient, Tensor& compressed, std::vector<int>& indices);
    void compress_threshold(const Tensor& gradient, Tensor& compressed, std::vector<int>& indices);
    void compress_quantize(const Tensor& gradient, Tensor& compressed);
    void compress_power_sgd(const Tensor& gradient, Tensor& compressed);
};

// Gradient Accumulation
class GradientAccumulator {
public:
    struct Config {
        int accumulation_steps;
        bool normalize_gradients;
        bool sync_on_accumulation;
    };

    GradientAccumulator(std::shared_ptr<Backend> backend, const Config& config);

    void accumulate(const std::vector<Tensor>& gradients);
    bool should_update() const;
    void get_accumulated_gradients(std::vector<Tensor>& gradients);
    void reset();

    int get_current_step() const { return current_step_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int current_step_;
    std::vector<Tensor> accumulated_gradients_;

    void normalize(std::vector<Tensor>& gradients);
};

// All-Reduce Strategies
class AllReduceStrategy {
public:
    enum class Algorithm {
        RING,
        TREE,
        BUTTERFLY,
        HALVING_DOUBLING,
        RECURSIVE_DOUBLING
    };

    struct Config {
        Algorithm algorithm;
        int chunk_size;
        bool use_compression;
    };

    AllReduceStrategy(std::shared_ptr<Backend> backend, const Config& config);

    void all_reduce(Tensor& tensor, ReduceOp op);
    void all_reduce_ring(Tensor& tensor, ReduceOp op);
    void all_reduce_tree(Tensor& tensor, ReduceOp op);
    void all_reduce_butterfly(Tensor& tensor, ReduceOp op);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    void reduce_scatter_ring(Tensor& tensor, ReduceOp op);
    void all_gather_ring(Tensor& tensor);
    void build_tree_topology(std::vector<std::vector<int>>& tree);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_DATA_PARALLEL_STRATEGIES_H
