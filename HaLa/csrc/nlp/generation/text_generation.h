/**
 * HaLa NLP - Text Generation
 *
 * 文本生成：序列到序列模型、注意力机制、Beam搜索、文本摘要、机器翻译
 */

#ifndef HALA_NLP_GENERATION_H
#define HALA_NLP_GENERATION_H

#include <vector>
#include <string>
#include <memory>
#include <queue>

namespace hala {
namespace nlp {

// ============================================================================
// Attention Mechanism
// ============================================================================

// 注意力类型
enum class AttentionType {
    ADDITIVE,      // Bahdanau注意力
    MULTIPLICATIVE,// Luong注意力
    SCALED_DOT,    // 缩放点积注意力
    MULTI_HEAD     // 多头注意力
};

// 注意力权重
struct AttentionWeights {
    std::vector<std::vector<float>> weights;  // [target_len, source_len]
    std::vector<float> context;               // 上下文向量
};

// 注意力机制
class Attention {
public:
    Attention(AttentionType type, int hidden_size, int num_heads = 1);

    // 计算注意力
    AttentionWeights forward(
        const std::vector<float>& query,
        const std::vector<float>& keys,
        const std::vector<float>& values,
        const std::vector<float>& mask = {}
    );

    void load_weights(const std::vector<float>& weights);

private:
    AttentionType type_;
    int hidden_size_;
    int num_heads_;
    std::vector<float> attention_weights_;

    std::vector<float> additive_attention(
        const std::vector<float>& query,
        const std::vector<float>& keys
    );

    std::vector<float> multiplicative_attention(
        const std::vector<float>& query,
        const std::vector<float>& keys
    );

    std::vector<float> scaled_dot_product_attention(
        const std::vector<float>& query,
        const std::vector<float>& keys
    );
};

// ============================================================================
// Sequence-to-Sequence Model
// ============================================================================

// Seq2Seq配置
struct Seq2SeqConfig {
    int vocab_size = 30000;
    int embedding_dim = 256;
    int hidden_size = 512;
    int num_layers = 2;
    float dropout = 0.1f;
    bool use_attention = true;
    AttentionType attention_type = AttentionType::ADDITIVE;
};

// 编码器
class Encoder {
public:
    Encoder(const Seq2SeqConfig& config);

    struct EncoderOutput {
        std::vector<float> hidden_states;  // 所有时间步的隐藏状态
        std::vector<float> final_hidden;   // 最终隐藏状态
        std::vector<float> final_cell;     // 最终细胞状态（LSTM）
    };

    EncoderOutput forward(const std::vector<int>& input_ids);

    void load_weights(const std::vector<float>& weights);

private:
    Seq2SeqConfig config_;
    std::vector<float> embedding_weight_;
    std::vector<float> lstm_weight_;
};

// 解码器
class Decoder {
public:
    Decoder(const Seq2SeqConfig& config);

    struct DecoderOutput {
        std::vector<float> logits;
        std::vector<float> hidden;
        std::vector<float> cell;
        AttentionWeights attention;
    };

    DecoderOutput forward(
        int input_id,
        const std::vector<float>& hidden,
        const std::vector<float>& cell,
        const std::vector<float>& encoder_outputs
    );

    void load_weights(const std::vector<float>& weights);

private:
    Seq2SeqConfig config_;
    std::vector<float> embedding_weight_;
    std::vector<float> lstm_weight_;
    std::unique_ptr<Attention> attention_;
    std::vector<float> output_projection_;
};

// Seq2Seq模型
class Seq2SeqModel {
public:
    Seq2SeqModel(const Seq2SeqConfig& config);

    // 训练模式前向传播
    std::vector<std::vector<float>> forward(
        const std::vector<int>& source_ids,
        const std::vector<int>& target_ids
    );

    // 生成模式
    std::vector<int> generate(
        const std::vector<int>& source_ids,
        int max_length = 50,
        int sos_token = 1,
        int eos_token = 2
    );

    void load_model(const std::string& model_path);

private:
    Seq2SeqConfig config_;
    std::unique_ptr<Encoder> encoder_;
    std::unique_ptr<Decoder> decoder_;
};

// ============================================================================
// Beam Search
// ============================================================================

// Beam搜索候选
struct BeamCandidate {
    std::vector<int> tokens;
    float score;
    std::vector<float> hidden;
    std::vector<float> cell;

