#ifndef HALA_MODEL_SERVING_H
#define HALA_MODEL_SERVING_H

#include "model_registry.h"
#include <vector>
#include <memory>
#include <future>
#include <queue>
#include <functional>

namespace hala {
namespace model_zoo {

// 批处理配置
struct BatchConfig {
    size_t max_batch_size = 32;
    size_t timeout_ms = 100;
    bool dynamic_batching = true;
};

// 推理请求
struct InferenceRequest {
    std::string request_id;
    Tensor input;
    std::promise<Tensor> result;
    std::chrono::system_clock::time_point timestamp;
};

// 推理结果
struct InferenceResult {
    std::string request_id;
    Tensor output;
    float inference_time_ms;
    bool success;
    std::string error_message;
};

// 模型服务器
class ModelServer {
public:
    explicit ModelServer(std::shared_ptr<Model> model,
                        const BatchConfig& config = BatchConfig());
    ~ModelServer();

    // 启动/停止服务
    void start();
    void stop();
    bool is_running() const;

    // 同步推理
    Tensor predict(const Tensor& input);
    std::vector<Tensor> predict_batch(const std::vector<Tensor>& inputs);

    // 异步推理
    std::future<Tensor> predict_async(const Tensor& input);
    std::vector<std::future<Tensor>> predict_batch_async(const std::vector<Tensor>& inputs);

    // 配置
    void set_batch_config(const BatchConfig& config);
    BatchConfig get_batch_config() const;

    // 统计信息
    struct Statistics {
        size_t total_requests;
        size_t successful_requests;
        size_t failed_requests;
        float avg_latency_ms;
        float avg_throughput;
        size_t current_queue_size;
    };

    Statistics get_statistics() const;
    void reset_statistics();

private:
    std::shared_ptr<Model> model_;
    BatchConfig config_;
    bool running_;

    std::queue<std::unique_ptr<InferenceRequest>> request_queue_;
    std::mutex queue_mutex_;
    std::condition_variable queue_cv_;

    std::thread worker_thread_;
    Statistics stats_;

    void worker_loop();
    void process_batch(std::vector<std::unique_ptr<InferenceRequest>>& batch);
};

// 模型集成服务
class EnsembleServer {
public:
    enum class Strategy {
        AVERAGE,        // 平均
        WEIGHTED,       // 加权平均
        VOTING,         // 投票
        STACKING        // 堆叠
    };

    EnsembleServer(const std::vector<std::shared_ptr<Model>>& models,
                   Strategy strategy = Strategy::AVERAGE);
    ~EnsembleServer();

    // 推理
    Tensor predict(const Tensor& input);
    std::vector<Tensor> predict_batch(const std::vector<Tensor>& inputs);

    // 设置权重（用于加权平均）
    void set_weights(const std::vector<float>& weights);

private:
    std::vector<std::shared_ptr<Model>> models_;
    Strategy strategy_;
    std::vector<float> weights_;

    Tensor combine_predictions(const std::vector<Tensor>& predictions);
};

// A/B测试服务
class ABTestServer {
public:
    struct ABConfig {
        std::shared_ptr<Model> model_a;
        std::shared_ptr<Model> model_b;
        float traffic_split = 0.5f;  // A模型流量比例
        bool collect_metrics = true;
    };

    explicit ABTestServer(const ABConfig& config);
    ~ABTestServer();

    // 推理（自动路由到A或B）
    Tensor predict(const Tensor& input);

    // 获取A/B测试结果
    struct ABMetrics {
        size_t requests_a;
        size_t requests_b;
        float avg_latency_a;
        float avg_latency_b;
        float accuracy_a;
        float accuracy_b;
    };

    ABMetrics get_metrics() const;
    void reset_metrics();

    // 调整流量分配
    void set_traffic_split(float split);

private:
    ABConfig config_;
    ABMetrics metrics_;
    std::mt19937 rng_;
    mutable std::mutex metrics_mutex_;
};

// 模型版本管理服务
class VersionedModelServer {
public:
    VersionedModelServer();
    ~VersionedModelServer();

    // 注册模型版本
    void register_version(const std::string& version,
                         std::shared_ptr<Model> model);

    // 设置活跃版本
    void set_active_version(const std::string& version);
    std::string get_active_version() const;

    // 推理（使用活跃版本）
    Tensor predict(const Tensor& input);

    // 使用特定版本推理
    Tensor predict_with_version(const Tensor& input,
                               const std::string& version);

    // 金丝雀发布
    void enable_canary(const std::string& canary_version, float traffic_ratio);
    void disable_canary();

    // 列出所有版本
    std::vector<std::string> list_versions() const;

private:
    std::unordered_map<std::string, std::shared_ptr<Model>> versions_;
    std::string active_version_;
    std::string canary_version_;
    float canary_traffic_ratio_;
    bool canary_enabled_;
    mutable std::mutex mutex_;
};

// 模型预热
class ModelWarmer {
public:
    explicit ModelWarmer(std::shared_ptr<Model> model);

    // 预热模型
    void warmup(const std::vector<Tensor>& sample_inputs,
               int num_iterations = 10);

    // 自动生成预热数据
    void warmup_auto(const std::vector<int>& input_shape,
                    int num_samples = 10);

private:
    std::shared_ptr<Model> model_;
};

} // namespace model_zoo
} // namespace hala

#endif // HALA_MODEL_SERVING_H
