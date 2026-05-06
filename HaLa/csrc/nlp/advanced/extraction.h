/**
 * HaLa NLP - Relation Extraction and Event Extraction
 *
 * 关系抽取：识别实体之间的关系
 * 事件抽取：识别文本中的事件及其参与者
 */

#ifndef HALA_NLP_EXTRACTION_H
#define HALA_NLP_EXTRACTION_H

#include "ner.h"
#include <vector>
#include <string>
#include <memory>
#include <unordered_map>

namespace hala {
namespace nlp {

// ============================================================================
// Relation Extraction
// ============================================================================

// 关系类型
enum class RelationType {
    PERSON_ORG,          // 人-组织关系
    ORG_LOCATION,        // 组织-地点关系
    PERSON_LOCATION,     // 人-地点关系
    PART_WHOLE,          // 部分-整体关系
    CAUSE_EFFECT,        // 因果关系
    TEMPORAL,            // 时间关系
    OWNERSHIP,           // 所有权关系
    FAMILY,              // 家庭关系
    EMPLOYMENT,          // 雇佣关系
    MEMBERSHIP,          // 成员关系
    OTHER
};

// 关系三元组
struct Relation {
    Entity subject;
    RelationType relation_type;
    Entity object;
    float confidence;
    std::string relation_string;

    std::string to_string() const;
};

// 关系抽取模型接口
class RelationExtractionModel {
public:
    virtual ~RelationExtractionModel() = default;

    // 抽取关系
    virtual std::vector<Relation> extract(
        const std::string& text,
        const std::vector<Entity>& entities
    ) = 0;

    virtual void load_model(const std::string& model_path) = 0;
};

// 基于模式的关系抽取
class PatternBasedRelationExtraction : public RelationExtractionModel {
public:
    PatternBasedRelationExtraction();

    std::vector<Relation> extract(
        const std::string& text,
        const std::vector<Entity>& entities
    ) override;

    void load_model(const std::string& model_path) override;

    // 添加关系模式
    void add_pattern(RelationType type, const std::string& pattern);

private:
    struct RelationPattern {
        RelationType type;
        std::string pattern;
        std::vector<std::string> keywords;
    };

    std::vector<RelationPattern> patterns_;

    bool match_pattern(
        const std::string& text,
        const Entity& e1,
        const Entity& e2,
        const RelationPattern& pattern
    );
};

// 基于深度学习的关系抽取
class NeuralRelationExtraction : public RelationExtractionModel {
public:
    NeuralRelationExtraction(int num_relations);

    std::vector<Relation> extract(
        const std::string& text,
        const std::vector<Entity>& entities
    ) override;

    void load_model(const std::string& model_path) override;

private:
    int num_relations_;
    // 神经网络模型参数
    std::vector<float> model_weights_;

    std::vector<float> encode_entity_pair(
        const std::string& text,
        const Entity& e1,
        const Entity& e2
    );
};

// 远程监督关系抽取
class DistantSupervisionRelationExtraction : public RelationExtractionModel {
public:
    DistantSupervisionRelationExtraction();

    std::vector<Relation> extract(
        const std::string& text,
        const std::vector<Entity>& entities
    ) override;

    void load_model(const std::string& model_path) override;

    // 使用知识库进行远程监督
    void train_with_kb(
        const std::vector<std::string>& texts,
        const std::unordered_map<std::string, std::vector<Relation>>& kb
    );

private:
    std::unordered_map<std::string, RelationType> entity_pair_relations_;
};

// ============================================================================
// Event Extraction
// ============================================================================

// 事件类型
enum class EventType {
    BIRTH,
    DEATH,
    MARRIAGE,
    DIVORCE,
    EMPLOYMENT,
    RESIGNATION,
    ACQUISITION,
    MERGER,
    ATTACK,
    DISASTER,
    MEETING,
    ELECTION,
    TRANSACTION,
    OTHER
};

// 事件角色
enum class EventRole {
    AGENT,       // 施事
    PATIENT,     // 受事
    TIME,        // 时间
    LOCATION,    // 地点
    INSTRUMENT,  // 工具
    BENEFICIARY, // 受益者
    OTHER
};

// 事件参数
struct EventArgument {
    EventRole role;
    Entity entity;
    std::string text;
};

// 事件
struct Event {
    EventType type;
    std::string trigger;  // 触发词
    int trigger_start;
    int trigger_end;
    std::vector<EventArgument> arguments;
    float confidence;