    bool operator<(const BeamCandidate& other) const {
        return score < other.score;
    }
};

// Beam搜索
class BeamSearch {
public:
    BeamSearch(int beam_size, int max_length, float length_penalty = 1.0f);

    // 执行Beam搜索
    std::vector<BeamCandidate> search(
        Seq2SeqModel& model,
        const std::vector<int>& source_ids,
        int sos_token,
        int eos_token
    );

private:
    int beam_size_;
    int max_length_;
    float length_penalty_;

    float compute_score(const BeamCandidate& candidate);
    std::vector<BeamCandidate> expand_beam(
        const std::vector<BeamCandidate>& beam,
        const std::vector<std::vector<float>>& logits
    );
};

// ============================================================================
// Text Summarization
// ============================================================================

// 摘要类型
enum class SummarizationType {
    EXTRACTIVE,  // 抽取式
    ABSTRACTIVE  // 生成式
};

// 文本摘要模型
class TextSummarization {
public:
    TextSummarization(SummarizationType type);

    // 生成摘要
    std::string summarize(
        const std::string& text,
        int max_length = 100,
        float compression_ratio = 0.3f
    );

    void load_model(const std::string& model_path);

private:
    SummarizationType type_;
    std::unique_ptr<Seq2SeqModel> seq2seq_model_;

    // 抽取式摘要
    std::string extractive_summarize(
        const std::string& text,
        float compression_ratio
    );

    // 生成式摘要
    std::string abstractive_summarize(
        const std::string& text,
        int max_length
    );

    std::vector<float> compute_sentence_scores(const std::vector<std::string>& sentences);
};

// TextRank算法（用于抽取式摘要）
class TextRank {
public:
    TextRank(float damping = 0.85f, int max_iterations = 100);

    std::vector<float> rank_sentences(const std::vector<std::string>& sentences);

private:
    float damping_;
    int max_iterations_;

    std::vector<std::vector<float>> build_similarity_matrix(
        const std::vector<std::string>& sentences
    );

    float sentence_similarity(const std::string& s1, const std::string& s2);
};

// ============================================================================
// Machine Translation
// ============================================================================

// 翻译方向
struct TranslationDirection {
    std::string source_lang;
    std::string target_lang;
};

// 机器翻译模型
class MachineTranslation {
public:
    MachineTranslation(const TranslationDirection& direction);

    // 翻译文本
    std::string translate(const std::string& text);

    // 批量翻译
    std::vector<std::string> translate_batch(const std::vector<std::string>& texts);

    void load_model(const std::string& model_path);

    // 设置翻译参数
    void set_beam_size(int beam_size);
    void set_length_penalty(float penalty);

private:
    TranslationDirection direction_;
    std::unique_ptr<Seq2SeqModel> model_;
    std::unique_ptr<BeamSearch> beam_search_;
    int beam_size_ = 5;
    float length_penalty_ = 1.0f;

    std::vector<int> preprocess(const std::string& text);
    std::string postprocess(const std::vector<int>& tokens);
};

// 多语言翻译
class MultilingualTranslation {
public:
    MultilingualTranslation();

    // 添加翻译方向
    void add_translation_model(
        const std::string& source_lang,
        const std::string& target_lang,
        const std::string& model_path
    );

    // 翻译
    std::string translate(
        const std::string& text,
        const std::string& source_lang,
        const std::string& target_lang
    );

    // 自动检测源语言
    std::string translate_auto(
        const std::string& text,
        const std::string& target_lang
    );

private:
    std::unordered_map<std::string, std::unique_ptr<MachineTranslation>> models_;

    std::string detect_language(const std::string& text);
    std::string get_model_key(const std::string& source, const std::string& target);
};

// ============================================================================
// Copy Mechanism (用于处理OOV问题)
// ============================================================================

class CopyMechanism {
public:
    CopyMechanism(int vocab_size);

    struct CopyOutput {
        std::vector<float> generation_probs;
        std::vector<float> copy_probs;
        float copy_gate;
    };

    CopyOutput forward(
        const std::vector<float>& decoder_hidden,
        const std::vector<float>& encoder_outputs,
        const std::vector<int>& source_ids
    );

private:
    int vocab_size_;
    std::vector<float> copy_gate_weight_;
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_GENERATION_H
