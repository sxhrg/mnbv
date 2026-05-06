# HaLa 超参数优化模块

高级超参数优化框架，提供多种先进的优化算法和应用场景。

## 功能特性

### 1. 高级优化算法

#### BOHB (Bayesian Optimization HyperBand)
- 结合贝叶斯优化和HyperBand的优势
- 使用核密度估计(KDE)进行采样
- 自适应资源分配
- 适用于昂贵的黑盒优化

```c
hala_bohb_config_t config = {
    .min_budget = 10,
    .max_budget = 100,
    .eta = 3.0,
    .max_iterations = 50,
    .bandwidth_factor = 3.0,
    .n_samples = 64,
    .top_n_percent = 0.15,
    .random_fraction = 33
};

hala_bohb_optimizer_t* opt = hala_bohb_create(space, &config);
hala_hp_trial_t trial = hala_bohb_suggest(opt);
hala_bohb_report(opt, trial.trial_id, score, budget);
```

#### ASHA (Asynchronous Successive Halving)
- 异步连续减半算法
- 早期停止表现不佳的试验
- 高效的资源利用
- 支持并行评估

```c
hala_asha_config_t config = {
    .max_rungs = 4,
    .reduction_factor = 4.0,
    .min_resource = 10,
    .max_resource = 160,
    .grace_period = 10
};

hala_asha_optimizer_t* opt = hala_asha_create(space, &config);
hala_hp_trial_t trial = hala_asha_suggest(opt);
bool should_stop = hala_asha_should_stop(opt, trial_id, score, resource);
```

#### PBT (Population Based Training)
- 基于种群的在线训练
- 动态调整超参数
- 利用和探索机制
- 适用于长时间训练任务

```c
hala_pbt_config_t config = {
    .population_size = 8,
    .exploit_fraction = 0.2,
    .explore_fraction = 0.2,
    .ready_interval = 10,
    .perturbation_factor = 1.2
};

hala_pbt_optimizer_t* opt = hala_pbt_create(space, &config);
hala_pbt_step(opt, member_id, score);
double* params = hala_pbt_get_hyperparams(opt, member_id);
```

#### TPE (Tree-structured Parzen Estimator)
- 基于树结构的Parzen估计器
- 高效的贝叶斯优化
- 自适应采样策略
- 支持混合参数空间

```c
hala_tpe_config_t config = {
    .n_startup_trials = 10,
    .n_ei_candidates = 24,
    .gamma = 0.25,
    .n_kde_samples = 100,
    .prior_weight = 1.0
};

hala_tpe_optimizer_t* opt = hala_tpe_create(space, &config);
hala_hp_trial_t trial = hala_tpe_suggest(opt);
hala_tpe_report(opt, &trial);
```

### 2. 多目标优化

#### NSGA-II
- 非支配排序遗传算法
- Pareto前沿优化
- 拥挤距离计算
- 超体积指标

```c
hala_nsga2_config_t config = {
    .population_size = 50,
    .n_generations = 100,
    .crossover_prob = 0.9,
    .mutation_prob = 0.1,
    .mutation_eta = 20.0,
    .crossover_eta = 20.0
};

hala_nsga2_optimizer_t* opt = hala_nsga2_create(space, n_objectives, &config);
hala_nsga2_evolve(opt);
hala_mo_solution_t* pareto = hala_nsga2_get_pareto_front(opt, &n_solutions);
double hv = hala_nsga2_hypervolume(pareto, n_solutions, reference_point);
```

#### MOEA/D
- 基于分解的多目标进化算法
- 权重向量分解
- 邻域搜索
- Tchebycheff聚合函数

```c
hala_moead_config_t config = {
    .population_size = 100,
    .n_neighbors = 20,
    .crossover_prob = 0.9,
    .mutation_prob = 0.1,
    .n_generations = 200,
    .delta = 0.9,
    .nr = 2
};

hala_moead_optimizer_t* opt = hala_moead_create(space, n_objectives, &config);
hala_moead_evolve(opt);
```

### 3. 早停策略

