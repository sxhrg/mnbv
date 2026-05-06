# HaLa实验管理和追踪系统

完整的机器学习实验管理和追踪系统，支持实验版本控制、指标追踪、参数管理、结果分析和分布式训练。

## 功能特性

### 1. 实验管理
- **实验创建和配置**: 灵活的实验定义和配置管理
- **实验版本控制**: 自动版本管理和实验继承
- **实验复现**: 完整记录实验配置以支持复现
- **实验对比**: 多实验对比和性能分析

### 2. 指标追踪
- **训练指标记录**: loss、accuracy等标量指标
- **验证指标记录**: 验证集性能追踪
- **自定义指标**: 支持向量、矩阵、文本等多种类型
- **实时监控**: 实时指标更新和可视化

### 3. 参数追踪
- **超参数记录**: 自动记录所有超参数
- **模型配置**: 模型架构和配置信息
- **数据集信息**: 数据集元数据记录
- **环境信息**: 运行环境和依赖版本

### 4. 结果管理
- **模型检查点**: 自动保存训练检查点
- **最佳模型保存**: 基于指标的最佳模型选择
- **结果可视化**: 学习曲线、对比图表等
- **报告生成**: 自动生成实验报告

### 5. 集成支持
- **TensorBoard集成**: 与TensorBoard无缝集成
- **MLflow集成**: 支持MLflow追踪服务器
- **Weights & Biases集成**: W&B云端追踪
- **自定义后端**: 可扩展的后端接口

### 6. 实验分析
- **参数重要性分析**: 评估参数对结果的影响
- **学习曲线分析**: 过拟合检测、收敛分析
- **模型对比**: 统计显著性测试
- **异常检测**: 自动检测训练异常

### 7. 分布式支持
- **分布式训练**: 支持多GPU/多节点训练
- **指标聚合**: 自动聚合分布式指标
- **同步机制**: 实验状态同步
- **多后端支持**: NCCL、Gloo、MPI

## 文件结构

```
experiments/
├── experiment.h              # 实验核心类
├── experiment.cpp
├── tracker.h                 # 实验追踪器
├── tracker.cpp
├── backends.h                # 存储后端
├── backends.cpp
├── analysis.h                # 实验分析工具
├── analysis.cpp
├── distributed.h             # 分布式支持
├── distributed.cpp
├── experiments.py            # Python绑定
├── examples.py               # 使用示例
├── test_experiments.cpp      # 测试程序
└── README.md                 # 本文件
```

## 快速开始

### C++ 使用

```cpp
#include "experiment.h"
#include "tracker.h"

using namespace hala::experiments;

// 创建实验
auto exp = create_experiment("my_experiment", "实验描述");
set_experiment(exp);

// 设置参数
log_params({
    {"learning_rate", 0.001},
    {"batch_size", 32},
    {"epochs", 100}
});

// 启动实验
exp->start();

// 训练循环
for (int epoch = 0; epoch < 100; ++epoch) {
    // 训练...
    double loss = train_one_epoch();
    double acc = evaluate();

    // 记录指标
    log_metrics({
        {"train_loss", loss},
        {"val_accuracy", acc}
    }, epoch);

    // 保存检查点
    if (epoch % 10 == 0) {
        exp->log_checkpoint("checkpoint.pth", epoch, {{"loss", loss}});
    }
}

// 完成实验
exp->finish();
```

### Python 使用

```python
from experiments import *

# 创建实验
exp = create_experiment("my_experiment", "实验描述")
set_experiment(exp)

# 设置参数
log_params({
    'learning_rate': 0.001,
    'batch_size': 32,
    'epochs': 100
})

# 启动实验
exp.start()

# 训练循环
for epoch in range(100):
    # 训练...
    loss = train_one_epoch()
    acc = evaluate()

    # 记录指标
    log_metrics({
        'train_loss': loss,
        'val_accuracy': acc
    }, step=epoch)

    # 保存检查点
    if epoch % 10 == 0:
        exp.log_checkpoint(f'checkpoint_{epoch}.pth', epoch, {'loss': loss})

# 完成实验
exp.finish()
```

### PyTorch 集成

```python
import torch
import torch.nn as nn
from experiments import *

# 创建实验
exp = create_experiment("pytorch_training")
set_experiment(exp)

# 定义模型
model = MyModel()
watch_model(exp, model)

# 设置参数
log_params({
    'learning_rate': 0.001,
    'optimizer': 'adam'
})

# 创建回调
callback = ExperimentCallback(exp)

# 训练
exp.start()
for epoch in range(epochs):
    # 训练...
    metrics = {'loss': loss, 'accuracy': acc}
    callback.on_epoch_end(epoch, metrics)

exp.finish()
```