    std::string to_string() const;
};

// 事件抽取模型接口
class EventExtractionModel {
public:
    virtual ~EventExtractionModel() = default;

    // 抽取事件
    virtual std::vector<Event> extract(const std::string& text) = 0;
    virtual void load_model(const std::string& model_path) = 0;
};

// 基于触发词的事件抽取
class TriggerBasedEventExtraction : public EventExtractionModel {
public:
    TriggerBasedEventExtraction();

    std::vector<Event> extract(const std::string& text) override;
    void load_model(const std::string& model_path) override;

    // 添加触发词
    void add_trigger(EventType type, const std::string& trigger);

private:
    std::unordered_map<std::string, EventType> triggers_;

    std::vector<int> find_triggers(const std::string& text);
    std::vector<EventArgument> extract_arguments(
        const std::string& text,
        int trigger_pos,
        EventType event_type
    );
};

// 基于序列标注的事件抽取
class SequenceLabelingEventExtraction : public EventExtractionModel {
public:
    SequenceLabelingEventExtraction();

    std::vector<Event> extract(const std::string& text) override;
    void load_model(const std::string& model_path) override;

private:
    // 序列标注模型
    std::vector<float> model_weights_;

    std::vector<std::string> label_sequence(const std::string& text);
    std::vector<Event> labels_to_events(
        const std::string& text,
        const std::vector<std::string>& labels
    );
};

// 联合事件抽取（同时识别触发词和参数）
class JointEventExtraction : public EventExtractionModel {
public:
    JointEventExtraction();

    std::vector<Event> extract(const std::string& text) override;
    void load_model(const std::string& model_path) override;

private:
    // 联合模型参数
    std::vector<float> trigger_classifier_;
    std::vector<float> argument_classifier_;
};

// ============================================================================
// Coreference Resolution (共指消解)
// ============================================================================

// 共指链
struct CoreferenceChain {
    std::vector<Entity> mentions;  // 所有指代同一实体的提及
    Entity representative;          // 代表性提及
};

// 共指消解模型
class CoreferenceResolution {
public:
    CoreferenceResolution();

    // 解析共指关系
    std::vector<CoreferenceChain> resolve(
        const std::string& text,
        const std::vector<Entity>& entities
    );

    void load_model(const std::string& model_path);

private:
    std::vector<float> model_weights_;

    bool is_coreferent(const Entity& e1, const Entity& e2, const std::string& text);
    std::vector<CoreferenceChain> cluster_mentions(
        const std::vector<Entity>& entities,
        const std::vector<std::vector<float>>& similarity_matrix
    );
};

// ============================================================================
// Dependency Parsing (依存句法分析)
// ============================================================================

// 依存关系类型
enum class DependencyRelation {
    NSUBJ,    // 名词主语
    DOBJ,     // 直接宾语
    IOBJ,     // 间接宾语
    NMOD,     // 名词修饰语
    AMOD,     // 形容词修饰语
    ADVMOD,   // 副词修饰语
    PREP,     // 介词
    POBJ,     // 介词宾语
    CONJ,     // 连词
    CC,       // 并列连词
    DET,      // 限定词
    AUX,      // 助动词
    ROOT,     // 根节点
    PUNCT,    // 标点
    OTHER
};

// 依存弧
struct DependencyArc {
    int head;  // 中心词索引
    int dependent;  // 依存词索引
    DependencyRelation relation;
    std::string relation_string;
};

// 依存树
struct DependencyTree {
    std::vector<std::string> tokens;
    std::vector<DependencyArc> arcs;
    int root_index;

    std::string to_string() const;
    void visualize() const;
};

// 依存句法分析器
class DependencyParser {
public:
    DependencyParser();

    // 解析句子
    DependencyTree parse(const std::string& sentence);
    DependencyTree parse(const std::vector<std::string>& tokens);

    void load_model(const std::string& model_path);

private:
    std::vector<float> model_weights_;

    std::vector<DependencyArc> arc_standard_parsing(const std::vector<std::string>& tokens);
    std::vector<DependencyArc> graph_based_parsing(const std::vector<std::string>& tokens);
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_EXTRACTION_H
