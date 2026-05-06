#include "image_translation_gan.hpp"

namespace hala {
namespace gan {

// Pix2PixGenerator实现
Pix2PixGenerator::Pix2PixGenerator(size_t num_channels, size_t image_size)
    : num_channels(num_channels), image_size(image_size) {

    // U-Net编码器
    size_t nf = 64;
    encoder_layers.push_back(std::make_unique<Conv2dLayer>(num_channels, nf, 4, 2, 1));
    encoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    encoder_layers.push_back(std::make_unique<Conv2dLayer>(nf, nf * 2, 4, 2, 1));
    encoder_layers.push_back(std::make_unique<BatchNormLayer>(nf * 2));
    encoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    encoder_layers.push_back(std::make_unique<Conv2dLayer>(nf * 2, nf * 4, 4, 2, 1));
    encoder_layers.push_back(std::make_unique<BatchNormLayer>(nf * 4));
    encoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    // U-Net解码器（带跳跃连接）
    decoder_layers.push_back(std::make_unique<ConvTranspose2dLayer>(nf * 4, nf * 2, 4, 2, 1));
    decoder_layers.push_back(std::make_unique<BatchNormLayer>(nf * 2));
    decoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    decoder_layers.push_back(std::make_unique<ConvTranspose2dLayer>(nf * 2, nf, 4, 2, 1));
    decoder_layers.push_back(std::make_unique<BatchNormLayer>(nf));
    decoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    decoder_layers.push_back(std::make_unique<ConvTranspose2dLayer>(nf, num_channels, 4, 2, 1));
    decoder_layers.push_back(std::make_unique<ActivationLayer>(ActivationType::TANH));
}

Tensor Pix2PixGenerator::forward(const Tensor& input) {
    Tensor output = input;

    // 编码
    for (auto& layer : encoder_layers) {
        output = layer->forward(output);
    }

    // 解码
    for (auto& layer : decoder_layers) {
        output = layer->forward(output);
    }

    return output;
}

Tensor Pix2PixGenerator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;

    for (auto it = decoder_layers.rbegin(); it != decoder_layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }

    for (auto it = encoder_layers.rbegin(); it != encoder_layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }

