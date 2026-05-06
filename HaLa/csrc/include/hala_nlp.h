/**
 * hala_nlp.h - HaLa NLP & Text Processing Module
 *
 * Document: HaLa-PLAN-24 (Text, NLP, Knowledge & Literature Computing)
 * Domain: HALA_DOMAIN_TEXT (0x18)
 *
 * Unified NLP infrastructure covering:
 * - Text encoding detection & conversion
 * - Tokenization (Chinese, English, multilingual)
 * - POS tagging, NER, dependency parsing
 * - Word embeddings, text similarity
 * - Keyword extraction, summarization, sentiment analysis
 * - Inverted index, BM25, TF-IDF, vector retrieval
 * - Entity relation extraction, knowledge graph, citation parsing
 */
#ifndef HALA_NLP_H
#define HALA_NLP_H

#include "hala_runtime.h"
#include "hala_container.h"
#include "hala_text.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Text Encoding & Conversion
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_ENCODING_UNKNOWN = 0,
    HALA_ENCODING_UTF8,
    HALA_ENCODING_UTF16_LE,
    HALA_ENCODING_UTF16_BE,
    HALA_ENCODING_UTF32_LE,
    HALA_ENCODING_UTF32_BE,
    HALA_ENCODING_GBK,
    HALA_ENCODING_GB2312,
    HALA_ENCODING_BIG5,
    HALA_ENCODING_SHIFT_JIS,
    HALA_ENCODING_EUC_KR,
    HALA_ENCODING_ISO_8859_1,
    HALA_ENCODING_ASCII
} hala_text_encoding_t;

typedef struct hala_encoding_detector hala_encoding_detector_t;

hala_status_t hala_encoding_detect(
    const uint8_t* data, size_t len,
    hala_text_encoding_t* out_encoding,
    float* out_confidence);

hala_status_t hala_encoding_convert(
    const uint8_t* src, size_t src_len,
    hala_text_encoding_t src_encoding,
    hala_text_encoding_t dst_encoding,
    uint8_t** out_data, size_t* out_len,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  2. Tokenization
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_TOKENIZER_WHITESPACE = 0,
    HALA_TOKENIZER_WORD,
    HALA_TOKENIZER_SENTENCE,
    HALA_TOKENIZER_CHINESE_JIEBA,
    HALA_TOKENIZER_CHINESE_HMM,
    HALA_TOKENIZER_WORDPIECE,
    HALA_TOKENIZER_BPE,
    HALA_TOKENIZER_SENTENCEPIECE
} hala_tokenizer_type_t;

typedef struct hala_tokenizer hala_tokenizer_t;
typedef struct hala_token hala_token_t;

struct hala_token {
    const char* text;
    size_t len;
    size_t start_offset;
    size_t end_offset;
    int32_t token_id;
};

hala_status_t hala_tokenizer_create(
    hala_tokenizer_type_t type,
    const char* model_path,
    hala_tokenizer_t** out_tokenizer,
    hala_ctx_t* ctx);

hala_status_t hala_tokenizer_destroy(hala_tokenizer_t* tokenizer);

hala_status_t hala_tokenize(
    hala_tokenizer_t* tokenizer,
    const char* text, size_t text_len,
    hala_token_t** out_tokens, size_t* out_count,
    hala_ctx_t* ctx);

hala_status_t hala_tokens_free(hala_token_t* tokens, size_t count);

