#pragma once

#include "model_server.hpp"
#include <string>
#include <memory>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <chrono>
#include <queue>
#include <thread>
#include <condition_variable>
#include <functional>

namespace hala {
namespace serving {

// 缓存项
template<typename T>
struct CacheItem {
    T value;
    std::chrono::steady_clock::time_point created_at;
    std::chrono::steady_clock::time_point last_accessed;
    size_t access_count = 0;
    size_t size_bytes = 0;
};

// LRU缓存
template<typename K, typename V>
class LRUCache {
public:
    LRUCache(size_t capacity) : capacity_(capacity), current_size_(0) {}

    bool get(const K& key, V& value) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = cache_.find(key);
        if (it == cache_.end()) {
            return false;
        }

        // 更新访问时间和计数
        it->second.last_accessed = std::chrono::steady_clock::now();
        it->second.access_count++;

        // 移到访问列表前端
        access_list_.remove(key);
        access_list_.push_front(key);

        value = it->second.value;
        return true;
    }

    void put(const K& key, const V& value, size_t size_bytes = 0) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = cache_.find(key);
        if (it != cache_.end()) {
            // 更新现有项
            current_size_ -= it->second.size_bytes;
            it->second.value = value;
            it->second.size_bytes = size_bytes;
            it->second.last_accessed = std::chrono::steady_clock::now();
            it->second.access_count++;
            current_size_ += size_bytes;

            access_list_.remove(key);
            access_list_.push_front(key);
        } else {
            // 添加新项
            while (current_size_ + size_bytes > capacity_ && !access_list_.empty()) {
                evict_lru();
            }

            CacheItem<V> item;
            item.value = value;
            item.created_at = std::chrono::steady_clock::now();
            item.last_accessed = item.created_at;
            item.access_count = 1;
            item.size_bytes = size_bytes;

            cache_[key] = item;
            access_list_.push_front(key);
            current_size_ += size_bytes;
        }
    }

    void remove(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = cache_.find(key);
        if (it != cache_.end()) {
            current_size_ -= it->second.size_bytes;
            cache_.erase(it);
            access_list_.remove(key);
        }
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        cache_.clear();
        access_list_.clear();
        current_size_ = 0;
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.size();
    }

    size_t current_size() const {
        return current_size_;
    }

    double hit_rate() const {
        std::lock_guard<std::mutex> lock(mutex_);
        if (total_requests_ == 0) return 0.0;
        return (double)cache_hits_ / total_requests_;
    }

private:
    void evict_lru() {
        if (access_list_.empty()) return;

        K key = access_list_.back();
        access_list_.pop_back();

        auto it = cache_.find(key);
        if (it != cache_.end()) {
            current_size_ -= it->second.size_bytes;
            cache_.erase(it);
        }
    }

    size_t capacity_;
    std::atomic<size_t> current_size_;
    std::unordered_map<K, CacheItem<V>> cache_;
    std::list<K> access_list_;
    mutable std::mutex mutex_;
    std::atomic<uint64_t> cache_hits_{0};
    std::atomic<uint64_t> total_requests_{0};
};

// 预测缓存
class PredictionCache {
public:
    PredictionCache(size_t capacity_mb)
        : cache_(capacity_mb * 1024 * 1024) {}

    bool get(const std::string& key, Response& response) {
        return cache_.get(key, response);
    }

    void put(const std::string& key, const Response& response) {
        // 估算响应大小
        size_t size = sizeof(Response) + response.output_data.size() * sizeof(float);
        cache_.put(key, response, size);
    }

    std::string generate_key(const Request& request) {
        // 生成缓存键
        std::ostringstream oss;
        oss << request.model_name << ":" << request.version << ":";

        // 添加输入数据哈希
        size_t hash = 0;
        for (float val : request.input_data) {
            hash ^= std::hash<float>{}(val) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
        }
        oss << hash;

        return oss.str();
    }

    void clear() {
        cache_.clear();
    }

    double hit_rate() const {
        return cache_.hit_rate();
    }

private:
    LRUCache<std::string, Response> cache_;
};

// 模型缓存
class ModelCache {
public:
    ModelCache(size_t capacity_mb)
        : capacity_bytes_(capacity_mb * 1024 * 1024), current_size_(0) {}

    bool get(const std::string& model_key, std::shared_ptr<ModelVersion>& model) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = cache_.find(model_key);
        if (it == cache_.end()) {
            return false;
        }

        // 更新访问时间
        it->second.last_accessed = std::chrono::steady_clock::now();
        it->second.access_count++;

        model = it->second.model;
        return true;
    }

    void put(const std::string& model_key, std::shared_ptr<ModelVersion> model) {
        std::lock_guard<std::mutex> lock(mutex_);

        size_t model_size = model->get_memory_usage();

        // 驱逐旧模型直到有足够空间
        while (current_size_ + model_size > capacity_bytes_ && !cache_.empty()) {
            evict_lru();
        }

        CachedModel cached;
        cached.model = model;
        cached.size_bytes = model_size;
        cached.created_at = std::chrono::steady_clock::now();
        cached.last_accessed = cached.created_at;
        cached.access_count = 1;

        cache_[model_key] = cached;
        current_size_ += model_size;
    }

    void remove(const std::string& model_key) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = cache_.find(model_key);
        if (it != cache_.end()) {
            current_size_ -= it->second.size_bytes;
            cache_.erase(it);
        }
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        cache_.clear();
        current_size_ = 0;
    }

