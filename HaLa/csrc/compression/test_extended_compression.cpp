#include "nas_compression.hpp"
#include "dynamic_network.hpp"
#include "hardware_aware.hpp"
#include "model_converter.hpp"
#include "inference_optimizer.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>

using namespace hala::compression;

// 测试Once-for-All Networks
void test_once_for_all() {
    std::cout << "\n=== Testing Once-for-All Networks ===\n";

    OnceForAllNetwork::SearchSpace search_space;
    search_space.depth_choices = {2, 3, 4};
    search_space.width_choices = {3, 4, 6};
    search_space.kernel_choices = {3, 5, 7};
    search_space.num_stages = 5;

    OnceForAllNetwork ofa(search_space);

    // 采样子网络
    auto subnet = ofa.sample_subnet();
    std::cout << "Sampled subnet configuration:\n";
    std::cout << "  Depths: ";
    for (int d : subnet.depths) std::cout << d << " ";
    std::cout << "\n  Widths: ";
    for (int w : subnet.widths) std::cout << w << " ";
    std::cout << "\n";

    // 计算参数量
    size_t params = ofa.compute_subnet_params(subnet);
    std::cout << "  Total parameters: " << params << "\n";

    // 渐进式收缩
    auto configs = ofa.progressive_shrinking(4);
    std::cout << "Progressive shrinking stages: " << configs.size() << "\n";

    // 搜索最优子网络
    auto eval_fn = [](const OnceForAllNetwork::SubnetConfig& config) {
        return 0.85f + (rand() % 100) / 1000.0f;  // 模拟精度
    };

    auto optimal = ofa.search_optimal_subnet(eval_fn, 100000, 100);
    std::cout << "Optimal subnet found with " << ofa.compute_subnet_params(optimal) << " params\n";
}

// 测试AutoSlim
void test_autoslim() {
    std::cout << "\n=== Testing AutoSlim ===\n";

    AutoSlim autoslim;

    // 模拟层权重
    std::vector<float> weights(64 * 3 * 3 * 3);  // 64 channels, 3x3 kernel, 3 input channels
    for (size_t i = 0; i < weights.size(); ++i) {
        weights[i] = (rand() % 1000) / 1000.0f - 0.5f;
    }

    // 计算通道重要性
    autoslim.compute_channel_importance("conv1", weights, {64, 3, 3, 3});

    // 生成通道配置
    auto config = autoslim.generate_channel_config(0.75f);
    std::cout << "Channel pruning ratios:\n";
    for (size_t i = 0; i < config.channel_ratios.size(); ++i) {
        std::cout << "  Layer " << i << ": " << config.channel_ratios[i] << "\n";
    }

    // 应用通道剪枝
    auto pruned = autoslim.apply_channel_pruning(weights, {64, 3, 3, 3}, 0.75f);
    std::cout << "Pruned weights size: " << pruned.size() << " (original: " << weights.size() << ")\n";
}

// 测试MobileNet搜索空间
void test_mobilenet_search() {
    std::cout << "\n=== Testing MobileNet Search Space ===\n";

    MobileNetSearchSpace search_space;

    // 采样配置
    auto config = search_space.sample_config(7);
    std::cout << "Sampled MobileNet configuration:\n";
    for (size_t i = 0; i < config.blocks.size(); ++i) {
        const auto& block = config.blocks[i];
        std::cout << "  Block " << i << ": exp=" << block.expansion
                  << ", ch=" << block.out_channels
                  << ", k=" << block.kernel_size
                  << ", se=" << block.use_se << "\n";
    }

    // 计算FLOPs
    size_t flops = search_space.compute_flops(config);
    std::cout << "Total FLOPs: " << flops << "\n";

    // 进化搜索
    auto eval_fn = [](const MobileNetSearchSpace::MobileNetConfig& cfg) {
        return 0.80f + (rand() % 150) / 1000.0f;
    };

    std::cout << "Running evolutionary search...\n";
    auto optimal = search_space.evolutionary_search(eval_fn, 1000000000, 20, 5);
    std::cout << "Optimal config found with " << search_space.compute_flops(optimal) << " FLOPs\n";
}

