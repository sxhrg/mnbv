# HaLa 模型解释和可视化工具

完整的深度学习模型可解释性、可视化和调试工具集。

## 目录结构

```
interpretability/
├── feature_importance.h/cpp      # 特征重要性分析
├── model_visualization.h/cpp     # 模型可视化工具
├── explainer.h/cpp               # 解释方法
├── debug_tools.h/cpp             # 调试工具
├── interactive_tools.h           # 交互式工具
├── adversarial.h                 # 对抗性分析
└── README.md                     # 本文档
```

## 功能模块

### 1. 特征重要性分析 (feature_importance.h)

#### 排列重要性
```cpp
#include "interpretability/feature_importance.h"

using namespace hala::interpretability;

// 创建排列重要性计算器
PermutationImportance perm_imp(10, 42);  // 10次重复，随机种子42

// 定义评分函数
auto score_func = [](const std::vector<std::vector<double>>& X,
                     const std::vector<double>& y) {
    // 返回模型分数（如准确率、R²等）
    return compute_accuracy(X, y);
};

// 计算特征重要性
auto importance = perm_imp.compute(X, y, score_func, feature_names);

// 获取排序后的特征
auto sorted_indices = importance.get_sorted_indices();

// 导出为JSON
std::string json = importance.to_json();
```

#### SHAP值
```cpp
// 创建SHAP解释器
SHAPExplainer shap(SHAPExplainer::ExplainerType::KERNEL);

// 计算SHAP值
auto shap_values = shap.compute_shap_values(X, model_predict, background_data);

// 计算全局特征重要性
auto global_importance = shap.compute_global_importance(shap_values, feature_names);
```

#### LIME解释
```cpp
// 创建LIME解释器
LIMEExplainer lime(5000, 0.25);  // 5000个样本，核宽度0.25

// 解释单个样本
auto explanation = lime.explain_instance(x, model_predict, feature_names, 10);

// 批量解释
auto explanations = lime.explain_instances(X, model_predict, feature_names, 10);
```

#### 集成梯度
```cpp
// 创建集成梯度计算器
IntegratedGradients ig(50);  // 50步

// 计算集成梯度
auto attributions = ig.compute(x, model_predict, gradient_func, baseline);

// 批量计算
auto batch_attributions = ig.compute_batch(X, model_predict, gradient_func, baseline);
```

#### 注意力可视化
```cpp
// 创建注意力可视化器
AttentionVisualizer attn_vis;

// 提取注意力权重
auto attention = attn_vis.extract_attention(attention_matrices, tokens);

// 计算统计信息
auto stats = attn_vis.compute_statistics(attention);

// 生成热图数据
std::string heatmap_json = attn_vis.generate_heatmap_json(attention, 0, 0);

// 聚合多头注意力
auto aggregated = attn_vis.aggregate_heads(attention, "mean");
```

### 2. 模型可视化 (model_visualization.h)

#### 网络结构可视化
```cpp
NetworkVisualizer net_vis;

// 构建网络图
NetworkVisualizer::NetworkGraph graph = net_vis.build_graph(layers, connections);

// 导出为DOT格式（Graphviz）
std::string dot = net_vis.export_to_dot(graph);

// 导出为JSON
std::string json = net_vis.export_to_json(graph);

// 计算网络统计
auto stats = net_vis.compute_statistics(graph);
```

#### 激活可视化
```cpp
ActivationVisualizer act_vis;

// 记录激活
act_vis.record_activation("layer1", activations);

// 获取统计信息
auto stats = act_vis.get_statistics("layer1");

// 生成直方图
auto histogram = act_vis.get_histogram("layer1", 50);

// 获取激活图
auto activation_maps = act_vis.get_activation_maps("layer1", 0);

// 导出为JSON
std::string json = act_vis.export_to_json("layer1");
```

#### 梯度可视化
```cpp
GradientVisualizer grad_vis;

// 记录梯度
grad_vis.record_gradient("layer1", gradients);

// 获取梯度统计
auto stats = grad_vis.get_statistics("layer1");

// 检查梯度健康状况
auto health = grad_vis.check_gradient_health(1e-7, 1e3);

// 生成梯度流图
std::string flow_plot = grad_vis.generate_gradient_flow_plot();
```

