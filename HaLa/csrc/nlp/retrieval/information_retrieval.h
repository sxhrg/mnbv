/**
 * HaLa NLP - Information Retrieval
 *
 * 信息检索：TF-IDF、BM25、语义搜索、文档排序、查询扩展
 */

#ifndef HALA_NLP_RETRIEVAL_H
#define HALA_NLP_RETRIEVAL_H

#include <vector>
#include <string>
#include <memory>
#include <unordered_map>

namespace hala {
namespace nlp {

// ============================================================================
// TF-IDF
// ============================================================================

// 文档
struct Document {
    std::string id;
    std::string text;
    std::vector<std::string> tokens;
    std::unordered_map<std::string, int> term_frequency;
};

// TF-IDF模型
class TFIDFModel {
public:
    TFIDFModel();

    // 添加文档
    void add_document(const std::string& doc_id, const std::string& text);

    // 构建索引
    void build_index();

    // 计算TF-IDF
    std::unordered_map<std::string, float> compute_tfidf(const Document& doc);

    // 搜索
    std::vector<std::pair<std::string, float>> search(
        const std::string& query,
        int top_k = 10
    );

    // 获取词的IDF
    float get_idf(const std::string& term) const;

    // 保存和加载模型
    void save(const std::string& path);
    void load(const std::string& path);

private:
    std::vector<Document> documents_;
    std::unordered_map<std::string, float> idf_;
    std::unordered_map<std::string, std::vector<int>> inverted_index_;
    int total_documents_ = 0;

    float compute_tf(const std::string& term, const Document& doc);
    float compute_idf(const std::string& term);
    std::vector<std::string> tokenize(const std::string& text);
};

// ============================================================================
// BM25
// ============================================================================

// BM25参数
struct BM25Params {
    float k1 = 1.5f;  // 词频饱和参数
    float b = 0.75f;  // 长度归一化参数
};

// BM25模型
class BM25Model {
public:
    BM25Model(const BM25Params& params = BM25Params());

    // 添加文档
    void add_document(const std::string& doc_id, const std::string& text);

    // 构建索引
    void build_index();

    // 搜索
    std::vector<std::pair<std::string, float>> search(
        const std::string& query,
        int top_k = 10
    );

    // 计算BM25分数
    float compute_score(
        const std::string& query,
        const Document& doc
    );

    void save(const std::string& path);
    void load(const std::string& path);

private:
    BM25Params params_;
    std::vector<Document> documents_;
    std::unordered_map<std::string, float> idf_;
    std::unordered_map<std::string, std::vector<int>> inverted_index_;
    float avg_doc_length_ = 0.0f;
    int total_documents_ = 0;

    float compute_idf(const std::string& term);
    std::vector<std::string> tokenize(const std::string& text);
};

// ============================================================================
// Semantic Search (语义搜索)
// ============================================================================

// 向量索引类型
enum class VectorIndexType {
    FLAT,      // 暴力搜索
    IVF,       // 倒排文件索引
    HNSW,      // 层次化可导航小世界图
    LSH        // 局部敏感哈希
};

// 语义搜索模型
class SemanticSearch {
public:
    SemanticSearch(int embedding_dim, VectorIndexType index_type = VectorIndexType::FLAT);

    // 添加文档
    void add_document(
        const std::string& doc_id,
        const std::string& text,
        const std::vector<float>& embedding
    );

    // 构建索引
    void build_index();

    // 语义搜索
    std::vector<std::pair<std::string, float>> search(
        const std::string& query,
        const std::vector<float>& query_embedding,
        int top_k = 10
    );

    // 混合搜索（结合关键词和语义）
    std::vector<std::pair<std::string, float>> hybrid_search(
        const std::string& query,
        const std::vector<float>& query_embedding,
        int top_k = 10,
        float semantic_weight = 0.5f
    );

    void save(const std::string& path);
    void load(const std::string& path);

private:
    int embedding_dim_;
    VectorIndexType index_type_;
    std::vector<Document> documents_;
    std::vector<std::vector<float>> embeddings_;
    std::unique_ptr<BM25Model> bm25_model_;

    // 向量索引
    std::vector<std::vector<float>> index_;

    std::vector<std::pair<int, float>> vector_search(
        const std::vector<float>& query_embedding,
        int top_k
    );

    float cosine_similarity(
        const std::vector<float>& a,
        const std::vector<float>& b
    );
};

// ============================================================================
// Document Ranking (文档排序)
// ============================================================================

// 排序特征
struct RankingFeatures {
    float bm25_score;
    float semantic_score;
    float query_term_coverage;
    float document_length;
    float document_quality;
    float freshness;
    float popularity;

    std::vector<float> to_vector() const;
};

// 学习排序模型
class LearningToRank {
public:
    enum class RankingModel {
        POINTWISE,   // 逐点排序
        PAIRWISE,    // 成对排序
        LISTWISE     // 列表排序
    };

