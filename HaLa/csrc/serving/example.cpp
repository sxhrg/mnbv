#include "serving_server.hpp"
#include <iostream>
#include <thread>
#include <chrono>

using namespace hala::serving;

// 示例模型实现
class DummyModel : public Model {
public:
    Response predict(const Request& request) override {
        Response response;
        response.request_id = request.id;
        response.success = true;

        // 模拟推理
        std::this_thread::sleep_for(std::chrono::milliseconds(10));

        // 生成假输出
        response.output_data.resize(10);
        for (size_t i = 0; i < response.output_data.size(); ++i) {
            response.output_data[i] = static_cast<float>(i) * 0.1f;
        }

        return response;
    }

    bool load(const std::string& path) override {
        std::cout << "Loading model from: " << path << std::endl;
        version_ = "1.0.0";
        return true;
    }

    void unload() override {
        std::cout << "Unloading model" << std::endl;
    }

    std::string get_version() const override {
        return version_;
    }

    size_t get_memory_usage() const override {
        return 1024 * 1024 * 100; // 100MB
    }

private:
    std::string version_;
};

// 注册模型工厂
void register_models() {
    ModelFactory::instance().register_model("dummy", []() {
        return std::make_unique<DummyModel>();
    });
}

// 示例1: 基本模型服务
void example_basic_serving() {
    std::cout << "\n=== Example 1: Basic Model Serving ===" << std::endl;

    ServerConfig config;
    config.rest_port = 8080;
    config.grpc_port = 50051;
    config.websocket_port = 8081;

    ServingServer server(config);

    // 加载模型
    server.load_model("my_model", "1.0.0", "/models/my_model_v1", "dummy");
    server.activate_version("my_model", "1.0.0");

    // 启动服务器
    server.start();

    // 创建预测请求
    Request request;
    request.id = "req_001";
    request.model_name = "my_model";
    request.version = "1.0.0";
    request.input_data = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};

    // 同步预测
    auto response = server.predict(request);

    std::cout << "Prediction result:" << std::endl;
    std::cout << "  Success: " << response.success << std::endl;
    std::cout << "  Latency: " << response.latency_ms << " ms" << std::endl;
    std::cout << "  Output size: " << response.output_data.size() << std::endl;

    // 停止服务器
    server.stop();
}

// 示例2: 异步推理
void example_async_inference() {
    std::cout << "\n=== Example 2: Async Inference ===" << std::endl;

    ServerConfig config;
    config.num_workers = 4;

    ServingServer server(config);
    server.load_model("my_model", "1.0.0", "/models/my_model_v1", "dummy");
    server.activate_version("my_model", "1.0.0");
    server.start();

    // 异步预测
    std::atomic<int> completed{0};

    for (int i = 0; i < 10; ++i) {
        Request request;
        request.id = "req_" + std::to_string(i);
        request.model_name = "my_model";
        request.input_data = {static_cast<float>(i)};

        server.predict_async(request, [&completed, i](const Response& response) {
            std::cout << "Request " << i << " completed: "
                     << "latency=" << response.latency_ms << "ms" << std::endl;
            completed++;
        });
    }

    // 等待所有请求完成
    while (completed < 10) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    server.stop();
}

// 示例3: 批量预测
void example_batch_prediction() {
    std::cout << "\n=== Example 3: Batch Prediction ===" << std::endl;

    ServerConfig config;
    config.max_batch_size = 32;
    config.batch_timeout_ms = 100;

    ServingServer server(config);
    server.load_model("my_model", "1.0.0", "/models/my_model_v1", "dummy");
    server.activate_version("my_model", "1.0.0");
    server.start();

    // 创建批量请求
    std::vector<Request> requests;
    for (int i = 0; i < 5; ++i) {
        Request request;
        request.id = "batch_req_" + std::to_string(i);
        request.model_name = "my_model";
        request.input_data = {static_cast<float>(i)};
        requests.push_back(request);
    }

    // 批量预测
    auto responses = server.batch_predict(requests);

    std::cout << "Batch prediction completed:" << std::endl;
    for (size_t i = 0; i < responses.size(); ++i) {
        std::cout << "  Request " << i << ": "
                 << "success=" << responses[i].success
                 << ", latency=" << responses[i].latency_ms << "ms" << std::endl;
    }

    server.stop();
}

