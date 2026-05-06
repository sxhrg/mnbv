#ifndef GAN_TRAINING_TRICKS_HPP
#define GAN_TRAINING_TRICKS_HPP

#include "gan_base.hpp"
#include <deque>
#include <memory>

namespace hala {
namespace gan {

// 特征匹配
class FeatureMatching {
private:
    std::unique_ptr<VanillaDiscriminator> discriminator;
    size_t feature_layer_idx;

public:
    FeatureMatching(std::unique_ptr<VanillaDiscriminator> disc, size_t feature_layer_idx = 2);

    float compute_loss(const Tensor& real_features, const Tensor& fake_features);
    Tensor extract_features(const Tensor& input);
};

// 小批量判别（Minibatch Discrimination）
class MinibatchDiscrimination : public Layer {
private:
    Tensor T_tensor;  // 学习的张量
    size_t num_kernels;
    size_t kernel_dim;
    size_t input_dim;

public:
    MinibatchDiscrimination(size_t input_dim, size_t num_kernels = 100, size_t kernel_dim = 5);

    Tensor forward(const Tensor& input) override;
    Tensor backward(const Tensor& grad_output) override;
    std::vector<Tensor> parameters() const override;
    std::vector<Tensor> gradients() const override;

private:
    Tensor compute_minibatch_features(const Tensor& input);
};

// 历史平均（Historical Averaging）
class HistoricalAveraging {
private:
    std::deque<std::vector<Tensor>> parameter_history;
    size_t max_history_size;
    float lambda;

public:
    HistoricalAveraging(size_t max_history_size = 100, float lambda = 0.01f);

    float compute_penalty(const std::vector<Tensor>& current_params);
    void update_history(const std::vector<Tensor>& params);
};

// 单边标签平滑（One-sided Label Smoothing）
class LabelSmoothing {
private:
    float smoothing_factor;
    bool one_sided;

public:
    LabelSmoothing(float smoothing_factor = 0.1f, bool one_sided = true);

    Tensor smooth_labels(const Tensor& labels, bool real);
    float get_real_label() const;
    float get_fake_label() const;
};

// 虚拟批归一化（Virtual Batch Normalization）
class VirtualBatchNorm : public Layer {
private:
    Tensor reference_batch;
    Tensor gamma;
    Tensor beta;
    float epsilon;
    bool has_reference;

public:
    VirtualBatchNorm(size_t num_features, float epsilon = 1e-5f);

    void set_reference_batch(const Tensor& batch);
    Tensor forward(const Tensor& input) override;
    Tensor backward(const Tensor& grad_output) override;
    std::vector<Tensor> parameters() const override;
    std::vector<Tensor> gradients() const override;
};

// 经验重放（Experience Replay）
class ExperienceReplay {
private:
    std::deque<Tensor> fake_image_buffer;
    size_t buffer_size;
    float replay_prob;
    std::mt19937 rng;

public:
    ExperienceReplay(size_t buffer_size = 50, float replay_prob = 0.5f);

    Tensor get_fake_images(const Tensor& current_fakes);
    void update_buffer(const Tensor& fake_images);
};

// 噪声注入
class NoiseInjection {
private:
    float noise_std;
    bool adaptive;
    std::mt19937 rng;

public:
    NoiseInjection(float noise_std = 0.1f, bool adaptive = true);

    Tensor add_noise(const Tensor& input, size_t epoch);
    void set_noise_std(float std) { noise_std = std; }
    float get_noise_std() const { return noise_std; }
};

// 两时间尺度更新规则（TTUR）
class TwoTimescaleUpdateRule {
private:
    float g_learning_rate;
    float d_learning_rate;
    float beta1_g;
    float beta1_d;

public:
    TwoTimescaleUpdateRule(float g_lr = 0.0001f, float d_lr = 0.0004f,
                          float beta1_g = 0.0f, float beta1_d = 0.0f);

    std::unique_ptr<Optimizer> create_generator_optimizer();
    std::unique_ptr<Optimizer> create_discriminator_optimizer();
};

// 渐进式训练调度器
class ProgressiveTrainingScheduler {
private:
    size_t current_stage;
    size_t total_stages;
    size_t images_per_stage;
    size_t images_seen;
    float alpha;  // 混合系数

public:
    ProgressiveTrainingScheduler(size_t total_stages, size_t images_per_stage);

