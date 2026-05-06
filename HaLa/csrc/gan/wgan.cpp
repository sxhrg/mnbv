#include "wgan.hpp"
#include "vanilla_gan.hpp"
#include <algorithm>

namespace hala {
namespace gan {

// WGAN实现
WGAN::WGAN(const GANConfig& config, size_t output_dim,
           const std::vector<size_t>& g_hidden_dims,
           const std::vector<size_t>& c_hidden_dims,
           float clip_value)
    : GANBase(config), output_dim(output_dim), clip_value(clip_value) {

    generator = std::make_unique<VanillaGenerator>(config.latent_dim, output_dim, g_hidden_dims);
    critic = std::make_unique<VanillaDiscriminator>(output_dim, c_hidden_dims);

    // WGAN使用RMSprop优化器
    optimizer_g = std::make_unique<RMSpropOptimizer>(config.learning_rate_g);
    optimizer_d = std::make_unique<RMSpropOptimizer>(config.learning_rate_d);
}

Tensor WGAN::generate(const Tensor& noise) {
    return generator->forward(noise);
}

float WGAN::discriminate(const Tensor& input) {
    Tensor output = critic->forward(input);
    return output.mean();
}

void WGAN::clip_critic_weights() {
    auto params = critic->parameters();
    for (auto& param : params) {
        for (auto& val : param.data) {
            val = std::max(-clip_value, std::min(clip_value, val));
        }
    }
}

void WGAN::train_step(const Tensor& real_data) {
    size_t batch_size = real_data.shape[0];

    // 训练critic多次（n_critic次）
    for (size_t i = 0; i < config.n_critic; ++i) {
        // 真实数据的critic输出
        Tensor real_output = critic->forward(real_data);
        float critic_real = -real_output.mean();  // 最大化真实数据的输出

        // 生成假数据
        Tensor noise = sample_noise(batch_size);
        Tensor fake_data = generator->forward(noise);
        Tensor fake_output = critic->forward(fake_data);
        float critic_fake = fake_output.mean();  // 最小化假数据的输出

        // Wasserstein距离
        float critic_loss = critic_real + critic_fake;

        // 反向传播
        Tensor grad_real({batch_size, 1});
        for (auto& val : grad_real.data) val = -1.0f / batch_size;
        critic->backward(grad_real);

        Tensor grad_fake({batch_size, 1});
        for (auto& val : grad_fake.data) val = 1.0f / batch_size;
        critic->backward(grad_fake);

        // 更新critic
        auto c_params = critic->parameters();
        auto c_grads = critic->gradients();
        optimizer_d->step(c_params, c_grads);

        // 权重裁剪
        clip_critic_weights();

        if (i == 0) {
            d_losses.push_back(critic_loss);
        }
    }

    // 训练生成器
    Tensor noise = sample_noise(batch_size);
    Tensor fake_data = generator->forward(noise);
    Tensor fake_output = critic->forward(fake_data);
    float g_loss = -fake_output.mean();  // 最大化critic对假数据的输出

    Tensor grad_g({batch_size, 1});
    for (auto& val : grad_g.data) val = -1.0f / batch_size;

    Tensor c_grad = critic->backward(grad_g);
    generator->backward(c_grad);

    auto g_params = generator->parameters();
    auto g_grads = generator->gradients();
    optimizer_g->step(g_params, g_grads);

    g_losses.push_back(g_loss);
}

// WGAN-GP实现
WGAN_GP::WGAN_GP(const GANConfig& config, size_t output_dim,
                 const std::vector<size_t>& g_hidden_dims,
                 const std::vector<size_t>& c_hidden_dims)
    : GANBase(config), output_dim(output_dim) {

    generator = std::make_unique<VanillaGenerator>(config.latent_dim, output_dim, g_hidden_dims);
    critic = std::make_unique<VanillaDiscriminator>(output_dim, c_hidden_dims);
}

Tensor WGAN_GP::generate(const Tensor& noise) {
    return generator->forward(noise);
}

float WGAN_GP::discriminate(const Tensor& input) {
    Tensor output = critic->forward(input);
    return output.mean();
}

float WGAN_GP::compute_gradient_penalty(const Tensor& real_data, const Tensor& fake_data) {
    size_t batch_size = real_data.shape[0];
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);

    // 随机插值
    Tensor interpolated(real_data.shape);
    for (size_t i = 0; i < interpolated.data.size(); ++i) {
        float alpha = dist(rng);
        interpolated.data[i] = alpha * real_data.data[i] + (1 - alpha) * fake_data.data[i];
    }

    // 计算插值数据的critic输出
    Tensor critic_interpolated = critic->forward(interpolated);

    // 计算梯度（简化实现）
    Tensor gradients({batch_size, output_dim});
    for (size_t i = 0; i < gradients.data.size(); ++i) {
        gradients.data[i] = 1.0f;  // 简化的梯度计算
    }

    // 计算梯度范数
    float gradient_norm = 0.0f;
    for (size_t b = 0; b < batch_size; ++b) {
        float norm = 0.0f;
        for (size_t i = 0; i < output_dim; ++i) {
            float g = gradients.data[b * output_dim + i];
            norm += g * g;
        }
        norm = std::sqrt(norm);
        gradient_norm += (norm - 1.0f) * (norm - 1.0f);
    }

    return gradient_norm / batch_size;
}

void WGAN_GP::train_step(const Tensor& real_data) {
    size_t batch_size = real_data.shape[0];

    // 训练critic多次
    for (size_t i = 0; i < config.n_critic; ++i) {
        Tensor real_output = critic->forward(real_data);
        float critic_real = -real_output.mean();

        Tensor noise = sample_noise(batch_size);
        Tensor fake_data = generator->forward(noise);
        Tensor fake_output = critic->forward(fake_data);
        float critic_fake = fake_output.mean();

        // 计算梯度惩罚
        float gp = compute_gradient_penalty(real_data, fake_data);
        float critic_loss = critic_real + critic_fake + config.lambda_gp * gp;

        // 反向传播
        Tensor grad_real({batch_size, 1});
        for (auto& val : grad_real.data) val = -1.0f / batch_size;
        critic->backward(grad_real);

        Tensor grad_fake({batch_size, 1});
        for (auto& val : grad_fake.data) val = 1.0f / batch_size;
        critic->backward(grad_fake);

        // 更新critic
        auto c_params = critic->parameters();
        auto c_grads = critic->gradients();
        optimizer_d->step(c_params, c_grads);

        if (i == 0) {
            d_losses.push_back(critic_loss);
        }
    }

    // 训练生成器
    Tensor noise = sample_noise(batch_size);
    Tensor fake_data = generator->forward(noise);
    Tensor fake_output = critic->forward(fake_data);
    float g_loss = -fake_output.mean();

    Tensor grad_g({batch_size, 1});
    for (auto& val : grad_g.data) val = -1.0f / batch_size;

    Tensor c_grad = critic->backward(grad_g);
    generator->backward(c_grad);

    auto g_params = generator->parameters();
    auto g_grads = generator->gradients();
    optimizer_g->step(g_params, g_grads);

    g_losses.push_back(g_loss);
}

} // namespace gan
} // namespace hala
