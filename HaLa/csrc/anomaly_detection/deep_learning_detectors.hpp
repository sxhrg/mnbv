#pragma once

#include "anomaly_base.hpp"
#include <random>
#include <cmath>

namespace hala {
namespace anomaly {

// Autoencoder异常检测
class AutoencoderDetector : public AnomalyDetectorBase {
public:
    AutoencoderDetector(size_t encoding_dim = 10, size_t n_epochs = 100, double learning_rate = 0.01)
        : encoding_dim_(encoding_dim), n_epochs_(n_epochs), learning_rate_(learning_rate) {
        rng_.seed(42);
    }

    void fit(const std::vector<std::vector<double>>& data) override {
        if (data.empty()) return;

        size_t n_samples = data.size();
        size_t input_dim = data[0].size();

        // 初始化权重
        encoder_weights_ = initialize_weights(input_dim, encoding_dim_);
        encoder_bias_.resize(encoding_dim_, 0.0);
        decoder_weights_ = initialize_weights(encoding_dim_, input_dim);
        decoder_bias_.resize(input_dim, 0.0);

        // 训练
        for (size_t epoch = 0; epoch < n_epochs_; ++epoch) {
            double total_loss = 0.0;

            for (const auto& sample : data) {
                // 前向传播
                auto encoded = encode(sample);
                auto decoded = decode(encoded);

                // 计算重构误差
                double loss = 0.0;
                for (size_t i = 0; i < input_dim; ++i) {
                    double diff = decoded[i] - sample[i];
                    loss += diff * diff;
                }
                total_loss += loss;

                // 反向传播（简化版）
                std::vector<double> output_grad(input_dim);
                for (size_t i = 0; i < input_dim; ++i) {
                    output_grad[i] = 2.0 * (decoded[i] - sample[i]);
                }

                // 更新解码器权重
                for (size_t i = 0; i < encoding_dim_; ++i) {
                    for (size_t j = 0; j < input_dim; ++j) {
                        decoder_weights_[i][j] -= learning_rate_ * output_grad[j] * encoded[i];
                    }
                }

                // 更新编码器权重
                std::vector<double> hidden_grad(encoding_dim_, 0.0);
                for (size_t i = 0; i < encoding_dim_; ++i) {
                    for (size_t j = 0; j < input_dim; ++j) {
                        hidden_grad[i] += output_grad[j] * decoder_weights_[i][j];
                    }
                }

                for (size_t i = 0; i < input_dim; ++i) {
                    for (size_t j = 0; j < encoding_dim_; ++j) {
                        encoder_weights_[i][j] -= learning_rate_ * hidden_grad[j] * sample[i];
                    }
                }
            }
        }
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        return AnomalyResult();
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "Autoencoder";

        if (encoder_weights_.empty()) {
            fit(data);
        }

        size_t n_samples = data.size();
        result.scores.resize(n_samples);
        result.is_anomaly.resize(n_samples);

        // 计算重构误差
        for (size_t i = 0; i < n_samples; ++i) {
            auto encoded = encode(data[i]);
            auto decoded = decode(encoded);

            double reconstruction_error = 0.0;
            for (size_t j = 0; j < data[i].size(); ++j) {
                double diff = decoded[j] - data[i][j];
                reconstruction_error += diff * diff;
            }
            result.scores[i] = std::sqrt(reconstruction_error);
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
    size_t encoding_dim_;
    size_t n_epochs_;
    double learning_rate_;
    std::mt19937 rng_;

    std::vector<std::vector<double>> encoder_weights_;
    std::vector<double> encoder_bias_;
    std::vector<std::vector<double>> decoder_weights_;
    std::vector<double> decoder_bias_;

    std::vector<std::vector<double>> initialize_weights(size_t rows, size_t cols) {
        std::vector<std::vector<double>> weights(rows, std::vector<double>(cols));
        std::normal_distribution<double> dist(0.0, 0.1);

        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                weights[i][j] = dist(rng_);
            }
        }
        return weights;
    }

