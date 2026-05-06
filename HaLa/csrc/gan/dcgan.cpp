#include "dcgan.hpp"

namespace hala {
namespace gan {

// DCGANGenerator实现
DCGANGenerator::DCGANGenerator(size_t latent_dim, size_t num_channels, size_t image_size)
    : latent_dim(latent_dim), num_channels(num_channels), image_size(image_size) {

    // DCGAN生成器架构：
    // 输入: latent_dim维噪声
    // 通过转置卷积逐步上采样到目标图像大小

    size_t ngf = 64;  // 生成器特征图数量

    // 初始全连接层：latent_dim -> (ngf*8) * 4 * 4
    layers.push_back(std::make_unique<LinearLayer>(latent_dim, ngf * 8 * 4 * 4));
    layers.push_back(std::make_unique<BatchNormLayer>(ngf * 8 * 4 * 4));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    // 转置卷积层1: (ngf*8) x 4 x 4 -> (ngf*4) x 8 x 8
    layers.push_back(std::make_unique<ConvTranspose2dLayer>(ngf * 8, ngf * 4, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(ngf * 4));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    // 转置卷积层2: (ngf*4) x 8 x 8 -> (ngf*2) x 16 x 16
    layers.push_back(std::make_unique<ConvTranspose2dLayer>(ngf * 4, ngf * 2, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(ngf * 2));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    // 转置卷积层3: (ngf*2) x 16 x 16 -> ngf x 32 x 32
    layers.push_back(std::make_unique<ConvTranspose2dLayer>(ngf * 2, ngf, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(ngf));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    // 输出层: ngf x 32 x 32 -> num_channels x 64 x 64
    layers.push_back(std::make_unique<ConvTranspose2dLayer>(ngf, num_channels, 4, 2, 1));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::TANH));
}

Tensor DCGANGenerator::forward(const Tensor& noise) {
    Tensor output = noise;
    for (auto& layer : layers) {
        output = layer->forward(output);
    }
    return output;
}

Tensor DCGANGenerator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }
    return grad;
}

std::vector<Tensor> DCGANGenerator::parameters() const {
    std::vector<Tensor> params;
    for (const auto& layer : layers) {
        auto layer_params = layer->parameters();
        params.insert(params.end(), layer_params.begin(), layer_params.end());
    }
    return params;
}

std::vector<Tensor> DCGANGenerator::gradients() const {
    std::vector<Tensor> grads;
    for (const auto& layer : layers) {
        auto layer_grads = layer->gradients();
        grads.insert(grads.end(), layer_grads.begin(), layer_grads.end());
    }
    return grads;
}

// DCGANDiscriminator实现
DCGANDiscriminator::DCGANDiscriminator(size_t num_channels, size_t image_size)
    : num_channels(num_channels), image_size(image_size) {

    size_t ndf = 64;  // 判别器特征图数量

    // 卷积层1: num_channels x 64 x 64 -> ndf x 32 x 32
    layers.push_back(std::make_unique<Conv2dLayer>(num_channels, ndf, 4, 2, 1));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    // 卷积层2: ndf x 32 x 32 -> (ndf*2) x 16 x 16
    layers.push_back(std::make_unique<Conv2dLayer>(ndf, ndf * 2, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(ndf * 2));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    // 卷积层3: (ndf*2) x 16 x 16 -> (ndf*4) x 8 x 8
    layers.push_back(std::make_unique<Conv2dLayer>(ndf * 2, ndf * 4, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(ndf * 4));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    // 卷积层4: (ndf*4) x 8 x 8 -> (ndf*8) x 4 x 4
    layers.push_back(std::make_unique<Conv2dLayer>(ndf * 4, ndf * 8, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(ndf * 8));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));

    // 输出层: (ndf*8) x 4 x 4 -> 1
    layers.push_back(std::make_unique<Conv2dLayer>(ndf * 8, 1, 4, 1, 0));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::SIGMOID));
}

Tensor DCGANDiscriminator::forward(const Tensor& input) {
    Tensor output = input;
    for (auto& layer : layers) {
        output = layer->forward(output);
    }
    return output;
}

Tensor DCGANDiscriminator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }
    return grad;
}

std::vector<Tensor> DCGANDiscriminator::parameters() const {
    std::vector<Tensor> params;
    for (const auto& layer : layers) {
        auto layer_params = layer->parameters();
        params.insert(params.end(), layer_params.begin(), layer_params.end());
    }
    return params;
}

std::vector<Tensor> DCGANDiscriminator::gradients() const {
    std::vector<Tensor> grads;
    for (const auto& layer : layers) {
        auto layer_grads = layer->gradients();
        grads.insert(grads.end(), layer_grads.begin(), layer_grads.end());
    }
    return grads;
}

// DCGAN实现
DCGAN::DCGAN(const GANConfig& config, size_t num_channels, size_t image_size)
    : GANBase(config), num_channels(num_channels), image_size(image_size) {

    generator = std::make_unique<DCGANGenerator>(config.latent_dim, num_channels, image_size);
    discriminator = std::make_unique<DCGANDiscriminator>(num_channels, image_size);
}

Tensor DCGAN::generate(const Tensor& noise) {
    return generator->forward(noise);
}

float DCGAN::discriminate(const Tensor& input) {
    Tensor output = discriminator->forward(input);
    return output.mean();
}

void DCGAN::train_step(const Tensor& real_data) {
    size_t batch_size = real_data.shape[0];

    // 训练判别器
    Tensor real_output = discriminator->forward(real_data);
    Tensor real_labels({batch_size, 1});
    for (auto& val : real_labels.data) val = 1.0f;

    float d_loss_real = GANLoss::binary_cross_entropy(real_output, real_labels);
    Tensor d_grad_real = GANLoss::binary_cross_entropy_grad(real_output, real_labels);
    discriminator->backward(d_grad_real);

    Tensor noise = sample_noise(batch_size);
    Tensor fake_data = generator->forward(noise);
    Tensor fake_output = discriminator->forward(fake_data);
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
    noise = sample_noise(batch_size);
    fake_data = generator->forward(noise);
    fake_output = discriminator->forward(fake_data);

    for (auto& val : real_labels.data) val = 1.0f;
    float g_loss = GANLoss::binary_cross_entropy(fake_output, real_labels);
    Tensor g_grad = GANLoss::binary_cross_entropy_grad(fake_output, real_labels);

    Tensor d_grad = discriminator->backward(g_grad);
    generator->backward(d_grad);

    auto g_params = generator->parameters();
    auto g_grads = generator->gradients();
    optimizer_g->step(g_params, g_grads);

    g_losses.push_back(g_loss);
    d_losses.push_back(d_loss);
}

} // namespace gan
} // namespace hala
