/**
 * HaLa NLP - Multilingual Support
 *
 * 多语言支持：中文、英文等多语言处理
 */

#ifndef HALA_NLP_MULTILINGUAL_H
#define HALA_NLP_MULTILINGUAL_H

#include <vector>
#include <string>
#include <memory>
#include <unordered_map>

namespace hala {
namespace nlp {

// 支持的语言
enum class Language {
    ENGLISH,
    CHINESE,
    JAPANESE,
    KOREAN,
    FRENCH,
    GERMAN,
    SPANISH,
    RUSSIAN,
    ARABIC,
    AUTO_DETECT
};

// 语言检测
class LanguageDetector {
public:
    LanguageDetector();

    // 检测语言
    Language detect(const std::string& text);

    // 检测语言并返回置信度
    std::vector<std::pair<Language, float>> detect_with_confidence(
        const std::string& text,
        int top_k = 3
    );

    void load_model(const std::string& model_path);

private:
    std::vector<float> model_weights_;

    std::vector<float> extract_language_features(const std::string& text);
    bool is_chinese_char(char32_t c);
    bool is_japanese_char(char32_t c);
    bool is_korean_char(char32_t c);
};

// 多语言分词器
class MultilingualTokenizer {
public:
    MultilingualTokenizer();

    // 分词
    std::vector<std::string> tokenize(
        const std::string& text,
        Language lang = Language::AUTO_DETECT
    );

    // 中文分词
    std::vector<std::string> tokenize_chinese(const std::string& text);

    // 日文分词
    std::vector<std::string> tokenize_japanese(const std::string& text);

    // 加载词典
    void load_dictionary(Language lang, const std::string& dict_path);

private:
    std::unique_ptr<LanguageDetector> lang_detector_;
    std::unordered_map<Language, std::vector<std::string>> dictionaries_;

    std::vector<std::string> word_segmentation(
        const std::string& text,
        const std::vector<std::string>& dictionary
    );
};

// 多语言嵌入
class MultilingualEmbedding {
public:
    MultilingualEmbedding(int embedding_dim);

    // 获取词嵌入
    std::vector<float> get_embedding(
        const std::string& word,
        Language lang = Language::AUTO_DETECT
    );

    // 获取句子嵌入
    std::vector<float> get_sentence_embedding(
        const std::string& sentence,
        Language lang = Language::AUTO_DETECT
    );

    // 加载多语言嵌入模型
    void load_model(const std::string& model_path);

    // 跨语言相似度
    float cross_lingual_similarity(
        const std::string& text1,
        Language lang1,
        const std::string& text2,
        Language lang2
    );

private:
    int embedding_dim_;
    std::unordered_map<std::string, std::vector<float>> embeddings_;
    std::unique_ptr<LanguageDetector> lang_detector_;

    std::vector<float> encode_text(const std::string& text, Language lang);
};

// 多语言BERT
class MultilingualBERT {
public:
    MultilingualBERT();

    // 编码文本（支持多语言）
    std::vector<float> encode(
        const std::string& text,
        Language lang = Language::AUTO_DETECT
    );

    // 跨语言检索
    std::vector<std::pair<std::string, float>> cross_lingual_search(
        const std::string& query,
        Language query_lang,
        const std::vector<std::string>& documents,
        const std::vector<Language>& doc_langs,
        int top_k = 10
    );

    void load_model(const std::string& model_path);

private:
    std::vector<float> model_weights_;
    std::unique_ptr<MultilingualTokenizer> tokenizer_;
};

// 语言转换工具
class LanguageConverter {
public:
    LanguageConverter();

    // 简繁转换
    std::string simplified_to_traditional(const std::string& text);
    std::string traditional_to_simplified(const std::string& text);

    // 全角半角转换
    std::string fullwidth_to_halfwidth(const std::string& text);
    std::string halfwidth_to_fullwidth(const std::string& text);

    // 拼音转换
    std::vector<std::string> chinese_to_pinyin(const std::string& text);

    void load_conversion_tables(const std::string& data_dir);

private:
    std::unordered_map<char32_t, char32_t> simp_to_trad_;
    std::unordered_map<char32_t, char32_t> trad_to_simp_;
    std::unordered_map<char32_t, std::string> char_to_pinyin_;
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_MULTILINGUAL_H
