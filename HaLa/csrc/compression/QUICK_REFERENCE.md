# HaLa 模型压缩模块 - 快速参考

## 文件结构

```
compression/
├── 核心头文件
│   ├── quantization.hpp           # 量化
│   ├── pruning.hpp                # 剪枝
│   ├── distillation.hpp           # 蒸馏
│   ├── decomposition.hpp          # 分解
│   ├── model_compressor.hpp       # 模型压缩器
│   ├── deployment.hpp             # 部署
│   ├── nas_compression.hpp        # 神经架构搜索 ⭐新增
│   ├── dynamic_network.hpp        # 动态网络 ⭐新增
│   ├── hardware_aware.hpp         # 硬件感知优化 ⭐新增
│   ├── model_converter.hpp        # 模型转换 ⭐新增
│   └── inference_optimizer.hpp    # 推理优化 ⭐新增
│
├── 测试文件
│   ├── test_compression.cpp
│   └── test_extended_compression.cpp ⭐新增
│
├── 示例文件
│   └── examples_extended.cpp      ⭐新增
│
└── 文档
    ├── README.md
    ├── EXAMPLES.md
    ├── EXTENDED_FEATURES.md       ⭐新增
    ├── IMPLEMENTATION_SUMMARY.md
    └── IMPLEMENTATION_SUMMARY_EXTENDED.md ⭐新增
```

## 快速开始

### 1. 神经架构搜索

```cpp
#include "nas_compression.hpp"

// Once-for-All
OnceForAllNetwork ofa;
auto subnet = ofa.sample_subnet();

// AutoSlim
AutoSlim autoslim;
autoslim.compute_channel_importance("conv1", weights, shape);
auto config = autoslim.generate_channel_config(0.75f);

// MobileNet搜索
MobileNetSearchSpace search;
auto optimal = search.evolutionary_search(eval_fn, target_flops);
```

### 2. 动态网络

```cpp
#include "dynamic_network.hpp"

// 动态深度
DynamicDepth dynamic_depth;
auto decision = dynamic_depth.decide_layer_execution(layer_idx, features, gates);

// 动态宽度
DynamicWidth dynamic_width;
auto active = dynamic_width.select_active_channels(importance, 0.75f);

// 早退机制
EarlyExit early_exit;
early_exit.add_exit_point(3, 0.9f);
auto exit_decision = early_exit.check_early_exit(layer, features);

// 统一管理
DynamicNetworkManager manager(config);
auto output = manager.process_layer(layer_idx, input, weights, shape);
```

### 3. 硬件感知优化

```cpp
#include "hardware_aware.hpp"

// 延迟预测
LatencyPredictor predictor(hardware_spec);
auto latency = predictor.predict_conv_latency(32, 64, 128, 56, 56, 3);

// 能耗模型
EnergyModel energy_model(power_profile);
auto energy = energy_model.compute_layer_energy(compute_time, memory_time);

// 内存优化
MemoryOptimizer mem_optimizer(strategy);
auto usage = mem_optimizer.compute_layer_memory(batch, act_shape, weight_shape);

// 硬件感知压缩
HardwareAwareCompressor compressor(constraints);
auto result = compressor.search_optimal_compression(compression_fn);
```

### 4. 模型转换

```cpp
#include "model_converter.hpp"

// ONNX导出
ONNXExporter onnx;
onnx.add_input("input", {1, 3, 224, 224});
onnx.add_conv_node("conv1", "input", "weight", "output", {3,3}, {1,1}, {1,1,1,1});
onnx.export_to_file("model.onnx");

// TensorRT优化
TensorRTOptimizer trt(config);
trt.optimize_onnx_model("model.onnx", "model.engine");

// TFLite转换
TFLiteConverter tflite(config);
tflite.convert_from_onnx("model.onnx", "model.tflite");

// 统一转换
UnifiedModelConverter converter;
converter.batch_convert("model.onnx", formats, "output_dir");
```

### 5. 推理优化

```cpp
#include "inference_optimizer.hpp"

// 算子融合
OperatorFusion fusion;
auto fused = fusion.fuse_conv_bn(conv_w, conv_b, bn_w, bn_b, bn_mean, bn_var);

// 内存池
MemoryPool pool(100 * 1024 * 1024);
void* ptr = pool.allocate(size);
pool.deallocate(ptr);

// 并行推理
ParallelInference parallel(4);
parallel.submit_task(&task);
parallel.wait_all();

// 批处理推理
BatchInference batch(config);
batch.add_to_batch(input);
batch.execute_batch(inference_fn);

// 统一优化
InferenceOptimizer optimizer(config);
optimizer.optimize_model(ops);
auto output = optimizer.inference(input, inference_fn);
```

## 常用配置

### NAS配置

```cpp
OnceForAllNetwork::SearchSpace space;
space.depth_choices = {2, 3, 4};
space.width_choices = {3, 4, 6};
space.kernel_choices = {3, 5, 7};
space.num_stages = 5;
```

### 动态网络配置

```cpp
DynamicNetworkManager::DynamicConfig config;
config.enable_dynamic_depth = true;
config.enable_dynamic_width = true;
config.enable_early_exit = true;
config.target_skip_rate = 0.3f;
config.target_width_ratio = 0.75f;
```

