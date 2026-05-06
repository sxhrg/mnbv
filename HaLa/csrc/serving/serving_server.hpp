#pragma once

#include "model_server.hpp"
#include "load_balancer.hpp"
#include "rest_server.hpp"
#include "grpc_server.hpp"
#include "websocket_server.hpp"
#include "monitoring.hpp"
#include "deployment.hpp"
#include "optimization.hpp"
#include <memory>
#include <string>
#include <vector>

namespace hala {
namespace serving {

// 服务配置
struct ServerConfig {
    // 服务器端口
    int rest_port = 8080;
    int grpc_port = 50051;
    int websocket_port = 8081;

    // 性能配置
    int num_workers = 4;
    size_t max_batch_size = 32;
    int batch_timeout_ms = 100;

    // 缓存配置
    size_t prediction_cache_mb = 1024;
    size_t model_cache_mb = 4096;

    // 负载均衡
    LoadBalancer::Strategy lb_strategy = LoadBalancer::Strategy::DYNAMIC;

    // 监控配置
    bool enable_monitoring = true;
    bool enable_logging = true;
    std::string log_file = "serving.log";

    // GPU配置
    bool use_gpu = true;
    std::vector<int> gpu_devices;
};

// 统一服务器
class ServingServer {
public:
    ServingServer(const ServerConfig& config)
        : config_(config), running_(false) {
        initialize();
    }

    ~ServingServer() {
        stop();
    }

    void start() {
        if (running_) return;

        running_ = true;

        // 启动模型管理器
        model_manager_->start();

        // 启动REST服务器
        if (rest_server_) {
            rest_server_->start();
        }

        // 启动gRPC服务器
        if (grpc_server_) {
            grpc_server_->start();
        }

        // 启动WebSocket服务器
        if (websocket_server_) {
            websocket_server_->start();
        }

        // 启动监控
        if (config_.enable_monitoring && monitor_) {
            monitor_->start();
        }

        // 启动告警系统
        if (alert_system_) {
            alert_system_->start();
        }

        // 启动异步推理引擎
        if (async_engine_) {
            async_engine_->start();
        }

        // 启动批处理器
        if (batch_processor_) {
            batch_processor_->start();
        }

        logger_->info("Serving server started successfully");
    }

    void stop() {
        if (!running_) return;

        running_ = false;

        // 停止所有服务
        if (rest_server_) rest_server_->stop();
        if (grpc_server_) grpc_server_->stop();
        if (websocket_server_) websocket_server_->stop();
        if (monitor_) monitor_->stop();
        if (alert_system_) alert_system_->stop();
        if (async_engine_) async_engine_->stop();
        if (batch_processor_) batch_processor_->stop();
        if (model_manager_) model_manager_->stop();

        logger_->info("Serving server stopped");
    }

    // 模型管理
    bool load_model(const std::string& name, const std::string& version,
                   const std::string& path, const std::string& type) {
        bool success = model_manager_->load_model(name, version, path, type);

        if (success) {
            logger_->info("Model loaded: " + name + " version " + version);

            // 注册版本信息
            ModelVersionControl::VersionInfo info;
            info.version = version;
            info.path = path;
            info.type = type;
            info.created_at = std::chrono::system_clock::now();
            version_control_->register_version(name, info);
        } else {
            logger_->error("Failed to load model: " + name + " version " + version);
        }

        return success;
    }

    bool activate_version(const std::string& name, const std::string& version) {
        bool success = model_manager_->activate_version(name, version);

        if (success) {
            logger_->info("Activated model version: " + name + " " + version);
        } else {
            logger_->error("Failed to activate version: " + name + " " + version);
        }

        return success;
    }

    bool unload_model(const std::string& name, const std::string& version) {
        bool success = model_manager_->unload_version(name, version);

        if (success) {
            logger_->info("Model unloaded: " + name + " version " + version);
        } else {
            logger_->error("Failed to unload model: " + name + " version " + version);
        }

        return success;
    }

