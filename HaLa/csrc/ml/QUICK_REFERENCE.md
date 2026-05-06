# HaLa深度学习快速参考

## 快速开始

### 1. 创建模型
```c
// ResNet-50
hala_resnet_t* model = hala_resnet_create(HALA_RESNET_50, 1000, false);

// Vision Transformer
hala_vit_t* vit = hala_vit_create(HALA_VIT_BASE, 1000, 224, 16, false);

// EfficientNet
hala_efficientnet_t* eff = hala_efficientnet_create(HALA_EFFICIENTNET_B0, 1000, false);
```

### 2. 前向传播
```c
hala_tensor_t* input = hala_tensor_randn(4, (int64_t[]){3, 224, 224}, HALA_F32, 0);
hala_tensor_t* output = hala_resnet_forward(model, input);
```

### 3. 计算损失
```c
hala_tensor_t* loss = hala_cross_entropy(output, target, NULL, HALA_REDUCTION_MEAN, -1);
```

### 4. 反向传播
```c
hala_tensor_backward(loss, NULL, false);
```

### 5. 优化器步骤
```c
hala_adam_step(optimizer);
```

## 常用层

### 卷积
```c
hala_conv2d_t* conv = hala_conv2d_create(3, 64, 3, 3, 1, 1, 1, 1, 1, 1, 1, true);
hala_tensor_t* out = hala_conv2d_forward(conv, input);
```

### 批归一化
```c
hala_batchnorm_t* bn = hala_batchnorm_create(64, 1e-5, 0.1, true, true);
hala_tensor_t* out = hala_batchnorm_forward(bn, input);
```

### 线性层
```c
hala_linear_t* fc = hala_linear_create(512, 1000, true);
hala_tensor_t* out = hala_linear_forward(fc, input);
```

### 激活函数
```c
hala_tensor_t* out = hala_relu(input);
hala_tensor_t* out = hala_gelu(input);
hala_tensor_t* out = hala_softmax(input, -1);
```

## 优化器

### Adam/AdamW
```c
hala_adam_optimizer_t* opt = hala_adamw_create(
    params, num_params, 0.001, 0.9, 0.999, 1e-8, 0.01, false
);
```

### SGD with Momentum
```c
hala_sgd_optimizer_t* opt = hala_sgd_create(
    params, num_params, 0.1, 0.9, 0.0, 0.0001, false
);
```

### RMSprop
```c
hala_rmsprop_optimizer_t* opt = hala_rmsprop_create(
    params, num_params, 0.001, 0.99, 1e-8, 0.0, 0.0, false
);
```

## 学习率调度器

### Cosine Annealing
```c
hala_lr_scheduler_t* sched = hala_scheduler_cosine_annealing_create(
    optimizer, HALA_OPTIM_ADAMW, 100, 1e-6
);
hala_scheduler_step(sched);
```

### Step LR
```c
hala_lr_scheduler_t* sched = hala_scheduler_step_lr_create(
    optimizer, HALA_OPTIM_ADAMW, 30, 0.1
);
```

### One Cycle
```c
hala_lr_scheduler_t* sched = hala_scheduler_one_cycle_create(
    optimizer, HALA_OPTIM_ADAMW, 0.1, 1000, 0.3, 25.0, 1e4
);
```

## 损失函数

### 分类
```c
// Cross Entropy
hala_tensor_t* loss = hala_cross_entropy(logits, targets, NULL, HALA_REDUCTION_MEAN, -1);

// Focal Loss
hala_tensor_t* loss = hala_focal_loss(logits, targets, alpha, 2.0, HALA_REDUCTION_MEAN);

// BCE with Logits
hala_tensor_t* loss = hala_binary_cross_entropy_with_logits(
    logits, targets, NULL, NULL, HALA_REDUCTION_MEAN
);
```

### 回归
```c
// MSE
hala_tensor_t* loss = hala_mse_loss(pred, target, HALA_REDUCTION_MEAN);

// MAE
hala_tensor_t* loss = hala_mae_loss(pred, target, HALA_REDUCTION_MEAN);

// Huber
hala_tensor_t* loss = hala_huber_loss(pred, target, 1.0, HALA_REDUCTION_MEAN);
```

### 度量学习
```c
// Triplet Loss
hala_tensor_t* loss = hala_triplet_loss(
    anchor, positive, negative, 1.0, 2.0, HALA_REDUCTION_MEAN
);

// Contrastive Loss
hala_tensor_t* loss = hala_contrastive_loss(
    x1, x2, labels, 1.0, HALA_REDUCTION_MEAN
);
```

## 训练循环

### 基本训练
```c
for (int epoch = 0; epoch < num_epochs; epoch++) {
    // 训练模式
    hala_model_train(model);
    
    while (hala_data_loader_has_next(train_loader)) {
        // 获取批次
        hala_tensor_t *batch_x, *batch_y;
        hala_data_loader_next(train_loader, &batch_x, &batch_y);
        
        // 前向传播
        hala_tensor_t* output = model_forward(model, batch_x);
        hala_tensor_t* loss = loss_fn(output, batch_y);
        
        // 反向传播
        hala_adam_zero_grad(optimizer);
        hala_tensor_backward(loss, NULL, false);
        
        // 优化器步骤
        hala_adam_step(optimizer);
        
        // 清理
        hala_tensor_decref(output);
        hala_tensor_decref(loss);
    }
    
    // 学习率调度
    hala_scheduler_step(scheduler);
    
    // 验证
    hala_model_eval(model);
    // ... 验证代码 ...
}
```

