/**
 * HaLa NLP - GPT Implementation
 *
 * GPT (Generative Pre-trained Transformer)
 * 自回归语言模型，用于文本生成
 */

#ifndef HALA_NLP_GPT_H
#define HALA_NLP_GPT_H

#include "transformer.h"
#include <vector>
#include <string>
#include <memory>

namespace hala {
namespace nlp {

// GPT配置
struct GPTConfig : public TransformerConfig {
    bool use_cache = true;  // 使用KV缓存加速生成

    GPTConfig() {
        vocab_size = 50257;
        hidden_size = 768;
        num_hidden_layers = 12;
        num_attention_heads = 12;
        intermediate_size = 3072;
        max_position_embeddings = 1024;
        hidden_act = ActivationType::GELU;
        position_encoding = PositionEncodingType::LEARNED;
    }
};

// GPT输出
struct GPTOutput {
    std::vector<float> logits;  // [batch, seq_len, vocab_size]
    std::vector<std::vector<float>> hidden_states;
    std::vector<std::vector<float>> attentions;
};

// KV缓存（用于加速生成）
struct KVCache {
    std::vector<std::vector<float>> key_cache;
    std::vector<std::vector<float>> value_cache;
    int current_length = 0;

    void clear();
    void update(const std::vector<float>& key, const std::vector<float>& value);
};

// GPT模型
class GPTModel : public TransformerBase {
public:
    explicit GPTModel(const GPTConfig& config);

    // 前向传播
    GPTOutput forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& attention_mask = {},
        bool output_hidden_states = false,
        bool output_attentions = false,
        KVCache* past_key_values = nullptr
    );

    std::vector<float> forward(const std::vector<int>& input_ids) override;

    // 加载预训练模型
    void load_pretrained(const std::string& model_path) override;

    // 文本生成
    std::vector<int> generate(
        const std::vector<int>& input_ids,
        int max_length = 50,
        float temperature = 1.0f,
        int top_k = 50,
        float top_p = 0.9f,
        float repetition_penalty = 1.0f
    );

private:
    GPTConfig gpt_config_;
    std::vector<std::unique_ptr<TransformerDecoderLayer>> decoder_layers_;
    std::vector<float> lm_head_weight_;

    int sample_token(const std::vector<float>& logits, float temperature, int top_k, float top_p);
    void apply_repetition_penalty(std::vector<float>& logits, const std::vector<int>& generated, float penalty);
};

// GPT-2模型
class GPT2Model : public GPTModel {
public:
    explicit GPT2Model(const GPTConfig& config);

    void load_pretrained(const std::string& model_path) override;
};

// GPT用于文本生成
class GPTForTextGeneration {
public:
    explicit GPTForTextGeneration(const GPTConfig& config);

    // 生成文本
    std::string generate_text(
        const std::string& prompt,
        int max_length = 100,
        float temperature = 1.0f,
        int num_return_sequences = 1
    );

    // Beam搜索生成
    std::vector<std::string> beam_search(
        const std::string& prompt,
        int max_length = 100,
        int num_beams = 5,
        float length_penalty = 1.0f
    );

    void load_pretrained(const std::string& model_path);

private:
    std::unique_ptr<GPTModel> gpt_;
    // Tokenizer会在实际实现中添加
};

// GPT用于对话
class GPTForDialogue {
public:
    explicit GPTForDialogue(const GPTConfig& config);

    struct DialogueTurn {
        std::string speaker;
        std::string text;
    };

    std::string generate_response(
        const std::vector<DialogueTurn>& history,
        int max_length = 50
    );

    void load_pretrained(const std::string& model_path);

private:
    std::unique_ptr<GPTModel> gpt_;
    std::string format_dialogue_context(const std::vector<DialogueTurn>& history);
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_GPT_H