private:
    struct CachedModel {
        std::shared_ptr<ModelVersion> model;
        size_t size_bytes;
        std::chrono::steady_clock::time_point created_at;
        std::chrono::steady_clock::time_point last_accessed;
        size_t access_count;
    };

    void evict_lru() {
        if (cache_.empty()) return;

        auto oldest_it = cache_.begin();
        auto oldest_time = oldest_it->second.last_accessed;

        for (auto it = cache_.begin(); it != cache_.end(); ++it) {
            if (it->second.last_accessed < oldest_time) {
                oldest_time = it->second.last_accessed;
                oldest_it = it;
            }
        }

        current_size_ -= oldest_it->second.size_bytes;
        cache_.erase(oldest_it);
    }

    size_t capacity_bytes_;
    std::atomic<size_t> current_size_;
    std::unordered_map<std::string, CachedModel> cache_;
    std::mutex mutex_;
};

// GPU调度器
class GPUScheduler {
public:
    struct GPUInfo {
        int device_id;
        std::string name;
        size_t total_memory;
        std::atomic<size_t> used_memory{0};
        std::atomic<int> active_tasks{0};
        std::atomic<double> utilization{0.0};
    };

    GPUScheduler() {
        // 初始化GPU信息
        detect_gpus();
    }

    int allocate_gpu(size_t required_memory) {
        std::lock_guard<std::mutex> lock(mutex_);

        int best_gpu = -1;
        size_t max_available = 0;

        for (auto& gpu : gpus_) {
            size_t available = gpu.total_memory - gpu.used_memory.load();

            if (available >= required_memory && available > max_available) {
                max_available = available;
                best_gpu = gpu.device_id;
            }
        }

        if (best_gpu >= 0) {
            gpus_[best_gpu].used_memory.fetch_add(required_memory);
            gpus_[best_gpu].active_tasks.fetch_add(1);
        }

        return best_gpu;
    }

    void release_gpu(int device_id, size_t memory) {
        std::lock_guard<std::mutex> lock(mutex_);

        if (device_id >= 0 && device_id < static_cast<int>(gpus_.size())) {
            gpus_[device_id].used_memory.fetch_sub(memory);
            gpus_[device_id].active_tasks.fetch_sub(1);
        }
    }

    std::vector<GPUInfo> get_gpu_info() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return gpus_;
    }

    int get_gpu_count() const {
        return gpus_.size();
    }

private:
    void detect_gpus() {
        // 实际实现需要CUDA或其他GPU API
        // 这里提供模拟实现
        GPUInfo gpu0;
        gpu0.device_id = 0;
        gpu0.name = "GPU 0";
        gpu0.total_memory = 16ULL * 1024 * 1024 * 1024; // 16GB
        gpus_.push_back(gpu0);
    }

    std::vector<GPUInfo> gpus_;
    mutable std::mutex mutex_;
};

// 异步推理引擎
class AsyncInferenceEngine {
public:
    AsyncInferenceEngine(ModelManager* model_manager, int num_workers = 4)
        : model_manager_(model_manager), num_workers_(num_workers), running_(false) {}

    ~AsyncInferenceEngine() {
        stop();
    }

    void start() {
        running_ = true;
        for (int i = 0; i < num_workers_; ++i) {
            workers_.emplace_back(&AsyncInferenceEngine::worker_loop, this);
        }
    }

    void stop() {
        running_ = false;
        cv_.notify_all();

        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        workers_.clear();
    }

    void submit(const Request& request,
               std::function<void(const Response&)> callback) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push({request, callback});
        cv_.notify_one();
    }

    size_t queue_size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }

private:
    struct Task {
        Request request;
        std::function<void(const Response&)> callback;
    };

    void worker_loop() {
        while (running_) {
            Task task;

            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return !queue_.empty() || !running_; });

                if (!running_) break;

                if (!queue_.empty()) {
                    task = queue_.front();
                    queue_.pop();
                }
            }

            // 执行推理
            auto model = model_manager_->get_active_version(task.request.model_name);
            if (model) {
                auto response = model->predict(task.request);
                task.callback(response);
            } else {
                Response error_response;
                error_response.request_id = task.request.id;
                error_response.success = false;
                error_response.error_message = "Model not found";
                task.callback(error_response);
            }
        }
    }

    ModelManager* model_manager_;
    int num_workers_;
    std::atomic<bool> running_;
    std::vector<std::thread> workers_;
    std::queue<Task> queue_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
};

// 请求批处理优化器
class BatchOptimizer {
public:
    BatchOptimizer(size_t max_batch_size, int timeout_ms)
        : max_batch_size_(max_batch_size), timeout_ms_(timeout_ms) {}

    void add_request(const Request& request,
                    std::function<void(const Response&)> callback) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto& batch = batches_[request.model_name];
        batch.requests.push_back(request);
        batch.callbacks.push_back(callback);

        if (batch.requests.empty()) {
            batch.first_request_time = std::chrono::steady_clock::now();
        }
    }

    bool should_process(const std::string& model_name) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = batches_.find(model_name);
        if (it == batches_.end() || it->second.requests.empty()) {
            return false;
        }

        const auto& batch = it->second;

        // 检查批次大小
        if (batch.requests.size() >= max_batch_size_) {
            return true;
        }

        // 检查超时
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - batch.first_request_time).count();

        return elapsed >= timeout_ms_;
    }

    struct Batch {
        std::vector<Request> requests;
        std::vector<std::function<void(const Response&)>> callbacks;
        std::chrono::steady_clock::time_point first_request_time;
    };

    Batch get_batch(const std::string& model_name) {
        std::lock_guard<std::mutex> lock(mutex_);

        Batch batch;
        auto it = batches_.find(model_name);
        if (it != batches_.end()) {
            batch = std::move(it->second);
            batches_.erase(it);
        }

        return batch;
    }

private:
    size_t max_batch_size_;
    int timeout_ms_;
    std::unordered_map<std::string, Batch> batches_;
    std::mutex mutex_;
};

} // namespace serving
} // namespace hala
