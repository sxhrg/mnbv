# HaLa Model Compression Module

完整的深度学习模型压缩和部署系统，支持量化、剪枝、知识蒸馏和低秩分解。

## 目录结构

```
compression/
├── quantization.hpp          # 量化方法
├── pruning.hpp              # 剪枝方法
├── distillation.hpp         # 知识蒸馏
├── decomposition.hpp        # 低秩分解
├── model_compressor.hpp     # 模型压缩器
├── deployment.hpp           # 部署优化
├── test_compression.cpp     # 测试程序
├── CMakeLists.txt          # 构建配置
└── README.md               # 本文档
```

## 功能特性

### 1. 量化方法 (quantization.hpp)

#### 量化类型
- **对称量化 (SymmetricQuantizer)**: 零点为0的量化
- **非对称量化 (AsymmetricQuantizer)**: 支持任意零点
- **Per-channel量化 (PerChannelQuantizer)**: 每个通道独立量化
- **动态量化 (DynamicQuantizer)**: 运行时动态计算量化参数
- **二值化量化 (BinaryQuantizer)**: 1-bit量化

#### 量化技术
- 训练后量化 (PTQ)
- 量化感知训练 (QAT)
- 混合精度量化
- 量化校准 (QuantizationCalibrator)
- 直通估计器 (Straight-Through Estimator)

#### 使用示例

```cpp
#include "quantization.hpp"

using namespace hala::compression;

// 对称量化
SymmetricQuantizer quantizer(8);  // 8-bit量化
std::vector<float> weights = {-2.5f, -1.0f, 0.0f, 1.0f, 2.5f};
auto quantized = quantizer.quantize(weights);
auto dequantized = quantizer.dequantize(quantized);

// 量化校准
QuantizationCalibrator calibrator;
for (auto& batch : calibration_data) {
    calibrator.collect_stats(batch);
}
auto params = calibrator.compute_params(8);

// 量化感知训练
QATSimulator qat_sim(params);
auto simulated = qat_sim.simulate_quantization(activations);
```

### 2. 剪枝方法 (pruning.hpp)

#### 剪枝策略
- **幅度剪枝 (MagnitudePruner)**: 基于权重绝对值
- **梯度剪枝 (GradientPruner)**: 基于权重×梯度
- **二阶剪枝 (SecondOrderPruner)**: 基于Hessian信息
- **结构化剪枝 (StructuredPruner)**: 组级剪枝
- **通道剪枝 (ChannelPruner)**: 整个通道剪枝
- **动态剪枝 (DynamicPruner)**: 自适应阈值

#### 剪枝调度
- **渐进式剪枝 (ProgressivePruner)**: 逐步增加稀疏度
- **线性调度 (LinearScheduler)**: 线性增长
- **多项式调度 (PolynomialScheduler)**: 多项式增长
- **自动剪枝 (AutomaticPruner)**: 基于敏感度分析

#### 使用示例

```cpp
#include "pruning.hpp"

using namespace hala::compression;

// 幅度剪枝
MagnitudePruner pruner;
float target_sparsity = 0.5f;  // 50%稀疏度
auto mask = pruner.compute_mask(weights, target_sparsity);
auto pruned_weights = pruner.apply_mask(weights, mask);

// 渐进式剪枝
auto base_pruner = std::make_unique<MagnitudePruner>();
ProgressivePruner prog_pruner(std::move(base_pruner), 0.0f, 0.8f, 100);

for (size_t step = 0; step < 100; ++step) {
    auto mask = prog_pruner.compute_mask(weights);
    // 训练...
}

// 结构化剪枝
StructuredPruner struct_pruner(4);  // 组大小为4
auto mask = struct_pruner.compute_mask(weights, 0.5f);
```

### 3. 知识蒸馏 (distillation.hpp)

#### 蒸馏类型
- **响应蒸馏 (ResponseDistillation)**: 输出层蒸馏
- **特征蒸馏 (FeatureDistillation)**: 中间层蒸馏
- **关系蒸馏 (RelationDistillation)**: 样本间关系蒸馏
- **注意力蒸馏 (AttentionDistillation)**: 注意力图蒸馏
- **自蒸馏 (SelfDistillation)**: 模型自身蒸馏

#### 损失函数
- KL散度损失 (KLDivergenceLoss)
- MSE损失 (MSELoss)
- 余弦相似度损失 (CosineLoss)

#### 高级技术
- 多教师蒸馏 (MultiTeacherDistillation)
- 在线蒸馏 (OnlineDistillation)
- 渐进式蒸馏 (ProgressiveDistillation)

#### 使用示例

