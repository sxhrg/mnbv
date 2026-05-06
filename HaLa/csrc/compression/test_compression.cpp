#include "quantization.hpp"
#include "pruning.hpp"
#include "distillation.hpp"
#include "decomposition.hpp"
#include "model_compressor.hpp"
#include "deployment.hpp"
#include <iostream>
#include <iomanip>

using namespace hala::compression;

void print_separator() {
    std::cout << std::string(80, '=') << std::endl;
}

void test_quantization() {
    print_separator();
    std::cout << "Testing Quantization Methods" << std::endl;
    print_separator();

    // 测试数据
    std::vector<float> data = {-2.5f, -1.0f, 0.0f, 1.0f, 2.5f, 3.0f, -0.5f, 1.5f};

    std::cout << "Original data: ";
    for (float val : data) {
        std::cout << std::setw(6) << val << " ";
    }
    std::cout << std::endl;

    // 对称量化
    std::cout << "\n1. Symmetric Quantization (8-bit):" << std::endl;
    SymmetricQuantizer sym_quant(8);
    auto sym_quantized = sym_quant.quantize(data);
    auto sym_dequantized = sym_quant.dequantize(sym_quantized);

    std::cout << "   Quantized:   ";
    for (int8_t val : sym_quantized) {
        std::cout << std::setw(6) << static_cast<int>(val) << " ";
    }
    std::cout << std::endl;

    std::cout << "   Dequantized: ";
    for (float val : sym_dequantized) {
        std::cout << std::setw(6) << std::fixed << std::setprecision(2) << val << " ";
    }
    std::cout << std::endl;

    auto params = sym_quant.get_params();
    std::cout << "   Scale: " << params.scale << ", Zero point: " << params.zero_point << std::endl;

    // 非对称量化
    std::cout << "\n2. Asymmetric Quantization (8-bit):" << std::endl;
    AsymmetricQuantizer asym_quant(8);
    auto asym_quantized = asym_quant.quantize(data);
    auto asym_dequantized = asym_quant.dequantize(asym_quantized);

    std::cout << "   Quantized:   ";
    for (int8_t val : asym_quantized) {
        std::cout << std::setw(6) << static_cast<int>(val) << " ";
    }
    std::cout << std::endl;

    std::cout << "   Dequantized: ";
    for (float val : asym_dequantized) {
        std::cout << std::setw(6) << std::fixed << std::setprecision(2) << val << " ";
    }
    std::cout << std::endl;

    params = asym_quant.get_params();
    std::cout << "   Scale: " << params.scale << ", Zero point: " << params.zero_point << std::endl;

    // 二值化量化
    std::cout << "\n3. Binary Quantization:" << std::endl;
    BinaryQuantizer bin_quant;
    auto bin_quantized = bin_quant.quantize(data);
    auto bin_dequantized = bin_quant.dequantize(bin_quantized);

    std::cout << "   Quantized:   ";
    for (int8_t val : bin_quantized) {
        std::cout << std::setw(6) << static_cast<int>(val) << " ";
    }
    std::cout << std::endl;

    std::cout << "   Dequantized: ";
    for (float val : bin_dequantized) {
        std::cout << std::setw(6) << std::fixed << std::setprecision(2) << val << " ";
    }
    std::cout << std::endl;

    // 量化校准
    std::cout << "\n4. Quantization Calibration:" << std::endl;
    QuantizationCalibrator calibrator;

    for (int i = 0; i < 5; ++i) {
        std::vector<float> batch(data.size());
        for (size_t j = 0; j < data.size(); ++j) {
            batch[j] = data[j] + (rand() % 100 - 50) / 100.0f;
        }
        calibrator.collect_stats(batch);
    }

    auto calib_params = calibrator.compute_params(8);
    std::cout << "   Calibrated scale: " << calib_params.scale << std::endl;
    std::cout << "   Calibrated zero point: " << calib_params.zero_point << std::endl;
    std::cout << "   Min value: " << calib_params.min_val << std::endl;
    std::cout << "   Max value: " << calib_params.max_val << std::endl;

    std::cout << "\nQuantization tests completed!" << std::endl;
}