/* ════════════════════════════════════════════════════════════════════
 *  3. Part-of-Speech Tagging
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_POS_UNKNOWN = 0,
    HALA_POS_NOUN,
    HALA_POS_VERB,
    HALA_POS_ADJ,
    HALA_POS_ADV,
    HALA_POS_PRON,
    HALA_POS_DET,
    HALA_POS_PREP,
    HALA_POS_CONJ,
    HALA_POS_NUM,
    HALA_POS_PUNCT
} hala_pos_tag_t;

typedef struct hala_pos_tagger hala_pos_tagger_t;

typedef struct {
    hala_token_t token;
    hala_pos_tag_t pos;
    float confidence;
} hala_tagged_token_t;

hala_status_t hala_pos_tagger_create(
    const char* model_path,
    hala_pos_tagger_t** out_tagger,
    hala_ctx_t* ctx);

hala_status_t hala_pos_tagger_destroy(hala_pos_tagger_t* tagger);

hala_status_t hala_pos_tag(
    hala_pos_tagger_t* tagger,
    const hala_token_t* tokens, size_t token_count,
    hala_tagged_token_t** out_tagged, size_t* out_count,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  4. Named Entity Recognition (NER)
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_NER_NONE = 0,
    HALA_NER_PERSON,
    HALA_NER_ORG,
    HALA_NER_LOCATION,
    HALA_NER_DATE,
    HALA_NER_TIME,
    HALA_NER_MONEY,
    HALA_NER_PERCENT,
    HALA_NER_PRODUCT,
    HALA_NER_EVENT
} hala_ner_type_t;

typedef struct hala_ner_model hala_ner_model_t;

typedef struct {
    const char* text;
    size_t len;
    size_t start_offset;
    size_t end_offset;
    hala_ner_type_t type;
    float confidence;
} hala_entity_t;

hala_status_t hala_ner_model_create(
    const char* model_path,
    hala_ner_model_t** out_model,
    hala_ctx_t* ctx);

hala_status_t hala_ner_model_destroy(hala_ner_model_t* model);

hala_status_t hala_ner_extract(
    hala_ner_model_t* model,
    const char* text, size_t text_len,
    hala_entity_t** out_entities, size_t* out_count,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  5. Dependency Parsing
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_DEP_ROOT = 0,
    HALA_DEP_SUBJ,
    HALA_DEP_OBJ,
    HALA_DEP_IOBJ,
    HALA_DEP_ATTR,
    HALA_DEP_MOD,
    HALA_DEP_PREP,
    HALA_DEP_CONJ,
    HALA_DEP_PUNCT
} hala_dep_rel_t;

typedef struct hala_dep_parser hala_dep_parser_t;

typedef struct {
    int32_t token_idx;
    int32_t head_idx;
    hala_dep_rel_t relation;
    float confidence;
} hala_dep_edge_t;

hala_status_t hala_dep_parser_create(
    const char* model_path,
    hala_dep_parser_t** out_parser,
    hala_ctx_t* ctx);

hala_status_t hala_dep_parser_destroy(hala_dep_parser_t* parser);

hala_status_t hala_dep_parse(
    hala_dep_parser_t* parser,
    const hala_token_t* tokens, size_t token_count,
    hala_dep_edge_t** out_edges, size_t* out_count,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  6. Word Embeddings
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_EMBED_WORD2VEC = 0,
    HALA_EMBED_GLOVE,
    HALA_EMBED_FASTTEXT,
    HALA_EMBED_CUSTOM
} hala_embedding_type_t;

typedef struct hala_embedding_model hala_embedding_model_t;

hala_status_t hala_embedding_model_load(
    const char* model_path,
    hala_embedding_type_t type,
    hala_embedding_model_t** out_model,
    hala_ctx_t* ctx);

hala_status_t hala_embedding_model_destroy(hala_embedding_model_t* model);

hala_status_t hala_embedding_get(
    hala_embedding_model_t* model,
    const char* word,
    float** out_vector, size_t* out_dim,
    hala_ctx_t* ctx);

hala_status_t hala_embedding_similarity(
    const float* vec1, const float* vec2, size_t dim,
    float* out_similarity);

/* ════════════════════════════════════════════════════════════════════
 *  7. Text Similarity
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_SIM_COSINE = 0,
    HALA_SIM_JACCARD,
    HALA_SIM_EDIT_DISTANCE,
    HALA_SIM_LEVENSHTEIN,
    HALA_SIM_JARO_WINKLER,
    HALA_SIM_BM25
} hala_similarity_metric_t;

hala_status_t hala_text_similarity(
    const char* text1, size_t len1,
    const char* text2, size_t len2,
    hala_similarity_metric_t metric,
    float* out_score,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  8. Keyword Extraction
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_KEYWORD_TFIDF = 0,
    HALA_KEYWORD_TEXTRANK,
    HALA_KEYWORD_RAKE,
    HALA_KEYWORD_YAKE
} hala_keyword_method_t;

typedef struct {
    const char* keyword;
    size_t len;
    float score;
} hala_keyword_t;

hala_status_t hala_extract_keywords(
    const char* text, size_t text_len,
    hala_keyword_method_t method,
    size_t top_k,
    hala_keyword_t** out_keywords, size_t* out_count,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  9. Text Summarization
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_SUMMARY_EXTRACTIVE = 0,
    HALA_SUMMARY_TEXTRANK,
    HALA_SUMMARY_LUHN,
    HALA_SUMMARY_LSA
} hala_summary_method_t;

hala_status_t hala_text_summarize(
    const char* text, size_t text_len,
    hala_summary_method_t method,
    size_t max_sentences,
    char** out_summary, size_t* out_len,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  10. Sentiment Analysis
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_SENTIMENT_NEGATIVE = -1,
    HALA_SENTIMENT_NEUTRAL = 0,
    HALA_SENTIMENT_POSITIVE = 1
} hala_sentiment_t;

typedef struct hala_sentiment_model hala_sentiment_model_t;

typedef struct {
    hala_sentiment_t sentiment;
    float confidence;
    float positive_score;
    float neutral_score;
    float negative_score;
} hala_sentiment_result_t;

hala_status_t hala_sentiment_model_create(
    const char* model_path,
    hala_sentiment_model_t** out_model,
    hala_ctx_t* ctx);

hala_status_t hala_sentiment_model_destroy(hala_sentiment_model_t* model);

hala_status_t hala_sentiment_analyze(
    hala_sentiment_model_t* model,
    const char* text, size_t text_len,
    hala_sentiment_result_t* out_result,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  11. Inverted Index
 * ════════════════════════════════════════════════════════════════════ */

