#ifndef GAN_APPLICATIONS_HPP
#define GAN_APPLICATIONS_HPP

#include "gan_base.hpp"
#include <memory>
#include <string>

namespace hala {
namespace gan {

// 超分辨率GAN（SRGAN）
class SRGANGenerator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t num_residual_blocks;
    size_t upscale_factor;

public:
    SRGANGenerator(size_t num_channels = 3, size_t num_residual_blocks = 16,
                   size_t upscale_factor = 4);

    Tensor forward(const Tensor& low_res_image);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

class SRGANDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> layers;

public:
    SRGANDiscriminator(size_t num_channels = 3);

    Tensor forward(const Tensor& input);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

class SRGAN : public GANBase {
private:
    std::unique_ptr<SRGANGenerator> generator;
    std::unique_ptr<SRGANDiscriminator> discriminator;
    size_t upscale_factor;
    float lambda_content;  // 内容损失权重

public:
    SRGAN(const GANConfig& config, size_t upscale_factor = 4,
          float lambda_content = 1.0f);

    Tensor generate(const Tensor& noise) override;
    Tensor upscale(const Tensor& low_res_image);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
    void train_step_sr(const Tensor& low_res, const Tensor& high_res);

private:
    float compute_content_loss(const Tensor& pred, const Tensor& target);
};

// 图像修复GAN
class InpaintingGenerator {
private:
    std::vector<std::unique_ptr<Layer>> encoder_layers;
    std::vector<std::unique_ptr<Layer>> decoder_layers;
    size_t num_channels;

public:
    InpaintingGenerator(size_t num_channels = 3);

    Tensor forward(const Tensor& masked_image, const Tensor& mask);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

class InpaintingDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> global_layers;
    std::vector<std::unique_ptr<Layer>> local_layers;

public:
    InpaintingDiscriminator(size_t num_channels = 3);

    std::pair<Tensor, Tensor> forward(const Tensor& input);  // global, local
    Tensor backward(const Tensor& grad_global, const Tensor& grad_local);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

class InpaintingGAN : public GANBase {
private:
    std::unique_ptr<InpaintingGenerator> generator;
    std::unique_ptr<InpaintingDiscriminator> discriminator;
    size_t num_channels;
    float lambda_reconstruction;

public:
    InpaintingGAN(const GANConfig& config, size_t num_channels = 3,
                  float lambda_reconstruction = 10.0f);

    Tensor generate(const Tensor& noise) override;
    Tensor inpaint(const Tensor& masked_image, const Tensor& mask);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
    void train_step_inpainting(const Tensor& images, const Tensor& masks);
};

// 数据增强GAN
class DataAugmentationGAN : public GANBase {
private:
    std::unique_ptr<VanillaGenerator> generator;
    std::unique_ptr<VanillaDiscriminator> discriminator;
    size_t output_dim;
    size_t num_classes;

public:
    DataAugmentationGAN(const GANConfig& config, size_t output_dim,
                        size_t num_classes = 10);

    Tensor generate(const Tensor& noise) override;
    std::vector<Tensor> generate_augmented_samples(size_t num_samples,
                                                   size_t target_class);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
    void train_with_labels(const std::vector<Tensor>& dataset,
                          const std::vector<size_t>& labels);
};

// 文本到图像GAN（简化版）
class Text2ImageGenerator {
private:
    std::vector<std::unique_ptr<Layer>> text_encoder;
    std::vector<std::unique_ptr<Layer>> image_generator;
    size_t text_embedding_dim;
    size_t latent_dim;
    size_t num_channels;

public:
    Text2ImageGenerator(size_t text_embedding_dim, size_t latent_dim,
                       size_t num_channels = 3);

    Tensor forward(const Tensor& text_embedding, const Tensor& noise);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

class Text2ImageDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> image_encoder;
    std::vector<std::unique_ptr<Layer>> text_encoder;
    std::vector<std::unique_ptr<Layer>> fusion_layers;

public:
    Text2ImageDiscriminator(size_t num_channels = 3, size_t text_embedding_dim = 256);

    Tensor forward(const Tensor& image, const Tensor& text_embedding);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

class Text2ImageGAN : public GANBase {
private:
    std::unique_ptr<Text2ImageGenerator> generator;
    std::unique_ptr<Text2ImageDiscriminator> discriminator;
    size_t text_embedding_dim;
    size_t num_channels;

public:
    Text2ImageGAN(const GANConfig& config, size_t text_embedding_dim = 256,
                  size_t num_channels = 3);

    Tensor generate(const Tensor& noise) override;
    Tensor generate_from_text(const Tensor& text_embedding, const Tensor& noise);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
    void train_step_text2image(const Tensor& images, const Tensor& text_embeddings);
};

// 视频生成GAN
class VideoGenerator {
private:
    std::vector<std::unique_ptr<Layer>> spatial_layers;
    std::vector<std::unique_ptr<Layer>> temporal_layers;
    size_t latent_dim;
    size_t num_frames;
    size_t num_channels;

public:
    VideoGenerator(size_t latent_dim, size_t num_frames = 16,
                  size_t num_channels = 3);

    Tensor forward(const Tensor& noise);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

class VideoDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> spatial_layers;
    std::vector<std::unique_ptr<Layer>> temporal_layers;

public:
    VideoDiscriminator(size_t num_frames = 16, size_t num_channels = 3);

    Tensor forward(const Tensor& video);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

class VideoGAN : public GANBase {
private:
    std::unique_ptr<VideoGenerator> generator;
    std::unique_ptr<VideoDiscriminator> discriminator;
    size_t num_frames;
    size_t num_channels;

public:
    VideoGAN(const GANConfig& config, size_t num_frames = 16,
             size_t num_channels = 3);

    Tensor generate(const Tensor& noise) override;
    Tensor generate_video(const Tensor& noise);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
};

// 3D形状生成GAN
class Shape3DGenerator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t latent_dim;
    size_t voxel_resolution;

public:
    Shape3DGenerator(size_t latent_dim, size_t voxel_resolution = 64);

    Tensor forward(const Tensor& noise);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

class Shape3DDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t voxel_resolution;

public:
    Shape3DDiscriminator(size_t voxel_resolution = 64);

    Tensor forward(const Tensor& voxel_grid);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

class Shape3DGAN : public GANBase {
private:
    std::unique_ptr<Shape3DGenerator> generator;
    std::unique_ptr<Shape3DDiscriminator> discriminator;
    size_t voxel_resolution;

public:
    Shape3DGAN(const GANConfig& config, size_t voxel_resolution = 64);

    Tensor generate(const Tensor& noise) override;
    Tensor generate_3d_shape(const Tensor& noise);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
};

} // namespace gan
} // namespace hala

#endif // GAN_APPLICATIONS_HPP
