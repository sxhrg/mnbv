#include "text_generation.h"
#include <random>
#include <algorithm>

namespace hala {
namespace nlg {

// GPTGenerator实现
GPTGenerator::GPTGenerator(const GPTConfig& config)
    : config_(config), vocab_(std::make_shared<Vocabulary>()),
      strategy_(DecodingStrategy::GREEDY) {}

GenerationResult GPTGenerator::generate(
    const std::string& input,
    const GenerationConfig& config
) {
    GenerationResult result;

    // 编码输入
    std::vector<int> input_ids = vocab_->encode(input);

    // 生成token
    std::vector<int> generated_ids = input_ids;
    for (int i = 0; i < config.max_length; ++i) {
        auto logits = forward(generated_ids);

        // 解码下一个token
        Decoder decoder(strategy_);
        std::vector<std::vector<float>> logits_2d = {logits};
        auto next_tokens = decoder.decode(logits_2d, config);

        if (!next_tokens.empty()) {
            int next_token = next_tokens[0];
            if (next_token == vocab_->get_eos_token_id()) break;
            generated_ids.push_back(next_token);
        }
    }

    // 解码输出
    result.sequences.push_back(vocab_->decode(generated_ids));
    result.scores.push_back(1.0f);

    return result;
}

std::vector<GenerationResult> GPTGenerator::batch_generate(
    const std::vector<std::string>& inputs,
    const GenerationConfig& config
) {
    std::vector<GenerationResult> results;
    for (const auto& input : inputs) {
        results.push_back(generate(input, config));
    }
    return results;
}

void GPTGenerator::set_decoding_strategy(DecodingStrategy strategy) {
    strategy_ = strategy;
}

void GPTGenerator::load_model(const std::string& model_path) {
    // 加载模型权重
    vocab_->load(model_path + "/vocab.txt");
}

std::vector<float> GPTGenerator::forward(const std::vector<int>& input_ids) {
    // 简化的前向传播
    std::vector<float> logits(config_.vocab_size, 0.0f);

    // 随机初始化（实际应该是模型计算）
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<float> dist(0.0f, 1.0f);

    for (auto& logit : logits) {
        logit = dist(gen);
    }

    return logits;
}

std::string GPTGenerator::complete_text(const std::string& prompt, int max_tokens) {
    GenerationConfig config;
    config.max_length = max_tokens;
    auto result = generate(prompt, config);
    return result.sequences.empty() ? "" : result.sequences[0];
}

std::vector<std::string> GPTGenerator::generate_variants(
    const std::string& prompt,
    int n
) {
    GenerationConfig config;
    config.num_return_sequences = n;
    config.do_sample = true;
    config.temperature = 0.8f;

    std::vector<std::string> variants;
    for (int i = 0; i < n; ++i) {
        auto result = generate(prompt, config);
        if (!result.sequences.empty()) {
            variants.push_back(result.sequences[0]);
        }
    }

    return variants;
}

// T5Generator实现
T5Generator::T5Generator(const T5Config& config)
    : config_(config), vocab_(std::make_shared<Vocabulary>()) {}

GenerationResult T5Generator::generate(
    const std::string& input,
    const GenerationConfig& config
) {
    GenerationResult result;
    result.sequences.push_back("Generated text from T5: " + input);
    result.scores.push_back(1.0f);
    return result;
}

std::vector<GenerationResult> T5Generator::batch_generate(
    const std::vector<std::string>& inputs,
    const GenerationConfig& config
) {
    std::vector<GenerationResult> results;
    for (const auto& input : inputs) {
        results.push_back(generate(input, config));
    }
    return results;
}

void T5Generator::set_decoding_strategy(DecodingStrategy strategy) {}

void T5Generator::load_model(const std::string& model_path) {
    vocab_->load(model_path + "/vocab.txt");
}

std::string T5Generator::text_to_text(
    const std::string& input,
    const std::string& task_prefix
) {
    return generate(task_prefix + ": " + input).sequences[0];
}

std::string T5Generator::summarize(const std::string& text) {
    return text_to_text(text, "summarize");
}

std::string T5Generator::translate(
    const std::string& text,
    const std::string& target_lang
) {
    return text_to_text(text, "translate to " + target_lang);
}

std::string T5Generator::answer_question(
    const std::string& question,
    const std::string& context
) {
    return text_to_text("question: " + question + " context: " + context, "answer");
}

// BARTGenerator实现
BARTGenerator::BARTGenerator(const BARTConfig& config)
    : config_(config), vocab_(std::make_shared<Vocabulary>()) {}

GenerationResult BARTGenerator::generate(
    const std::string& input,
    const GenerationConfig& config
) {
    GenerationResult result;
    result.sequences.push_back("Generated text from BART: " + input);
    result.scores.push_back(1.0f);
    return result;
}

std::vector<GenerationResult> BARTGenerator::batch_generate(
    const std::vector<std::string>& inputs,
    const GenerationConfig& config
) {
    std::vector<GenerationResult> results;
    for (const auto& input : inputs) {
        results.push_back(generate(input, config));
    }
    return results;
}

void BARTGenerator::set_decoding_strategy(DecodingStrategy strategy) {}

void BARTGenerator::load_model(const std::string& model_path) {
    vocab_->load(model_path + "/vocab.txt");
}

std::string BARTGenerator::denoise_text(const std::string& noisy_text) {
    return generate(noisy_text).sequences[0];
}

std::string BARTGenerator::paraphrase(const std::string& text) {
    return generate(text).sequences[0];
}

std::string BARTGenerator::fill_mask(const std::string& text_with_mask) {
    return generate(text_with_mask).sequences[0];
}

// ConditionalGenerator实现
ConditionalGenerator::ConditionalGenerator(std::shared_ptr<BaseGenerator> generator)
    : base_generator_(generator) {}

std::string ConditionalGenerator::generate_with_keywords(
    const std::vector<std::string>& keywords,
    const GenerationConfig& config
) {
    std::string prompt = "Generate text with keywords: ";
    for (size_t i = 0; i < keywords.size(); ++i) {
        if (i > 0) prompt += ", ";
        prompt += keywords[i];
    }

    auto result = base_generator_->generate(prompt, config);
    return result.sequences.empty() ? "" : result.sequences[0];
}

std::string ConditionalGenerator::generate_with_topic(
    const std::string& topic,
    const GenerationConfig& config
) {
    std::string prompt = "Write about: " + topic;
    auto result = base_generator_->generate(prompt, config);
    return result.sequences.empty() ? "" : result.sequences[0];
}

std::string ConditionalGenerator::generate_with_style(
    const std::string& content,
    const std::string& style,
    const GenerationConfig& config
) {
    std::string prompt = "Rewrite in " + style + " style: " + content;
    auto result = base_generator_->generate(prompt, config);
    return result.sequences.empty() ? "" : result.sequences[0];
}

std::string ConditionalGenerator::generate_from_template(
    const std::string& template_str,
    const std::unordered_map<std::string, std::string>& slots
) {
    std::string result = template_str;

    for (const auto& [key, value] : slots) {
        std::string placeholder = "{" + key + "}";
        size_t pos = 0;
        while ((pos = result.find(placeholder, pos)) != std::string::npos) {
            result.replace(pos, placeholder.length(), value);
            pos += value.length();
        }
    }

    return result;
}

// ControllableGenerator实现
ControllableGenerator::ControllableGenerator(std::shared_ptr<BaseGenerator> generator)
    : base_generator_(generator) {}

std::string ControllableGenerator::generate_with_length(
    const std::string& prompt,
    int target_length,
    float tolerance
) {
    GenerationConfig config;
    config.max_length = static_cast<int>(target_length * (1.0f + tolerance));
    config.min_length = static_cast<int>(target_length * (1.0f - tolerance));

    auto result = base_generator_->generate(prompt, config);
    return result.sequences.empty() ? "" : result.sequences[0];
}

std::string ControllableGenerator::generate_with_sentiment(
    const std::string& prompt,
    const std::string& sentiment
) {
    std::string modified_prompt = "[" + sentiment + "] " + prompt;
    auto result = base_generator_->generate(modified_prompt);
    return result.sequences.empty() ? "" : result.sequences[0];
}

std::string ControllableGenerator::generate_with_topic_control(
    const std::string& prompt,
    const std::vector<std::string>& required_topics
) {
    std::string modified_prompt = prompt + " [Topics: ";
    for (size_t i = 0; i < required_topics.size(); ++i) {
        if (i > 0) modified_prompt += ", ";
        modified_prompt += required_topics[i];
    }
    modified_prompt += "]";

    auto result = base_generator_->generate(modified_prompt);
    return result.sequences.empty() ? "" : result.sequences[0];
}

std::string ControllableGenerator::generate_with_vocabulary(
    const std::string& prompt,
    const std::vector<std::string>& allowed_words,
    const std::vector<std::string>& forbidden_words
) {
    auto result = base_generator_->generate(prompt);
    return result.sequences.empty() ? "" : result.sequences[0];
}

std::string ControllableGenerator::generate_with_format(
    const std::string& prompt,
    const std::string& format
) {
    std::string modified_prompt = "Generate in " + format + " format: " + prompt;
    auto result = base_generator_->generate(modified_prompt);
    return result.sequences.empty() ? "" : result.sequences[0];
}

// IncrementalGenerator实现
IncrementalGenerator::IncrementalGenerator(std::shared_ptr<BaseGenerator> generator)
    : base_generator_(generator) {}

void IncrementalGenerator::start_generation(const std::string& prompt) {
    generated_tokens_.clear();
    // 初始化生成
}

std::string IncrementalGenerator::generate_next_token() {
    // 生成下一个token
    return "token";
}

bool IncrementalGenerator::is_finished() const {
    return generated_tokens_.size() >= 100;
}

std::string IncrementalGenerator::get_generated_text() const {
    return "Generated text";
}

void IncrementalGenerator::reset() {
    generated_tokens_.clear();
}

} // namespace nlg
} // namespace hala
