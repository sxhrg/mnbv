#ifndef IMAGE_TRANSLATION_GAN_HPP
#define IMAGE_TRANSLATION_GAN_HPP

#include "gan_base.hpp"
#include <memory>

namespace hala {
namespace gan {

// Pix2Pix生成器（U-Net架构）
class Pix2PixGenerator {
private:
    // 编码器
    std::vector<std::unique_ptr<Layer>> encoder_layers;
    // 解码器
    std::vector<std::unique_ptr<Layer>> decoder_layers;
    size_t num_channels;
    size_t image_size;

public:
    Pix2PixGenerator(size_t num_channels = 3, size_t image_size = 256);

    Tensor forward(const Tensor& input);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// Pix2Pix判别器（PatchGAN）
class Pix2PixDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t num_channels;

public:
    Pix2PixDiscriminator(size_t num_channels = 3);

    Tensor forward(const Tensor& input, const Tensor& condition);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// Pix2Pix（图像到图像翻译）
class Pix2Pix : public GANBase {
private:
    std::unique_ptr<Pix2PixGenerator> generator;
    std::unique_ptr<Pix2PixDiscriminator> discriminator;
    size_t num_channels;
    size_t image_size;
    float lambda_l1;  // L1损失权重

public:
    Pix2Pix(const GANConfig& config, size_t num_channels = 3,
            size_t image_size = 256, float lambda_l1 = 100.0f);

    Tensor generate(const Tensor& noise) override;
    Tensor translate(const Tensor& input);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
    void train_step_paired(const Tensor& input_images, const Tensor& target_images);
};

// CycleGAN生成器（ResNet架构）
class CycleGANGenerator {
private:
    std::vector<std::unique_ptr<Layer>> encoder_layers;
    std::vector<std::unique_ptr<Layer>> residual_blocks;
    std::vector<std::unique_ptr<Layer>> decoder_layers;
    size_t num_channels;
    size_t num_residual_blocks;

public:
    CycleGANGenerator(size_t num_channels = 3, size_t num_residual_blocks = 9);

    Tensor forward(const Tensor& input);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// CycleGAN判别器
class CycleGANDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t num_channels;

public:
    CycleGANDiscriminator(size_t num_channels = 3);

    Tensor forward(const Tensor& input);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// CycleGAN（无配对图像翻译）
class CycleGAN : public GANBase {
private:
    std::unique_ptr<CycleGANGenerator> generator_AB;  // A->B
    std::unique_ptr<CycleGANGenerator> generator_BA;  // B->A
    std::unique_ptr<CycleGANDiscriminator> discriminator_A;
    std::unique_ptr<CycleGANDiscriminator> discriminator_B;
    size_t num_channels;
    float lambda_cycle;  // 循环一致性损失权重
    float lambda_identity;  // 身份损失权重

public:
    CycleGAN(const GANConfig& config, size_t num_channels = 3,
             float lambda_cycle = 10.0f, float lambda_identity = 5.0f);

    Tensor generate(const Tensor& noise) override;
    Tensor translate_AtoB(const Tensor& input);
    Tensor translate_BtoA(const Tensor& input);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
    void train_step_unpaired(const Tensor& real_A, const Tensor& real_B);

private:
    float compute_cycle_loss(const Tensor& real, const Tensor& reconstructed);
    float compute_identity_loss(const Tensor& real, const Tensor& same);
};

// StyleGAN生成器（简化版）
class StyleGANGenerator {
private:
    std::vector<std::unique_ptr<Layer>> mapping_network;
    std::vector<std::unique_ptr<Layer>> synthesis_network;
    size_t latent_dim;
    size_t num_channels;
    size_t image_size;

public:
    StyleGANGenerator(size_t latent_dim, size_t num_channels = 3, size_t image_size = 1024);

    Tensor forward(const Tensor& noise);
    Tensor forward_with_style(const Tensor& noise, const std::vector<Tensor>& styles);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;

private:
    Tensor mapping(const Tensor& z);
    Tensor synthesis(const Tensor& w);
};

// StyleGAN判别器
class StyleGANDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t num_channels;

public:
    StyleGANDiscriminator(size_t num_channels = 3);

    Tensor forward(const Tensor& input);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// StyleGAN
class StyleGAN : public GANBase {
private:
    std::unique_ptr<StyleGANGenerator> generator;
    std::unique_ptr<StyleGANDiscriminator> discriminator;
    size_t num_channels;
    size_t image_size;
    float style_mixing_prob;

public:
    StyleGAN(const GANConfig& config, size_t num_channels = 3,
             size_t image_size = 1024, float style_mixing_prob = 0.9f);

    Tensor generate(const Tensor& noise) override;
    Tensor generate_with_style_mixing(const Tensor& noise1, const Tensor& noise2);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
};

} // namespace gan
} // namespace hala

#endif // IMAGE_TRANSLATION_GAN_HPP
