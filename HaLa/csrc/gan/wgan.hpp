#ifndef WGAN_HPP
#define WGAN_HPP

#include "gan_base.hpp"
#include <memory>

namespace hala {
namespace gan {

// WGAN（Wasserstein GAN）
class WGAN : public GANBase {
private:
    std::unique_ptr<VanillaGenerator> generator;
    std::unique_ptr<VanillaDiscriminator> critic;  // WGAN中称为critic而非discriminator
    size_t output_dim;
    float clip_value;  // 权重裁剪值

public:
    WGAN(const GANConfig& config, size_t output_dim,
         const std::vector<size_t>& g_hidden_dims = {256, 512, 1024},
         const std::vector<size_t>& c_hidden_dims = {512, 256},
         float clip_value = 0.01f);

    Tensor generate(const Tensor& noise) override;
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;

private:
    void clip_critic_weights();
};

// WGAN-GP（带梯度惩罚的Wasserstein GAN）
class WGAN_GP : public GANBase {
private:
    std::unique_ptr<VanillaGenerator> generator;
    std::unique_ptr<VanillaDiscriminator> critic;
    size_t output_dim;

public:
    WGAN_GP(const GANConfig& config, size_t output_dim,
            const std::vector<size_t>& g_hidden_dims = {256, 512, 1024},
            const std::vector<size_t>& c_hidden_dims = {512, 256});

    Tensor generate(const Tensor& noise) override;
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;

private:
    float compute_gradient_penalty(const Tensor& real_data, const Tensor& fake_data);
};

} // namespace gan
} // namespace hala

#endif // WGAN_HPP
