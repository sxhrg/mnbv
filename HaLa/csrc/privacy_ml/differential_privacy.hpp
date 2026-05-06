#pragma once

#include <vector>
#include <random>
#include <cmath>
#include <memory>
#include <algorithm>
#include <stdexcept>

namespace hala {
namespace privacy_ml {

// 隐私预算结构
struct PrivacyBudget {
    double epsilon;
    double delta;
    double sensitivity;
    int composition_rounds;
};

// 拉普拉斯机制
class LaplaceMechanism {
private:
    std::mt19937 rng_;
    std::uniform_real_distribution<double> uniform_;

public:
    LaplaceMechanism() : rng_(std::random_device{}()), uniform_(0.0, 1.0) {}

    // 添加拉普拉斯噪声
    double add_noise(double value, double sensitivity, double epsilon) {
        double scale = sensitivity / epsilon;
        double u = uniform_(rng_) - 0.5;
        double noise = -scale * (u > 0 ? 1.0 : -1.0) * std::log(1.0 - 2.0 * std::abs(u));
        return value + noise;
    }

    // 向量添加噪声
    std::vector<double> add_noise_vector(
        const std::vector<double>& values,
        double sensitivity,
        double epsilon
    ) {
        std::vector<double> result;
        result.reserve(values.size());
        for (double v : values) {
            result.push_back(add_noise(v, sensitivity, epsilon));
        }
        return result;
    }

    // 计算隐私损失
    double compute_privacy_loss(double epsilon, int num_queries) {
        return epsilon * num_queries;
    }
};

// 高斯机制
class GaussianMechanism {
private:
    std::mt19937 rng_;
    std::normal_distribution<double> normal_;

public:
    GaussianMechanism() : rng_(std::random_device{}()), normal_(0.0, 1.0) {}

    // 添加高斯噪声
    double add_noise(double value, double sensitivity, double epsilon, double delta) {
        double sigma = sensitivity * std::sqrt(2.0 * std::log(1.25 / delta)) / epsilon;
        return value + normal_(rng_) * sigma;
    }

    // 向量添加噪声
    std::vector<double> add_noise_vector(
        const std::vector<double>& values,
        double sensitivity,
        double epsilon,
        double delta
    ) {
        std::vector<double> result;
        result.reserve(values.size());
        double sigma = sensitivity * std::sqrt(2.0 * std::log(1.25 / delta)) / epsilon;
        for (double v : values) {
            result.push_back(v + normal_(rng_) * sigma);
        }
        return result;
    }

    // 使用高级组合定理计算隐私损失
    double compute_privacy_loss(
        double epsilon_per_query,
        double delta,
        int num_queries
    ) {
        return epsilon_per_query * std::sqrt(2.0 * num_queries * std::log(1.0 / delta));
    }
};

// 指数机制
class ExponentialMechanism {
private:
    std::mt19937 rng_;
    std::uniform_real_distribution<double> uniform_;

public:
    ExponentialMechanism() : rng_(std::random_device{}()), uniform_(0.0, 1.0) {}

    // 选择最优输出
    template<typename T>
    T select(
        const std::vector<T>& candidates,
        const std::vector<double>& scores,
        double sensitivity,
        double epsilon
    ) {
        if (candidates.empty() || candidates.size() != scores.size()) {
            throw std::invalid_argument("Invalid candidates or scores");
        }

        // 计算概率权重
        std::vector<double> weights;
        weights.reserve(scores.size());
        double max_score = *std::max_element(scores.begin(), scores.end());

        for (double score : scores) {
            weights.push_back(std::exp((epsilon * (score - max_score)) / (2.0 * sensitivity)));
        }

        // 归一化
        double sum = std::accumulate(weights.begin(), weights.end(), 0.0);
        for (auto& w : weights) {
            w /= sum;
        }

        // 采样
        double r = uniform_(rng_);
        double cumsum = 0.0;
        for (size_t i = 0; i < weights.size(); ++i) {
            cumsum += weights[i];
            if (r <= cumsum) {
                return candidates[i];
            }
        }

        return candidates.back();
    }
};

// DP-SGD (差分隐私随机梯度下降)
class DPSGD {
private:
    double clip_norm_;
    double noise_multiplier_;
    double epsilon_;
    double delta_;
    int batch_size_;
    std::unique_ptr<GaussianMechanism> gaussian_;

public:
    DPSGD(double clip_norm, double noise_multiplier, double epsilon, double delta, int batch_size)
        : clip_norm_(clip_norm),
          noise_multiplier_(noise_multiplier),
          epsilon_(epsilon),
          delta_(delta),
          batch_size_(batch_size),
          gaussian_(std::make_unique<GaussianMechanism>()) {}

    // 梯度裁剪
    std::vector<double> clip_gradient(const std::vector<double>& gradient) {
        double norm = 0.0;
        for (double g : gradient) {
            norm += g * g;
        }
        norm = std::sqrt(norm);

        if (norm > clip_norm_) {
            std::vector<double> clipped;
            clipped.reserve(gradient.size());
            double scale = clip_norm_ / norm;
            for (double g : gradient) {
                clipped.push_back(g * scale);
            }
            return clipped;
        }

        return gradient;
    }

    // 添加噪声到梯度
    std::vector<double> add_noise_to_gradient(const std::vector<double>& gradient) {
        double sigma = noise_multiplier_ * clip_norm_;
        std::vector<double> noisy_gradient;
        noisy_gradient.reserve(gradient.size());

        std::mt19937 rng(std::random_device{}());
        std::normal_distribution<double> normal(0.0, sigma);

        for (double g : gradient) {
            noisy_gradient.push_back(g + normal(rng));
        }

        return noisy_gradient;
    }

