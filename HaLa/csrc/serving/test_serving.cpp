#include "serving_server.hpp"
#include <cassert>
#include <iostream>
#include <thread>
#include <chrono>

using namespace hala::serving;

// 测试模型
class TestModel : public Model {
public:
    Response predict(const Request& request) override {
        Response response;
        response.request_id = request.id;
        response.success = true;
        response.output_data = {1.0f, 2.0f, 3.0f};
        return response;
    }

    bool load(const std::string& path) override {
        return true;
    }

    void unload() override {}

    std::string get_version() const override {
        return "test_1.0.0";
    }

    size_t get_memory_usage() const override {
        return 1024 * 1024;
    }
};

void test_model_manager() {
    std::cout << "Testing ModelManager..." << std::endl;

    ModelFactory::instance().register_model("test", []() {
        return std::make_unique<TestModel>();
    });

    ModelManager manager;
    manager.start();

    // 测试加载模型
    bool loaded = manager.load_model("test_model", "1.0.0", "/test/path", "test");
    assert(loaded && "Failed to load model");

    // 测试激活版本
    bool activated = manager.activate_version("test_model", "1.0.0");
    assert(activated && "Failed to activate version");

    // 测试获取活跃版本
    auto model = manager.get_active_version("test_model");
    assert(model != nullptr && "Failed to get active version");

    // 测试列出模型
    auto models = manager.list_models();
    assert(models.size() == 1 && "Wrong number of models");

    // 测试卸载版本
    bool unloaded = manager.unload_version("test_model", "1.0.0");
    assert(unloaded && "Failed to unload version");

    manager.stop();
    std::cout << "ModelManager tests passed!" << std::endl;
}

void test_load_balancer() {
    std::cout << "Testing LoadBalancer..." << std::endl;

    LoadBalancer lb(LoadBalancer::Strategy::ROUND_ROBIN);

    // 添加节点
    auto node1 = std::make_shared<ServerNode>();
    node1->id = "node1";
    node1->address = "127.0.0.1";
    node1->port = 8080;

    auto node2 = std::make_shared<ServerNode>();
    node2->id = "node2";
    node2->address = "127.0.0.1";
    node2->port = 8081;

    lb.add_node(node1);
    lb.add_node(node2);

    // 测试轮询
    auto selected1 = lb.select_node();
    auto selected2 = lb.select_node();
    assert(selected1 != nullptr && "Failed to select node");
    assert(selected2 != nullptr && "Failed to select node");

    // 测试移除节点
    lb.remove_node("node1");
    auto nodes = lb.get_nodes();
    assert(nodes.size() == 1 && "Wrong number of nodes after removal");

    std::cout << "LoadBalancer tests passed!" << std::endl;
}

void test_lru_cache() {
    std::cout << "Testing LRUCache..." << std::endl;

    LRUCache<std::string, int> cache(100);

    // 测试插入和获取
    cache.put("key1", 100);
    cache.put("key2", 200);

    int value;
    bool found = cache.get("key1", value);
    assert(found && value == 100 && "Failed to get cached value");

    // 测试缓存大小
    assert(cache.size() == 2 && "Wrong cache size");

    // 测试移除
    cache.remove("key1");
    found = cache.get("key1", value);
    assert(!found && "Key should be removed");

    // 测试清空
    cache.clear();
    assert(cache.size() == 0 && "Cache should be empty");

    std::cout << "LRUCache tests passed!" << std::endl;
}

void test_prediction_cache() {
    std::cout << "Testing PredictionCache..." << std::endl;

    PredictionCache cache(10);

    Request request;
    request.model_name = "test_model";
    request.version = "1.0.0";
    request.input_data = {1.0f, 2.0f, 3.0f};

    Response response;
    response.request_id = "test_req";
    response.success = true;
    response.output_data = {4.0f, 5.0f, 6.0f};

    // 测试缓存键生成
    std::string key = cache.generate_key(request);
    assert(!key.empty() && "Failed to generate cache key");

    // 测试缓存存取
    cache.put(key, response);

    Response cached_response;
    bool found = cache.get(key, cached_response);
    assert(found && "Failed to get cached response");
    assert(cached_response.request_id == response.request_id && "Wrong cached response");

    std::cout << "PredictionCache tests passed!" << std::endl;
}

