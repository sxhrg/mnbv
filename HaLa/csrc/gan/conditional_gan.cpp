#include "conditional_gan.hpp"
#include "vanilla_gan.hpp"

namespace hala {
namespace gan {

// ConditionalGenerator实现
ConditionalGenerator::ConditionalGenerator(size_t latent_dim, size_t num_classes,
                                           size_t output_dim,
                                           const std::vector<size_t>& hidden_dims)
    : latent_dim(latent_dim), num_classes(num_classes), output_dim(output_dim) {

    size_t input_dim = latent_dim + num_classes;
    size_t prev_dim = input_dim;

    for (size_t hidden_dim : hidden_dims) {
        layers.push_back(std::make_unique<LinearLayer>(prev_dim, hidden_dim));
        layers.push_back(std::make_unique<BatchNormLayer>(hidden_dim));
        layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));
        prev_dim = hidden_dim;
    }

    layers.push_back(std::make_unique<LinearLayer>(prev_dim, output_dim));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::TANH));
}

Tensor ConditionalGenerator::forward(const Tensor& noise, const Tensor& labels) {
    // 连接噪声和标签
    size_t batch_size = noise.shape[0];
    Tensor input({batch_size, latent_dim + num_classes});

    for (size_t b = 0; b < batch_size; ++b) {
        for (size_t i = 0; i < latent_dim; ++i) {
            input.data[b * (latent_dim + num_classes) + i] = noise.data[b * latent_dim + i];
        }
        for (size_t i = 0; i < num_classes; ++i) {
            input.data[b * (latent_dim + num_classes) + latent_dim + i] = labels.data[b * num_classes + i];
        }
    }

    Tensor output = input;
    for (auto& layer : layers) {
        output = layer->forward(output);
    }
    return output;
}

Tensor ConditionalGenerator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }
    return grad;
}

std::vector<Tensor> ConditionalGenerator::parameters() const {
    std::vector<Tensor> params;
    for (const auto& layer : layers) {
        auto layer_params = layer->parameters();
        params.insert(params.end(), layer_params.begin(), layer_params.end());
    }
    return params;
}

std::vector<Tensor> ConditionalGenerator::gradients() const {
    std::vector<Tensor> grads;
    for (const auto& layer : layers) {
        auto layer_grads = layer->gradients();
        grads.insert(grads.end(), layer_grads.begin(), layer_grads.end());
    }
    return grads;
}

// ConditionalDiscriminator实现
ConditionalDiscriminator::ConditionalDiscriminator(size_t input_dim, size_t num_classes,
                                                   const std::vector<size_t>& hidden_dims)
    : input_dim(input_dim), num_classes(num_classes) {

    size_t total_input = input_dim + num_classes;
    size_t prev_dim = total_input;

    for (size_t hidden_dim : hidden_dims) {
        layers.push_back(std::make_unique<LinearLayer>(prev_dim, hidden_dim));
        layers.push_back(std::make_unique<ActivationLayer>(ActivationType::LEAKY_RELU, 0.2f));
        layers.push_back(std::make_unique<DropoutLayer>(0.3f));
        prev_dim = hidden_dim;
    }

    layers.push_back(std::make_unique<LinearLayer>(prev_dim, 1));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::SIGMOID));
}

Tensor ConditionalDiscriminator::forward(const Tensor& input, const Tensor& labels) {
    size_t batch_size = input.shape[0];
    Tensor combined({batch_size, input_dim + num_classes});

    for (size_t b = 0; b < batch_size; ++b) {
        for (size_t i = 0; i < input_dim; ++i) {
            combined.data[b * (input_dim + num_classes) + i] = input.data[b * input_dim + i];
        }
        for (size_t i = 0; i < num_classes; ++i) {
            combined.data[b * (input_dim + num_classes) + input_dim + i] = labels.data[b * num_classes + i];
        }
    }

    Tensor output = combined;
    for (auto& layer : layers) {
        output = layer->forward(output);
    }
    return output;
}

Tensor ConditionalDiscriminator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }
    return grad;
}

std::vector<Tensor> ConditionalDiscriminator::parameters() const {
    std::vector<Tensor> params;
    for (const auto& layer : layers) {
        auto layer_params = layer->parameters();
        params.insert(params.end(), layer_params.begin(), layer_params.end());
    }
    return params;
}

std::vector<Tensor> ConditionalDiscriminator::gradients() const {
    std::vector<Tensor> grads;
    for (const auto& layer : layers) {
        auto layer_grads = layer->gradients();
        grads.insert(grads.end(), layer_grads.begin(), layer_grads.end());
    }
    return grads;
}