// 测试动态深度
void test_dynamic_depth() {
    std::cout << "\n=== Testing Dynamic Depth ===\n";

    DynamicDepth::SkipPolicy policy;
    policy.global_threshold = 0.5f;
    policy.adaptive = true;

    DynamicDepth dynamic_depth(policy);

    // 模拟层执行决策
    std::vector<float> features(128);
    std::vector<float> gate_weights(128);
    for (size_t i = 0; i < 128; ++i) {
        features[i] = (rand() % 1000) / 1000.0f;
        gate_weights[i] = (rand() % 1000) / 1000.0f;
    }

    std::cout << "Layer execution decisions:\n";
    for (int layer = 0; layer < 10; ++layer) {
        auto decision = dynamic_depth.decide_layer_execution(layer, features, gate_weights);
        std::cout << "  Layer " << layer << ": "
                  << (decision.execute ? "Execute" : "Skip")
                  << " (confidence: " << decision.confidence << ")\n";
    }

    std::cout << "Executed layers: " << dynamic_depth.get_executed_layers() << "/10\n";
    std::cout << "Computation savings: " << (dynamic_depth.compute_savings() * 100) << "%\n";

    // 自适应调整
    dynamic_depth.adapt_thresholds(0.3f);
    std::cout << "Threshold adapted for 30% skip rate\n";
}

// 测试动态宽度
void test_dynamic_width() {
    std::cout << "\n=== Testing Dynamic Width ===\n";

    DynamicWidth::WidthConfig config;
    config.min_ratio = 0.25f;
    config.max_ratio = 1.0f;

    DynamicWidth dynamic_width(config);

    // 模拟特征
    std::vector<float> features(64 * 28 * 28);
    for (size_t i = 0; i < features.size(); ++i) {
        features[i] = (rand() % 1000) / 1000.0f;
    }

    // 计算通道重要性
    auto importance = dynamic_width.compute_channel_importance(features, {64, 28, 28});
    std::cout << "Channel importance computed for 64 channels\n";

    // 选择激活通道
    auto active_channels = dynamic_width.select_active_channels(importance, 0.75f);
    std::cout << "Active channels: " << active_channels.size() << "/64\n";

    // 应用动态宽度
    auto output = dynamic_width.apply_dynamic_width(features, active_channels, {64, 28, 28});
    std::cout << "Output size: " << output.size() << " (original: " << features.size() << ")\n";
}

// 测试早退机制
void test_early_exit() {
    std::cout << "\n=== Testing Early Exit ===\n";

    EarlyExit early_exit;

    // 添加退出点
    early_exit.add_exit_point(3, 0.9f);
    early_exit.add_exit_point(6, 0.85f);
    early_exit.add_exit_point(9, 0.8f);

    std::cout << "Exit points added at layers 3, 6, 9\n";

    // 模拟推理
    int total_layers = 12;
    for (int layer = 0; layer < total_layers; ++layer) {
        std::vector<float> features(100);
        for (size_t i = 0; i < features.size(); ++i) {
            features[i] = (rand() % 1000) / 1000.0f;
        }

        auto decision = early_exit.check_early_exit(layer, features);
        if (decision.should_exit) {
            std::cout << "Early exit at layer " << layer
                      << " (confidence: " << decision.confidence << ")\n";
            break;
        }
    }

    std::cout << "Average exit layer: " << early_exit.compute_average_exit_layer() << "\n";
    std::cout << "Exit rate: " << (early_exit.compute_exit_rate() * 100) << "%\n";
}

// 测试延迟预测器
void test_latency_predictor() {
    std::cout << "\n=== Testing Latency Predictor ===\n";

    LatencyPredictor::HardwareSpec hardware;
    hardware.compute_throughput = 100.0f;  // 100 GFLOPS
    hardware.memory_bandwidth = 50.0f;     // 50 GB/s
    hardware.device_type = "gpu";

    LatencyPredictor predictor(hardware);

    // 预测卷积层延迟
    auto conv_latency = predictor.predict_conv_latency(32, 64, 128, 56, 56, 3);
    std::cout << "Conv layer latency:\n";
    std::cout << "  Compute time: " << conv_latency.compute_time << " ms\n";
    std::cout << "  Memory time: " << conv_latency.memory_time << " ms\n";
    std::cout << "  Total time: " << conv_latency.total_time << " ms\n";

    // 预测全连接层延迟
    auto fc_latency = predictor.predict_fc_latency(32, 2048, 1000);
    std::cout << "FC layer latency:\n";
    std::cout << "  Total time: " << fc_latency.total_time << " ms\n";

    // 预测网络延迟
    std::vector<std::pair<std::string, LatencyPredictor::LayerLatency>> layers = {
        {"conv1", conv_latency},
        {"fc1", fc_latency}
    };
    float total = predictor.predict_network_latency(layers);
    std::cout << "Network total latency: " << total << " ms\n";
}