#### 特征图可视化
```cpp
FeatureMapVisualizer fm_vis;

// 提取特征图
auto feature_map = fm_vis.extract_feature_maps("conv1", activations);

// 选择最活跃的通道
auto top_channels = fm_vis.select_top_channels(feature_map, 16);

// 创建特征网格
auto grid = fm_vis.create_feature_grid(feature_map, top_channels, 4);

// 归一化用于显示
auto normalized = fm_vis.normalize_for_display(grid);
```

#### 决策边界可视化
```cpp
DecisionBoundaryVisualizer db_vis;

// 计算2D决策边界
auto boundary = db_vis.compute_2d_boundary(predict_func, X, y, 0, 1, 100);

// 导出为JSON
std::string json = db_vis.export_boundary_json(boundary);

// 计算边界复杂度
double complexity = db_vis.compute_boundary_complexity(boundary);
```

### 3. 解释方法 (explainer.h)

#### 局部解释
```cpp
LocalExplainer local_exp;

// 解释单个预测
auto explanation = local_exp.explain_prediction(x, model_predict, feature_names, baseline);

// 生成报告
std::string report = local_exp.generate_report(explanation);

// 可视化解释
std::string viz = local_exp.visualize_explanation(explanation);
```

#### 全局解释
```cpp
GlobalExplainer global_exp;

// 解释整个模型
auto explanation = global_exp.explain_model(X, y, model_predict, feature_names);

// 分析特征交互
auto interactions = global_exp.analyze_feature_interactions(X, model_predict);

// 计算部分依赖
auto pd = global_exp.compute_partial_dependence(X, model_predict, 0, 50);
```

#### 反事实解释
```cpp
CounterfactualExplainer cf_exp(1000, 0.01);

// 生成反事实样本
auto cf = cf_exp.generate_counterfactual(x, target_class, model_predict);

// 批量生成
auto cfs = cf_exp.generate_counterfactuals_batch(X, target_classes, model_predict);

// 最小改变反事实
auto minimal_cf = cf_exp.find_minimal_counterfactual(x, target_class, model_predict, mutable_features);
```

#### 原型和批评
```cpp
PrototypeCritiqueExplainer pc_exp(5, 5);

// 找原型和批评样本
auto pc = pc_exp.find_prototypes_and_criticisms(X, y, model_predict);

// 为每个类别找原型
auto class_prototypes = pc_exp.find_class_prototypes(X, y);
```

#### 概念激活向量
```cpp
ConceptActivationVector cav;

// 训练CAV
auto cav_result = cav.train_cav(concept_activations, random_activations, "striped", "conv5");

// 计算TCAV分数
auto tcav_score = cav.compute_tcav(cav_result, class_activations, gradient_func, "zebra");

// 测试概念重要性
auto scores = cav.test_concept_importance(cavs, class_activations, gradient_func);
```

### 4. 调试工具 (debug_tools.h)

#### 梯度检查
```cpp
GradientChecker grad_checker(1e-5, 1e-4);

// 检查梯度
auto result = grad_checker.check_gradients(loss_func, gradient_func, parameters);

if (!result.passed) {
    std::cout << "Gradient check failed!" << std::endl;
    std::cout << "Max relative error: " << result.max_relative_error << std::endl;
}
```

#### 激活统计
```cpp
ActivationStatistics act_stats;

// 记录激活
act_stats.record("layer1", activations);

// 获取统计信息
auto stats = act_stats.get_stats("layer1");

// 检测异常
auto anomalies = act_stats.detect_anomalies(0.9, 0.1);

// 导出报告
std::string report = act_stats.export_report();
```

#### 权重分布分析
```cpp
WeightDistributionAnalyzer weight_analyzer;

// 记录权重
weight_analyzer.record("layer1", weights);

// 获取分布
auto dist = weight_analyzer.get_distribution("layer1", 50);

// 检测问题
auto issues = weight_analyzer.detect_issues(10.0, 1e-5);

// 检查初始化
bool init_ok = weight_analyzer.check_initialization("layer1", "xavier");
```

#### 死神经元检测
```cpp
DeadNeuronDetector dead_detector(1e-8);

// 从激活检测
auto report = dead_detector.detect_from_activations(activations);

// 从权重检测
auto report2 = dead_detector.detect_from_weights(weights);

std::cout << "Total dead neurons: " << report.total_dead << std::endl;
```

