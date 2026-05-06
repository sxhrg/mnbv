#ifndef HALA_DISTRIBUTED_INFERENCE_H
#define HALA_DISTRIBUTED_INFERENCE_H

#include "backend.h"
#include "../core/tensor.h"
#include <memory>
#include <vector>
#include <queue>
#include <unordered_map>
#include <string>

namespace hala {
namespace distributed {

// Model Sharding for Inference
class ModelSharding {
public:
    enum class ShardingStrategy {
        LAYER_WISE,
        TENSOR_PARALLEL,
        PIPELINE_PARALLEL,
        HYBRID
    };

    struct Config {
        ShardingStrategy strategy;
        int num_shards;
        bool load_balance;
        size_t memory_limit_per_shard;
    };

    ModelSharding(std::shared_ptr<Backend> backend, const Config& config);

    void shard_model(const std::vector<Tensor>& parameters);
    void load_shard(int shard_id);
    void unload_shard(int shard_id);

    void forward_sharded(const Tensor& input, Tensor& output);

    int get_shard_id() const { return shard_id_; }
    int get_num_shards() const { return config_.num_shards; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    int shard_id_;

    struct Shard {
        int id;
        std::vector<Tensor> parameters;
        size_t memory_size;
        bool is_loaded;
    };

    std::vector<Shard> shards_;

    void shard_layer_wise(const std::vector<Tensor>& parameters);
    void shard_tensor_parallel(const std::vector<Tensor>& parameters);
    void balance_shards();
};

// Batch Inference
class BatchInference {
public:
    struct Config {
        int max_batch_size;
        int timeout_ms;
        bool dynamic_batching;
        bool continuous_batching;
        int prefill_batch_size;
        int decode_batch_size;
    };

    BatchInference(std::shared_ptr<Backend> backend, const Config& config);

    void add_request(const Tensor& input, int request_id);
    void process_batch();

    bool get_result(int request_id, Tensor& output);
    void cancel_request(int request_id);

    int get_pending_requests() const { return pending_requests_.size(); }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    struct InferenceRequest {
        int request_id;
        Tensor input;
        Tensor output;
        bool is_complete;
        std::chrono::system_clock::time_point arrival_time;
    };

    std::queue<InferenceRequest> pending_requests_;
    std::unordered_map<int, InferenceRequest> completed_requests_;

    void create_batch(std::vector<InferenceRequest>& batch);
    void execute_batch(std::vector<InferenceRequest>& batch);
    bool should_process_batch() const;
};

// Streaming Inference
class StreamingInference {
public:
    struct Config {
        int chunk_size;
        bool overlap_computation;
        int num_streams;
        bool prefetch_inputs;
    };

    StreamingInference(std::shared_ptr<Backend> backend, const Config& config);

    void start_stream(int stream_id);
    void stop_stream(int stream_id);

    void push_input_chunk(int stream_id, const Tensor& chunk);
    bool pop_output_chunk(int stream_id, Tensor& chunk);

    bool is_stream_active(int stream_id) const;

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    struct Stream {
        int id;
        bool is_active;
        std::queue<Tensor> input_queue;
        std::queue<Tensor> output_queue;
        std::mutex mutex;
    };

    std::unordered_map<int, Stream> streams_;

    void process_stream(int stream_id);
    void prefetch_next_chunk(int stream_id);
};

// Load Balancer
class LoadBalancer {
public:
    enum class Strategy {
        ROUND_ROBIN,
        LEAST_LOADED,
        WEIGHTED,
        LATENCY_AWARE,
        ADAPTIVE
    };

    struct WorkerInfo {
        int rank;
        int pending_requests;
        float avg_latency_ms;
        float utilization;
        bool is_available;
    };

    struct Config {
        Strategy strategy;
        int num_workers;
        bool health_check;
        int health_check_interval_ms;
    };

    LoadBalancer(std::shared_ptr<Backend> backend, const Config& config);

    int select_worker();
    void update_worker_status(int worker_id, const WorkerInfo& info);

    void mark_worker_busy(int worker_id);
    void mark_worker_idle(int worker_id);

    std::vector<WorkerInfo> get_worker_status() const { return workers_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    std::vector<WorkerInfo> workers_;
    int next_worker_; // For round-robin

    int select_round_robin();
    int select_least_loaded();
    int select_weighted();
    int select_latency_aware();
    int select_adaptive();

    void perform_health_check();
};

// KV Cache Management
class KVCacheManager {
public:
    struct Config {
        size_t cache_size_mb;
        bool enable_paging;
        int page_size;
        bool enable_compression;
        bool enable_offload;
        std::string offload_device;
    };

    KVCacheManager(std::shared_ptr<Backend> backend, const Config& config);

    void allocate_cache(int sequence_id, int max_length);
    void free_cache(int sequence_id);

    void store_kv(int sequence_id, int position, const Tensor& key, const Tensor& value);
    bool load_kv(int sequence_id, int position, Tensor& key, Tensor& value);

    void evict_lru();
    void prefetch_cache(int sequence_id);

    size_t get_cache_usage() const { return cache_usage_; }
    float get_cache_hit_rate() const;

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    size_t cache_usage_;

    struct CacheEntry {
        int sequence_id;
        int position;
        Tensor key;
        Tensor value;
        std::chrono::system_clock::time_point last_access;
        bool is_compressed;
    };

    std::unordered_map<int, std::vector<CacheEntry>> cache_;
    std::vector<int> lru_list_;

    int cache_hits_;
    int cache_misses_;

