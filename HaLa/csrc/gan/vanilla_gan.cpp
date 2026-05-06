#include "vanilla_gan.hpp"
#include <stdexcept>

namespace hala {
namespace gan {

// VanillaGenerator实现
VanillaGenerator::VanillaGenerator(size_t latent_dim, size_t output_dim,
                                   const std::vector<size_t>& hidden_dims)
    : latent_dim(latent_dim), output_dim(output_dim) {

    size_t prev_dim = latent_dim;

    // 构建隐藏层
    for (size_t hidden_dim : hidden_dims) {
        layers.push_back(std::make_unique<LinearLayer>(prev_dim, hidden_dim));
        layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));
        prev_dim = hidden_dim;
    }

    // 输出层
    layers.push_back(std::make_unique<LinearLayer>(prev_dim, output_dim));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::TANH));
}

Tensor VanillaGenerator::forward(const Tensor& noise) {
    Tensor output = noise;
    for (auto& layer : layers) {
        output = layer->forward(output);
    }
    return output;
}

Tensor VanillaGenerator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }
    return grad;
}

std::vector<Tensor> VanillaGenerator::parameters() const {
    std::vector<Tensor> params;
    for (const auto& layer : layers) {
        auto layer_params = layer->parameters();
        params.insert(params.end(), layer_params.begin(), layer_params.end());
    }
    return params;
}

std::vector<Tensor> VanillaGenerator::gradients() const {
    std::vector<Tensor> grads;
    for (const auto& layer : layers) {
        auto layer_grads = layer->gradients();
        grads.insert(grads.end(), layer_grads.begin(), layer_grads.end());
    }
    return grads;
}

// VanillaDiscriminator实现
VanillaDiscriminator::VanillaDiscriminator(size_t input_dim,
                                           const std::vector<size_t>& hidden_dims)
    : input_dim(input_dim) {

    size_t prev_dim = input_dim;

    // 构建隐藏层
    for (size_t hidden_dim : hidden_dims) {
        layers.push_back(std::make_unique<LinearLayer>(prev_dim, hidden_dim));
        layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));
        prev_dim = hidden_dim;
    }

    // 输出层
    layers.push_back(std::make_unique<LinearLayer>(prev_dim, 1));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::SIGMOID));
}

Tensor VanillaDiscriminator::forward(const Tensor& input) {
    Tensor output = input;
    for (auto& layer : layers) {
        output = layer->forward(output);
    }
    return output;
}

Tensor VanillaDiscriminator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }
    return grad;
}

std::vector<Tensor> VanillaDiscriminator::parameters() const {
    std::vector<Tensor> params;
    for (const auto& layer : layers) {
        auto layer_params = layer->parameters();
        params.insert(params.end(), layer_params.begin(), layer_params.end());
    }
    return params;
}

std::vector<Tensor> VanillaDiscriminator::gradients() const {
    std::vector<Tensor> grads;
    for (const auto& layer : layers) {
        auto layer_grads = layer->gradients();
        grads.insert(grads.end(), layer_grads.begin(), layer_grads.end());
    }
    return grads;
}

// VanillaGAN实现
VanillaGAN::VanillaGAN(const GANConfig& config, size_t output_dim,
                       const std::vector<size_t>& g_hidden_dims,
                       const std::vector<size_t>& d_hidden_dims)
    : GANBase(config), output_dim(output_dim) {

    generator = std::make_unique<VanillaGenerator>(config.latent_dim, output_dim, g_hidden_dims);
    discriminator = std::make_unique<VanillaDiscriminator>(output_dim, d_hidden_dims);
}

Tensor VanillaGAN::generate(const Tensor& noise) {
    return generator->forward(noise);
}

float VanillaGAN::discriminate(const Tensor& input) {
    Tensor output = discriminator->forward(input);
    return output.mean();
}

void VanillaGAN::train_step(const Tensor& real_data) {
    size_t batch_size = real_data.shape[0];

    // 训练判别器
    // 真实数据
    Tensor real_output = discriminator->forward(real_data);
    Tensor real_labels({batch_size, 1});
    for (auto& val : real_labels.data) val = 1.0f;

    float d_loss_real = GANLoss::binary_cross_entropy(real_output, real_labels);
    Tensor d_grad_real = GANLoss::binary_cross_entropy_grad(real_output, real_labels);
    discriminator->backward(d_grad_real);

    // 生成假数据
    Tensor noise = sample_noise(batch_size);
    Tensor fake_data = generator->forward(noise);
    Tensor fake_output = discriminator->forward(fake_data);
    Tensor fake_labels({batch_size, 1});
    for (auto& val : fake_labels.data) val = 0.0f;

    float d_loss_fake = GANLoss::binary_cross_entropy(fake_output, fake_labels);
    Tensor d_grad_fake = GANLoss::binary_cross_entropy_grad(fake_output, fake_labels);
    discriminator->backward(d_grad_fake);

    // 更新判别器
    float d_loss = (d_loss_real + d_loss_fake) / 2.0f;
    auto d_params = discriminator->parameters();
    auto d_grads = discriminator->gradients();
    optimizer_d->step(d_params, d_grads);

    // 训练生成器
    noise = sample_noise(batch_size);
    fake_data = generator->forward(noise);
    fake_output = discriminator->forward(fake_data);

    // 生成器希望判别器认为假数据是真的
    for (auto& val : real_labels.data) val = 1.0f;
    float g_loss = GANLoss::binary_cross_entropy(fake_output, real_labels);
    Tensor g_grad = GANLoss::binary_cross_entropy_grad(fake_output, real_labels);

    // 反向传播通过判别器和生成器
    Tensor d_grad = discriminator->backward(g_grad);
    generator->backward(d_grad);

    // 更新生成器
    auto g_params = generator->parameters();
    auto g_grads = generator->gradients();
    optimizer_g->step(g_params, g_grads);

    // 记录损失
    g_losses.push_back(g_loss);
    d_losses.push_back(d_loss);
}

} // namespace gan
} // namespace hala