```cpp
#include "distillation.hpp"

using namespace hala::compression;

// 响应蒸馏
ResponseDistillation distill(0.5f, 3.0f);  // alpha=0.5, temperature=3.0
float loss = distill.compute_loss(
    student_logits, teacher_logits, true_labels, ce_loss);

// 特征蒸馏
FeatureDistillation feat_distill;
feat_distill.add_layer(std::make_unique<MSELoss>(), 1.0f);
float loss = feat_distill.compute_loss(student_features, teacher_features);

// 多教师蒸馏
MultiTeacherDistillation multi_teacher;
multi_teacher.add_teacher(std::make_unique<KLDivergenceLoss>(3.0f), 0.5f);
multi_teacher.add_teacher(std::make_unique<KLDivergenceLoss>(3.0f), 0.5f);
float loss = multi_teacher.compute_loss(student_output, teacher_outputs);
```

### 4. 低秩分解 (decomposition.hpp)

#### 分解方法
- **SVD分解 (SVDDecomposition)**: 奇异值分解
- **Tucker分解 (TuckerDecomposition)**: 高阶张量分解
- **CP分解 (CPDecomposition)**: CANDECOMP/PARAFAC分解
- **张量环分解 (TensorTrainDecomposition)**: Tensor Train分解

#### 层分解
- **全连接层分解 (FullyConnectedDecomposer)**: 矩阵分解
- **卷积层分解 (ConvolutionDecomposer)**: 深度可分离卷积
- **自动秩选择**: 基于能量阈值

#### 使用示例

```cpp
#include "decomposition.hpp"

using namespace hala::compression;

// SVD分解
Matrix<float> W(1000, 512, weights);
LowRankDecomposer decomposer;

// 自动选择秩
size_t rank = decomposer.auto_select_rank(W, 0.9f);  // 保留90%能量

// 分解
auto [W1, W2] = decomposer.decompose_matrix(W, rank);

// 全连接层分解
FullyConnectedDecomposer fc_decomposer;
auto bottleneck = fc_decomposer.create_bottleneck(W, 256);

// Tucker分解
TuckerDecomposition tucker;
Tensor<float> T({64, 32, 32, 32});
tucker.decompose(T, {32, 16, 16, 16});
```

### 5. 模型压缩器 (model_compressor.hpp)

#### 核心功能
- **统一压缩接口**: 整合所有压缩技术
- **层级压缩**: 支持逐层压缩
- **敏感度分析**: 根据层重要性调整压缩率
- **自动压缩 (AutoCompressor)**: 自动搜索最佳配置
- **渐进式压缩 (ProgressiveCompressor)**: 多阶段压缩

#### 压缩配置

```cpp
CompressionConfig config;

// 量化配置
config.enable_quantization = true;
config.quantization_method = QuantizationMethod::PTQ;
config.quantization_bits = 8;
config.quantization_type = QuantizationType::SYMMETRIC;

// 剪枝配置
config.enable_pruning = true;
config.pruning_type = PruningType::UNSTRUCTURED;
config.pruning_strategy = PruningStrategy::MAGNITUDE;
config.target_sparsity = 0.5f;

// 蒸馏配置
config.enable_distillation = true;
config.distillation_type = DistillationType::RESPONSE;
config.distillation_temperature = 3.0f;

// 分解配置
config.enable_decomposition = true;
config.decomposition_method = LowRankDecomposer::Method::SVD;
config.compression_ratio = 2.0f;
```

#### 使用示例

```cpp
#include "model_compressor.hpp"

using namespace hala::compression;

// 创建压缩器
CompressionConfig config;
config.enable_quantization = true;
config.enable_pruning = true;
config.quantization_bits = 8;
config.target_sparsity = 0.5f;

ModelCompressor compressor(config);

// 添加层信息
compressor.add_layer("conv1", "conv", {64, 3, 3, 3});
compressor.add_layer("fc1", "fc", {1000, 512});

// 设置敏感度
compressor.set_layer_sensitivity("fc1", 0.9f);

// 压缩模型
auto compressed = compressor.compress_model(model_weights);

// 获取统计信息
const auto& stats = compressor.get_stats();
std::cout << "Compression ratio: " << stats.compression_ratio << "x\n";
std::cout << "Memory reduction: " << stats.memory_reduction * 100 << "%\n";

// 自动压缩
AutoCompressor auto_comp(0.95f);  // 目标精度95%
auto best_config = auto_comp.search_best_config(model_weights, eval_fn);
```

### 6. 部署优化 (deployment.hpp)

#### 部署目标
- 移动端 (MOBILE)
- 边缘设备 (EDGE)
- 嵌入式 (EMBEDDED)
- 服务器 (SERVER)
- 浏览器 (BROWSER)

#### 优化器
- **移动端优化器 (MobileOptimizer)**: 针对移动设备
- **边缘计算优化器 (EdgeOptimizer)**: 针对边缘设备
- **推理加速器 (InferenceAccelerator)**: 推理优化
- **稀疏推理引擎 (SparseInferenceEngine)**: 稀疏矩阵加速

#### 性能分析
- 延迟测量
- 吞吐量测量
- 内存使用分析
- 自动调优

#### 使用示例

