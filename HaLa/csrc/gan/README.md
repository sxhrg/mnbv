# GAN模块文档

## 概述

GAN（生成对抗网络）模块提供了完整的生成对抗网络实现，包括基础GAN、条件GAN、图像生成GAN和高级GAN变体。

## 目录结构

```
gan/
├── gan_base.hpp/cpp              # GAN基础类和工具
├── vanilla_gan.hpp/cpp           # 原始GAN
├── dcgan.hpp/cpp                 # 深度卷积GAN
├── wgan.hpp/cpp                  # Wasserstein GAN和WGAN-GP
├── conditional_gan.hpp/cpp       # 条件GAN（CGAN、ACGAN、InfoGAN）
├── image_translation_gan.hpp/cpp # 图像翻译GAN（Pix2Pix、CycleGAN、StyleGAN）
├── advanced_gan.hpp/cpp          # 高级GAN（SAGAN、ProGAN、BigGAN、MSG-GAN）
├── gan_applications.hpp/cpp      # GAN应用（超分辨率、图像修复、数据增强）
├── gan_training_tricks.hpp/cpp   # 训练技巧
└── CMakeLists.txt
```

## 基础GAN

### 1. 原始GAN (Vanilla GAN)

```cpp
#include "gan/vanilla_gan.hpp"

using namespace hala::gan;

// 配置
GANConfig config;
config.latent_dim = 100;
config.batch_size = 64;
config.num_epochs = 100;
config.learning_rate_g = 0.0002f;
config.learning_rate_d = 0.0002f;

// 创建GAN
VanillaGAN gan(config, 784, {256, 512, 1024}, {512, 256});

// 训练
std::vector<Tensor> dataset = load_mnist_data();
gan.train(dataset);

// 生成样本
Tensor noise = gan.sample_noise(10);
Tensor generated = gan.generate(noise);
```

### 2. DCGAN (Deep Convolutional GAN)

```cpp
#include "gan/dcgan.hpp"

GANConfig config;
config.latent_dim = 100;

// 创建DCGAN
DCGAN dcgan(config, 3, 64);  // 3通道，64x64图像

// 训练
dcgan.train(image_dataset);

// 生成图像
Tensor noise = dcgan.sample_noise(16);
Tensor images = dcgan.generate(noise);
```

### 3. WGAN (Wasserstein GAN)

```cpp
#include "gan/wgan.hpp"

GANConfig config;
config.n_critic = 5;  // critic训练次数

// WGAN
WGAN wgan(config, 784);
wgan.train(dataset);

// WGAN-GP（带梯度惩罚）
config.lambda_gp = 10.0f;
WGAN_GP wgan_gp(config, 784);
wgan_gp.train(dataset);
```

### 4. LSGAN (Least Squares GAN)

使用最小二乘损失的GAN，训练更稳定。

## 条件GAN

### 1. CGAN (Conditional GAN)

```cpp
#include "gan/conditional_gan.hpp"

GANConfig config;
size_t num_classes = 10;

// 创建条件GAN
CGAN cgan(config, 784, num_classes);

// 训练
std::vector<Tensor> images;
std::vector<Tensor> labels;
// ... 加载数据
for (size_t i = 0; i < images.size(); ++i) {
    cgan.train_step_conditional(images[i], labels[i]);
}

// 生成指定类别的样本
Tensor noise = cgan.sample_noise(10);
Tensor class_labels = create_one_hot(5, num_classes);  // 生成类别5
Tensor generated = cgan.generate_conditional(noise, class_labels);
```

### 2. ACGAN (Auxiliary Classifier GAN)

```cpp
GANConfig config;
ACGAN acgan(config, 784, 10);

// 训练时同时优化分类损失
acgan.train_step_with_labels(images, labels);

// 生成指定类别
Tensor generated = acgan.generate_with_class(noise, class_labels);
```

### 3. InfoGAN (Information Maximizing GAN)

