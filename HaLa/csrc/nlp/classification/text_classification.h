/**
 * HaLa NLP - Text Classification
 *
 * 文本分类：情感分析、主题分类、垃圾邮件检测、文本聚类、多标签分类
 */

#ifndef HALA_NLP_CLASSIFICATION_H
#define HALA_NLP_CLASSIFICATION_H

#include <vector>
#include <string>
#include <memory>
#include <unordered_map>

namespace hala {
namespace nlp {

// ============================================================================
// Sentiment Analysis (情感分析)
// ============================================================================

// 情感极性
enum class SentimentPolarity {
    VERY_NEGATIVE = -2,
    NEGATIVE = -1,
    NEUTRAL = 0,
    POSITIVE = 1,
    VERY_POSITIVE = 2
};

// 情感分析结果
struct SentimentResult {
    SentimentPolarity polarity;
    float confidence;
    std::unordered_map<std::string, float> aspect_sentiments;  // 方面级情感

    std::string to_string() const;
};

// 情感分析器
class SentimentAnalyzer {
public:
    SentimentAnalyzer();

    // 分析情感
    SentimentResult analyze(const std::string& text);

    // 方面级情感分析
    std::unordered_map<std::string, SentimentResult> analyze_aspects(
        const std::string& text,
        const std::vector<std::string>& aspects
    );

    void load_model(const std::string& model_path);

    // 加载情感词典
    void load_lexicon(const std::string& lexicon_path);

private:
    std::vector<float> model_weights_;
    std::unordered_map<std::string, float> sentiment_lexicon_;

    SentimentResult lexicon_based_analysis(const std::string& text);
    SentimentResult model_based_analysis(const std::string& text);
    std::vector<float> extract_features(const std::string& text);
};

// ============================================================================
// Topic Classification (主题分类)
// ============================================================================

// 主题类别
struct TopicCategory {
    std::string name;
    int id;
    std::vector<std::string> keywords;
};

// 分类结果
struct ClassificationResult {
    std::string category;
    int category_id;
    float confidence;
    std::vector<std::pair<std::string, float>> top_k_categories;

    std::string to_string() const;
};

// 主题分类器
class TopicClassifier {
public:
    TopicClassifier(int num_classes);

    // 分类
    ClassificationResult classify(const std::string& text);

    // 多标签分类
    std::vector<ClassificationResult> classify_multilabel(
        const std::string& text,
        float threshold = 0.5f
    );

    void load_model(const std::string& model_path);

    // 添加类别
    void add_category(const TopicCategory& category);

private:
    int num_classes_;
    std::vector<float> model_weights_;
    std::vector<TopicCategory> categories_;

    std::vector<float> extract_features(const std::string& text);
    std::vector<float> predict_probs(const std::vector<float>& features);
};

// ============================================================================
// Spam Detection (垃圾邮件检测)
// ============================================================================

// 垃圾邮件检测结果
struct SpamDetectionResult {
    bool is_spam;
    float spam_probability;
    std::vector<std::string> spam_indicators;

    std::string to_string() const;
};

// 垃圾邮件检测器
class SpamDetector {
public:
    SpamDetector();

    // 检测垃圾邮件
    SpamDetectionResult detect(const std::string& text);

    // 检测邮件
    SpamDetectionResult detect_email(
        const std::string& subject,
        const std::string& body,
        const std::string& sender
    );

    void load_model(const std::string& model_path);

    // 添加黑名单
    void add_blacklist(const std::vector<std::string>& spam_words);

private:
    std::vector<float> model_weights_;
    std::vector<std::string> spam_keywords_;
    std::vector<std::string> spam_patterns_;

    std::vector<float> extract_features(const std::string& text);
    std::vector<std::string> find_spam_indicators(const std::string& text);
    bool contains_spam_pattern(const std::string& text);
};

// ============================================================================
// Text Clustering (文本聚类)
// ============================================================================

// 聚类算法
enum class ClusteringAlgorithm {
    KMEANS,
    DBSCAN,
    HIERARCHICAL,
    SPECTRAL
};

// 聚类结果
struct Cluster {
    int id;
    std::vector<int> document_ids;
    std::vector<std::string> top_keywords;
    std::vector<float> centroid;
};

// 文本聚类器
class TextClusterer {
public:
    TextClusterer(ClusteringAlgorithm algorithm, int num_clusters = 5);

    // 聚类
    std::vector<Cluster> cluster(const std::vector<std::string>& texts);

    // 使用预计算的嵌入聚类
    std::vector<Cluster> cluster_embeddings(
        const std::vector<std::vector<float>>& embeddings
    );

    // 预测新文本的聚类
    int predict_cluster(const std::string& text);

    void load_model(const std::string& model_path);

private:
    ClusteringAlgorithm algorithm_;
    int num_clusters_;
    std::vector<Cluster> clusters_;

    std::vector<Cluster> kmeans_clustering(
        const std::vector<std::vector<float>>& embeddings
    );

    std::vector<Cluster> dbscan_clustering(
        const std::vector<std::vector<float>>& embeddings,
        float eps,
        int min_samples
    );

    std::vector<Cluster> hierarchical_clustering(
        const std::vector<std::vector<float>>& embeddings
    );

