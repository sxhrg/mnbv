#pragma once

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <functional>

namespace hala {
namespace nlg {

// 生成配置
struct GenerationConfig {
    int max_length = 512;
    int min_length = 10;
    float temperature = 1.0f;
    float top_p = 0.9f;
    int top_k = 50;
    int num_beams = 1;
    float repetition_penalty = 1.0f;
    float length_penalty = 1.0f;
    bool do_sample = true;
    int num_return_sequences = 1;
    std::vector<int> bad_words_ids;
    std::vector<int> force_words_ids;
};

// 生成结果
struct GenerationResult {
    std::vector<std::string> sequences;
    std::vector<float> scores;
    std::vector<std::vector<float>> token_scores;
    std::unordered_map<std::string, float> metrics;
};

// 解码策略
enum class DecodingStrategy {
    GREEDY,
    BEAM_SEARCH,
    SAMPLING,
    TOP_K,
    TOP_P,
    NUCLEUS
};

// 基础生成器接口
class BaseGenerator {
public:
    virtual ~BaseGenerator() = default;

    virtual GenerationResult generate(
        const std::string& input,
        const GenerationConfig& config = GenerationConfig()
    ) = 0;

    virtual std::vector<GenerationResult> batch_generate(
        const std::vector<std::string>& inputs,
        const GenerationConfig& config = GenerationConfig()
    ) = 0;

    virtual void set_decoding_strategy(DecodingStrategy strategy) = 0;
    virtual void load_model(const std::string& model_path) = 0;
};

// 词汇表管理
class Vocabulary {
private:
    std::unordered_map<std::string, int> token_to_id_;
    std::unordered_map<int, std::string> id_to_token_;
    int pad_token_id_;
    int unk_token_id_;
    int bos_token_id_;
    int eos_token_id_;

public:
    Vocabulary();

    void load(const std::string& vocab_file);
    void save(const std::string& vocab_file) const;

    int encode_token(const std::string& token) const;
    std::string decode_token(int token_id) const;

    std::vector<int> encode(const std::string& text) const;
    std::string decode(const std::vector<int>& token_ids) const;

    int get_vocab_size() const { return token_to_id_.size(); }
    int get_pad_token_id() const { return pad_token_id_; }
    int get_unk_token_id() const { return unk_token_id_; }
    int get_bos_token_id() const { return bos_token_id_; }
    int get_eos_token_id() const { return eos_token_id_; }
};

// 解码器
class Decoder {
private:
    DecodingStrategy strategy_;
    GenerationConfig config_;

public:
    Decoder(DecodingStrategy strategy = DecodingStrategy::GREEDY);

    std::vector<int> decode(
        const std::vector<std::vector<float>>& logits,
        const GenerationConfig& config
    );

    std::vector<int> greedy_decode(const std::vector<std::vector<float>>& logits);

    std::vector<std::vector<int>> beam_search(
        const std::vector<std::vector<float>>& logits,
        int num_beams
    );

    std::vector<int> sampling_decode(
        const std::vector<std::vector<float>>& logits,
        float temperature
    );

    std::vector<int> top_k_sampling(
        const std::vector<std::vector<float>>& logits,
        int k,
        float temperature
    );

    std::vector<int> top_p_sampling(
        const std::vector<std::vector<float>>& logits,
        float p,
        float temperature
    );
};

// 后处理器
class PostProcessor {
public:
    static std::string remove_special_tokens(const std::string& text);
    static std::string clean_text(const std::string& text);
    static std::string apply_repetition_penalty(const std::string& text);
    static std::string truncate_to_sentence(const std::string& text);
    static std::string format_output(const std::string& text);
};

// 评估指标
class GenerationMetrics {
public:
    static float calculate_perplexity(
        const std::vector<float>& log_probs
    );

    static float calculate_bleu(
        const std::string& generated,
        const std::vector<std::string>& references
    );

    static float calculate_rouge(
        const std::string& generated,
        const std::string& reference
    );

    static float calculate_meteor(
        const std::string& generated,
        const std::string& reference
    );

    static float calculate_diversity(
        const std::vector<std::string>& sequences
    );
};

} // namespace nlg
} // namespace hala