#### 中位数停止
- 基于历史中位数的停止规则
- 自动识别表现不佳的试验
- 节省计算资源

#### 学习曲线外推
- 预测最终性能
- 基于当前训练曲线
- 幂律拟合

```c
hala_early_stop_config_t config = {
    .type = HALA_STOP_CURVE_FITTING,
    .min_steps = 10,
    .percentile = 0.5,
    .warmup_steps = 5,
    .threshold = 0.7
};

hala_early_stop_state_t* state = hala_early_stop_create(&config);
bool should_stop = hala_early_stop_should_stop(state, &config, score, step);
double predicted = hala_predict_final_score(scores, n_scores, target_step);
```

### 4. 分布式优化

#### 并行评估
- 批量试验生成
- 异步结果报告
- 负载均衡

```c
hala_distributed_config_t config = {
    .n_workers = 8,
    .max_pending = 32,
    .async_mode = true,
    .batch_size = 8
};

hala_distributed_optimizer_t* opt = hala_distributed_create(base_opt, &config);
hala_hp_trial_t* batch = hala_distributed_suggest_batch(opt, &n_trials);
hala_distributed_report_async(opt, trial_id, score);
```

### 5. 应用场景

#### 神经架构搜索 (NAS)
```c
hala_hp_space_t* space = hala_create_nas_space(
    min_layers, max_layers,
    min_units, max_units
);

// 搜索空间包括:
// - 层数 (n_layers)
// - 每层单元数 (units_per_layer)
// - Dropout率 (dropout_rate)
// - 学习率 (learning_rate)
// - 激活函数 (activation: relu/tanh/sigmoid/gelu)
```

#### 学习率调度
```c
hala_hp_space_t* space = hala_create_lr_schedule_space();

hala_lr_schedule_config_t config = {
    .initial_lr = 0.001,
    .final_lr = 0.00001,
    .warmup_steps = 1000,
    .total_steps = 10000,
    .schedule_type = "cosine"  // cosine/linear/exponential/step
};

double lr = hala_compute_lr(&config, step);
```

#### 正则化参数
```c
hala_hp_space_t* space = hala_create_regularization_space();

// 搜索空间包括:
// - L1权重 (l1_weight)
// - L2权重 (l2_weight)
// - Dropout (dropout)
// - 权重衰减 (weight_decay)
```

#### 数据增强策略
```c
hala_hp_space_t* space = hala_create_augmentation_space();

// 搜索空间包括:
// - 旋转范围 (rotation_range)
// - 缩放范围 (zoom_range)
// - 亮度范围 (brightness_range)
// - 对比度范围 (contrast_range)
// - 水平翻转概率 (horizontal_flip_prob)
// - Cutout概率 (cutout_prob)
```

## 超参数空间定义

### 连续参数
```c
hala_hp_space_add_continuous(
    space, idx, "learning_rate",
    1e-5, 1e-1,  // 下界, 上界
    true         // 对数尺度
);
```

### 整数参数
```c
hala_hp_space_add_integer(
    space, idx, "n_layers",
    2, 8  // 下界, 上界
);
```

### 分类参数
```c
const char* activations[] = {"relu", "tanh", "sigmoid", "gelu"};
hala_hp_space_add_categorical(
    space, idx, "activation",
    activations, 4
);
```

## 编译和运行

### 编译示例程序
```bash
gcc -o hyperparameter_example \
    hyperparameter_optim.c \
    hyperparameter_example.c \
    optim_base.c \
    -I../include \
    -lm -O3
```

### 运行示例
```bash
./hyperparameter_example
```

## 算法选择指南

| 场景 | 推荐算法 | 原因 |
|------|---------|------|
| 昂贵的黑盒优化 | BOHB, TPE | 样本效率高 |
| 快速迭代评估 | ASHA | 早停节省资源 |
| 长时间训练 | PBT | 在线自适应 |
| 多目标优化 | NSGA-II, MOEA/D | Pareto最优 |
| 大规模并行 | Distributed + ASHA | 高吞吐量 |
| 神经架构搜索 | BOHB + Early Stopping | 平衡探索和利用 |

