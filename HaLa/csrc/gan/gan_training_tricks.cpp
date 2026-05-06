#include "gan_training_tricks.hpp"
#include "vanilla_gan.hpp"
#include <algorithm>
#include <cmath>

namespace hala {
namespace gan {

// LabelSmoothing实现
LabelSmoothing::LabelSmoothing(float smoothing_factor, bool one_sided)
    : smoothing_factor(smoothing_factor), one_sided(one_sided) {}

Tensor LabelSmoothing::smooth_labels(const Tensor& labels, bool real) {
    Tensor smoothed = labels.clone();

    if (real) {
        // 真实标签从1.0平滑到0.9
        for (auto& val : smoothed.data) {
            if (val > 0.5f) {
                val = 1.0f - smoothing_factor;
            }
        }
    } else if (!one_sided) {
        // 假标签从0.0平滑到0.1（仅在双边平滑时）
        for (auto& val : smoothed.data) {
            if (val < 0.5f) {
                val = smoothing_factor;
            }
        }
    }

    return smoothed;
}

float LabelSmoothing::get_real_label() const {
    return 1.0f - smoothing_factor;
}

float LabelSmoothing::get_fake_label() const {
    return one_sided ? 0.0f : smoothing_factor;
}

// ExperienceReplay实现
ExperienceReplay::ExperienceReplay(size_t buffer_size, float replay_prob)
    : buffer_size(buffer_size), replay_prob(replay_prob) {
    std::random_device rd;
    rng.seed(rd());
}

Tensor ExperienceReplay::get_fake_images(const Tensor& current_fakes) {
    if (fake_image_buffer.empty()) {
        return current_fakes;
    }

    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    size_t batch_size = current_fakes.shape[0];
    Tensor result = current_fakes.clone();

    for (size_t i = 0; i < batch_size; ++i) {
        if (dist(rng) < replay_prob && !fake_image_buffer.empty()) {
            // 从缓冲区随机选择一个图像
            std::uniform_int_distribution<size_t> idx_dist(0, fake_image_buffer.size() - 1);
            size_t idx = idx_dist(rng);

            // 复制图像数据（简化实现）
            const Tensor& buffered = fake_image_buffer[idx];
            size_t image_size = buffered.data.size() / buffered.shape[0];
            for (size_t j = 0; j < image_size; ++j) {
                result.data[i * image_size + j] = buffered.data[j];
            }
        }
    }

    return result;
}

void ExperienceReplay::update_buffer(const Tensor& fake_images) {
    fake_image_buffer.push_back(fake_images.clone());

    if (fake_image_buffer.size() > buffer_size) {
        fake_image_buffer.pop_front();
    }
}

// NoiseInjection实现
NoiseInjection::NoiseInjection(float noise_std, bool adaptive)
    : noise_std(noise_std), adaptive(adaptive) {
    std::random_device rd;
    rng.seed(rd());
}

Tensor NoiseInjection::add_noise(const Tensor& input, size_t epoch) {
    Tensor noisy = input.clone();

    // 自适应噪声：随着训练进行逐渐减少
    float current_std = noise_std;
    if (adaptive) {
        current_std = noise_std * std::exp(-0.01f * epoch);
    }

    std::normal_distribution<float> dist(0.0f, current_std);

    for (auto& val : noisy.data) {
        val += dist(rng);
    }

    return noisy;
}

// HistoricalAveraging实现
HistoricalAveraging::HistoricalAveraging(size_t max_history_size, float lambda)
    : max_history_size(max_history_size), lambda(lambda) {}

float HistoricalAveraging::compute_penalty(const std::vector<Tensor>& current_params) {
    if (parameter_history.empty()) {
        return 0.0f;
    }

    float penalty = 0.0f;
    size_t count = 0;

    for (const auto& historical_params : parameter_history) {
        for (size_t i = 0; i < current_params.size() && i < historical_params.size(); ++i) {
            for (size_t j = 0; j < current_params[i].data.size(); ++j) {
                float diff = current_params[i].data[j] - historical_params[i].data[j];
                penalty += diff * diff;
            }
        }
        count++;
    }

    return lambda * penalty / (count > 0 ? count : 1);
}

void HistoricalAveraging::update_history(const std::vector<Tensor>& params) {
    std::vector<Tensor> params_copy;
    for (const auto& p : params) {
        params_copy.push_back(p.clone());
    }

    parameter_history.push_back(params_copy);

    if (parameter_history.size() > max_history_size) {
        parameter_history.pop_front();
    }
}

// MinibatchDiscrimination实现
MinibatchDiscrimination::MinibatchDiscrimination(size_t input_dim, size_t num_kernels,
                                                 size_t kernel_dim)
    : input_dim(input_dim), num_kernels(num_kernels), kernel_dim(kernel_dim) {

    T_tensor = Tensor({input_dim, num_kernels, kernel_dim});
    utils::initialize_weights_normal(T_tensor, 0.0f, 0.02f);
}

Tensor MinibatchDiscrimination::forward(const Tensor& input) {
    size_t batch_size = input.shape[0];

    // 计算小批量特征
    Tensor mb_features = compute_minibatch_features(input);

    // 连接原始输入和小批量特征
    Tensor output({batch_size, input_dim + num_kernels});

    for (size_t b = 0; b < batch_size; ++b) {
        for (size_t i = 0; i < input_dim; ++i) {
            output.data[b * (input_dim + num_kernels) + i] = input.data[b * input_dim + i];
        }
        for (size_t i = 0; i < num_kernels; ++i) {
            output.data[b * (input_dim + num_kernels) + input_dim + i] = mb_features.data[b * num_kernels + i];
        }
    }

    return output;
}

Tensor MinibatchDiscrimination::compute_minibatch_features(const Tensor& input) {
    size_t batch_size = input.shape[0];
    Tensor features({batch_size, num_kernels});

    // 简化的小批量判别计算
    for (size_t b = 0; b < batch_size; ++b) {
        for (size_t k = 0; k < num_kernels; ++k) {
            float sum = 0.0f;

            // 计算与其他样本的距离
            for (size_t b2 = 0; b2 < batch_size; ++b2) {
                if (b == b2) continue;

                float dist = 0.0f;
                for (size_t d = 0; d < kernel_dim && d < input_dim; ++d) {
                    float diff = input.data[b * input_dim + d] - input.data[b2 * input_dim + d];
                    dist += diff * diff;
                }

                sum += std::exp(-dist);
            }

            features.data[b * num_kernels + k] = sum;
        }
    }

    return features;
}

Tensor MinibatchDiscrimination::backward(const Tensor& grad_output) {
    size_t batch_size = grad_output.shape[0];
    Tensor grad_input({batch_size, input_dim});

    // 简化的反向传播
    for (size_t b = 0; b < batch_size; ++b) {
        for (size_t i = 0; i < input_dim; ++i) {
            grad_input.data[b * input_dim + i] = grad_output.data[b * (input_dim + num_kernels) + i];
        }
    }

    return grad_input;
}

std::vector<Tensor> MinibatchDiscrimination::parameters() const {
    return {T_tensor};
}

std::vector<Tensor> MinibatchDiscrimination::gradients() const {
    return {Tensor(T_tensor.shape)};  // 简化实现
}

// VirtualBatchNorm实现
VirtualBatchNorm::VirtualBatchNorm(size_t num_features, float epsilon)
    : epsilon(epsilon), has_reference(false) {

    gamma = Tensor({num_features});
    beta = Tensor({num_features});

    for (auto& val : gamma.data) val = 1.0f;
    for (auto& val : beta.data) val = 0.0f;
}

void VirtualBatchNorm::set_reference_batch(const Tensor& batch) {
    reference_batch = batch.clone();
    has_reference = true;
}

Tensor VirtualBatchNorm::forward(const Tensor& input) {
    if (!has_reference) {
        return input;
    }

    size_t batch_size = input.shape[0];
    size_t num_features = input.shape[1];

    // 计算参考批次和当前输入的联合统计
    Tensor combined({batch_size + reference_batch.shape[0], num_features});

    for (size_t i = 0; i < reference_batch.data.size(); ++i) {
        combined.data[i] = reference_batch.data[i];
    }
    for (size_t i = 0; i < input.data.size(); ++i) {
        combined.data[reference_batch.data.size() + i] = input.data[i];
    }

    // 计算均值和方差
    Tensor mean({num_features});
    Tensor var({num_features});

    for (size_t f = 0; f < num_features; ++f) {
        float sum = 0.0f;
        size_t total_samples = combined.shape[0];

        for (size_t b = 0; b < total_samples; ++b) {
            sum += combined.data[b * num_features + f];
        }
        mean.data[f] = sum / total_samples;

        float var_sum = 0.0f;
        for (size_t b = 0; b < total_samples; ++b) {
            float diff = combined.data[b * num_features + f] - mean.data[f];
            var_sum += diff * diff;
        }
        var.data[f] = var_sum / total_samples;
    }

    // 归一化
    Tensor output = input.clone();
    for (size_t b = 0; b < batch_size; ++b) {
        for (size_t f = 0; f < num_features; ++f) {
            float normalized = (input.data[b * num_features + f] - mean.data[f]) /
                             std::sqrt(var.data[f] + epsilon);
            output.data[b * num_features + f] = gamma.data[f] * normalized + beta.data[f];
        }
    }

    return output;
}

Tensor VirtualBatchNorm::backward(const Tensor& grad_output) {
    return grad_output;  // 简化实现
}

std::vector<Tensor> VirtualBatchNorm::parameters() const {
    return {gamma, beta};
}

std::vector<Tensor> VirtualBatchNorm::gradients() const {
    return {Tensor(gamma.shape), Tensor(beta.shape)};
}

// TwoTimescaleUpdateRule实现
TwoTimescaleUpdateRule::TwoTimescaleUpdateRule(float g_lr, float d_lr,
                                               float beta1_g, float beta1_d)
    : g_learning_rate(g_lr), d_learning_rate(d_lr),
      beta1_g(beta1_g), beta1_d(beta1_d) {}

std::unique_ptr<Optimizer> TwoTimescaleUpdateRule::create_generator_optimizer() {
    return std::make_unique<AdamOptimizer>(g_learning_rate, beta1_g, 0.999f);
}

std::unique_ptr<Optimizer> TwoTimescaleUpdateRule::create_discriminator_optimizer() {
    return std::make_unique<AdamOptimizer>(d_learning_rate, beta1_d, 0.999f);
}

// ProgressiveTrainingScheduler实现
ProgressiveTrainingScheduler::ProgressiveTrainingScheduler(size_t total_stages,
                                                           size_t images_per_stage)
    : current_stage(0), total_stages(total_stages),
      images_per_stage(images_per_stage), images_seen(0), alpha(1.0f) {}

void ProgressiveTrainingScheduler::update(size_t batch_size) {
    images_seen += batch_size;

    // 计算当前阶段内的进度
    size_t stage_progress = images_seen % images_per_stage;
    alpha = std::min(1.0f, static_cast<float>(stage_progress) / (images_per_stage / 2));
}

bool ProgressiveTrainingScheduler::should_grow() const {
    return images_seen > 0 && images_seen % images_per_stage == 0 &&
           current_stage < total_stages - 1;
}

void ProgressiveTrainingScheduler::grow() {
    if (current_stage < total_stages - 1) {
        current_stage++;
        alpha = 0.0f;
    }
}

// AdaptiveDataAugmentation实现
AdaptiveDataAugmentation::AdaptiveDataAugmentation(float initial_prob,
                                                   float target_overfitting,
                                                   float adjustment_speed,
                                                   size_t window_size)
    : augmentation_prob(initial_prob), target_overfitting(target_overfitting),
      adjustment_speed(adjustment_speed), window_size(window_size) {}

Tensor AdaptiveDataAugmentation::augment(const Tensor& images) {
    std::random_device rd;
    std::mt19937 rng(rd());
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);