void test_pruning() {
    print_separator();
    std::cout << "Testing Pruning Methods" << std::endl;
    print_separator();

    // 测试权重
    std::vector<float> weights = {
        0.5f, -0.1f, 0.8f, -0.05f, 0.3f, -0.2f, 0.9f, -0.15f,
        0.1f, -0.4f, 0.6f, -0.03f, 0.7f, -0.25f, 0.2f, -0.08f
    };

    std::cout << "Original weights: ";
    for (float w : weights) {
        std::cout << std::setw(6) << std::fixed << std::setprecision(2) << w << " ";
    }
    std::cout << std::endl;

    float target_sparsity = 0.5f;

    // 幅度剪枝
    std::cout << "\n1. Magnitude Pruning (50% sparsity):" << std::endl;
    MagnitudePruner mag_pruner;
    auto mag_mask = mag_pruner.compute_mask(weights, target_sparsity);
    auto mag_pruned = mag_pruner.apply_mask(weights, mag_mask);

    std::cout << "   Mask:    ";
    for (bool m : mag_mask.mask) {
        std::cout << std::setw(6) << (m ? "1" : "0") << " ";
    }
    std::cout << std::endl;

    std::cout << "   Pruned:  ";
    for (float w : mag_pruned) {
        std::cout << std::setw(6) << std::fixed << std::setprecision(2) << w << " ";
    }
    std::cout << std::endl;
    std::cout << "   Sparsity: " << mag_mask.sparsity * 100 << "%" << std::endl;

    // 结构化剪枝
    std::cout << "\n2. Structured Pruning (group size = 4):" << std::endl;
    StructuredPruner struct_pruner(4);
    auto struct_mask = struct_pruner.compute_mask(weights, target_sparsity);
    auto struct_pruned = struct_pruner.apply_mask(weights, struct_mask);

    std::cout << "   Mask:    ";
    for (bool m : struct_mask.mask) {
        std::cout << std::setw(6) << (m ? "1" : "0") << " ";
    }
    std::cout << std::endl;

    std::cout << "   Pruned:  ";
    for (float w : struct_pruned) {
        std::cout << std::setw(6) << std::fixed << std::setprecision(2) << w << " ";
    }
    std::cout << std::endl;
    std::cout << "   Sparsity: " << struct_mask.sparsity * 100 << "%" << std::endl;

    // 渐进式剪枝
    std::cout << "\n3. Progressive Pruning:" << std::endl;
    auto base_pruner = std::make_unique<MagnitudePruner>();
    ProgressivePruner prog_pruner(std::move(base_pruner), 0.0f, 0.8f, 5);

    for (size_t step = 0; step < 5; ++step) {
        auto mask = prog_pruner.compute_mask(weights);
        std::cout << "   Step " << step << " - Sparsity: "
                  << std::fixed << std::setprecision(1)
                  << mask.sparsity * 100 << "%" << std::endl;
    }

    // 剪枝调度器
    std::cout << "\n4. Pruning Schedulers:" << std::endl;

    LinearScheduler linear_sched(0.0f, 0.8f, 10);
    std::cout << "   Linear schedule: ";
    for (size_t i = 0; i <= 10; i += 2) {
        std::cout << std::fixed << std::setprecision(1)
                  << linear_sched.get_sparsity(i) * 100 << "% ";
    }
    std::cout << std::endl;

    PolynomialScheduler poly_sched(0.0f, 0.8f, 10, 3.0f);
    std::cout << "   Polynomial schedule: ";
    for (size_t i = 0; i <= 10; i += 2) {
        std::cout << std::fixed << std::setprecision(1)
                  << poly_sched.get_sparsity(i) * 100 << "% ";
    }
    std::cout << std::endl;

    std::cout << "\nPruning tests completed!" << std::endl;
}

void test_distillation() {
    print_separator();
    std::cout << "Testing Knowledge Distillation" << std::endl;
    print_separator();

    // 教师和学生的输出
    std::vector<float> teacher_logits = {2.0f, 1.0f, 0.5f, 3.0f};
    std::vector<float> student_logits = {1.8f, 1.2f, 0.4f, 2.5f};

    std::cout << "Teacher logits: ";
    for (float val : teacher_logits) {
        std::cout << std::setw(6) << std::fixed << std::setprecision(2) << val << " ";
    }
    std::cout << std::endl;

    std::cout << "Student logits: ";
    for (float val : student_logits) {
        std::cout << std::setw(6) << std::fixed << std::setprecision(2) << val << " ";
    }
    std::cout << std::endl;

    // KL散度损失
    std::cout << "\n1. KL Divergence Loss:" << std::endl;
    KLDivergenceLoss kl_loss(3.0f);
    float loss = kl_loss.compute_loss(student_logits, teacher_logits);
    std::cout << "   Loss: " << loss << std::endl;

    auto grad = kl_loss.compute_gradient(student_logits, teacher_logits);
    std::cout << "   Gradient: ";
    for (float g : grad) {
        std::cout << std::setw(8) << std::fixed << std::setprecision(4) << g << " ";
    }
    std::cout << std::endl;

    // MSE损失
    std::cout << "\n2. MSE Loss:" << std::endl;
    MSELoss mse_loss;
    loss = mse_loss.compute_loss(student_logits, teacher_logits);
    std::cout << "   Loss: " << loss << std::endl;

    // 余弦损失
    std::cout << "\n3. Cosine Loss:" << std::endl;
    CosineLoss cosine_loss;
    loss = cosine_loss.compute_loss(student_logits, teacher_logits);
    std::cout << "   Loss: " << loss << std::endl;

    // 响应蒸馏
    std::cout << "\n4. Response Distillation:" << std::endl;
    ResponseDistillation response_distill(0.5f, 3.0f);
    float ce_loss = 0.5f;
    float total_loss = response_distill.compute_loss(
        student_logits, teacher_logits, {}, ce_loss);
    std::cout << "   Total loss: " << total_loss << std::endl;

    // 自蒸馏
    std::cout << "\n5. Self Distillation:" << std::endl;
    SelfDistillation self_distill(3);
    std::vector<std::vector<float>> branch_outputs = {
        {2.0f, 1.0f, 0.5f, 3.0f},
        {1.9f, 1.1f, 0.6f, 2.8f},
        {2.1f, 0.9f, 0.4f, 3.2f}
    };
    loss = self_distill.compute_loss(branch_outputs);
    std::cout << "   Self-distillation loss: " << loss << std::endl;

    std::cout << "\nDistillation tests completed!" << std::endl;
}

