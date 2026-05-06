#ifndef HALA_TRANSFORMERS_TRANSFORMER_HPP
#define HALA_TRANSFORMERS_TRANSFORMER_HPP

#include "attention.hpp"
#include <vector>
#include <memory>
#include <cmath>

namespace hala {
namespace transformers {

// 前馈神经网络
class FeedForward {
private:
    int d_model_;
    int d_ff_;
    std::vector<std::vector<double>> W1_;
    std::vector<double> b1_;
    std::vector<std::vector<double>> W2_;
    std::vector<double> b2_;
    std::vector<std::vector<double>> cached_input_;
    std::vector<std::vector<double>> cached_hidden_;

public:
    FeedForward(int d_model, int d_ff)
        : d_model_(d_model), d_ff_(d_ff) {

        W1_.resize(d_model_, std::vector<double>(d_ff_));
        b1_.resize(d_ff_, 0.0);
        W2_.resize(d_ff_, std::vector<double>(d_model_));
        b2_.resize(d_model_, 0.0);

        // Xavier初始化
        double limit1 = std::sqrt(6.0 / (d_model_ + d_ff_));
        for (int i = 0; i < d_model_; ++i) {
            for (int j = 0; j < d_ff_; ++j) {
                W1_[i][j] = ((double)rand() / RAND_MAX * 2 - 1) * limit1;
            }
        }

        double limit2 = std::sqrt(6.0 / (d_ff_ + d_model_));
        for (int i = 0; i < d_ff_; ++i) {
            for (int j = 0; j < d_model_; ++j) {
                W2_[i][j] = ((double)rand() / RAND_MAX * 2 - 1) * limit2;
            }
        }
    }

    std::vector<std::vector<double>> forward(const std::vector<std::vector<double>>& input) {
        cached_input_ = input;
        size_t seq_len = input.size();

        // 第一层: input * W1 + b1
        cached_hidden_.resize(seq_len, std::vector<double>(d_ff_));
        for (size_t i = 0; i < seq_len; ++i) {
            for (int j = 0; j < d_ff_; ++j) {
                double sum = b1_[j];
                for (int k = 0; k < d_model_; ++k) {
                    sum += input[i][k] * W1_[k][j];
                }
                // ReLU激活
                cached_hidden_[i][j] = std::max(0.0, sum);
            }
        }

        // 第二层: hidden * W2 + b2
        std::vector<std::vector<double>> output(seq_len, std::vector<double>(d_model_));
        for (size_t i = 0; i < seq_len; ++i) {
            for (int j = 0; j < d_model_; ++j) {
                double sum = b2_[j];
                for (int k = 0; k < d_ff_; ++k) {
                    sum += cached_hidden_[i][k] * W2_[k][j];
                }
                output[i][j] = sum;
            }
        }

        return output;
    }
};

// Layer Normalization
class LayerNorm {
private:
    int d_model_;
    std::vector<double> gamma_;
    std::vector<double> beta_;
    double eps_;

public:
    LayerNorm(int d_model, double eps = 1e-6)
        : d_model_(d_model), eps_(eps) {
        gamma_.resize(d_model_, 1.0);
        beta_.resize(d_model_, 0.0);
    }

    std::vector<std::vector<double>> forward(const std::vector<std::vector<double>>& input) {
        size_t seq_len = input.size();
        std::vector<std::vector<double>> output(seq_len, std::vector<double>(d_model_));

        for (size_t i = 0; i < seq_len; ++i) {
            // 计算均值
            double mean = 0.0;
            for (int j = 0; j < d_model_; ++j) {
                mean += input[i][j];
            }
            mean /= d_model_;

            // 计算方差
            double var = 0.0;
            for (int j = 0; j < d_model_; ++j) {
                double diff = input[i][j] - mean;
                var += diff * diff;
            }
            var /= d_model_;

            // 归一化
            double std = std::sqrt(var + eps_);
            for (int j = 0; j < d_model_; ++j) {
                output[i][j] = gamma_[j] * (input[i][j] - mean) / std + beta_[j];
            }
        }

        return output;
    }
};

// Transformer编码器层
class TransformerEncoderLayer {
private:
    std::unique_ptr<MultiHeadAttention> self_attention_;
    std::unique_ptr<FeedForward> feed_forward_;
    std::unique_ptr<LayerNorm> norm1_;
    std::unique_ptr<LayerNorm> norm2_;
    double dropout_rate_;

public:
    TransformerEncoderLayer(int num_heads, int d_model, int d_ff, double dropout = 0.1)
        : dropout_rate_(dropout) {
        self_attention_ = std::make_unique<MultiHeadAttention>(num_heads, d_model);
        feed_forward_ = std::make_unique<FeedForward>(d_model, d_ff);
        norm1_ = std::make_unique<LayerNorm>(d_model);
        norm2_ = std::make_unique<LayerNorm>(d_model);
    }

