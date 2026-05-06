#ifndef HALA_DISTRIBUTED_ADVANCED_FEATURES_H
#define HALA_DISTRIBUTED_ADVANCED_FEATURES_H

#include "backend.h"
#include "data_parallel_strategies.h"
#include "model_parallel_strategies.h"
#include "communication_optimization.h"
#include "performance_optimization.h"
#include "inference.h"
#include "../core/tensor.h"
#include <memory>
#include <vector>
#include <string>

namespace hala {
namespace distributed {

// Unified Distributed Training Manager
class DistributedTrainingManager {
public:
    struct Config {
        // Parallelism strategies
        bool use_data_parallel;
        bool use_tensor_parallel;
        bool use_pipeline_parallel;
        bool use_zero_optimization;

        int data_parallel_size;
        int tensor_parallel_size;
        int pipeline_parallel_size;
        int zero_stage;

        // Communication optimization
        bool enable_gradient_compression;
        bool enable_overlap_communication;
        bool enable_hierarchical_allreduce;

        // Performance optimization
        bool enable_mixed_precision;
        bool enable_activation_checkpointing;
        bool enable_gradient_accumulation;

        int gradient_accumulation_steps;
        float loss_scale;

        // Fault tolerance
        bool enable_checkpointing;
        bool enable_elastic_training;
        std::string checkpoint_dir;
        int checkpoint_interval;
    };

    DistributedTrainingManager(std::shared_ptr<Backend> backend, const Config& config);

    void initialize();
    void finalize();

    // Training loop
    void train_step(const Tensor& input, const Tensor& target,
                   std::vector<Tensor>& parameters, std::vector<Tensor>& gradients);

    void forward(const Tensor& input, Tensor& output);
    void backward(const Tensor& loss, std::vector<Tensor>& gradients);
    void optimizer_step(std::vector<Tensor>& parameters, std::vector<Tensor>& gradients);

    // Checkpoint management
    void save_checkpoint(int step);
    void load_checkpoint(int step);

    // Monitoring
    void print_statistics();
    float get_throughput() const;

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    // Strategy instances
    std::unique_ptr<SyncDataParallel> data_parallel_;
    std::unique_ptr<TensorParallel> tensor_parallel_;
    std::unique_ptr<PipelineParallel> pipeline_parallel_;
    std::unique_ptr<ThreeDParallel> three_d_parallel_;

    // Optimization instances
    std::unique_ptr<GradientCompressor> gradient_compressor_;
    std::unique_ptr<MixedPrecisionTraining> mixed_precision_;
    std::unique_ptr<ActivationCheckpointing> activation_checkpointing_;
    std::unique_ptr<GradientAccumulationOptimizer> gradient_accumulation_;

    // Fault tolerance
    std::unique_ptr<CheckpointManager> checkpoint_manager_;
    std::unique_ptr<ElasticTraining> elastic_training_;

    void setup_parallelism();
    void setup_optimizations();
    void setup_fault_tolerance();
};

// Unified Distributed Inference Manager
class DistributedInferenceManager {
public:
    struct Config {
        // Model sharding
        ModelSharding::ShardingStrategy sharding_strategy;
        int num_shards;

        // Batching
        bool enable_dynamic_batching;
        bool enable_continuous_batching;
        int max_batch_size;

        // KV cache
        bool enable_kv_cache;
        size_t kv_cache_size_mb;

        // Advanced features
        bool enable_speculative_decoding;
        bool enable_paged_attention;

        // Load balancing
        LoadBalancer::Strategy load_balance_strategy;
        int num_workers;
    };

    DistributedInferenceManager(std::shared_ptr<Backend> backend, const Config& config);

    void load_model(const std::vector<Tensor>& parameters);

    int submit_request(const Tensor& input);
    bool get_result(int request_id, Tensor& output);

    void start_serving();
    void stop_serving();

    struct InferenceStats {
        int total_requests;
        int completed_requests;
        float avg_latency_ms;
        float p50_latency_ms;
        float p95_latency_ms;
        float p99_latency_ms;
        float throughput_tokens_per_sec;
    };

    InferenceStats get_statistics() const;

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    std::unique_ptr<DistributedInferenceEngine> inference_engine_;
    std::unique_ptr<ModelSharding> model_sharding_;
    std::unique_ptr<LoadBalancer> load_balancer_;

    void setup_inference_pipeline();
};

// Auto-Tuner for Distributed Training
class DistributedAutoTuner {
public:
    struct Config {
        bool tune_batch_size;
        bool tune_learning_rate;
        bool tune_parallelism;
        bool tune_communication;

        int max_tuning_iterations;
        float tuning_budget_hours;
    };

    DistributedAutoTuner(std::shared_ptr<Backend> backend, const Config& config);

    void tune(DistributedTrainingManager::Config& training_config);

    struct TuningResult {
        int optimal_batch_size;
        float optimal_learning_rate;
        int optimal_data_parallel_size;
        int optimal_tensor_parallel_size;
        int optimal_pipeline_parallel_size;
        float expected_throughput;
        float expected_time_to_convergence;
    };

