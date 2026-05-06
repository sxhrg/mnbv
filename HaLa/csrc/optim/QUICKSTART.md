# 快速入门指南

## 5分钟上手HaLa超参数优化

### 1. 最简单的例子

```c
#include "hyperparameter_optim.h"

int main(void) {
    // 1. 创建搜索空间
    hala_hp_space_t* space = hala_hp_space_create(2);
    hala_hp_space_add_continuous(space, 0, "learning_rate", 1e-5, 1e-1, true);
    hala_hp_space_add_continuous(space, 1, "dropout", 0.0, 0.5, false);

    // 2. 配置优化器
    hala_tpe_config_t config = {
        .n_startup_trials = 10,
        .n_ei_candidates = 24,
        .gamma = 0.25,
        .n_kde_samples = 100,
        .prior_weight = 1.0
    };

    // 3. 创建优化器
    hala_tpe_optimizer_t* opt = hala_tpe_create(space, &config);

    // 4. 优化循环
    for (int i = 0; i < 50; i++) {
        // 获取建议的超参数
        hala_hp_trial_t trial = hala_tpe_suggest(opt);
        
        // 评估模型
        double lr = trial.values[0];
        double dropout = trial.values[1];
        double score = train_model(lr, dropout);  // 你的训练函数
        
        // 报告结果
        trial.score = score;
        hala_tpe_report(opt, &trial);
        
        printf("Trial %d: LR=%.6f, Dropout=%.3f -> Score=%.4f\n",
               i, lr, dropout, score);
    }

    // 5. 清理
    hala_tpe_free(opt);
    hala_hp_space_free(space);
    
    return 0;
}
```

### 2. 编译和运行

```bash
# 编译
gcc -o my_optimizer my_optimizer.c \
    hyperparameter_optim.c optim_base.c \
    -I../include -lm -O3

# 运行
./my_optimizer
```

### 3. 选择合适的算法

#### 场景1: 快速找到好的超参数 (推荐: TPE)
```c
hala_tpe_config_t config = {
    .n_startup_trials = 10,
    .n_ei_candidates = 24,
    .gamma = 0.25
};
hala_tpe_optimizer_t* opt = hala_tpe_create(space, &config);
```

#### 场景2: 训练很慢，需要早停 (推荐: ASHA)
```c
hala_asha_config_t config = {
    .max_rungs = 4,
    .reduction_factor = 4.0,
    .min_resource = 10,
    .max_resource = 160
};
hala_asha_optimizer_t* opt = hala_asha_create(space, &config);

// 在训练循环中检查是否应该停止
for (int epoch = 10; epoch <= 160; epoch += 10) {
    double score = train_one_epoch();
    if (hala_asha_should_stop(opt, trial_id, score, epoch)) {
        break;  // 早停
    }
}
```

#### 场景3: 长时间训练，在线调整 (推荐: PBT)
```c
hala_pbt_config_t config = {
    .population_size = 8,
    .exploit_fraction = 0.2,
    .explore_fraction = 0.2,
    .ready_interval = 10
};
hala_pbt_optimizer_t* opt = hala_pbt_create(space, &config);

// 并行训练多个模型
for (int step = 0; step < 1000; step++) {
    for (int model = 0; model < 8; model++) {
        double* params = hala_pbt_get_hyperparams(opt, model);
        double score = train_step(model, params);
        hala_pbt_step(opt, model, score);
    }
}
```

#### 场景4: 多个目标需要平衡 (推荐: NSGA-II)
```c
hala_nsga2_config_t config = {
    .population_size = 50,
    .n_generations = 100,
    .crossover_prob = 0.9,
    .mutation_prob = 0.1
};
hala_nsga2_optimizer_t* opt = hala_nsga2_create(space, 2, &config);

// 评估多个目标
for (int i = 0; i < population_size; i++) {
    opt->population[i].objectives[0] = accuracy;
    opt->population[i].objectives[1] = -latency;  // 最小化延迟
}

hala_nsga2_evolve(opt);
```

### 4. 常用搜索空间

#### 神经网络超参数
```c
hala_hp_space_t* space = hala_create_nas_space(2, 8, 32, 512);
// 包含: n_layers, units_per_layer, dropout_rate, learning_rate, activation
```

#### 学习率调度
```c
hala_hp_space_t* space = hala_create_lr_schedule_space();
// 包含: initial_lr, final_lr, warmup_steps, schedule_type
```

#### 正则化参数
```c
hala_hp_space_t* space = hala_create_regularization_space();
// 包含: l1_weight, l2_weight, dropout, weight_decay
```

#### 数据增强
```c
hala_hp_space_t* space = hala_create_augmentation_space();
// 包含: rotation_range, zoom_range, brightness_range, etc.
```

### 5. 自定义搜索空间

```c
hala_hp_space_t* space = hala_hp_space_create(4);

// 连续参数 (线性尺度)
hala_hp_space_add_continuous(space, 0, "momentum", 0.5, 0.99, false);

// 连续参数 (对数尺度) - 适合学习率等跨度大的参数
hala_hp_space_add_continuous(space, 1, "learning_rate", 1e-5, 1e-1, true);

// 整数参数
hala_hp_space_add_integer(space, 2, "batch_size", 16, 256);

// 分类参数
const char* optimizers[] = {"adam", "sgd", "rmsprop"};
hala_hp_space_add_categorical(space, 3, "optimizer", optimizers, 3);
```

