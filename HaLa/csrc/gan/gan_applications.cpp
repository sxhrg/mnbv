#include "gan_applications.hpp"
#include "vanilla_gan.hpp"

namespace hala {
namespace gan {

// SRGAN实现
SRGANGenerator::SRGANGenerator(size_t num_channels, size_t num_residual_blocks,
                               size_t upscale_factor)
    : num_residual_blocks(num_residual_blocks), upscale_factor(upscale_factor) {

    size_t nf = 64;

    // 初始卷积
    layers.push_back(std::make_unique<Conv2dLayer>(num_channels, nf, 9, 1, 4));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    // 残差块
    for (size_t i = 0; i < num_residual_blocks; ++i) {
        layers.push_back(std::make_unique<Conv2dLayer>(nf, nf, 3, 1, 1));
        layers.push_back(std::make_unique<BatchNormLayer>(nf));
        layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));
        layers.push_back(std::make_unique<Conv2dLayer>(nf, nf, 3, 1, 1));
        layers.push_back(std::make_unique<BatchNormLayer>(nf));
    }

    // 上采样层
    for (size_t i = 0; i < upscale_factor / 2; ++i) {
        layers.push_back(std::make_unique<ConvTranspose2dLayer>(nf, nf, 4, 2, 1));
        layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));
    }

    // 输出层
    layers.push_back(std::make_unique<Conv2dLayer>(nf, num_channels, 9, 1, 4));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::TANH));
}

Tensor SRGANGenerator::forward(const Tensor& low_res_image) {
    Tensor output = low_res_image;
    for (auto& layer : layers) {
        output = layer->forward(output);
    }
    return output;
}

Tensor SRGANGenerator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }
    return grad;
}

std::vector<Tensor> SRGANGenerator::parameters() const {
    std::vector<Tensor> params;
    for (const auto& layer : layers) {
        auto p = layer->parameters();
        params.insert(params.end(), p.begin(), p.end());
    }
    return params;
}

std::vector<Tensor> SRGANGenerator::gradients() const {
    std::vector<Tensor> grads;
    for (const auto& layer : layers) {
        auto g = layer->gradients();
        grads.insert(grads.end(), g.begin(), g.end());
    }
    return grads;
}

// SRGAN主类实现
SRGAN::SRGAN(const GANConfig& config, size_t upscale_factor, float lambda_content)
    : GANBase(config), upscale_factor(upscale_factor), lambda_content(lambda_content) {

    generator = std::make_unique<SRGANGenerator>(3, 16, upscale_factor);
    discriminator = std::make_unique<SRGANDiscriminator>(3);
}

Tensor SRGAN::generate(const Tensor& noise) {
    return generator->forward(noise);
}

Tensor SRGAN::upscale(const Tensor& low_res_image) {
    return generator->forward(low_res_image);
}

float SRGAN::discriminate(const Tensor& input) {
    Tensor output = discriminator->forward(input);
    return output.mean();
}

void SRGAN::train_step(const Tensor& real_data) {
    // SRGAN需要低分辨率和高分辨率配对数据
    train_step_sr(real_data, real_data);
}

void SRGAN::train_step_sr(const Tensor& low_res, const Tensor& high_res) {
    size_t batch_size = low_res.shape[0];

    // 生成超分辨率图像
    Tensor sr_images = generator->forward(low_res);

    // 训练判别器
    Tensor real_output = discriminator->forward(high_res);
    Tensor real_labels({batch_size, 1});
    for (auto& val : real_labels.data) val = 1.0f;

    float d_loss_real = GANLoss::binary_cross_entropy(real_output, real_labels);
    Tensor d_grad_real = GANLoss::binary_cross_entropy_grad(real_output, real_labels);
    discriminator->backward(d_grad_real);

    Tensor fake_output = discriminator->forward(sr_images);
    Tensor fake_labels({batch_size, 1});
    for (auto& val : fake_labels.data) val = 0.0f;

    float d_loss_fake = GANLoss::binary_cross_entropy(fake_output, fake_labels);
    Tensor d_grad_fake = GANLoss::binary_cross_entropy_grad(fake_output, fake_labels);
    discriminator->backward(d_grad_fake);

    float d_loss = (d_loss_real + d_loss_fake) / 2.0f;
    auto d_params = discriminator->parameters();
    auto d_grads = discriminator->gradients();
    optimizer_d->step(d_params, d_grads);

    // 训练生成器
    sr_images = generator->forward(low_res);
    fake_output = discriminator->forward(sr_images);

    for (auto& val : real_labels.data) val = 1.0f;
    float g_loss_adv = GANLoss::binary_cross_entropy(fake_output, real_labels);

    // 内容损失（MSE）
    float content_loss = compute_content_loss(sr_images, high_res);
    float g_loss = g_loss_adv + lambda_content * content_loss;

    Tensor g_grad = GANLoss::binary_cross_entropy_grad(fake_output, real_labels);
    Tensor d_grad = discriminator->backward(g_grad);
    generator->backward(d_grad);

    auto g_params = generator->parameters();
    auto g_grads = generator->gradients();
    optimizer_g->step(g_params, g_grads);

    g_losses.push_back(g_loss);
    d_losses.push_back(d_loss);
}