```cpp
GANConfig config;
size_t code_dim = 10;  // 隐变量维度

InfoGAN infogan(config, 784, code_dim);

// 生成时控制隐变量
Tensor noise = infogan.sample_noise(10);
Tensor code = create_code_vector(code_dim);
Tensor generated = infogan.generate_with_code(noise, code);
```

## 图像生成GAN

### 1. Pix2Pix (图像到图像翻译)

```cpp
#include "gan/image_translation_gan.hpp"

GANConfig config;
Pix2Pix pix2pix(config, 3, 256, 100.0f);  // lambda_l1=100

// 训练（需要配对数据）
Tensor input_images = load_input_images();
Tensor target_images = load_target_images();
pix2pix.train_step_paired(input_images, target_images);

// 图像翻译
Tensor translated = pix2pix.translate(input_images);
```

### 2. CycleGAN (无配对图像翻译)

```cpp
GANConfig config;
CycleGAN cyclegan(config, 3, 10.0f, 5.0f);  // lambda_cycle, lambda_identity

// 训练（不需要配对数据）
Tensor domain_A = load_domain_A_images();
Tensor domain_B = load_domain_B_images();
cyclegan.train_step_unpaired(domain_A, domain_B);

// 双向翻译
Tensor A_to_B = cyclegan.translate_AtoB(domain_A);
Tensor B_to_A = cyclegan.translate_BtoA(domain_B);
```

### 3. StyleGAN

```cpp
GANConfig config;
StyleGAN stylegan(config, 3, 1024, 0.9f);  // 1024x1024图像

// 生成高质量图像
Tensor noise = stylegan.sample_noise(1);
Tensor image = stylegan.generate(noise);

// 风格混合
Tensor noise1 = stylegan.sample_noise(1);
Tensor noise2 = stylegan.sample_noise(1);
Tensor mixed = stylegan.generate_with_style_mixing(noise1, noise2);
```

## 高级GAN

### 1. Self-Attention GAN (SAGAN)

```cpp
#include "gan/advanced_gan.hpp"

GANConfig config;
SAGAN sagan(config, 3, 64);

// 使用Hinge损失训练
sagan.train(dataset);

// 生成具有长距离依赖的图像
Tensor generated = sagan.generate(noise);
```

### 2. Spectral Normalization GAN (SNGAN)

```cpp
GANConfig config;
config.use_spectral_norm = true;

SNGAN sngan(config, 784);
sngan.train(dataset);
```

### 3. Progressive GAN (ProGAN)

```cpp
GANConfig config;
ProGAN progan(config, 3, 1024, 800000);

// 渐进式训练
progan.train(dataset);  // 自动从低分辨率增长到高分辨率
```

### 4. BigGAN

```cpp
GANConfig config;
BigGAN biggan(config, 3, 1000, 128, 1.0f);  // ImageNet 1000类

// 生成指定类别的高质量图像
Tensor generated = biggan.generate_with_class(noise, class_id);

// 截断技巧
Tensor truncated = biggan.generate_truncated(noise, 0.5f);
```

## GAN应用

### 1. 超分辨率 (SRGAN)

```cpp
#include "gan/gan_applications.hpp"

GANConfig config;
SRGAN srgan(config, 4, 1.0f);  // 4倍上采样

// 训练
Tensor low_res = load_low_res_images();
Tensor high_res = load_high_res_images();
srgan.train_step_sr(low_res, high_res);

// 超分辨率
Tensor upscaled = srgan.upscale(low_res);
```

### 2. 图像修复 (Inpainting)

```cpp
GANConfig config;
InpaintingGAN inpainting(config, 3, 10.0f);

// 训练
Tensor images = load_images();
Tensor masks = create_random_masks();
inpainting.train_step_inpainting(images, masks);

// 修复图像
Tensor masked_image = apply_mask(image, mask);
Tensor inpainted = inpainting.inpaint(masked_image, mask);
```

