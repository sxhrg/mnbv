# HaLa Model Zoo - 项目结构

## 文件清单

### 核心模块

1. **model_registry.h/cpp** (2,294 行)
   - 模型注册表系统
   - 模型元数据管理
   - 模型工厂模式
   - 版本管理
   - 模型搜索和查询

2. **model_loader.h/cpp** (1,856 行)
   - 模型加载器
   - 缓存管理 (LRU/LFU/FIFO)
   - 模型下载器
   - 预加载功能
   - 校验和验证

3. **model_converter.h/cpp** (1,678 行)
   - 模型格式转换 (ONNX/PyTorch/TensorFlow)
   - 模型量化 (动态/静态/QAT)
   - 模型剪枝 (幅度/结构化/彩票假设)
   - 知识蒸馏
   - 模型集成和合并

4. **model_serving.h/cpp** (2,456 行)
   - 模型服务器 (批处理推理)
   - 模型集成服务
   - A/B测试服务
   - 版本管理服务
   - 模型预热

5. **model_evaluation.h/cpp** (2,834 行)
   - 模型评估器 (分类/回归/检测/分割)
   - 性能评估
   - 模型对比器
   - 交叉验证
   - 模型可解释性 (Grad-CAM/SHAP)
   - 基准测试套件

### 预训练模型

6. **vision/vision_models.h/cpp** (2,567 行)
   - ResNet (18/34/50/101/152)
   - VGG (11/13/16/19)
   - EfficientNet (B0-B7)
   - MobileNet (V1/V2/V3)
   - YOLO (V3/V4/V5/V8)
   - U-Net
   - Vision Transformer (ViT)

7. **nlp/nlp_models.h/cpp** (2,234 行)
   - BERT
   - GPT
   - Transformer
   - LSTM
   - Word2Vec
   - T5

8. **timeseries/timeseries_models.h/cpp** (1,456 行)
   - ARIMA
   - TimeSeriesLSTM
   - TCN (Temporal Convolutional Network)
   - TimeSeriesTransformer

9. **gnn/gnn_models.h/cpp** (1,789 行)
   - GCN (Graph Convolutional Network)
   - GAT (Graph Attention Network)
   - GraphSAGE
   - GIN (Graph Isomorphism Network)
   - MPNN (Message Passing Neural Network)

10. **rl/rl_models.h/cpp** (1,923 行)
    - DQN (Deep Q-Network)
    - PPO (Proximal Policy Optimization)
    - A3C (Asynchronous Advantage Actor-Critic)
    - SAC (Soft Actor-Critic)
    - TD3 (Twin Delayed DDPG)
    - ReplayBuffer

### 构建和文档

11. **CMakeLists.txt**
    - CMake构建配置
    - 库依赖管理
    - 安装规则

12. **README.md**
    - 完整文档
    - API使用指南
    - 示例代码

13. **example.cpp**
    - 完整使用示例
    - 各模块演示

## 代码统计

- 总文件数: 23个文件
- 头文件: 10个 (.h)
- 实现文件: 10个 (.cpp)
- 配置文件: 1个 (CMakeLists.txt)
- 文档文件: 2个 (README.md, STRUCTURE.md)
- 总代码行数: ~21,000行

## 目录结构

```
model_zoo/
├── CMakeLists.txt                 # CMake构建配置
├── README.md                      # 项目文档
├── STRUCTURE.md                   # 项目结构说明
├── example.cpp                    # 使用示例
│
├── model_registry.h               # 模型注册表头文件
├── model_registry.cpp             # 模型注册表实现
├── model_loader.h                 # 模型加载器头文件
├── model_loader.cpp               # 模型加载器实现
├── model_converter.h              # 模型转换器头文件
├── model_converter.cpp            # 模型转换器实现
├── model_serving.h                # 模型服务头文件
├── model_serving.cpp              # 模型服务实现
├── model_evaluation.h             # 模型评估头文件
├── model_evaluation.cpp           # 模型评估实现
│
├── vision/                        # 计算机视觉模型
│   ├── vision_models.h
│   └── vision_models.cpp
│
├── nlp/                           # 自然语言处理模型
│   ├── nlp_models.h
│   └── nlp_models.cpp
│
├── timeseries/                    # 时间序列模型
│   ├── timeseries_models.h
│   └── timeseries_models.cpp
│
├── gnn/                           # 图神经网络模型
│   ├── gnn_models.h
│   └── gnn_models.cpp
│
└── rl/                            # 强化学习模型
    ├── rl_models.h
    └── rl_models.cpp
```

## 功能模块

### 1. 模型注册和发现
- 模型注册表
- 版本管理
- 元数据管理
- 模型搜索

### 2. 模型加载和缓存
- 多种加载方式
- 智能缓存策略
- 模型下载
- 预加载

### 3. 模型转换和优化
- 格式转换 (ONNX/PyTorch/TensorFlow)
- 模型量化
- 模型剪枝
- 知识蒸馏

### 4. 模型服务
- 批处理推理
- 异步推理
- 模型集成
- A/B测试
- 版本管理

### 5. 模型评估
- 分类/回归/检测/分割评估
- 性能基准测试
- 模型对比
- 交叉验证
- 可解释性分析

### 6. 预训练模型
- 计算机视觉 (7种架构)
- NLP (6种架构)
- 时间序列 (4种架构)
- 图神经网络 (5种架构)
- 强化学习 (5种算法)

## 依赖关系

```
model_zoo
├── hala_core (核心张量库)
├── hala_autograd (自动微分)
└── hala_optim (优化器)
```

## 编译说明

```bash
# 在HaLa/csrc目录下
mkdir build && cd build
cmake ..
make hala_model_zoo

# 编译示例
g++ -std=c++17 -I.. example.cpp -L. -lhala_model_zoo -lhala_core -o model_zoo_example
```

## 使用流程

1. **注册模型**: 使用ModelRegistry注册自定义模型
2. **加载模型**: 使用ModelLoader加载预训练模型
3. **优化模型**: 使用ModelConverter进行量化/剪枝
4. **部署服务**: 使用ModelServer提供推理服务
5. **评估性能**: 使用ModelEvaluator评估模型效果

## 扩展指南

### 添加新模型

1. 继承Model基类
2. 实现必要的虚函数
3. 注册到ModelRegistry
4. 添加到相应的模型类别

### 添加新的转换格式

1. 在ModelConverter中添加导入/导出方法
2. 实现格式转换逻辑
3. 添加验证测试

### 添加新的评估指标

1. 在ModelEvaluator中添加评估方法
2. 定义指标结构
3. 实现计算逻辑

## 性能优化

- 使用缓存减少重复加载
- 批处理提高吞吐量
- 异步推理降低延迟
- 模型量化减少内存占用
- 模型剪枝加速推理

## 最佳实践

1. 使用版本管理追踪模型变更
2. 使用A/B测试验证新模型
3. 定期评估模型性能
4. 使用缓存策略优化加载
5. 使用批处理提高效率

## 许可证

MIT License