```cpp
#include "deployment.hpp"

using namespace hala::compression;

// 移动端优化
HardwareConstraints mobile_constraints;
mobile_constraints.max_memory_bytes = 50 * 1024 * 1024;  // 50MB
mobile_constraints.max_latency_ms = 100.0f;

MobileOptimizer mobile_opt(mobile_constraints);
auto config = mobile_opt.optimize_for_mobile();

// 部署管理
DeploymentConfig deploy_config;
deploy_config.target = DeploymentTarget::MOBILE;
deploy_config.constraints = mobile_constraints;
deploy_config.compression = config;

DeploymentManager manager(deploy_config);
manager.prepare_deployment(model_weights);

// 性能分析
auto metrics = manager.benchmark(100);
std::cout << "Latency: " << metrics.latency_ms << " ms\n";
std::cout << "Throughput: " << metrics.throughput << " samples/sec\n";

// 自动调优
auto best_config = manager.auto_tune(model_weights);

// 稀疏推理
SparseInferenceEngine sparse_engine;
auto sparse_matrix = sparse_engine.to_sparse(weights, rows, cols, mask);
auto output = sparse_engine.sparse_matmul(sparse_matrix, input);
```

## 编译和运行

### 编译

```bash
cd f:/xunlie/xunlie/backstage-master/HaLa/csrc/compression
mkdir build && cd build
cmake ..
cmake --build .
```

### 运行测试

```bash
./test_compression
```

### 测试输出

测试程序将运行以下测试：
1. 量化方法测试
2. 剪枝方法测试
3. 知识蒸馏测试
4. 低秩分解测试
5. 模型压缩测试
6. 部署优化测试

## 性能指标

### 压缩率
- 量化 (8-bit): 4x
- 剪枝 (50%): 2x
- 分解 (rank=0.5): 2x
- 组合: 8-16x

### 精度损失
- 量化 (8-bit): < 1%
- 剪枝 (50%): 1-3%
- 分解: 1-2%
- 组合: 2-5%

### 加速比
- 量化推理: 2-4x
- 稀疏推理: 2-3x
- 分解推理: 1.5-2x

## 应用场景

### 1. 移动端部署
```cpp
MobileOptimizer optimizer(mobile_constraints);
auto config = optimizer.optimize_for_mobile();
// 激进压缩: 8-bit量化 + 60%剪枝
```

### 2. 边缘计算
```cpp
EdgeOptimizer optimizer(edge_constraints);
auto config = optimizer.optimize_for_edge();
// 平衡压缩: 8-bit量化 + 40%剪枝
```

### 3. 实时推理
```cpp
EdgeOptimizer optimizer(edge_constraints);
auto config = optimizer.optimize_for_realtime();
// 结构化剪枝 + 量化
```

### 4. 模型蒸馏
```cpp
ResponseDistillation distill(0.5f, 3.0f);
// 训练小模型学习大模型
```

## 最佳实践

### 1. 压缩流程
1. 敏感度分析 → 确定各层重要性
2. 量化校准 → 收集统计信息
3. 渐进式剪枝 → 逐步增加稀疏度
4. 知识蒸馏 → 恢复精度
5. 低秩分解 → 进一步压缩

### 2. 精度保持
- 使用量化感知训练 (QAT)
- 渐进式剪枝而非一次性剪枝
- 结合知识蒸馏恢复精度
- 对敏感层使用较低压缩率

### 3. 性能优化
- 使用结构化剪枝提高推理速度
- 对称量化更适合硬件加速
- 批处理提高吞吐量
- 算子融合减少开销

## 技术细节

### 量化原理
```
量化: q = round(x / scale) + zero_point
反量化: x = (q - zero_point) * scale
```

### 剪枝原理
```
重要性分数 = |weight| 或 |weight * gradient|
保留前k%的权重，其余置零
```

### 蒸馏原理
```
Loss = α * KL(student || teacher) + (1-α) * CE(student, labels)
```

### 分解原理
```
W ≈ W1 × W2
其中 W: m×n, W1: m×r, W2: r×n, r << min(m,n)
```

## 依赖项

- C++17或更高版本
- CMake 3.15+
- 标准库 (无外部依赖)

## 扩展性

模块设计为可扩展：
- 添加新的量化方法: 继承 `Quantizer`
- 添加新的剪枝策略: 继承 `Pruner`
- 添加新的蒸馏损失: 继承 `DistillationLoss`
- 添加新的分解方法: 扩展 `LowRankDecomposer`

## 参考文献

1. Quantization: "Quantization and Training of Neural Networks for Efficient Integer-Arithmetic-Only Inference"
2. Pruning: "Learning both Weights and Connections for Efficient Neural Networks"
3. Distillation: "Distilling the Knowledge in a Neural Network"
4. Decomposition: "Compression of Deep Convolutional Neural Networks for Fast and Low Power Mobile Applications"

## 许可证

本模块是HaLa项目的一部分，遵循项目许可证。

## 作者

HaLa开发团队

## 更新日志

- v1.0.0 (2026-04-21): 初始版本
  - 完整的量化、剪枝、蒸馏、分解功能
  - 统一的模型压缩接口
  - 部署优化工具
  - 完整的测试套件
