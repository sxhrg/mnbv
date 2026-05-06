#ifndef ADVANCED_GAN_HPP
#define ADVANCED_GAN_HPP

#include "gan_base.hpp"
#include <memory>

namespace hala {
namespace gan {

// Self-Attention层
class SelfAttentionLayer : public Layer {
private:
    std::unique_ptr<Conv2dLayer> query_conv;
    std::unique_ptr<Conv2dLayer> key_conv;
    std::unique_ptr<Conv2dLayer> value_conv;
    std::unique_ptr<Conv2dLayer> output_conv;
    Tensor attention_weights;
    size_t num_channels;

public:
    SelfAttentionLayer(size_t num_channels);

    Tensor forward(const Tensor& input) override;
    Tensor backward(const Tensor& grad_output) override;
    std::vector<Tensor> parameters() const override;
    std::vector<Tensor> gradients() const override;

private:
    Tensor compute_attention(const Tensor& query, const Tensor& key, const Tensor& value);
};

// Spectral Normalization层
class SpectralNormLayer : public Layer {
private:
    std::unique_ptr<Layer> wrapped_layer;
    Tensor u_vector;  // 用于功率迭代
    size_t num_iterations;

public:
    SpectralNormLayer(std::unique_ptr<Layer> layer, size_t num_iterations = 1);

    Tensor forward(const Tensor& input) override;
    Tensor backward(const Tensor& grad_output) override;
    std::vector<Tensor> parameters() const override;
    std::vector<Tensor> gradients() const override;

private:
    void apply_spectral_norm();
    float compute_spectral_norm(const Tensor& weight);
};

// Self-Attention GAN生成器
class SAGANGenerator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    std::unique_ptr<SelfAttentionLayer> attention_layer;
    size_t latent_dim;
    size_t num_channels;
    size_t image_size;

public:
    SAGANGenerator(size_t latent_dim, size_t num_channels = 3, size_t image_size = 64);

    Tensor forward(const Tensor& noise);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// Self-Attention GAN判别器
class SAGANDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    std::unique_ptr<SelfAttentionLayer> attention_layer;
    size_t num_channels;

public:
    SAGANDiscriminator(size_t num_channels = 3);

    Tensor forward(const Tensor& input);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// Self-Attention GAN
class SAGAN : public GANBase {
private:
    std::unique_ptr<SAGANGenerator> generator;
    std::unique_ptr<SAGANDiscriminator> discriminator;
    size_t num_channels;
    size_t image_size;

public:
    SAGAN(const GANConfig& config, size_t num_channels = 3, size_t image_size = 64);

    Tensor generate(const Tensor& noise) override;
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
};

// Spectral Normalization GAN
class SNGAN : public GANBase {
private:
    std::unique_ptr<VanillaGenerator> generator;
    std::unique_ptr<VanillaDiscriminator> discriminator;
    size_t output_dim;

public:
    SNGAN(const GANConfig& config, size_t output_dim,
          const std::vector<size_t>& g_hidden_dims = {256, 512, 1024},
          const std::vector<size_t>& d_hidden_dims = {512, 256});

    Tensor generate(const Tensor& noise) override;
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
};

// Progressive GAN生成器
class ProGANGenerator {
private:
    std::vector<std::vector<std::unique_ptr<Layer>>> resolution_blocks;
    size_t latent_dim;
    size_t num_channels;
    size_t current_resolution;
    size_t max_resolution;
    float alpha;  // 用于平滑过渡

public:
    ProGANGenerator(size_t latent_dim, size_t num_channels = 3,
                    size_t max_resolution = 1024);

    Tensor forward(const Tensor& noise);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;

    void grow();  // 增加分辨率
    void set_alpha(float alpha) { this->alpha = alpha; }
};

// Progressive GAN判别器
class ProGANDiscriminator {
private:
    std::vector<std::vector<std::unique_ptr<Layer>>> resolution_blocks;
    size_t num_channels;
    size_t current_resolution;
    size_t max_resolution;
    float alpha;

public:
    ProGANDiscriminator(size_t num_channels = 3, size_t max_resolution = 1024);

