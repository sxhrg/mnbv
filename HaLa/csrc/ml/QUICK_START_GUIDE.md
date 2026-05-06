# HaLa ML Quick Start Guide

## 快速开始指南

本指南提供HaLa机器学习模块的快速入门示例。

## 基本使用示例

### 1. 创建简单的神经网络

```c
#include "hala_nn_layers.h"
#include "hala_optimizers.h"
#include "hala_loss_functions.h"

// 创建网络层
hala_linear_t* fc1 = hala_linear_create(784, 256, true);
hala_linear_t* fc2 = hala_linear_create(256, 128, true);
hala_linear_t* fc3 = hala_linear_create(128, 10, true);

// 前向传播
hala_tensor_t* x = input;  // [batch_size, 784]
x = hala_linear_forward(fc1, x);
x = hala_relu(x);
x = hala_linear_forward(fc2, x);
x = hala_relu(x);
hala_tensor_t* output = hala_linear_forward(fc3, x);

// 计算损失
hala_tensor_t* loss = hala_cross_entropy(
    output, target, NULL, HALA_REDUCTION_MEAN, -1
);
```

### 2. 卷积神经网络

```c
// 创建卷积层
hala_conv2d_t* conv1 = hala_conv2d_create(
    3,      // in_channels
    32,     // out_channels
    3, 3,   // kernel_h, kernel_w
    1, 1,   // stride_h, stride_w
    1, 1,   // padding_h, padding_w
    1, 1,   // dilation_h, dilation_w
    1,      // groups
    true    // use_bias
);

hala_batchnorm_t* bn1 = hala_batchnorm_create(32, 1e-5, 0.1, true, true);
hala_pool2d_t* pool1 = hala_pool2d_create(HALA_POOL_MAX, 2, 2, 2, 2, 0, 0);

// 前向传播
hala_tensor_t* x = input;  // [batch, 3, 224, 224]
x = hala_conv2d_forward(conv1, x);
x = hala_batchnorm_forward(bn1, x);
x = hala_relu(x);
x = hala_pool2d_forward(pool1, x);
```

### 3. 优化器使用

```c
// 收集所有参数
hala_tensor_t* params[] = {
    fc1->weight, fc1->bias,
    fc2->weight, fc2->bias,
    fc3->weight, fc3->bias
};
int32_t num_params = 6;

// 创建Adam优化器
hala_adam_optimizer_t* optimizer = hala_adam_create(
    params,
    num_params,
    0.001,   // learning rate
    0.9,     // beta1
    0.999,   // beta2
    1e-8,    // epsilon
    0.0,     // weight_decay
    false    // amsgrad
);

// 训练循环
for (int epoch = 0; epoch < num_epochs; epoch++) {
    // 前向传播
    hala_tensor_t* output = forward_pass(input);
    hala_tensor_t* loss = compute_loss(output, target);
    
    // 反向传播
    hala_backward(loss);
    
    // 优化器步骤
    hala_adam_step(optimizer);
    hala_adam_zero_grad(optimizer);
}
```

### 4. 学习率调度器

```c
// 创建余弦退火调度器
hala_lr_scheduler_t* scheduler = hala_scheduler_cosine_annealing_create(
    optimizer,
    HALA_OPTIM_ADAM,
    100,     // T_max (epochs)
    1e-6     // eta_min
);

// 在每个epoch结束时调用
for (int epoch = 0; epoch < num_epochs; epoch++) {
    // 训练一个epoch
    train_one_epoch();
    
    // 更新学习率
    hala_scheduler_step(scheduler);
    
    double current_lr = hala_scheduler_get_lr(scheduler);
    printf("Epoch %d, LR: %f\n", epoch, current_lr);
}
```

### 5. 损失函数

```c
// 交叉熵损失
hala_tensor_t* ce_loss = hala_cross_entropy(
    logits, targets, NULL, HALA_REDUCTION_MEAN, -1
);

// Focal Loss (用于类别不平衡)
hala_tensor_t* focal_loss = hala_focal_loss(
    logits, targets, NULL, 2.0, HALA_REDUCTION_MEAN
);

// MSE损失 (回归任务)
hala_tensor_t* mse_loss = hala_mse_loss(
    predictions, targets, HALA_REDUCTION_MEAN
);

// Triplet Loss (度量学习)
hala_tensor_t* triplet_loss = hala_triplet_loss(
    anchor, positive, negative, 0.5, 2.0, HALA_REDUCTION_MEAN
);
```