    std::vector<double> encode(const std::vector<double>& input) {
        std::vector<double> encoded(encoding_dim_, 0.0);

        for (size_t i = 0; i < encoding_dim_; ++i) {
            for (size_t j = 0; j < input.size(); ++j) {
                encoded[i] += input[j] * encoder_weights_[j][i];
            }
            encoded[i] += encoder_bias_[i];
            encoded[i] = std::tanh(encoded[i]); // 激活函数
        }

        return encoded;
    }

    std::vector<double> decode(const std::vector<double>& encoded) {
        std::vector<double> decoded(decoder_weights_[0].size(), 0.0);

        for (size_t i = 0; i < decoded.size(); ++i) {
            for (size_t j = 0; j < encoding_dim_; ++j) {
                decoded[i] += encoded[j] * decoder_weights_[j][i];
            }
            decoded[i] += decoder_bias_[i];
        }

        return decoded;
    }
};

// VAE异常检测
class VAEDetector : public AnomalyDetectorBase {
public:
    VAEDetector(size_t latent_dim = 10, size_t n_epochs = 100, double learning_rate = 0.01)
        : latent_dim_(latent_dim), n_epochs_(n_epochs), learning_rate_(learning_rate) {
        rng_.seed(42);
    }

    void fit(const std::vector<std::vector<double>>& data) override {
        if (data.empty()) return;

        size_t input_dim = data[0].size();

        // 初始化编码器（输出均值和方差）
        encoder_mean_weights_ = initialize_weights(input_dim, latent_dim_);
        encoder_logvar_weights_ = initialize_weights(input_dim, latent_dim_);
        encoder_mean_bias_.resize(latent_dim_, 0.0);
        encoder_logvar_bias_.resize(latent_dim_, 0.0);

        // 初始化解码器
        decoder_weights_ = initialize_weights(latent_dim_, input_dim);
        decoder_bias_.resize(input_dim, 0.0);

        // 训练（简化版）
        for (size_t epoch = 0; epoch < n_epochs_; ++epoch) {
            for (const auto& sample : data) {
                // 编码
                auto [mean, logvar] = encode_vae(sample);

                // 重参数化技巧
                std::vector<double> z(latent_dim_);
                std::normal_distribution<double> dist(0.0, 1.0);
                for (size_t i = 0; i < latent_dim_; ++i) {
                    double epsilon = dist(rng_);
                    z[i] = mean[i] + std::exp(0.5 * logvar[i]) * epsilon;
                }

                // 解码
                auto decoded = decode_vae(z);

                // 计算损失（重构损失 + KL散度）
                double recon_loss = 0.0;
                for (size_t i = 0; i < input_dim; ++i) {
                    double diff = decoded[i] - sample[i];
                    recon_loss += diff * diff;
                }

                double kl_loss = 0.0;
                for (size_t i = 0; i < latent_dim_; ++i) {
                    kl_loss += -0.5 * (1.0 + logvar[i] - mean[i] * mean[i] - std::exp(logvar[i]));
                }

                // 简化的梯度更新
                // 实际应用中需要完整的反向传播
            }
        }
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        return AnomalyResult();
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "VAE";

        if (encoder_mean_weights_.empty()) {
            fit(data);
        }

        size_t n_samples = data.size();
        result.scores.resize(n_samples);
        result.is_anomaly.resize(n_samples);

        // 计算重构误差和KL散度
        for (size_t i = 0; i < n_samples; ++i) {
            auto [mean, logvar] = encode_vae(data[i]);

            // 使用均值进行解码
            auto decoded = decode_vae(mean);

            double reconstruction_error = 0.0;
            for (size_t j = 0; j < data[i].size(); ++j) {
                double diff = decoded[j] - data[i][j];
                reconstruction_error += diff * diff;
            }

            double kl_divergence = 0.0;
            for (size_t j = 0; j < latent_dim_; ++j) {
                kl_divergence += -0.5 * (1.0 + logvar[j] - mean[j] * mean[j] - std::exp(logvar[j]));
            }

            result.scores[i] = reconstruction_error + kl_divergence;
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

    std::vector<std::vector<double>> encoder_mean_weights_;
    std::vector<std::vector<double>> encoder_logvar_weights_;
    std::vector<double> encoder_mean_bias_;
    std::vector<double> encoder_logvar_bias_;
    std::vector<std::vector<double>> decoder_weights_;
    std::vector<double> decoder_bias_;

    std::vector<std::vector<double>> initialize_weights(size_t rows, size_t cols) {
        std::vector<std::vector<double>> weights(rows, std::vector<double>(cols));
        std::normal_distribution<double> dist(0.0, 0.1);

        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                weights[i][j] = dist(rng_);
            }
        }
        return weights;
    }

