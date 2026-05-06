// Example: Advanced Distributed Training with Mixed Precision and ZeRO
#include "distributed/trainer.h"
#include "distributed/optimizer.h"
#include "distributed/performance.h"
#include <iostream>

using namespace hala::distributed;

int main(int argc, char** argv) {
    // Advanced configuration
    DistributedTrainer::TrainerConfig config;
    config.backend_type = BackendType::NCCL;
    config.parallel_mode = ParallelMode::HYBRID;
    config.data_parallel_size = 4;
    config.model_parallel_size = 2;
    config.pipeline_parallel_size = 1;
    config.learning_rate = 0.001f;
    config.weight_decay = 0.01f;
    config.gradient_accumulation_steps = 4;
    config.enable_mixed_precision = true;
    config.enable_gradient_compression = true;
    config.enable_comm_compute_overlap = true;
    config.gradient_bucket_size_mb = 25;
    config.enable_checkpointing = true;
    config.checkpoint_dir = "./checkpoints";
    config.checkpoint_interval = 500;

    DistributedTrainer trainer(config);
    trainer.initialize(&argc, &argv);

    int rank = trainer.get_rank();
    int world_size = trainer.get_world_size();

    if (rank == 0) {
        std::cout << "=== Advanced Distributed Training ===" << std::endl;
        std::cout << "World Size: " << world_size << std::endl;
        std::cout << "Mixed Precision: Enabled" << std::endl;
        std::cout << "Gradient Compression: Enabled" << std::endl;
        std::cout << "Communication Overlap: Enabled" << std::endl;
        std::cout << "=====================================" << std::endl;
    }

    // Large model parameters
    std::vector<Tensor> parameters;
    parameters.push_back(Tensor({4096, 4096}));
    parameters.push_back(Tensor({4096, 4096}));
    parameters.push_back(Tensor({4096, 1000}));

    // Setup ZeRO optimizer
    auto backend = BackendFactory::create_backend(BackendType::NCCL);
    backend->initialize(&argc, &argv);

    ZeROOptimizer::ZeROConfig zero_config;
    zero_config.learning_rate = 0.001f;
    zero_config.weight_decay = 0.01f;
    zero_config.stage = ZeROOptimizer::Stage::STAGE_2;
    zero_config.offload_optimizer = false;
    zero_config.offload_parameters = false;

    ZeROOptimizer zero_optimizer(backend, zero_config);

    // Setup mixed precision
    MixedPrecisionTraining::MixedPrecisionConfig mp_config;
    mp_config.enabled = true;
    mp_config.loss_scale = 1024.0f;
    mp_config.dynamic_loss_scale = true;
    mp_config.min_loss_scale = 1.0f;
    mp_config.max_loss_scale = 65536.0f;

    MixedPrecisionTraining mixed_precision(backend, mp_config);

    // Setup gradient compression
    GradientCompressor::CompressionConfig comp_config;
    comp_config.type = GradientCompressor::CompressionType::TOP_K;
    comp_config.compression_ratio = 0.1f;

    GradientCompressor compressor(comp_config);

    // Training loop
    int num_steps = 50000;
    for (int step = 0; step < num_steps; ++step) {
        // Create batch
        Tensor input({64, 4096});
        Tensor target({64, 1000});

        // Forward pass
        auto forward_fn = [](const Tensor& x) -> Tensor {
            return x;
        };

        Tensor output = forward_fn(input);
        Tensor loss = output;

        // Scale loss for mixed precision
        mixed_precision.scale_loss(loss);

        // Backward pass (compute gradients)
        std::vector<Tensor> gradients;
        for (const auto& param : parameters) {
            gradients.push_back(Tensor(param.shape()));
        }

        // Unscale gradients
        mixed_precision.unscale_gradients(gradients);

        // Check for gradient overflow
        if (!mixed_precision.check_gradients_finite(gradients)) {
            if (rank == 0) {
                std::cout << "Step " << step << ": Gradient overflow, skipping" << std::endl;
            }
            continue;
        }

        // Compress gradients
        std::vector<Tensor> compressed_gradients;
        std::vector<std::vector<int>> indices;
        for (const auto& grad : gradients) {
            Tensor compressed;
            std::vector<int> idx;
            compressor.compress(grad, compressed, idx);
            compressed_gradients.push_back(compressed);
            indices.push_back(idx);
        }

        // Optimizer step with ZeRO
        zero_optimizer.step(parameters, gradients);

        // Update loss scale
        mixed_precision.update_loss_scale();

        // Logging
        if (step % 100 == 0 && rank == 0) {
            float current_loss_scale = mixed_precision.get_loss_scale();
            std::cout << "Step " << step
                      << " | Loss Scale: " << current_loss_scale
                      << " | Compression Ratio: " << compressor.get_compression_ratio()
                      << std::endl;
        }

        // Checkpointing
        if (step % 500 == 0 && step > 0) {
            trainer.save_checkpoint(step);
        }

        // Learning rate decay
        if (step % 10000 == 0 && step > 0) {
            float new_lr = trainer.get_learning_rate() * 0.1f;
            trainer.set_learning_rate(new_lr);
            if (rank == 0) {
                std::cout << "Learning rate updated to: " << new_lr << std::endl;
            }
        }
    }

    trainer.finalize();
    backend->finalize();

    if (rank == 0) {
        std::cout << "Training completed successfully!" << std::endl;
    }

    return 0;
}