    TuningResult get_tuning_result() const { return result_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    TuningResult result_;

    void tune_batch_size(DistributedTrainingManager::Config& config);
    void tune_learning_rate(DistributedTrainingManager::Config& config);
    void tune_parallelism_strategy(DistributedTrainingManager::Config& config);
    void tune_communication_strategy(DistributedTrainingManager::Config& config);

    float evaluate_configuration(const DistributedTrainingManager::Config& config);
};

// Distributed Training Profiler
class DistributedTrainingProfiler {
public:
    struct ProfileConfig {
        bool profile_computation;
        bool profile_communication;
        bool profile_memory;
        bool profile_io;

        std::string output_dir;
        bool export_chrome_trace;
        bool export_tensorboard;
    };

    DistributedTrainingProfiler(std::shared_ptr<Backend> backend, const ProfileConfig& config);

    void start_profiling();
    void stop_profiling();

    void record_event(const std::string& name, float duration_ms);
    void record_memory_usage(size_t bytes);

    void export_profile();
    void analyze_bottlenecks();

    struct BottleneckAnalysis {
        std::string bottleneck_type;
        float percentage_of_time;
        std::string recommendation;
    };

    std::vector<BottleneckAnalysis> get_bottlenecks() const { return bottlenecks_; }

private:
    std::shared_ptr<Backend> backend_;
    ProfileConfig config_;
    bool is_profiling_;

    struct Event {
        std::string name;
        std::chrono::system_clock::time_point start_time;
        float duration_ms;
        size_t memory_bytes;
    };

    std::vector<Event> events_;
    std::vector<BottleneckAnalysis> bottlenecks_;

    void export_chrome_trace(const std::string& filename);
    void export_tensorboard(const std::string& logdir);
    void identify_bottlenecks();
};

// Distributed Hyperparameter Search
class DistributedHyperparameterSearch {
public:
    enum class SearchStrategy {
        GRID_SEARCH,
        RANDOM_SEARCH,
        BAYESIAN_OPTIMIZATION,
        POPULATION_BASED_TRAINING
    };

    struct Config {
        SearchStrategy strategy;
        int num_trials;
        int max_concurrent_trials;
        bool early_stopping;
        float early_stopping_threshold;
    };

    struct HyperparameterSpace {
        std::unordered_map<std::string, std::vector<float>> continuous_params;
        std::unordered_map<std::string, std::vector<int>> discrete_params;
    };

    DistributedHyperparameterSearch(std::shared_ptr<Backend> backend, const Config& config);

    void define_search_space(const HyperparameterSpace& space);
    void search(std::function<float(const std::unordered_map<std::string, float>&)> objective);

    struct SearchResult {
        std::unordered_map<std::string, float> best_params;
        float best_score;
        int num_trials_completed;
    };

    SearchResult get_best_result() const { return best_result_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    HyperparameterSpace search_space_;
    SearchResult best_result_;

    void grid_search(std::function<float(const std::unordered_map<std::string, float>&)> objective);
    void random_search(std::function<float(const std::unordered_map<std::string, float>&)> objective);
    void bayesian_optimization(std::function<float(const std::unordered_map<std::string, float>&)> objective);
    void population_based_training(std::function<float(const std::unordered_map<std::string, float>&)> objective);

    std::unordered_map<std::string, float> sample_hyperparameters();
    bool should_early_stop(float current_score);
};

// Distributed Model Serving
class DistributedModelServing {
public:
    struct Config {
        int num_replicas;
        int num_shards_per_replica;
        bool enable_autoscaling;
        int min_replicas;
        int max_replicas;
        float target_utilization;

        std::string model_path;
        std::string serving_protocol; // "grpc", "http", "triton"
        int port;
    };

    DistributedModelServing(std::shared_ptr<Backend> backend, const Config& config);

    void load_model();
    void start_serving();
    void stop_serving();

    void scale_up(int num_replicas);
    void scale_down(int num_replicas);

    struct ServingMetrics {
        int active_replicas;
        int total_requests;
        float avg_latency_ms;
        float throughput_qps;
        float cpu_utilization;
        float gpu_utilization;
    };

    ServingMetrics get_metrics() const { return metrics_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    ServingMetrics metrics_;

    std::vector<std::unique_ptr<DistributedInferenceEngine>> replicas_;

    void monitor_and_autoscale();
    void health_check();
};

// Federated Learning Support
class FederatedLearning {
public:
    struct Config {
        int num_clients;
        int clients_per_round;
        float client_fraction;
        bool secure_aggregation;
        bool differential_privacy;
        float privacy_budget;
    };

    FederatedLearning(std::shared_ptr<Backend> backend, const Config& config);

    void initialize_clients();
    void train_round();

    void client_update(int client_id, const std::vector<Tensor>& local_data,
                      std::vector<Tensor>& local_parameters);

    void aggregate_updates(const std::vector<std::vector<Tensor>>& client_updates,
                          std::vector<Tensor>& global_parameters);

    void apply_differential_privacy(std::vector<Tensor>& parameters);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    std::vector<int> selected_clients_;
    std::vector<Tensor> global_parameters_;

    void select_clients();
    void secure_aggregate(const std::vector<std::vector<Tensor>>& updates,
                         std::vector<Tensor>& aggregated);
    void add_noise_for_privacy(std::vector<Tensor>& parameters);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_ADVANCED_FEATURES_H
