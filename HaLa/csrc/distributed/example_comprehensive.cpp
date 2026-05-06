#include "advanced_features.h"
#include <iostream>
#include <vector>

using namespace hala::distributed;

// Example 1: 3D Parallel Training for Large Language Models
void example_3d_parallel_training() {
    std::cout << "=== Example 1: 3D Parallel Training ===" << std::endl;

    // Configure 3D parallelism for a 175B parameter model
    DistributedTrainingManager::Config config;

    // Parallelism strategy
    config.use_data_parallel = true;
    config.use_tensor_parallel = true;
    config.use_pipeline_parallel = true;
    config.data_parallel_size = 8;      // 8-way data parallelism
    config.tensor_parallel_size = 4;    // 4-way tensor parallelism
    config.pipeline_parallel_size = 4;  // 4-stage pipeline

    // ZeRO optimization
    config.use_zero_optimization = true;
    config.zero_stage = 3;  // Full parameter partitioning

    // Communication optimization
    config.enable_gradient_compression = true;
    config.enable_overlap_communication = true;
    config.enable_hierarchical_allreduce = true;

    // Performance optimization
    config.enable_mixed_precision = true;
    config.enable_activation_checkpointing = true;
    config.enable_gradient_accumulation = true;
    config.gradient_accumulation_steps = 8;
    config.loss_scale = 1024.0f;

    // Fault tolerance
    config.enable_checkpointing = true;
    config.enable_elastic_training = true;
    config.checkpoint_dir = "./checkpoints";
    config.checkpoint_interval = 1000;

    // Create backend and training manager
    auto backend = BackendFactory::create_backend(BackendType::NCCL);
    DistributedTrainingManager trainer(backend, config);

    // Initialize
    trainer.initialize();

    // Training loop
    int num_steps = 10000;
    std::vector<Tensor> parameters;  // Model parameters
    std::vector<Tensor> gradients;   // Gradients

    for (int step = 0; step < num_steps; ++step) {
        // Load batch
        Tensor input;   // Input data
        Tensor target;  // Target labels

        // Training step
        trainer.train_step(input, target, parameters, gradients);

        // Checkpoint
        if (step % config.checkpoint_interval == 0) {
            trainer.save_checkpoint(step);
        }

        // Print statistics
        if (step % 100 == 0) {
            trainer.print_statistics();
        }
    }

    // Finalize
    trainer.finalize();

    std::cout << "Training completed!" << std::endl;
}

// Example 2: High-Throughput Distributed Inference
void example_distributed_inference() {
    std::cout << "\n=== Example 2: Distributed Inference ===" << std::endl;

    // Configure inference
    DistributedInferenceManager::Config config;

    // Model sharding
    config.sharding_strategy = ModelSharding::ShardingStrategy::TENSOR_PARALLEL;
    config.num_shards = 4;

    // Batching
    config.enable_dynamic_batching = true;
    config.enable_continuous_batching = true;
    config.max_batch_size = 256;

    // KV cache
    config.enable_kv_cache = true;
    config.kv_cache_size_mb = 8192;

    // Advanced features
    config.enable_speculative_decoding = true;
    config.enable_paged_attention = true;

    // Load balancing
    config.load_balance_strategy = LoadBalancer::Strategy::LATENCY_AWARE;
    config.num_workers = 4;

    // Create backend and inference manager
    auto backend = BackendFactory::create_backend(BackendType::NCCL);
    DistributedInferenceManager inference(backend, config);

    // Load model
    std::vector<Tensor> model_parameters;  // Load model weights
    inference.load_model(model_parameters);

    // Start serving
    inference.start_serving();

    // Submit inference requests
    std::vector<int> request_ids;
    for (int i = 0; i < 100; ++i) {
        Tensor input;  // Input tensor
        int request_id = inference.submit_request(input);
        request_ids.push_back(request_id);
    }

    // Get results
    for (int request_id : request_ids) {
        Tensor output;
        if (inference.get_result(request_id, output)) {
            // Process output
            std::cout << "Request " << request_id << " completed" << std::endl;
        }
    }

    // Get statistics
    auto stats = inference.get_statistics();
    std::cout << "Total requests: " << stats.total_requests << std::endl;
    std::cout << "Completed: " << stats.completed_requests << std::endl;
    std::cout << "Avg latency: " << stats.avg_latency_ms << " ms" << std::endl;
    std::cout << "P99 latency: " << stats.p99_latency_ms << " ms" << std::endl;
    std::cout << "Throughput: " << stats.throughput_tokens_per_sec << " tokens/sec" << std::endl;

    // Stop serving
    inference.stop_serving();
}

// Example 3: Automatic Hyperparameter Tuning
void example_auto_tuning() {
    std::cout << "\n=== Example 3: Auto-Tuning ===" << std::endl;

    // Configure auto-tuner
    DistributedAutoTuner::Config tuner_config;
    tuner_config.tune_batch_size = true;
    tuner_config.tune_learning_rate = true;
    tuner_config.tune_parallelism = true;
    tuner_config.tune_communication = true;
    tuner_config.max_tuning_iterations = 50;
    tuner_config.tuning_budget_hours = 2.0f;

    auto backend = BackendFactory::create_backend(BackendType::NCCL);
    DistributedAutoTuner tuner(backend, tuner_config);

    // Initial training configuration
    DistributedTrainingManager::Config training_config;
    training_config.use_data_parallel = true;
    training_config.data_parallel_size = backend->get_world_size();

    // Run auto-tuning
    std::cout << "Starting auto-tuning..." << std::endl;
    tuner.tune(training_config);

    // Get optimal configuration
    auto result = tuner.get_tuning_result();
    std::cout << "Optimal configuration found:" << std::endl;
    std::cout << "  Batch size: " << result.optimal_batch_size << std::endl;
    std::cout << "  Learning rate: " << result.optimal_learning_rate << std::endl;
    std::cout << "  Data parallel size: " << result.optimal_data_parallel_size << std::endl;
    std::cout << "  Tensor parallel size: " << result.optimal_tensor_parallel_size << std::endl;
    std::cout << "  Pipeline parallel size: " << result.optimal_pipeline_parallel_size << std::endl;
    std::cout << "  Expected throughput: " << result.expected_throughput << " samples/sec" << std::endl;
}