    std::vector<std::string> extract_top_keywords(
        const std::vector<std::string>& texts,
        int top_k = 10
    );

    float compute_distance(
        const std::vector<float>& a,
        const std::vector<float>& b
    );
};

// ============================================================================
// Multi-label Classification (多标签分类)
// ============================================================================

// 多标签分类结果
struct MultiLabelResult {
    std::vector<std::string> labels;
    std::vector<float> confidences;
    std::unordered_map<std::string, float> label_scores;

    std::string to_string() const;
};

// 多标签分类器
class MultiLabelClassifier {
public:
    MultiLabelClassifier(const std::vector<std::string>& label_names);

    // 分类
    MultiLabelResult classify(
        const std::string& text,
        float threshold = 0.5f
    );

    // 预测所有标签的概率
    std::unordered_map<std::string, float> predict_proba(const std::string& text);

    void load_model(const std::string& model_path);

private:
    std::vector<std::string> label_names_;
    int num_labels_;
    std::vector<float> model_weights_;

    std::vector<float> extract_features(const std::string& text);
    std::vector<float> sigmoid(const std::vector<float>& logits);
};

// ============================================================================
// Zero-shot Classification (零样本分类)
// ============================================================================

// 零样本分类器
class ZeroShotClassifier {
public:
    ZeroShotClassifier();

    // 分类（无需训练数据）
    ClassificationResult classify(
        const std::string& text,
        const std::vector<std::string>& candidate_labels
    );

    // 多标签零样本分类
    MultiLabelResult classify_multilabel(
        const std::string& text,
        const std::vector<std::string>& candidate_labels,
        float threshold = 0.5f
    );

    void load_model(const std::string& model_path);

private:
    std::vector<float> model_weights_;

    float compute_entailment_score(
        const std::string& text,
        const std::string& label
    );

    std::vector<float> encode_text(const std::string& text);
};

// ============================================================================
// Feature Extraction (特征提取)
// ============================================================================

// 特征提取器
class FeatureExtractor {
public:
    FeatureExtractor();

    // Bag of Words
    std::vector<float> extract_bow(
        const std::string& text,
        const std::vector<std::string>& vocabulary
    );

    // TF-IDF特征
    std::vector<float> extract_tfidf(
        const std::string& text,
        const std::unordered_map<std::string, float>& idf
    );

    // N-gram特征
    std::vector<float> extract_ngrams(
        const std::string& text,
        int n = 2
    );

    // 统计特征
    struct StatisticalFeatures {
        int word_count;
        int char_count;
        int sentence_count;
        float avg_word_length;
        float avg_sentence_length;
        int unique_words;
        float lexical_diversity;
    };

    StatisticalFeatures extract_statistical_features(const std::string& text);

private:
    std::vector<std::string> tokenize(const std::string& text);
    std::vector<std::string> generate_ngrams(
        const std::vector<std::string>& tokens,
        int n
    );
};

// ============================================================================
// Classification Metrics (分类评估指标)
// ============================================================================

// 分类评估指标
struct ClassificationMetrics {
    float accuracy;
    float precision;
    float recall;
    float f1_score;
    std::vector<std::vector<int>> confusion_matrix;
    std::unordered_map<std::string, float> per_class_f1;

    void print() const;
};

// 分类评估器
class ClassificationEvaluator {
public:
    ClassificationEvaluator();

    // 评估
    ClassificationMetrics evaluate(
        const std::vector<std::string>& predictions,
        const std::vector<std::string>& ground_truth,
        const std::vector<std::string>& class_names
    );

    // 多标签评估
    ClassificationMetrics evaluate_multilabel(
        const std::vector<std::vector<std::string>>& predictions,
        const std::vector<std::vector<std::string>>& ground_truth
    );

private:
    float compute_accuracy(
        const std::vector<std::string>& predictions,
        const std::vector<std::string>& ground_truth
    );

    std::vector<std::vector<int>> compute_confusion_matrix(
        const std::vector<std::string>& predictions,
        const std::vector<std::string>& ground_truth,
        const std::vector<std::string>& class_names
    );
};

// ============================================================================
// Active Learning (主动学习)
// ============================================================================

// 主动学习策略
enum class ActiveLearningStrategy {
    UNCERTAINTY_SAMPLING,
    QUERY_BY_COMMITTEE,
    EXPECTED_MODEL_CHANGE,
    DIVERSITY_SAMPLING
};

// 主动学习
class ActiveLearning {
public:
    ActiveLearning(ActiveLearningStrategy strategy);

    // 选择最有价值的样本进行标注
    std::vector<int> select_samples(
        const std::vector<std::string>& unlabeled_texts,
        int num_samples
    );

    // 更新模型
    void update_model(
        const std::vector<std::string>& new_texts,
        const std::vector<std::string>& new_labels
    );

    void load_model(const std::string& model_path);

private:
    ActiveLearningStrategy strategy_;
    std::vector<float> model_weights_;

    std::vector<float> compute_uncertainty(
        const std::vector<std::string>& texts
    );

    std::vector<float> compute_diversity(
        const std::vector<std::string>& texts
    );
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_CLASSIFICATION_H