### 6. 早停策略

```c
hala_early_stop_config_t config = {
    .type = HALA_STOP_CURVE_FITTING,  // 学习曲线外推
    .min_steps = 10,                   // 最少训练步数
    .threshold = 0.7                   // 性能阈值
};

hala_early_stop_state_t* state = hala_early_stop_create(&config);

for (int step = 0; step < max_steps; step++) {
    double score = train_one_step();
    
    if (hala_early_stop_should_stop(state, &config, score, step)) {
        printf("Early stopping at step %d\n", step);
        break;
    }
}
```

### 7. 分布式优化

```c
hala_distributed_config_t config = {
    .n_workers = 8,
    .max_pending = 32,
    .async_mode = true,
    .batch_size = 8
};

hala_distributed_optimizer_t* dist_opt = 
    hala_distributed_create(base_optimizer, &config);

// 获取一批试验
int n_trials;
hala_hp_trial_t* batch = hala_distributed_suggest_batch(dist_opt, &n_trials);

// 并行评估
#pragma omp parallel for
for (int i = 0; i < n_trials; i++) {
    double score = evaluate_trial(&batch[i]);
    hala_distributed_report_async(dist_opt, batch[i].trial_id, score);
}
```

### 8. 完整工作流示例

```c
#include "hyperparameter_optim.h"
#include <stdio.h>

// 你的模型训练函数
double train_and_evaluate(double lr, double dropout, int n_layers) {
    // 实现你的训练逻辑
    // 返回验证集准确率或其他指标
    return validation_accuracy;
}

int main(void) {
    // 1. 定义搜索空间
    hala_hp_space_t* space = hala_hp_space_create(3);
    hala_hp_space_add_continuous(space, 0, "lr", 1e-5, 1e-1, true);
    hala_hp_space_add_continuous(space, 1, "dropout", 0.0, 0.5, false);
    hala_hp_space_add_integer(space, 2, "n_layers", 2, 6);

    // 2. 选择优化算法
    hala_tpe_config_t config = {
        .n_startup_trials = 10,
        .n_ei_candidates = 24,
        .gamma = 0.25,
        .n_kde_samples = 100,
        .prior_weight = 1.0
    };
    hala_tpe_optimizer_t* opt = hala_tpe_create(space, &config);

    // 3. 优化循环
    double best_score = -1e10;
    hala_hp_trial_t best_trial;
    
    for (int i = 0; i < 100; i++) {
        // 获取建议
        hala_hp_trial_t trial = hala_tpe_suggest(opt);
        
        // 提取参数
        double lr = trial.values[0];
        double dropout = trial.values[1];
        int n_layers = (int)trial.values[2];
        
        // 训练和评估
        double score = train_and_evaluate(lr, dropout, n_layers);
        
        // 记录最佳结果
        if (score > best_score) {
            best_score = score;
            best_trial = trial;
        }
        
        // 报告结果
        trial.score = score;
        hala_tpe_report(opt, &trial);
        
        printf("Trial %3d: LR=%.6f, Dropout=%.3f, Layers=%d -> Score=%.4f\n",
               i, lr, dropout, n_layers, score);
    }

    // 4. 输出最佳配置
    printf("\n=== Best Configuration ===\n");
    printf("Learning Rate: %.6f\n", best_trial.values[0]);
    printf("Dropout:       %.3f\n", best_trial.values[1]);
    printf("Layers:        %d\n", (int)best_trial.values[2]);
    printf("Score:         %.4f\n", best_score);

    // 5. 清理
    hala_tpe_free(opt);
    hala_hp_space_free(space);
    
    return 0;
}
```

### 9. 调试技巧

#### 打印搜索空间
```c
for (int i = 0; i < space->n_params; i++) {
    printf("Param %d: %s [%.6f, %.6f]\n",
           i, space->params[i].name,
           space->params[i].lower,
           space->params[i].upper);
}
```

#### 保存试验历史
```c
FILE* f = fopen("trials.csv", "w");
fprintf(f, "trial_id,lr,dropout,score\n");
for (int i = 0; i < n_trials; i++) {
    fprintf(f, "%d,%.6f,%.3f,%.4f\n",
            trials[i].trial_id,
            trials[i].values[0],
            trials[i].values[1],
            trials[i].score);
}
fclose(f);
```

### 10. 常见问题

**Q: 优化器没有改进怎么办?**
- 增加 `n_startup_trials` (TPE)
- 检查搜索空间是否合理
- 确保目标函数返回值正确 (越大越好)

**Q: 如何处理失败的试验?**
- 返回一个很低的分数 (如 -1e10)
- 或使用 ASHA 自动停止

**Q: 如何加速优化?**
- 使用 ASHA 早停
- 使用分布式优化
- 减小搜索空间

**Q: 如何选择算法?**
- 评估快 → TPE
- 评估慢 → ASHA
- 长训练 → PBT
- 多目标 → NSGA-II

### 11. 下一步

- 查看 `hyperparameter_example.c` 了解更多示例
- 阅读 `HYPERPARAMETER_OPTIMIZATION.md` 了解详细文档
- 运行 `hyperparameter_test.c` 验证安装

---

**开始优化你的模型吧！** 🚀