### 使用Trainer
```c
hala_train_config_t config = hala_train_config_default();
config.epochs = 100;
config.use_amp = true;
config.clip_grad = true;

hala_trainer_t* trainer = hala_trainer_create(
    model, optimizer, HALA_OPTIM_ADAMW, scheduler,
    train_loader, val_loader,
    loss_fn, NULL, metric_fn, NULL, &config
);

hala_trainer_fit(trainer);
```

## 混合精度训练

```c
// 方法1: 使用训练配置
config.use_amp = true;
config.loss_scale = 1024.0f;

// 方法2: 手动使用梯度缩放器
hala_grad_scaler_t* scaler = hala_grad_scaler_create(1024.0f, 2.0f, 2000);

hala_tensor_t* scaled_loss = hala_grad_scaler_scale(scaler, loss);
hala_tensor_backward(scaled_loss, NULL, false);

hala_grad_scaler_unscale(scaler, optimizer, HALA_OPTIM_ADAMW);
hala_grad_scaler_step(scaler, optimizer, HALA_OPTIM_ADAMW);
hala_grad_scaler_update(scaler);
```

## 梯度裁剪

```c
// 按范数裁剪
double total_norm;
hala_clip_grad_norm(params, num_params, 1.0, 2.0, &total_norm);

// 按值裁剪
hala_clip_grad_value(params, num_params, 0.5);
```

## 数据加载

```c
hala_data_loader_t* loader = hala_data_loader_create(
    data_tensors,
    label_tensors,
    num_samples,
    32,      // batch_size
    true,    // shuffle
    42       // seed
);

while (hala_data_loader_has_next(loader)) {
    hala_tensor_t *batch_x, *batch_y;
    hala_data_loader_next(loader, &batch_x, &batch_y);
    // ... 处理批次 ...
}

hala_data_loader_reset(loader);  // 重置以开始新epoch
```

## 模型保存/加载

```c
// 保存
hala_model_save_weights(model, "model.hala");
hala_trainer_save_checkpoint(trainer, "checkpoint.hala", epoch);

// 加载
hala_model_load_weights(model, "model.hala");
hala_trainer_load_checkpoint(trainer, "checkpoint.hala");
```

## 模型评估

```c
hala_model_eval(model);

hala_eval_result_t* result = hala_evaluate_model(
    model, test_loader, loss_fn, NULL, num_classes
);

hala_eval_result_print(result);
printf("Accuracy: %.4f\n", result->accuracy);
printf("F1 Score: %.4f\n", result->f1_score);

hala_eval_result_destroy(result);
```

## 分布式训练

```c
// 初始化
hala_dist_init(HALA_DIST_BACKEND_NCCL, "localhost", 29500, 4, rank);

// 训练循环中
hala_dist_all_reduce(grad_tensor, "mean");

// 清理
hala_dist_finalize();
```

## 常用工具

### 参数统计
```c
int64_t total = hala_model_count_parameters(model, false);
int64_t trainable = hala_model_count_parameters(model, true);
printf("Total: %lld, Trainable: %lld\n", total, trainable);
```

### 计算准确率
```c
double acc = hala_compute_accuracy(predictions, targets);
double top5 = hala_compute_topk_accuracy(predictions, targets, 5);
```

### 设置随机种子
```c
hala_set_seed(42);
```

### 模型摘要
```c
int64_t input_shape[] = {3, 224, 224};
hala_print_model_summary(model, input_shape, 3);
```

## 调试技巧

### 检查梯度
```c
hala_tensor_t* param = params[0];
if (param->grad) {
    printf("Gradient norm: %.6f\n", /* compute norm */);
}
```

### 打印张量信息
```c
hala_tensor_print(tensor);
```

### 检查NaN/Inf
```c
// 在训练循环中
if (isnan(loss_value) || isinf(loss_value)) {
    fprintf(stderr, "Loss is NaN or Inf at epoch %d\n", epoch);
    break;
}
```

## 性能优化建议

1. **批大小**: 尽可能大，充分利用GPU
2. **混合精度**: 启用AMP加速训练
3. **梯度累积**: 模拟大批量训练
4. **数据预加载**: 使用多线程加载数据
5. **梯度裁剪**: 防止梯度爆炸
6. **学习率调度**: 提高收敛速度

## 常见问题

### Q: 如何选择优化器？
- **Adam/AdamW**: 通用首选，适合大多数任务
- **SGD+Momentum**: 计算机视觉任务，可能获得更好泛化
- **LAMB**: 大批量训练

### Q: 如何选择学习率？
- 从0.001开始尝试
- 使用学习率查找器
- 使用OneCycle调度器

### Q: 内存不足怎么办？
- 减小批大小
- 使用梯度累积
- 启用梯度检查点
- 使用混合精度

### Q: 训练不收敛？
- 检查学习率（可能太大或太小）
- 检查数据归一化
- 尝试不同的优化器
- 检查梯度是否正常

## 更多资源

- 完整文档: `README_DEEP_LEARNING.md`
- 实现总结: `IMPLEMENTATION_SUMMARY.md`
- 示例代码: `example_resnet_training.c`
- Python绑定: `hala_dl_python.py`
