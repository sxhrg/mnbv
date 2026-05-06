# HaLa 模型压缩模块 - 扩展功能

本文档介绍HaLa项目模型压缩模块的扩展功能，包括神经架构搜索、动态网络、硬件感知优化、模型转换和推理优化。

## 目录

1. [神经架构搜索压缩](#神经架构搜索压缩)
2. [动态网络](#动态网络)
3. [硬件感知优化](#硬件感知优化)
4. [模型转换](#模型转换)
5. [推理优化](#推理优化)
6. [使用示例](#使用示例)
7. [编译和测试](#编译和测试)

## 神经架构搜索压缩

### Once-for-All Networks

Once-for-All (OFA) 网络允许训练一个超网络，然后从中采样不同大小的子网络。

**特性：**
- 灵活的搜索空间定义
- 子网络采样
- 渐进式收缩训练
- 参数量计算
- 最优子网络搜索

**使用示例：**
```cpp
#include "nas_compression.hpp"

// 定义搜索空间
OnceForAllNetwork::SearchSpace search_space;
search_space.depth_choices = {2, 3, 4};
search_space.width_choices = {3, 4, 6};
search_space.kernel_choices = {3, 5, 7};
search_space.num_stages = 5;

OnceForAllNetwork ofa(search_space);

// 采样子网络
auto subnet = ofa.sample_subnet();

// 计算参数量
size_t params = ofa.compute_subnet_params(subnet);

// 搜索最优子网络
auto eval_fn = [](const auto& config) { return 0.85f; };
auto optimal = ofa.search_optimal_subnet(eval_fn, 100000, 1000);
```

### AutoSlim

AutoSlim 通过通道重要性分析实现自动通道剪枝。

**特性：**
- 通道重要性计算
- 自动生成通道配置
- 通道剪枝应用

**使用示例：**
```cpp
AutoSlim autoslim;

// 计算通道重要性
autoslim.compute_channel_importance("conv1", weights, {64, 3, 3, 3});

// 生成通道配置（保留75%通道）
auto config = autoslim.generate_channel_config(0.75f);

// 应用通道剪枝
auto pruned = autoslim.apply_channel_pruning(weights, {64, 3, 3, 3}, 0.75f);
```

### MobileNet搜索空间

专门为MobileNet架构设计的搜索空间。

**特性：**
- MobileNet块配置采样
- FLOPs计算
- 进化搜索算法
- 配置变异

**使用示例：**
```cpp
MobileNetSearchSpace search_space;

// 采样配置
auto config = search_space.sample_config(7);

// 计算FLOPs
size_t flops = search_space.compute_flops(config);

// 进化搜索
auto eval_fn = [](const auto& cfg) { return 0.80f; };
auto optimal = search_space.evolutionary_search(eval_fn, 1000000000, 50, 20);
```

## 动态网络

### 动态深度 (SkipNet)

根据输入动态决定是否执行某些层。

**特性：**
- 层执行决策
- 自适应阈值调整
- 计算量节省统计

**使用示例：**
```cpp
DynamicDepth::SkipPolicy policy;
policy.global_threshold = 0.5f;
policy.adaptive = true;

DynamicDepth dynamic_depth(policy);

// 决策层执行
auto decision = dynamic_depth.decide_layer_execution(layer_idx, features, gate_weights);

if (decision.execute) {
    // 执行该层
}

// 自适应调整阈值
dynamic_depth.adapt_thresholds(0.3f);  // 目标30%跳过率

// 获取统计
int executed = dynamic_depth.get_executed_layers();
float savings = dynamic_depth.compute_savings();
```

### 动态宽度

根据输入动态调整每层的通道数。

**特性：**
- 通道重要性计算
- 激活通道选择
- 动态宽度应用

**使用示例：**
```cpp
DynamicWidth::WidthConfig config;
config.min_ratio = 0.25f;
config.max_ratio = 1.0f;

DynamicWidth dynamic_width(config);

// 计算通道重要性
auto importance = dynamic_width.compute_channel_importance(features, shape);

// 选择激活通道（保留75%）
auto active_channels = dynamic_width.select_active_channels(importance, 0.75f);

// 应用动态宽度
auto output = dynamic_width.apply_dynamic_width(features, active_channels, shape);
```

### 动态精度

根据层的敏感度动态选择精度。

**特性：**
- 多精度支持（FP32, FP16, INT8, INT4）
- 自适应精度选择
- 平均精度计算

**使用示例：**
```cpp
DynamicPrecision::PrecisionPolicy policy;
policy.default_precision = PrecisionLevel::FP16;
policy.adaptive = true;

DynamicPrecision dynamic_precision(policy);

// 根据敏感度选择精度
auto precision = dynamic_precision.select_precision("conv1", 0.8f);

// 获取精度位宽
int bits = dynamic_precision.get_precision_bits(precision);
```

### 早退机制 (Early Exit)

在网络中间层添加分类器，允许简单样本提前退出。

**特性：**
- 多个退出点
- 置信度计算
- 早退决策
- 统计分析

**使用示例：**
```cpp
EarlyExit early_exit;

// 添加退出点
early_exit.add_exit_point(3, 0.9f);   // 第3层，阈值0.9
early_exit.add_exit_point(6, 0.85f);  // 第6层，阈值0.85
early_exit.add_exit_point(9, 0.8f);   // 第9层，阈值0.8

// 检查是否应该早退
auto decision = early_exit.check_early_exit(current_layer, features);

if (decision.should_exit) {
    return decision.predictions;
}

// 获取统计
float avg_exit_layer = early_exit.compute_average_exit_layer();
float exit_rate = early_exit.compute_exit_rate();
```

## 硬件感知优化

### 延迟预测器

预测模型在特定硬件上的延迟。

**特性：**
- 卷积层延迟预测
- 全连接层延迟预测
- 网络总延迟计算
- 瓶颈层识别

**使用示例：**
```cpp
LatencyPredictor::HardwareSpec hardware;
hardware.compute_throughput = 100.0f;  // 100 GFLOPS
hardware.memory_bandwidth = 50.0f;     // 50 GB/s
hardware.device_type = "gpu";

LatencyPredictor predictor(hardware);

// 预测卷积层延迟
auto latency = predictor.predict_conv_latency(32, 64, 128, 56, 56, 3);

// 预测网络延迟
float total = predictor.predict_network_latency(layers);

// 找到瓶颈层
auto bottlenecks = predictor.find_bottleneck_layers(layers, 0.1f);
```

### 能耗模型

计算和优化模型的能耗。

**特性：**
- 层能耗计算
- 网络总能耗
- 配置比较
- 能效分析

**使用示例：**
```cpp
EnergyModel::PowerProfile profile;
profile.compute_power = 10.0f;  // 10W
profile.memory_power = 5.0f;    // 5W

EnergyModel energy_model(profile);

// 计算层能耗
auto energy = energy_model.compute_layer_energy(compute_time, memory_time);

// 比较配置
auto comparison = energy_model.compare_configurations(
    baseline_energy, optimized_energy,
    baseline_accuracy, optimized_accuracy);
```

### 内存优化器

优化模型的内存使用。

**特性：**
- 激活检查点
- 梯度累积
- 混合精度
- 内存布局优化
- 峰值内存计算

**使用示例：**
```cpp
MemoryOptimizer::OptimizationStrategy strategy;
strategy.enable_activation_checkpointing = true;
strategy.enable_mixed_precision = true;
strategy.gradient_accumulation_steps = 4;

MemoryOptimizer optimizer(strategy);

// 计算层内存
auto usage = optimizer.compute_layer_memory(
    batch_size, activation_shape, weight_shape, training);

// 计算峰值内存
size_t peak = optimizer.compute_peak_memory(layer_memories);

// 生成报告
auto report = optimizer.generate_report(layer_memories);
```

### 批处理优化器

优化批处理大小和策略。

**特性：**
- 最优批大小搜索
- 动态批处理
- 批处理效率计算
- 自适应批大小调整

**使用示例：**
```cpp
BatchOptimizer::BatchConfig config;
config.max_batch_size = 32;
config.dynamic_batching = true;

BatchOptimizer optimizer(config);

// 寻找最优批大小
auto throughput_fn = [](int batch) { return batch * 10.0f; };
int optimal = optimizer.find_optimal_batch_size(throughput_fn, memory_budget);

// 动态批处理
auto assignments = optimizer.dynamic_batching(input_sizes, max_batch_size);
```

## 模型转换

### ONNX导出器

将模型导出为ONNX格式。

**特性：**
- 输入/输出定义
- 权重初始化
- 多种算子支持（Conv, Gemm, ReLU, BatchNorm等）
- 文件导出

**使用示例：**
```cpp
ONNXExporter exporter;

// 添加输入
exporter.add_input("input", {1, 3, 224, 224});

// 添加输出
exporter.add_output("output", {1, 1000});

// 添加卷积节点
exporter.add_conv_node("conv1", "input", "conv1_weight", "conv1_out",
                       {3, 3}, {1, 1}, {1, 1, 1, 1});

// 添加ReLU节点
exporter.add_relu_node("relu1", "conv1_out", "relu1_out");

// 导出到文件
exporter.export_to_file("model.onnx");
```

### TensorRT优化器

优化模型用于TensorRT推理。

**特性：**
- 多精度支持（FP32, FP16, INT8）
- INT8校准
- 层性能分析
- 优化报告

**使用示例：**
```cpp
TensorRTOptimizer::OptimizationConfig config;
config.precision = TensorRTOptimizer::Precision::FP16;
config.max_batch_size = 32;
config.enable_int8 = true;

TensorRTOptimizer optimizer(config);

// 优化ONNX模型
optimizer.optimize_onnx_model("model.onnx", "model.engine");

// INT8校准
optimizer.calibrate_int8(calibration_data);

// 性能分析
optimizer.profile_layers("model.engine");

// 获取报告
auto report = optimizer.get_optimization_report();
```

### CoreML转换器

转换模型为CoreML格式（iOS/macOS）。

**使用示例：**
```cpp
CoreMLConverter::CoreMLConfig config;
config.model_name = "MyModel";
config.minimum_ios_version = 13;

CoreMLConverter converter(config);

// 添加特征
converter.add_input_feature("image", "image", {1, 3, 224, 224});
converter.add_output_feature("classLabel", "dictionary", {1000});

// 转换
converter.convert_from_onnx("model.onnx", "model.mlmodel");

// 优化
converter.optimize_model("model.mlmodel");
```

### TFLite转换器

转换模型为TensorFlow Lite格式。

**特性：**
- 多种量化类型
- 模型优化
- 代表性数据集校准

**使用示例：**
```cpp
TFLiteConverter::TFLiteConfig config;
config.enable_quantization = true;
config.enable_optimization = true;

TFLiteConverter converter(config);

// 设置量化类型
converter.set_quantization_type(QuantizationType::INT8_FULL);

// 转换
converter.convert_from_onnx("model.onnx", "model.tflite");

// 应用量化
converter.apply_quantization("model.tflite", representative_dataset);

// 优化
converter.optimize_model("model.tflite");
```

### 统一模型转换器

支持多种格式的统一转换接口。

**使用示例：**
```cpp
UnifiedModelConverter converter;

// 单个转换
UnifiedModelConverter::ConversionConfig config;
config.target_format = TargetFormat::TENSORRT;
config.enable_optimization = true;
config.output_path = "model.engine";

converter.convert_model("model.onnx", config);

// 批量转换
std::vector<TargetFormat> formats = {
    TargetFormat::TENSORRT,
    TargetFormat::COREML,
    TargetFormat::TFLITE
};

converter.batch_convert("model.onnx", formats, "output_dir");
```

## 推理优化

### 算子融合

融合多个算子以提高性能。

**特性：**
- Conv + BatchNorm融合
- Conv + ReLU融合
- MatMul + Add融合
- 自动模式检测

**使用示例：**
```cpp
OperatorFusion fusion;

// 融合Conv + BN
auto fused = fusion.fuse_conv_bn(
    conv_weight, conv_bias,
    bn_weight, bn_bias, bn_mean, bn_var);

// 检测融合模式
std::vector<std::string> ops = {"Conv", "BatchNorm", "ReLU"};
auto patterns = fusion.detect_fusion_patterns(ops);

// 应用所有融合
fusion.apply_all_fusions();
```

### 内存池

高效的内存管理。

**特性：**
- 内存块复用
- 自动内存管理
- 统计信息

**使用示例：**
```cpp
MemoryPool pool(100 * 1024 * 1024);  // 100MB

// 分配内存
void* ptr = pool.allocate(1024 * 1024);

// 使用内存
// ...

// 释放内存
pool.deallocate(ptr);

// 重置内存池
pool.reset();

// 获取统计
auto stats = pool.get_stats();
```

### 并行推理

多线程并行推理。

**特性：**
- 工作线程池
- 任务队列
- 批量任务提交

**使用示例：**
```cpp
ParallelInference parallel(4);  // 4个线程

// 创建任务
ParallelInference::InferenceTask task;
task.input = input_data;
task.inference_fn = [](const auto& in, auto& out) {
    // 推理逻辑
};

// 提交任务
parallel.submit_task(&task);

// 等待完成
parallel.wait_all();
```

### 批处理推理

批量处理多个输入。

**特性：**
- 动态批处理
- 批大小优化
- 超时控制

**使用示例：**
```cpp
BatchInference::BatchConfig config;
config.max_batch_size = 32;
config.dynamic_batching = true;

BatchInference batch(config);

// 添加到批次
int idx = batch.add_to_batch(input);

// 执行批处理
auto inference_fn = [](const auto& inputs, auto& outputs) {
    // 批量推理逻辑
};

batch.execute_batch(inference_fn);

// 获取结果
auto result = batch.get_result(idx);
```

### 推理优化器

综合的推理优化管理。

**特性：**
- 算子融合
- 内存池
- 并行推理
- 批处理
- 统一接口

**使用示例：**
```cpp
InferenceOptimizer::OptimizationConfig config;
config.enable_op_fusion = true;
config.enable_memory_pool = true;
config.enable_parallel = true;
config.enable_batching = true;
config.num_threads = 4;
config.max_batch_size = 32;

InferenceOptimizer optimizer(config);

// 优化模型
std::vector<std::string> ops = {"Conv", "BatchNorm", "ReLU"};
optimizer.optimize_model(ops);

// 执行推理
auto output = optimizer.inference(input, inference_fn);

// 批量推理
auto outputs = optimizer.batch_inference_execute(inputs, batch_inference_fn);

// 获取统计
auto stats = optimizer.get_stats();
```

## 编译和测试

### 编译

```bash
# Windows
cd /f/xunlie/xunlie/backstage-master/HaLa/csrc/compression
./build.bat

# Linux/Mac
cd /f/xunlie/xunlie/backstage-master/HaLa/csrc/compression
./build.sh
```

### 运行测试

```bash
# 运行基础压缩测试
./build/test_compression

# 运行扩展功能测试
./build/test_extended_compression
```

### 使用CMake

```cmake
# 在你的CMakeLists.txt中
find_package(HaLa REQUIRED)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE hala_compression)
```

## 性能优化建议

1. **神经架构搜索**
   - 使用渐进式收缩训练提高效率
   - 合理设置搜索空间大小
   - 使用进化算法加速搜索

2. **动态网络**
   - 根据应用场景选择合适的动态策略
   - 调整阈值以平衡精度和速度
   - 结合多种动态技术获得更好效果

3. **硬件感知优化**
   - 针对目标硬件进行延迟和能耗建模
   - 使用内存优化策略减少峰值内存
   - 优化批处理大小以提高吞吐量

4. **模型转换**
   - 选择合适的目标格式
   - 启用量化以减小模型大小
   - 使用INT8量化时提供代表性数据集

5. **推理优化**
   - 启用算子融合减少计算开销
   - 使用内存池减少内存分配开销
   - 根据硬件核心数调整并行线程数
   - 使用动态批处理提高吞吐量

## 许可证

本模块是HaLa项目的一部分，遵循项目的许可证。

## 贡献

欢迎贡献代码、报告问题或提出改进建议。
