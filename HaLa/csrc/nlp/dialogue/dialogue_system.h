/**
 * HaLa NLP - Dialogue System
 *
 * 对话系统：意图识别、槽填充、对话状态跟踪、对话策略、响应生成
 */

#ifndef HALA_NLP_DIALOGUE_H
#define HALA_NLP_DIALOGUE_H

#include <vector>
#include <string>
#include <memory>
#include <unordered_map>

namespace hala {
namespace nlp {

// ============================================================================
// Intent Recognition (意图识别)
// ============================================================================

// 意图类型
enum class IntentType {
    GREETING,
    FAREWELL,
    QUESTION,
    COMMAND,
    CONFIRMATION,
    REJECTION,
    REQUEST_INFO,
    PROVIDE_INFO,
    COMPLAINT,
    THANKS,
    APOLOGY,
    CHITCHAT,
    UNKNOWN
};

// 识别出的意图
struct Intent {
    IntentType type;
    std::string name;
    float confidence;
    std::unordered_map<std::string, std::string> parameters;

    std::string to_string() const;
};

// 意图识别器
class IntentRecognizer {
public:
    IntentRecognizer(int num_intents);

    // 识别意图
    Intent recognize(const std::string& utterance);

    // 识别多个意图（支持复合意图）
    std::vector<Intent> recognize_multiple(const std::string& utterance);

    void load_model(const std::string& model_path);

    // 添加意图示例（用于few-shot学习）
    void add_intent_example(IntentType type, const std::string& example);

private:
    int num_intents_;
    std::vector<float> model_weights_;
    std::unordered_map<IntentType, std::vector<std::string>> intent_examples_;

    std::vector<float> encode_utterance(const std::string& utterance);
    IntentType classify(const std::vector<float>& features);
};

// ============================================================================
// Slot Filling (槽填充)
// ============================================================================

// 槽类型
enum class SlotType {
    PERSON_NAME,
    LOCATION,
    DATE,
    TIME,
    NUMBER,
    PRICE,
    PRODUCT,
    SERVICE,
    DURATION,
    QUANTITY,
    CUSTOM
};

// 槽值
struct Slot {
    std::string name;
    SlotType type;
    std::string value;
    int start_pos;
    int end_pos;
    float confidence;

    std::string to_string() const;
};

// 槽填充器
class SlotFiller {
public:
    SlotFiller();

    // 填充槽位
    std::vector<Slot> fill_slots(
        const std::string& utterance,
        const Intent& intent
    );

    void load_model(const std::string& model_path);

    // 定义槽位模式
    void define_slot(const std::string& slot_name, SlotType type);

private:
    std::vector<float> model_weights_;
    std::unordered_map<std::string, SlotType> slot_definitions_;

    std::vector<std::string> label_sequence(const std::string& utterance);
    std::vector<Slot> extract_slots_from_labels(
        const std::string& utterance,
        const std::vector<std::string>& labels
    );
};

// ============================================================================
// Dialogue State Tracking (对话状态跟踪)
// ============================================================================

// 对话状态
struct DialogueState {
    Intent current_intent;
    std::unordered_map<std::string, Slot> slots;
    std::vector<std::string> history;
    std::string current_topic;
    int turn_count;
    bool is_complete;

    std::string to_string() const;
    void update(const Intent& intent, const std::vector<Slot>& new_slots);
    void clear();
};

// 对话状态跟踪器
class DialogueStateTracker {
public:
    DialogueStateTracker();

    // 更新对话状态
    void update(
        const std::string& user_utterance,
        const Intent& intent,
        const std::vector<Slot>& slots
    );

    // 获取当前状态
    const DialogueState& get_state() const { return state_; }

    // 重置状态
    void reset();

    // 检查必需槽位是否已填充
    bool are_required_slots_filled(const std::vector<std::string>& required_slots) const;

    // 获取缺失的槽位
    std::vector<std::string> get_missing_slots(const std::vector<std::string>& required_slots) const;

private:
    DialogueState state_;

    void merge_slots(const std::vector<Slot>& new_slots);
    void update_topic(const Intent& intent);
};

// ============================================================================
// Dialogue Policy (对话策略)
// ============================================================================

// 对话动作类型
enum class DialogueActionType {
    ASK_SLOT,           // 询问槽位
    CONFIRM_SLOT,       // 确认槽位
    INFORM,             // 告知信息
    REQUEST,            // 请求信息
    OFFER,              // 提供选项
    RECOMMEND,          // 推荐
    CLARIFY,            // 澄清
    APOLOGIZE,          // 道歉
    CLOSE,              // 结束对话
    CHITCHAT            // 闲聊
};

// 对话动作
struct DialogueAction {
    DialogueActionType type;
    std::string slot_name;
    std::string value;
    std::unordered_map<std::string, std::string> parameters;