## 后端配置

### 本地文件后端

```cpp
auto backend = std::make_shared<LocalFileBackend>("./experiments");
ExperimentTracker::instance().add_backend("local", backend);
ExperimentTracker::instance().set_active_backend("local");
```

### TensorBoard后端

```cpp
auto backend = std::make_shared<TensorBoardBackend>("./runs");
ExperimentTracker::instance().add_backend("tensorboard", backend);
```

### MLflow后端

```cpp
auto backend = std::make_shared<MLflowBackend>("http://localhost:5000");
ExperimentTracker::instance().add_backend("mlflow", backend);
```

## 实验分析

### 统计分析

```cpp
ExperimentAnalyzer analyzer;

// 计算统计信息
auto stats = analyzer.compute_statistics(values);
std::cout << "Mean: " << stats.mean << std::endl;
std::cout << "Std: " << stats.std << std::endl;

// 分析指标
auto metric_stats = analyzer.analyze_metric(exp_id, "loss");
```

### 学习曲线分析

```cpp
// 提取学习曲线
auto curve = analyzer.extract_learning_curve(exp_id, "train_loss", "val_loss");

// 检测过拟合
bool overfitting = analyzer.detect_overfitting(curve, 0.1);

// 估计收敛步数
double convergence = analyzer.estimate_convergence_step(curve, 0.01);
```

### 实验对比

```cpp
// 对比多个实验
std::vector<std::string> exp_ids = {"exp1", "exp2", "exp3"};
auto comparison = analyzer.compare_experiments(exp_ids);

// 找到最佳实验
std::string best = analyzer.find_best_experiment(exp_ids, "accuracy", true);

// 统计显著性测试
bool significant = analyzer.is_significantly_different("exp1", "exp2", "accuracy");
```

## 可视化

### 生成学习曲线

```cpp
VisualizationGenerator viz;

// 生成学习曲线图
viz.generate_learning_curve_plot(curve, "learning_curve.csv");

// 生成对比图
viz.generate_comparison_plot(comparison, "accuracy", "comparison.csv");

// 生成HTML报告
viz.generate_html_report(exp_ids, "report.html");
```

### 报告生成

```cpp
ReportGenerator reporter;
reporter.set_format("markdown");

// 生成实验报告
std::string report = reporter.generate_experiment_report(exp_id);

// 生成对比报告
std::string comparison_report = reporter.generate_comparison_report(exp_ids, "accuracy");
```

## 分布式训练

### 配置分布式环境

```cpp
DistributedConfig config;
config.role = DistributedRole::MASTER;
config.rank = 0;
config.world_size = 4;
config.master_addr = "localhost";
config.master_port = 29500;
config.backend = "nccl";

init_distributed(config);
```

### 分布式指标记录

```cpp
auto manager = DistributedTracker::instance().get_manager();

// 记录分布式指标（自动聚合）
manager->log_metric_distributed("loss", local_loss, step);

// 手动聚合
double avg_loss = manager->reduce_metric(local_loss, "mean");

// 同步
manager->barrier();
```

## 编译和测试

### 编译

```bash
# 编译测试程序
g++ -std=c++17 -o test_experiments test_experiments.cpp \
    experiment.cpp tracker.cpp backends.cpp analysis.cpp distributed.cpp \
    -ljsoncpp -lpthread

# 运行测试
./test_experiments
```

### Python测试

```bash
# 运行示例
python examples.py
```

## 设计特点

1. **轻量级**: 最小化依赖，易于集成
2. **可扩展**: 插件式后端架构
3. **高性能**: 批量操作和异步写入
4. **类型安全**: 使用std::any支持任意类型参数
5. **线程安全**: 支持多线程并发记录
6. **分布式友好**: 原生支持分布式训练场景

## 依赖项

- C++17或更高版本
- jsoncpp (用于JSON序列化)
- pthread (用于多线程)
- Python 3.6+ (Python绑定)

## 最佳实践

1. **始终设置实验名称和描述**: 便于后续查找和理解
2. **记录所有超参数**: 确保实验可复现
3. **使用标签分类实验**: 便于过滤和对比
4. **定期保存检查点**: 防止训练中断导致数据丢失
5. **使用批量操作**: 提高大量指标记录的性能
6. **分布式训练只在master记录**: 避免重复记录

## 许可证

本项目是HaLa框架的一部分。