// CGAN实现
CGAN::CGAN(const GANConfig& config, size_t output_dim, size_t num_classes,
           const std::vector<size_t>& g_hidden_dims,
           const std::vector<size_t>& d_hidden_dims)
    : GANBase(config), output_dim(output_dim), num_classes(num_classes) {

    generator = std::make_unique<ConditionalGenerator>(
        config.latent_dim, num_classes, output_dim, g_hidden_dims);
    discriminator = std::make_unique<ConditionalDiscriminator>(
        output_dim, num_classes, d_hidden_dims);
}

Tensor CGAN::generate(const Tensor& noise) {
    // 生成随机标签
    size_t batch_size = noise.shape[0];
    Tensor labels({batch_size, num_classes});
    std::uniform_int_distribution<size_t> dist(0, num_classes - 1);

    for (size_t b = 0; b < batch_size; ++b) {
        size_t class_idx = dist(rng);
        for (size_t i = 0; i < num_classes; ++i) {
            labels.data[b * num_classes + i] = (i == class_idx) ? 1.0f : 0.0f;
        }
    }

    return generator->forward(noise, labels);
}

Tensor CGAN::generate_conditional(const Tensor& noise, const Tensor& labels) {
    return generator->forward(noise, labels);
}

float CGAN::discriminate(const Tensor& input) {
    size_t batch_size = input.shape[0];
    Tensor labels({batch_size, num_classes});
    for (auto& val : labels.data) val = 1.0f / num_classes;

    Tensor output = discriminator->forward(input, labels);
    return output.mean();
}

void CGAN::train_step(const Tensor& real_data) {
    size_t batch_size = real_data.shape[0];

    // 生成随机标签
    Tensor labels({batch_size, num_classes});
    std::uniform_int_distribution<size_t> dist(0, num_classes - 1);

    for (size_t b = 0; b < batch_size; ++b) {
        size_t class_idx = dist(rng);
        for (size_t i = 0; i < num_classes; ++i) {
            labels.data[b * num_classes + i] = (i == class_idx) ? 1.0f : 0.0f;
        }
    }

    train_step_conditional(real_data, labels);
}

void CGAN::train_step_conditional(const Tensor& real_data, const Tensor& labels) {
    size_t batch_size = real_data.shape[0];

    // 训练判别器
    Tensor real_output = discriminator->forward(real_data, labels);
    Tensor real_labels_tensor({batch_size, 1});
    for (auto& val : real_labels_tensor.data) val = 1.0f;

    float d_loss_real = GANLoss::binary_cross_entropy(real_output, real_labels_tensor);
    Tensor d_grad_real = GANLoss::binary_cross_entropy_grad(real_output, real_labels_tensor);
    discriminator->backward(d_grad_real);

    Tensor noise = sample_noise(batch_size);
    Tensor fake_data = generator->forward(noise, labels);
    Tensor fake_output = discriminator->forward(fake_data, labels);
    Tensor fake_labels_tensor({batch_size, 1});
    for (auto& val : fake_labels_tensor.data) val = 0.0f;

    float d_loss_fake = GANLoss::binary_cross_entropy(fake_output, fake_labels_tensor);
    Tensor d_grad_fake = GANLoss::binary_cross_entropy_grad(fake_output, fake_labels_tensor);
    discriminator->backward(d_grad_fake);

    float d_loss = (d_loss_real + d_loss_fake) / 2.0f;
    auto d_params = discriminator->parameters();
    auto d_grads = discriminator->gradients();
    optimizer_d->step(d_params, d_grads);

    // 训练生成器
    noise = sample_noise(batch_size);
    fake_data = generator->forward(noise, labels);
    fake_output = discriminator->forward(fake_data, labels);

    for (auto& val : real_labels_tensor.data) val = 1.0f;
    float g_loss = GANLoss::binary_cross_entropy(fake_output, real_labels_tensor);
    Tensor g_grad = GANLoss::binary_cross_entropy_grad(fake_output, real_labels_tensor);

    Tensor d_grad = discriminator->backward(g_grad);
    generator->backward(d_grad);

    auto g_params = generator->parameters();
    auto g_grads = generator->gradients();
    optimizer_g->step(g_params, g_grads);

    g_losses.push_back(g_loss);
    d_losses.push_back(d_loss);
}

// ACGAN实现省略部分代码以节省空间
// InfoGAN实现省略部分代码以节省空间

} // namespace gan
} // namespace hala
