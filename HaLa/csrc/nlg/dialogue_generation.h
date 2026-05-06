#pragma once

#include "nlg_core.h"
#include <memory>
#include <vector>
#include <string>
#include <queue>

namespace hala {
namespace nlg {

// 对话历史
struct DialogueTurn {
    std::string speaker;
    std::string utterance;
    float timestamp;
    std::unordered_map<std::string, std::string> metadata;
};

// 对话上下文
class DialogueContext {
private:
    std::vector<DialogueTurn> history_;
    int max_history_length_;
    std::unordered_map<std::string, std::string> user_profile_;

public:
    DialogueContext(int max_history = 10);

    void add_turn(const DialogueTurn& turn);
    std::vector<DialogueTurn> get_history(int n = -1) const;
    void clear_history();
    std::string format_context() const;

    void set_user_profile(const std::string& key, const std::string& value);
    std::string get_user_profile(const std::string& key) const;
};

// 闲聊对话生成器
class ChitChatGenerator {
private:
    std::shared_ptr<BaseGenerator> generator_;
    DialogueContext context_;

public:
    ChitChatGenerator(std::shared_ptr<BaseGenerator> generator);

    std::string generate_response(
        const std::string& user_input,
        const GenerationConfig& config = GenerationConfig()
    );

    // 多样化回复
    std::vector<std::string> generate_diverse_responses(
        const std::string& user_input,
        int n = 3
    );

    // 情感感知回复
    std::string generate_empathetic_response(
        const std::string& user_input,
        const std::string& detected_emotion
    );

    // 个性化回复
    std::string generate_personalized_response(
        const std::string& user_input,
        const std::unordered_map<std::string, std::string>& user_profile
    );

    DialogueContext& get_context() { return context_; }
};

// 任务导向对话配置
struct TaskDialogueConfig {
    std::vector<std::string> intents;
    std::vector<std::string> slots;
    std::unordered_map<std::string, std::vector<std::string>> slot_values;
    std::string domain;
};

// 对话状态
struct DialogueState {
    std::string current_intent;
    std::unordered_map<std::string, std::string> filled_slots;
    std::vector<std::string> missing_slots;
    float confidence;
};

// 任务导向对话生成器
class TaskOrientedGenerator {
private:
    std::shared_ptr<BaseGenerator> generator_;
    TaskDialogueConfig config_;
    DialogueContext context_;
    DialogueState state_;

public:
    TaskOrientedGenerator(
        std::shared_ptr<BaseGenerator> generator,
        const TaskDialogueConfig& config
    );

    std::string generate_response(
        const std::string& user_input,
        const GenerationConfig& gen_config = GenerationConfig()
    );

    // 槽位填充
    std::string request_slot_value(const std::string& slot_name);

    // 确认信息
    std::string generate_confirmation(const DialogueState& state);

    // 执行动作
    std::string generate_action_response(const std::string& action);

    // 错误处理
    std::string generate_clarification_request();
    std::string generate_fallback_response();

    DialogueState get_state() const { return state_; }
    void reset_state();
};

// 多轮对话管理器
class MultiTurnDialogueManager {
private:
    std::shared_ptr<BaseGenerator> generator_;
    DialogueContext context_;
    std::queue<std::string> pending_questions_;

public:
    MultiTurnDialogueManager(std::shared_ptr<BaseGenerator> generator);

    std::string generate_response(
        const std::string& user_input,
        const GenerationConfig& config = GenerationConfig()
    );

    // 上下文感知生成
    std::string generate_context_aware_response(const std::string& user_input);

    // 指代消解
    std::string resolve_coreference(const std::string& text);

    // 话题跟踪
    std::string get_current_topic() const;
    void update_topic(const std::string& new_topic);

    // 对话流控制
    void add_follow_up_question(const std::string& question);
    std::string get_next_question();
    bool has_pending_questions() const;

    DialogueContext& get_context() { return context_; }
};

// 个性化对话生成器
class PersonalizedDialogueGenerator {
private:
    std::shared_ptr<BaseGenerator> generator_;
    std::unordered_map<std::string, std::string> personality_traits_;
    std::unordered_map<std::string, std::string> user_preferences_;

public:
    PersonalizedDialogueGenerator(std::shared_ptr<BaseGenerator> generator);

    std::string generate_response(
        const std::string& user_input,
        const GenerationConfig& config = GenerationConfig()
    );

    // 设置个性特征
    void set_personality(const std::string& trait, const std::string& value);
    void load_personality_profile(const std::string& profile_path);

    // 用户偏好学习
    void update_user_preferences(
        const std::string& key,
        const std::string& value
    );

    // 风格适应
    std::string adapt_to_user_style(const std::string& response);

    // 记忆管理
    void remember_fact(const std::string& key, const std::string& value);
    std::string recall_fact(const std::string& key) const;
};

// 情感对话生成器
class EmotionalDialogueGenerator {
private:
    std::shared_ptr<BaseGenerator> generator_;
    std::string current_emotion_;

public:
    EmotionalDialogueGenerator(std::shared_ptr<BaseGenerator> generator);

    std::string generate_response(
        const std::string& user_input,
        const std::string& target_emotion,
        const GenerationConfig& config = GenerationConfig()
    );

    // 情感识别
    std::string detect_emotion(const std::string& text);

    // 情感调节
    std::string adjust_emotion_intensity(
        const std::string& text,
        float intensity  // 0.0 to 1.0
    );

    // 共情回复
    std::string generate_empathetic_response(
        const std::string& user_input,
        const std::string& detected_emotion
    );

    // 情感转换
    std::string transform_emotion(
        const std::string& text,
        const std::string& from_emotion,
        const std::string& to_emotion
    );

    std::string get_current_emotion() const { return current_emotion_; }
};

// 对话评估
class DialogueEvaluator {
public:
    // 相关性评分
    static float evaluate_relevance(
        const std::string& response,
        const std::string& context
    );

    // 连贯性评分
    static float evaluate_coherence(
        const std::vector<DialogueTurn>& dialogue
    );

    // 信息量评分
    static float evaluate_informativeness(const std::string& response);

    // 流畅度评分
    static float evaluate_fluency(const std::string& response);

    // 多样性评分
    static float evaluate_diversity(
        const std::vector<std::string>& responses
    );

    // 综合评分
    static std::unordered_map<std::string, float> comprehensive_evaluation(
        const std::string& response,
        const DialogueContext& context
    );
};

} // namespace nlg
} // namespace hala
