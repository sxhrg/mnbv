#pragma once

#include "nlg_core.h"
#include <memory>
#include <vector>
#include <string>

namespace hala {
namespace nlg {

// GPT模型配置
struct GPTConfig {
    int vocab_size = 50257;
    int n_positions = 1024;
    int n_ctx = 1024;
    int n_embd = 768;
    int n_layer = 12;
    int n_head = 12;
    float dropout = 0.1f;
    bool use_cache = true;
};

// GPT生成器
class GPTGenerator : public BaseGenerator {
private:
    GPTConfig config_;
    std::shared_ptr<Vocabulary> vocab_;
    DecodingStrategy strategy_;

    // 模型权重
    std::vector<std::vector<float>> wte_;  // token embeddings
    std::vector<std::vector<float>> wpe_;  // position embeddings

public:
    GPTGenerator(const GPTConfig& config = GPTConfig());

    GenerationResult generate(
        const std::string& input,
        const GenerationConfig& config = GenerationConfig()
    ) override;

    std::vector<GenerationResult> batch_generate(
        const std::vector<std::string>& inputs,
        const GenerationConfig& config = GenerationConfig()
    ) override;

    void set_decoding_strategy(DecodingStrategy strategy) override;
    void load_model(const std::string& model_path) override;

    // GPT特定方法
    std::vector<float> forward(const std::vector<int>& input_ids);
    std::string complete_text(const std::string& prompt, int max_tokens = 100);
    std::vector<std::string> generate_variants(const std::string& prompt, int n = 3);
};

// T5配置
struct T5Config {
    int vocab_size = 32128;
    int d_model = 512;
    int d_kv = 64;
    int d_ff = 2048;
    int num_layers = 6;
    int num_heads = 8;
    float dropout_rate = 0.1f;
    bool use_cache = true;
};

// T5生成器
class T5Generator : public BaseGenerator {
private:
    T5Config config_;
    std::shared_ptr<Vocabulary> vocab_;

public:
    T5Generator(const T5Config& config = T5Config());

    GenerationResult generate(
        const std::string& input,
        const GenerationConfig& config = GenerationConfig()
    ) override;

    std::vector<GenerationResult> batch_generate(
        const std::vector<std::string>& inputs,
        const GenerationConfig& config = GenerationConfig()
    ) override;

    void set_decoding_strategy(DecodingStrategy strategy) override;
    void load_model(const std::string& model_path) override;

    // T5特定方法
    std::string text_to_text(const std::string& input, const std::string& task_prefix);
    std::string summarize(const std::string& text);
    std::string translate(const std::string& text, const std::string& target_lang);
    std::string answer_question(const std::string& question, const std::string& context);
};

// BART配置
struct BARTConfig {
    int vocab_size = 50265;
    int max_position_embeddings = 1024;
    int d_model = 768;
    int encoder_layers = 6;
    int decoder_layers = 6;
    int encoder_attention_heads = 12;
    int decoder_attention_heads = 12;
    int encoder_ffn_dim = 3072;
    int decoder_ffn_dim = 3072;
    float dropout = 0.1f;
};

// BART生成器
class BARTGenerator : public BaseGenerator {
private:
    BARTConfig config_;
    std::shared_ptr<Vocabulary> vocab_;

public:
    BARTGenerator(const BARTConfig& config = BARTConfig());

    GenerationResult generate(
        const std::string& input,
        const GenerationConfig& config = GenerationConfig()
    ) override;

    std::vector<GenerationResult> batch_generate(
        const std::vector<std::string>& inputs,
        const GenerationConfig& config = GenerationConfig()
    ) override;

    void set_decoding_strategy(DecodingStrategy strategy) override;
    void load_model(const std::string& model_path) override;

    // BART特定方法
    std::string denoise_text(const std::string& noisy_text);
    std::string paraphrase(const std::string& text);
    std::string fill_mask(const std::string& text_with_mask);
};

// 条件生成器
class ConditionalGenerator {
private:
    std::shared_ptr<BaseGenerator> base_generator_;

public:
    ConditionalGenerator(std::shared_ptr<BaseGenerator> generator);

    // 基于关键词的生成
    std::string generate_with_keywords(
        const std::vector<std::string>& keywords,
        const GenerationConfig& config = GenerationConfig()
    );

    // 基于主题的生成
    std::string generate_with_topic(
        const std::string& topic,
        const GenerationConfig& config = GenerationConfig()
    );

    // 基于风格的生成
    std::string generate_with_style(
        const std::string& content,
        const std::string& style,
        const GenerationConfig& config = GenerationConfig()
    );

    // 基于模板的生成
    std::string generate_from_template(
        const std::string& template_str,
        const std::unordered_map<std::string, std::string>& slots
    );
};

// 可控生成器
class ControllableGenerator {
private:
    std::shared_ptr<BaseGenerator> base_generator_;

public:
    ControllableGenerator(std::shared_ptr<BaseGenerator> generator);

    // 长度控制
    std::string generate_with_length(
        const std::string& prompt,
        int target_length,
        float tolerance = 0.1f
    );

    // 情感控制
    std::string generate_with_sentiment(
        const std::string& prompt,
        const std::string& sentiment  // "positive", "negative", "neutral"
    );

    // 主题控制
    std::string generate_with_topic_control(
        const std::string& prompt,
        const std::vector<std::string>& required_topics
    );

    // 词汇控制
    std::string generate_with_vocabulary(
        const std::string& prompt,
        const std::vector<std::string>& allowed_words,
        const std::vector<std::string>& forbidden_words
    );

    // 格式控制
    std::string generate_with_format(
        const std::string& prompt,
        const std::string& format  // "json", "xml", "markdown", etc.
    );
};

// 增量生成器（流式生成）
class IncrementalGenerator {
private:
    std::shared_ptr<BaseGenerator> base_generator_;
    std::vector<int> generated_tokens_;

public:
    IncrementalGenerator(std::shared_ptr<BaseGenerator> generator);

    void start_generation(const std::string& prompt);
    std::string generate_next_token();
    bool is_finished() const;
    std::string get_generated_text() const;
    void reset();
};

} // namespace nlg
} // namespace hala
