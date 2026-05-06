#pragma once

#include "nlg_core.h"
#include <memory>
#include <vector>
#include <string>
#include <set>

namespace hala {
namespace nlg {

// 摘要类型
enum class SummaryType {
    EXTRACTIVE,
    ABSTRACTIVE,
    HYBRID
};

// 摘要配置
struct SummarizationConfig {
    SummaryType type = SummaryType::ABSTRACTIVE;
    int max_summary_length = 150;
    int min_summary_length = 30;
    float compression_ratio = 0.3f;
    bool preserve_key_sentences = true;
    bool include_keywords = false;
};

// 句子评分
struct SentenceScore {
    std::string sentence;
    float score;
    int position;
    std::vector<std::string> keywords;
};

// 抽取式摘要生成器
class ExtractiveSummarizer {
private:
    std::vector<float> sentence_scores_;

public:
    ExtractiveSummarizer();

    std::string summarize(
        const std::string& text,
        const SummarizationConfig& config = SummarizationConfig()
    );

    // 基于TextRank的摘要
    std::string textrank_summarize(
        const std::string& text,
        int num_sentences = 3
    );

    // 基于TF-IDF的摘要
    std::string tfidf_summarize(
        const std::string& text,
        int num_sentences = 3
    );

    // 基于位置的摘要
    std::string position_based_summarize(
        const std::string& text,
        int num_sentences = 3
    );

    // 句子评分
    std::vector<SentenceScore> score_sentences(const std::string& text);

    // 选择关键句子
    std::vector<std::string> select_key_sentences(
        const std::string& text,
        int n
    );
};

// 生成式摘要生成器
class AbstractiveSummarizer {
private:
    std::shared_ptr<BaseGenerator> generator_;

public:
    AbstractiveSummarizer(std::shared_ptr<BaseGenerator> generator);

    std::string summarize(
        const std::string& text,
        const SummarizationConfig& config = SummarizationConfig()
    );

    // 基于Seq2Seq的摘要
    std::string seq2seq_summarize(
        const std::string& text,
        int max_length = 150
    );

    // 基于Transformer的摘要
    std::string transformer_summarize(
        const std::string& text,
        int max_length = 150
    );

    // 带关键词的摘要
    std::string keyword_guided_summarize(
        const std::string& text,
        const std::vector<std::string>& keywords
    );

    // 分层摘要
    std::string hierarchical_summarize(
        const std::string& text,
        int num_levels = 2
    );
};

// 多文档摘要生成器
class MultiDocumentSummarizer {
private:
    std::shared_ptr<BaseGenerator> generator_;
    std::shared_ptr<ExtractiveSummarizer> extractive_summarizer_;

public:
    MultiDocumentSummarizer(std::shared_ptr<BaseGenerator> generator);

    std::string summarize(
        const std::vector<std::string>& documents,
        const SummarizationConfig& config = SummarizationConfig()
    );

    // 聚类后摘要
    std::string cluster_based_summarize(
        const std::vector<std::string>& documents
    );

    // 图方法摘要
    std::string graph_based_summarize(
        const std::vector<std::string>& documents
    );

    // 去重摘要
    std::string deduplicated_summarize(
        const std::vector<std::string>& documents
    );

    // 时间线摘要
    std::string timeline_summarize(
        const std::vector<std::string>& documents,
        const std::vector<std::string>& timestamps
    );

    // 主题摘要
    std::unordered_map<std::string, std::string> topic_based_summarize(
        const std::vector<std::string>& documents
    );
};

// 查询导向摘要生成器
class QueryFocusedSummarizer {
private:
    std::shared_ptr<BaseGenerator> generator_;

public:
    QueryFocusedSummarizer(std::shared_ptr<BaseGenerator> generator);

    std::string summarize(
        const std::string& text,
        const std::string& query,
        const SummarizationConfig& config = SummarizationConfig()
    );

    // 相关性评分
    float calculate_relevance(
        const std::string& sentence,
        const std::string& query
    );

    // 查询扩展
    std::vector<std::string> expand_query(const std::string& query);

    // 答案导向摘要
    std::string answer_focused_summarize(
        const std::string& text,
        const std::string& question
    );

    // 多查询摘要
    std::string multi_query_summarize(
        const std::string& text,
        const std::vector<std::string>& queries
    );
};

// 跨语言摘要生成器
class CrossLingualSummarizer {
private:
    std::shared_ptr<BaseGenerator> generator_;
    std::string source_lang_;
    std::string target_lang_;

public:
    CrossLingualSummarizer(
        std::shared_ptr<BaseGenerator> generator,
        const std::string& source_lang,
        const std::string& target_lang
    );

    std::string summarize(
        const std::string& text,
        const SummarizationConfig& config = SummarizationConfig()
    );

    // 翻译后摘要
    std::string translate_then_summarize(const std::string& text);

    // 摘要后翻译
    std::string summarize_then_translate(const std::string& text);

    // 联合摘要翻译
    std::string joint_summarize_translate(const std::string& text);

    // 多语言摘要
    std::unordered_map<std::string, std::string> multilingual_summarize(
        const std::string& text,
        const std::vector<std::string>& target_languages
    );
};

// 混合摘要生成器
class HybridSummarizer {
private:
    std::shared_ptr<ExtractiveSummarizer> extractive_;
    std::shared_ptr<AbstractiveSummarizer> abstractive_;

public:
    HybridSummarizer(
        std::shared_ptr<ExtractiveSummarizer> extractive,
        std::shared_ptr<AbstractiveSummarizer> abstractive
    );

    std::string summarize(
        const std::string& text,
        const SummarizationConfig& config = SummarizationConfig()
    );

    // 两阶段摘要
    std::string two_stage_summarize(const std::string& text);

    // 融合摘要
    std::string fusion_summarize(const std::string& text);

    // 重排序摘要
    std::string reranking_summarize(const std::string& text);
};

// 摘要评估
class SummarizationEvaluator {
public:
    // ROUGE评分
    static std::unordered_map<std::string, float> calculate_rouge(
        const std::string& summary,
        const std::string& reference
    );

    // BLEU评分
    static float calculate_bleu(
        const std::string& summary,
        const std::string& reference
    );

    // 覆盖率
    static float calculate_coverage(
        const std::string& summary,
        const std::string& source
    );

    // 压缩率
    static float calculate_compression_ratio(
        const std::string& summary,
        const std::string& source
    );

    // 信息密度
    static float calculate_information_density(const std::string& summary);

    // 可读性
    static float calculate_readability(const std::string& summary);

    // 连贯性
    static float calculate_coherence(const std::string& summary);

    // 综合评估
    static std::unordered_map<std::string, float> comprehensive_evaluation(
        const std::string& summary,
        const std::string& source,
        const std::string& reference = ""
    );
};

// 摘要后处理
class SummaryPostProcessor {
public:
    // 去除冗余
    static std::string remove_redundancy(const std::string& summary);

    // 句子重排序
    static std::string reorder_sentences(const std::string& summary);

    // 添加连接词
    static std::string add_connectives(const std::string& summary);

    // 格式化
    static std::string format_summary(const std::string& summary);

    // 长度调整
    static std::string adjust_length(
        const std::string& summary,
        int target_length
    );
};

} // namespace nlg
} // namespace hala
