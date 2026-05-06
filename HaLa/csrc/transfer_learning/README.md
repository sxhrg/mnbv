# HaLa迁移学习和域适应模块

完整的迁移学习、域适应、零样本学习和持续学习实现。

## 目录结构

```
transfer_learning/
├── transfer_learning.h          # 迁移学习基础方法
├── transfer_learning.cpp
├── domain_adaptation.h          # 域适应方法
├── domain_adaptation.cpp
├── zero_shot_learning.h         # 零样本学习
├── zero_shot_learning.cpp
├── continual_learning.h         # 持续学习
├── continual_learning.cpp
├── applications.h               # 实际应用
├── applications.cpp
├── CMakeLists.txt
├── examples/                    # 示例程序
│   ├── basic_transfer.cpp
│   ├── continual_learning_demo.cpp
│   ├── applications_demo.cpp
│   └── CMakeLists.txt
└── README.md
```

## 功能特性

### 1. 迁移学习方法

#### Fine-tuning
- 冻结早期层
- 逐步解冻
- 自适应学习率
- 权重衰减

#### Feature Extraction
- 预训练特征提取
- 固定特征提取器
- 新分类器训练

#### Multi-task Learning
- 共享backbone
- 任务特定头
- 加权损失

#### Progressive Neural Networks
- 横向连接
- 任务列扩展
- 知识迁移

#### Learning Without Forgetting (LwF)
- 知识蒸馏
- 温度缩放
- 旧任务保持

### 2. 域适应方法

#### DANN (Domain-Adversarial Neural Network)
- 梯度反转层
- 域分类器
- 对抗训练
- 动态lambda调整

#### CORAL (Correlation Alignment)
- 协方差对齐
- 二阶统计匹配
- Deep CORAL变体

#### MMD (Maximum Mean Discrepancy)
- 核方法
- 分布距离度量
- 多核MMD
- Deep MMD

#### ADDA (Adversarial Discriminative Domain Adaptation)
- 两阶段训练
- 源域预训练
- 对抗域适应
- 独立编码器

#### CycleGAN域适应
- 循环一致性
- 图像到图像转换
- 身份损失
- 无配对训练

### 3. 零样本学习

#### 属性学习
- 属性预测
- 视觉-属性映射
- 最近邻分类

#### 语义嵌入
- 视觉嵌入
- 语义嵌入
- 兼容性函数
- Triplet loss

#### 生成模型方法 (f-CLSWGAN)
- 条件生成
- Wasserstein GAN
- 分类器辅助
- 合成特征生成

#### CADA-VAE
- 交叉对齐
- 变分自编码器
- 分布对齐
- 跨模态重构

#### Transductive ZSL
- 流形正则化
- 图构建
- 半监督学习

### 4. 持续学习

#### EWC (Elastic Weight Consolidation)
- Fisher信息矩阵
- 参数重要性
- 正则化约束
- Online EWC变体

#### Progressive Neural Networks
- 列扩展
- 横向连接
- 任务隔离

#### PackNet
- 网络修剪
- 权重打包
- 容量分配
- 迭代训练

#### Experience Replay
- 记忆缓冲区
- 样本回放
- 混合训练

#### GEM (Gradient Episodic Memory)
- 梯度约束
- 二次规划
- 任务记忆
- A-GEM变体

### 5. 实际应用

#### 跨域图像分类
- 合成到真实
- 不同数据集
- 多种适应方法

#### 跨语言NLP
- 多语言模型
- 语言对齐
- 零资源迁移
- 任务迁移

#### 医疗影像迁移
- 跨模态迁移 (CT/MRI/X-ray)
- 疾病诊断
- 病灶分割
- 注意力可视化

#### 工业缺陷检测
- 跨产品迁移
- 少样本学习
- 缺陷定位
- 热图生成

#### 跨域语音识别
- 清晰到噪声
- 口音适应
- 声学特征对齐

#### 视频动作识别
- 数据集迁移
- 时空特征
- 双流网络

#### 跨域情感分析
- 领域迁移
- 文本嵌入对齐
- 重要词提取

## 使用示例

### Fine-tuning示例

```cpp
#include "transfer_learning.h"

// 配置
FineTuner::Config config;
config.learning_rate = 0.001;
config.num_epochs = 10;
config.freeze_early_layers = true;
config.num_frozen_layers = 5;

// 创建fine-tuner
auto pretrained_model = load_pretrained_model("resnet50");
FineTuner finetuner(pretrained_model, config);

// 训练
finetuner.adapt(source_data, target_data);

// 预测
Tensor prediction = finetuner.predict(test_input);
```

### DANN域适应示例

