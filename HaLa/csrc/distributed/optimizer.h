#ifndef HALA_DISTRIBUTED_OPTIMIZER_H
#define HALA_DISTRIBUTED_OPTIMIZER_H

#include "backend.h"
#include "gradient_sync.h"
#include "../core/tensor.h"
#include <memory>
#include <vector>
#include <unordered_map>

namespace hala {
namespace distributed {

// Base Distributed Optimizer
class DistributedOptimizer {
public:
    struct Config {
        float learning_rate;
        float weight_decay;
        int gradient_accumulation_steps;
        bool use_gradient_compression;
        bool use_mixed_precision;
    };

    DistributedOptimizer(std::shared_ptr<Backend> backend, const Config& config);
    virtual ~DistributedOptimizer() = default;

    virtual void step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) = 0;
    virtual void zero_grad() = 0;

    void set_learning_rate(float lr) { config_.learning_rate = lr; }
    float get_learning_rate() const { return config_.learning_rate; }

protected:
    std::shared_ptr<Backend> backend_;
    Config config_;
    std::unique_ptr<GradientAccumulator> accumulator_;
    std::unique_ptr<AllReduceSync> sync_;
};

// Distributed SGD
class DistributedSGD : public DistributedOptimizer {
public:
    struct SGDConfig : public Config {
        float momentum;
        bool nesterov;
    };

    DistributedSGD(std::shared_ptr<Backend> backend, const SGDConfig& config);

    void step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) override;
    void zero_grad() override;

private:
    SGDConfig sgd_config_;
    std::vector<Tensor> momentum_buffers_;
};

// Distributed Adam
class DistributedAdam : public DistributedOptimizer {
public:
    struct AdamConfig : public Config {
        float beta1;
        float beta2;
        float epsilon;
        bool amsgrad;
    };

    DistributedAdam(std::shared_ptr<Backend> backend, const AdamConfig& config);

    void step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) override;
    void zero_grad() override;

private:
    AdamConfig adam_config_;
    std::vector<Tensor> first_moment_;
    std::vector<Tensor> second_moment_;
    std::vector<Tensor> max_second_moment_;
    int step_count_;
};

// ZeRO Optimizer (Zero Redundancy Optimizer)
class ZeROOptimizer : public DistributedOptimizer {
public:
    enum class Stage {
        STAGE_1,  // Optimizer state partitioning
        STAGE_2,  // Gradient partitioning
        STAGE_3   // Parameter partitioning
    };

    struct ZeROConfig : public Config {
        Stage stage;
        bool offload_optimizer;
        bool offload_parameters;
        size_t partition_size;
    };

    ZeROOptimizer(std::shared_ptr<Backend> backend, const ZeROConfig& config);

    void step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) override;
    void zero_grad() override;

    void partition_optimizer_state();
    void partition_gradients();
    void partition_parameters();

private:
    ZeROConfig zero_config_;

    struct PartitionInfo {
        int rank;
        size_t start_idx;
        size_t end_idx;
    };

    std::vector<PartitionInfo> parameter_partitions_;
    std::vector<Tensor> local_optimizer_state_;
    std::unordered_map<int, Tensor> parameter_cache_;

    void gather_parameters(std::vector<Tensor>& parameters);
    void scatter_gradients(std::vector<Tensor>& gradients);
};

// Large Batch Training Optimizer
class LargeBatchOptimizer : public DistributedOptimizer {
public:
    struct LargeBatchConfig : public Config {
        float warmup_steps;
        float base_batch_size;
        float target_batch_size;
        bool use_lars;  // Layer-wise Adaptive Rate Scaling
        bool use_lamb;  // Layer-wise Adaptive Moments
    };

    LargeBatchOptimizer(std::shared_ptr<Backend> backend, const LargeBatchConfig& config);

    void step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) override;
    void zero_grad() override;

    float compute_adaptive_learning_rate(int step);

private:
    LargeBatchConfig lb_config_;
    int current_step_;

    void apply_lars(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients);
    void apply_lamb(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients);
    float compute_layer_lr(const Tensor& param, const Tensor& grad);
};

// Distributed AdamW
class DistributedAdamW : public DistributedOptimizer {
public:
    struct AdamWConfig : public Config {
        float beta1;
        float beta2;
        float epsilon;
    };

    DistributedAdamW(std::shared_ptr<Backend> backend, const AdamWConfig& config);

    void step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients) override;
    void zero_grad() override;

private:
    AdamWConfig adamw_config_;
    std::vector<Tensor> first_moment_;
    std::vector<Tensor> second_moment_;
    int step_count_;

    void apply_weight_decay(std::vector<Tensor>& parameters);
};

// Optimizer Factory
class OptimizerFactory {
public:
    enum class OptimizerType {
        SGD,
        ADAM,
        ADAMW,
        ZERO,
        LARGE_BATCH
    };

    static std::unique_ptr<DistributedOptimizer> create(
        OptimizerType type,
        std::shared_ptr<Backend> backend,
        const DistributedOptimizer::Config& config);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_OPTIMIZER_H