    void compress_entry(CacheEntry& entry);
    void decompress_entry(CacheEntry& entry);
    void offload_entry(const CacheEntry& entry);
    void load_entry(CacheEntry& entry);
};

// Speculative Decoding
class SpeculativeDecoding {
public:
    struct Config {
        int num_speculative_tokens;
        float acceptance_threshold;
        bool use_draft_model;
        int draft_model_size;
    };

    SpeculativeDecoding(std::shared_ptr<Backend> backend, const Config& config);

    void generate_speculative_tokens(const Tensor& input, std::vector<Tensor>& candidates);
    void verify_tokens(const std::vector<Tensor>& candidates, std::vector<bool>& accepted);

    void forward(const Tensor& input, Tensor& output);

    float get_acceptance_rate() const;

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    int total_speculative_tokens_;
    int accepted_tokens_;

    void draft_model_forward(const Tensor& input, std::vector<Tensor>& outputs);
    void target_model_verify(const std::vector<Tensor>& candidates, std::vector<bool>& accepted);
};

// Continuous Batching
class ContinuousBatching {
public:
    struct Config {
        int max_batch_size;
        int max_sequence_length;
        bool enable_preemption;
        bool enable_swapping;
        float memory_utilization_target;
    };

    ContinuousBatching(std::shared_ptr<Backend> backend, const Config& config);

    void add_sequence(int sequence_id, const Tensor& prompt);
    void step();

    bool is_sequence_complete(int sequence_id) const;
    void get_sequence_output(int sequence_id, std::vector<Tensor>& tokens);

    void preempt_sequence(int sequence_id);
    void resume_sequence(int sequence_id);

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    struct Sequence {
        int id;
        std::vector<Tensor> tokens;
        int current_position;
        bool is_complete;
        bool is_preempted;
        float priority;
    };

    std::vector<Sequence> active_sequences_;
    std::vector<Sequence> preempted_sequences_;

    void select_sequences_for_batch(std::vector<int>& sequence_ids);
    void execute_step(const std::vector<int>& sequence_ids);
    void update_sequences(const std::vector<int>& sequence_ids, const std::vector<Tensor>& outputs);

    bool should_preempt() const;
    int select_sequence_to_preempt();
};

// PagedAttention
class PagedAttention {
public:
    struct Config {
        int page_size;
        int num_pages;
        bool enable_block_sharing;
        bool enable_prefix_caching;
    };

    PagedAttention(std::shared_ptr<Backend> backend, const Config& config);

    void allocate_pages(int sequence_id, int num_tokens);
    void free_pages(int sequence_id);

    void forward(const Tensor& query, int sequence_id, Tensor& output);

    void share_prefix(int src_sequence_id, int dst_sequence_id, int prefix_length);

    int get_num_free_pages() const { return free_pages_.size(); }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;

    struct Page {
        int page_id;
        Tensor key_cache;
        Tensor value_cache;
        int ref_count;
    };

    std::vector<Page> pages_;
    std::vector<int> free_pages_;
    std::unordered_map<int, std::vector<int>> sequence_to_pages_;

    int allocate_page();
    void free_page(int page_id);
    void compute_attention_with_paging(const Tensor& query, const std::vector<int>& page_ids,
                                      Tensor& output);
};

// Distributed Inference Engine
class DistributedInferenceEngine {
public:
    struct Config {
        int num_workers;
        ModelSharding::Config sharding_config;
        BatchInference::Config batching_config;
        LoadBalancer::Config load_balancer_config;
        bool enable_kv_cache;
        bool enable_speculative_decoding;
        bool enable_continuous_batching;
    };

    DistributedInferenceEngine(std::shared_ptr<Backend> backend, const Config& config);

    void load_model(const std::vector<Tensor>& parameters);

    int submit_request(const Tensor& input);
    bool get_result(int request_id, Tensor& output);
    void cancel_request(int request_id);

    void start();
    void stop();

    struct Statistics {
        int total_requests;
        int completed_requests;
        float avg_latency_ms;
        float throughput_requests_per_sec;
        float gpu_utilization;
    };

    Statistics get_statistics() const { return stats_; }

private:
    std::shared_ptr<Backend> backend_;
    Config config_;
    Statistics stats_;

    std::unique_ptr<ModelSharding> model_sharding_;
    std::unique_ptr<BatchInference> batch_inference_;
    std::unique_ptr<LoadBalancer> load_balancer_;
    std::unique_ptr<KVCacheManager> kv_cache_;
    std::unique_ptr<SpeculativeDecoding> speculative_decoding_;
    std::unique_ptr<ContinuousBatching> continuous_batching_;

    bool is_running_;
    int next_request_id_;

    void worker_loop();
    void process_requests();
    void update_statistics();
};

// Inference Optimizer
class InferenceOptimizer {
public:
    struct Config {
        bool enable_kernel_fusion;
        bool enable_quantization;
        bool enable_pruning;
        bool enable_graph_optimization;
        int quantization_bits;
        float pruning_ratio;
    };

    InferenceOptimizer(const Config& config);

    void optimize_model(std::vector<Tensor>& parameters);

    void quantize_weights(std::vector<Tensor>& parameters);
    void prune_weights(std::vector<Tensor>& parameters);
    void fuse_layers(std::vector<Tensor>& parameters);

    float estimate_speedup() const;
    size_t estimate_memory_savings() const;

private:
    Config config_;

    void quantize_tensor(Tensor& tensor, int bits);
    void prune_tensor(Tensor& tensor, float ratio);
    void analyze_model(const std::vector<Tensor>& parameters);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_INFERENCE_H
