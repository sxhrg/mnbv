#pragma once

/**
 * HaLa Natural Language Generation (NLG) Module
 *
 * 完整的自然语言生成系统，提供以下功能：
 *
 * 1. 文本生成 (text_generation.h)
 *    - GPT系列模型生成
 *    - T5文本到文本生成
 *    - BART序列到序列生成
 *    - 条件生成（关键词、主题、风格）
 *    - 可控生成（长度、情感、格式）
 *
 * 2. 对话生成 (dialogue_generation.h)
 *    - 闲聊对话生成
 *    - 任务导向对话
 *    - 多轮对话管理
 *    - 个性化对话
 *    - 情感对话生成
 *
 * 3. 摘要生成 (summarization.h)
 *    - 抽取式摘要（TextRank、TF-IDF）
 *    - 生成式摘要（Seq2Seq、Transformer）
 *    - 多文档摘要
 *    - 查询导向摘要
 *    - 跨语言摘要
 *
 * 4. 机器翻译 (machine_translation.h)
 *    - 神经机器翻译（NMT）
 *    - 多语言翻译
 *    - 零样本翻译
 *    - 文档翻译
 *    - 同声传译模拟
 *
 * 5. 创意写作 (creative_writing.h)
 *    - 故事生成
 *    - 诗歌生成（俳句、十四行诗等）
 *    - 代码生成
 *    - 数据到文本转换
 *    - 风格迁移
 *
 * 核心特性：
 * - 多种解码策略（Greedy、Beam Search、Sampling、Top-K、Top-P）
 * - 灵活的生成配置
 * - 完整的评估指标
 * - 后处理和优化
 * - 与NLP模块集成
 *
 * 使用示例：
 *
 * // 文本生成
 * auto gpt = std::make_shared<GPTGenerator>();
 * gpt->load_model("models/gpt");
 * std::string text = gpt->complete_text("Once upon a time", 100);
 *
 * // 对话生成
 * ChitChatGenerator chitchat(gpt);
 * std::string response = chitchat.generate_response("Hello!");
 *
 * // 摘要生成
 * ExtractiveSummarizer summarizer;
 * std::string summary = summarizer.textrank_summarize(long_text, 3);
 *
 * // 机器翻译
 * TranslationConfig config;
 * config.source_lang = "en";
 * config.target_lang = "zh";
 * NeuralMachineTranslation nmt(gpt, config);
 * auto result = nmt.translate("Hello world");
 *
 * // 创意写作
 * StoryGenerator story_gen(gpt);
 * StoryElement elements;
 * elements.character = "a knight";
 * std::string story = story_gen.generate_story(elements);
 */

#include "nlg_core.h"
#include "text_generation.h"
#include "dialogue_generation.h"
#include "summarization.h"
#include "machine_translation.h"
#include "creative_writing.h"

namespace hala {
namespace nlg {

// 版本信息
constexpr const char* NLG_VERSION = "1.0.0";
constexpr int NLG_VERSION_MAJOR = 1;
constexpr int NLG_VERSION_MINOR = 0;
constexpr int NLG_VERSION_PATCH = 0;

// 获取版本信息
inline const char* get_version() {
    return NLG_VERSION;
}

// NLG管理器 - 统一接口
class NLGManager {
private:
    std::shared_ptr<BaseGenerator> base_generator_;
    std::shared_ptr<GPTGenerator> gpt_generator_;
    std::shared_ptr<T5Generator> t5_generator_;
    std::shared_ptr<BARTGenerator> bart_generator_;

public:
    NLGManager() {
        gpt_generator_ = std::make_shared<GPTGenerator>();
        t5_generator_ = std::make_shared<T5Generator>();
        bart_generator_ = std::make_shared<BARTGenerator>();
        base_generator_ = gpt_generator_;
    }

    // 设置默认生成器
    void set_default_generator(const std::string& type) {
        if (type == "gpt") {
            base_generator_ = gpt_generator_;
        } else if (type == "t5") {
            base_generator_ = t5_generator_;
        } else if (type == "bart") {
            base_generator_ = bart_generator_;
        }
    }

    // 获取生成器
    std::shared_ptr<BaseGenerator> get_generator() const {
        return base_generator_;
    }

    std::shared_ptr<GPTGenerator> get_gpt_generator() const {
        return gpt_generator_;
    }

    std::shared_ptr<T5Generator> get_t5_generator() const {
        return t5_generator_;
    }

    std::shared_ptr<BARTGenerator> get_bart_generator() const {
        return bart_generator_;
    }

    // 快速生成接口
    std::string generate_text(
        const std::string& prompt,
        const GenerationConfig& config = GenerationConfig()
    ) {
        auto result = base_generator_->generate(prompt, config);
        return result.sequences.empty() ? "" : result.sequences[0];
    }

    // 快速对话接口
    std::string chat(const std::string& message) {
        static ChitChatGenerator chitchat(base_generator_);
        return chitchat.generate_response(message);
    }

    // 快速摘要接口
    std::string summarize(const std::string& text) {
        AbstractiveSummarizer summarizer(base_generator_);
        return summarizer.summarize(text);
    }

    // 快速翻译接口
    std::string translate(
        const std::string& text,
        const std::string& source_lang,
        const std::string& target_lang
    ) {
        TranslationConfig config;
        config.source_lang = source_lang;
        config.target_lang = target_lang;
        NeuralMachineTranslation nmt(base_generator_, config);
        return nmt.translate(text).translation;
    }

    // 加载模型
    void load_models(const std::string& model_dir) {
        gpt_generator_->load_model(model_dir + "/gpt");
        t5_generator_->load_model(model_dir + "/t5");
        bart_generator_->load_model(model_dir + "/bart");
    }
};

} // namespace nlg
} // namespace hala
