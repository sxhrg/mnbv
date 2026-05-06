/**
 * HaLa NLP - Transformer Architecture
 *
 * Transformer基础架构实现，支持BERT、GPT、T5等模型
 */

#ifndef HALA_NLP_TRANSFORMER_H
#define HALA_NLP_TRANSFORMER_H

#include <vector>
#include <memory>
#include <string>
#include <unordered_map>

namespace hala {
namespace nlp {

// 激活函数类型
enum class ActivationType {
    RELU,
    GELU,
    SWISH,
    TANH
};

// 位置编码类型
enum class PositionEncodingType {
    SINUSOIDAL,
    LEARNED,
    RELATIVE
};

// Transformer配置
struct TransformerConfig {
    int vocab_size = 30522;
    int hidden_size = 768;
    int num_hidden_layers = 12;
    int num_attention_heads = 12;
    int intermediate_size = 3072;
    int max_position_embeddings = 512;
    float hidden_dropout_prob = 0.1f;
    float attention_probs_dropout_prob = 0.1f;
    ActivationType hidden_act = ActivationType::GELU;
    PositionEncodingType position_encoding = PositionEncodingType::LEARNED;
    float layer_norm_eps = 1e-12f;
    bool use_cache = false;
};

// 注意力掩码
class AttentionMask {
public:
    std::vector<float> data;
    int batch_size;
    int seq_length;

    AttentionMask(int batch, int seq);
    void set_causal_mask();  // 因果掩码（GPT）
    void set_padding_mask(const std::vector<int>& lengths);
};

// 多头注意力层
class MultiHeadAttention {
public:
    MultiHeadAttention(int hidden_size, int num_heads, float dropout);

    std::vector<float> forward(
        const std::vector<float>& query,
        const std::vector<float>& key,
        const std::vector<float>& value,
        const AttentionMask* mask = nullptr
    );

    void load_weights(const std::unordered_map<std::string, std::vector<float>>& weights);

private:
    int hidden_size_;
    int num_heads_;
    int head_dim_;
    float dropout_;

    std::vector<float> query_weight_;
    std::vector<float> key_weight_;
    std::vector<float> value_weight_;
    std::vector<float> output_weight_;

    std::vector<float> scaled_dot_product_attention(
        const std::vector<float>& q,
        const std::vector<float>& k,
        const std::vector<float>& v,
        const AttentionMask* mask
    );
};

// 前馈神经网络
class FeedForward {
public:
    FeedForward(int hidden_size, int intermediate_size, ActivationType act, float dropout);

    std::vector<float> forward(const std::vector<float>& input);
    void load_weights(const std::unordered_map<std::string, std::vector<float>>& weights);

private:
    int hidden_size_;
    int intermediate_size_;
    ActivationType activation_;
    float dropout_;

    std::vector<float> fc1_weight_;
    std::vector<float> fc1_bias_;
    std::vector<float> fc2_weight_;
    std::vector<float> fc2_bias_;

    std::vector<float> apply_activation(const std::vector<float>& x);
};

// Layer Normalization
class LayerNorm {
public:
    LayerNorm(int normalized_shape, float eps = 1e-12f);

    std::vector<float> forward(const std::vector<float>& input);
    void load_weights(const std::vector<float>& gamma, const std::vector<float>& beta);

private:
    int normalized_shape_;
    float eps_;
    std::vector<float> gamma_;
    std::vector<float> beta_;
};

// Transformer编码器层
class TransformerEncoderLayer {
public:
    TransformerEncoderLayer(const TransformerConfig& config);

    std::vector<float> forward(
        const std::vector<float>& hidden_states,
        const AttentionMask* attention_mask = nullptr
    );

    void load_weights(const std::unordered_map<std::string, std::vector<float>>& weights);

private:
    std::unique_ptr<MultiHeadAttention> self_attention_;
    std::unique_ptr<LayerNorm> attention_norm_;
    std::unique_ptr<FeedForward> feed_forward_;
    std::unique_ptr<LayerNorm> output_norm_;
};

// Transformer解码器层
class TransformerDecoderLayer {
public:
    TransformerDecoderLayer(const TransformerConfig& config);

    std::vector<float> forward(
        const std::vector<float>& hidden_states,
        const std::vector<float>& encoder_hidden_states,
        const AttentionMask* self_attention_mask = nullptr,
        const AttentionMask* cross_attention_mask = nullptr
    );

    void load_weights(const std::unordered_map<std::string, std::vector<float>>& weights);

private:
    std::unique_ptr<MultiHeadAttention> self_attention_;
    std::unique_ptr<LayerNorm> self_attention_norm_;
    std::unique_ptr<MultiHeadAttention> cross_attention_;
    std::unique_ptr<LayerNorm> cross_attention_norm_;
    std::unique_ptr<FeedForward> feed_forward_;
    std::unique_ptr<LayerNorm> output_norm_;
};

// 位置编码
class PositionEncoding {
public:
    PositionEncoding(int max_len, int d_model, PositionEncodingType type);

    std::vector<float> forward(int seq_length);
    void load_weights(const std::vector<float>& weights);

private:
    int max_len_;
    int d_model_;
    PositionEncodingType type_;
    std::vector<float> encoding_;

    void init_sinusoidal_encoding();
};

// Embedding层
class Embedding {
public:
    Embedding(int vocab_size, int embedding_dim);

    std::vector<float> forward(const std::vector<int>& input_ids);
    void load_weights(const std::vector<float>& weights);

private:
    int vocab_size_;
    int embedding_dim_;
    std::vector<float> weight_;
};

// Transformer基类
class TransformerBase {
public:
    TransformerBase(const TransformerConfig& config);
    virtual ~TransformerBase() = default;

    virtual std::vector<float> forward(const std::vector<int>& input_ids) = 0;
    virtual void load_pretrained(const std::string& model_path) = 0;

protected:
    TransformerConfig config_;
    std::unique_ptr<Embedding> token_embedding_;
    std::unique_ptr<Embedding> position_embedding_;
    std::unique_ptr<PositionEncoding> position_encoding_;
    std::unique_ptr<LayerNorm> embedding_norm_;
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_TRANSFORMER_H