// 测试能耗模型
void test_energy_model() {
    std::cout << "\n=== Testing Energy Model ===\n";

    EnergyModel::PowerProfile profile;
    profile.compute_power = 10.0f;  // 10W
    profile.memory_power = 5.0f;    // 5W
    profile.idle_power = 1.0f;      // 1W

    EnergyModel energy_model(profile);

    // 计算层能耗
    auto energy = energy_model.compute_layer_energy(10.0f, 5.0f);
    std::cout << "Layer energy consumption:\n";
    std::cout << "  Compute energy: " << energy.compute_energy << " mJ\n";
    std::cout << "  Memory energy: " << energy.memory_energy << " mJ\n";
    std::cout << "  Total energy: " << energy.total_energy << " mJ\n";

    // 比较配置
    auto comparison = energy_model.compare_configurations(1000.0f, 600.0f, 0.95f, 0.93f);
    std::cout << "Energy comparison:\n";
    std::cout << "  Energy reduction: " << (comparison.energy_reduction * 100) << "%\n";
    std::cout << "  Efficiency gain: " << comparison.efficiency_gain << "x\n";
}

// 测试内存优化器
void test_memory_optimizer() {
    std::cout << "\n=== Testing Memory Optimizer ===\n";

    MemoryOptimizer::OptimizationStrategy strategy;
    strategy.enable_activation_checkpointing = true;
    strategy.enable_mixed_precision = true;
    strategy.gradient_accumulation_steps = 4;

    MemoryOptimizer optimizer(strategy);

    // 计算层内存
    auto usage = optimizer.compute_layer_memory(32, {64, 56, 56}, {64, 64, 3, 3}, true);
    std::cout << "Layer memory usage:\n";
    std::cout << "  Activation: " << (usage.activation_memory / 1024.0 / 1024.0) << " MB\n";
    std::cout << "  Weight: " << (usage.weight_memory / 1024.0 / 1024.0) << " MB\n";
    std::cout << "  Gradient: " << (usage.gradient_memory / 1024.0 / 1024.0) << " MB\n";
    std::cout << "  Total: " << (usage.total_memory / 1024.0 / 1024.0) << " MB\n";

    // 生成报告
    std::vector<MemoryOptimizer::MemoryUsage> layer_memories = {usage, usage, usage};
    auto report = optimizer.generate_report(layer_memories);
    std::cout << "Memory report:\n";
    std::cout << "  Total memory: " << (report.total_memory / 1024.0 / 1024.0) << " MB\n";
    std::cout << "  Peak memory: " << (report.peak_memory / 1024.0 / 1024.0) << " MB\n";
    std::cout << "  Efficiency: " << report.memory_efficiency << "\n";
}

// 测试模型转换
void test_model_converter() {
    std::cout << "\n=== Testing Model Converter ===\n";

    // ONNX导出
    ONNXExporter onnx_exporter;
    onnx_exporter.add_input("input", {1, 3, 224, 224});
    onnx_exporter.add_output("output", {1, 1000});
    onnx_exporter.add_conv_node("conv1", "input", "conv1_weight", "conv1_out",
                                {3, 3}, {1, 1}, {1, 1, 1, 1});
    onnx_exporter.add_relu_node("relu1", "conv1_out", "relu1_out");

    std::cout << "ONNX model created with Conv + ReLU\n";

    // TensorRT优化
    TensorRTOptimizer::OptimizationConfig trt_config;
    trt_config.precision = TensorRTOptimizer::Precision::FP16;
    trt_config.max_batch_size = 32;

    TensorRTOptimizer trt_optimizer(trt_config);
    std::cout << "TensorRT optimizer configured for FP16\n";

    // 统一转换器
    UnifiedModelConverter converter;
    std::cout << "Unified converter supports: ONNX, TensorRT, CoreML, TFLite\n";
}

