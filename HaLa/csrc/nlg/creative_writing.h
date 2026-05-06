#pragma once

#include "nlg_core.h"
#include <memory>
#include <vector>
#include <string>

namespace hala {
namespace nlg {

// 故事元素
struct StoryElement {
    std::string character;
    std::string setting;
    std::string plot;
    std::string conflict;
    std::string resolution;
};

// 故事生成器
class StoryGenerator {
private:
    std::shared_ptr<BaseGenerator> generator_;

public:
    StoryGenerator(std::shared_ptr<BaseGenerator> generator);

    std::string generate_story(
        const StoryElement& elements,
        const GenerationConfig& config = GenerationConfig()
    );

    // 基于提示的故事生成
    std::string generate_from_prompt(const std::string& prompt);

    // 基于关键词的故事生成
    std::string generate_from_keywords(
        const std::vector<std::string>& keywords
    );

    // 续写故事
    std::string continue_story(const std::string& beginning);

    // 交互式故事生成
    std::string interactive_story(
        const std::string& current_story,
        const std::string& user_choice
    );

    // 多结局故事
    std::vector<std::string> generate_multiple_endings(
        const std::string& story_beginning,
        int num_endings = 3
    );

    // 故事大纲生成
    std::vector<std::string> generate_outline(const std::string& theme);
};

// 诗歌类型
enum class PoetryType {
    HAIKU,
    SONNET,
    FREE_VERSE,
    LIMERICK,
    ACROSTIC,
    RHYMING
};

// 诗歌生成器
class PoetryGenerator {
private:
    std::shared_ptr<BaseGenerator> generator_;

public:
    PoetryGenerator(std::shared_ptr<BaseGenerator> generator);

    std::string generate_poem(
        const std::string& theme,
        PoetryType type = PoetryType::FREE_VERSE,
        const GenerationConfig& config = GenerationConfig()
    );

    // 俳句生成
    std::string generate_haiku(const std::string& theme);

    // 十四行诗生成
    std::string generate_sonnet(const std::string& theme);

    // 自由诗生成
    std::string generate_free_verse(const std::string& theme);

    // 押韵诗生成
    std::string generate_rhyming_poem(
        const std::string& theme,
        const std::string& rhyme_scheme = "ABAB"
    );

    // 藏头诗生成
    std::string generate_acrostic(const std::string& word);

    // 诗歌续写
    std::string continue_poem(const std::string& beginning);
};

// 代码生成配置
struct CodeGenerationConfig {
    std::string language;
    std::string style;  // "functional", "oop", "procedural"
    bool add_comments = true;
    bool add_docstrings = true;
    bool add_type_hints = true;
};

// 代码生成器
class CodeGenerator {
private:
    std::shared_ptr<BaseGenerator> generator_;

public:
    CodeGenerator(std::shared_ptr<BaseGenerator> generator);

    std::string generate_code(
        const std::string& description,
        const CodeGenerationConfig& config
    );

    // 函数生成
    std::string generate_function(
        const std::string& function_description,
        const std::string& language
    );

    // 类生成
    std::string generate_class(
        const std::string& class_description,
        const std::string& language
    );

    // 代码补全
    std::string complete_code(
        const std::string& partial_code,
        const std::string& language
    );

    // 代码翻译
    std::string translate_code(
        const std::string& code,
        const std::string& from_language,
        const std::string& to_language
    );

    // 代码注释生成
    std::string generate_comments(
        const std::string& code,
        const std::string& language
    );

    // 文档字符串生成
    std::string generate_docstring(
        const std::string& function_signature,
        const std::string& language
    );

    // 单元测试生成
    std::string generate_unit_tests(
        const std::string& code,
        const std::string& language
    );
};

// 数据到文本生成器
class DataToTextGenerator {
private:
    std::shared_ptr<BaseGenerator> generator_;

public:
    DataToTextGenerator(std::shared_ptr<BaseGenerator> generator);

    std::string generate_from_data(
        const std::unordered_map<std::string, std::string>& data,
        const std::string& template_type = "default"
    );

    // 表格到文本
    std::string table_to_text(
        const std::vector<std::vector<std::string>>& table,
        const std::vector<std::string>& headers
    );

