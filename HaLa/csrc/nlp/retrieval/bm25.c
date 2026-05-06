/**
 * bm25.c - BM25 Ranking Algorithm
 *
 * Implements:
 * - BM25 scoring for document ranking
 * - Document indexing
 * - Query processing
 */

#include "hala_nlp.h"
#include "hala_memory.h"
#include <string.h>
#include <math.h>

#define DEFAULT_K1 1.5f
#define DEFAULT_B 0.75f

typedef struct {
    int32_t doc_id;
    char* text;
    size_t text_len;
    size_t term_count;
} bm25_document_t;

struct hala_bm25_index {
    hala_bm25_params_t params;
    bm25_document_t* documents;
    size_t doc_count;
    size_t doc_capacity;
    float avg_doc_length;
    hala_ctx_t* ctx;
};

hala_status_t hala_bm25_index_create(
    const hala_bm25_params_t* params,
    hala_bm25_index_t** out_index,
    hala_ctx_t* ctx)
{
    if (!out_index) {
        return HALA_ERR_NULL_PTR;
    }

    hala_bm25_index_t* index = (hala_bm25_index_t*)hala_malloc(sizeof(hala_bm25_index_t));
    if (!index) {
        return HALA_ERR_ALLOC;
    }

    if (params) {
        index->params = *params;
    } else {
        index->params.k1 = DEFAULT_K1;
        index->params.b = DEFAULT_B;
    }

    index->documents = NULL;
    index->doc_count = 0;
    index->doc_capacity = 0;
    index->avg_doc_length = 0.0f;
    index->ctx = ctx;

    *out_index = index;
    return HALA_OK;
}

hala_status_t hala_bm25_index_destroy(hala_bm25_index_t* index) {
    if (!index) {
        return HALA_ERR_NULL_PTR;
    }

    if (index->documents) {
        for (size_t i = 0; i < index->doc_count; i++) {
            if (index->documents[i].text) {
                hala_free(index->documents[i].text);
            }
        }
        hala_free(index->documents);
    }

    hala_free(index);
    return HALA_OK;
}

static size_t count_terms(const char* text, size_t text_len) {
    size_t count = 0;
    int in_word = 0;

    for (size_t i = 0; i < text_len; i++) {
        if (text[i] == ' ' || text[i] == '\t' || text[i] == '\n') {
            in_word = 0;
        } else if (!in_word) {
            in_word = 1;
            count++;
        }
    }

    return count;
}

hala_status_t hala_bm25_add_document(
    hala_bm25_index_t* index,
    int32_t doc_id,
    const char* text, size_t text_len,
    hala_ctx_t* ctx)
{
    if (!index || !text) {
        return HALA_ERR_NULL_PTR;
    }

    /* Expand capacity if needed */
    if (index->doc_count >= index->doc_capacity) {
        size_t new_capacity = index->doc_capacity == 0 ? 16 : index->doc_capacity * 2;
        bm25_document_t* new_docs = (bm25_document_t*)hala_realloc(
            index->documents, new_capacity * sizeof(bm25_document_t));
        if (!new_docs) {
            return HALA_ERR_ALLOC;
        }
        index->documents = new_docs;
        index->doc_capacity = new_capacity;
    }

    /* Copy document text */
    char* text_copy = (char*)hala_malloc(text_len + 1);
    if (!text_copy) {
        return HALA_ERR_ALLOC;
    }
    memcpy(text_copy, text, text_len);
    text_copy[text_len] = '\0';

    /* Add document */
    bm25_document_t* doc = &index->documents[index->doc_count];
    doc->doc_id = doc_id;
    doc->text = text_copy;
    doc->text_len = text_len;
    doc->term_count = count_terms(text, text_len);

    index->doc_count++;

    /* Update average document length */
    float total_length = 0.0f;
    for (size_t i = 0; i < index->doc_count; i++) {
        total_length += (float)index->documents[i].term_count;
    }
    index->avg_doc_length = total_length / (float)index->doc_count;

    return HALA_OK;
}

