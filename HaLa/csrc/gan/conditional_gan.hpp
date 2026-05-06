#ifndef CONDITIONAL_GAN_HPP
#define CONDITIONAL_GAN_HPP

#include "gan_base.hpp"
#include <memory>

namespace hala {
namespace gan {

// 条件GAN生成器
class ConditionalGenerator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t latent_dim;
    size_t num_classes;
    size_t output_dim;

public:
    ConditionalGenerator(size_t latent_dim, size_t num_classes, size_t output_dim,
                        const std::vector<size_t>& hidden_dims);

    Tensor forward(const Tensor& noise, const Tensor& labels);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// 条件GAN判别器
class ConditionalDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t input_dim;
    size_t num_classes;

public:
    ConditionalDiscriminator(size_t input_dim, size_t num_classes,
                            const std::vector<size_t>& hidden_dims);

    Tensor forward(const Tensor& input, const Tensor& labels);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// CGAN（条件GAN）
class CGAN : public GANBase {
private:
    std::unique_ptr<ConditionalGenerator> generator;
    std::unique_ptr<ConditionalDiscriminator> discriminator;
    size_t output_dim;
    size_t num_classes;

public:
    CGAN(const GANConfig& config, size_t output_dim, size_t num_classes,
         const std::vector<size_t>& g_hidden_dims = {256, 512, 1024},
         const std::vector<size_t>& d_hidden_dims = {512, 256});

    Tensor generate(const Tensor& noise) override;
    Tensor generate_conditional(const Tensor& noise, const Tensor& labels);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
    void train_step_conditional(const Tensor& real_data, const Tensor& labels);
};

// ACGAN（辅助分类器GAN）
class ACGANGenerator {
private:
    std::vector<std::unique_ptr<Layer>> layers;
    size_t latent_dim;
    size_t num_classes;
    size_t output_dim;

public:
    ACGANGenerator(size_t latent_dim, size_t num_classes, size_t output_dim,
                   const std::vector<size_t>& hidden_dims);

    Tensor forward(const Tensor& noise, const Tensor& labels);
    Tensor backward(const Tensor& grad_output);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// ACGAN判别器（输出真假判断和类别）
class ACGANDiscriminator {
private:
    std::vector<std::unique_ptr<Layer>> shared_layers;
    std::vector<std::unique_ptr<Layer>> validity_layers;
    std::vector<std::unique_ptr<Layer>> class_layers;
    size_t input_dim;
    size_t num_classes;

public:
    ACGANDiscriminator(size_t input_dim, size_t num_classes,
                      const std::vector<size_t>& hidden_dims);

    std::pair<Tensor, Tensor> forward(const Tensor& input);  // 返回(validity, class_logits)
    Tensor backward(const Tensor& grad_validity, const Tensor& grad_class);
    std::vector<Tensor> parameters() const;
    std::vector<Tensor> gradients() const;
};

// ACGAN
class ACGAN : public GANBase {
private:
    std::unique_ptr<ACGANGenerator> generator;
    std::unique_ptr<ACGANDiscriminator> discriminator;
    size_t output_dim;
    size_t num_classes;

public:
    ACGAN(const GANConfig& config, size_t output_dim, size_t num_classes,
          const std::vector<size_t>& g_hidden_dims = {256, 512, 1024},
          const std::vector<size_t>& d_hidden_dims = {512, 256});

    Tensor generate(const Tensor& noise) override;
    Tensor generate_with_class(const Tensor& noise, const Tensor& labels);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;
    void train_step_with_labels(const Tensor& real_data, const Tensor& labels);
};

// InfoGAN（信息最大化GAN）
class InfoGAN : public GANBase {
private:
    std::unique_ptr<VanillaGenerator> generator;
    std::unique_ptr<VanillaDiscriminator> discriminator;
    std::vector<std::unique_ptr<Layer>> q_network;  // 用于预测隐变量
    size_t output_dim;
    size_t code_dim;  // 隐变量维度

public:
    InfoGAN(const GANConfig& config, size_t output_dim, size_t code_dim = 10,
            const std::vector<size_t>& g_hidden_dims = {256, 512, 1024},
            const std::vector<size_t>& d_hidden_dims = {512, 256});

    Tensor generate(const Tensor& noise) override;
    Tensor generate_with_code(const Tensor& noise, const Tensor& code);
    float discriminate(const Tensor& input) override;
    void train_step(const Tensor& real_data) override;

private:
    Tensor predict_code(const Tensor& input);
    float mutual_information_loss(const Tensor& pred_code, const Tensor& true_code);
};

} // namespace gan
} // namespace hala

#endif // CONDITIONAL_GAN_HPP
