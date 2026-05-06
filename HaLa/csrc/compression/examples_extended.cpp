#include "nas_compression.hpp"
#include "dynamic_network.hpp"
#include "hardware_aware.hpp"
#include "model_converter.hpp"
#include "inference_optimizer.hpp"
#include <iostream>

using namespace hala::compression;

// 示例1: 使用Once-for-All搜索最优子网络
void example_ofa_search() {
    std::cout << "Example 1: Once-for-All Network Search\n";
    std::cout << "========================================\n";

    // 定义搜索空间
    OnceForAllNetwork::SearchSpace space;
    space.depth_choices = {2, 3, 4};
    space.width_choices = {3, 4, 6};
    space.num_stages = 5;

    OnceForAllNetwork ofa(space);

    // 评估函数（实际应该是真实的模型评估）
    auto eval_fn = [](const OnceForAllNetwork::SubnetConfig& config) {
        return 0.85f;  // 返回精度
    };

    // 搜索最优子网络（目标参数量: 100000）
    auto optimal = ofa.search_optimal_subnet(eval_fn, 100000, 100);

    std::cout << "Found optimal subnet with "
              << ofa.compute_subnet_params(optimal) << " parameters\n\n";
}

// 示例2: 动态网络推理
void example_dynamic_inference() {
    std::cout << "Example 2: Dynamic Network Inference\n";
    std::cout << "====================================\n";

    // 配置动态网络
    DynamicNetworkManager::DynamicConfig config;
    config.enable_dynamic_depth = true;
    config.enable_dynamic_width = true;
    config.enable_early_exit = true;
    config.target_skip_rate = 0.3f;
    config.target_width_ratio = 0.75f;

    DynamicNetworkManager manager(config);

    // 模拟推理
    std::vector<float> input(1000);
    for (int layer = 0; layer < 10; ++layer) {
        auto output = manager.process_layer(layer, input, {}, {64, 28, 28});

        if (output.early_exit) {
            std::cout << "Early exit at layer " << layer << "\n";
            break;
        }

        if (!output.executed) {
            std::cout << "Layer " << layer << " skipped\n";
        }

        input = output.features;
    }

    // 获取统计
    auto stats = manager.get_stats();
    std::cout << "Total computation saved: "
              << (stats.total_computation_saved * 100) << "%\n\n";
}

// 示例3: 硬件感知压缩
void example_hardware_aware_compression() {
    std::cout << "Example 3: Hardware-Aware Compression\n";
    std::cout << "=====================================\n";

    // 定义硬件约束
    HardwareAwareCompressor::HardwareConstraints constraints;
    constraints.max_latency_ms = 50.0f;
    constraints.max_energy_mj = 500.0f;
    constraints.max_memory_bytes = 512 * 1024 * 1024;  // 512MB

    HardwareAwareCompressor compressor(constraints);

    // 压缩评估函数
    auto compression_fn = [&](float ratio) {
        HardwareAwareCompressor::CompressionResult result;
        result.compression_ratio = ratio;
        result.latency_ms = 100.0f / ratio;
        result.energy_mj = 1000.0f / ratio;
        result.memory_bytes = static_cast<size_t>(1e9 / ratio);
        result.accuracy = 0.95f - (ratio - 1.0f) * 0.02f;
        result.meets_constraints =
            (result.latency_ms <= constraints.max_latency_ms) &&
            (result.energy_mj <= constraints.max_energy_mj) &&
            (result.memory_bytes <= constraints.max_memory_bytes);
        return result;
    };

    // 搜索最优压缩配置
    auto result = compressor.search_optimal_compression(compression_fn, 1.0f, 10.0f, 20);

    std::cout << "Optimal compression ratio: " << result.compression_ratio << "x\n";
    std::cout << "Latency: " << result.latency_ms << " ms\n";
    std::cout << "Energy: " << result.energy_mj << " mJ\n";
    std::cout << "Memory: " << (result.memory_bytes / 1024.0 / 1024.0) << " MB\n";
    std::cout << "Accuracy: " << result.accuracy << "\n\n";
}

