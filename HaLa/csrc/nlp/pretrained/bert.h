/**
 * HaLa NLP - BERT Implementation
 *
 * BERT (Bidirectional Encoder Representations from Transformers)
 * 支持预训练和微调
 */

#ifndef HALA_NLP_BERT_H
#define HALA_NLP_BERT_H

#include "transformer.h"
#include <vector>
#include <string>
#include <memory>

namespace hala {
namespace nlp {

// BERT配置
struct BertConfig : public TransformerConfig {
    int type_vocab_size = 2;  // token type数量
    bool use_pooler = true;

    BertConfig() {
        vocab_size = 30522;
        hidden_size = 768;
        num_hidden_layers = 12;
        num_attention_heads = 12;
        intermediate_size = 3072;
        max_position_embeddings = 512;
        hidden_act = ActivationType::GELU;
    }
};

// BERT输出
struct BertOutput {
    std::vector<float> last_hidden_state;  // [batch, seq_len, hidden_size]
    std::vector<float> pooler_output;      // [batch, hidden_size]
    std::vector<std::vector<float>> hidden_states;  // 所有层的隐藏状态
    std::vector<std::vector<float>> attentions;     // 所有层的注意力权重
};

// BERT模型
class BertModel : public TransformerBase {
public:
    explicit BertModel(const BertConfig& config);

    // 前向传播
    BertOutput forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& token_type_ids = {},
        const std::vector<int>& attention_mask = {},
        bool output_hidden_states = false,
        bool output_attentions = false
    );

    std::vector<float> forward(const std::vector<int>& input_ids) override;

    // 加载预训练模型
    void load_pretrained(const std::string& model_path) override;

    // 获取句子嵌入
    std::vector<float> get_sentence_embedding(const std::vector<int>& input_ids);

private:
    BertConfig bert_config_;
    std::unique_ptr<Embedding> token_type_embedding_;
    std::vector<std::unique_ptr<TransformerEncoderLayer>> encoder_layers_;
    std::unique_ptr<LayerNorm> pooler_dense_;

    std::vector<float> pooler_forward(const std::vector<float>& hidden_states);
};

// BERT用于序列分类
class BertForSequenceClassification {
public:
    BertForSequenceClassification(const BertConfig& config, int num_labels);

    std::vector<float> forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& token_type_ids = {},
        const std::vector<int>& attention_mask = {}
    );

    void load_pretrained(const std::string& model_path);
    int predict(const std::vector<int>& input_ids);

private:
    std::unique_ptr<BertModel> bert_;
    int num_labels_;
    std::vector<float> classifier_weight_;
    std::vector<float> classifier_bias_;
};

// BERT用于Token分类（NER等）
class BertForTokenClassification {
public:
    BertForTokenClassification(const BertConfig& config, int num_labels);

    std::vector<std::vector<float>> forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& token_type_ids = {},
        const std::vector<int>& attention_mask = {}
    );

    void load_pretrained(const std::string& model_path);
    std::vector<int> predict(const std::vector<int>& input_ids);

private:
    std::unique_ptr<BertModel> bert_;
    int num_labels_;
    std::vector<float> classifier_weight_;
    std::vector<float> classifier_bias_;
};

// BERT用于问答
class BertForQuestionAnswering {
public:
    explicit BertForQuestionAnswering(const BertConfig& config);

    struct QAOutput {
        std::vector<float> start_logits;
        std::vector<float> end_logits;
        int start_position;
        int end_position;
    };

    QAOutput forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& token_type_ids = {},
        const std::vector<int>& attention_mask = {}
    );

    void load_pretrained(const std::string& model_path);

private:
    std::unique_ptr<BertModel> bert_;
    std::vector<float> qa_outputs_weight_;
    std::vector<float> qa_outputs_bias_;
};

// BERT用于掩码语言模型
class BertForMaskedLM {
public:
    explicit BertForMaskedLM(const BertConfig& config);

    std::vector<std::vector<float>> forward(
        const std::vector<int>& input_ids,
        const std::vector<int>& token_type_ids = {},
        const std::vector<int>& attention_mask = {}
    );

    void load_pretrained(const std::string& model_path);
    std::vector<int> predict_masked_tokens(const std::vector<int>& input_ids);

private:
    std::unique_ptr<BertModel> bert_;
    std::vector<float> lm_head_weight_;
    std::vector<float> lm_head_bias_;
};

// RoBERTa模型（BERT的改进版本）
class RobertaModel : public BertModel {
public:
    explicit RobertaModel(const BertConfig& config);

    void load_pretrained(const std::string& model_path) override;

private:
    // RoBERTa使用不同的tokenization和训练策略
    // 但模型架构与BERT相同
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_BERT_H
