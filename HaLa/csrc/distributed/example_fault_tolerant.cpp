// Example: Fault Tolerant Training with Elastic Scaling
#include "distributed/trainer.h"
#include "distributed/fault_tolerance.h"
#include <iostream>
#include <csignal>

using namespace hala::distributed;

volatile bool training_interrupted = false;

void signal_handler(int signal) {
    training_interrupted = true;
}

int main(int argc, char** argv) {
    // Setup signal handler
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    // Configure trainer with fault tolerance
    DistributedTrainer::TrainerConfig config;
    config.backend_type = BackendType::NCCL;
    config.parallel_mode = ParallelMode::DATA_PARALLEL;
    config.learning_rate = 0.001f;
    config.enable_checkpointing = true;
    config.checkpoint_dir = "./checkpoints";
    config.checkpoint_interval = 100;

    DistributedTrainer trainer(config);
    trainer.initialize(&argc, &argv);

    int rank = trainer.get_rank();
    int world_size = trainer.get_world_size();

    // Setup fault recovery
    auto backend = BackendFactory::create_backend(BackendType::NCCL);
    backend->initialize(&argc, &argv);

    FaultRecovery::RecoveryConfig recovery_config;
    recovery_config.strategy = FaultRecovery::RecoveryStrategy::CHECKPOINT_RESTORE;
    recovery_config.max_retries = 3;
    recovery_config.retry_delay_ms = 1000;
    recovery_config.auto_recovery = true;

    FaultRecovery fault_recovery(backend, recovery_config);

    // Setup elastic training
    ElasticTraining::ElasticConfig elastic_config;
    elastic_config.min_workers = 2;
    elastic_config.max_workers = 8;
    elastic_config.auto_scale = true;

    ElasticTraining elastic(backend, elastic_config);

    // Setup node health monitoring
    NodeHealthMonitor::MonitorConfig monitor_config;
    monitor_config.heartbeat_interval_ms = 1000;
    monitor_config.timeout_ms = 5000;
    monitor_config.cpu_threshold = 0.9f;
    monitor_config.memory_threshold = 0.9f;
    monitor_config.gpu_threshold = 0.95f;

    NodeHealthMonitor health_monitor(backend, monitor_config);
    health_monitor.start_monitoring();

    if (rank == 0) {
        std::cout << "=== Fault Tolerant Training ===" << std::endl;
        std::cout << "Initial workers: " << world_size << std::endl;
        std::cout << "Elastic scaling: Enabled" << std::endl;
        std::cout << "Auto recovery: Enabled" << std::endl;
        std::cout << "================================" << std::endl;
    }

    // Model parameters
    std::vector<Tensor> parameters;
    parameters.push_back(Tensor({2048, 2048}));
    parameters.push_back(Tensor({2048, 1000}));

    // Try to load latest checkpoint
    CheckpointManager::CheckpointConfig ckpt_config;
    ckpt_config.checkpoint_dir = "./checkpoints";
    ckpt_config.max_checkpoints = 5;

    CheckpointManager checkpoint_manager(backend, ckpt_config);
    int start_step = 0;
    int latest_checkpoint = checkpoint_manager.get_latest_checkpoint();

    if (latest_checkpoint >= 0) {
        std::unordered_map<std::string, Tensor> optimizer_state;
        if (checkpoint_manager.load_checkpoint(latest_checkpoint, parameters, optimizer_state)) {
            start_step = latest_checkpoint;
            if (rank == 0) {
                std::cout << "Resumed from checkpoint at step " << start_step << std::endl;
            }
        }
    }

    // Training loop with fault tolerance
    int num_steps = 10000;
    for (int step = start_step; step < num_steps && !training_interrupted; ++step) {
        try {
            // Check for faults
            if (fault_recovery.detect_fault()) {
                if (rank == 0) {
                    std::cout << "Fault detected at step " << step << std::endl;
                }
                fault_recovery.handle_fault();
                continue;
            }

            // Check node health
            auto unhealthy_nodes = health_monitor.get_unhealthy_nodes();
            if (!unhealthy_nodes.empty() && rank == 0) {
                std::cout << "Unhealthy nodes detected: ";
                for (int node : unhealthy_nodes) {
                    std::cout << node << " ";
                }
                std::cout << std::endl;
            }

            // Check if should scale
            if (elastic.should_scale_up()) {
                if (rank == 0) {
                    std::cout << "Scaling up workers..." << std::endl;
                }
                // In real implementation, would add new workers
            } else if (elastic.should_scale_down()) {
                if (rank == 0) {
                    std::cout << "Scaling down workers..." << std::endl;
                }
                // In real implementation, would remove workers
            }

            // Training step
            Tensor input({64, 2048});
            Tensor target({64, 1000});

            auto forward_fn = [](const Tensor& x) -> Tensor {
                return x;
            };

            trainer.train_step(parameters, forward_fn, input, target);

            // Regular checkpointing
            if (step % 100 == 0 && step > 0) {
                std::unordered_map<std::string, Tensor> optimizer_state;
                checkpoint_manager.save_checkpoint(step, parameters, optimizer_state);

                if (rank == 0) {
                    std::cout << "Checkpoint saved at step " << step << std::endl;
                }
            }

            // Logging
            if (step % 50 == 0 && rank == 0) {
                int num_workers = elastic.get_num_workers();
                std::cout << "Step " << step
                          << " | Workers: " << num_workers
                          << " | Retries: " << fault_recovery.get_retry_count()
                          << std::endl;
            }

        } catch (const std::exception& e) {
            if (rank == 0) {
                std::cerr << "Error at step " << step << ": " << e.what() << std::endl;
            }

            // Attempt recovery
            fault_recovery.handle_fault();

            // Load last checkpoint
            if (latest_checkpoint >= 0) {
                std::unordered_map<std::string, Tensor> optimizer_state;
                checkpoint_manager.load_checkpoint(latest_checkpoint, parameters, optimizer_state);
                if (rank == 0) {
                    std::cout << "Recovered from checkpoint " << latest_checkpoint << std::endl;
                }
            }
        }
    }

    // Save final checkpoint
    if (!training_interrupted) {
        std::unordered_map<std::string, Tensor> optimizer_state;
        checkpoint_manager.save_checkpoint(num_steps, parameters, optimizer_state);
        if (rank == 0) {
            std::cout << "Final checkpoint saved" << std::endl;
        }
    } else {
        if (rank == 0) {
            std::cout << "Training interrupted, saving checkpoint..." << std::endl;
        }
        std::unordered_map<std::string, Tensor> optimizer_state;
        checkpoint_manager.save_checkpoint(num_steps, parameters, optimizer_state);
    }

    health_monitor.stop_monitoring();
    trainer.finalize();
    backend->finalize();

    if (rank == 0) {
        std::cout << "Training completed with fault tolerance!" << std::endl;
    }

    return 0;
}