    Tensor forward(const Tensor& input);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;

    void grow();
    void set_alpha(float alpha) { this->alpha = alpha; }
};

// Progressive GAN
class ProGAN : public GANBase {
private:
    std::unique_ptr<ProGANGenerator> generator;
    std::unique_ptr<ProGANDiscriminator> discriminator;
    size_t num_channels;
    size_t current_resolution;
    size_t max_resolution;
    size_t images_per_resolution;

public:
    ProGAN(const GANConfig& config, size_t num_channels = 3,
           size_t max_resolution = 1024, size_t images_per_resolution = 800000);

    Tensor generate(const Tensor& noise) override;
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
    void train(const std::vector<Tensor>& dataset) override;

private:
    void grow_network();
    void update_alpha(size_t images_seen);
};

// BigGAN生成器
class BigGANGenerator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t latent_dim;
    size_t num_classes;
    size_t num_channels;
    size_t image_size;

public:
    BigGANGenerator(size_t latent_dim, size_t num_classes,
                    size_t num_channels = 3, size_t image_size = 128);

    Tensor forward(const Tensor& noise, const Tensor& class_embedding);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// BigGAN判别器
class BigGANDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t num_channels;
    size_t num_classes;

public:
    BigGANDiscriminator(size_t num_channels = 3, size_t num_classes = 1000);

    std::pair<Tensor, Tensor> forward(const Tensor& input);
    Tensor backward(const Tensor& grad_validity, const Tensor& grad_class);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// BigGAN
class BigGAN : public GANBase {
private:
    std::unique_ptr<BigGANGenerator> generator;
    std::unique_ptr<BigGANDiscriminator> discriminator;
    size_t num_channels;
    size_t num_classes;
    size_t image_size;
    float truncation_threshold;

public:
    BigGAN(const GANConfig& config, size_t num_channels = 3,
           size_t num_classes = 1000, size_t image_size = 128,
           float truncation_threshold = 1.0f);

    Tensor generate(const Tensor& noise) override;
    Tensor generate_with_class(const Tensor& noise, size_t class_id);
    Tensor generate_truncated(const Tensor& noise, float threshold);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
    void train_step_with_labels(const Tensor& real_data, const Tensor& labels);
};

// MSG-GAN（Multi-Scale Gradient GAN）
class MSGGANGenerator {
private:
    std::vector<std::vector<std::unique_ptr<Layer>>> scale_blocks;
    size_t latent_dim;
    size_t num_channels;
    size_t num_scales;

public:
    MSGGANGenerator(size_t latent_dim, size_t num_channels = 3, size_t num_scales = 4);

    std::vector<Tensor> forward(const Tensor& noise);  // 返回多尺度输出
    Tensor backward(const std::vector<Tensor>& grad_outputs);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// MSG-GAN判别器
class MSGGANDiscriminator {
private:
    std::vector<std::vector<std::unique_ptr<Layer>>> scale_blocks;
    size_t num_channels;
    size_t num_scales;

public:
    MSGGANDiscriminator(size_t num_channels = 3, size_t num_scales = 4);

    Tensor forward(const std::vector<Tensor>& multi_scale_inputs);
    std::vector<Tensor> backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// MSG-GAN
class MSGGAN : public GANBase {
private:
    std::unique_ptr<MSGGANGenerator> generator;
    std::unique_ptr<MSGGANDiscriminator> discriminator;
    size_t num_channels;
    size_t num_scales;

public:
    MSGGAN(const GANConfig& config, size_t num_channels = 3, size_t num_scales = 4);

    Tensor generate(const Tensor& noise) override;
    std::vector<Tensor> generate_multi_scale(const Tensor& noise);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
};

} // namespace gan
} // namespace hala

#endif // ADVANCED_GAN_HPP
