#ifndef GAN_BASE_HPP
#define GAN_BASE_HPP

#include <vector>
#include <memory>
#include <functional>
#include <random>
#include <cmath>
#include <string>

namespace hala {
namespace gan {

// 激活函数类型
enum class ActivationType {
    RELU,
    LEAKY_RELU,
    TANH,
    SIGMOID,
    NONE
};

// 归一化类型
enum class NormalizationType {
    BATCH_NORM,
    INSTANCE_NORM,
    LAYER_NORM,
    SPECTRAL_NORM,
    NONE
};

// 损失函数类型
enum class LossType {
    BCE,              // Binary Cross Entropy
    MSE,              // Mean Squared Error
    WASSERSTEIN,      // Wasserstein Distance
    HINGE,            // Hinge Loss
    LEAST_SQUARES     // Least Squares
};

// 张量类（简化版）
class Tensor {
public:
    std::vector<float> data;
    std::vector<size_t> shape;

    Tensor() = default;
    Tensor(const std::vector<size_t>& shape);
    Tensor(const std::vector<float>& data, const std::vector<size_t>& shape);

    size_t size() const;
    void reshape(const std::vector<size_t>& new_shape);
    Tensor clone() const;

    // 基本操作
    Tensor operator+(const Tensor& other) const;
    Tensor operator-(const Tensor& other) const;
    Tensor operator*(const Tensor& other) const;
    Tensor operator*(float scalar) const;

    // 统计操作
    float mean() const;
    float std() const;
    Tensor normalize() const;
};

// 优化器基类
class Optimizer {
public:
    virtual ~Optimizer() = default;
    virtual void step(std::vector<Tensor>& params, const std::vector<Tensor>& grads) = 0;
    virtual void zero_grad() = 0;
};

// Adam优化器
class AdamOptimizer : public Optimizer {
private:
    float learning_rate;
    float beta1;
    float beta2;
    float epsilon;
    int t;
    std::vector<Tensor> m;  // 一阶矩估计
    std::vector<Tensor> v;  // 二阶矩估计

public:
    AdamOptimizer(float lr = 0.0002f, float b1 = 0.5f, float b2 = 0.999f, float eps = 1e-8f);
    void step(std::vector<Tensor>& params, const std::vector<Tensor>& grads) override;
    void zero_grad() override;
};

// RMSprop优化器
class RMSpropOptimizer : public Optimizer {
private:
    float learning_rate;
    float alpha;
    float epsilon;
    std::vector<Tensor> v;

public:
    RMSpropOptimizer(float lr = 0.00005f, float alpha = 0.99f, float eps = 1e-8f);
    void step(std::vector<Tensor>& params, const std::vector<Tensor>& grads) override;
    void zero_grad() override;
};

// 层基类
class Layer {
public:
    virtual ~Layer() = default;
    virtual Tensor forward(const Tensor& input) = 0;
    virtual Tensor backward(const Tensor& grad_output) = 0;
    virtual std::vector<Tensor> parameters() const { return {}; }
    virtual std::vector<Tensor> gradients() const { return {}; }
};

// 全连接层
class LinearLayer : public Layer {
private:
    Tensor weights;
    Tensor bias;
    Tensor grad_weights;
    Tensor grad_bias;
    Tensor last_input;
    size_t in_features;
    size_t out_features;

public:
    LinearLayer(size_t in_features, size_t out_features);
    Tensor forward(const Tensor& input) override;
    Tensor backward(const Tensor& grad_output) override;
    std::vector<Tensor> parameters() const override;
    std::vector<Tensor> gradients() const override;
    void initialize_weights();
};

// 卷积层
class Conv2dLayer : public Layer {
private:
    Tensor weights;
    Tensor bias;
    Tensor grad_weights;
    Tensor grad_bias;
    Tensor last_input;
    size_t in_channels;
    size_t out_channels;
    size_t kernel_size;
    size_t stride;
    size_t padding;

public:
    Conv2dLayer(size_t in_channels, size_t out_channels, size_t kernel_size,
                size_t stride = 1, size_t padding = 0);
    Tensor forward(const Tensor& input) override;
    Tensor backward(const Tensor& grad_output) override;
    std::vector<Tensor> parameters() const override;
    std::vector<Tensor> gradients() const override;
};

// 转置卷积层
class ConvTranspose2dLayer : public Layer {
private:
    Tensor weights;
    Tensor bias;
    Tensor grad_weights;
    Tensor grad_bias;
    Tensor last_input;
    size_t in_channels;
    size_t out_channels;
    size_t kernel_size;
    size_t stride;
    size_t padding;

public:
    ConvTranspose2dLayer(size_t in_channels, size_t out_channels, size_t kernel_size,
                         size_t stride = 1, size_t padding = 0);
    Tensor forward(const Tensor& input) override;
    Tensor backward(const Tensor& grad_output) override;
    std::vector<Tensor> parameters() const override;
    std::vector<Tensor> gradients() const override;
};

// 批归一化层
class BatchNormLayer : public Layer {
private:
    Tensor gamma;
    Tensor beta;
    Tensor running_mean;
    Tensor running_var;
    Tensor grad_gamma;
    Tensor grad_beta;
    float momentum;
    float epsilon;
    bool training;

public:
    BatchNormLayer(size_t num_features, float momentum = 0.1f, float epsilon = 1e-5f);
    Tensor forward(const Tensor& input) override;
    Tensor backward(const Tensor& grad_output) override;
    void set_training(bool mode) { training = mode; }
    std::vector<Tensor> parameters() const override;
    std::vector<Tensor> gradients() const override;
};

// 激活函数层
class ActivationLayer : public Layer {
private:
    ActivationType type;
    float alpha;  // for LeakyReLU
    Tensor last_input;

public:
    ActivationLayer(ActivationType type, float alpha = 0.2f);
    Tensor forward(const Tensor& input) override;
    Tensor backward(const Tensor& grad_output) override;
};

// Dropout层
class DropoutLayer : public Layer {
private:
    float p;
    bool training;
    Tensor mask;
    std::mt19937 rng;

public:
    DropoutLayer(float p = 0.5f);
    Tensor forward(const Tensor& input) override;
    Tensor backward(const Tensor& grad_output) override;
    void set_training(bool mode) { training = mode; }
};

// GAN训练配置
struct GANConfig {
    size_t latent_dim = 100;
    size_t batch_size = 64;
    size_t num_epochs = 100;
    float learning_rate_g = 0.0002f;
    float learning_rate_d = 0.0002f;
    float beta1 = 0.5f;
    float beta2 = 0.999f;
    size_t n_critic = 5;  // for WGAN
    float lambda_gp = 10.0f;  // for WGAN-GP
    bool use_spectral_norm = false;
    bool use_self_attention = false;
    std::string checkpoint_dir = "./checkpoints";
    size_t save_interval = 10;
};

// GAN基类
class GANBase {
protected:
    GANConfig config;
    std::mt19937 rng;
    std::unique_ptr<Optimizer> optimizer_g;
    std::unique_ptr<Optimizer> optimizer_d;

