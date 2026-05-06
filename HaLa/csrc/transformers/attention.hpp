#ifndef HALA_TRANSFORMERS_ATTENTION_HPP
#define HALA_TRANSFORMERS_ATTENTION_HPP

#include <vector>
#include <memory>
#include <cmath>
#include <algorithm>
#include <stdexcept>

namespace hala {
namespace transformers {

// 基础注意力机制
class Attention {
public:
    virtual ~Attention() = default;

    // 计算注意力: Q, K, V -> output
    virtual std::vector<std::vector<double>> forward(
        const std::vector<std::vector<double>>& query,
        const std::vector<std::vector<double>>& key,
        const std::vector<std::vector<double>>& value,
        const std::vector<std::vector<bool>>* mask = nullptr
    ) = 0;

    // 反向传播
    virtual void backward(
        const std::vector<std::vector<double>>& grad_output,
        std::vector<std::vector<double>>& grad_query,
        std::vector<std::vector<double>>& grad_key,
        std::vector<std::vector<double>>& grad_value
    ) = 0;
};

// 标准缩放点积注意力
class ScaledDotProductAttention : public Attention {
private:
    double scale_;
    std::vector<std::vector<double>> attention_weights_;
    std::vector<std::vector<double>> cached_query_;
    std::vector<std::vector<double>> cached_key_;
    std::vector<std::vector<double>> cached_value_;

public:
    explicit ScaledDotProductAttention(int d_k)
        : scale_(1.0 / std::sqrt(static_cast<double>(d_k))) {}

    std::vector<std::vector<double>> forward(
        const std::vector<std::vector<double>>& query,
        const std::vector<std::vector<double>>& key,
        const std::vector<std::vector<double>>& value,
        const std::vector<std::vector<bool>>* mask = nullptr
    ) override {
        cached_query_ = query;
        cached_key_ = key;
        cached_value_ = value;

        size_t seq_len_q = query.size();
        size_t seq_len_k = key.size();
        size_t d_v = value[0].size();

        // 计算 Q * K^T
        attention_weights_.resize(seq_len_q, std::vector<double>(seq_len_k, 0.0));
        for (size_t i = 0; i < seq_len_q; ++i) {
            for (size_t j = 0; j < seq_len_k; ++j) {
                double score = 0.0;
                for (size_t k = 0; k < query[i].size(); ++k) {
                    score += query[i][k] * key[j][k];
                }
                attention_weights_[i][j] = score * scale_;
            }
        }

        // 应用mask
        if (mask) {
            for (size_t i = 0; i < seq_len_q; ++i) {
                for (size_t j = 0; j < seq_len_k; ++j) {
                    if (!(*mask)[i][j]) {
                        attention_weights_[i][j] = -1e9;
                    }
                }
            }
        }

        // Softmax
        for (size_t i = 0; i < seq_len_q; ++i) {
            double max_val = *std::max_element(
                attention_weights_[i].begin(),
                attention_weights_[i].end()
            );
            double sum = 0.0;
            for (size_t j = 0; j < seq_len_k; ++j) {
                attention_weights_[i][j] = std::exp(attention_weights_[i][j] - max_val);
                sum += attention_weights_[i][j];
            }
            for (size_t j = 0; j < seq_len_k; ++j) {
                attention_weights_[i][j] /= sum;
            }
        }

        // 计算输出: attention_weights * V
        std::vector<std::vector<double>> output(seq_len_q, std::vector<double>(d_v, 0.0));
        for (size_t i = 0; i < seq_len_q; ++i) {
            for (size_t j = 0; j < d_v; ++j) {
                for (size_t k = 0; k < seq_len_k; ++k) {
                    output[i][j] += attention_weights_[i][k] * value[k][j];
                }
            }
        }

        return output;
    }

    void backward(
        const std::vector<std::vector<double>>& grad_output,
        std::vector<std::vector<double>>& grad_query,
        std::vector<std::vector<double>>& grad_key,
        std::vector<std::vector<double>>& grad_value
    ) override {
        size_t seq_len_q = grad_output.size();
        size_t seq_len_k = cached_key_.size();
        size_t d_k = cached_key_[0].size();
        size_t d_v = cached_value_[0].size();

        grad_query.resize(seq_len_q, std::vector<double>(d_k, 0.0));
        grad_key.resize(seq_len_k, std::vector<double>(d_k, 0.0));
        grad_value.resize(seq_len_k, std::vector<double>(d_v, 0.0));

        // grad_value = attention_weights^T * grad_output
        for (size_t i = 0; i < seq_len_k; ++i) {
            for (size_t j = 0; j < d_v; ++j) {
                for (size_t k = 0; k < seq_len_q; ++k) {
                    grad_value[i][j] += attention_weights_[k][i] * grad_output[k][j];
                }
            }
        }

        // grad_attention_weights = grad_output * V^T
        std::vector<std::vector<double>> grad_attn(seq_len_q, std::vector<double>(seq_len_k, 0.0));
        for (size_t i = 0; i < seq_len_q; ++i) {
            for (size_t j = 0; j < seq_len_k; ++j) {
                for (size_t k = 0; k < d_v; ++k) {
                    grad_attn[i][j] += grad_output[i][k] * cached_value_[j][k];
                }
            }
        }

        // Softmax backward
        for (size_t i = 0; i < seq_len_q; ++i) {
            double sum = 0.0;
            for (size_t j = 0; j < seq_len_k; ++j) {
                sum += grad_attn[i][j] * attention_weights_[i][j];
            }
            for (size_t j = 0; j < seq_len_k; ++j) {
                grad_attn[i][j] = attention_weights_[i][j] * (grad_attn[i][j] - sum);
            }
        }

        // grad_query = grad_attn * K * scale
        for (size_t i = 0; i < seq_len_q; ++i) {
            for (size_t j = 0; j < d_k; ++j) {
                for (size_t k = 0; k < seq_len_k; ++k) {
                    grad_query[i][j] += grad_attn[i][k] * cached_key_[k][j] * scale_;
                }
            }
        }

        // grad_key = grad_attn^T * Q * scale
        for (size_t i = 0; i < seq_len_k; ++i) {
            for (size_t j = 0; j < d_k; ++j) {
                for (size_t k = 0; k < seq_len_q; ++k) {
                    grad_key[i][j] += grad_attn[k][i] * cached_query_[k][j] * scale_;
                }
            }
        }
    }

