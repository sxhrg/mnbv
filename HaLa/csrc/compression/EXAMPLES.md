# Model Compression Examples

本文档提供HaLa模型压缩模块的实用示例。

## 目录

1. [基础量化](#基础量化)
2. [高级剪枝](#高级剪枝)
3. [知识蒸馏](#知识蒸馏)
4. [低秩分解](#低秩分解)
5. [端到端压缩](#端到端压缩)
6. [移动端部署](#移动端部署)

## 基础量化

### 示例1: 8-bit对称量化

```cpp
#include "quantization.hpp"

// 创建量化器
SymmetricQuantizer quantizer(8);

// 量化权重
std::vector<float> weights = load_weights("model.bin");
auto quantized = quantizer.quantize(weights);

// 保存量化模型
save_quantized_model(quantized, quantizer.get_params());

// 推理时反量化
auto dequantized = quantizer.dequantize(quantized);
```

### 示例2: 量化校准

```cpp
#include "quantization.hpp"

QuantizationCalibrator calibrator;

// 收集校准数据
for (int i = 0; i < 100; ++i) {
    auto batch = load_calibration_batch(i);
    auto activations = model.forward(batch);
    calibrator.collect_stats(activations);
}

// 计算量化参数
auto params = calibrator.compute_params(8);

// 使用校准参数量化
AsymmetricQuantizer quantizer(8);
// 应用params到量化器
```

### 示例3: 量化感知训练

```cpp
#include "quantization.hpp"

// 初始化QAT
QuantizationParams params = {0.1f, 0, 8, -1.0f, 1.0f};
QATSimulator qat_sim(params);

// 训练循环
for (int epoch = 0; epoch < num_epochs; ++epoch) {
    for (auto& batch : train_loader) {
        // 前向传播时模拟量化
        auto quantized_activations = qat_sim.simulate_quantization(activations);
        
        // 计算损失
        auto loss = compute_loss(quantized_activations, labels);
        
        // 反向传播时使用直通估计器
        auto grad = qat_sim.compute_gradient(grad_output);
    }
}
```

## 高级剪枝

### 示例4: 渐进式剪枝

```cpp
#include "pruning.hpp"

// 创建渐进式剪枝器
auto base_pruner = std::make_unique<MagnitudePruner>();
ProgressivePruner pruner(
    std::move(base_pruner),
    0.0f,      // 初始稀疏度
    0.8f,      // 最终稀疏度
    100        // 步数
);

// 训练循环
for (int step = 0; step < 100; ++step) {
    // 计算当前步的掩码
    auto mask = pruner.compute_mask(weights);
    
    // 应用掩码
    auto pruned_weights = apply_mask(weights, mask);
    
    // 训练一个epoch
    train_one_epoch(model, pruned_weights);
    
    std::cout << "Step " << step 
              << " - Sparsity: " << mask.sparsity * 100 << "%\n";
}
```

### 示例5: 结构化剪枝

```cpp
#include "pruning.hpp"

// 对卷积层进行通道剪枝
ChannelPruner channel_pruner(64, 3*3*3);  // 64通道，每通道3x3x3

// 计算通道重要性并剪枝
auto mask = channel_pruner.compute_mask(conv_weights, 0.5f);

// 重构网络（移除被剪枝的通道）
auto pruned_conv = reconstruct_conv_layer(conv_weights, mask);
```

### 示例6: 自动剪枝

```cpp
#include "pruning.hpp"

AutomaticPruner auto_pruner;

// 添加层敏感度
auto_pruner.add_layer_sensitivity("conv1", 0.3f, 1728);
auto_pruner.add_layer_sensitivity("conv2", 0.5f, 36864);
auto_pruner.add_layer_sensitivity("fc1", 0.8f, 512000);

// 计算每层的剪枝率
float global_sparsity = 0.6f;
auto layer_sparsities = auto_pruner.compute_layer_sparsities(global_sparsity);

// 应用不同的剪枝率
for (size_t i = 0; i < layers.size(); ++i) {
    prune_layer(layers[i], layer_sparsities[i]);
}
```

## 知识蒸馏

### 示例7: 响应蒸馏

```cpp
#include "distillation.hpp"

// 创建蒸馏器
ResponseDistillation distill(0.5f, 3.0f);  // alpha=0.5, T=3.0

// 训练循环
for (auto& batch : train_loader) {
    // 教师模型推理
    auto teacher_logits = teacher_model.forward(batch);
    
    // 学生模型推理
    auto student_logits = student_model.forward(batch);
    
    // 计算蒸馏损失
    float ce_loss = cross_entropy(student_logits, labels);
    float total_loss = distill.compute_loss(
        student_logits, teacher_logits, labels, ce_loss);
    
    // 反向传播
    auto grad = distill.compute_gradient(student_logits, teacher_logits);
    optimizer.step(grad);
}
```

### 示例8: 特征蒸馏

```cpp
#include "distillation.hpp"

FeatureDistillation feat_distill;

// 添加中间层蒸馏
feat_distill.add_layer(std::make_unique<MSELoss>(), 1.0f);
feat_distill.add_layer(std::make_unique<MSELoss>(), 1.0f);
feat_distill.add_layer(std::make_unique<MSELoss>(), 1.0f);

// 训练
for (auto& batch : train_loader) {
    // 提取特征
    auto teacher_features = teacher_model.extract_features(batch);
    auto student_features = student_model.extract_features(batch);
    
    // 计算特征蒸馏损失
    float loss = feat_distill.compute_loss(student_features, teacher_features);
    
    optimizer.step(loss);
}
```

### 示例9: 多教师蒸馏

```cpp
#include "distillation.hpp"

MultiTeacherDistillation multi_teacher;

// 添加多个教师
multi_teacher.add_teacher(std::make_unique<KLDivergenceLoss>(3.0f), 0.4f);
multi_teacher.add_teacher(std::make_unique<KLDivergenceLoss>(3.0f), 0.3f);
multi_teacher.add_teacher(std::make_unique<KLDivergenceLoss>(3.0f), 0.3f);

// 训练
for (auto& batch : train_loader) {
    auto student_output = student_model.forward(batch);
    
    std::vector<std::vector<float>> teacher_outputs;
    for (auto& teacher : teachers) {
        teacher_outputs.push_back(teacher.forward(batch));
    }
    
    float loss = multi_teacher.compute_loss(student_output, teacher_outputs);
    optimizer.step(loss);
}
```

## 低秩分解

### 示例10: SVD分解全连接层

```cpp
#include "decomposition.hpp"

// 加载权重矩阵
Matrix<float> W(1000, 512, fc_weights);

// 创建分解器
LowRankDecomposer decomposer;

// 自动选择秩（保留90%能量）
size_t rank = decomposer.auto_select_rank(W, 0.9f);

// 分解
auto [W1, W2] = decomposer.decompose_matrix(W, rank);

// 替换原始层
// 原始: y = Wx
// 分解后: y = W1(W2x)
```

### 示例11: Tucker分解卷积层

```cpp
#include "decomposition.hpp"

// 卷积权重: [out_channels, in_channels, kernel_h, kernel_w]
Tensor<float> conv_weights({64, 32, 3, 3});

// Tucker分解
TuckerDecomposition tucker;
std::vector<size_t> ranks = {32, 16, 3, 3};  // 压缩输出和输入通道
tucker.decompose(conv_weights, ranks);

// 获取分解结果
auto core = tucker.get_core();
auto factors = tucker.get_factors();

// 计算压缩率
float ratio = tucker.compute_compression_ratio({64, 32, 3, 3});
std::cout << "Compression ratio: " << ratio << "x\n";
```

### 示例12: 瓶颈结构

```cpp
#include "decomposition.hpp"

FullyConnectedDecomposer fc_decomposer;

// 原始全连接层: 1000 -> 512
Matrix<float> W(1000, 512, weights);

// 创建瓶颈: 1000 -> 256 -> 512
size_t bottleneck_dim = 256;
auto bottleneck = fc_decomposer.create_bottleneck(W, bottleneck_dim);

// 使用瓶颈层
// y = up_projection(down_projection(x))
```

## 端到端压缩

### 示例13: 完整模型压缩

```cpp
#include "model_compressor.hpp"

// 配置压缩
CompressionConfig config;
config.enable_quantization = true;
config.quantization_bits = 8;
config.enable_pruning = true;
config.target_sparsity = 0.5f;
config.enable_decomposition = true;
config.compression_ratio = 2.0f;

// 创建压缩器
ModelCompressor compressor(config);

// 添加层信息
compressor.add_layer("conv1", "conv", {64, 3, 3, 3});
compressor.add_layer("conv2", "conv", {128, 64, 3, 3});
compressor.add_layer("fc1", "fc", {1000, 512});
compressor.add_layer("fc2", "fc", {512, 10});

// 设置层敏感度
compressor.set_layer_sensitivity("conv1", 0.3f);
compressor.set_layer_sensitivity("conv2", 0.5f);
compressor.set_layer_sensitivity("fc1", 0.7f);
compressor.set_layer_sensitivity("fc2", 0.9f);

// 加载模型权重
std::unordered_map<std::string, std::vector<float>> model_weights;
model_weights["conv1"] = load_layer_weights("conv1");
model_weights["conv2"] = load_layer_weights("conv2");
model_weights["fc1"] = load_layer_weights("fc1");
model_weights["fc2"] = load_layer_weights("fc2");

// 压缩模型
auto compressed = compressor.compress_model(model_weights);

// 查看统计信息
const auto& stats = compressor.get_stats();
std::cout << "Compression Statistics:\n";
std::cout << "  Original params: " << stats.original_params << "\n";
std::cout << "  Compressed params: " << stats.compressed_params << "\n";
std::cout << "  Compression ratio: " << stats.compression_ratio << "x\n";
std::cout << "  Sparsity: " << stats.sparsity * 100 << "%\n";
std::cout << "  Memory reduction: " << stats.memory_reduction * 100 << "%\n";

// 导出压缩模型
compressor.export_compressed_model("compressed_model.bin");
```

### 示例14: 自动压缩搜索

```cpp
#include "model_compressor.hpp"

// 创建自动压缩器
AutoCompressor auto_comp(0.95f);  // 目标精度95%

// 定义评估函数
auto eval_fn = [](const auto& model_weights) -> float {
    // 加载模型
    auto model = load_model(model_weights);
    
    // 在验证集上评估
    float accuracy = evaluate(model, val_loader);
    
    return accuracy;
};

// 搜索最佳配置
auto best_config = auto_comp.search_best_config(model_weights, eval_fn);

// 使用最佳配置压缩
ModelCompressor compressor(best_config);
auto compressed = compressor.compress_model(model_weights);
```

### 示例15: 渐进式压缩

```cpp
#include "model_compressor.hpp"

// 初始配置
CompressionConfig initial_config;
initial_config.enable_quantization = true;
initial_config.quantization_bits = 8;
initial_config.enable_pruning = true;
initial_config.target_sparsity = 0.2f;

// 创建渐进式压缩器
ProgressiveCompressor prog_comp(initial_config, 5);  // 5个阶段

// 逐阶段压缩和微调
for (size_t stage = 0; stage < 5; ++stage) {
    std::cout << "Stage " << stage << "\n";
    
    // 压缩当前阶段
    auto compressed = prog_comp.compress_stage(model_weights);
    
    // 微调
    fine_tune(compressed, train_loader, 10);  // 10个epoch
    
    // 评估
    float accuracy = evaluate(compressed, val_loader);
    std::cout << "  Accuracy: " << accuracy * 100 << "%\n";
    
    const auto& stats = prog_comp.get_stats();
    std::cout << "  Compression ratio: " << stats.compression_ratio << "x\n";
    
    // 前进到下一阶段
    prog_comp.advance_stage();
}
```

## 移动端部署

### 示例16: 移动端优化

```cpp
#include "deployment.hpp"

// 定义移动端约束
HardwareConstraints mobile_constraints;
mobile_constraints.max_memory_bytes = 50 * 1024 * 1024;  // 50MB
mobile_constraints.max_model_size_bytes = 10 * 1024 * 1024;  // 10MB
mobile_constraints.max_latency_ms = 100.0f;
mobile_constraints.num_threads = 4;

// 创建移动端优化器
MobileOptimizer optimizer(mobile_constraints);

// 获取优化配置
auto config = optimizer.optimize_for_mobile();

// 压缩模型
ModelCompressor compressor(config);
auto compressed = compressor.compress_model(model_weights);

// 验证约束
const auto& stats = compressor.get_stats();
if (stats.compressed_size_bytes <= mobile_constraints.max_model_size_bytes) {
    std::cout << "Model meets mobile constraints!\n";
    // 导出移动端模型
    export_mobile_model(compressed, "mobile_model.tflite");
}
```

### 示例17: 边缘设备部署

```cpp
#include "deployment.hpp"

// 边缘设备约束
HardwareConstraints edge_constraints;
edge_constraints.max_memory_bytes = 200 * 1024 * 1024;  // 200MB
edge_constraints.max_latency_ms = 50.0f;
edge_constraints.has_npu = true;
edge_constraints.num_threads = 8;

// 边缘优化
EdgeOptimizer optimizer(edge_constraints);
auto config = optimizer.optimize_for_realtime();

// 部署配置
DeploymentConfig deploy_config;
deploy_config.target = DeploymentTarget::EDGE;
deploy_config.constraints = edge_constraints;
deploy_config.compression = config;
deploy_config.optimize_for_latency = true;

// 部署管理
DeploymentManager manager(deploy_config);
manager.prepare_deployment(model_weights);

// 基准测试
auto metrics = manager.benchmark(100);
std::cout << "Performance Metrics:\n";
std::cout << "  Latency: " << metrics.latency_ms << " ms\n";
std::cout << "  Throughput: " << metrics.throughput << " samples/sec\n";
std::cout << "  Memory usage: " << metrics.memory_usage_bytes / 1024 / 1024 << " MB\n";
```

### 示例18: 稀疏推理

```cpp
#include "deployment.hpp"

// 创建稀疏推理引擎
SparseInferenceEngine sparse_engine;

// 转换为稀疏格式
PruningMask mask = pruner.compute_mask(weights, 0.7f);  // 70%稀疏
auto sparse_matrix = sparse_engine.to_sparse(
    weights, num_rows, num_cols, mask);

// 添加到引擎
sparse_engine.add_sparse_layer("fc1", sparse_matrix);

// 稀疏推理
std::vector<float> input(num_cols);
auto output = sparse_engine.sparse_matmul(sparse_matrix, input);

// 性能提升
std::cout << "Sparse inference speedup: ~" 
          << (1.0f / (1.0f - mask.sparsity)) << "x\n";
```

### 示例19: 自动调优

```cpp
#include "deployment.hpp"

// 部署配置
DeploymentConfig config;
config.target = DeploymentTarget::MOBILE;
config.constraints.max_latency_ms = 100.0f;

DeploymentManager manager(config);

// 自动调优
std::cout << "Auto-tuning for optimal configuration...\n";
auto best_config = manager.auto_tune(model_weights);

// 使用最佳配置
manager.update_config(best_config);
manager.prepare_deployment(model_weights);

// 验证性能
auto metrics = manager.benchmark(100);
std::cout << "Optimized latency: " << metrics.latency_ms << " ms\n";
```

### 示例20: 量化推理运行时

```cpp
#include "deployment.hpp"

// 创建动态量化运行时
DynamicQuantizationRuntime runtime;

// 推理循环
for (auto& batch : test_loader) {
    // 运行时量化激活
    auto quantized_activations = runtime.quantize_on_the_fly(activations);
    
    // 使用量化激活进行推理
    auto output = quantized_inference(quantized_activations);
    
    // 缓存量化参数以加速后续推理
    runtime.cache_params("layer1", params);
}

// 使用缓存的参数
auto cached_params = runtime.get_cached_params("layer1");
```

## 总结

这些示例展示了HaLa模型压缩模块的主要功能：

1. **量化**: 从基础的8-bit量化到高级的QAT
2. **剪枝**: 从简单的幅度剪枝到复杂的自动剪枝
3. **蒸馏**: 从响应蒸馏到多教师蒸馏
4. **分解**: 从SVD到Tucker分解
5. **端到端**: 完整的模型压缩流程
6. **部署**: 针对不同平台的优化

根据具体需求选择合适的压缩技术组合，可以在保持精度的同时显著减小模型大小和提高推理速度。