### 3. 数据增强

```cpp
GANConfig config;
DataAugmentationGAN data_gan(config, 784, 10);

// 训练
data_gan.train_with_labels(dataset, labels);

// 生成增强样本
std::vector<Tensor> augmented = data_gan.generate_augmented_samples(1000, 5);
```

### 4. 文本到图像

```cpp
GANConfig config;
Text2ImageGAN text2img(config, 256, 3);

// 训练
Tensor images = load_images();
Tensor text_embeddings = encode_text_descriptions();
text2img.train_step_text2image(images, text_embeddings);

// 从文本生成图像
Tensor text_emb = encode_text("a red car");
Tensor noise = text2img.sample_noise(1);
Tensor generated = text2img.generate_from_text(text_emb, noise);
```

## 训练技巧

### 1. 标签平滑

```cpp
#include "gan/gan_training_tricks.hpp"

GANTrainingTricks tricks;
tricks.enable_label_smoothing(0.1f);

// 在训练中使用
Tensor real_labels = create_labels(batch_size, 1.0f);
Tensor smoothed = tricks.smooth_labels(real_labels, true);
```

### 2. 经验重放

```cpp
tricks.enable_experience_replay(50);

// 训练判别器时使用历史生成的图像
Tensor fake_images = generator.forward(noise);
Tensor replay_images = tricks.get_replay_images(fake_images);
tricks.update_replay_buffer(fake_images);
```

### 3. 噪声注入

```cpp
tricks.enable_noise_injection(0.1f);

// 在训练早期添加噪声
Tensor noisy_real = tricks.apply_noise(real_data, epoch);
```

### 4. 自适应数据增强

```cpp
tricks.enable_adaptive_augmentation(0.6f);

// 自动调整增强概率
Tensor augmented = tricks.apply_augmentation(images);
```

### 5. 梯度累积

```cpp
tricks.enable_gradient_accumulation(4);

// 累积多个批次的梯度
for (size_t i = 0; i < 4; ++i) {
    auto grads = compute_gradients(batch);
    gradient_accumulation.accumulate(grads);
}

if (gradient_accumulation.should_update()) {
    auto accumulated = gradient_accumulation.get_accumulated_grads();
    optimizer.step(params, accumulated);
    gradient_accumulation.reset();
}
```

### 6. 特征匹配

```cpp
FeatureMatching fm(discriminator, 2);

// 计算特征匹配损失
Tensor real_features = fm.extract_features(real_data);
Tensor fake_features = fm.extract_features(fake_data);
float fm_loss = fm.compute_loss(real_features, fake_features);
```

### 7. 小批量判别

```cpp
MinibatchDiscrimination mbd(512, 100, 5);

// 在判别器中添加小批量判别层
Tensor features = discriminator_features(input);
Tensor mb_features = mbd.forward(features);
```

### 8. 虚拟批归一化

```cpp
VirtualBatchNorm vbn(64);

// 设置参考批次
Tensor reference = load_reference_batch();
vbn.set_reference_batch(reference);

// 使用虚拟批归一化
Tensor normalized = vbn.forward(input);
```

## 损失函数

### 1. Binary Cross Entropy (原始GAN)

```cpp
float loss = GANLoss::binary_cross_entropy(pred, target);
Tensor grad = GANLoss::binary_cross_entropy_grad(pred, target);
```

### 2. Wasserstein Loss (WGAN)

```cpp
float loss = GANLoss::wasserstein_loss(pred, is_real);
Tensor grad = GANLoss::wasserstein_loss_grad(pred, is_real);
```

### 3. Hinge Loss (SAGAN)

```cpp
float loss = GANLoss::hinge_loss(pred, is_real);
Tensor grad = GANLoss::hinge_loss_grad(pred, is_real);
```

### 4. Least Squares Loss (LSGAN)

