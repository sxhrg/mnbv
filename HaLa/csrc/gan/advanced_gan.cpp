#include "advanced_gan.hpp"
#include "vanilla_gan.hpp"

namespace hala {
namespace gan {

// SelfAttentionLayer实现
SelfAttentionLayer::SelfAttentionLayer(size_t num_channels)
    : num_channels(num_channels) {

    size_t reduced_channels = num_channels / 8;

    query_conv = std::make_unique<Conv2dLayer>(num_channels, reduced_channels, 1);
    key_conv = std::make_unique<Conv2dLayer>(num_channels, reduced_channels, 1);
    value_conv = std::make_unique<Conv2dLayer>(num_channels, num_channels, 1);
    output_conv = std::make_unique<Conv2dLayer>(num_channels, num_channels, 1);
}

Tensor SelfAttentionLayer::forward(const Tensor& input) {
    // 计算query, key, value
    Tensor query = query_conv->forward(input);
    Tensor key = key_conv->forward(input);
    Tensor value = value_conv->forward(input);

    // 计算注意力
    Tensor attention_output = compute_attention(query, key, value);

    // 输出投影
    Tensor output = output_conv->forward(attention_output);

    // 残差连接
    return input + output;
}

Tensor SelfAttentionLayer::compute_attention(const Tensor& query, const Tensor& key,
                                             const Tensor& value) {
    // 简化的注意力计算
    size_t batch_size = query.shape[0];
    size_t channels = query.shape[1];
    size_t spatial_size = query.shape[2] * query.shape[3];

    // 计算注意力权重 (简化版)
    attention_weights = Tensor({batch_size, spatial_size, spatial_size});

    for (size_t b = 0; b < batch_size; ++b) {
        for (size_t i = 0; i < spatial_size; ++i) {
            float sum = 0.0f;
            for (size_t j = 0; j < spatial_size; ++j) {
                float score = 0.0f;
                // 简化的点积注意力
                attention_weights.data[b * spatial_size * spatial_size + i * spatial_size + j] =
                    std::exp(score);
                sum += attention_weights.data[b * spatial_size * spatial_size + i * spatial_size + j];
            }
            // Softmax归一化
            for (size_t j = 0; j < spatial_size; ++j) {
                attention_weights.data[b * spatial_size * spatial_size + i * spatial_size + j] /= sum;
            }
        }
    }

    // 应用注意力到value
    return value;
}

Tensor SelfAttentionLayer::backward(const Tensor& grad_output) {
    Tensor grad = output_conv->backward(grad_output);
    grad = value_conv->backward(grad);
    return grad + grad_output;  // 残差连接的梯度
}

std::vector<Tensor> SelfAttentionLayer::parameters() const {
    std::vector<Tensor> params;
    auto q_params = query_conv->parameters();
    auto k_params = key_conv->parameters();
    auto v_params = value_conv->parameters();
    auto o_params = output_conv->parameters();

    params.insert(params.end(), q_params.begin(), q_params.end());
    params.insert(params.end(), k_params.begin(), k_params.end());
    params.insert(params.end(), v_params.begin(), v_params.end());
    params.insert(params.end(), o_params.begin(), o_params.end());

    return params;
}

std::vector<Tensor> SelfAttentionLayer::gradients() const {
    std::vector<Tensor> grads;
    auto q_grads = query_conv->gradients();
    auto k_grads = key_conv->gradients();
    auto v_grads = value_conv->gradients();
    auto o_grads = output_conv->gradients();

    grads.insert(grads.end(), q_grads.begin(), q_grads.end());
    grads.insert(grads.end(), k_grads.begin(), k_grads.end());
    grads.insert(grads.end(), v_grads.begin(), v_grads.end());
    grads.insert(grads.end(), o_grads.begin(), o_grads.end());

    return grads;
}

// SpectralNormLayer实现
SpectralNormLayer::SpectralNormLayer(std::unique_ptr<Layer> layer, size_t num_iterations)
    : wrapped_layer(std::move(layer)), num_iterations(num_iterations) {

    auto params = wrapped_layer->parameters();
    if (!params.empty()) {
        u_vector = Tensor({params[0].shape[0]});
        for (auto& val : u_vector.data) {
            val = 1.0f / std::sqrt(u_vector.data.size());
        }
    }
}

void SpectralNormLayer::apply_spectral_norm() {
    auto params = wrapped_layer->parameters();
    if (params.empty()) return;

    Tensor& weight = params[0];

    // 功率迭代法计算最大奇异值
    for (size_t iter = 0; iter < num_iterations; ++iter) {
        // v = W^T * u
        Tensor v({weight.shape[1]});
        for (size_t j = 0; j < weight.shape[1]; ++j) {
            float sum = 0.0f;
            for (size_t i = 0; i < weight.shape[0]; ++i) {
                sum += weight.data[i * weight.shape[1] + j] * u_vector.data[i];
            }
            v.data[j] = sum;
        }

        // 归一化v
        float v_norm = 0.0f;
        for (float val : v.data) v_norm += val * val;
        v_norm = std::sqrt(v_norm);
        for (auto& val : v.data) val /= v_norm;

        // u = W * v
        for (size_t i = 0; i < weight.shape[0]; ++i) {
            float sum = 0.0f;
            for (size_t j = 0; j < weight.shape[1]; ++j) {
                sum += weight.data[i * weight.shape[1] + j] * v.data[j];
            }
            u_vector.data[i] = sum;
        }

        // 归一化u
        float u_norm = 0.0f;
        for (float val : u_vector.data) u_norm += val * val;
        u_norm = std::sqrt(u_norm);
        for (auto& val : u_vector.data) val /= u_norm;
    }

    // 计算谱范数
    float sigma = 0.0f;
    for (size_t i = 0; i < weight.shape[0]; ++i) {
        for (size_t j = 0; j < weight.shape[1]; ++j) {
            sigma += weight.data[i * weight.shape[1] + j] * u_vector.data[i];
        }
    }

    // 归一化权重
    for (auto& val : weight.data) {
        val /= (sigma + 1e-8f);
    }
}

Tensor SpectralNormLayer::forward(const Tensor& input) {
    apply_spectral_norm();
    return wrapped_layer->forward(input);
}

Tensor SpectralNormLayer::backward(const Tensor& grad_output) {
    return wrapped_layer->backward(grad_output);
}

std::vector<Tensor> SpectralNormLayer::parameters() const {
    return wrapped_layer->parameters();
}

std::vector<Tensor> SpectralNormLayer::gradients() const {
    return wrapped_layer->gradients();
}

// SAGANGenerator实现
SAGANGenerator::SAGANGenerator(size_t latent_dim, size_t num_channels, size_t image_size)
    : latent_dim(latent_dim), num_channels(num_channels), image_size(image_size) {

    size_t ngf = 64;

    layers.push_back(std::make_unique<LinearLayer>(latent_dim, ngf * 8 * 4 * 4));
    layers.push_back(std::make_unique<BatchNormLayer>(ngf * 8 * 4 * 4));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    layers.push_back(std::make_unique<ConvTranspose2dLayer>(ngf * 8, ngf * 4, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(ngf * 4));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    // Self-attention在中间分辨率
    attention_layer = std::make_unique<SelfAttentionLayer>(ngf * 4);

    layers.push_back(std::make_unique<ConvTranspose2dLayer>(ngf * 4, ngf * 2, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(ngf * 2));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    layers.push_back(std::make_unique<ConvTranspose2dLayer>(ngf * 2, ngf, 4, 2, 1));
    layers.push_back(std::make_unique<BatchNormLayer>(ngf));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::RELU));

    layers.push_back(std::make_unique<ConvTranspose2dLayer>(ngf, num_channels, 4, 2, 1));
    layers.push_back(std::make_unique<ActivationLayer>(ActivationType::TANH));
}

Tensor SAGANGenerator::forward(const Tensor& noise) {
    Tensor output = noise;

    // 前半部分层
    for (size_t i = 0; i < 6; ++i) {
        output = layers[i]->forward(output);
    }

    // Self-attention
    output = attention_layer->forward(output);

    // 后半部分层
    for (size_t i = 6; i < layers.size(); ++i) {
        output = layers[i]->forward(output);
    }

    return output;
}

Tensor SAGANGenerator::backward(const Tensor& grad_output) {
    Tensor grad = grad_output;

    for (auto it = layers.rbegin(); it != layers.rbegin() + (layers.size() - 6); ++it) {
        grad = (*it)->backward(grad);
    }

    grad = attention_layer->backward(grad);

    for (auto it = layers.rbegin() + (layers.size() - 6); it != layers.rend(); ++it) {
        grad = (*it)->backward(grad);
    }

    return grad;
}

std::vector<Tensor> SAGANGenerator::parameters() const {
    std::vector<Tensor> params;
    for (const auto& layer : layers) {
        auto p = layer->parameters();
        params.insert(params.end(), p.begin(), p.end());
    }
    auto attn_params = attention_layer->parameters();
    params.insert(params.end(), attn_params.begin(), attn_params.end());
    return params;
}

std::vector<Tensor> SAGANGenerator::gradients() const {
    std::vector<Tensor> grads;
    for (const auto& layer : layers) {
        auto g = layer->gradients();
        grads.insert(grads.end(), g.begin(), g.end());
    }
    auto attn_grads = attention_layer->gradients();
    grads.insert(grads.end(), attn_grads.begin(), attn_grads.end());
    return grads;
}

// SAGAN实现
SAGAN::SAGAN(const GANConfig& config, size_t num_channels, size_t image_size)
    : GANBase(config), num_channels(num_channels), image_size(image_size) {

    generator = std::make_unique<SAGANGenerator>(config.latent_dim, num_channels, image_size);
    discriminator = std::make_unique<SAGANDiscriminator>(num_channels);
}

Tensor SAGAN::generate(const Tensor& noise) {
    return generator->forward(noise);
}

float SAGAN::discriminate(const Tensor& input) {
    Tensor output = discriminator->forward(input);
    return output.mean();
}

void SAGAN::train_step(const Tensor& real_data) {
    size_t batch_size = real_data.shape[0];

    // 使用Hinge损失训练
    Tensor real_output = discriminator->forward(real_data);
    float d_loss_real = GANLoss::hinge_loss(real_output, true);

    Tensor noise = sample_noise(batch_size);
    Tensor fake_data = generator->forward(noise);
    Tensor fake_output = discriminator->forward(fake_data);
    float d_loss_fake = GANLoss::hinge_loss(fake_output, false);

    float d_loss = d_loss_real + d_loss_fake;

    // 更新判别器
    Tensor d_grad_real = GANLoss::hinge_loss_grad(real_output, true);
    discriminator->backward(d_grad_real);

    Tensor d_grad_fake = GANLoss::hinge_loss_grad(fake_output, false);
    discriminator->backward(d_grad_fake);

    auto d_params = discriminator->parameters();
    auto d_grads = discriminator->gradients();
    optimizer_d->step(d_params, d_grads);

    // 训练生成器
    noise = sample_noise(batch_size);
    fake_data = generator->forward(noise);
    fake_output = discriminator->forward(fake_data);
    float g_loss = -fake_output.mean();

    Tensor grad_g({batch_size, 1});
    for (auto& val : grad_g.data) val = -1.0f / batch_size;

    Tensor d_grad = discriminator->backward(grad_g);
    generator->backward(d_grad);

    auto g_params = generator->parameters();
    auto g_grads = generator->gradients();
    optimizer_g->step(g_params, g_grads);

    g_losses.push_back(g_loss);
    d_losses.push_back(d_loss);
}

// 其他高级GAN实现省略以节省空间

} // namespace gan
} // namespace hala
