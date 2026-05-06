#pragma once

#include <string>
#include <memory>
#include <vector>
#include <unordered_map>
#include <functional>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <thread>

namespace hala {
namespace serving {

// 请求结构
struct Request {
    std::string id;
    std::string model_name;
    std::string version;
    std::vector<float> input_data;
    std::unordered_map<std::string, std::string> metadata;
    std::chrono::steady_clock::time_point timestamp;
    int priority = 0;
};

// 响应结构
struct Response {
    std::string request_id;
    std::vector<float> output_data;
    bool success = true;
    std::string error_message;
    double latency_ms = 0.0;
    std::unordered_map<std::string, double> metrics;
};

// 模型接口
class Model {
public:
    virtual ~Model() = default;
    virtual Response predict(const Request& request) = 0;
    virtual bool load(const std::string& path) = 0;
    virtual void unload() = 0;
    virtual std::string get_version() const = 0;
    virtual size_t get_memory_usage() const = 0;
};

// 模型工厂
class ModelFactory {
public:
    using CreateFunc = std::function<std::unique_ptr<Model>()>;

    static ModelFactory& instance() {
        static ModelFactory factory;
        return factory;
    }

    void register_model(const std::string& type, CreateFunc func) {
        std::lock_guard<std::mutex> lock(mutex_);
        creators_[type] = func;
    }

    std::unique_ptr<Model> create(const std::string& type) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = creators_.find(type);
        if (it != creators_.end()) {
            return it->second();
        }
        return nullptr;
    }

private:
    ModelFactory() = default;
    std::unordered_map<std::string, CreateFunc> creators_;
    std::mutex mutex_;
};

// 模型版本管理
class ModelVersion {
public:
    ModelVersion(const std::string& name, const std::string& version)
        : name_(name), version_(version), active_(false) {}

    bool load_model(const std::string& path, const std::string& type) {
        model_ = ModelFactory::instance().create(type);
        if (!model_) return false;
        return model_->load(path);
    }

    void unload_model() {
        if (model_) {
            model_->unload();
            model_.reset();
        }
    }

    Response predict(const Request& request) {
        if (!model_ || !active_) {
            Response resp;
            resp.request_id = request.id;
            resp.success = false;
            resp.error_message = "Model not loaded or inactive";
            return resp;
        }
        return model_->predict(request);
    }

    void set_active(bool active) { active_ = active; }
    bool is_active() const { return active_; }
    std::string get_name() const { return name_; }
    std::string get_version() const { return version_; }
    size_t get_memory_usage() const { return model_ ? model_->get_memory_usage() : 0; }

private:
    std::string name_;
    std::string version_;
    std::unique_ptr<Model> model_;
    std::atomic<bool> active_;
};

// 模型管理器
class ModelManager {
public:
    ModelManager() : running_(false) {}

    ~ModelManager() {
        stop();
    }

    void start() {
        running_ = true;
    }

    void stop() {
        running_ = false;
        for (auto& pair : models_) {
            for (auto& version : pair.second) {
                version->unload_model();
            }
        }
    }

    bool load_model(const std::string& name, const std::string& version,
                   const std::string& path, const std::string& type) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto model_version = std::make_shared<ModelVersion>(name, version);
        if (!model_version->load_model(path, type)) {
            return false;
        }

        models_[name].push_back(model_version);
        return true;
    }

    bool activate_version(const std::string& name, const std::string& version) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = models_.find(name);
        if (it == models_.end()) return false;

        for (auto& v : it->second) {
            v->set_active(v->get_version() == version);
        }
        return true;
    }

    std::shared_ptr<ModelVersion> get_active_version(const std::string& name) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = models_.find(name);
        if (it == models_.end()) return nullptr;

        for (auto& v : it->second) {
            if (v->is_active()) return v;
        }
        return nullptr;
    }

    std::vector<std::string> list_models() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::string> names;
        for (const auto& pair : models_) {
            names.push_back(pair.first);
        }
        return names;
    }

    std::vector<std::string> list_versions(const std::string& name) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::string> versions;

        auto it = models_.find(name);
        if (it != models_.end()) {
            for (const auto& v : it->second) {
                versions.push_back(v->get_version());
            }
        }
        return versions;
    }

    bool unload_version(const std::string& name, const std::string& version) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = models_.find(name);
        if (it == models_.end()) return false;

        auto& versions = it->second;
        for (auto vit = versions.begin(); vit != versions.end(); ++vit) {
            if ((*vit)->get_version() == version) {
                (*vit)->unload_model();
                versions.erase(vit);
                return true;
            }
        }
        return false;
    }

private:
    std::unordered_map<std::string, std::vector<std::shared_ptr<ModelVersion>>> models_;
    mutable std::mutex mutex_;
    std::atomic<bool> running_;
};

// 批处理器
class BatchProcessor {
public:
    BatchProcessor(size_t max_batch_size, int timeout_ms)
        : max_batch_size_(max_batch_size), timeout_ms_(timeout_ms),
          running_(false) {}

    ~BatchProcessor() {
        stop();
    }

    void start() {
        running_ = true;
        worker_ = std::thread(&BatchProcessor::process_loop, this);
    }

    void stop() {
        running_ = false;
        cv_.notify_all();
        if (worker_.joinable()) {
            worker_.join();
        }
    }

    void add_request(const Request& request,
                    std::function<void(const Response&)> callback) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push({request, callback});
        cv_.notify_one();
    }

    void set_predict_func(std::function<std::vector<Response>(const std::vector<Request>&)> func) {
        predict_func_ = func;
    }

private:
    struct QueueItem {
        Request request;
        std::function<void(const Response&)> callback;
    };

    void process_loop() {
        while (running_) {
            std::vector<QueueItem> batch;

            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait_for(lock, std::chrono::milliseconds(timeout_ms_),
                           [this] { return !queue_.empty() || !running_; });

                if (!running_) break;

                while (!queue_.empty() && batch.size() < max_batch_size_) {
                    batch.push_back(queue_.front());
                    queue_.pop();
                }
            }

            if (!batch.empty() && predict_func_) {
                std::vector<Request> requests;
                for (const auto& item : batch) {
                    requests.push_back(item.request);
                }

                auto responses = predict_func_(requests);

                for (size_t i = 0; i < batch.size() && i < responses.size(); ++i) {
                    batch[i].callback(responses[i]);
                }
            }
        }
    }

    size_t max_batch_size_;
    int timeout_ms_;
    std::atomic<bool> running_;
    std::queue<QueueItem> queue_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::thread worker_;
    std::function<std::vector<Response>(const std::vector<Request>&)> predict_func_;
};

} // namespace serving
} // namespace hala