// 测试推理优化
void test_inference_optimizer() {
    std::cout << "\n=== Testing Inference Optimizer ===\n";

    InferenceOptimizer::OptimizationConfig config;
    config.enable_op_fusion = true;
    config.enable_memory_pool = true;
    config.enable_parallel = true;
    config.enable_batching = true;
    config.num_threads = 4;
    config.max_batch_size = 32;

    InferenceOptimizer optimizer(config);

    // 检测融合模式
    std::vector<std::string> ops = {"Conv", "BatchNorm", "ReLU", "Conv", "ReLU"};
    optimizer.optimize_model(ops);
    std::cout << "Operator fusion patterns detected and applied\n";

    // 测试内存池
    auto* memory_pool = optimizer.get_memory_pool();
    if (memory_pool) {
        void* ptr = memory_pool->allocate(1024 * 1024);
        auto stats = memory_pool->get_stats();
        std::cout << "Memory pool stats:\n";
        std::cout << "  Total allocated: " << (stats.total_allocated / 1024.0 / 1024.0) << " MB\n";
        std::cout << "  Current usage: " << (stats.current_usage / 1024.0 / 1024.0) << " MB\n";
        memory_pool->deallocate(ptr);
    }

    // 获取优化统计
    auto stats = optimizer.get_stats();
    std::cout << "Optimization statistics:\n";
    std::cout << "  Fusion speedup: " << stats.fusion_speedup << "x\n";
    std::cout << "  Memory saved: " << (stats.memory_saved / 1024.0 / 1024.0) << " MB\n";
    std::cout << "  Parallel speedup: " << stats.parallel_speedup << "x\n";
    std::cout << "  Batch efficiency: " << stats.batch_efficiency << "\n";
}

// 测试算子融合
void test_operator_fusion() {
    std::cout << "\n=== Testing Operator Fusion ===\n";

    OperatorFusion fusion;

    // 模拟Conv + BN权重
    std::vector<float> conv_weight(64 * 3 * 3 * 3);
    std::vector<float> conv_bias(64);
    std::vector<float> bn_weight(64);
    std::vector<float> bn_bias(64);
    std::vector<float> bn_mean(64);
    std::vector<float> bn_var(64);

    for (size_t i = 0; i < 64; ++i) {
        conv_bias[i] = 0.1f;
        bn_weight[i] = 1.0f;
        bn_bias[i] = 0.0f;
        bn_mean[i] = 0.0f;
        bn_var[i] = 1.0f;
    }

    // 融合Conv + BN
    auto fused = fusion.fuse_conv_bn(conv_weight, conv_bias, bn_weight,
                                     bn_bias, bn_mean, bn_var);
    std::cout << "Conv + BN fused:\n";
    std::cout << "  Speedup ratio: " << fused.speedup_ratio << "x\n";
    std::cout << "  Fused weights size: " << fused.fused_weights.size() << "\n";

    // 检测融合模式
    std::vector<std::string> ops = {"Conv", "BatchNorm", "ReLU", "MatMul", "Add"};
    auto patterns = fusion.detect_fusion_patterns(ops);
    std::cout << "Detected " << patterns.size() << " fusion patterns\n";
}

// 性能基准测试
void benchmark_all() {
    std::cout << "\n=== Performance Benchmark ===\n";

    auto start = std::chrono::high_resolution_clock::now();

    // 运行所有测试
    test_once_for_all();
    test_autoslim();
    test_dynamic_depth();
    test_latency_predictor();
    test_inference_optimizer();

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    std::cout << "\nTotal benchmark time: " << duration.count() << " ms\n";
}

int main() {
    std::cout << "=================================================\n";
    std::cout << "HaLa Compression Module - Extended Features Test\n";
    std::cout << "=================================================\n";

    srand(time(nullptr));

    try {
        // 神经架构搜索
        test_once_for_all();
        test_autoslim();
        test_mobilenet_search();

        // 动态网络
        test_dynamic_depth();
        test_dynamic_width();
        test_early_exit();

        // 硬件感知优化
        test_latency_predictor();
        test_energy_model();
        test_memory_optimizer();

        // 模型转换
        test_model_converter();

        // 推理优化
        test_inference_optimizer();
        test_operator_fusion();

        // 性能基准
        benchmark_all();

        std::cout << "\n=== All Tests Completed Successfully ===\n";

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