float SRGAN::compute_content_loss(const Tensor& pred, const Tensor& target) {
    float loss = 0.0f;
    for (size_t i = 0; i < pred.data.size(); ++i) {
        float diff = pred.data[i] - target.data[i];
        loss += diff * diff;
    }
    return loss / pred.data.size();
}

// InpaintingGAN实现
InpaintingGenerator::InpaintingGenerator(size_t num_channels)
    : num_channels(num_channels) {

    size_t nf = 64;

    // 编码器
    encoder_layers.push_back(std::make_unique<Conv2dLayer>(num_channels + 1, nf, 4, 2, 1));
    encoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    encoder_layers.push_back(std::make_unique<Conv2dLayer>(nf, nf * 2, 4, 2, 1));
    encoder_layers.push_back(std::make_unique<BatchNormLayer>(nf * 2));
    encoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    encoder_layers.push_back(std::make_unique<Conv2dLayer>(nf * 2, nf * 4, 4, 2, 1));
    encoder_layers.push_back(std::make_unique<BatchNormLayer>(nf * 4));
    encoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    // 解码器
    decoder_layers.push_back(std::make_unique<ConvTranspose2dLayer>(nf * 4, nf * 2, 4, 2, 1));
    decoder_layers.push_back(std::make_unique<BatchNormLayer>(nf * 2));
    decoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    decoder_layers.push_back(std::make_unique<ConvTranspose2dLayer>(nf * 2, nf, 4, 2, 1));
    decoder_layers.push_back(std::make_unique<BatchNormLayer>(nf));
    decoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    decoder_layers.push_back(std::make_unique<ConvTranspose2dLayer>(nf, num_channels, 4, 2, 1));
    decoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::TANH));
}

Tensor InpaintingGenerator::forward(const Tensor& masked_image, const Tensor& mask) {
    // 连接图像和mask
    size_t batch_size = masked_image.shape[0];
    Tensor input({batch_size, num_channels + 1, masked_image.shape[2], masked_image.shape[3]});

    // 简化的连接操作
    for (size_t i = 0; i < masked_image.data.size(); ++i) {
        input.data[i] = masked_image.data[i];
    }
    for (size_t i = 0; i < mask.data.size(); ++i) {
        input.data[masked_image.data.size() + i] = mask.data[i];
    }

    Tensor output = input;
    for (auto& layer : encoder_layers) {
        output = layer->forward(output);
    }
    for (auto& layer : decoder_layers) {
        output = layer->forward(output);
    }

    return output;
}

Tensor InpaintingGenerator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;
    for (auto it = decoder_layers.rbegin(); it != decoder_layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }
    for (auto it = encoder_layers.rbegin(); it != encoder_layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }
    return grad;
}

std::vector<Tensor> InpaintingGenerator::parameters() const {
    std::vector<Tensor> params;
    for (const auto& layer : encoder_layers) {
        auto p = layer->parameters();
        params.insert(params.end(), p.begin(), p.end());
    }
    for (const auto& layer : decoder_layers) {
        auto p = layer->parameters();
        params.insert(params.end(), p.begin(), p.end());
    }
    return params;
}