    // 图表描述生成
    std::string describe_chart(
        const std::string& chart_type,
        const std::vector<float>& data,
        const std::vector<std::string>& labels
    );

    // 统计数据描述
    std::string describe_statistics(
        const std::unordered_map<std::string, float>& stats
    );

    // 时间序列描述
    std::string describe_time_series(
        const std::vector<float>& values,
        const std::vector<std::string>& timestamps
    );

    // 结构化数据到自然语言
    std::string structured_to_natural(
        const std::string& json_data
    );
};

// 风格迁移配置
struct StyleTransferConfig {
    std::string source_style;
    std::string target_style;
    float style_strength = 1.0f;
    bool preserve_content = true;
};

// 风格迁移生成器
class StyleTransferGenerator {
private:
    std::shared_ptr<BaseGenerator> generator_;

public:
    StyleTransferGenerator(std::shared_ptr<BaseGenerator> generator);

    std::string transfer_style(
        const std::string& text,
        const StyleTransferConfig& config
    );

    // 正式/非正式转换
    std::string formalize(const std::string& text);
    std::string informalize(const std::string& text);

    // 简化/复杂化
    std::string simplify(const std::string& text);
    std::string complexify(const std::string& text);

    // 情感风格转换
    std::string change_sentiment(
        const std::string& text,
        const std::string& target_sentiment
    );

    // 作者风格模仿
    std::string mimic_author_style(
        const std::string& text,
        const std::string& author_name
    );

    // 时代风格转换
    std::string change_era_style(
        const std::string& text,
        const std::string& target_era
    );

    // 领域风格转换
    std::string change_domain_style(
        const std::string& text,
        const std::string& target_domain
    );
};

// 创意写作助手
class CreativeWritingAssistant {
private:
    std::shared_ptr<BaseGenerator> generator_;

public:
    CreativeWritingAssistant(std::shared_ptr<BaseGenerator> generator);

    // 头脑风暴
    std::vector<std::string> brainstorm_ideas(
        const std::string& topic,
        int num_ideas = 10
    );

    // 标题生成
    std::vector<std::string> generate_titles(
        const std::string& content,
        int num_titles = 5
    );

    // 开场白生成
    std::vector<std::string> generate_openings(
        const std::string& topic,
        int num_openings = 3
    );

    // 结尾生成
    std::vector<std::string> generate_endings(
        const std::string& story,
        int num_endings = 3
    );

    // 角色生成
    std::string generate_character(
        const std::string& character_type
    );

    // 对话生成
    std::string generate_dialogue(
        const std::string& character1,
        const std::string& character2,
        const std::string& situation
    );

    // 场景描述
    std::string describe_scene(
        const std::string& location,
        const std::string& mood
    );

    // 写作建议
    std::vector<std::string> suggest_improvements(
        const std::string& text
    );
};

// 模板生成器
class TemplateGenerator {
private:
    std::shared_ptr<BaseGenerator> generator_;
    std::unordered_map<std::string, std::string> templates_;

public:
    TemplateGenerator(std::shared_ptr<BaseGenerator> generator);

    std::string generate_from_template(
        const std::string& template_name,
        const std::unordered_map<std::string, std::string>& slots
    );

    // 添加模板
    void add_template(
        const std::string& name,
        const std::string& template_str
    );

    // 邮件模板
    std::string generate_email(
        const std::string& purpose,
        const std::unordered_map<std::string, std::string>& details
    );

    // 报告模板
    std::string generate_report(
        const std::string& report_type,
        const std::unordered_map<std::string, std::string>& data
    );

    // 文章模板
    std::string generate_article(
        const std::string& topic,
        const std::vector<std::string>& key_points
    );

    std::vector<std::string> list_templates() const;
};

// 创意评估
class CreativityEvaluator {
public:
    // 新颖性评分
    static float evaluate_novelty(const std::string& text);

    // 多样性评分
    static float evaluate_diversity(
        const std::vector<std::string>& texts
    );

    // 连贯性评分
    static float evaluate_coherence(const std::string& text);

    // 创意性评分
    static float evaluate_creativity(const std::string& text);

    // 可读性评分
    static float evaluate_readability(const std::string& text);

    // 综合评估
    static std::unordered_map<std::string, float> comprehensive_evaluation(
        const std::string& text
    );
};

} // namespace nlg
} // namespace hala
