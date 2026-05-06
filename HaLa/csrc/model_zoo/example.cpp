#include "model_zoo/model_registry.h"
#include "model_zoo/model_loader.h"
#include "model_zoo/model_serving.h"
#include "model_zoo/model_evaluation.h"
#include "model_zoo/vision/vision_models.h"
#include "model_zoo/nlp/nlp_models.h"
#include <iostream>

using namespace hala::model_zoo;

void example_model_registry() {
    std::cout << "=== Model Registry Example ===" << std::endl;

    // 注册模型
    vision::register_vision_models();
    nlp::register_nlp_models();

    // 列出所有模型
    auto models = ModelRegistry::instance().list_models();
    std::cout << "Available models: ";
    for (const auto& name : models) {
        std::cout << name << " ";
    }
    std::cout << std::endl;

    // 创建模型
    auto model = ModelRegistry::instance().create_model("resnet50", "1.0");
    auto metadata = model->get_metadata();
    std::cout << "Model: " << metadata.name << std::endl;
    std::cout << "Architecture: " << metadata.architecture << std::endl;
    std::cout << "Task: " << metadata.task_type << std::endl;

    // 搜索模型
    auto classification_models = ModelRegistry::instance().search_by_task("classification");
    std::cout << "Classification models: " << classification_models.size() << std::endl;
}