    // 部署管理
    bool deploy_model(const DeploymentConfig& config) {
        bool success = deployment_manager_->deploy(config);

        if (success) {
            logger_->info("Model deployed: " + config.model_name +
                         " version " + config.new_version);
        } else {
            logger_->error("Failed to deploy model: " + config.model_name);
        }

        return success;
    }

    bool rollback_model(const std::string& name, const std::string& version) {
        bool success = deployment_manager_->rollback(name, version);

        if (success) {
            logger_->info("Model rolled back: " + name + " to version " + version);
        } else {
            logger_->error("Failed to rollback model: " + name);
        }

        return success;
    }

    // 预测接口
    Response predict(const Request& request) {
        auto start = std::chrono::steady_clock::now();

        // 检查缓存
        if (prediction_cache_) {
            std::string cache_key = prediction_cache_->generate_key(request);
            Response cached_response;

            if (prediction_cache_->get(cache_key, cached_response)) {
                auto end = std::chrono::steady_clock::now();
                double latency = std::chrono::duration<double, std::milli>(
                    end - start).count();

                if (monitor_) {
                    monitor_->record_request(request.model_name, latency, true);
                }

                return cached_response;
            }
        }

        // 选择模型版本
        std::string version = deployment_manager_->select_version(
            request.model_name, request.metadata.count("user_id") ?
            request.metadata.at("user_id") : "");

        auto model = model_manager_->get_active_version(request.model_name);
        if (!model) {
            Response error_response;
            error_response.request_id = request.id;
            error_response.success = false;
            error_response.error_message = "Model not found";

            if (monitor_) {
                monitor_->record_request(request.model_name, 0.0, false);
            }

            return error_response;
        }

        // 执行预测
        Response response = model->predict(request);

        auto end = std::chrono::steady_clock::now();
        response.latency_ms = std::chrono::duration<double, std::milli>(
            end - start).count();

        // 更新缓存
        if (prediction_cache_ && response.success) {
            std::string cache_key = prediction_cache_->generate_key(request);
            prediction_cache_->put(cache_key, response);
        }

        // 记录指标
        if (monitor_) {
            monitor_->record_request(request.model_name,
                                    response.latency_ms,
                                    response.success);
        }

        return response;
    }

    // 异步预测
    void predict_async(const Request& request,
                      std::function<void(const Response&)> callback) {
        if (async_engine_) {
            async_engine_->submit(request, callback);
        } else {
            callback(predict(request));
        }
    }

    // 批量预测
    std::vector<Response> batch_predict(const std::vector<Request>& requests) {
        std::vector<Response> responses;
        responses.reserve(requests.size());

        for (const auto& request : requests) {
            responses.push_back(predict(request));
        }

        return responses;
    }

    // 获取监控指标
    PerformanceMetrics get_metrics() const {
        return monitor_ ? monitor_->get_metrics() : PerformanceMetrics{};
    }

    std::string get_metrics_json() const {
        return monitor_ ? monitor_->get_metrics_json() : "{}";
    }

    // 获取模型列表
    std::vector<std::string> list_models() const {
        return model_manager_->list_models();
    }

    std::vector<std::string> list_versions(const std::string& name) const {
        return model_manager_->list_versions(name);
    }

    // A/B测试
    void create_experiment(const ABTestManager::Experiment& experiment) {
        ab_test_manager_->create_experiment(experiment);
        logger_->info("Experiment created: " + experiment.name);
    }

    std::string assign_variant(const std::string& experiment_name,
                               const std::string& user_id) {
        return ab_test_manager_->assign_variant(experiment_name, user_id);
    }

    std::unordered_map<std::string, ABTestManager::ExperimentResult>
    get_experiment_results(const std::string& experiment_name) const {
        return ab_test_manager_->get_results(experiment_name);
    }

