#include "model_serving.h"
#include <random>
#include <algorithm>
#include <stdexcept>

namespace hala {
namespace model_zoo {

// ModelServer Implementation
ModelServer::ModelServer(std::shared_ptr<Model> model, const BatchConfig& config)
    : model_(model), config_(config), running_(false) {
    stats_ = {};
}

ModelServer::~ModelServer() {
    stop();
}

void ModelServer::start() {
    if (running_) {
        return;
    }

    running_ = true;
    worker_thread_ = std::thread(&ModelServer::worker_loop, this);
}

void ModelServer::stop() {
    if (!running_) {
        return;
    }

    running_ = false;
    queue_cv_.notify_all();

    if (worker_thread_.joinable()) {
        worker_thread_.join();
    }
}

bool ModelServer::is_running() const {
    return running_;
}

Tensor ModelServer::predict(const Tensor& input) {
    auto future = predict_async(input);
    return future.get();
}

std::vector<Tensor> ModelServer::predict_batch(const std::vector<Tensor>& inputs) {
    std::vector<Tensor> results;
    results.reserve(inputs.size());

    for (const auto& input : inputs) {
        results.push_back(predict(input));
    }

    return results;
}

std::future<Tensor> ModelServer::predict_async(const Tensor& input) {
    auto request = std::make_unique<InferenceRequest>();
    request->input = input;
    request->timestamp = std::chrono::system_clock::now();

    auto future = request->result.get_future();

    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        request_queue_.push(std::move(request));
    }

    queue_cv_.notify_one();
    return future;
}

std::vector<std::future<Tensor>> ModelServer::predict_batch_async(
    const std::vector<Tensor>& inputs) {
    std::vector<std::future<Tensor>> futures;
    futures.reserve(inputs.size());

    for (const auto& input : inputs) {
        futures.push_back(predict_async(input));
    }

    return futures;
}

void ModelServer::set_batch_config(const BatchConfig& config) {
    config_ = config;
}

BatchConfig ModelServer::get_batch_config() const {
    return config_;
}

ModelServer::Statistics ModelServer::get_statistics() const {
    return stats_;
}

void ModelServer::reset_statistics() {
    stats_ = {};
}

void ModelServer::worker_loop() {
    while (running_) {
        std::vector<std::unique_ptr<InferenceRequest>> batch;

        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            queue_cv_.wait_for(lock, std::chrono::milliseconds(config_.timeout_ms),
                [this] { return !request_queue_.empty() || !running_; });

            if (!running_) {
                break;
            }

            while (!request_queue_.empty() && batch.size() < config_.max_batch_size) {
                batch.push_back(std::move(request_queue_.front()));
                request_queue_.pop();
            }
        }

        if (!batch.empty()) {
            process_batch(batch);
        }
    }
}

void ModelServer::process_batch(std::vector<std::unique_ptr<InferenceRequest>>& batch) {
    try {
        std::vector<Tensor> inputs;
        inputs.reserve(batch.size());

        for (const auto& request : batch) {
            inputs.push_back(request->input);
        }

        auto outputs = model_->forward_batch(inputs);

        for (size_t i = 0; i < batch.size(); ++i) {
            batch[i]->result.set_value(outputs[i]);
            stats_.successful_requests++;
        }

        stats_.total_requests += batch.size();
    } catch (const std::exception& e) {
        for (auto& request : batch) {
            request->result.set_exception(std::current_exception());
            stats_.failed_requests++;
        }
    }
}

// EnsembleServer Implementation
EnsembleServer::EnsembleServer(const std::vector<std::shared_ptr<Model>>& models,
                               Strategy strategy)
    : models_(models), strategy_(strategy) {
    weights_.resize(models.size(), 1.0f / models.size());
}

EnsembleServer::~EnsembleServer() = default;

Tensor EnsembleServer::predict(const Tensor& input) {
    std::vector<Tensor> predictions;
    predictions.reserve(models_.size());

    for (const auto& model : models_) {
        predictions.push_back(model->forward(input));
    }

    return combine_predictions(predictions);
}

std::vector<Tensor> EnsembleServer::predict_batch(const std::vector<Tensor>& inputs) {
    std::vector<Tensor> results;
    results.reserve(inputs.size());

    for (const auto& input : inputs) {
        results.push_back(predict(input));
    }

    return results;
}

void EnsembleServer::set_weights(const std::vector<float>& weights) {
    if (weights.size() != models_.size()) {
        throw std::invalid_argument("Weights size must match models size");
    }
    weights_ = weights;
}