typedef struct hala_inverted_index hala_inverted_index_t;

typedef struct {
    int32_t doc_id;
    float score;
} hala_search_result_t;

hala_status_t hala_inverted_index_create(
    hala_inverted_index_t** out_index,
    hala_ctx_t* ctx);

hala_status_t hala_inverted_index_destroy(hala_inverted_index_t* index);

hala_status_t hala_inverted_index_add_document(
    hala_inverted_index_t* index,
    int32_t doc_id,
    const char* text, size_t text_len,
    hala_ctx_t* ctx);

hala_status_t hala_inverted_index_search(
    hala_inverted_index_t* index,
    const char* query, size_t query_len,
    size_t top_k,
    hala_search_result_t** out_results, size_t* out_count,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  12. BM25 Ranking
 * ════════════════════════════════════════════════════════════════════ */

typedef struct hala_bm25_index hala_bm25_index_t;

typedef struct {
    float k1;
    float b;
} hala_bm25_params_t;

hala_status_t hala_bm25_index_create(
    const hala_bm25_params_t* params,
    hala_bm25_index_t** out_index,
    hala_ctx_t* ctx);

hala_status_t hala_bm25_index_destroy(hala_bm25_index_t* index);

hala_status_t hala_bm25_add_document(
    hala_bm25_index_t* index,
    int32_t doc_id,
    const char* text, size_t text_len,
    hala_ctx_t* ctx);

hala_status_t hala_bm25_search(
    hala_bm25_index_t* index,
    const char* query, size_t query_len,
    size_t top_k,
    hala_search_result_t** out_results, size_t* out_count,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  13. TF-IDF
 * ════════════════════════════════════════════════════════════════════ */

typedef struct hala_tfidf_model hala_tfidf_model_t;

hala_status_t hala_tfidf_model_create(
    hala_tfidf_model_t** out_model,
    hala_ctx_t* ctx);

hala_status_t hala_tfidf_model_destroy(hala_tfidf_model_t* model);

hala_status_t hala_tfidf_fit(
    hala_tfidf_model_t* model,
    const char** documents, size_t doc_count,
    hala_ctx_t* ctx);

hala_status_t hala_tfidf_transform(
    hala_tfidf_model_t* model,
    const char* text, size_t text_len,
    float** out_vector, size_t* out_dim,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  14. Vector Retrieval
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_VECTOR_INDEX_FLAT = 0,
    HALA_VECTOR_INDEX_IVF,
    HALA_VECTOR_INDEX_HNSW,
    HALA_VECTOR_INDEX_LSH
} hala_vector_index_type_t;

typedef struct hala_vector_index hala_vector_index_t;

hala_status_t hala_vector_index_create(
    hala_vector_index_type_t type,
    size_t dim,
    hala_vector_index_t** out_index,
    hala_ctx_t* ctx);

hala_status_t hala_vector_index_destroy(hala_vector_index_t* index);

hala_status_t hala_vector_index_add(
    hala_vector_index_t* index,
    int32_t id,
    const float* vector,
    hala_ctx_t* ctx);

hala_status_t hala_vector_index_search(
    hala_vector_index_t* index,
    const float* query_vector,
    size_t top_k,
    int32_t** out_ids, float** out_distances, size_t* out_count,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  15. Entity Relation Extraction
 * ════════════════════════════════════════════════════════════════════ */

typedef struct hala_relation_extractor hala_relation_extractor_t;

typedef struct {
    hala_entity_t subject;
    hala_entity_t object;
    const char* relation;
    float confidence;
} hala_relation_t;

hala_status_t hala_relation_extractor_create(
    const char* model_path,
    hala_relation_extractor_t** out_extractor,
    hala_ctx_t* ctx);

hala_status_t hala_relation_extractor_destroy(hala_relation_extractor_t* extractor);

hala_status_t hala_extract_relations(
    hala_relation_extractor_t* extractor,
    const char* text, size_t text_len,
    hala_relation_t** out_relations, size_t* out_count,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  16. Knowledge Graph
 * ════════════════════════════════════════════════════════════════════ */

typedef struct hala_knowledge_graph hala_knowledge_graph_t;

typedef struct {
    int32_t id;
    const char* name;
    hala_ner_type_t type;
} hala_kg_entity_t;

typedef struct {
    int32_t subject_id;
    int32_t object_id;
    const char* relation;
    float weight;
} hala_kg_triple_t;

hala_status_t hala_knowledge_graph_create(
    hala_knowledge_graph_t** out_kg,
    hala_ctx_t* ctx);

hala_status_t hala_knowledge_graph_destroy(hala_knowledge_graph_t* kg);

hala_status_t hala_kg_add_entity(
    hala_knowledge_graph_t* kg,
    const hala_kg_entity_t* entity,
    hala_ctx_t* ctx);

hala_status_t hala_kg_add_triple(
    hala_knowledge_graph_t* kg,
    const hala_kg_triple_t* triple,
    hala_ctx_t* ctx);

hala_status_t hala_kg_query(
    hala_knowledge_graph_t* kg,
    int32_t entity_id,
    const char* relation,
    hala_kg_entity_t** out_entities, size_t* out_count,
    hala_ctx_t* ctx);

/* ════════════════════════════════════════════════════════════════════
 *  17. Citation Parsing
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_CITATION_UNKNOWN = 0,
    HALA_CITATION_APA,
    HALA_CITATION_MLA,
    HALA_CITATION_CHICAGO,
    HALA_CITATION_IEEE,
    HALA_CITATION_BIBTEX
} hala_citation_style_t;

typedef struct {
    const char* authors;
    const char* title;
    const char* journal;
    const char* year;
    const char* volume;
    const char* pages;
    const char* doi;
    hala_citation_style_t style;
} hala_citation_t;

hala_status_t hala_parse_citation(
    const char* citation_text, size_t text_len,
    hala_citation_t* out_citation,
    hala_ctx_t* ctx);

hala_status_t hala_format_citation(
    const hala_citation_t* citation,
    hala_citation_style_t target_style,
    char** out_text, size_t* out_len,
    hala_ctx_t* ctx);

#ifdef __cplusplus
}
#endif

#endif /* HALA_NLP_H */
