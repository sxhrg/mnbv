// Example: Basic Distributed Training with Data Parallel
#include "distributed/trainer.h"
#include <iostream>
#include <vector>

using namespace hala::distributed;

int main(int argc, char** argv) {
    // Configure distributed training
    DistributedTrainer::TrainerConfig config;
    config.backend_type = BackendType::NCCL;
    config.parallel_mode = ParallelMode::DATA_PARALLEL;
    config.learning_rate = 0.001f;
    config.weight_decay = 0.0001f;
    config.gradient_accumulation_steps = 1;
    config.enable_mixed_precision = false;
    config.enable_gradient_compression = false;
    config.enable_comm_compute_overlap = true;
    config.gradient_bucket_size_mb = 25;
    config.enable_checkpointing = true;
    config.checkpoint_dir = "./checkpoints";
    config.checkpoint_interval = 1000;

    // Create and initialize trainer
    DistributedTrainer trainer(config);
    trainer.initialize(&argc, &argv);

    int rank = trainer.get_rank();
    int world_size = trainer.get_world_size();

    if (rank == 0) {
        std::cout << "Starting distributed training with " << world_size << " processes" << std::endl;
    }

    // Dummy model parameters
    std::vector<Tensor> parameters;
    parameters.push_back(Tensor({1000, 1000}));
    parameters.push_back(Tensor({1000, 100}));

    // Training loop
    int num_steps = 10000;
    for (int step = 0; step < num_steps; ++step) {
        // Create dummy input and target
        Tensor input({32, 1000});
        Tensor target({32, 100});

        // Define forward function
        auto forward_fn = [](const Tensor& x) -> Tensor {
            // Dummy forward pass
            return x;
        };

        // Training step
        trainer.train_step(parameters, forward_fn, input, target);

        // Logging
        if (step % 100 == 0 && rank == 0) {
            std::cout << "Step " << step << " completed" << std::endl;
        }

        // Checkpointing
        if (step % 1000 == 0 && step > 0) {
            trainer.save_checkpoint(step);
        }
    }

    trainer.finalize();
    return 0;
}