    std::string to_string() const;
};

// 对话策略
class DialoguePolicy {
public:
    DialoguePolicy();

    // 决定下一步动作
    DialogueAction decide_action(const DialogueState& state);

    void load_model(const std::string& model_path);

    // 设置策略规则
    void add_rule(
        const std::string& condition,
        const DialogueAction& action
    );

private:
    std::vector<float> model_weights_;
    std::vector<std::pair<std::string, DialogueAction>> rules_;

    DialogueAction rule_based_policy(const DialogueState& state);
    DialogueAction learning_based_policy(const DialogueState& state);
    std::vector<float> encode_state(const DialogueState& state);
};

// ============================================================================
// Response Generation (响应生成)
// ============================================================================

// 响应生成器
class ResponseGenerator {
public:
    ResponseGenerator();

    // 生成响应
    std::string generate(
        const DialogueAction& action,
        const DialogueState& state
    );

    void load_model(const std::string& model_path);

    // 添加模板
    void add_template(DialogueActionType action_type, const std::string& template_str);

private:
    std::vector<float> model_weights_;
    std::unordered_map<DialogueActionType, std::vector<std::string>> templates_;

    std::string template_based_generation(
        const DialogueAction& action,
        const DialogueState& state
    );

    std::string neural_generation(
        const DialogueAction& action,
        const DialogueState& state
    );

    std::string fill_template(
        const std::string& template_str,
        const std::unordered_map<std::string, std::string>& values
    );
};

// ============================================================================
// Complete Dialogue System
// ============================================================================

// 对话轮次
struct DialogueTurn {
    std::string user_utterance;
    Intent intent;
    std::vector<Slot> slots;
    DialogueAction action;
    std::string system_response;
    long long timestamp;
};

// 完整对话系统
class DialogueSystem {
public:
    DialogueSystem();

    // 处理用户输入
    std::string process(const std::string& user_utterance);

    // 获取对话历史
    const std::vector<DialogueTurn>& get_history() const { return history_; }

    // 重置对话
    void reset();

    // 加载所有模型
    void load_models(const std::string& model_dir);

    // 设置领域特定配置
    void set_domain(const std::string& domain);

private:
    std::unique_ptr<IntentRecognizer> intent_recognizer_;
    std::unique_ptr<SlotFiller> slot_filler_;
    std::unique_ptr<DialogueStateTracker> state_tracker_;
    std::unique_ptr<DialoguePolicy> policy_;
    std::unique_ptr<ResponseGenerator> response_generator_;

    std::vector<DialogueTurn> history_;
    std::string domain_;

    void log_turn(const DialogueTurn& turn);
};

// ============================================================================
// Multi-turn Dialogue Manager
// ============================================================================

// 多轮对话管理器
class MultiTurnDialogueManager {
public:
    MultiTurnDialogueManager();

    // 处理多轮对话
    std::string handle_turn(
        const std::string& user_id,
        const std::string& utterance
    );

    // 获取用户的对话系统
    DialogueSystem* get_user_dialogue(const std::string& user_id);

    // 清理过期对话
    void cleanup_expired_dialogues(int timeout_seconds = 3600);

private:
    std::unordered_map<std::string, std::unique_ptr<DialogueSystem>> user_dialogues_;
    std::unordered_map<std::string, long long> last_activity_;

    DialogueSystem* get_or_create_dialogue(const std::string& user_id);
};

// ============================================================================
// Dialogue Evaluation
// ============================================================================

// 对话评估指标
struct DialogueMetrics {
    float task_success_rate;
    float average_turns;
    float slot_accuracy;
    float intent_accuracy;
    float user_satisfaction;

    void print() const;
};

// 对话评估器
class DialogueEvaluator {
public:
    DialogueEvaluator();

    DialogueMetrics evaluate(
        const std::vector<std::vector<DialogueTurn>>& dialogues,
        const std::vector<bool>& task_success
    );

private:
    float compute_slot_accuracy(const std::vector<std::vector<DialogueTurn>>& dialogues);
    float compute_intent_accuracy(const std::vector<std::vector<DialogueTurn>>& dialogues);
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_DIALOGUE_H