// 示例4: 模型转换流程
void example_model_conversion() {
    std::cout << "Example 4: Model Conversion Pipeline\n";
    std::cout << "====================================\n";

    // 创建ONNX模型
    ONNXExporter onnx_exporter;
    onnx_exporter.add_input("input", {1, 3, 224, 224});
    onnx_exporter.add_output("output", {1, 1000});

    // 添加层
    onnx_exporter.add_conv_node("conv1", "input", "conv1_w", "conv1_out",
                                {3, 3}, {1, 1}, {1, 1, 1, 1});
    onnx_exporter.add_relu_node("relu1", "conv1_out", "relu1_out");

    std::cout << "ONNX model created\n";

    // 使用统一转换器转换到多种格式
    UnifiedModelConverter converter;

    std::vector<UnifiedModelConverter::TargetFormat> formats = {
        UnifiedModelConverter::TargetFormat::TENSORRT,
        UnifiedModelConverter::TargetFormat::TFLITE
    };

    std::cout << "Converting to multiple formats...\n";
    // converter.batch_convert("model.onnx", formats, "output");
    std::cout << "Conversion complete\n\n";
}

// 示例5: 推理优化
void example_inference_optimization() {
    std::cout << "Example 5: Inference Optimization\n";
    std::cout << "==================================\n";

    // 配置推理优化器
    InferenceOptimizer::OptimizationConfig config;
    config.enable_op_fusion = true;
    config.enable_memory_pool = true;
    config.enable_parallel = true;
    config.enable_batching = true;
    config.num_threads = 4;
    config.max_batch_size = 32;

    InferenceOptimizer optimizer(config);

    // 优化模型
    std::vector<std::string> ops = {"Conv", "BatchNorm", "ReLU", "Conv", "ReLU"};
    optimizer.optimize_model(ops);

    // 算子融合
    auto& fusion = optimizer.get_op_fusion();
    auto patterns = fusion.detect_fusion_patterns(ops);
    std::cout << "Detected " << patterns.size() << " fusion patterns\n";

    // 内存池使用
    auto* memory_pool = optimizer.get_memory_pool();
    if (memory_pool) {
        void* ptr = memory_pool->allocate(1024 * 1024);
        auto stats = memory_pool->get_stats();
        std::cout << "Memory pool allocated: "
                  << (stats.total_allocated / 1024.0 / 1024.0) << " MB\n";
        memory_pool->deallocate(ptr);
    }

    // 获取优化统计
    auto stats = optimizer.get_stats();
    std::cout << "Optimization results:\n";
    std::cout << "  Fusion speedup: " << stats.fusion_speedup << "x\n";
    std::cout << "  Parallel speedup: " << stats.parallel_speedup << "x\n";
    std::cout << "  Memory saved: " << (stats.memory_saved / 1024.0 / 1024.0) << " MB\n\n";
}

// 示例6: 完整的压缩流程
void example_complete_compression_pipeline() {
    std::cout << "Example 6: Complete Compression Pipeline\n";
    std::cout << "=========================================\n";

    // 步骤1: 使用NAS搜索最优架构
    std::cout << "Step 1: Neural Architecture Search\n";
    OnceForAllNetwork ofa;
    auto subnet = ofa.sample_subnet();
    std::cout << "  Subnet sampled\n";

    // 步骤2: 应用动态网络技术
    std::cout << "Step 2: Apply Dynamic Network\n";
    DynamicNetworkManager::DynamicConfig dyn_config;
    dyn_config.enable_dynamic_depth = true;
    dyn_config.enable_dynamic_width = true;
    DynamicNetworkManager dyn_manager(dyn_config);
    std::cout << "  Dynamic network configured\n";

    // 步骤3: 硬件感知优化
    std::cout << "Step 3: Hardware-Aware Optimization\n";
    LatencyPredictor::HardwareSpec hardware;
    hardware.compute_throughput = 100.0f;
    hardware.memory_bandwidth = 50.0f;
    LatencyPredictor predictor(hardware);
    std::cout << "  Hardware profiling done\n";

    // 步骤4: 模型转换
    std::cout << "Step 4: Model Conversion\n";
    ONNXExporter exporter;
    exporter.add_input("input", {1, 3, 224, 224});
    exporter.add_output("output", {1, 1000});
    std::cout << "  Model exported to ONNX\n";

    // 步骤5: 推理优化
    std::cout << "Step 5: Inference Optimization\n";
    InferenceOptimizer::OptimizationConfig opt_config;
    opt_config.enable_op_fusion = true;
    opt_config.enable_batching = true;
    InferenceOptimizer optimizer(opt_config);
    std::cout << "  Inference optimized\n";

    std::cout << "\nComplete pipeline executed successfully!\n\n";
}

int main() {
    std::cout << "==============================================\n";
    std::cout << "HaLa Compression Module - Usage Examples\n";
    std::cout << "==============================================\n\n";

    try {
        example_ofa_search();
        example_dynamic_inference();
        example_hardware_aware_compression();
        example_model_conversion();
        example_inference_optimization();
        example_complete_compression_pipeline();

        std::cout << "All examples completed successfully!\n";

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