void test_batch_processor() {
    std::cout << "Testing BatchProcessor..." << std::endl;

    BatchProcessor processor(5, 100);

    std::atomic<int> completed{0};

    processor.set_predict_func([](const std::vector<Request>& requests) {
        std::vector<Response> responses;
        for (const auto& req : requests) {
            Response resp;
            resp.request_id = req.id;
            resp.success = true;
            responses.push_back(resp);
        }
        return responses;
    });

    processor.start();

    // 添加请求
    for (int i = 0; i < 3; ++i) {
        Request request;
        request.id = "batch_req_" + std::to_string(i);
        request.model_name = "test_model";

        processor.add_request(request, [&completed](const Response& response) {
            completed++;
        });
    }

    // 等待处理完成
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    processor.stop();

    assert(completed == 3 && "Not all requests completed");

    std::cout << "BatchProcessor tests passed!" << std::endl;
}

void test_deployment_manager() {
    std::cout << "Testing DeploymentManager..." << std::endl;

    ModelFactory::instance().register_model("test", []() {
        return std::make_unique<TestModel>();
    });

    ModelManager model_manager;
    model_manager.start();

    model_manager.load_model("test_model", "1.0.0", "/test/v1", "test");
    model_manager.load_model("test_model", "2.0.0", "/test/v2", "test");
    model_manager.activate_version("test_model", "1.0.0");

    DeploymentManager deploy_manager(&model_manager);

    // 测试金丝雀发布
    DeploymentConfig config;
    config.model_name = "test_model";
    config.old_version = "1.0.0";
    config.new_version = "2.0.0";
    config.strategy = DeploymentStrategy::CANARY;
    config.canary_percentage = 0.1;

    bool deployed = deploy_manager.deploy(config);
    assert(deployed && "Failed to deploy canary");

    // 测试版本选择
    std::string version = deploy_manager.select_version("test_model");
    assert(!version.empty() && "Failed to select version");

    // 测试回滚
    bool rolled_back = deploy_manager.rollback("test_model", "1.0.0");
    assert(rolled_back && "Failed to rollback");

    model_manager.stop();

    std::cout << "DeploymentManager tests passed!" << std::endl;
}

void test_ab_test_manager() {
    std::cout << "Testing ABTestManager..." << std::endl;

    ABTestManager ab_manager;

    // 创建实验
    ABTestManager::Experiment experiment;
    experiment.name = "test_experiment";
    experiment.model_name = "test_model";
    experiment.variants = {"v1", "v2"};
    experiment.variant_weights = {{"v1", 0.5}, {"v2", 0.5}};
    experiment.active = true;

    ab_manager.create_experiment(experiment);

    // 测试变体分配
    std::string variant1 = ab_manager.assign_variant("test_experiment", "user1");
    std::string variant2 = ab_manager.assign_variant("test_experiment", "user1");
    assert(variant1 == variant2 && "Same user should get same variant");

    // 测试记录结果
    ab_manager.record_result("test_experiment", "v1", 10.0, true);
    ab_manager.record_result("test_experiment", "v1", 20.0, true);

    auto results = ab_manager.get_results("test_experiment");
    assert(results.count("v1") > 0 && "Failed to get results");
    assert(results["v1"].request_count == 2 && "Wrong request count");

    // 测试结束实验
    ab_manager.end_experiment("test_experiment");

    std::cout << "ABTestManager tests passed!" << std::endl;
}