### 硬件约束配置

```cpp
HardwareAwareCompressor::HardwareConstraints constraints;
constraints.max_latency_ms = 50.0f;
constraints.max_energy_mj = 500.0f;
constraints.max_memory_bytes = 512 * 1024 * 1024;
```

### 推理优化配置

```cpp
InferenceOptimizer::OptimizationConfig config;
config.enable_op_fusion = true;
config.enable_memory_pool = true;
config.enable_parallel = true;
config.enable_batching = true;
config.num_threads = 4;
config.max_batch_size = 32;
```

## 性能指标

| 技术 | 模型大小 | 推理速度 | 内存使用 | 能耗 |
|------|---------|---------|---------|------|
| NAS搜索 | -30~50% | +10~30% | -20~40% | -20~40% |
| 动态深度 | - | +20~40% | -10~30% | -30~50% |
| 动态宽度 | -20~40% | +10~20% | -20~40% | -20~30% |
| 算子融合 | - | +10~20% | -5~10% | -10~15% |
| 批处理 | - | +200~400% | +50~100% | - |

## 编译命令

```bash
# Windows
cd /f/xunlie/xunlie/backstage-master/HaLa/csrc/compression
./build.bat

# Linux/Mac
cd /f/xunlie/xunlie/backstage-master/HaLa/csrc/compression
./build.sh

# 运行测试
./build/test_extended_compression

# 运行示例
./build/examples_extended
```

## CMake集成

```cmake
# 在你的CMakeLists.txt中
find_package(HaLa REQUIRED)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE hala_compression)

# 设置C++标准
set_target_properties(my_app PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)
```

## 典型使用流程

### 移动端部署流程

```cpp
// 1. 搜索轻量级架构
OnceForAllNetwork ofa;
auto subnet = ofa.search_optimal_subnet(eval_fn, 1000000);

// 2. 应用动态网络
DynamicNetworkManager manager(config);

// 3. 转换为移动端格式
TFLiteConverter converter;
converter.set_quantization_type(QuantizationType::INT8_FULL);
converter.convert_from_onnx("model.onnx", "model.tflite");

// 4. 推理优化
InferenceOptimizer optimizer(config);
optimizer.optimize_model(ops);
```

### 边缘设备优化流程

```cpp
// 1. 硬件感知压缩
HardwareAwareCompressor compressor(constraints);
auto result = compressor.search_optimal_compression(compression_fn);

// 2. 动态推理
DynamicNetworkManager manager(config);
auto output = manager.process_layer(layer_idx, input, weights, shape);

// 3. 内存优化
MemoryOptimizer mem_optimizer(strategy);
auto usage = mem_optimizer.compute_layer_memory(batch, act_shape, weight_shape);
```

### 云端推理服务流程

```cpp
// 1. 算子融合
OperatorFusion fusion;
fusion.apply_all_fusions();

// 2. 批处理推理
BatchInference batch(config);
batch.execute_batch(inference_fn);

// 3. 并行推理
ParallelInference parallel(num_threads);
parallel.submit_batch(tasks);
```

## 调试技巧

### 1. 查看统计信息

```cpp
// 动态网络统计
auto stats = manager.get_stats();
std::cout << "Computation saved: " << stats.total_computation_saved << "\n";

// 内存统计
auto mem_stats = pool.get_stats();
std::cout << "Memory usage: " << mem_stats.current_usage << "\n";

// 优化统计
auto opt_stats = optimizer.get_stats();
std::cout << "Speedup: " << opt_stats.fusion_speedup << "x\n";
```

### 2. 性能分析

```cpp
// 延迟分析
auto bottlenecks = predictor.find_bottleneck_layers(layers, 0.1f);

// 能耗分析
auto comparison = energy_model.compare_configurations(
    baseline_energy, optimized_energy,
    baseline_accuracy, optimized_accuracy);

// 内存分析
auto report = mem_optimizer.generate_report(layer_memories);
```

### 3. 日志输出

```cpp
// 启用详细日志
std::cout << "Layer " << i << " executed: " << decision.execute << "\n";
std::cout << "Confidence: " << decision.confidence << "\n";
std::cout << "Savings: " << savings << "%\n";
```

## 常见问题

### Q1: 如何选择合适的压缩方法？

- 移动端: NAS + 量化 + TFLite
- 边缘设备: 动态网络 + 硬件感知
- 云端服务: 批处理 + 并行推理

### Q2: 如何平衡精度和速度？

- 使用硬件感知压缩器搜索最优配置
- 调整动态网络的阈值
- 使用早退机制处理简单样本

### Q3: 如何减少内存使用？

- 启用激活检查点
- 使用混合精度训练
- 应用梯度累积
- 使用内存池

### Q4: 如何提高推理速度？

- 启用算子融合
- 使用批处理推理
- 启用并行推理
- 应用动态网络

## 更多资源

- 详细文档: `EXTENDED_FEATURES.md`
- 实现总结: `IMPLEMENTATION_SUMMARY_EXTENDED.md`
- 代码示例: `examples_extended.cpp`
- 完整测试: `test_extended_compression.cpp`

## 联系方式

如有问题或建议，请查看项目文档或提交Issue。