    void update(size_t batch_size);
    bool should_grow() const;
    float get_alpha() const { return alpha; }
    size_t get_current_stage() const { return current_stage; }
    void grow();
};

// 自适应数据增强（ADA）
class AdaptiveDataAugmentation {
private:
    float augmentation_prob;
    float target_overfitting;
    float adjustment_speed;
    std::deque<float> discriminator_outputs;
    size_t window_size;

public:
    AdaptiveDataAugmentation(float initial_prob = 0.0f,
                            float target_overfitting = 0.6f,
                            float adjustment_speed = 0.01f,
                            size_t window_size = 500);

    Tensor augment(const Tensor& images);
    void update_probability(float d_real_output);
    float get_augmentation_prob() const { return augmentation_prob; }

private:
    Tensor apply_augmentation(const Tensor& images);
    float compute_overfitting_metric();
};

// 梯度累积
class GradientAccumulation {
private:
    std::vector<Tensor> accumulated_grads;
    size_t accumulation_steps;
    size_t current_step;

public:
    GradientAccumulation(size_t accumulation_steps);

    void accumulate(const std::vector<Tensor>& grads);
    bool should_update() const;
    std::vector<Tensor> get_accumulated_grads();
    void reset();
};

// 混合精度训练
class MixedPrecisionTraining {
private:
    float loss_scale;
    float max_loss_scale;
    float scale_factor;
    size_t scale_window;
    size_t steps_since_scale;

public:
    MixedPrecisionTraining(float initial_scale = 1024.0f,
                          float max_scale = 65536.0f,
                          float scale_factor = 2.0f,
                          size_t scale_window = 2000);

    std::vector<Tensor> scale_gradients(const std::vector<Tensor>& grads);
    std::vector<Tensor> unscale_gradients(const std::vector<Tensor>& scaled_grads);
    void update_scale(bool overflow_detected);
    float get_loss_scale() const { return loss_scale; }
};

// R1/R2正则化
class R1R2Regularization {
private:
    float lambda_r1;
    float lambda_r2;

public:
    R1R2Regularization(float lambda_r1 = 10.0f, float lambda_r2 = 0.0f);

    float compute_r1_penalty(const Tensor& real_data,
                            std::function<Tensor(const Tensor&)> discriminator);
    float compute_r2_penalty(const Tensor& fake_data,
                            std::function<Tensor(const Tensor&)> discriminator);
};

// 路径长度正则化（用于StyleGAN）
class PathLengthRegularization {
private:
    float decay;
    float lambda;
    Tensor mean_path_length;

public:
    PathLengthRegularization(float decay = 0.01f, float lambda = 2.0f);

    float compute_penalty(const Tensor& fake_images, const Tensor& latents);
    void update_mean_path_length(float current_path_length);
};

// 训练技巧组合器
class GANTrainingTricks {
private:
    std::unique_ptr<FeatureMatching> feature_matching;
    std::unique_ptr<LabelSmoothing> label_smoothing;
    std::unique_ptr<ExperienceReplay> experience_replay;
    std::unique_ptr<NoiseInjection> noise_injection;
    std::unique_ptr<AdaptiveDataAugmentation> adaptive_augmentation;
    std::unique_ptr<GradientAccumulation> gradient_accumulation;

public:
    GANTrainingTricks();

    void enable_feature_matching(std::unique_ptr<VanillaDiscriminator> disc);
    void enable_label_smoothing(float smoothing_factor = 0.1f);
    void enable_experience_replay(size_t buffer_size = 50);
    void enable_noise_injection(float noise_std = 0.1f);
    void enable_adaptive_augmentation(float target_overfitting = 0.6f);
    void enable_gradient_accumulation(size_t steps);

    // 应用技巧
    Tensor apply_noise(const Tensor& input, size_t epoch);
    Tensor apply_augmentation(const Tensor& input);
    Tensor smooth_labels(const Tensor& labels, bool real);
    Tensor get_replay_images(const Tensor& current_fakes);
    void update_replay_buffer(const Tensor& fake_images);

    bool has_feature_matching() const { return feature_matching != nullptr; }
    bool has_label_smoothing() const { return label_smoothing != nullptr; }
    bool has_experience_replay() const { return experience_replay != nullptr; }
};

} // namespace gan
} // namespace hala

#endif // GAN_TRAINING_TRICKS_HPP