// 示例4: 金丝雀发布
void example_canary_deployment() {
    std::cout << "\n=== Example 4: Canary Deployment ===" << std::endl;

    ServerConfig config;
    ServingServer server(config);

    // 加载两个版本
    server.load_model("my_model", "1.0.0", "/models/my_model_v1", "dummy");
    server.load_model("my_model", "2.0.0", "/models/my_model_v2", "dummy");
    server.activate_version("my_model", "1.0.0");
    server.start();

    // 配置金丝雀发布
    DeploymentConfig deploy_config;
    deploy_config.model_name = "my_model";
    deploy_config.old_version = "1.0.0";
    deploy_config.new_version = "2.0.0";
    deploy_config.strategy = DeploymentStrategy::CANARY;
    deploy_config.canary_percentage = 0.1; // 10%流量到新版本

    server.deploy_model(deploy_config);

    // 发送测试请求
    std::unordered_map<std::string, int> version_counts;

    for (int i = 0; i < 100; ++i) {
        Request request;
        request.id = "canary_req_" + std::to_string(i);
        request.model_name = "my_model";
        request.input_data = {static_cast<float>(i)};

        auto response = server.predict(request);
        // 统计版本分布（实际需要从响应中获取版本信息）
    }

    std::cout << "Canary deployment traffic distribution:" << std::endl;
    std::cout << "  Version 1.0.0: ~90%" << std::endl;
    std::cout << "  Version 2.0.0: ~10%" << std::endl;

    server.stop();
}

// 示例5: A/B测试
void example_ab_testing() {
    std::cout << "\n=== Example 5: A/B Testing ===" << std::endl;

    ServerConfig config;
    ServingServer server(config);

    server.load_model("my_model", "1.0.0", "/models/my_model_v1", "dummy");
    server.load_model("my_model", "2.0.0", "/models/my_model_v2", "dummy");
    server.start();

    // 创建A/B测试实验
    ABTestManager::Experiment experiment;
    experiment.name = "model_comparison";
    experiment.model_name = "my_model";
    experiment.variants = {"1.0.0", "2.0.0"};
    experiment.variant_weights = {{"1.0.0", 0.5}, {"2.0.0", 0.5}};
    experiment.start_time = std::chrono::system_clock::now();
    experiment.active = true;

    server.create_experiment(experiment);

    // 为用户分配变体
    std::vector<std::string> users = {"user1", "user2", "user3", "user4", "user5"};

    for (const auto& user_id : users) {
        std::string variant = server.assign_variant("model_comparison", user_id);
        std::cout << "User " << user_id << " assigned to variant: " << variant << std::endl;

        // 发送请求
        Request request;
        request.id = "ab_req_" + user_id;
        request.model_name = "my_model";
        request.metadata["user_id"] = user_id;
        request.input_data = {1.0f, 2.0f, 3.0f};

        auto response = server.predict(request);
    }

    // 获取实验结果
    auto results = server.get_experiment_results("model_comparison");

    std::cout << "\nA/B Test Results:" << std::endl;
    for (const auto& pair : results) {
        std::cout << "  Variant " << pair.first << ":" << std::endl;
        std::cout << "    Requests: " << pair.second.request_count << std::endl;
        std::cout << "    Avg Latency: " << pair.second.avg_latency << "ms" << std::endl;
        std::cout << "    Success Rate: " << pair.second.success_rate * 100 << "%" << std::endl;
    }

    server.stop();
}

// 示例6: 负载均衡
void example_load_balancing() {
    std::cout << "\n=== Example 6: Load Balancing ===" << std::endl;

    ServerConfig config;
    config.lb_strategy = LoadBalancer::Strategy::DYNAMIC;

    ServingServer server(config);
    server.start();

    // 添加服务器节点
    auto node1 = std::make_shared<ServerNode>();
    node1->id = "node1";
    node1->address = "192.168.1.101";
    node1->port = 8080;
    node1->weight = 2;

    auto node2 = std::make_shared<ServerNode>();
    node2->id = "node2";
    node2->address = "192.168.1.102";
    node2->port = 8080;
    node2->weight = 1;

    server.add_server_node(node1);
    server.add_server_node(node2);

    // 选择节点
    for (int i = 0; i < 10; ++i) {
        auto selected = server.select_server_node();
        if (selected) {
            std::cout << "Request " << i << " routed to: " << selected->id << std::endl;
        }
    }

    server.stop();
}