### 6. 批归一化和Dropout

```c
// 批归一化
hala_batchnorm_t* bn = hala_batchnorm_create(
    64,      // num_features
    1e-5,    // eps
    0.1,     // momentum
    true,    // affine
    true     // track_running_stats
);

// 训练模式
hala_batchnorm_set_training(bn, true);
hala_tensor_t* x_train = hala_batchnorm_forward(bn, x);

// 推理模式
hala_batchnorm_set_training(bn, false);
hala_tensor_t* x_eval = hala_batchnorm_forward(bn, x);

// Dropout
hala_dropout_t* dropout = hala_dropout_create(0.5);
hala_dropout_set_training(dropout, true);
hala_tensor_t* x_dropped = hala_dropout_forward(dropout, x);
```

### 7. 激活函数

```c
// ReLU
hala_tensor_t* relu_out = hala_relu(x);

// GELU (用于Transformer)
hala_tensor_t* gelu_out = hala_gelu(x);

// Swish/SiLU
hala_tensor_t* swish_out = hala_swish(x);

// Mish
hala_tensor_t* mish_out = hala_mish(x);

// Softmax
hala_tensor_t* softmax_out = hala_softmax(x, 1);  // dim=1
```

### 8. 梯度裁剪

```c
// 按范数裁剪
double total_norm;
hala_clip_grad_norm(
    params,
    num_params,
    1.0,        // max_norm
    2.0,        // norm_type (L2)
    &total_norm
);

// 按值裁剪
hala_clip_grad_value(
    params,
    num_params,
    0.5         // clip_value
);
```

## 完整训练示例