    // 训练统计
    std::vector<float> g_losses;
    std::vector<float> d_losses;

public:
    GANBase(const GANConfig& config);
    virtual ~GANBase() = default;

    // 纯虚函数
    virtual Tensor generate(const Tensor& noise) = 0;
    virtual float discriminate(const Tensor& input) = 0;
    virtual void train_step(const Tensor& real_data) = 0;

    // 通用方法
    virtual void train(const std::vector<Tensor>& dataset);
    virtual Tensor sample_noise(size_t batch_size);
    virtual void save_checkpoint(const std::string& path);
    virtual void load_checkpoint(const std::string& path);

    // 获取训练历史
    const std::vector<float>& get_g_losses() const { return g_losses; }
    const std::vector<float>& get_d_losses() const { return d_losses; }
};

// 损失函数
class GANLoss {
public:
    static float binary_cross_entropy(const Tensor& pred, const Tensor& target);
    static Tensor binary_cross_entropy_grad(const Tensor& pred, const Tensor& target);

    static float mean_squared_error(const Tensor& pred, const Tensor& target);
    static Tensor mean_squared_error_grad(const Tensor& pred, const Tensor& target);

    static float wasserstein_loss(const Tensor& pred, bool real);
    static Tensor wasserstein_loss_grad(const Tensor& pred, bool real);

    static float hinge_loss(const Tensor& pred, bool real);
    static Tensor hinge_loss_grad(const Tensor& pred, bool real);
};

// 工具函数
namespace utils {
    Tensor gradient_penalty(const Tensor& real_data, const Tensor& fake_data,
                           std::function<Tensor(const Tensor&)> discriminator);

    Tensor spectral_normalization(const Tensor& weight);

    void initialize_weights_normal(Tensor& tensor, float mean = 0.0f, float std = 0.02f);
    void initialize_weights_xavier(Tensor& tensor);
    void initialize_weights_he(Tensor& tensor);

    std::vector<Tensor> create_mini_batches(const std::vector<Tensor>& dataset, size_t batch_size);
}

} // namespace gan
} // namespace hala

#endif // GAN_BASE_HPP
