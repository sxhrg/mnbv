/**
 * HaLa NLP - Named Entity Recognition (NER)
 *
 * 命名实体识别：识别文本中的人名、地名、组织名等实体
 */

#ifndef HALA_NLP_NER_H
#define HALA_NLP_NER_H

#include <vector>
#include <string>
#include <memory>
#include <unordered_map>

namespace hala {
namespace nlp {

// 实体类型
enum class EntityType {
    PERSON,      // 人名
    LOCATION,    // 地点
    ORGANIZATION,// 组织
    DATE,        // 日期
    TIME,        // 时间
    MONEY,       // 货币
    PERCENT,     // 百分比
    PRODUCT,     // 产品
    EVENT,       // 事件
    OTHER        // 其他
};

// BIO标注方案
enum class BIOTag {
    B,  // Begin
    I,  // Inside
    O   // Outside
};

// 实体标签
struct EntityLabel {
    BIOTag bio_tag;
    EntityType entity_type;

    std::string to_string() const;
    static EntityLabel from_string(const std::string& label);
};

// 识别出的实体
struct Entity {
    std::string text;
    EntityType type;
    int start_pos;
    int end_pos;
    float confidence;

    std::string type_string() const;
};

// NER模型接口
class NERModel {
public:
    virtual ~NERModel() = default;

    // 识别实体
    virtual std::vector<Entity> recognize(const std::string& text) = 0;
    virtual std::vector<Entity> recognize(const std::vector<std::string>& tokens) = 0;

    // 加载模型
    virtual void load_model(const std::string& model_path) = 0;
};

// 基于CRF的NER
class CRFNERModel : public NERModel {
public:
    CRFNERModel();

    std::vector<Entity> recognize(const std::string& text) override;
    std::vector<Entity> recognize(const std::vector<std::string>& tokens) override;

    void load_model(const std::string& model_path) override;

    // 训练CRF模型
    void train(
        const std::vector<std::vector<std::string>>& sentences,
        const std::vector<std::vector<EntityLabel>>& labels,
        int max_iterations = 100
    );

private:
    struct CRFFeature {
        std::string name;
        float weight;
    };

    std::vector<CRFFeature> features_;
    std::unordered_map<std::string, int> feature_index_;

    std::vector<std::vector<float>> extract_features(const std::vector<std::string>& tokens);
    std::vector<EntityLabel> viterbi_decode(const std::vector<std::vector<float>>& features);
    std::vector<Entity> labels_to_entities(
        const std::vector<std::string>& tokens,
        const std::vector<EntityLabel>& labels
    );
};

// 基于BiLSTM-CRF的NER
class BiLSTMCRFNERModel : public NERModel {
public:
    BiLSTMCRFNERModel(int vocab_size, int embedding_dim, int hidden_dim, int num_labels);

    std::vector<Entity> recognize(const std::string& text) override;
    std::vector<Entity> recognize(const std::vector<std::string>& tokens) override;

    void load_model(const std::string& model_path) override;

private:
    int vocab_size_;
    int embedding_dim_;
    int hidden_dim_;
    int num_labels_;

    std::vector<float> embedding_weight_;
    std::vector<float> lstm_weight_;
    std::vector<float> crf_transitions_;

    std::vector<int> tokens_to_ids(const std::vector<std::string>& tokens);
    std::vector<EntityLabel> decode(const std::vector<int>& token_ids);
};

// 基于BERT的NER
class BERTNERModel : public NERModel {
public:
    BERTNERModel(const std::string& bert_model_path, int num_labels);

    std::vector<Entity> recognize(const std::string& text) override;
    std::vector<Entity> recognize(const std::vector<std::string>& tokens) override;

    void load_model(const std::string& model_path) override;

private:
    std::string bert_model_path_;
    int num_labels_;
    // BERT模型会在实现中引用
};

// 规则基础的NER（用于特定领域）
class RuleBasedNER : public NERModel {
public:
    RuleBasedNER();

    std::vector<Entity> recognize(const std::string& text) override;
    std::vector<Entity> recognize(const std::vector<std::string>& tokens) override;

    void load_model(const std::string& model_path) override;

    // 添加规则
    void add_pattern(EntityType type, const std::string& pattern);
    void add_dictionary(EntityType type, const std::vector<std::string>& entities);

private:
    struct Rule {
        EntityType type;
        std::string pattern;  // 正则表达式
    };

    std::vector<Rule> rules_;
    std::unordered_map<EntityType, std::vector<std::string>> dictionaries_;

    std::vector<Entity> match_patterns(const std::string& text);
    std::vector<Entity> match_dictionaries(const std::string& text);
};

// NER评估指标
struct NERMetrics {
    float precision;
    float recall;
    float f1_score;
    std::unordered_map<EntityType, float> per_type_f1;

    void print() const;
};

// NER评估器
class NEREvaluator {
public:
    NEREvaluator();

    NERMetrics evaluate(
        const std::vector<std::vector<Entity>>& predictions,
        const std::vector<std::vector<Entity>>& ground_truth
    );

private:
    bool is_match(const Entity& pred, const Entity& truth);
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_NER_H