void test_decomposition() {
    print_separator();
    std::cout << "Testing Low-Rank Decomposition" << std::endl;
    print_separator();

    // 创建测试矩阵
    size_t rows = 4, cols = 6;
    std::vector<float> data = {
        1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f,
        2.0f, 4.0f, 6.0f, 8.0f, 10.0f, 12.0f,
        3.0f, 6.0f, 9.0f, 12.0f, 15.0f, 18.0f,
        4.0f, 8.0f, 12.0f, 16.0f, 20.0f, 24.0f
    };

    Matrix<float> W(rows, cols, data);

    std::cout << "Original matrix (" << rows << "x" << cols << "):" << std::endl;
    for (size_t i = 0; i < rows; ++i) {
        std::cout << "   ";
        for (size_t j = 0; j < cols; ++j) {
            std::cout << std::setw(6) << std::fixed << std::setprecision(1) << W(i, j) << " ";
        }
        std::cout << std::endl;
    }

    // 低秩分解
    std::cout << "\n1. Low-Rank Decomposition:" << std::endl;
    LowRankDecomposer decomposer;

    size_t rank = 2;
    auto [W1, W2] = decomposer.decompose_matrix(W, rank);

    std::cout << "   Rank: " << rank << std::endl;
    std::cout << "   W1 shape: " << W1.rows << "x" << W1.cols << std::endl;
    std::cout << "   W2 shape: " << W2.rows << "x" << W2.cols << std::endl;

    size_t original_params = rows * cols;
    size_t compressed_params = W1.rows * W1.cols + W2.rows * W2.cols;
    float compression_ratio = static_cast<float>(original_params) / compressed_params;

    std::cout << "   Original parameters: " << original_params << std::endl;
    std::cout << "   Compressed parameters: " << compressed_params << std::endl;
    std::cout << "   Compression ratio: " << std::fixed << std::setprecision(2)
              << compression_ratio << "x" << std::endl;

    // 自动选择秩
    std::cout << "\n2. Automatic Rank Selection:" << std::endl;
    for (float threshold : {0.99f, 0.95f, 0.90f, 0.80f}) {
        size_t auto_rank = decomposer.auto_select_rank(W, threshold);
        std::cout << "   Energy threshold " << std::fixed << std::setprecision(0)
                  << threshold * 100 << "%: rank = " << auto_rank << std::endl;
    }

    // 全连接层分解
    std::cout << "\n3. Fully Connected Layer Decomposition:" << std::endl;
    FullyConnectedDecomposer fc_decomposer;

    size_t bottleneck_dim = 3;
    auto bottleneck = fc_decomposer.create_bottleneck(W, bottleneck_dim);

    std::cout << "   Bottleneck dimension: " << bottleneck_dim << std::endl;
    std::cout << "   Down projection: " << bottleneck.down_projection.rows
              << "x" << bottleneck.down_projection.cols << std::endl;
    std::cout << "   Up projection: " << bottleneck.up_projection.rows
              << "x" << bottleneck.up_projection.cols << std::endl;

    std::cout << "\nDecomposition tests completed!" << std::endl;
}

