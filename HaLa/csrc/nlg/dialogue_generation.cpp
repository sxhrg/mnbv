#include "dialogue_generation.h"
#include <sstream>
#include <algorithm>

namespace hala {
namespace nlg {

// DialogueContext实现
DialogueContext::DialogueContext(int max_history)
    : max_history_length_(max_history) {}

void DialogueContext::add_turn(const DialogueTurn& turn) {
    history_.push_back(turn);
    if (history_.size() > static_cast<size_t>(max_history_length_)) {
        history_.erase(history_.begin());
    }
}

std::vector<DialogueTurn> DialogueContext::get_history(int n) const {
    if (n < 0 || n >= static_cast<int>(history_.size())) {
        return history_;
    }
    return std::vector<DialogueTurn>(
        history_.end() - n,
        history_.end()
    );
}

void DialogueContext::clear_history() {
    history_.clear();
}

std::string DialogueContext::format_context() const {
    std::ostringstream oss;
    for (const auto& turn : history_) {
        oss << turn.speaker << ": " << turn.utterance << "\n";
    }
    return oss.str();
}

void DialogueContext::set_user_profile(
    const std::string& key,
    const std::string& value
) {
    user_profile_[key] = value;
}

std::string DialogueContext::get_user_profile(const std::string& key) const {
    auto it = user_profile_.find(key);
    return (it != user_profile_.end()) ? it->second : "";
}

// ChitChatGenerator实现
ChitChatGenerator::ChitChatGenerator(std::shared_ptr<BaseGenerator> generator)
    : generator_(generator) {}

std::string ChitChatGenerator::generate_response(
    const std::string& user_input,
    const GenerationConfig& config
) {
    // 添加用户输入到上下文
    DialogueTurn user_turn;
    user_turn.speaker = "User";
    user_turn.utterance = user_input;
    context_.add_turn(user_turn);

    // 生成回复
    std::string prompt = context_.format_context() + "Assistant: ";
    auto result = generator_->generate(prompt, config);

    std::string response = result.sequences.empty() ? "I see." : result.sequences[0];

    // 添加助手回复到上下文
    DialogueTurn assistant_turn;
    assistant_turn.speaker = "Assistant";
    assistant_turn.utterance = response;
    context_.add_turn(assistant_turn);

    return response;
}

std::vector<std::string> ChitChatGenerator::generate_diverse_responses(
    const std::string& user_input,
    int n
) {
    std::vector<std::string> responses;
    GenerationConfig config;
    config.num_return_sequences = n;
    config.temperature = 0.8f;
    config.do_sample = true;

    for (int i = 0; i < n; ++i) {
        std::string prompt = context_.format_context() + "User: " + user_input + "\nAssistant: ";
        auto result = generator_->generate(prompt, config);
        if (!result.sequences.empty()) {
            responses.push_back(result.sequences[0]);
        }
    }

    return responses;
}

std::string ChitChatGenerator::generate_empathetic_response(
    const std::string& user_input,
    const std::string& detected_emotion
) {
    std::string prompt = "[Emotion: " + detected_emotion + "] " +
                        context_.format_context() +
                        "User: " + user_input + "\nAssistant: ";

    auto result = generator_->generate(prompt);
    return result.sequences.empty() ? "I understand." : result.sequences[0];
}

std::string ChitChatGenerator::generate_personalized_response(
    const std::string& user_input,
    const std::unordered_map<std::string, std::string>& user_profile
) {
    std::string profile_str = "[User Profile: ";
    for (const auto& [key, value] : user_profile) {
        profile_str += key + "=" + value + " ";
    }
    profile_str += "] ";

    std::string prompt = profile_str + context_.format_context() +
                        "User: " + user_input + "\nAssistant: ";

    auto result = generator_->generate(prompt);
    return result.sequences.empty() ? "I see." : result.sequences[0];
}

// TaskOrientedGenerator实现
TaskOrientedGenerator::TaskOrientedGenerator(
    std::shared_ptr<BaseGenerator> generator,
    const TaskDialogueConfig& config
) : generator_(generator), config_(config) {}

std::string TaskOrientedGenerator::generate_response(
    const std::string& user_input,
    const GenerationConfig& gen_config
) {
    // 添加到上下文
    DialogueTurn turn;
    turn.speaker = "User";
    turn.utterance = user_input;
    context_.add_turn(turn);

    // 更新对话状态
    // 这里应该有意图识别和槽位填充逻辑

    // 生成回复
    std::string prompt = context_.format_context() + "System: ";
    auto result = generator_->generate(prompt, gen_config);

    std::string response = result.sequences.empty() ? "How can I help?" : result.sequences[0];

    DialogueTurn system_turn;
    system_turn.speaker = "System";
    system_turn.utterance = response;
    context_.add_turn(system_turn);

    return response;
}

std::string TaskOrientedGenerator::request_slot_value(const std::string& slot_name) {
    return "Could you please provide " + slot_name + "?";
}

std::string TaskOrientedGenerator::generate_confirmation(const DialogueState& state) {
    std::ostringstream oss;
    oss << "Let me confirm: ";
    for (const auto& [slot, value] : state.filled_slots) {
        oss << slot << " is " << value << ", ";
    }
    oss << "Is this correct?";
    return oss.str();
}

std::string TaskOrientedGenerator::generate_action_response(const std::string& action) {
    return "I will " + action + " for you.";
}

std::string TaskOrientedGenerator::generate_clarification_request() {
    return "I'm sorry, could you please clarify that?";
}

std::string TaskOrientedGenerator::generate_fallback_response() {
    return "I'm not sure I understand. Could you rephrase that?";
}

void TaskOrientedGenerator::reset_state() {
    state_ = DialogueState();
}

// MultiTurnDialogueManager实现
MultiTurnDialogueManager::MultiTurnDialogueManager(
    std::shared_ptr<BaseGenerator> generator
) : generator_(generator) {}

std::string MultiTurnDialogueManager::generate_response(
    const std::string& user_input,
    const GenerationConfig& config
) {
    DialogueTurn turn;
    turn.speaker = "User";
    turn.utterance = user_input;
    context_.add_turn(turn);

    std::string prompt = context_.format_context() + "Assistant: ";
    auto result = generator_->generate(prompt, config);

    std::string response = result.sequences.empty() ? "I see." : result.sequences[0];

    DialogueTurn assistant_turn;
    assistant_turn.speaker = "Assistant";
    assistant_turn.utterance = response;
    context_.add_turn(assistant_turn);

    return response;
}

std::string MultiTurnDialogueManager::generate_context_aware_response(
    const std::string& user_input
) {
    return generate_response(user_input);
}

std::string MultiTurnDialogueManager::resolve_coreference(const std::string& text) {
    // 简化的指代消解
    return text;
}

std::string MultiTurnDialogueManager::get_current_topic() const {
    if (context_.get_history().empty()) return "";
    return "general";  // 简化实现
}

void MultiTurnDialogueManager::update_topic(const std::string& new_topic) {
    // 更新话题
}

void MultiTurnDialogueManager::add_follow_up_question(const std::string& question) {
    pending_questions_.push(question);
}

std::string MultiTurnDialogueManager::get_next_question() {
    if (pending_questions_.empty()) return "";
    std::string question = pending_questions_.front();
    pending_questions_.pop();
    return question;
}

bool MultiTurnDialogueManager::has_pending_questions() const {
    return !pending_questions_.empty();
}

// PersonalizedDialogueGenerator实现
PersonalizedDialogueGenerator::PersonalizedDialogueGenerator(
    std::shared_ptr<BaseGenerator> generator
) : generator_(generator) {}

std::string PersonalizedDialogueGenerator::generate_response(
    const std::string& user_input,
    const GenerationConfig& config
) {
    std::string prompt = "[Personality: ";
    for (const auto& [trait, value] : personality_traits_) {
        prompt += trait + "=" + value + " ";
    }
    prompt += "] " + user_input;

    auto result = generator_->generate(prompt, config);
    return result.sequences.empty() ? "I see." : result.sequences[0];
}

void PersonalizedDialogueGenerator::set_personality(
    const std::string& trait,
    const std::string& value
) {
    personality_traits_[trait] = value;
}

void PersonalizedDialogueGenerator::load_personality_profile(
    const std::string& profile_path
) {
    // 从文件加载个性配置
}

void PersonalizedDialogueGenerator::update_user_preferences(
    const std::string& key,
    const std::string& value
) {
    user_preferences_[key] = value;
}

std::string PersonalizedDialogueGenerator::adapt_to_user_style(
    const std::string& response
) {
    return response;
}

void PersonalizedDialogueGenerator::remember_fact(
    const std::string& key,
    const std::string& value
) {
    user_preferences_[key] = value;
}

std::string PersonalizedDialogueGenerator::recall_fact(const std::string& key) const {
    auto it = user_preferences_.find(key);
    return (it != user_preferences_.end()) ? it->second : "";
}

// EmotionalDialogueGenerator实现
EmotionalDialogueGenerator::EmotionalDialogueGenerator(
    std::shared_ptr<BaseGenerator> generator
) : generator_(generator), current_emotion_("neutral") {}

std::string EmotionalDialogueGenerator::generate_response(
    const std::string& user_input,
    const std::string& target_emotion,
    const GenerationConfig& config
) {
    current_emotion_ = target_emotion;

    std::string prompt = "[Emotion: " + target_emotion + "] " + user_input;
    auto result = generator_->generate(prompt, config);

    return result.sequences.empty() ? "I understand." : result.sequences[0];
}

std::string EmotionalDialogueGenerator::detect_emotion(const std::string& text) {
    // 简化的情感检测
    return "neutral";
}

std::string EmotionalDialogueGenerator::adjust_emotion_intensity(
    const std::string& text,
    float intensity
) {
    return text;
}

std::string EmotionalDialogueGenerator::generate_empathetic_response(
    const std::string& user_input,
    const std::string& detected_emotion
) {
    return generate_response(user_input, detected_emotion);
}

std::string EmotionalDialogueGenerator::transform_emotion(
    const std::string& text,
    const std::string& from_emotion,
    const std::string& to_emotion
) {
    std::string prompt = "Transform from " + from_emotion + " to " + to_emotion + ": " + text;
    auto result = generator_->generate(prompt);
    return result.sequences.empty() ? text : result.sequences[0];
}

// DialogueEvaluator实现
float DialogueEvaluator::evaluate_relevance(
    const std::string& response,
    const std::string& context
) {
    return 0.8f;  // 占位符
}

float DialogueEvaluator::evaluate_coherence(
    const std::vector<DialogueTurn>& dialogue
) {
    return 0.8f;  // 占位符
}

float DialogueEvaluator::evaluate_informativeness(const std::string& response) {
    return 0.7f;  // 占位符
}

float DialogueEvaluator::evaluate_fluency(const std::string& response) {
    return 0.9f;  // 占位符
}

float DialogueEvaluator::evaluate_diversity(
    const std::vector<std::string>& responses
) {
    return 0.75f;  // 占位符
}

std::unordered_map<std::string, float> DialogueEvaluator::comprehensive_evaluation(
    const std::string& response,
    const DialogueContext& context
) {
    std::unordered_map<std::string, float> metrics;
    metrics["relevance"] = 0.8f;
    metrics["coherence"] = 0.8f;
    metrics["informativeness"] = 0.7f;
    metrics["fluency"] = 0.9f;
    return metrics;
}

} // namespace nlg
} // namespace hala