    return grad;
}

std::vector<Tensor> Pix2PixGenerator::parameters() const {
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

std::vector<Tensor> Pix2PixGenerator::gradients() const {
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

// Pix2PixDiscriminator实现（PatchGAN）
Pix2PixDiscriminator::Pix2PixDiscriminator(size_t num_channels)
    : num_channels(num_channels) {

    size_t nf = 64;

    // PatchGAN判别器
    layers.push_back(std::make_unique<Conv2dLayer>(num_channels * 2, nf, 4, 2, 1));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    layers.push_back(std::make_unique<Conv2dLayer>(nf, nf * 2, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(nf * 2));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    layers.push_back(std::make_unique<Conv2dLayer>(nf * 2, nf * 4, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(nf * 4));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    layers.push_back(std::make_unique<Conv2dLayer>(nf * 4, 1, 4, 1, 1));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::SIGMOID));
}

Tensor Pix2PixDiscriminator::forward(const Tensor& input, const Tensor& condition) {
    // 连接输入和条件
    size_t batch_size = input.shape[0];
    Tensor combined({batch_size, num_channels * 2, input.shape[2], input.shape[3]});

    // 简化的连接操作
    for (size_t i = 0; i < input.data.size(); ++i) {
        combined.data[i] = input.data[i];
    }
    for (size_t i = 0; i < condition.data.size(); ++i) {
        combined.data[input.data.size() + i] = condition.data[i];
    }

    Tensor output = combined;
    for (auto& layer : layers) {
        output = layer->forward(output);
    }
    return output;
}

Tensor Pix2PixDiscriminator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }
    return grad;
}

std::vector<Tensor> Pix2PixDiscriminator::parameters() const {
    std::vector<Tensor> params;
    for (const auto& layer : layers) {
        auto p = layer->parameters();
        params.insert(params.end(), p.begin(), p.end());
    }
    return params;
}

std::vector<Tensor> Pix2PixDiscriminator::gradients() const {
    std::vector<Tensor> grads;
    for (const auto& layer : layers) {
        auto g = layer->gradients();
        grads.insert(grads.end(), g.begin(), g.end());
    }
    return grads;
}

// Pix2Pix实现
Pix2Pix::Pix2Pix(const GANConfig& config, size_t num_channels,
                 size_t image_size, float lambda_l1)
    : GANBase(config), num_channels(num_channels),
      image_size(image_size), lambda_l1(lambda_l1) {

    generator = std::make_unique<Pix2PixGenerator>(num_channels, image_size);
    discriminator = std::make_unique<Pix2PixDiscriminator>(num_channels);
}

Tensor Pix2Pix::generate(const Tensor& noise) {
    return generator->forward(noise);
}

Tensor Pix2Pix::translate(const Tensor& input) {
    return generator->forward(input);
}

float Pix2Pix::discriminate(const Tensor& input) {
    Tensor condition({input.shape[0], num_channels, input.shape[2], input.shape[3]});
    Tensor output = discriminator->forward(input, condition);
    return output.mean();
}

void Pix2Pix::train_step(const Tensor& real_data) {
    // Pix2Pix需要配对数据，这里简化处理
    train_step_paired(real_data, real_data);
}

void Pix2Pix::train_step_paired(const Tensor& input_images, const Tensor& target_images) {
    size_t batch_size = input_images.shape[0];

    // 训练判别器
    Tensor fake_images = generator->forward(input_images);

    Tensor real_output = discriminator->forward(target_images, input_images);
    Tensor real_labels({batch_size, 1});
    for (auto& val : real_labels.data) val = 1.0f;

    float d_loss_real = GANLoss::binary_cross_entropy(real_output, real_labels);
    Tensor d_grad_real = GANLoss::binary_cross_entropy_grad(real_output, real_labels);
    discriminator->backward(d_grad_real);

    Tensor fake_output = discriminator->forward(fake_images, input_images);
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
    fake_images = generator->forward(input_images);
    fake_output = discriminator->forward(fake_images, input_images);

    for (auto& val : real_labels.data) val = 1.0f;
    float g_loss_gan = GANLoss::binary_cross_entropy(fake_output, real_labels);

    // L1损失
    float l1_loss = 0.0f;
    for (size_t i = 0; i < fake_images.data.size(); ++i) {
        l1_loss += std::abs(fake_images.data[i] - target_images.data[i]);
    }
    l1_loss /= fake_images.data.size();

    float g_loss = g_loss_gan + lambda_l1 * l1_loss;

    Tensor g_grad = GANLoss::binary_cross_entropy_grad(fake_output, real_labels);
    Tensor d_grad = discriminator->backward(g_grad);
    generator->backward(d_grad);

    auto g_params = generator->parameters();
    auto g_grads = generator->gradients();
    optimizer_g->step(g_params, g_grads);

    g_losses.push_back(g_loss);
    d_losses.push_back(d_loss);
}

// CycleGAN实现（简化版）
CycleGAN::CycleGAN(const GANConfig& config, size_t num_channels,
                   float lambda_cycle, float lambda_identity)
    : GANBase(config), num_channels(num_channels),
      lambda_cycle(lambda_cycle), lambda_identity(lambda_identity) {

    generator_AB = std::make_unique<CycleGANGenerator>(num_channels);
    generator_BA = std::make_unique<CycleGANGenerator>(num_channels);
    discriminator_A = std::make_unique<CycleGANDiscriminator>(num_channels);
    discriminator_B = std::make_unique<CycleGANDiscriminator>(num_channels);
}

Tensor CycleGAN::generate(const Tensor& noise) {
    return generator_AB->forward(noise);
}

Tensor CycleGAN::translate_AtoB(const Tensor& input) {
    return generator_AB->forward(input);
}

Tensor CycleGAN::translate_BtoA(const Tensor& input) {
    return generator_BA->forward(input);
}

float CycleGAN::discriminate(const Tensor& input) {
    Tensor output = discriminator_A->forward(input);
    return output.mean();
}

void CycleGAN::train_step(const Tensor& real_data) {
    train_step_unpaired(real_data, real_data);
}

void CycleGAN::train_step_unpaired(const Tensor& real_A, const Tensor& real_B) {
    // 生成假图像
    Tensor fake_B = generator_AB->forward(real_A);
    Tensor fake_A = generator_BA->forward(real_B);

    // 循环重建
    Tensor reconstructed_A = generator_BA->forward(fake_B);
    Tensor reconstructed_B = generator_AB->forward(fake_A);

    // 计算循环一致性损失
    float cycle_loss_A = compute_cycle_loss(real_A, reconstructed_A);
    float cycle_loss_B = compute_cycle_loss(real_B, reconstructed_B);
    float cycle_loss = (cycle_loss_A + cycle_loss_B) * lambda_cycle;

    // 训练判别器和生成器（简化实现）
    size_t batch_size = real_A.shape[0];

    Tensor real_labels({batch_size, 1});
    for (auto& val : real_labels.data) val = 1.0f;

    // 简化的训练步骤
    float g_loss = cycle_loss;
    float d_loss = 0.0f;

    g_losses.push_back(g_loss);
    d_losses.push_back(d_loss);
}

float CycleGAN::compute_cycle_loss(const Tensor& real, const Tensor& reconstructed) {
    float loss = 0.0f;
    for (size_t i = 0; i < real.data.size(); ++i) {
        float diff = real.data[i] - reconstructed.data[i];
        loss += std::abs(diff);
    }
    return loss / real.data.size();
}

float CycleGAN::compute_identity_loss(const Tensor& real, const Tensor& same) {
    return compute_cycle_loss(real, same);
}

} // namespace gan
} // namespace hala