```cpp
float loss = GANLoss::mean_squared_error(pred, target);
Tensor grad = GANLoss::mean_squared_error_grad(pred, target);
```

## 优化器

### Adam优化器

```cpp
AdamOptimizer optimizer(0.0002f, 0.5f, 0.999f);
optimizer.step(params, grads);
```

### RMSprop优化器

```cpp
RMSpropOptimizer optimizer(0.00005f, 0.99f);
optimizer.step(params, grads);
```

### 两时间尺度更新规则

```cpp
TwoTimescaleUpdateRule ttur(0.0001f, 0.0004f);
auto g_optimizer = ttur.create_generator_optimizer();
auto d_optimizer = ttur.create_discriminator_optimizer();
```

## 评估指标

### Inception Score (IS)

用于评估生成图像的质量和多样性。

### Fréchet Inception Distance (FID)

衡量生成图像与真实图像分布的距离。

## 最佳实践

### 1. 稳定训练

- 使用标签平滑
- 使用谱归一化
- 使用两时间尺度更新规则
- 添加噪声到输入

### 2. 提高质量

- 使用Self-Attention
- 使用渐进式训练
- 使用风格混合
- 使用截断技巧

### 3. 加速训练

- 使用梯度累积
- 使用混合精度训练
- 使用经验重放
- 批量大小调优

### 4. 防止模式崩溃

- 使用小批量判别
- 使用特征匹配
- 使用Unrolled GAN
- 使用多个判别器

## 示例：完整训练流程

```cpp
#include "gan/dcgan.hpp"
#include "gan/gan_training_tricks.hpp"

// 配置
GANConfig config;
config.latent_dim = 100;
config.batch_size = 64;
config.num_epochs = 100;
config.learning_rate_g = 0.0002f;
config.learning_rate_d = 0.0002f;

// 创建GAN
DCGAN gan(config, 3, 64);

// 启用训练技巧
GANTrainingTricks tricks;
tricks.enable_label_smoothing(0.1f);
tricks.enable_experience_replay(50);
tricks.enable_noise_injection(0.1f);

// 加载数据
std::vector<Tensor> dataset = load_celeba_dataset();

// 训练循环
for (size_t epoch = 0; epoch < config.num_epochs; ++epoch) {
    auto batches = utils::create_mini_batches(dataset, config.batch_size);
    
    for (const auto& batch : batches) {
        // 应用训练技巧
        Tensor real_data = tricks.apply_noise(batch, epoch);
        real_data = tricks.apply_augmentation(real_data);
        
        // 训练步骤
        gan.train_step(real_data);
    }
    
    // 保存检查点
    if ((epoch + 1) % 10 == 0) {
        gan.save_checkpoint("checkpoint_epoch_" + std::to_string(epoch + 1));
        
        // 生成样本
        Tensor noise = gan.sample_noise(16);
        Tensor samples = gan.generate(noise);
        save_images(samples, "samples_epoch_" + std::to_string(epoch + 1));
    }
}
```

## 性能优化

1. **内存优化**：使用梯度检查点
2. **计算优化**：使用混合精度训练
3. **并行化**：多GPU训练
4. **缓存**：缓存判别器特征

## 注意事项

1. GAN训练可能不稳定，需要仔细调参
2. 不同的GAN变体适用于不同的任务
3. 训练技巧的组合使用效果更好
4. 定期保存检查点以防训练崩溃
5. 使用适当的评估指标监控训练进度

## 参考文献

- Goodfellow et al. "Generative Adversarial Networks" (2014)
- Radford et al. "Unsupervised Representation Learning with DCGANs" (2015)
- Arjovsky et al. "Wasserstein GAN" (2017)
- Gulrajani et al. "Improved Training of Wasserstein GANs" (2017)
- Zhang et al. "Self-Attention Generative Adversarial Networks" (2018)
- Karras et al. "Progressive Growing of GANs" (2017)
- Karras et al. "A Style-Based Generator Architecture for GANs" (2018)