std::vector<Tensor> InpaintingGenerator::gradients() const {
    std::vector<Tensor> grads;
    for (const auto& layer : encoder_layers) {
        auto g = layer->gradients();
        grads.insert(grads.end(), g.begin(), g.end());
    }
    for (const auto& layer : decoder_layers) {
        auto g = layer->gradients();
        grads.insert(grads.end(), g.begin(), g.end());
    }
    return grads;
}

// InpaintingGAN主类实现
InpaintingGAN::InpaintingGAN(const GANConfig& config, size_t num_channels,
                             float lambda_reconstruction)
    : GANBase(config), num_channels(num_channels),
      lambda_reconstruction(lambda_reconstruction) {

    generator = std::make_unique<InpaintingGenerator>(num_channels);
    discriminator = std::make_unique<InpaintingDiscriminator>(num_channels);
}

Tensor InpaintingGAN::generate(const Tensor& noise) {
    Tensor mask({noise.shape[0], 1, noise.shape[2], noise.shape[3]});
    return generator->forward(noise, mask);
}

Tensor InpaintingGAN::inpaint(const Tensor& masked_image, const Tensor& mask) {
    return generator->forward(masked_image, mask);
}

float InpaintingGAN::discriminate(const Tensor& input) {
    auto outputs = discriminator->forward(input);
    return (outputs.first.mean() + outputs.second.mean()) / 2.0f;
}

void InpaintingGAN::train_step(const Tensor& real_data) {
    // 创建随机mask
    size_t batch_size = real_data.shape[0];
    Tensor mask({batch_size, 1, real_data.shape[2], real_data.shape[3]});

    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    for (auto& val : mask.data) {
        val = dist(rng) > 0.5f ? 1.0f : 0.0f;
    }

    train_step_inpainting(real_data, mask);
}

void InpaintingGAN::train_step_inpainting(const Tensor& images, const Tensor& masks) {
    size_t batch_size = images.shape[0];

    // 创建masked图像
    Tensor masked_images = images;
    for (size_t i = 0; i < images.data.size(); ++i) {
        size_t mask_idx = i / (images.shape[1]);  // 简化的mask索引
        if (mask_idx < masks.data.size() && masks.data[mask_idx] < 0.5f) {
            masked_images.data[i] = 0.0f;
        }
    }

    // 生成修复图像
    Tensor inpainted = generator->forward(masked_images, masks);

    // 训练判别器
    auto real_outputs = discriminator->forward(images);
    auto fake_outputs = discriminator->forward(inpainted);

    Tensor real_labels({batch_size, 1});
    for (auto& val : real_labels.data) val = 1.0f;
    Tensor fake_labels({batch_size, 1});
    for (auto& val : fake_labels.data) val = 0.0f;

    float d_loss_real = (GANLoss::binary_cross_entropy(real_outputs.first, real_labels) +
                        GANLoss::binary_cross_entropy(real_outputs.second, real_labels)) / 2.0f;
    float d_loss_fake = (GANLoss::binary_cross_entropy(fake_outputs.first, fake_labels) +
                        GANLoss::binary_cross_entropy(fake_outputs.second, fake_labels)) / 2.0f;

    float d_loss = (d_loss_real + d_loss_fake) / 2.0f;

    // 更新判别器（简化）
    auto d_params = discriminator->parameters();
    auto d_grads = discriminator->gradients();
    optimizer_d->step(d_params, d_grads);

    // 训练生成器
    inpainted = generator->forward(masked_images, masks);
    fake_outputs = discriminator->forward(inpainted);

    for (auto& val : real_labels.data) val = 1.0f;
    float g_loss_adv = (GANLoss::binary_cross_entropy(fake_outputs.first, real_labels) +
                       GANLoss::binary_cross_entropy(fake_outputs.second, real_labels)) / 2.0f;

    // 重建损失
    float recon_loss = 0.0f;
    for (size_t i = 0; i < inpainted.data.size(); ++i) {
        float diff = inpainted.data[i] - images.data[i];
        recon_loss += diff * diff;
    }
    recon_loss /= inpainted.data.size();

    float g_loss = g_loss_adv + lambda_reconstruction * recon_loss;

    auto g_params = generator->parameters();
    auto g_grads = generator->gradients();
    optimizer_g->step(g_params, g_grads);

    g_losses.push_back(g_loss);
    d_losses.push_back(d_loss);
}

// 其他应用实现省略以节省空间

} // namespace gan
} // namespace hala