static size_t count_term_in_doc(const char* doc, size_t doc_len, const char* term, size_t term_len) {
    size_t count = 0;
    size_t i = 0;

    while (i <= doc_len - term_len) {
        if (memcmp(doc + i, term, term_len) == 0) {
            /* Check word boundaries */
            int valid = 1;
            if (i > 0 && doc[i-1] != ' ' && doc[i-1] != '\t' && doc[i-1] != '\n') {
                valid = 0;
            }
            if (i + term_len < doc_len && doc[i+term_len] != ' ' &&
                doc[i+term_len] != '\t' && doc[i+term_len] != '\n') {
                valid = 0;
            }
            if (valid) count++;
        }
        i++;
    }

    return count;
}

static float compute_bm25_score(
    hala_bm25_index_t* index,
    const bm25_document_t* doc,
    const char* query, size_t query_len)
{
    float score = 0.0f;
    float k1 = index->params.k1;
    float b = index->params.b;
    float doc_len = (float)doc->term_count;
    float avg_len = index->avg_doc_length;

    /* Simple query tokenization */
    size_t i = 0;
    while (i < query_len) {
        /* Skip whitespace */
        while (i < query_len && (query[i] == ' ' || query[i] == '\t' || query[i] == '\n')) {
            i++;
        }
        if (i >= query_len) break;

        /* Extract term */
        size_t term_start = i;
        while (i < query_len && query[i] != ' ' && query[i] != '\t' && query[i] != '\n') {
            i++;
        }
        size_t term_len = i - term_start;

        /* Count term frequency in document */
        size_t tf = count_term_in_doc(doc->text, doc->text_len, query + term_start, term_len);

        if (tf > 0) {
            /* Count document frequency (simplified: just check this doc) */
            float idf = logf((float)index->doc_count / 1.0f);

            /* BM25 formula */
            float numerator = (float)tf * (k1 + 1.0f);
            float denominator = (float)tf + k1 * (1.0f - b + b * (doc_len / avg_len));
            score += idf * (numerator / denominator);
        }
    }

    return score;
}

hala_status_t hala_bm25_search(
    hala_bm25_index_t* index,
    const char* query, size_t query_len,
    size_t top_k,
    hala_search_result_t** out_results, size_t* out_count,
    hala_ctx_t* ctx)
{
    if (!index || !query || !out_results || !out_count) {
        return HALA_ERR_NULL_PTR;
    }

    if (index->doc_count == 0) {
        *out_results = NULL;
        *out_count = 0;
        return HALA_OK;
    }

    /* Compute scores for all documents */
    hala_search_result_t* results = (hala_search_result_t*)hala_malloc(
        index->doc_count * sizeof(hala_search_result_t));
    if (!results) {
        return HALA_ERR_ALLOC;
    }

    for (size_t i = 0; i < index->doc_count; i++) {
        results[i].doc_id = index->documents[i].doc_id;
        results[i].score = compute_bm25_score(index, &index->documents[i], query, query_len);
    }

    /* Simple bubble sort for top-k (good enough for small datasets) */
    for (size_t i = 0; i < index->doc_count - 1; i++) {
        for (size_t j = 0; j < index->doc_count - i - 1; j++) {
            if (results[j].score < results[j+1].score) {
                hala_search_result_t temp = results[j];
                results[j] = results[j+1];
                results[j+1] = temp;
            }
        }
    }

    /* Return top-k */
    size_t result_count = top_k < index->doc_count ? top_k : index->doc_count;
    hala_search_result_t* final_results = (hala_search_result_t*)hala_malloc(
        result_count * sizeof(hala_search_result_t));
    if (!final_results) {
        hala_free(results);
        return HALA_ERR_ALLOC;
    }

    memcpy(final_results, results, result_count * sizeof(hala_search_result_t));
    hala_free(results);

    *out_results = final_results;
    *out_count = result_count;

    return HALA_OK;
}
