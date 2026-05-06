# HaLa深度学习模块 - 文件索引

## 📁 文件列表

### 核心头文件（API定义）

| 文件 | 大小 | 描述 | 主要内容 |
|------|------|------|---------|
| `hala_nn_layers.h` | 15KB | 神经网络层 | Conv1D/2D/3D, Pooling, BatchNorm, LayerNorm, GroupNorm, Attention, Transformer, Linear, Embedding |
| `hala_optimizers.h` | 13KB | 优化器和调度器 | SGD, Adam/AdamW, RMSprop, LAMB, 8种学习率调度器, 梯度裁剪 |
| `hala_loss_functions.h` | 14KB | 损失函数 | 15+种损失函数（分类、回归、度量学习） |
| `hala_models.h` | 13KB | 预构建模型 | ResNet, VGG, MobileNet, EfficientNet, ViT, DenseNet, Inception |
| `hala_training.h` | 12KB | 训练工具 | 训练循环, DataLoader, 混合精度, 分布式训练, 评估 |

### 实现文件

| 文件 | 大小 | 描述 |
|------|------|------|
| `hala_nn_ops.cu` | 18KB | CUDA加速内核（卷积、池化、BatchNorm、激活、注意力） |

### 示例和工具

| 文件 | 大小 | 描述 |
|------|------|------|
| `example_resnet_training.c` | 11KB | 完整的ResNet训练示例 |
| `hala_dl_python.py` | 9.1KB | Python绑定示例 |

### 文档

| 文件 | 大小 | 描述 |
|------|------|------|
| `README_DEEP_LEARNING.md` | 11KB | 详细文档和使用指南 |
| `IMPLEMENTATION_SUMMARY.md` | 8.3KB | 实现总结和技术细节 |
| `QUICK_REFERENCE.md` | 8.3KB | 快速参考指南 |
| `INDEX.md` | 本文件 | 文件索引 |

### 构建配置

| 文件 | 大小 | 描述 |
|------|------|------|
| `CMakeLists_DL.txt` | 3.3KB | CMake构建配置 |

## 🔍 功能索引

### 按功能查找

#### 卷积操作
- **文件**: `hala_nn_layers.h`
- **结构体**: `hala_conv1d_t`, `hala_conv2d_t`, `hala_conv3d_t`
- **函数**: `hala_conv2d_create()`, `hala_conv2d_forward()`
- **CUDA**: `hala_nn_ops.cu` - `im2col_2d_kernel`, `col2im_2d_kernel`

#### 池化操作
- **文件**: `hala_nn_layers.h`
- **结构体**: `hala_pool1d_t`, `hala_pool2d_t`
- **枚举**: `hala_pool_type_t` (MAX, AVG, GLOBAL_MAX, GLOBAL_AVG)
- **CUDA**: `hala_nn_ops.cu` - `max_pool2d_forward_kernel`, `avg_pool2d_forward_kernel`

#### 归一化
- **文件**: `hala_nn_layers.h`
- **结构体**: `hala_batchnorm_t`, `hala_layernorm_t`, `hala_groupnorm_t`
- **CUDA**: `hala_nn_ops.cu` - `batchnorm_forward_train_kernel`

#### 激活函数
- **文件**: `hala_nn_layers.h`
- **函数**: `hala_relu()`, `hala_gelu()`, `hala_swish()`, `hala_mish()`, `hala_softmax()`
- **CUDA**: `hala_nn_ops.cu` - `relu_forward_kernel`, `gelu_forward_kernel`, 等

#### 注意力机制
- **文件**: `hala_nn_layers.h`
- **结构体**: `hala_multihead_attention_t`
- **CUDA**: `hala_nn_ops.cu` - `scaled_dot_product_attention_kernel`

#### Transformer
- **文件**: `hala_nn_layers.h`
- **结构体**: `hala_transformer_encoder_layer_t`

#### 优化器
- **文件**: `hala_optimizers.h`
- **结构体**: `hala_sgd_optimizer_t`, `hala_adam_optimizer_t`, `hala_rmsprop_optimizer_t`, `hala_lamb_optimizer_t`
- **函数**: `hala_adamw_create()`, `hala_adam_step()`

#### 学习率调度器
- **文件**: `hala_optimizers.h`
- **结构体**: `hala_lr_scheduler_t`
- **枚举**: `hala_scheduler_type_t`
- **函数**: `hala_scheduler_cosine_annealing_create()`, `hala_scheduler_step()`

#### 损失函数
- **文件**: `hala_loss_functions.h`
- **分类**: `hala_cross_entropy()`, `hala_focal_loss()`
- **回归**: `hala_mse_loss()`, `hala_huber_loss()`
- **度量学习**: `hala_triplet_loss()`, `hala_contrastive_loss()`

#### 模型架构
- **文件**: `hala_models.h`
- **ResNet**: `hala_resnet_t`, `hala_resnet_create()`
- **VGG**: `hala_vgg_t`, `hala_vgg_create()`
- **MobileNet**: `hala_mobilenet_t`, `hala_mobilenet_create()`
- **EfficientNet**: `hala_efficientnet_t`, `hala_efficientnet_create()`
- **ViT**: `hala_vit_t`, `hala_vit_create()`
- **DenseNet**: `hala_densenet_t`, `hala_densenet_create()`
- **Inception**: `hala_inception_v3_t`, `hala_inception_v3_create()`