    LearningToRank(RankingModel model_type);

    // 训练
    void train(
        const std::vector<std::vector<RankingFeatures>>& query_docs,
        const std::vector<std::vector<float>>& relevance_scores
    );

    // 排序
    std::vector<int> rank(const std::vector<RankingFeatures>& documents);

    // 预测相关性分数
    float predict_score(const RankingFeatures& features);

    void save(const std::string& path);
    void load(const std::string& path);

private:
    RankingModel model_type_;
    std::vector<float> model_weights_;

    float compute_ndcg(
        const std::vector<float>& predicted,
        const std::vector<float>& ground_truth,
        int k
    );
};

// 文档排序器
class DocumentRanker {
public:
    DocumentRanker();

    // 排序文档
    std::vector<std::pair<std::string, float>> rank(
        const std::string& query,
        const std::vector<std::pair<std::string, float>>& candidates
    );

    // 提取排序特征
    RankingFeatures extract_features(
        const std::string& query,
        const Document& doc
    );

    void load_model(const std::string& model_path);

private:
    std::unique_ptr<LearningToRank> ranking_model_;
};

// ============================================================================
// Query Expansion (查询扩展)
// ============================================================================

// 查询扩展方法
enum class QueryExpansionMethod {
    SYNONYM,         // 同义词扩展
    WORD_EMBEDDING,  // 词嵌入扩展
    PSEUDO_RELEVANCE_FEEDBACK,  // 伪相关反馈
    KNOWLEDGE_BASE   // 知识库扩展
};

// 查询扩展
class QueryExpansion {
public:
    QueryExpansion(QueryExpansionMethod method);

    // 扩展查询
    std::vector<std::string> expand(
        const std::string& query,
        int max_expansions = 5
    );

    // 加载资源
    void load_synonyms(const std::string& synonym_dict_path);
    void load_embeddings(const std::string& embedding_path);

private:
    QueryExpansionMethod method_;
    std::unordered_map<std::string, std::vector<std::string>> synonym_dict_;
    std::unordered_map<std::string, std::vector<float>> word_embeddings_;

    std::vector<std::string> synonym_expansion(const std::string& query);
    std::vector<std::string> embedding_expansion(const std::string& query);
    std::vector<std::string> prf_expansion(
        const std::string& query,
        const std::vector<Document>& top_docs
    );
};

// ============================================================================
// Inverted Index (倒排索引)
// ============================================================================

// 倒排列表项
struct PostingListItem {
    int doc_id;
    int term_frequency;
    std::vector<int> positions;  // 词在文档中的位置
};

// 倒排索引
class InvertedIndex {
public:
    InvertedIndex();

    // 添加文档
    void add_document(int doc_id, const std::vector<std::string>& tokens);

    // 构建索引
    void build();

    // 查询
    std::vector<int> search(const std::string& term);

    // 短语查询
    std::vector<int> phrase_search(const std::vector<std::string>& phrase);

    // 布尔查询
    std::vector<int> boolean_search(
        const std::vector<std::string>& must_terms,
        const std::vector<std::string>& should_terms,
        const std::vector<std::string>& must_not_terms
    );

    void save(const std::string& path);
    void load(const std::string& path);

private:
    std::unordered_map<std::string, std::vector<PostingListItem>> index_;
    std::unordered_map<int, int> doc_lengths_;

    std::vector<int> intersect(
        const std::vector<int>& list1,
        const std::vector<int>& list2
    );

    std::vector<int> union_lists(
        const std::vector<int>& list1,
        const std::vector<int>& list2
    );

    std::vector<int> difference(
        const std::vector<int>& list1,
        const std::vector<int>& list2
    );
};

// ============================================================================
// Complete Retrieval System
// ============================================================================

// 检索系统
class RetrievalSystem {
public:
    RetrievalSystem();

    // 索引文档
    void index_document(const std::string& doc_id, const std::string& text);

    // 构建所有索引
    void build_indices();

    // 搜索
    std::vector<std::pair<std::string, float>> search(
        const std::string& query,
        int top_k = 10,
        bool use_semantic = true,
        bool use_query_expansion = false
    );

    // 加载模型
    void load_models(const std::string& model_dir);

    void save(const std::string& path);
    void load(const std::string& path);

private:
    std::unique_ptr<TFIDFModel> tfidf_model_;
    std::unique_ptr<BM25Model> bm25_model_;
    std::unique_ptr<SemanticSearch> semantic_search_;
    std::unique_ptr<DocumentRanker> ranker_;
    std::unique_ptr<QueryExpansion> query_expansion_;
    std::unique_ptr<InvertedIndex> inverted_index_;

    std::vector<float> encode_text(const std::string& text);
};

} // namespace nlp
} // namespace hala

#endif // HALA_NLP_RETRIEVAL_H