    // 负载均衡
    void add_server_node(std::shared_ptr<ServerNode> node) {
        load_balancer_->add_node(node);
        logger_->info("Server node added: " + node->id);
    }

    void remove_server_node(const std::string& node_id) {
        load_balancer_->remove_node(node_id);
        logger_->info("Server node removed: " + node_id);
    }

    std::shared_ptr<ServerNode> select_server_node() {
        return load_balancer_->select_node();
    }

private:
    void initialize() {
        // 初始化模型管理器
        model_manager_ = std::make_unique<ModelManager>();

        // 初始化部署管理器
        deployment_manager_ = std::make_unique<DeploymentManager>(model_manager_.get());

        // 初始化版本控制
        version_control_ = std::make_unique<ModelVersionControl>();

        // 初始化A/B测试管理器
        ab_test_manager_ = std::make_unique<ABTestManager>();

        // 初始化负载均衡器
        load_balancer_ = std::make_unique<LoadBalancer>(config_.lb_strategy);

        // 初始化缓存
        prediction_cache_ = std::make_unique<PredictionCache>(
            config_.prediction_cache_mb);
        model_cache_ = std::make_unique<ModelCache>(config_.model_cache_mb);

        // 初始化GPU调度器
        if (config_.use_gpu) {
            gpu_scheduler_ = std::make_unique<GPUScheduler>();
        }

        // 初始化异步推理引擎
        async_engine_ = std::make_unique<AsyncInferenceEngine>(
            model_manager_.get(), config_.num_workers);

        // 初始化批处理器
        batch_processor_ = std::make_unique<BatchProcessor>(
            config_.max_batch_size, config_.batch_timeout_ms);

        // 初始化监控
        if (config_.enable_monitoring) {
            monitor_ = std::make_unique<Monitor>();
            alert_system_ = std::make_unique<AlertSystem>(monitor_.get());
            alert_system_->add_default_rules();
        }

        // 初始化日志
        logger_ = std::make_unique<Logger>("ServingServer");
        if (config_.enable_logging) {
            auto file_handler = std::make_shared<FileLogHandler>(config_.log_file);
            auto console_handler = std::make_shared<ConsoleLogHandler>();
            logger_->add_handler(file_handler);
            logger_->add_handler(console_handler);
        }

        // 初始化REST服务器
        rest_server_ = std::make_unique<RestServer>(
            config_.rest_port, model_manager_.get());

        // 初始化gRPC服务器
        grpc_server_ = std::make_unique<GrpcServer>(
            config_.grpc_port, model_manager_.get());

        // 初始化WebSocket服务器
        websocket_server_ = std::make_unique<WebSocketServer>(
            config_.websocket_port, model_manager_.get());

        logger_->info("Serving server initialized");
    }

    ServerConfig config_;
    std::atomic<bool> running_;

    // 核心组件
    std::unique_ptr<ModelManager> model_manager_;
    std::unique_ptr<DeploymentManager> deployment_manager_;
    std::unique_ptr<ModelVersionControl> version_control_;
    std::unique_ptr<ABTestManager> ab_test_manager_;
    std::unique_ptr<LoadBalancer> load_balancer_;

    // 服务器
    std::unique_ptr<RestServer> rest_server_;
    std::unique_ptr<GrpcServer> grpc_server_;
    std::unique_ptr<WebSocketServer> websocket_server_;

    // 优化组件
    std::unique_ptr<PredictionCache> prediction_cache_;
    std::unique_ptr<ModelCache> model_cache_;
    std::unique_ptr<GPUScheduler> gpu_scheduler_;
    std::unique_ptr<AsyncInferenceEngine> async_engine_;
    std::unique_ptr<BatchProcessor> batch_processor_;

    // 监控和日志
    std::unique_ptr<Monitor> monitor_;
    std::unique_ptr<AlertSystem> alert_system_;
    std::unique_ptr<Logger> logger_;
};

} // namespace serving
} // namespace hala