void test_monitor() {
    std::cout << "Testing Monitor..." << std::endl;

    Monitor monitor;
    monitor.start();

    // 记录请求
    monitor.record_request("test_model", 10.0, true);
    monitor.record_request("test_model", 20.0, true);
    monitor.record_request("test_model", 15.0, false);

    // 获取指标
    auto metrics = monitor.get_metrics();
    assert(metrics.total_requests == 3 && "Wrong total requests");
    assert(metrics.successful_requests == 2 && "Wrong successful requests");
    assert(metrics.failed_requests == 1 && "Wrong failed requests");

    // 测试JSON输出
    std::string json = monitor.get_metrics_json();
    assert(!json.empty() && "Failed to get metrics JSON");

    monitor.stop();

    std::cout << "Monitor tests passed!" << std::endl;
}

void test_logger() {
    std::cout << "Testing Logger..." << std::endl;

    Logger logger("test_logger");

    auto console_handler = std::make_shared<ConsoleLogHandler>();
    logger.add_handler(console_handler);

    logger.set_level(LogLevel::INFO);

    // 测试日志记录
    logger.debug("This should not appear");
    logger.info("This is an info message");
    logger.warning("This is a warning");
    logger.error("This is an error");

    std::cout << "Logger tests passed!" << std::endl;
}

void test_async_inference_engine() {
    std::cout << "Testing AsyncInferenceEngine..." << std::endl;

    ModelFactory::instance().register_model("test", []() {
        return std::make_unique<TestModel>();
    });

    ModelManager model_manager;
    model_manager.start();
    model_manager.load_model("test_model", "1.0.0", "/test/path", "test");
    model_manager.activate_version("test_model", "1.0.0");

    AsyncInferenceEngine engine(&model_manager, 2);
    engine.start();

    std::atomic<int> completed{0};

    // 提交异步请求
    for (int i = 0; i < 5; ++i) {
        Request request;
        request.id = "async_req_" + std::to_string(i);
        request.model_name = "test_model";

        engine.submit(request, [&completed](const Response& response) {
            assert(response.success && "Async prediction failed");
            completed++;
        });
    }

    // 等待完成
    while (completed < 5) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    engine.stop();
    model_manager.stop();

    std::cout << "AsyncInferenceEngine tests passed!" << std::endl;
}

void test_serving_server() {
    std::cout << "Testing ServingServer..." << std::endl;

    ModelFactory::instance().register_model("test", []() {
        return std::make_unique<TestModel>();
    });

    ServerConfig config;
    config.enable_monitoring = true;
    config.enable_logging = false;

    ServingServer server(config);

    // 测试加载模型
    bool loaded = server.load_model("test_model", "1.0.0", "/test/path", "test");
    assert(loaded && "Failed to load model");

    bool activated = server.activate_version("test_model", "1.0.0");
    assert(activated && "Failed to activate version");

    server.start();

    // 测试预测
    Request request;
    request.id = "test_req";
    request.model_name = "test_model";
    request.input_data = {1.0f, 2.0f, 3.0f};

    Response response = server.predict(request);
    assert(response.success && "Prediction failed");

    // 测试批量预测
    std::vector<Request> requests;
    for (int i = 0; i < 3; ++i) {
        Request req;
        req.id = "batch_req_" + std::to_string(i);
        req.model_name = "test_model";
        requests.push_back(req);
    }

    auto responses = server.batch_predict(requests);
    assert(responses.size() == 3 && "Wrong number of responses");

    // 测试获取指标
    auto metrics = server.get_metrics();
    assert(metrics.total_requests > 0 && "No requests recorded");

    // 测试模型列表
    auto models = server.list_models();
    assert(models.size() == 1 && "Wrong number of models");

    server.stop();

    std::cout << "ServingServer tests passed!" << std::endl;
}

int main() {
    std::cout << "Running HaLa Serving Tests" << std::endl;
    std::cout << "==========================" << std::endl;

    try {
        test_model_manager();
        test_load_balancer();
        test_lru_cache();
        test_prediction_cache();
        test_batch_processor();
        test_deployment_manager();
        test_ab_test_manager();
        test_monitor();
        test_logger();
        test_async_inference_engine();
        test_serving_server();

        std::cout << "\n==========================" << std::endl;
        std::cout << "All tests passed!" << std::endl;
        std::cout << "==========================" << std::endl;

        return 0;

    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << std::endl;
        return 1;
    }
}