    std::pair<std::vector<double>, std::vector<double>> encode_vae(
        const std::vector<double>& input) {

        std::vector<double> mean(latent_dim_, 0.0);
        std::vector<double> logvar(latent_dim_, 0.0);

        for (size_t i = 0; i < latent_dim_; ++i) {
            for (size_t j = 0; j < input.size(); ++j) {
                mean[i] += input[j] * encoder_mean_weights_[j][i];
                logvar[i] += input[j] * encoder_logvar_weights_[j][i];
            }
            mean[i] += encoder_mean_bias_[i];
            logvar[i] += encoder_logvar_bias_[i];
        }

        return {mean, logvar};
    }

    std::vector<double> decode_vae(const std::vector<double>& z) {
        std::vector<double> decoded(decoder_weights_[0].size(), 0.0);

        for (size_t i = 0; i < decoded.size(); ++i) {
            for (size_t j = 0; j < latent_dim_; ++j) {
                decoded[i] += z[j] * decoder_weights_[j][i];
            }
            decoded[i] += decoder_bias_[i];
        }

        return decoded;
    }
};

// LSTM异常检测（用于时间序列）
class LSTMDetector : public AnomalyDetectorBase {
public:
    LSTMDetector(size_t hidden_dim = 50, size_t sequence_length = 10, size_t n_epochs = 100)
        : hidden_dim_(hidden_dim), sequence_length_(sequence_length), n_epochs_(n_epochs) {
        rng_.seed(42);
    }

