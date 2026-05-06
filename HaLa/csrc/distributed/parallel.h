#ifndef HALA_DISTRIBUTED_PARALLEL_H
#define HALA_DISTRIBUTED_PARALLEL_H

#include "backend.h"
#include "../core/tensor.h"
#include <memory>
#include <vector>
#include <functional>

namespace hala {
namespace distributed {

enum class ParallelMode {
    DATA_PARALLEL,
    MODEL_PARALLEL,
    PIPELINE_PARALLEL,
    HYBRID
};

// Data Parallel
class DataParallel {
public:
    DataParallel(std::shared_ptr<Backend> backend);

    void forward(Tensor& input);
    void backward(Tensor& grad_output);
    void sync_gradients(std::vector<Tensor>& gradients);

    void set_bucket_size(size_t size) { bucket_size_ = size; }
    size_t get_bucket_size() const { return bucket_size_; }

private:
    std::shared_ptr<Backend> backend_;
    size_t bucket_size_;
    std::vector<std::shared_ptr<CommunicationRequest>> pending_requests_;
};

// Model Parallel
class ModelParallel {
public:
    ModelParallel(std::shared_ptr<Backend> backend, int num_partitions);

    void partition_model(std::vector<Tensor>& weights);
    void forward_partition(const Tensor& input, Tensor& output, int partition_id);
    void backward_partition(const Tensor& grad_output, Tensor& grad_input, int partition_id);

    int get_partition_id() const { return partition_id_; }
    int get_num_partitions() const { return num_partitions_; }

private:
    std::shared_ptr<Backend> backend_;
    int num_partitions_;
    int partition_id_;
    std::vector<Tensor> partition_weights_;
};

// Pipeline Parallel
class PipelineParallel {
public:
    struct Stage {
        int stage_id;
        std::function<Tensor(const Tensor&)> forward_fn;
        std::function<Tensor(const Tensor&)> backward_fn;
    };

    PipelineParallel(std::shared_ptr<Backend> backend, int num_stages);

    void add_stage(int stage_id,
                   std::function<Tensor(const Tensor&)> forward_fn,
                   std::function<Tensor(const Tensor&)> backward_fn);

    void forward(const Tensor& input, Tensor& output);
    void backward(const Tensor& grad_output, Tensor& grad_input);

    void set_num_microbatches(int num) { num_microbatches_ = num; }
    int get_num_microbatches() const { return num_microbatches_; }

private:
    std::shared_ptr<Backend> backend_;
    int num_stages_;
    int stage_id_;
    int num_microbatches_;
    std::vector<Stage> stages_;

    void forward_stage(const Tensor& input, Tensor& output);
    void backward_stage(const Tensor& grad_output, Tensor& grad_input);
};

// Hybrid Parallel (combines multiple strategies)
class HybridParallel {
public:
    struct Config {
        bool use_data_parallel;
        bool use_model_parallel;
        bool use_pipeline_parallel;
        int data_parallel_size;
        int model_parallel_size;
        int pipeline_parallel_size;
    };

    HybridParallel(std::shared_ptr<Backend> backend, const Config& config);

    void forward(const Tensor& input, Tensor& output);
    void backward(const Tensor& grad_output, Tensor& grad_input);
    void sync_gradients(std::vector<Tensor>& gradients);

    const Config& get_config() const { return config_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    std::unique_ptr<DataParallel> data_parallel_;
    std::unique_ptr<ModelParallel> model_parallel_;
    std::unique_ptr<PipelineParallel> pipeline_parallel_;

    void setup_parallel_groups();
};

// Tensor Parallel (for large tensors)
class TensorParallel {
public:
    enum class PartitionStrategy {
        ROW_WISE,
        COLUMN_WISE,
        BLOCK_WISE
    };

    TensorParallel(std::shared_ptr<Backend> backend, PartitionStrategy strategy);

    void partition_tensor(const Tensor& tensor, std::vector<Tensor>& partitions);
    void gather_tensor(const std::vector<Tensor>& partitions, Tensor& tensor);

    void forward(const Tensor& input, const Tensor& weight, Tensor& output);
    void backward(const Tensor& grad_output, Tensor& grad_input, Tensor& grad_weight);

private:
    std::shared_ptr<Backend> backend_;
    PartitionStrategy strategy_;

    void partition_row_wise(const Tensor& tensor, std::vector<Tensor>& partitions);
    void partition_column_wise(const Tensor& tensor, std::vector<Tensor>& partitions);
    void partition_block_wise(const Tensor& tensor, std::vector<Tensor>& partitions);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_PARALLEL_H
