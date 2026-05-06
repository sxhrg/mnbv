/**
 * HaLa NLP - T5 and ELECTRA Models
 *
 * T5: Text-to-Text Transfer Transformer
 * ELECTRA: Efficiently Learning an Encoder that Classifies Token Replacements Accurately
 */

#ifndef HALA_NLP_T5_ELECTRA_H
#define HALA_NLP_T5_ELECTRA_H

#include "transformer.h"
#include <vector>
#include <string>
#include <memory>

namespace hala {
namespace nlp {

// ============================================================================
// T5 Model
// ============================================================================

// T5配置
struct T5Config : public TransformerConfig {
    int d_kv = 64;  // key/value维度
    int d_ff = 3072;  // feed-forward维度
    bool is_encoder_decoder = true;
    float dropout_rate = 0.1f;

    T5Config() {
        vocab_size = 32128;
        hidden_size = 768;
        num_hidden_layers = 12;
        num_attention_heads = 12;
        intermediate_size = 3072;
        max_position_embeddings = 512;
        hidden_act = ActivationType::RELU;
        position_encoding = PositionEncodingType::RELATIVE;
    }
};

// T5输出
struct T5Output {
    std::vector<float> encoder_last_hidden_state;
    std::vector<float> decoder_last_hidden_state;
    std::vector<float> logits;
};

// T5模型
class T5Model : public TransformerBase {
public:
    explicit T5Model(const T5Config& config);

    // 编码器-解码器前向传播
    T5Output forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& decoder_input_ids,
        const std::vector<int>& attention_mask = {},
        const std::vector<int>& decoder_attention_mask = {}
    );

    std::vector<float> forward(const std::vector<int>& input_ids) override;

    // 加载预训练模型
    void load_pretrained(const std::string& model_path) override;

    // 生成（用于文本生成任务）
    std::vector<int> generate(
        const std::vector<int>& input_ids,
        int max_length = 50
    );

private:
    T5Config t5_config_;
    std::vector<std::unique_ptr<TransformerEncoderLayer>> encoder_layers_;
    std::vector<std::unique_ptr<TransformerDecoderLayer>> decoder_layers_;
    std::vector<float> lm_head_weight_;
};

// T5用于条件生成
class T5ForConditionalGeneration {
public:
    explicit T5ForConditionalGeneration(const T5Config& config);

    // 文本到文本生成
    std::string generate_text(
        const std::string& input_text,
        const std::string& task_prefix = "",
        int max_length = 100
    );

    // 支持的任务
    std::string translate(const std::string& text, const std::string& target_lang);
    std::string summarize(const std::string& text);
    std::string answer_question(const std::string& question, const std::string& context);

    void load_pretrained(const std::string& model_path);

private:
    std::unique_ptr<T5Model> t5_;
};

// ============================================================================
// ELECTRA Model
// ============================================================================

// ELECTRA配置
struct ElectraConfig : public TransformerConfig {
    int generator_hidden_size = 256;  // 生成器隐藏层大小
    float generator_size_divisor = 4.0f;

    ElectraConfig() {
        vocab_size = 30522;
        hidden_size = 768;
        num_hidden_layers = 12;
        num_attention_heads = 12;
        intermediate_size = 3072;
        max_position_embeddings = 512;
        hidden_act = ActivationType::GELU;
    }
};

// ELECTRA判别器
class ElectraDiscriminator : public TransformerBase {
public:
    explicit ElectraDiscriminator(const ElectraConfig& config);

    // 判断每个token是否被替换
    std::vector<float> forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& attention_mask = {}
    );

    std::vector<float> forward(const std::vector<int>& input_ids) override;

    void load_pretrained(const std::string& model_path) override;

private:
    ElectraConfig electra_config_;
    std::vector<std::unique_ptr<TransformerEncoderLayer>> encoder_layers_;
    std::vector<float> discriminator_head_weight_;
    std::vector<float> discriminator_head_bias_;
};

// ELECTRA生成器
class ElectraGenerator : public TransformerBase {
public:
    explicit ElectraGenerator(const ElectraConfig& config);

    // 生成替换token
    std::vector<std::vector<float>> forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& attention_mask = {}
    );

    std::vector<float> forward(const std::vector<int>& input_ids) override;

    void load_pretrained(const std::string& model_path) override;

private:
    ElectraConfig electra_config_;
    std::vector<std::unique_ptr<TransformerEncoderLayer>> encoder_layers_;
    std::vector<float> generator_lm_head_weight_;
    std::vector<float> generator_lm_head_bias_;
};

// ELECTRA用于序列分类
class ElectraForSequenceClassification {
public:
    ElectraForSequenceClassification(const ElectraConfig& config, int num_labels);

    std::vector<float> forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& attention_mask = {}
    );

    void load_pretrained(const std::string& model_path);
    int predict(const std::vector<int>& input_ids);

private:
    std::unique_ptr<ElectraDiscriminator> electra_;
    int num_labels_;
    std::vector<float> classifier_weight_;
    std::vector<float> classifier_bias_;
};

// ELECTRA用于Token分类
class ElectraForTokenClassification {
public:
    ElectraForTokenClassification(const ElectraConfig& config, int num_labels);

    std::vector<std::vector<float>> forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& attention_mask = {}
    );

    void load_pretrained(const std::string& model_path);
    std::vector<int> predict(const std::vector<int>& input_ids);

private:
    std::unique_ptr<ElectraDiscriminator> electra_;
    int num_labels_;
    std::vector<float> classifier_weight_;
    std::vector<float> classifier_bias_;
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_T5_ELECTRA_H