#### 训练工具
- **文件**: `hala_training.h`
- **结构体**: `hala_trainer_t`, `hala_data_loader_t`, `hala_train_config_t`
- **函数**: `hala_trainer_fit()`, `hala_trainer_save_checkpoint()`

#### 混合精度
- **文件**: `hala_training.h`
- **结构体**: `hala_grad_scaler_t`
- **函数**: `hala_grad_scaler_scale()`, `hala_grad_scaler_step()`
- **CUDA**: `hala_nn_ops.cu` - `fp16_matmul_kernel`

#### 分布式训练
- **文件**: `hala_training.h`
- **结构体**: `hala_dist_context_t`
- **函数**: `hala_dist_init()`, `hala_dist_all_reduce()`

## 📊 统计信息

### 代码量
- **头文件**: 5个，共67KB
- **CUDA源文件**: 1个，18KB
- **示例代码**: 2个，共20KB
- **文档**: 4个，共36KB
- **总计**: 12个文件，141KB

### API数量
- **结构体/类型**: ~50个
- **函数**: ~150个
- **枚举**: ~10个
- **宏定义**: ~20个

### 支持的模型
- **CNN模型**: 7个系列（ResNet, VGG, MobileNet, EfficientNet, DenseNet, Inception）
- **Transformer模型**: 1个系列（ViT）
- **总变体**: 30+个

### 支持的层
- **卷积层**: 3种（1D/2D/3D）
- **池化层**: 4种（Max/Avg/GlobalMax/GlobalAvg）
- **归一化层**: 3种（Batch/Layer/Group）
- **激活函数**: 7种
- **其他层**: Linear, Embedding, Dropout, Attention, Transformer

### 优化器和调度器
- **优化器**: 4种（SGD, Adam/AdamW, RMSprop, LAMB）
- **调度器**: 8种

### 损失函数
- **分类损失**: 6种
- **回归损失**: 4种
- **度量学习损失**: 3种
- **其他损失**: 3种

## 🎯 使用场景

### 图像分类
- **模型**: ResNet, VGG, EfficientNet, ViT
- **损失**: Cross Entropy, Focal Loss
- **示例**: `example_resnet_training.c`

### 目标检测
- **层**: Conv2D, BatchNorm, RoI Pooling（计划中）
- **损失**: Focal Loss, Smooth L1

### 图像分割
- **模型**: U-Net（计划中）
- **损失**: Dice Loss, Cross Entropy

### 度量学习
- **损失**: Triplet Loss, Contrastive Loss
- **层**: Embedding

### 序列建模
- **层**: Transformer, Multi-Head Attention
- **损失**: CTC Loss

## 📖 学习路径

### 初学者
1. 阅读 `QUICK_REFERENCE.md` - 快速了解API
2. 运行 `example_resnet_training.c` - 理解训练流程
3. 阅读 `README_DEEP_LEARNING.md` - 深入了解功能

### 进阶用户
1. 阅读 `IMPLEMENTATION_SUMMARY.md` - 了解实现细节
2. 查看 `hala_nn_ops.cu` - 学习CUDA优化
3. 自定义模型和训练循环

### 贡献者
1. 了解代码结构和设计原则
2. 查看TODO列表
3. 实现新功能或优化现有代码

## 🔗 相关文件

### HaLa核心模块
- `../autograd/hala_autograd.h` - 自动微分引擎
- `../include/hala_array.h` - 张量存储
- `../include/hala_dtype.h` - 数据类型系统

### 其他ML模块
- `hala_ml.h` - 基础机器学习
- `hala_ml_advanced.h` - 高级ML算法
- `hala_ensemble.h` - 集成学习

## 🚀 快速跳转

### 想要...
- **训练ResNet**: 查看 `example_resnet_training.c`
- **使用Adam优化器**: 查看 `hala_optimizers.h` → `hala_adamw_create()`
- **计算交叉熵**: 查看 `hala_loss_functions.h` → `hala_cross_entropy()`
- **启用混合精度**: 查看 `hala_training.h` → `hala_grad_scaler_t`
- **CUDA加速**: 查看 `hala_nn_ops.cu`
- **Python调用**: 查看 `hala_dl_python.py`

### 遇到问题...
- **编译错误**: 查看 `CMakeLists_DL.txt`
- **API不清楚**: 查看 `QUICK_REFERENCE.md`
- **性能问题**: 查看 `README_DEEP_LEARNING.md` 性能优化章节
- **训练不收敛**: 查看 `QUICK_REFERENCE.md` 常见问题

## 📝 更新日志

### 2026-04-18 - 初始版本
- ✅ 实现5个核心头文件
- ✅ 实现CUDA加速内核
- ✅ 添加完整训练示例
- ✅ 编写详细文档
- ✅ 创建Python绑定示例

## 📧 联系方式

如有问题或建议，请联系HaLa项目团队。

---

**最后更新**: 2026-04-18  
**版本**: 1.0.0  
**维护者**: HaLa Project Team