#### 梯度流分析
```cpp
GradientFlowAnalyzer grad_flow;

// 记录梯度
grad_flow.record("layer1", gradients);

// 分析梯度流
auto flow = grad_flow.analyze(1e-7, 1e3);

if (!flow.healthy) {
    auto recommendations = grad_flow.get_recommendations(flow);
    for (const auto& rec : recommendations) {
        std::cout << rec << std::endl;
    }
}
```

#### 训练监控
```cpp
TrainingMonitor monitor;

// 记录每个epoch
for (int epoch = 0; epoch < num_epochs; ++epoch) {
    std::map<std::string, double> metrics = {
        {"train_loss", train_loss},
        {"val_loss", val_loss},
        {"train_acc", train_acc},
        {"val_acc", val_acc}
    };
    monitor.record_epoch(epoch, metrics);
    
    // 检测问题
    auto issues = monitor.detect_issues(10);
    
    // 学习率建议
    auto lr_advice = monitor.suggest_learning_rate(current_lr);
    
    // 早停检查
    if (monitor.should_stop_early(10, 1e-4)) {
        break;
    }
}

// 导出训练曲线
std::string curves = monitor.export_training_curves();
```

#### 模型健康检查
```cpp
ModelHealthChecker health_checker;

// 全面健康检查
auto report = health_checker.run_full_check(weights, activations, gradients);

if (!report.overall_healthy) {
    std::string diagnostic = health_checker.generate_diagnostic_report(report);
    std::cout << diagnostic << std::endl;
}
```

## 使用示例

### 完整的模型分析流程

```cpp
#include "interpretability/feature_importance.h"
#include "interpretability/model_visualization.h"
#include "interpretability/explainer.h"
#include "interpretability/debug_tools.h"

using namespace hala::interpretability;

void analyze_model(Model& model, const Dataset& data) {
    // 1. 特征重要性分析
    PermutationImportance perm_imp;
    auto importance = perm_imp.compute(data.X, data.y, 
        [&](const auto& X, const auto& y) { return model.score(X, y); },
        data.feature_names);
    
    std::cout << "Top 5 important features:" << std::endl;
    auto sorted = importance.get_sorted_indices();
    for (int i = 0; i < 5; ++i) {
        std::cout << data.feature_names[sorted[i]] << ": " 
                  << importance.importance_scores[sorted[i]] << std::endl;
    }
    
    // 2. 模型可视化
    ActivationVisualizer act_vis;
    for (const auto& [layer_name, activations] : model.get_activations(data.X)) {
        act_vis.record_activation(layer_name, activations);
        auto stats = act_vis.get_statistics(layer_name);
        std::cout << layer_name << " - Mean: " << stats.mean 
                  << ", Sparsity: " << stats.sparsity << std::endl;
    }
    
    // 3. 局部解释
    LocalExplainer local_exp;
    for (int i = 0; i < 5; ++i) {
        auto explanation = local_exp.explain_prediction(
            data.X[i], 
            [&](const auto& x) { return model.predict_single(x); },
            data.feature_names
        );
        std::cout << local_exp.generate_report(explanation) << std::endl;
    }
    
    // 4. 健康检查
    ModelHealthChecker health_checker;
    auto health = health_checker.run_full_check(
        model.get_weights(),
        model.get_activations(data.X),
        model.get_gradients(data.X, data.y)
    );
    
    if (!health.overall_healthy) {
        std::cout << health_checker.generate_diagnostic_report(health) << std::endl;
    }
}
```

## 编译

```bash
# 添加到CMakeLists.txt
add_library(hala_interpretability
    interpretability/feature_importance.cpp
    interpretability/model_visualization.cpp
    interpretability/explainer.cpp
    interpretability/debug_tools.cpp
)

target_include_directories(hala_interpretability PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 链接到你的项目
target_link_libraries(your_project hala_interpretability)
```

## 依赖

- C++17或更高版本
- 标准库（无外部依赖）

## 最佳实践

1. **特征重要性**: 使用多种方法（排列重要性、SHAP、LIME）交叉验证
2. **可视化**: 定期监控激活和梯度，及早发现问题
3. **调试**: 在训练开始时进行梯度检查，训练过程中监控梯度流
4. **解释**: 结合局部和全局解释方法，全面理解模型行为
5. **对抗性**: 定期测试模型鲁棒性，应用适当的防御机制

## 性能优化

- 使用批量处理接口提高效率
- 对大规模数据集使用采样
- 缓存中间结果避免重复计算
- 并行处理独立的分析任务

## 许可证

与HaLa项目保持一致