    const std::vector<std::vector<double>>& get_attention_weights() const {
        return attention_weights_;
    }
};

// 多头注意力
class MultiHeadAttention {
private:
    int num_heads_;
    int d_model_;
    int d_k_;
    int d_v_;

    std::vector<std::vector<std::vector<double>>> W_q_;  // [num_heads, d_model, d_k]
    std::vector<std::vector<std::vector<double>>> W_k_;
    std::vector<std::vector<std::vector<double>>> W_v_;
    std::vector<std::vector<double>> W_o_;  // [d_model, d_model]

    std::vector<std::unique_ptr<ScaledDotProductAttention>> attentions_;

public:
    MultiHeadAttention(int num_heads, int d_model)
        : num_heads_(num_heads), d_model_(d_model),
          d_k_(d_model / num_heads), d_v_(d_model / num_heads) {

        if (d_model % num_heads != 0) {
            throw std::invalid_argument("d_model must be divisible by num_heads");
        }

        // 初始化权重
        W_q_.resize(num_heads_);
        W_k_.resize(num_heads_);
        W_v_.resize(num_heads_);

        for (int h = 0; h < num_heads_; ++h) {
            W_q_[h].resize(d_model_, std::vector<double>(d_k_));
            W_k_[h].resize(d_model_, std::vector<double>(d_k_));
            W_v_[h].resize(d_model_, std::vector<double>(d_v_));

            // Xavier初始化
            double limit = std::sqrt(6.0 / (d_model_ + d_k_));
            for (int i = 0; i < d_model_; ++i) {
                for (int j = 0; j < d_k_; ++j) {
                    W_q_[h][i][j] = ((double)rand() / RAND_MAX * 2 - 1) * limit;
                    W_k_[h][i][j] = ((double)rand() / RAND_MAX * 2 - 1) * limit;
                    W_v_[h][i][j] = ((double)rand() / RAND_MAX * 2 - 1) * limit;
                }
            }

            attentions_.push_back(std::make_unique<ScaledDotProductAttention>(d_k_));
        }

        W_o_.resize(d_model_, std::vector<double>(d_model_));
        double limit_o = std::sqrt(6.0 / (2 * d_model_));
        for (int i = 0; i < d_model_; ++i) {
            for (int j = 0; j < d_model_; ++j) {
                W_o_[i][j] = ((double)rand() / RAND_MAX * 2 - 1) * limit_o;
            }
        }
    }

    std::vector<std::vector<double>> forward(
        const std::vector<std::vector<double>>& query,
        const std::vector<std::vector<double>>& key,
        const std::vector<std::vector<double>>& value,
        const std::vector<std::vector<bool>>* mask = nullptr
    ) {
        size_t seq_len = query.size();
        std::vector<std::vector<double>> concat_output(seq_len, std::vector<double>(d_model_, 0.0));

        // 对每个头进行注意力计算
        for (int h = 0; h < num_heads_; ++h) {
            // 线性投影
            auto Q_h = project(query, W_q_[h]);
            auto K_h = project(key, W_k_[h]);
            auto V_h = project(value, W_v_[h]);

            // 注意力
            auto head_output = attentions_[h]->forward(Q_h, K_h, V_h, mask);

            // 拼接
            for (size_t i = 0; i < seq_len; ++i) {
                for (int j = 0; j < d_v_; ++j) {
                    concat_output[i][h * d_v_ + j] = head_output[i][j];
                }
            }
        }

        // 输出投影
        return project(concat_output, W_o_);
    }

private:
    std::vector<std::vector<double>> project(
        const std::vector<std::vector<double>>& input,
        const std::vector<std::vector<double>>& weight
    ) {
        size_t seq_len = input.size();
        size_t out_dim = weight[0].size();

        std::vector<std::vector<double>> output(seq_len, std::vector<double>(out_dim, 0.0));
        for (size_t i = 0; i < seq_len; ++i) {
            for (size_t j = 0; j < out_dim; ++j) {
                for (size_t k = 0; k < input[i].size(); ++k) {
                    output[i][j] += input[i][k] * weight[k][j];
                }
            }
        }
        return output;
    }
};

} // namespace transformers
} // namespace hala

#endif // HALA_TRANSFORMERS_ATTENTION_HPP