// Example 4: Performance Profiling and Optimization
void example_profiling() {
    std::cout << "\n=== Example 4: Performance Profiling ===" << std::endl;

    // Configure profiler
    DistributedTrainingProfiler::ProfileConfig profile_config;
    profile_config.profile_computation = true;
    profile_config.profile_communication = true;
    profile_config.profile_memory = true;
    profile_config.profile_io = true;
    profile_config.output_dir = "./profiles";
    profile_config.export_chrome_trace = true;
    profile_config.export_tensorboard = true;

    auto backend = BackendFactory::create_backend(BackendType::NCCL);
    DistributedTrainingProfiler profiler(backend, profile_config);

    // Start profiling
    profiler.start_profiling();

    // Run training for profiling
    DistributedTrainingManager::Config config;
    config.use_data_parallel = true;
    config.data_parallel_size = backend->get_world_size();

    DistributedTrainingManager trainer(backend, config);
    trainer.initialize();

    // Profile 100 steps
    std::vector<Tensor> parameters, gradients;
    for (int step = 0; step < 100; ++step) {
        Tensor input, target;
        trainer.train_step(input, target, parameters, gradients);
    }

    // Stop profiling
    profiler.stop_profiling();

    // Analyze bottlenecks
    profiler.analyze_bottlenecks();
    profiler.export_profile();

    // Get recommendations
    auto bottlenecks = profiler.get_bottlenecks();
    std::cout << "Performance bottlenecks identified:" << std::endl;
    for (const auto& bottleneck : bottlenecks) {
        std::cout << "  " << bottleneck.bottleneck_type << ": "
                  << bottleneck.percentage_of_time << "%" << std::endl;
        std::cout << "    Recommendation: " << bottleneck.recommendation << std::endl;
    }

    trainer.finalize();
}

// Example 5: Hyperparameter Search
void example_hyperparameter_search() {
    std::cout << "\n=== Example 5: Hyperparameter Search ===" << std::endl;

    // Configure search
    DistributedHyperparameterSearch::Config search_config;
    search_config.strategy = DistributedHyperparameterSearch::SearchStrategy::BAYESIAN_OPTIMIZATION;
    search_config.num_trials = 100;
    search_config.max_concurrent_trials = 4;
    search_config.early_stopping = true;
    search_config.early_stopping_threshold = 0.5f;

    auto backend = BackendFactory::create_backend(BackendType::NCCL);
    DistributedHyperparameterSearch search(backend, search_config);

    // Define search space
    DistributedHyperparameterSearch::HyperparameterSpace space;
    space.continuous_params["learning_rate"] = {1e-5f, 1e-4f, 1e-3f, 1e-2f};
    space.continuous_params["weight_decay"] = {0.0f, 0.01f, 0.1f};
    space.discrete_params["batch_size"] = {16, 32, 64, 128};
    space.discrete_params["num_layers"] = {12, 24, 36};

    search.define_search_space(space);

    // Define objective function
    auto objective = [](const std::unordered_map<std::string, float>& params) -> float {
        // Train model with given hyperparameters and return validation score
        float learning_rate = params.at("learning_rate");
        int batch_size = static_cast<int>(params.at("batch_size"));

        // Simulate training and return score
        float score = 0.9f;  // Placeholder
        return score;
    };

    // Run search
    std::cout << "Starting hyperparameter search..." << std::endl;
    search.search(objective);

    // Get best result
    auto result = search.get_best_result();
    std::cout << "Best hyperparameters found:" << std::endl;
    for (const auto& [name, value] : result.best_params) {
        std::cout << "  " << name << ": " << value << std::endl;
    }
    std::cout << "Best score: " << result.best_score << std::endl;
    std::cout << "Trials completed: " << result.num_trials_completed << std::endl;
}

// Example 6: Federated Learning
void example_federated_learning() {
    std::cout << "\n=== Example 6: Federated Learning ===" << std::endl;

    // Configure federated learning
    FederatedLearning::Config config;
    config.num_clients = 100;
    config.clients_per_round = 10;
    config.client_fraction = 0.1f;
    config.secure_aggregation = true;
    config.differential_privacy = true;
    config.privacy_budget = 1.0f;

    auto backend = BackendFactory::create_backend(BackendType::NCCL);
    FederatedLearning fl(backend, config);

    // Initialize clients
    fl.initialize_clients();

    // Federated training rounds
    int num_rounds = 100;
    for (int round = 0; round < num_rounds; ++round) {
        std::cout << "Round " << round << std::endl;

        // Train round
        fl.train_round();

        // Evaluate global model
        // float accuracy = evaluate_model(global_parameters);
        // std::cout << "  Global accuracy: " << accuracy << std::endl;
    }

    std::cout << "Federated learning completed!" << std::endl;
}

int main(int argc, char** argv) {
    std::cout << "HaLa Distributed Training - Comprehensive Examples" << std::endl;
    std::cout << "===================================================" << std::endl;

    // Run examples
    example_3d_parallel_training();
    example_distributed_inference();
    example_auto_tuning();
    example_profiling();
    example_hyperparameter_search();
    example_federated_learning();

    std::cout << "\nAll examples completed successfully!" << std::endl;

    return 0;
}