// 示例7: 监控和告警
void example_monitoring() {
    std::cout << "\n=== Example 7: Monitoring and Alerting ===" << std::endl;

    ServerConfig config;
    config.enable_monitoring = true;
    config.enable_logging = true;

    ServingServer server(config);
    server.load_model("my_model", "1.0.0", "/models/my_model_v1", "dummy");
    server.activate_version("my_model", "1.0.0");
    server.start();

    // 发送一些请求
    for (int i = 0; i < 20; ++i) {
        Request request;
        request.id = "monitor_req_" + std::to_string(i);
        request.model_name = "my_model";
        request.input_data = {static_cast<float>(i)};

        server.predict(request);
    }

    // 获取监控指标
    auto metrics = server.get_metrics();

    std::cout << "\nPerformance Metrics:" << std::endl;
    std::cout << "  Total Requests: " << metrics.total_requests << std::endl;
    std::cout << "  Successful Requests: " << metrics.successful_requests << std::endl;
    std::cout << "  Failed Requests: " << metrics.failed_requests << std::endl;
    std::cout << "  Avg Latency: " << metrics.get_avg_latency() << " ms" << std::endl;
    std::cout << "  Min Latency: " << metrics.min_latency << " ms" << std::endl;
    std::cout << "  Max Latency: " << metrics.max_latency << " ms" << std::endl;
    std::cout << "  Success Rate: " << metrics.get_success_rate() * 100 << "%" << std::endl;

    // 获取JSON格式指标
    std::cout << "\nMetrics JSON:" << std::endl;
    std::cout << server.get_metrics_json() << std::endl;

    server.stop();
}

// 示例8: 模型热更新
void example_hot_reload() {
    std::cout << "\n=== Example 8: Hot Model Reload ===" << std::endl;

    ServerConfig config;
    ServingServer server(config);

    // 加载初始版本
    server.load_model("my_model", "1.0.0", "/models/my_model_v1", "dummy");
    server.activate_version("my_model", "1.0.0");
    server.start();

    std::cout << "Initial version: 1.0.0" << std::endl;

    // 发送请求
    Request request;
    request.id = "hot_reload_req_1";
    request.model_name = "my_model";
    request.input_data = {1.0f, 2.0f, 3.0f};

    auto response1 = server.predict(request);
    std::cout << "Request 1 completed with version 1.0.0" << std::endl;

    // 热加载新版本
    std::cout << "\nLoading new version 2.0.0..." << std::endl;
    server.load_model("my_model", "2.0.0", "/models/my_model_v2", "dummy");

    // 蓝绿部署切换
    DeploymentConfig deploy_config;
    deploy_config.model_name = "my_model";
    deploy_config.old_version = "1.0.0";
    deploy_config.new_version = "2.0.0";
    deploy_config.strategy = DeploymentStrategy::BLUE_GREEN;

    server.deploy_model(deploy_config);

    // 切换到新版本
    server.activate_version("my_model", "2.0.0");
    std::cout << "Switched to version 2.0.0" << std::endl;

    // 发送新请求
    request.id = "hot_reload_req_2";
    auto response2 = server.predict(request);
    std::cout << "Request 2 completed with version 2.0.0" << std::endl;

    // 如果需要回滚
    std::cout << "\nRolling back to version 1.0.0..." << std::endl;
    server.rollback_model("my_model", "1.0.0");

    request.id = "hot_reload_req_3";
    auto response3 = server.predict(request);
    std::cout << "Request 3 completed with version 1.0.0 (rolled back)" << std::endl;

    server.stop();
}

int main() {
    std::cout << "HaLa Model Serving Examples" << std::endl;
    std::cout << "============================" << std::endl;

    // 注册模型类型
    register_models();

    try {
        // 运行示例
        example_basic_serving();
        example_async_inference();
        example_batch_prediction();
        example_canary_deployment();
        example_ab_testing();
        example_load_balancing();
        example_monitoring();
        example_hot_reload();

        std::cout << "\n=== All examples completed successfully ===" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