    if (dist(rng) < augmentation_prob) {
        return apply_augmentation(images);
    }

    return images;
}

void AdaptiveDataAugmentation::update_probability(float d_real_output) {
    discriminator_outputs.push_back(d_real_output);

    if (discriminator_outputs.size() > window_size) {
        discriminator_outputs.pop_front();
    }

    if (discriminator_outputs.size() >= window_size) {
        float overfitting = compute_overfitting_metric();
        float adjustment = (overfitting - target_overfitting) * adjustment_speed;
        augmentation_prob = std::max(0.0f, std::min(1.0f, augmentation_prob + adjustment));
    }
}

Tensor AdaptiveDataAugmentation::apply_augmentation(const Tensor& images) {
    // 简化的数据增强实现
    return images;
}

float AdaptiveDataAugmentation::compute_overfitting_metric() {
    float sum = 0.0f;
    for (float val : discriminator_outputs) {
        sum += val;
    }
    return sum / discriminator_outputs.size();
}

// GradientAccumulation实现
GradientAccumulation::GradientAccumulation(size_t accumulation_steps)
    : accumulation_steps(accumulation_steps), current_step(0) {}

void GradientAccumulation::accumulate(const std::vector<Tensor>& grads) {
    if (accumulated_grads.empty()) {
        accumulated_grads = grads;
        for (auto& g : accumulated_grads) {
            for (auto& val : g.data) val = 0.0f;
        }
    }

    for (size_t i = 0; i < grads.size() && i < accumulated_grads.size(); ++i) {
        for (size_t j = 0; j < grads[i].data.size(); ++j) {
            accumulated_grads[i].data[j] += grads[i].data[j];
        }
    }

    current_step++;
}

bool GradientAccumulation::should_update() const {
    return current_step >= accumulation_steps;
}

std::vector<Tensor> GradientAccumulation::get_accumulated_grads() {
    std::vector<Tensor> result = accumulated_grads;

    // 平均梯度
    for (auto& grad : result) {
        for (auto& val : grad.data) {
            val /= accumulation_steps;
        }
    }

    return result;
}

void GradientAccumulation::reset() {
    current_step = 0;
    for (auto& grad : accumulated_grads) {
        for (auto& val : grad.data) val = 0.0f;
    }
}

// GANTrainingTricks实现
GANTrainingTricks::GANTrainingTricks() {}

void GANTrainingTricks::enable_label_smoothing(float smoothing_factor) {
    label_smoothing = std::make_unique<LabelSmoothing>(smoothing_factor);
}

void GANTrainingTricks::enable_experience_replay(size_t buffer_size) {
    experience_replay = std::make_unique<ExperienceReplay>(buffer_size);
}

void GANTrainingTricks::enable_noise_injection(float noise_std) {
    noise_injection = std::make_unique<NoiseInjection>(noise_std);
}

void GANTrainingTricks::enable_adaptive_augmentation(float target_overfitting) {
    adaptive_augmentation = std::make_unique<AdaptiveDataAugmentation>(0.0f, target_overfitting);
}

void GANTrainingTricks::enable_gradient_accumulation(size_t steps) {
    gradient_accumulation = std::make_unique<GradientAccumulation>(steps);
}

Tensor GANTrainingTricks::apply_noise(const Tensor& input, size_t epoch) {
    if (noise_injection) {
        return noise_injection->add_noise(input, epoch);
    }
    return input;
}

Tensor GANTrainingTricks::apply_augmentation(const Tensor& input) {
    if (adaptive_augmentation) {
        return adaptive_augmentation->augment(input);
    }
    return input;
}

Tensor GANTrainingTricks::smooth_labels(const Tensor& labels, bool real) {
    if (label_smoothing) {
        return label_smoothing->smooth_labels(labels, real);
    }
    return labels;
}

Tensor GANTrainingTricks::get_replay_images(const Tensor& current_fakes) {
    if (experience_replay) {
        return experience_replay->get_fake_images(current_fakes);
    }
    return current_fakes;
}

void GANTrainingTricks::update_replay_buffer(const Tensor& fake_images) {
    if (experience_replay) {
        experience_replay->update_buffer(fake_images);
    }
}

} // namespace gan
} // namespace hala
