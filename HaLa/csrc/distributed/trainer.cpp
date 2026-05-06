#include "trainer.h"
#include "mpi_backend.h"
#include "nccl_backend.h"
#include "gloo_backend.h"
#include <iostream>
#include <stdexcept>

namespace hala {
namespace distributed {

// DistributedTrainer Implementation
DistributedTrainer::DistributedTrainer(const TrainerConfig& config)
    : config_(config) {}

DistributedTrainer::~DistributedTrainer() {
    if (backend_) {
        finalize();
    }
}

void DistributedTrainer::initialize(int* argc, char*** argv) {
    setup_backend();
    backend_->initialize(argc, argv);

    setup_parallel_strategy();
    setup_optimizer();
    setup_performance_optimizations();
    setup_fault_tolerance();

    if (get_rank() == 0) {
        std::cout << "Distributed training initialized with " << get_world_size()
                  << " processes" << std::endl;
    }
}

void DistributedTrainer::finalize() {
    if (backend_) {
        backend_->finalize();
    }
}

void DistributedTrainer::setup_backend() {
    switch (config_.backend_type) {
        case BackendType::MPI:
            backend_ = std::make_shared<MPIBackend>();
            break;
        case BackendType::NCCL:
            backend_ = std::make_shared<NCCLBackend>();
            break;
        case BackendType::GLOO:
            backend_ = std::make_shared<GlooBackend>();
            break;
        default:
            throw std::runtime_error("Unsupported backend type");
    }
}

void DistributedTrainer::setup_parallel_strategy() {
    // Parallel strategy setup would go here
    // For now, we'll use data parallel by default
}

void DistributedTrainer::setup_optimizer() {
    DistributedOptimizer::Config opt_config;
    opt_config.learning_rate = config_.learning_rate;
    opt_config.weight_decay = config_.weight_decay;
    opt_config.gradient_accumulation_steps = config_.gradient_accumulation_steps;
    opt_config.use_gradient_compression = config_.enable_gradient_compression;
    opt_config.use_mixed_precision = config_.enable_mixed_precision;

    optimizer_ = OptimizerFactory::create(
        OptimizerFactory::OptimizerType::ADAM,
        backend_,
        opt_config
    );
}

void DistributedTrainer::setup_performance_optimizations() {
    // Setup gradient synchronization
    gradient_sync_ = std::make_unique<AllReduceSync>(backend_);
    gradient_sync_->set_bucket_size(config_.gradient_bucket_size_mb * 1024 * 1024);

    // Setup mixed precision training
    if (config_.enable_mixed_precision) {
        MixedPrecisionTraining::MixedPrecisionConfig mp_config;
        mp_config.enabled = true;
        mp_config.loss_scale = 1024.0f;
        mp_config.loss_scale_window = 1000;
        mp_config.min_loss_scale = 1.0f;
        mp_config.max_loss_scale = 65536.0f;
        mp_config.dynamic_loss_scale = true;

        mixed_precision_ = std::make_unique<MixedPrecisionTraining>(backend_, mp_config);
    }

    // Setup communication-computation overlap
    if (config_.enable_comm_compute_overlap) {
        comm_overlap_ = std::make_unique<CommComputeOverlap>(backend_);
    }
}

void DistributedTrainer::setup_fault_tolerance() {
    if (config_.enable_checkpointing) {
        CheckpointManager::CheckpointConfig ckpt_config;
        ckpt_config.checkpoint_dir = config_.checkpoint_dir;
        ckpt_config.save_interval = config_.checkpoint_interval;
        ckpt_config.max_checkpoints = 5;
        ckpt_config.async_save = false;
        ckpt_config.compress = false;

        checkpoint_manager_ = std::make_unique<CheckpointManager>(backend_, ckpt_config);
    }
}

void DistributedTrainer::train_step(std::vector<Tensor>& parameters,
                                    std::function<Tensor(const Tensor&)> forward_fn,
                                    const Tensor& input,
                                    const Tensor& target) {
    // Forward and backward pass
    std::vector<Tensor> gradients;
    forward_backward(forward_fn, input, target, gradients);

    // Optimization step
    optimize_step(parameters, gradients);
}

void DistributedTrainer::forward_backward(std::function<Tensor(const Tensor&)> forward_fn,
                                         const Tensor& input,
                                         const Tensor& target,
                                         std::vector<Tensor>& gradients) {
    // Forward pass
    Tensor output = forward_fn(input);

    // Compute loss (simplified)
    Tensor loss = output; // In real implementation, would compute actual loss

    // Scale loss for mixed precision
    if (mixed_precision_) {
        mixed_precision_->scale_loss(loss);
    }

    // Backward pass (simplified)
    // In real implementation, would compute actual gradients
    gradients.clear();
}

void DistributedTrainer::optimize_step(std::vector<Tensor>& parameters,
                                       std::vector<Tensor>& gradients) {
    // Unscale gradients if using mixed precision
    if (mixed_precision_) {
        mixed_precision_->unscale_gradients(gradients);

        // Check for gradient overflow
        if (!mixed_precision_->check_gradients_finite(gradients)) {
            if (get_rank() == 0) {
                std::cout << "Gradient overflow detected, skipping update" << std::endl;
            }
            return;
        }
    }

    // Synchronize gradients
    if (comm_overlap_) {
        comm_overlap_->overlap_backward_pass(gradients);
    } else {
        gradient_sync_->sync_gradients(gradients, ReduceOp::AVERAGE);
    }

    // Update parameters
    optimizer_->step(parameters, gradients);

    // Update loss scale
    if (mixed_precision_) {
        mixed_precision_->update_loss_scale();
    }
}

void DistributedTrainer::save_checkpoint(int step) {
    if (!checkpoint_manager_) return;

    // Gather parameters and optimizer state
    std::vector<Tensor> parameters;
    std::unordered_map<std::string, Tensor> optimizer_state;

    checkpoint_manager_->save_checkpoint(step, parameters, optimizer_state);

    if (get_rank() == 0) {
        std::cout << "Checkpoint saved at step " << step << std::endl;
    }
}

void DistributedTrainer::load_checkpoint(int step) {
    if (!checkpoint_manager_) return;

    std::vector<Tensor> parameters;
    std::unordered_map<std::string, Tensor> optimizer_state;

    if (checkpoint_manager_->load_checkpoint(step, parameters, optimizer_state)) {
        if (get_rank() == 0) {
            std::cout << "Checkpoint loaded from step " << step << std::endl;
        }
    } else {
        if (get_rank() == 0) {
            std::cout << "Failed to load checkpoint from step " << step << std::endl;
        }
    }
}

void DistributedTrainer::set_learning_rate(float lr) {
    config_.learning_rate = lr;
    if (optimizer_) {
        optimizer_->set_learning_rate(lr);
    }
}

float DistributedTrainer::get_learning_rate() const {
    if (optimizer_) {
        return optimizer_->get_learning_rate();
    }
    return config_.learning_rate;
}

// TrainingUtils Implementation
void TrainingUtils::print_training_info(const DistributedTrainer& trainer) {
    if (trainer.get_rank() == 0) {
        std::cout << "=== Distributed Training Info ===" << std::endl;
        std::cout << "World Size: " << trainer.get_world_size() << std::endl;
        std::cout << "Learning Rate: " << trainer.get_learning_rate() << std::endl;
        std::cout << "=================================" << std::endl;
    }
}

void TrainingUtils::log_metrics(int step, float loss, float learning_rate) {
    std::cout << "Step: " << step
              << " | Loss: " << loss
              << " | LR: " << learning_rate << std::endl;
}

void TrainingUtils::synchronize_random_seed(std::shared_ptr<Backend> backend, int seed) {
    // Broadcast seed from rank 0 to all ranks
    Tensor seed_tensor({1});
    float* data = static_cast<float*>(seed_tensor.data());
    data[0] = static_cast<float>(seed);

    backend->broadcast(seed_tensor, 0);

    // Set random seed on all ranks
    int synced_seed = static_cast<int>(data[0]);
    std::srand(synced_seed);
}

}} // namespace hala::distributed