    std::vector<std::vector<double>> forward(
        const std::vector<std::vector<double>>& input,
        const std::vector<std::vector<bool>>* mask = nullptr
    ) {
        // Self-attention + 残差连接 + LayerNorm
        auto attn_output = self_attention_->forward(input, input, input, mask);
        auto residual1 = add_residual(input, attn_output);
        auto norm1_output = norm1_->forward(residual1);

        // Feed-forward + 残差连接 + LayerNorm
        auto ff_output = feed_forward_->forward(norm1_output);
        auto residual2 = add_residual(norm1_output, ff_output);
        auto output = norm2_->forward(residual2);

        return output;
    }

private:
    std::vector<std::vector<double>> add_residual(
        const std::vector<std::vector<double>>& x,
        const std::vector<std::vector<double>>& residual
    ) {
        std::vector<std::vector<double>> output = x;
        for (size_t i = 0; i < x.size(); ++i) {
            for (size_t j = 0; j < x[i].size(); ++j) {
                output[i][j] += residual[i][j];
            }
        }
        return output;
    }
};

// Transformer解码器层
class TransformerDecoderLayer {
private:
    std::unique_ptr<MultiHeadAttention> self_attention_;
    std::unique_ptr<MultiHeadAttention> cross_attention_;
    std::unique_ptr<FeedForward> feed_forward_;
    std::unique_ptr<LayerNorm> norm1_;
    std::unique_ptr<LayerNorm> norm2_;
    std::unique_ptr<LayerNorm> norm3_;

public:
    TransformerDecoderLayer(int num_heads, int d_model, int d_ff)
        : self_attention_(std::make_unique<MultiHeadAttention>(num_heads, d_model)),
          cross_attention_(std::make_unique<MultiHeadAttention>(num_heads, d_model)),
          feed_forward_(std::make_unique<FeedForward>(d_model, d_ff)),
          norm1_(std::make_unique<LayerNorm>(d_model)),
          norm2_(std::make_unique<LayerNorm>(d_model)),
          norm3_(std::make_unique<LayerNorm>(d_model)) {}

    std::vector<std::vector<double>> forward(
        const std::vector<std::vector<double>>& input,
        const std::vector<std::vector<double>>& encoder_output,
        const std::vector<std::vector<bool>>* self_mask = nullptr,
        const std::vector<std::vector<bool>>* cross_mask = nullptr
    ) {
        // Masked self-attention
        auto self_attn_output = self_attention_->forward(input, input, input, self_mask);
        auto residual1 = add_residual(input, self_attn_output);
        auto norm1_output = norm1_->forward(residual1);

        // Cross-attention
        auto cross_attn_output = cross_attention_->forward(
            norm1_output, encoder_output, encoder_output, cross_mask
        );
        auto residual2 = add_residual(norm1_output, cross_attn_output);
        auto norm2_output = norm2_->forward(residual2);

        // Feed-forward
        auto ff_output = feed_forward_->forward(norm2_output);
        auto residual3 = add_residual(norm2_output, ff_output);
        auto output = norm3_->forward(residual3);

        return output;
    }

private:
    std::vector<std::vector<double>> add_residual(
        const std::vector<std::vector<double>>& x,
        const std::vector<std::vector<double>>& residual
    ) {
        std::vector<std::vector<double>> output = x;
        for (size_t i = 0; i < x.size(); ++i) {
            for (size_t j = 0; j < x[i].size(); ++j) {
                output[i][j] += residual[i][j];
            }
        }
        return output;
    }
};

// 完整的Transformer模型
class Transformer {
private:
    int num_encoder_layers_;
    int num_decoder_layers_;
    std::vector<std::unique_ptr<TransformerEncoderLayer>> encoder_layers_;
    std::vector<std::unique_ptr<TransformerDecoderLayer>> decoder_layers_;

public:
    Transformer(int num_encoder_layers, int num_decoder_layers,
                int num_heads, int d_model, int d_ff)
        : num_encoder_layers_(num_encoder_layers),
          num_decoder_layers_(num_decoder_layers) {

        for (int i = 0; i < num_encoder_layers_; ++i) {
            encoder_layers_.push_back(
                std::make_unique<TransformerEncoderLayer>(num_heads, d_model, d_ff)
            );
        }

        for (int i = 0; i < num_decoder_layers_; ++i) {
            decoder_layers_.push_back(
                std::make_unique<TransformerDecoderLayer>(num_heads, d_model, d_ff)
            );
        }
    }