Tensor EnsembleServer::combine_predictions(const std::vector<Tensor>& predictions) {
    // 简化实现：返回第一个预测
    // 实际应该根据strategy_进行组合
    if (predictions.empty()) {
        throw std::runtime_error("No predictions to combine");
    }
    return predictions[0];
}

// ABTestServer Implementation
ABTestServer::ABTestServer(const ABConfig& config)
    : config_(config), rng_(std::random_device{}()) {
    metrics_ = {};
}

ABTestServer::~ABTestServer() = default;

Tensor ABTestServer::predict(const Tensor& input) {
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    bool use_model_a = dist(rng_) < config_.traffic_split;

    auto start = std::chrono::high_resolution_clock::now();

    Tensor result;
    if (use_model_a) {
        result = config_.model_a->forward(input);
        std::lock_guard<std::mutex> lock(metrics_mutex_);
        metrics_.requests_a++;
    } else {
        result = config_.model_b->forward(input);
        std::lock_guard<std::mutex> lock(metrics_mutex_);
        metrics_.requests_b++;
    }

    auto end = std::chrono::high_resolution_clock::now();
    float latency = std::chrono::duration<float, std::milli>(end - start).count();

    if (config_.collect_metrics) {
        std::lock_guard<std::mutex> lock(metrics_mutex_);
        if (use_model_a) {
            metrics_.avg_latency_a = (metrics_.avg_latency_a * (metrics_.requests_a - 1) + latency) / metrics_.requests_a;
        } else {
            metrics_.avg_latency_b = (metrics_.avg_latency_b * (metrics_.requests_b - 1) + latency) / metrics_.requests_b;
        }
    }

    return result;
}

ABTestServer::ABMetrics ABTestServer::get_metrics() const {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    return metrics_;
}

void ABTestServer::reset_metrics() {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    metrics_ = {};
}

void ABTestServer::set_traffic_split(float split) {
    config_.traffic_split = std::clamp(split, 0.0f, 1.0f);
}

// VersionedModelServer Implementation
VersionedModelServer::VersionedModelServer()
    : canary_traffic_ratio_(0.0f), canary_enabled_(false) {
}

VersionedModelServer::~VersionedModelServer() = default;

void VersionedModelServer::register_version(const std::string& version,
                                           std::shared_ptr<Model> model) {
    std::lock_guard<std::mutex> lock(mutex_);
    versions_[version] = model;

    if (active_version_.empty()) {
        active_version_ = version;
    }
}

void VersionedModelServer::set_active_version(const std::string& version) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (versions_.find(version) == versions_.end()) {
        throw std::runtime_error("Version not found: " + version);
    }

    active_version_ = version;
}

std::string VersionedModelServer::get_active_version() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return active_version_;
}

Tensor VersionedModelServer::predict(const Tensor& input) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (active_version_.empty()) {
        throw std::runtime_error("No active version set");
    }

    return versions_[active_version_]->forward(input);
}

Tensor VersionedModelServer::predict_with_version(const Tensor& input,
                                                  const std::string& version) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = versions_.find(version);
    if (it == versions_.end()) {
        throw std::runtime_error("Version not found: " + version);
    }

    return it->second->forward(input);
}

void VersionedModelServer::enable_canary(const std::string& canary_version,
                                        float traffic_ratio) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (versions_.find(canary_version) == versions_.end()) {
        throw std::runtime_error("Canary version not found: " + canary_version);
    }

    canary_version_ = canary_version;
    canary_traffic_ratio_ = std::clamp(traffic_ratio, 0.0f, 1.0f);
    canary_enabled_ = true;
}

void VersionedModelServer::disable_canary() {
    std::lock_guard<std::mutex> lock(mutex_);
    canary_enabled_ = false;
}

std::vector<std::string> VersionedModelServer::list_versions() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<std::string> versions;
    versions.reserve(versions_.size());

    for (const auto& pair : versions_) {
        versions.push_back(pair.first);
    }

    return versions;
}

// ModelWarmer Implementation
ModelWarmer::ModelWarmer(std::shared_ptr<Model> model)
    : model_(model) {
}

void ModelWarmer::warmup(const std::vector<Tensor>& sample_inputs,
                        int num_iterations) {
    model_->eval();

    for (int i = 0; i < num_iterations; ++i) {
        for (const auto& input : sample_inputs) {
            model_->forward(input);
        }
    }
}

void ModelWarmer::warmup_auto(const std::vector<int>& input_shape,
                             int num_samples) {
    std::vector<Tensor> samples;
    // 生成随机样本数据
    // 实际实现需要根据input_shape创建Tensor
    warmup(samples, 10);
}

} // namespace model_zoo
} // namespace hala