void test_model_compression() {
    print_separator();
    std::cout << "Testing Model Compression" << std::endl;
    print_separator();

    // 配置压缩
    CompressionConfig config;
    config.enable_quantization = true;
    config.quantization_bits = 8;
    config.enable_pruning = true;
    config.target_sparsity = 0.5f;

    ModelCompressor compressor(config);

    // 添加层
    compressor.add_layer("conv1", "conv", {64, 3, 3, 3});
    compressor.add_layer("fc1", "fc", {1000, 512});
    compressor.add_layer("fc2", "fc", {512, 10});

    // 设置敏感度
    compressor.set_layer_sensitivity("fc2", 0.9f);  // 最后一层更敏感

    // 创建模拟权重
    std::unordered_map<std::string, std::vector<float>> model_weights;
    model_weights["conv1"] = std::vector<float>(64 * 3 * 3 * 3, 0.1f);
    model_weights["fc1"] = std::vector<float>(1000 * 512, 0.05f);
    model_weights["fc2"] = std::vector<float>(512 * 10, 0.2f);

    std::cout << "Compressing model..." << std::endl;
    auto compressed = compressor.compress_model(model_weights);

    const auto& stats = compressor.get_stats();

    std::cout << "\nCompression Statistics:" << std::endl;
    std::cout << "   Original parameters: " << stats.original_params << std::endl;
    std::cout << "   Compressed parameters: " << stats.compressed_params << std::endl;
    std::cout << "   Compression ratio: " << std::fixed << std::setprecision(2)
              << stats.compression_ratio << "x" << std::endl;
    std::cout << "   Sparsity: " << std::fixed << std::setprecision(1)
              << stats.sparsity * 100 << "%" << std::endl;
    std::cout << "   Original size: " << stats.original_size_bytes / 1024 << " KB" << std::endl;
    std::cout << "   Compressed size: " << stats.compressed_size_bytes / 1024 << " KB" << std::endl;
    std::cout << "   Memory reduction: " << std::fixed << std::setprecision(1)
              << stats.memory_reduction * 100 << "%" << std::endl;

    std::cout << "\nModel compression tests completed!" << std::endl;
}

void test_deployment() {
    print_separator();
    std::cout << "Testing Deployment Optimization" << std::endl;
    print_separator();

    // 移动端优化
    std::cout << "1. Mobile Optimization:" << std::endl;
    HardwareConstraints mobile_constraints;
    mobile_constraints.max_memory_bytes = 50 * 1024 * 1024;  // 50MB
    mobile_constraints.max_latency_ms = 100.0f;
    mobile_constraints.num_threads = 4;

    MobileOptimizer mobile_opt(mobile_constraints);
    auto mobile_config = mobile_opt.optimize_for_mobile();

    std::cout << "   Quantization: " << (mobile_config.enable_quantization ? "enabled" : "disabled") << std::endl;
    std::cout << "   Quantization bits: " << mobile_config.quantization_bits << std::endl;
    std::cout << "   Pruning: " << (mobile_config.enable_pruning ? "enabled" : "disabled") << std::endl;
    std::cout << "   Target sparsity: " << std::fixed << std::setprecision(1)
              << mobile_config.target_sparsity * 100 << "%" << std::endl;

    // 边缘计算优化
    std::cout << "\n2. Edge Computing Optimization:" << std::endl;
    HardwareConstraints edge_constraints;
    edge_constraints.max_memory_bytes = 200 * 1024 * 1024;  // 200MB
    edge_constraints.has_npu = true;
    edge_constraints.num_threads = 8;

    EdgeOptimizer edge_opt(edge_constraints);
    auto edge_config = edge_opt.optimize_for_edge();

    std::cout << "   Quantization: " << (edge_config.enable_quantization ? "enabled" : "disabled") << std::endl;
    std::cout << "   Quantization bits: " << edge_config.quantization_bits << std::endl;
    std::cout << "   Target sparsity: " << std::fixed << std::setprecision(1)
              << edge_config.target_sparsity * 100 << "%" << std::endl;

    // 性能分析
    std::cout << "\n3. Performance Profiling:" << std::endl;
    PerformanceProfiler profiler;

    profiler.start_profiling();
    // 模拟推理
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    profiler.stop_profiling();

    profiler.measure_throughput(100, 1000.0f);

    const auto& metrics = profiler.get_metrics();
    std::cout << "   Latency: " << std::fixed << std::setprecision(2)
              << metrics.latency_ms << " ms" << std::endl;
    std::cout << "   Throughput: " << std::fixed << std::setprecision(1)
              << metrics.throughput << " samples/sec" << std::endl;

    std::cout << "\nDeployment tests completed!" << std::endl;
}

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════════════════════════════════╗\n";
    std::cout << "║           HaLa Model Compression and Deployment Test Suite                ║\n";
    std::cout << "╚════════════════════════════════════════════════════════════════════════════╝\n";
    std::cout << std::endl;

    try {
        test_quantization();
        std::cout << std::endl;

        test_pruning();
        std::cout << std::endl;

        test_distillation();
        std::cout << std::endl;

        test_decomposition();
        std::cout << std::endl;

        test_model_compression();
        std::cout << std::endl;

        test_deployment();
        std::cout << std::endl;

        print_separator();
        std::cout << "All tests completed successfully!" << std::endl;
        print_separator();

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
