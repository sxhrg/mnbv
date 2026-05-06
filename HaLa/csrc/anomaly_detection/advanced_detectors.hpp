#pragma once

#include "anomaly_base.hpp"
#include <random>
#include <cmath>
#include <algorithm>

namespace hala {
namespace anomaly {

// Dixon检验
class DixonDetector : public AnomalyDetectorBase {
public:
    explicit DixonDetector(double alpha = 0.05) : alpha_(alpha) {}

    AnomalyResult detect(const std::vector<double>& data) override {
        AnomalyResult result;
        result.method = "Dixon Test";

        if (data.size() < 3 || data.size() > 30) {
            // Dixon检验适用于小样本(3-30)
            return result;
        }

        std::vector<double> sorted_data = data;
        std::sort(sorted_data.begin(), sorted_data.end());

        result.is_anomaly.resize(data.size(), false);
        result.scores.resize(data.size(), 0.0);

        size_t n = sorted_data.size();

        // Q检验统计量
        double Q_low = 0.0, Q_high = 0.0;

        if (n <= 7) {
            // Q10检验
            Q_low = (sorted_data[1] - sorted_data[0]) /
                    (sorted_data[n-1] - sorted_data[0]);
            Q_high = (sorted_data[n-1] - sorted_data[n-2]) /
                     (sorted_data[n-1] - sorted_data[0]);
        } else if (n <= 10) {
            // Q11检验
            Q_low = (sorted_data[1] - sorted_data[0]) /
                    (sorted_data[n-2] - sorted_data[0]);
            Q_high = (sorted_data[n-1] - sorted_data[n-2]) /
                     (sorted_data[n-1] - sorted_data[1]);
        } else {
            // Q22检验
            Q_low = (sorted_data[2] - sorted_data[0]) /
                    (sorted_data[n-2] - sorted_data[0]);
            Q_high = (sorted_data[n-1] - sorted_data[n-3]) /
                     (sorted_data[n-1] - sorted_data[2]);
        }

        // 临界值（简化版，实际应查表）
        double critical_value = get_critical_value(n, alpha_);
        result.threshold = critical_value;

        // 检测最小值
        if (Q_low > critical_value) {
            for (size_t i = 0; i < data.size(); ++i) {
                if (std::abs(data[i] - sorted_data[0]) < 1e-10) {
                    result.is_anomaly[i] = true;
                    result.scores[i] = Q_low;
                    result.anomaly_indices.push_back(i);
                    break;
                }
            }
        }

        // 检测最大值
        if (Q_high > critical_value) {
            for (size_t i = 0; i < data.size(); ++i) {
                if (std::abs(data[i] - sorted_data[n-1]) < 1e-10) {
                    result.is_anomaly[i] = true;
                    result.scores[i] = Q_high;
                    result.anomaly_indices.push_back(i);
                    break;
                }
            }
        }

        return result;
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        // 对每个特征独立应用Dixon检验
        AnomalyResult result;
        result.method = "Dixon Test (Multivariate)";

        if (data.empty()) return result;

        size_t n_samples = data.size();
        size_t n_features = data[0].size();

        result.is_anomaly.resize(n_samples, false);
        result.scores.resize(n_samples, 0.0);

        for (size_t j = 0; j < n_features; ++j) {
            std::vector<double> feature_data(n_samples);
            for (size_t i = 0; i < n_samples; ++i) {
                feature_data[i] = data[i][j];
            }

            auto feature_result = detect(feature_data);
            for (size_t i = 0; i < n_samples; ++i) {
                if (feature_result.is_anomaly[i]) {
                    result.is_anomaly[i] = true;
                    result.scores[i] = std::max(result.scores[i], feature_result.scores[i]);
                }
            }
        }

        for (size_t i = 0; i < n_samples; ++i) {
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    double alpha_;

    double get_critical_value(size_t n, double alpha) {
        // Dixon Q检验临界值表（alpha=0.05）
        static const std::map<size_t, double> critical_values = {
            {3, 0.970}, {4, 0.829}, {5, 0.710}, {6, 0.625}, {7, 0.568},
            {8, 0.526}, {9, 0.493}, {10, 0.466}, {11, 0.444}, {12, 0.426},
            {13, 0.410}, {14, 0.396}, {15, 0.384}, {16, 0.374}, {17, 0.365},
            {18, 0.356}, {19, 0.349}, {20, 0.342}, {21, 0.337}, {22, 0.331},
            {23, 0.326}, {24, 0.321}, {25, 0.317}, {26, 0.312}, {27, 0.308},
            {28, 0.305}, {29, 0.301}, {30, 0.290}
        };

        auto it = critical_values.find(n);
        if (it != critical_values.end()) {
            return it->second;
        }
        return 0.3; // 默认值
    }
};

// One-Class SVM
class OneClassSVM : public AnomalyDetectorBase {
public:
    OneClassSVM(double nu = 0.1, double gamma = 0.1, size_t max_iters = 1000)
        : nu_(nu), gamma_(gamma), max_iters_(max_iters) {
        rng_.seed(42);
    }

    void fit(const std::vector<std::vector<double>>& data) override {
        if (data.empty()) return;

        training_data_ = data;
        size_t n_samples = data.size();

        // 初始化拉格朗日乘子
        alphas_.resize(n_samples, 0.0);

        // 计算核矩阵
        kernel_matrix_ = compute_kernel_matrix(data);

        // 简化的SMO算法
        for (size_t iter = 0; iter < max_iters_; ++iter) {
            bool changed = false;

            for (size_t i = 0; i < n_samples; ++i) {
                for (size_t j = i + 1; j < n_samples; ++j) {
                    // 计算误差
                    double Ei = compute_decision_function(data[i]) - 1.0;
                    double Ej = compute_decision_function(data[j]) - 1.0;

                    // 更新alpha
                    double old_alpha_i = alphas_[i];
                    double old_alpha_j = alphas_[j];

                    // 计算边界
                    double L = std::max(0.0, alphas_[i] + alphas_[j] - 1.0 / (nu_ * n_samples));
                    double H = std::min(1.0 / (nu_ * n_samples), alphas_[i] + alphas_[j]);

                    if (std::abs(L - H) < 1e-10) continue;

                    // 计算eta
                    double eta = 2.0 * kernel_matrix_[i][j] -
                                kernel_matrix_[i][i] - kernel_matrix_[j][j];

                    if (eta >= 0) continue;

                    // 更新alpha_j
                    alphas_[j] -= (Ej - Ei) / eta;
                    alphas_[j] = std::max(L, std::min(H, alphas_[j]));

                    if (std::abs(alphas_[j] - old_alpha_j) < 1e-5) continue;

                    // 更新alpha_i
                    alphas_[i] += old_alpha_j - alphas_[j];

                    changed = true;
                }
            }

            if (!changed) break;
        }

        // 计算偏置rho
        rho_ = 0.0;
        size_t n_support = 0;
        for (size_t i = 0; i < n_samples; ++i) {
            if (alphas_[i] > 1e-5 && alphas_[i] < 1.0 / (nu_ * n_samples) - 1e-5) {
                rho_ += compute_decision_function(data[i]);
                n_support++;
            }
        }
        if (n_support > 0) {
            rho_ /= n_support;
        }
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        return AnomalyResult();
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "One-Class SVM";

        if (training_data_.empty()) {
            fit(data);
        }

        size_t n_samples = data.size();
        result.scores.resize(n_samples);
        result.is_anomaly.resize(n_samples);

        // 计算决策函数值
        for (size_t i = 0; i < n_samples; ++i) {
            double score = compute_decision_function(data[i]) - rho_;
            result.scores[i] = -score; // 负值表示异常
        }

        // 根据contamination确定阈值
        std::vector<double> sorted_scores = result.scores;
        std::sort(sorted_scores.begin(), sorted_scores.end(), std::greater<double>());
        size_t threshold_idx = static_cast<size_t>(contamination_ * n_samples);
        result.threshold = sorted_scores[threshold_idx];

        for (size_t i = 0; i < n_samples; ++i) {
            result.is_anomaly[i] = result.scores[i] > result.threshold;
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    double nu_;
    double gamma_;
    size_t max_iters_;
    std::mt19937 rng_;

    std::vector<std::vector<double>> training_data_;
    std::vector<double> alphas_;
    std::vector<std::vector<double>> kernel_matrix_;
    double rho_;

    double rbf_kernel(const std::vector<double>& x1, const std::vector<double>& x2) {
        double sum = 0.0;
        for (size_t i = 0; i < x1.size(); ++i) {
            double diff = x1[i] - x2[i];
            sum += diff * diff;
        }
        return std::exp(-gamma_ * sum);
    }

    std::vector<std::vector<double>> compute_kernel_matrix(
        const std::vector<std::vector<double>>& data) {

        size_t n = data.size();
        std::vector<std::vector<double>> K(n, std::vector<double>(n));

        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                K[i][j] = rbf_kernel(data[i], data[j]);
            }
        }

        return K;
    }

    double compute_decision_function(const std::vector<double>& x) {
        double result = 0.0;
        for (size_t i = 0; i < training_data_.size(); ++i) {
            if (alphas_[i] > 1e-10) {
                result += alphas_[i] * rbf_kernel(training_data_[i], x);
            }
        }
        return result;
    }
};

// GAN异常检测
class GANDetector : public AnomalyDetectorBase {
public:
    GANDetector(size_t latent_dim = 20, size_t n_epochs = 100, double learning_rate = 0.001)
        : latent_dim_(latent_dim), n_epochs_(n_epochs), learning_rate_(learning_rate) {
        rng_.seed(42);
    }

    void fit(const std::vector<std::vector<double>>& data) override {
        if (data.empty()) return;

        size_t input_dim = data[0].size();
        size_t hidden_dim = 64;

        // 初始化生成器
        generator_W1_ = initialize_weights(latent_dim_, hidden_dim);
        generator_b1_.resize(hidden_dim, 0.0);
        generator_W2_ = initialize_weights(hidden_dim, input_dim);
        generator_b2_.resize(input_dim, 0.0);

        // 初始化判别器
        discriminator_W1_ = initialize_weights(input_dim, hidden_dim);
        discriminator_b1_.resize(hidden_dim, 0.0);
        discriminator_W2_ = initialize_weights(hidden_dim, 1);
        discriminator_b2_.resize(1, 0.0);

        // 训练GAN（简化版）
        for (size_t epoch = 0; epoch < n_epochs_; ++epoch) {
            // 训练判别器
            for (size_t i = 0; i < data.size(); ++i) {
                // 真实样本
                double d_real = discriminate(data[i]);

                // 生成假样本
                auto fake_sample = generate_sample();
                double d_fake = discriminate(fake_sample);

                // 更新判别器（简化的梯度下降）
                update_discriminator(data[i], fake_sample, d_real, d_fake);
            }

            // 训练生成器
            for (size_t i = 0; i < data.size() / 2; ++i) {
                auto fake_sample = generate_sample();
                double d_fake = discriminate(fake_sample);

                // 更新生成器
                update_generator(fake_sample, d_fake);
            }
        }
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        return AnomalyResult();
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "GAN Anomaly Detection";

        if (generator_W1_.empty()) {
            fit(data);
        }

        size_t n_samples = data.size();
        result.scores.resize(n_samples);
        result.is_anomaly.resize(n_samples);

        // 使用判别器分数作为异常分数
        for (size_t i = 0; i < n_samples; ++i) {
            double d_score = discriminate(data[i]);
            // 判别器输出接近0表示假样本（异常）
            result.scores[i] = 1.0 - d_score;
        }

        // 根据contamination确定阈值
        std::vector<double> sorted_scores = result.scores;
        std::sort(sorted_scores.begin(), sorted_scores.end(), std::greater<double>());
        size_t threshold_idx = static_cast<size_t>(contamination_ * n_samples);
        result.threshold = sorted_scores[threshold_idx];

        for (size_t i = 0; i < n_samples; ++i) {
            result.is_anomaly[i] = result.scores[i] > result.threshold;
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    size_t latent_dim_;
    size_t n_epochs_;
    double learning_rate_;
    std::mt19937 rng_;

    // 生成器权重
    std::vector<std::vector<double>> generator_W1_, generator_W2_;
    std::vector<double> generator_b1_, generator_b2_;

    // 判别器权重
    std::vector<std::vector<double>> discriminator_W1_, discriminator_W2_;
    std::vector<double> discriminator_b1_, discriminator_b2_;

    std::vector<std::vector<double>> initialize_weights(size_t rows, size_t cols) {
        std::vector<std::vector<double>> weights(rows, std::vector<double>(cols));
        std::normal_distribution<double> dist(0.0, 0.02);

        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                weights[i][j] = dist(rng_);
            }
        }
        return weights;
    }

    double sigmoid(double x) {
        return 1.0 / (1.0 + std::exp(-x));
    }

    double relu(double x) {
        return std::max(0.0, x);
    }

    std::vector<double> generate_sample() {
        // 生成随机噪声
        std::vector<double> z(latent_dim_);
        std::normal_distribution<double> dist(0.0, 1.0);
        for (size_t i = 0; i < latent_dim_; ++i) {
            z[i] = dist(rng_);
        }

        // 第一层
        std::vector<double> h1(generator_b1_.size());
        for (size_t i = 0; i < h1.size(); ++i) {
            h1[i] = generator_b1_[i];
            for (size_t j = 0; j < latent_dim_; ++j) {
                h1[i] += z[j] * generator_W1_[j][i];
            }
            h1[i] = relu(h1[i]);
        }

        // 第二层
        std::vector<double> output(generator_b2_.size());
        for (size_t i = 0; i < output.size(); ++i) {
            output[i] = generator_b2_[i];
            for (size_t j = 0; j < h1.size(); ++j) {
                output[i] += h1[j] * generator_W2_[j][i];
            }
        }

        return output;
    }

    double discriminate(const std::vector<double>& x) {
        // 第一层
        std::vector<double> h1(discriminator_b1_.size());
        for (size_t i = 0; i < h1.size(); ++i) {
            h1[i] = discriminator_b1_[i];
            for (size_t j = 0; j < x.size(); ++j) {
                h1[i] += x[j] * discriminator_W1_[j][i];
            }
            h1[i] = relu(h1[i]);
        }

        // 第二层
        double output = discriminator_b2_[0];
        for (size_t j = 0; j < h1.size(); ++j) {
            output += h1[j] * discriminator_W2_[j][0];
        }

        return sigmoid(output);
    }

    void update_discriminator(const std::vector<double>& real_sample,
                              const std::vector<double>& fake_sample,
                              double d_real, double d_fake) {
        // 简化的梯度更新
        double grad_real = d_real - 1.0;
        double grad_fake = d_fake;

        // 更新判别器权重（简化版）
        for (size_t i = 0; i < discriminator_W1_.size(); ++i) {
            for (size_t j = 0; j < discriminator_W1_[i].size(); ++j) {
                discriminator_W1_[i][j] -= learning_rate_ *
                    (grad_real * real_sample[i] + grad_fake * fake_sample[i]);
            }
        }
    }

    void update_generator(const std::vector<double>& fake_sample, double d_fake) {
        // 简化的梯度更新
        double grad = 1.0 - d_fake;

        // 更新生成器权重（简化版）
        for (size_t i = 0; i < generator_W2_.size(); ++i) {
            for (size_t j = 0; j < generator_W2_[i].size(); ++j) {
                generator_W2_[i][j] -= learning_rate_ * grad * fake_sample[j];
            }
        }
    }
};

} // namespace anomaly
} // namespace hala
