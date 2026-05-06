#ifndef VANILLA_GAN_HPP
#define VANILLA_GAN_HPP

#include "gan_base.hpp"
#include <memory>

namespace hala {
namespace gan {

// 原始GAN生成器
class VanillaGenerator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t latent_dim;
    size_t output_dim;

public:
    VanillaGenerator(size_t latent_dim, size_t output_dim, const std::vector<size_t>& hidden_dims);

    Tensor forward(const Tensor& noise);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// 原始GAN判别器
class VanillaDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t input_dim;

public:
    VanillaDiscriminator(size_t input_dim, const std::vector<size_t>& hidden_dims);

    Tensor forward(const Tensor& input);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// 原始GAN
class VanillaGAN : public GANBase {
private:
    std::unique_ptr<VanillaGenerator> generator;
    std::unique_ptr<VanillaDiscriminator> discriminator;
    size_t output_dim;

public:
    VanillaGAN(const GANConfig& config, size_t output_dim,
               const std::vector<size_t>& g_hidden_dims = {256, 512, 1024},
               const std::vector<size_t>& d_hidden_dims = {512, 256});

    Tensor generate(const Tensor& noise) override;
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
};

} // namespace gan
} // namespace hala

#endif // VANILLA_GAN_HPP
