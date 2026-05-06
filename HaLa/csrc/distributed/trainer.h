#ifndef HALA_DISTRIBUTED_TRAINER_H
#define HALA_DISTRIBUTED_TRAINER_H

#include "backend.h"
#include "parallel.h"
#include "optimizer.h"
#include "gradient_sync.h"
#include "fault_tolerance.h"
#include "performance.h"
#include "../core/tensor.h"
#include <memory>
#include <string>
#include <functional>

namespace hala {
namespace distributed {

// Distributed Trainer
class DistributedTrainer {
public:
    struct TrainerConfig {
        // Backend configuration
        BackendType backend_type;

        // Parallel strategy
        ParallelMode parallel_mode;
        int data_parallel_size;
        int model_parallel_size;
        int pipeline_parallel_size;

        // Optimizer configuration
        float learning_rate;
        float weight_decay;
        int gradient_accumulation_steps;

        // Performance optimization
        bool enable_mixed_precision;
        bool enable_gradient_compression;
        bool enable_comm_compute_overlap;
        size_t gradient_bucket_size_mb;

        // Fault tolerance
        bool enable_checkpointing;
        std::string checkpoint_dir;
        int checkpoint_interval;

        // Monitoring
        bool enable_profiling;
        int log_interval;
    };

    DistributedTrainer(const TrainerConfig& config);
    ~DistributedTrainer();

    void initialize(int* argc, char*** argv);
    void finalize();

    void train_step(std::vector<Tensor>& parameters,
                   std::function<Tensor(const Tensor&)> forward_fn,
                   const Tensor& input,
                   const Tensor& target);

    void save_checkpoint(int step);
    void load_checkpoint(int step);

    int get_rank() const { return backend_->get_rank(); }
    int get_world_size() const { return backend_->get_world_size(); }

    void set_learning_rate(float lr);
    float get_learning_rate() const;

private:
    TrainerConfig config_;
    std::shared_ptr<Backend> backend_;
    std::unique_ptr<DistributedOptimizer> optimizer_;
    std::unique_ptr<AllReduceSync> gradient_sync_;
    std::unique_ptr<CheckpointManager> checkpoint_manager_;
    std::unique_ptr<MixedPrecisionTraining> mixed_precision_;
    std::unique_ptr<CommComputeOverlap> comm_overlap_;

    void setup_backend();
    void setup_parallel_strategy();
    void setup_optimizer();
    void setup_performance_optimizations();
    void setup_fault_tolerance();

    void forward_backward(std::function<Tensor(const Tensor&)> forward_fn,
                         const Tensor& input,
                         const Tensor& target,
                         std::vector<Tensor>& gradients);

    void optimize_step(std::vector<Tensor>& parameters,
                      std::vector<Tensor>& gradients);
};

// Training Utilities
class TrainingUtils {
public:
    static void print_training_info(const DistributedTrainer& trainer);
    static void log_metrics(int step, float loss, float learning_rate);
    static void synchronize_random_seed(std::shared_ptr<Backend> backend, int seed);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_TRAINER_H