    // 处理批次梯度
    std::vector<double> process_batch_gradients(
        const std::vector<std::vector<double>>& batch_gradients
    ) {
        if (batch_gradients.empty()) {
            return {};
        }

        size_t dim = batch_gradients[0].size();
        std::vector<double> sum_gradient(dim, 0.0);

        // 裁剪每个样本的梯度并求和
        for (const auto& grad : batch_gradients) {
            auto clipped = clip_gradient(grad);
            for (size_t i = 0; i < dim; ++i) {
                sum_gradient[i] += clipped[i];
            }
        }

        // 平均
        for (auto& g : sum_gradient) {
            g /= batch_gradients.size();
        }

        // 添加噪声
        return add_noise_to_gradient(sum_gradient);
    }

    // 计算隐私损失
    double compute_privacy_loss(int num_steps) {
        double q = static_cast<double>(batch_size_) / 60000.0; // 假设数据集大小
        double sigma = noise_multiplier_;

        // 使用Renyi差分隐私
        double alpha = 2.0;
        double rdp = q * q * num_steps / (2.0 * sigma * sigma);

        // 转换为(epsilon, delta)-DP
        return rdp + std::log(1.0 / delta_) / (alpha - 1.0);
    }
};

// 隐私预算管理器
class PrivacyBudgetManager {
private:
    PrivacyBudget total_budget_;
    PrivacyBudget spent_budget_;
    std::vector<double> round_epsilons_;
    std::vector<double> round_deltas_;

public:
    explicit PrivacyBudgetManager(const PrivacyBudget& budget)
        : total_budget_(budget) {
        spent_budget_.epsilon = 0.0;
        spent_budget_.delta = 0.0;
        spent_budget_.sensitivity = budget.sensitivity;
        spent_budget_.composition_rounds = 0;
    }

    // 检查是否可以消费预算
    bool can_spend(double epsilon, double delta) const {
        return (spent_budget_.epsilon + epsilon <= total_budget_.epsilon) &&
               (spent_budget_.delta + delta <= total_budget_.delta);
    }

    // 消费预算
    void spend(double epsilon, double delta) {
        if (!can_spend(epsilon, delta)) {
            throw std::runtime_error("Insufficient privacy budget");
        }
        spent_budget_.epsilon += epsilon;
        spent_budget_.delta += delta;
        spent_budget_.composition_rounds++;
        round_epsilons_.push_back(epsilon);
        round_deltas_.push_back(delta);
    }

    // 获取剩余预算
    PrivacyBudget get_remaining() const {
        PrivacyBudget remaining = total_budget_;
        remaining.epsilon -= spent_budget_.epsilon;
        remaining.delta -= spent_budget_.delta;
        remaining.composition_rounds = total_budget_.composition_rounds -
                                      spent_budget_.composition_rounds;
        return remaining;
    }

    // 获取已消费预算
    double get_spent_epsilon() const { return spent_budget_.epsilon; }
    double get_spent_delta() const { return spent_budget_.delta; }
    int get_num_rounds() const { return spent_budget_.composition_rounds; }

    // 使用Renyi差分隐私进行更精确的组合
    double compute_rdp_epsilon(double alpha) const {
        double rdp = 0.0;
        for (size_t i = 0; i < round_epsilons_.size(); ++i) {
            double eps = round_epsilons_[i];
            rdp += eps * eps / (2.0 * alpha);
        }
        return rdp;
    }

    // 使用高级组合定理
    double compute_advanced_composition() const {
        if (round_epsilons_.empty()) return 0.0;

        double epsilon_sum = 0.0;
        for (double eps : round_epsilons_) {
            epsilon_sum += eps * eps;
        }

        int k = round_epsilons_.size();
        double delta_sum = spent_budget_.delta;

        return std::sqrt(2.0 * k * std::log(1.0 / delta_sum)) *
               std::sqrt(epsilon_sum / k) + k * round_epsilons_[0] *
               (std::exp(round_epsilons_[0]) - 1.0);
    }

    // 重置预算
    void reset() {
        spent_budget_.epsilon = 0.0;
        spent_budget_.delta = 0.0;
        spent_budget_.composition_rounds = 0;
        round_epsilons_.clear();
        round_deltas_.clear();
    }
};

// 本地差分隐私
class LocalDifferentialPrivacy {
private:
    std::mt19937 rng_;
    std::uniform_real_distribution<double> uniform_;

public:
    LocalDifferentialPrivacy() : rng_(std::random_device{}()), uniform_(0.0, 1.0) {}

    // 随机响应机制
    bool randomized_response(bool true_value, double epsilon) {
        double p = std::exp(epsilon) / (std::exp(epsilon) + 1.0);
        double r = uniform_(rng_);

        if (true_value) {
            return r < p;
        } else {
            return r >= p;
        }
    }

    // RAPPOR机制
    std::vector<bool> rappor(
        const std::vector<bool>& true_values,
        double epsilon
    ) {
        std::vector<bool> perturbed;
        perturbed.reserve(true_values.size());

        for (bool v : true_values) {
            perturbed.push_back(randomized_response(v, epsilon));
        }

        return perturbed;
    }

    // 一元编码
    std::vector<bool> unary_encoding(int value, int domain_size) {
        std::vector<bool> encoded(domain_size, false);
        if (value >= 0 && value < domain_size) {
            encoded[value] = true;
        }
        return encoded;
    }
};

} // namespace privacy_ml
} // namespace hala