```c
#include "hala_nn_layers.h"
#include "hala_optimizers.h"
#include "hala_loss_functions.h"
#include "hala_training.h"

int main() {
    // 1. 创建模型
    hala_conv2d_t* conv1 = hala_conv2d_create(3, 32, 3, 3, 1, 1, 1, 1, 1, 1, 1, true);
    hala_batchnorm_t* bn1 = hala_batchnorm_create(32, 1e-5, 0.1, true, true);
    hala_pool2d_t* pool1 = hala_pool2d_create(HALA_POOL_MAX, 2, 2, 2, 2, 0, 0);
    
    hala_conv2d_t* conv2 = hala_conv2d_create(32, 64, 3, 3, 1, 1, 1, 1, 1, 1, 1, true);
    hala_batchnorm_t* bn2 = hala_batchnorm_create(64, 1e-5, 0.1, true, true);
    hala_pool2d_t* pool2 = hala_pool2d_create(HALA_POOL_MAX, 2, 2, 2, 2, 0, 0);
    
    hala_linear_t* fc1 = hala_linear_create(64 * 56 * 56, 512, true);
    hala_dropout_t* dropout = hala_dropout_create(0.5);
    hala_linear_t* fc2 = hala_linear_create(512, 10, true);
    
    // 2. 收集参数
    hala_tensor_t* params[] = {
        conv1->weight, conv1->bias, bn1->weight, bn1->bias,
        conv2->weight, conv2->bias, bn2->weight, bn2->bias,
        fc1->weight, fc1->bias, fc2->weight, fc2->bias
    };
    int32_t num_params = 12;
    
    // 3. 创建优化器
    hala_adam_optimizer_t* optimizer = hala_adamw_create(
        params, num_params, 0.001, 0.9, 0.999, 1e-8, 0.01, false
    );
    
    // 4. 创建学习率调度器
    hala_lr_scheduler_t* scheduler = hala_scheduler_warmup_cosine_create(
        optimizer, HALA_OPTIM_ADAMW, 5, 100, 1e-6
    );
    
    // 5. 训练循环
    int num_epochs = 100;
    int batch_size = 32;
    
    for (int epoch = 0; epoch < num_epochs; epoch++) {
        float epoch_loss = 0.0f;
        int num_batches = 0;
        
        // 设置训练模式
        hala_batchnorm_set_training(bn1, true);
        hala_batchnorm_set_training(bn2, true);
        hala_dropout_set_training(dropout, true);
        
        // 遍历数据批次
        for (int batch = 0; batch < num_batches; batch++) {
            // 加载数据
            hala_tensor_t* input = load_batch_data(batch);
            hala_tensor_t* target = load_batch_labels(batch);
            
            // 前向传播
            hala_tensor_t* x = input;
            x = hala_conv2d_forward(conv1, x);
            x = hala_batchnorm_forward(bn1, x);
            x = hala_relu(x);
            x = hala_pool2d_forward(pool1, x);
            
            x = hala_conv2d_forward(conv2, x);
            x = hala_batchnorm_forward(bn2, x);
            x = hala_relu(x);
            x = hala_pool2d_forward(pool2, x);
            
            // Flatten
            // x = flatten(x);  // 需要实现
            
            x = hala_linear_forward(fc1, x);
            x = hala_relu(x);
            x = hala_dropout_forward(dropout, x);
            hala_tensor_t* output = hala_linear_forward(fc2, x);
            
            // 计算损失
            hala_tensor_t* loss = hala_cross_entropy(
                output, target, NULL, HALA_REDUCTION_MEAN, -1
            );
            
            epoch_loss += ((float*)loss->data->data)[0];
            
            // 反向传播
            hala_backward(loss);
            
            // 梯度裁剪
            hala_clip_grad_norm(params, num_params, 1.0, 2.0, NULL);
            
            // 优化器步骤
            hala_adam_step(optimizer);
            hala_adam_zero_grad(optimizer);
            
            // 清理
            hala_tensor_destroy(input);
            hala_tensor_destroy(target);
            hala_tensor_destroy(loss);
        }
        
        // 更新学习率
        hala_scheduler_step(scheduler);
        
        // 打印统计信息
        printf("Epoch %d/%d, Loss: %.4f, LR: %.6f\n",
               epoch + 1, num_epochs,
               epoch_loss / num_batches,
               hala_scheduler_get_lr(scheduler));
        
        // 验证
        if ((epoch + 1) % 10 == 0) {
            evaluate_model();
        }
    }
    
    // 6. 清理
    hala_conv2d_destroy(conv1);
    hala_batchnorm_destroy(bn1);
    hala_pool2d_destroy(pool1);
    hala_conv2d_destroy(conv2);
    hala_batchnorm_destroy(bn2);
    hala_pool2d_destroy(pool2);
    hala_linear_destroy(fc1);
    hala_dropout_destroy(dropout);
    hala_linear_destroy(fc2);
    hala_adam_destroy(optimizer);
    hala_scheduler_destroy(scheduler);
    
    return 0;
}
```

## 性能优化建议

1. **使用CUDA加速**: 编译时启用 `-DHALA_ENABLE_CUDA=ON`
2. **混合精度训练**: 使用FP16进行前向传播，FP32进行梯度计算
3. **批量大小**: 根据GPU内存调整，通常32-256之间
4. **学习率**: 使用warmup和cosine decay
5. **梯度裁剪**: 防止梯度爆炸，max_norm通常设为1.0
6. **权重衰减**: AdamW中使用0.01-0.1
7. **数据增强**: 提高模型泛化能力

## 常见问题

### Q: 如何保存和加载模型？
A: 使用 `hala_model_save_weights()` 和 `hala_model_load_weights()`

### Q: 如何实现自定义层？
A: 继承基础层结构，实现forward和backward函数

### Q: 支持哪些优化器？
A: SGD, Momentum, Adam, AdamW, RMSprop, LAMB

### Q: 如何调试梯度？
A: 使用梯度检查工具，打印梯度范数

## 更多资源

- 完整文档: `ML_IMPLEMENTATION_SUMMARY.md`
- API参考: 查看头文件 `hala_nn_layers.h`, `hala_optimizers.h`, `hala_loss_functions.h`
- 示例代码: `example_resnet_training.c`
- CUDA优化: `hala_nn_ops.cu`

---

**版本**: 1.0  
**最后更新**: 2026-04-19