    std::vector<std::vector<double>> encode(
        const std::vector<std::vector<double>>& input,
        const std::vector<std::vector<bool>>* mask = nullptr
    ) {
        auto output = input;
        for (auto& layer : encoder_layers_) {
            output = layer->forward(output, mask);
        }
        return output;
    }

    std::vector<std::vector<double>> decode(
        const std::vector<std::vector<double>>& input,
        const std::vector<std::vector<double>>& encoder_output,
        const std::vector<std::vector<bool>>* self_mask = nullptr,
        const std::vector<std::vector<bool>>* cross_mask = nullptr
    ) {
        auto output = input;
        for (auto& layer : decoder_layers_) {
            output = layer->forward(output, encoder_output, self_mask, cross_mask);
        }
        return output;
    }

    std::vector<std::vector<double>> forward(
        const std::vector<std::vector<double>>& src,
        const std::vector<std::vector<double>>& tgt,
        const std::vector<std::vector<bool>>* src_mask = nullptr,
        const std::vector<std::vector<bool>>* tgt_mask = nullptr
    ) {
        auto encoder_output = encode(src, src_mask);
        return decode(tgt, encoder_output, tgt_mask, src_mask);
    }
};

// BERT风格的Encoder-only模型
class BERTModel {
private:
    std::vector<std::unique_ptr<TransformerEncoderLayer>> layers_;
    int d_model_;

public:
    BERTModel(int num_layers, int num_heads, int d_model, int d_ff)
        : d_model_(d_model) {
        for (int i = 0; i < num_layers; ++i) {
            layers_.push_back(
                std::make_unique<TransformerEncoderLayer>(num_heads, d_model, d_ff)
            );
        }
    }

    std::vector<std::vector<double>> forward(
        const std::vector<std::vector<double>>& input,
        const std::vector<std::vector<bool>>* mask = nullptr
    ) {
        auto output = input;
        for (auto& layer : layers_) {
            output = layer->forward(output, mask);
        }
        return output;
    }
};

// GPT风格的Decoder-only模型
class GPTModel {
private:
    std::vector<std::unique_ptr<TransformerEncoderLayer>> layers_;
    int d_model_;

public:
    GPTModel(int num_layers, int num_heads, int d_model, int d_ff)
        : d_model_(d_model) {
        for (int i = 0; i < num_layers; ++i) {
            layers_.push_back(
                std::make_unique<TransformerEncoderLayer>(num_heads, d_model, d_ff)
            );
        }
    }

    std::vector<std::vector<double>> forward(
        const std::vector<std::vector<double>>& input
    ) {
        // 创建因果mask
        size_t seq_len = input.size();
        std::vector<std::vector<bool>> causal_mask(seq_len, std::vector<bool>(seq_len, false));
        for (size_t i = 0; i < seq_len; ++i) {
            for (size_t j = 0; j <= i; ++j) {
                causal_mask[i][j] = true;
            }
        }

        auto output = input;
        for (auto& layer : layers_) {
            output = layer->forward(output, &causal_mask);
        }
        return output;
    }
};

} // namespace transformers
} // namespace hala

#endif // HALA_TRANSFORMERS_TRANSFORMER_HPP
