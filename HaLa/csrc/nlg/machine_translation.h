#pragma once

#include "nlg_core.h"
#include <memory>
#include <vector>
#include <string>

namespace hala {
namespace nlg {

// 翻译配置
struct TranslationConfig {
    std::string source_lang;
    std::string target_lang;
    int beam_size = 5;
    float length_penalty = 1.0f;
    bool use_cache = true;
    bool preserve_formatting = true;
};

// 翻译结果
struct TranslationResult {
    std::string translation;
    float score;
    std::vector<std::string> alternatives;
    std::vector<float> attention_weights;
    std::unordered_map<std::string, float> metrics;
};

// 神经机器翻译
class NeuralMachineTranslation {
private:
    std::shared_ptr<BaseGenerator> generator_;
    TranslationConfig config_;

public:
    NeuralMachineTranslation(
        std::shared_ptr<BaseGenerator> generator,
        const TranslationConfig& config
    );

    TranslationResult translate(const std::string& text);

    std::vector<TranslationResult> batch_translate(
        const std::vector<std::string>& texts
    );

    // Transformer翻译
    std::string transformer_translate(const std::string& text);

    // 注意力机制翻译
    TranslationResult attention_based_translate(const std::string& text);

    // 带对齐的翻译
    std::pair<std::string, std::vector<std::pair<int, int>>> translate_with_alignment(
        const std::string& text
    );

    void set_source_language(const std::string& lang);
    void set_target_language(const std::string& lang);
};

// 多语言翻译器
class MultilingualTranslator {
private:
    std::shared_ptr<BaseGenerator> generator_;
    std::vector<std::string> supported_languages_;

public:
    MultilingualTranslator(std::shared_ptr<BaseGenerator> generator);

    TranslationResult translate(
        const std::string& text,
        const std::string& source_lang,
        const std::string& target_lang
    );

    // 多目标翻译
    std::unordered_map<std::string, std::string> translate_to_multiple(
        const std::string& text,
        const std::string& source_lang,
        const std::vector<std::string>& target_langs
    );

    // 语言检测
    std::string detect_language(const std::string& text);

    // 自动翻译（自动检测源语言）
    TranslationResult auto_translate(
        const std::string& text,
        const std::string& target_lang
    );

    std::vector<std::string> get_supported_languages() const;
    bool is_language_supported(const std::string& lang) const;
};

// 零样本翻译器
class ZeroShotTranslator {
private:
    std::shared_ptr<BaseGenerator> generator_;

public:
    ZeroShotTranslator(std::shared_ptr<BaseGenerator> generator);

    TranslationResult translate(
        const std::string& text,
        const std::string& source_lang,
        const std::string& target_lang
    );

    // 通过枢轴语言翻译
    std::string pivot_translate(
        const std::string& text,
        const std::string& source_lang,
        const std::string& pivot_lang,
        const std::string& target_lang
    );

    // 多枢轴翻译
    std::string multi_pivot_translate(
        const std::string& text,
        const std::string& source_lang,
        const std::vector<std::string>& pivot_langs,
        const std::string& target_lang
    );
};

// 文档翻译器
class DocumentTranslator {
private:
    std::shared_ptr<NeuralMachineTranslation> nmt_;

public:
    DocumentTranslator(std::shared_ptr<NeuralMachineTranslation> nmt);

    std::string translate_document(
        const std::string& document,
        const TranslationConfig& config
    );

    // 段落级翻译
    std::vector<std::string> translate_paragraphs(
        const std::vector<std::string>& paragraphs
    );

    // 保持格式的翻译
    std::string translate_with_formatting(const std::string& document);

    // 上下文感知翻译
    std::string context_aware_translate(const std::string& document);

    // 术语一致性翻译
    std::string terminology_consistent_translate(
        const std::string& document,
        const std::unordered_map<std::string, std::string>& glossary
    );
};

// 同声传译模拟器
class SimultaneousTranslator {
private:
    std::shared_ptr<NeuralMachineTranslation> nmt_;
    std::vector<std::string> buffer_;
    int wait_k_;  // wait-k策略

public:
    SimultaneousTranslator(
        std::shared_ptr<NeuralMachineTranslation> nmt,
        int wait_k = 3
    );

    // 增量翻译
    std::string translate_incremental(const std::string& new_input);

    // 流式翻译
    void start_streaming();
    std::string process_chunk(const std::string& chunk);
    std::string finish_streaming();

    // Wait-k策略
    void set_wait_k(int k);
    int get_wait_k() const { return wait_k_; }

    void reset();
};

// 交互式翻译
class InteractiveTranslator {
private:
    std::shared_ptr<NeuralMachineTranslation> nmt_;
    std::string current_source_;
    std::string current_translation_;

public:
    InteractiveTranslator(std::shared_ptr<NeuralMachineTranslation> nmt);

    // 初始翻译
    std::string initial_translate(const std::string& text);

    // 后编辑
    std::string post_edit(
        const std::string& edited_prefix,
        const std::string& remaining_source
    );

    // 约束翻译
    std::string constrained_translate(
        const std::string& text,
        const std::vector<std::string>& constraints
    );

    // 建议替代翻译
    std::vector<std::string> suggest_alternatives(
        const std::string& segment
    );
};

// 翻译质量评估
class TranslationQualityEstimator {
public:
    // BLEU评分
    static float calculate_bleu(
        const std::string& translation,
        const std::vector<std::string>& references
    );

    // METEOR评分
    static float calculate_meteor(
        const std::string& translation,
        const std::string& reference
    );

    // TER评分
    static float calculate_ter(
        const std::string& translation,
        const std::string& reference
    );

    // COMET评分
    static float calculate_comet(
        const std::string& source,
        const std::string& translation,
        const std::string& reference
    );

    // 无参考质量评估
    static float estimate_quality_without_reference(
        const std::string& source,
        const std::string& translation
    );

    // 流畅度评分
    static float evaluate_fluency(const std::string& translation);

    // 充分性评分
    static float evaluate_adequacy(
        const std::string& source,
        const std::string& translation
    );
};

// 翻译后处理
class TranslationPostProcessor {
public:
    // 去除重复
    static std::string remove_repetitions(const std::string& translation);

    // 大小写修正
    static std::string fix_capitalization(const std::string& translation);

    // 标点修正
    static std::string fix_punctuation(const std::string& translation);

    // 数字格式化
    static std::string format_numbers(
        const std::string& translation,
        const std::string& target_locale
    );

    // 术语替换
    static std::string apply_glossary(
        const std::string& translation,
        const std::unordered_map<std::string, std::string>& glossary
    );

    // 格式恢复
    static std::string restore_formatting(
        const std::string& translation,
        const std::string& source
    );
};

// 翻译记忆
class TranslationMemory {
private:
    std::vector<std::pair<std::string, std::string>> memory_;

public:
    TranslationMemory();

    void add_translation(
        const std::string& source,
        const std::string& target
    );

    std::string lookup(const std::string& source, float threshold = 0.9f);

    std::vector<std::pair<std::string, float>> fuzzy_match(
        const std::string& source,
        int top_k = 5
    );

    void load_from_file(const std::string& file_path);
    void save_to_file(const std::string& file_path) const;

    void clear();
    size_t size() const { return memory_.size(); }
};

} // namespace nlg
} // namespace hala
