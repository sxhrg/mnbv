#ifndef DCGAN_HPP
#define DCGAN_HPP

#include "gan_base.hpp"
#include <memory>

namespace hala {
namespace gan {

// DCGAN生成器（深度卷积GAN）
class DCGANGenerator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t latent_dim;
    size_t num_channels;
    size_t image_size;

public:
    DCGANGenerator(size_t latent_dim, size_t num_channels = 3, size_t image_size = 64);

    Tensor forward(const Tensor& noise);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// DCGAN判别器
class DCGANDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t num_channels;
    size_t image_size;

public:
    DCGANDiscriminator(size_t num_channels = 3, size_t image_size = 64);

    Tensor forward(const Tensor& input);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// DCGAN
class DCGAN : public GANBase {
private:
    std::unique_ptr<DCGANGenerator> generator;
    std::unique_ptr<DCGANDiscriminator> discriminator;
    size_t num_channels;
    size_t image_size;

public:
    DCGAN(const GANConfig& config, size_t num_channels = 3, size_t image_size = 64);

    Tensor generate(const Tensor& noise) override;
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
};

} // namespace gan
} // namespace hala

#endif // DCGAN_HPP