## 性能优化建议

### 1. 选择合适的预算
- BOHB: `max_budget` 应为 `min_budget` 的 9-27 倍
- ASHA: `reduction_factor` 通常设为 3 或 4

### 2. 调整采样策略
- TPE: `gamma` 控制好坏样本分割 (0.15-0.25)
- BOHB: `top_n_percent` 控制好样本比例 (0.10-0.20)

### 3. 早停配置
- 设置合理的 `grace_period` 避免过早停止
- 使用学习曲线外推提高准确性

### 4. 并行化
- 批量大小应匹配可用计算资源
- 异步模式适用于评估时间不均匀的场景

## 集成到现有项目

### 1. 包含头文件
```c
#include "hyperparameter_optim.h"
```

### 2. 定义搜索空间
```c
hala_hp_space_t* space = hala_hp_space_create(n_params);
// 添加参数...
```

### 3. 创建优化器
```c
hala_tpe_optimizer_t* opt = hala_tpe_create(space, &config);
```

### 4. 优化循环
```c
for (int i = 0; i < max_trials; i++) {
    hala_hp_trial_t trial = hala_tpe_suggest(opt);
    double score = evaluate_model(trial.values);
    trial.score = score;
    hala_tpe_report(opt, &trial);
}
```

### 5. 清理资源
```c
hala_tpe_free(opt);
hala_hp_space_free(space);
```

## 高级用法

### 自定义目标函数
```c
double custom_objective(const double* params, void* user_data) {
    // 实现自定义评估逻辑
    // 返回越高越好的分数
    return score;
}
```

### 约束优化
```c
// 使用NSGA-II处理约束
// 将约束违反作为额外目标
objectives[0] = primary_objective;
objectives[1] = -constraint_violation;  // 最小化违反
```

### 多阶段优化
```c
// 阶段1: 粗搜索 (ASHA)
hala_asha_optimizer_t* coarse = hala_asha_create(space, &coarse_config);
// ... 运行粗搜索

// 阶段2: 精细搜索 (TPE)
hala_tpe_optimizer_t* fine = hala_tpe_create(refined_space, &fine_config);
// ... 运行精细搜索
```

## 常见问题

### Q: 如何选择初始试验数量?
A: 通常设为参数数量的 5-10 倍。对于TPE，`n_startup_trials` 建议为 10-20。

### Q: BOHB和TPE有什么区别?
A: BOHB结合了资源分配(HyperBand)和贝叶斯优化，适合可以逐步评估的场景。TPE是纯贝叶斯优化，适合固定预算评估。

### Q: 如何处理分类参数?
A: 使用 `hala_hp_space_add_categorical`，算法会自动处理。

### Q: 多目标优化如何选择最终解?
A: 从Pareto前沿中根据业务需求选择，或使用超体积指标评估整体质量。

### Q: 如何保存和恢复优化状态?
A: 当前版本需要手动保存试验历史。可以通过序列化 `hala_hp_trial_t` 数组实现。

## 参考文献

1. **BOHB**: Falkner et al. "BOHB: Robust and Efficient Hyperparameter Optimization at Scale" (ICML 2018)
2. **ASHA**: Li et al. "A System for Massively Parallel Hyperparameter Tuning" (MLSys 2020)
3. **PBT**: Jaderberg et al. "Population Based Training of Neural Networks" (2017)
4. **TPE**: Bergstra et al. "Algorithms for Hyper-Parameter Optimization" (NIPS 2011)
5. **NSGA-II**: Deb et al. "A Fast and Elitist Multiobjective Genetic Algorithm: NSGA-II" (2002)
6. **MOEA/D**: Zhang & Li "MOEA/D: A Multiobjective Evolutionary Algorithm Based on Decomposition" (2007)

## 许可证

本模块是HaLa项目的一部分，遵循项目整体许可证。

## 贡献

欢迎提交问题报告和改进建议。

---

**版本**: 1.0.0  
**最后更新**: 2026-04-22