    void fit(const std::vector<std::vector<double>>& data) override {
        if (data.empty()) return;

        size_t input_dim = data[0].size();

        // 初始化LSTM权重（简化版）
        Wf_ = initialize_weights(input_dim + hidden_dim_, hidden_dim_);
        Wi_ = initialize_weights(input_dim + hidden_dim_, hidden_dim_);
        Wc_ = initialize_weights(input_dim + hidden_dim_, hidden_dim_);
        Wo_ = initialize_weights(input_dim + hidden_dim_, hidden_dim_);

        bf_.resize(hidden_dim_, 0.0);
        bi_.resize(hidden_dim_, 0.0);
        bc_.resize(hidden_dim_, 0.0);
        bo_.resize(hidden_dim_, 0.0);

        // 输出层
        Wy_ = initialize_weights(hidden_dim_, input_dim);
        by_.resize(input_dim, 0.0);

        // 训练（简化版，实际需要BPTT）
        for (size_t epoch = 0; epoch < n_epochs_; ++epoch) {
            // 简化的训练过程
        }
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        return AnomalyResult();
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "LSTM";

        if (Wf_.empty()) {
            fit(data);
        }

        size_t n_samples = data.size();
        result.scores.resize(n_samples);
        result.is_anomaly.resize(n_samples);

        // 计算预测误差
        for (size_t i = sequence_length_; i < n_samples; ++i) {
            // 使用前sequence_length_个时间步预测当前时间步
            std::vector<double> h(hidden_dim_, 0.0);
            std::vector<double> c(hidden_dim_, 0.0);

            for (size_t t = i - sequence_length_; t < i; ++t) {
                auto [h_new, c_new] = lstm_step(data[t], h, c);
                h = h_new;
                c = c_new;
            }

            // 预测
            auto predicted = predict(h);

            // 计算预测误差
            double error = 0.0;
            for (size_t j = 0; j < data[i].size(); ++j) {
                double diff = predicted[j] - data[i][j];
                error += diff * diff;
            }
            result.scores[i] = std::sqrt(error);
        }

        // 根据contamination确定阈值
        std::vector<double> valid_scores(result.scores.begin() + sequence_length_,
                                        result.scores.end());
        std::sort(valid_scores.begin(), valid_scores.end(), std::greater<double>());
        size_t threshold_idx = static_cast<size_t>(contamination_ * valid_scores.size());
        result.threshold = valid_scores[threshold_idx];

        for (size_t i = 0; i < n_samples; ++i) {
            result.is_anomaly[i] = result.scores[i] > result.threshold;
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    size_t hidden_dim_;
    size_t sequence_length_;
    size_t n_epochs_;
    std::mt19937 rng_;

    std::vector<std::vector<double>> Wf_, Wi_, Wc_, Wo_, Wy_;
    std::vector<double> bf_, bi_, bc_, bo_, by_;

    std::vector<std::vector<double>> initialize_weights(size_t rows, size_t cols) {
        std::vector<std::vector<double>> weights(rows, std::vector<double>(cols));
        std::normal_distribution<double> dist(0.0, 0.1);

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

    std::pair<std::vector<double>, std::vector<double>> lstm_step(
        const std::vector<double>& x,
        const std::vector<double>& h_prev,
        const std::vector<double>& c_prev) {

        // 拼接输入和隐藏状态
        std::vector<double> concat;
        concat.insert(concat.end(), x.begin(), x.end());
        concat.insert(concat.end(), h_prev.begin(), h_prev.end());

        // 遗忘门
        std::vector<double> f(hidden_dim_);
        for (size_t i = 0; i < hidden_dim_; ++i) {
            f[i] = bf_[i];
            for (size_t j = 0; j < concat.size(); ++j) {
                f[i] += concat[j] * Wf_[j][i];
            }
            f[i] = sigmoid(f[i]);
        }

        // 输入门
        std::vector<double> input_gate(hidden_dim_);
        for (size_t i = 0; i < hidden_dim_; ++i) {
            input_gate[i] = bi_[i];
            for (size_t j = 0; j < concat.size(); ++j) {
                input_gate[i] += concat[j] * Wi_[j][i];
            }
            input_gate[i] = sigmoid(input_gate[i]);
        }

        // 候选细胞状态
        std::vector<double> c_tilde(hidden_dim_);
        for (size_t i = 0; i < hidden_dim_; ++i) {
            c_tilde[i] = bc_[i];
            for (size_t j = 0; j < concat.size(); ++j) {
                c_tilde[i] += concat[j] * Wc_[j][i];
            }
            c_tilde[i] = std::tanh(c_tilde[i]);
        }

        // 更新细胞状态
        std::vector<double> c(hidden_dim_);
        for (size_t i = 0; i < hidden_dim_; ++i) {
            c[i] = f[i] * c_prev[i] + input_gate[i] * c_tilde[i];
        }

        // 输出门
        std::vector<double> o(hidden_dim_);
        for (size_t i = 0; i < hidden_dim_; ++i) {
            o[i] = bo_[i];
            for (size_t j = 0; j < concat.size(); ++j) {
                o[i] += concat[j] * Wo_[j][i];
            }
            o[i] = sigmoid(o[i]);
        }

        // 隐藏状态
        std::vector<double> h(hidden_dim_);
        for (size_t i = 0; i < hidden_dim_; ++i) {
            h[i] = o[i] * std::tanh(c[i]);
        }

        return {h, c};
    }

    std::vector<double> predict(const std::vector<double>& h) {
        std::vector<double> output(Wy_[0].size(), 0.0);

        for (size_t i = 0; i < output.size(); ++i) {
            output[i] = by_[i];
            for (size_t j = 0; j < hidden_dim_; ++j) {
                output[i] += h[j] * Wy_[j][i];
            }
        }

        return output;
    }
};

// Transformer异常检测
class TransformerDetector : public AnomalyDetectorBase {
public:
    TransformerDetector(size_t d_model = 64, size_t n_heads = 4, size_t sequence_length = 10)
        : d_model_(d_model), n_heads_(n_heads), sequence_length_(sequence_length) {
        rng_.seed(42);
    }

    void fit(const std::vector<std::vector<double>>& data) override {
        if (data.empty()) return;

        size_t input_dim = data[0].size();

        // 初始化权重（简化版）
        Wq_ = initialize_weights(d_model_, d_model_);
        Wk_ = initialize_weights(d_model_, d_model_);
        Wv_ = initialize_weights(d_model_, d_model_);
        Wo_ = initialize_weights(d_model_, d_model_);

        // 前馈网络
        W1_ = initialize_weights(d_model_, d_model_ * 4);
        W2_ = initialize_weights(d_model_ * 4, d_model_);

        // 输入/输出投影
        input_projection_ = initialize_weights(input_dim, d_model_);
        output_projection_ = initialize_weights(d_model_, input_dim);
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        return AnomalyResult();
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "Transformer";

        if (Wq_.empty()) {
            fit(data);
        }

        size_t n_samples = data.size();
        result.scores.resize(n_samples);
        result.is_anomaly.resize(n_samples);

        // 计算注意力分数作为异常分数
        for (size_t i = sequence_length_; i < n_samples; ++i) {
            // 提取序列
            std::vector<std::vector<double>> sequence;
            for (size_t t = i - sequence_length_; t <= i; ++t) {
                sequence.push_back(data[t]);
            }

            // 计算自注意力
            double attention_score = compute_attention_anomaly(sequence);
            result.scores[i] = attention_score;
        }

        // 根据contamination确定阈值
        std::vector<double> valid_scores(result.scores.begin() + sequence_length_,
                                        result.scores.end());
        std::sort(valid_scores.begin(), valid_scores.end(), std::greater<double>());
        size_t threshold_idx = static_cast<size_t>(contamination_ * valid_scores.size());
        result.threshold = valid_scores[threshold_idx];

        for (size_t i = 0; i < n_samples; ++i) {
            result.is_anomaly[i] = result.scores[i] > result.threshold;
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    size_t d_model_;
    size_t n_heads_;
    size_t sequence_length_;
    std::mt19937 rng_;

    std::vector<std::vector<double>> Wq_, Wk_, Wv_, Wo_;
    std::vector<std::vector<double>> W1_, W2_;
    std::vector<std::vector<double>> input_projection_, output_projection_;

    std::vector<std::vector<double>> initialize_weights(size_t rows, size_t cols) {
        std::vector<std::vector<double>> weights(rows, std::vector<double>(cols));
        std::normal_distribution<double> dist(0.0, 0.1);

        for (size_t i = 0; i < rows; ++i) {
            for (size_t j = 0; j < cols; ++j) {
                weights[i][j] = dist(rng_);
            }
        }
        return weights;
    }

    double compute_attention_anomaly(const std::vector<std::vector<double>>& sequence) {
        // 简化版：计算序列最后一个元素的注意力异常分数
        size_t seq_len = sequence.size();
        if (seq_len == 0) return 0.0;

        // 投影到d_model维度
        std::vector<std::vector<double>> projected(seq_len, std::vector<double>(d_model_, 0.0));
        for (size_t i = 0; i < seq_len; ++i) {
            for (size_t j = 0; j < d_model_; ++j) {
                for (size_t k = 0; k < sequence[i].size(); ++k) {
                    projected[i][j] += sequence[i][k] * input_projection_[k][j];
                }
            }
        }

        // 计算注意力权重（简化版）
        std::vector<double> attention_weights(seq_len, 0.0);
        double sum_weights = 0.0;

        for (size_t i = 0; i < seq_len; ++i) {
            double score = 0.0;
            for (size_t j = 0; j < d_model_; ++j) {
                score += projected[seq_len - 1][j] * projected[i][j];
            }
            attention_weights[i] = std::exp(score / std::sqrt(d_model_));
            sum_weights += attention_weights[i];
        }

        // 归一化
        for (size_t i = 0; i < seq_len; ++i) {
            attention_weights[i] /= sum_weights;
        }

        // 计算注意力分布的熵作为异常分数
        double entropy = 0.0;
        for (double w : attention_weights) {
            if (w > 1e-10) {
                entropy -= w * std::log(w);
            }
        }

        // 低熵表示异常（注意力集中在少数位置）
        return -entropy;
    }
};

} // namespace anomaly
} // namespace hala