```cpp
#include "domain_adaptation.h"

// 配置
DANN::Config config;
config.feature_dim = 256;
config.num_classes = 10;
config.lambda = 1.0;

// 创建DANN
DANN dann(config);

// 训练
dann.fit(source_data, source_labels, target_data);

// 预测
Tensor prediction = dann.predict(test_input);
```

### EWC持续学习示例

```cpp
#include "continual_learning.h"

// 配置
EWC::Config config;
config.lambda = 1000.0;
config.fisher_samples = 200;

// 创建EWC
auto model = create_model();
EWC ewc(model, config);

// 学习多个任务
ewc.learn_task(0, task1_data, task1_labels);
ewc.learn_task(1, task2_data, task2_labels);
ewc.learn_task(2, task3_data, task3_labels);

// 评估
double acc = ewc.evaluate(test_data, test_labels, task_id);
```

### 医疗影像迁移示例

```cpp
#include "applications.h"

// 配置
MedicalImageTransfer::Config config;
config.source_modality = MedicalImageTransfer::Modality::CT;
config.target_modality = MedicalImageTransfer::Modality::MRI;
config.use_domain_adaptation = true;

// 创建迁移模型
MedicalImageTransfer transfer(config);

// 训练
transfer.train(ct_images, ct_labels, mri_images, mri_labels);

// 诊断
auto diagnosis = transfer.diagnose(test_image);
std::cout << "Class: " << diagnosis.class_id << std::endl;
std::cout << "Confidence: " << diagnosis.confidence << std::endl;
```

### 工业缺陷检测示例

```cpp
#include "applications.h"

// 配置
IndustrialDefectDetection::Config config;
config.source_product = IndustrialDefectDetection::ProductType::PCB;
config.target_product = IndustrialDefectDetection::ProductType::FABRIC;
config.use_few_shot = true;
config.few_shot_samples = 5;

// 创建检测器
IndustrialDefectDetection detector(config);

// 训练
detector.train(pcb_images, pcb_labels, fabric_images, fabric_labels);

// 检测
auto result = detector.detect(test_image);
if (result.has_defect) {
    std::cout << "Defects found: " << result.defect_locations.size() << std::endl;
}
```

## 编译

```bash
mkdir build && cd build
cmake .. -DBUILD_EXAMPLES=ON
make -j8
```

## 运行示例

```bash
# 基础迁移学习
./bin/examples/basic_transfer

# 持续学习
./bin/examples/continual_learning_demo

# 应用示例
./bin/examples/applications_demo
```

## 核心算法

### DANN梯度反转

```
前向传播: h = GRL(f)  ->  h = f
反向传播: ∂L/∂f = -λ * ∂L/∂h
```

### EWC正则化

```
L(θ) = L_task(θ) + λ/2 * Σ F_i(θ_i - θ*_i)²

其中:
- F_i: Fisher信息矩阵对角元素
- θ*_i: 之前任务的最优参数
```

### CORAL损失

```
L_CORAL = 1/(4d²) * ||C_s - C_t||²_F

其中:
- C_s, C_t: 源域和目标域的协方差矩阵
- d: 特征维度
```

### MMD损失

```
MMD²(P, Q) = E[k(x,x')] + E[k(y,y')] - 2E[k(x,y)]

其中:
- x, x' ~ P (源域)
- y, y' ~ Q (目标域)
- k: 核函数
```

## 性能优化

1. **批处理**: 使用批处理加速训练
2. **特征缓存**: 缓存提取的特征
3. **混合精度**: 支持FP16训练
4. **并行化**: 多GPU训练支持
5. **增量学习**: 在线更新策略

## 理论基础

### 域适应理论
- Ben-David界
- H-divergence
- A-distance

### 迁移学习理论
- 任务相关性
- 负迁移避免
- 最优层选择

### 持续学习理论
- 灾难性遗忘
- 稳定性-可塑性困境
- 前向/后向迁移

## 参考文献

1. **DANN**: Ganin et al. "Domain-Adversarial Training of Neural Networks" (2016)
2. **CORAL**: Sun et al. "Deep CORAL: Correlation Alignment for Deep Domain Adaptation" (2016)
3. **MMD**: Long et al. "Learning Transferable Features with Deep Adaptation Networks" (2015)
4. **ADDA**: Tzeng et al. "Adversarial Discriminative Domain Adaptation" (2017)
5. **EWC**: Kirkpatrick et al. "Overcoming catastrophic forgetting in neural networks" (2017)
6. **GEM**: Lopez-Paz et al. "Gradient Episodic Memory for Continual Learning" (2017)
7. **Progressive NN**: Rusu et al. "Progressive Neural Networks" (2016)
8. **PackNet**: Mallya et al. "PackNet: Adding Multiple Tasks to a Single Network" (2018)

## 贡献

欢迎提交问题和改进建议。

## 许可证

MIT License