void example_model_loader() {
    std::cout << "\n=== Model Loader Example ===" << std::endl;

    ModelLoader loader;

    // 配置加载选项
    LoadConfig config;
    config.device = "cpu";
    config.use_cache = true;
    config.cache_strategy = CacheStrategy::LRU;
    config.max_cache_size = 5;

    loader.set_cache_dir("./model_cache");
    loader.set_max_cache_size(5);

    // 加载模型
    try {
        auto model = loader.load_model("resnet50", "latest", config);
        std::cout << "Model loaded successfully" << std::endl;

        // 查看缓存
        std::cout << "Cache size: " << loader.get_cache_size() << std::endl;
        auto cached = loader.list_cached_models();
        std::cout << "Cached models: ";
        for (const auto& name : cached) {
            std::cout << name << " ";
        }
        std::cout << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void example_model_serving() {
    std::cout << "\n=== Model Serving Example ===" << std::endl;

    // 创建模型
    auto model = std::make_shared<vision::ResNet>(vision::ResNet::Variant::RESNET50);

    // 配置批处理
    BatchConfig batch_config;
    batch_config.max_batch_size = 32;
    batch_config.timeout_ms = 100;
    batch_config.dynamic_batching = true;

    // 创建服务器
    ModelServer server(model, batch_config);
    server.start();

    std::cout << "Model server started" << std::endl;

    // 模拟推理请求
    hala::Tensor input;  // 假设已初始化

    try {
        // 同步推理
        auto result = server.predict(input);
        std::cout << "Prediction completed" << std::endl;

        // 异步推理
        auto future = server.predict_async(input);
        auto async_result = future.get();
        std::cout << "Async prediction completed" << std::endl;

        // 获取统计信息
        auto stats = server.get_statistics();
        std::cout << "Total requests: " << stats.total_requests << std::endl;
        std::cout << "Successful: " << stats.successful_requests << std::endl;
        std::cout << "Failed: " << stats.failed_requests << std::endl;
        std::cout << "Avg latency: " << stats.avg_latency_ms << " ms" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }

    server.stop();
    std::cout << "Model server stopped" << std::endl;
}

void example_model_ensemble() {
    std::cout << "\n=== Model Ensemble Example ===" << std::endl;

    // 创建多个模型
    auto model1 = std::make_shared<vision::ResNet>(vision::ResNet::Variant::RESNET50);
    auto model2 = std::make_shared<vision::EfficientNet>(vision::EfficientNet::Variant::B0);
    auto model3 = std::make_shared<vision::MobileNet>(vision::MobileNet::Version::V2);

    std::vector<std::shared_ptr<Model>> models = {model1, model2, model3};

    // 创建集成服务器
    EnsembleServer ensemble(models, EnsembleServer::Strategy::AVERAGE);

    // 设置权重（用于加权平均）
    ensemble.set_weights({0.5f, 0.3f, 0.2f});

    hala::Tensor input;  // 假设已初始化

    try {
        auto result = ensemble.predict(input);
        std::cout << "Ensemble prediction completed" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void example_ab_testing() {
    std::cout << "\n=== A/B Testing Example ===" << std::endl;

    auto model_v1 = std::make_shared<vision::ResNet>(vision::ResNet::Variant::RESNET50);
    auto model_v2 = std::make_shared<vision::ResNet>(vision::ResNet::Variant::RESNET101);

    // 配置A/B测试
    ABTestServer::ABConfig ab_config;
    ab_config.model_a = model_v1;
    ab_config.model_b = model_v2;
    ab_config.traffic_split = 0.5f;  // 50/50分流
    ab_config.collect_metrics = true;

    ABTestServer ab_server(ab_config);

    hala::Tensor input;  // 假设已初始化

    // 运行多次推理
    for (int i = 0; i < 100; ++i) {
        try {
            auto result = ab_server.predict(input);
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
        }
    }

    // 获取A/B测试结果
    auto metrics = ab_server.get_metrics();
    std::cout << "Model A requests: " << metrics.requests_a << std::endl;
    std::cout << "Model B requests: " << metrics.requests_b << std::endl;
    std::cout << "Model A avg latency: " << metrics.avg_latency_a << " ms" << std::endl;
    std::cout << "Model B avg latency: " << metrics.avg_latency_b << " ms" << std::endl;

    // 调整流量分配
    ab_server.set_traffic_split(0.9f);  // 90%流量到模型A
    std::cout << "Traffic split adjusted to 90/10" << std::endl;
}

void example_model_evaluation() {
    std::cout << "\n=== Model Evaluation Example ===" << std::endl;

    auto model = std::make_unique<vision::ResNet>(vision::ResNet::Variant::RESNET50);
    ModelEvaluator evaluator;

    // 准备测试数据
    std::vector<hala::Tensor> test_inputs;
    std::vector<int> test_labels;
    // ... 加载测试数据

    try {
        // 评估分类模型
        auto metrics = evaluator.evaluate_classification(
            *model, test_inputs, test_labels, 1000
        );

        std::cout << "Accuracy: " << metrics.accuracy << std::endl;
        std::cout << "Precision: " << metrics.precision << std::endl;
        std::cout << "Recall: " << metrics.recall << std::endl;
        std::cout << "F1 Score: " << metrics.f1_score << std::endl;
        std::cout << "Inference time: " << metrics.inference_time_ms << " ms" << std::endl;

        // 性能评估
        auto perf_metrics = evaluator.evaluate_performance(*model, test_inputs, 100);
        std::cout << "\nPerformance Metrics:" << std::endl;
        std::cout << "Avg latency: " << perf_metrics.avg_latency_ms << " ms" << std::endl;
        std::cout << "P50 latency: " << perf_metrics.p50_latency_ms << " ms" << std::endl;
        std::cout << "P95 latency: " << perf_metrics.p95_latency_ms << " ms" << std::endl;
        std::cout << "P99 latency: " << perf_metrics.p99_latency_ms << " ms" << std::endl;
        std::cout << "Throughput: " << perf_metrics.throughput << " samples/s" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void example_model_comparison() {
    std::cout << "\n=== Model Comparison Example ===" << std::endl;

    // 创建多个模型
    auto resnet = std::make_shared<vision::ResNet>(vision::ResNet::Variant::RESNET50);
    auto efficientnet = std::make_shared<vision::EfficientNet>(vision::EfficientNet::Variant::B0);
    auto mobilenet = std::make_shared<vision::MobileNet>(vision::MobileNet::Version::V2);

    std::vector<std::shared_ptr<Model>> models = {resnet, efficientnet, mobilenet};
    std::vector<std::string> names = {"ResNet50", "EfficientNet-B0", "MobileNetV2"};

    // 准备测试数据
    std::vector<hala::Tensor> test_inputs;
    std::vector<int> test_labels;

    ModelComparator comparator;

    try {
        auto results = comparator.compare_models(models, names, test_inputs, test_labels);

        std::cout << "Comparison Results:" << std::endl;
        for (const auto& result : results) {
            std::cout << "\nModel: " << result.model_name << std::endl;
            std::cout << "  Accuracy: " << result.metrics.accuracy << std::endl;
            std::cout << "  F1 Score: " << result.metrics.f1_score << std::endl;
            std::cout << "  Inference Time: " << result.metrics.inference_time_ms << " ms" << std::endl;
            std::cout << "  Relative Performance: " << result.relative_performance << std::endl;
        }

        // 生成报告
        auto report = comparator.generate_report(results);
        std::cout << "\n" << report << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void example_benchmark() {
    std::cout << "\n=== Benchmark Example ===" << std::endl;

    auto model = std::make_unique<vision::ResNet>(vision::ResNet::Variant::RESNET50);

    BenchmarkSuite::BenchmarkConfig config;
    config.batch_sizes = {1, 8, 16, 32};
    config.devices = {"cpu"};
    config.warmup_iterations = 10;
    config.benchmark_iterations = 100;

    BenchmarkSuite benchmark(config);

    hala::Tensor sample_input;  // 假设已初始化

    try {
        auto results = benchmark.run_benchmark(*model, "ResNet50", sample_input);

        std::cout << "Benchmark Results:" << std::endl;
        for (const auto& result : results) {
            std::cout << "\nDevice: " << result.device << std::endl;
            std::cout << "Batch Size: " << result.batch_size << std::endl;
            std::cout << "Avg Latency: " << result.avg_latency_ms << " ms" << std::endl;
            std::cout << "Throughput: " << result.throughput << " samples/s" << std::endl;
        }

        // 生成报告
        auto report = benchmark.generate_report(results);
        std::cout << "\n" << report << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

int main() {
    std::cout << "HaLa Model Zoo Examples\n" << std::endl;

    try {
        example_model_registry();
        example_model_loader();
        example_model_serving();
        example_model_ensemble();
        example_ab_testing();
        example_model_evaluation();
        example_model_comparison();
        example_benchmark();

        std::cout << "\nAll examples completed successfully!" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
