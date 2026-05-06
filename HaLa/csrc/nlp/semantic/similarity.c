/**
 * similarity.c - Text Similarity Computation
 *
 * Implements:
 * - Cosine similarity
 * - Jaccard similarity
 * - Edit distance (Levenshtein)
 * - Jaro-Winkler distance
 */

#include "hala_nlp.h"
#include "hala_memory.h"
#include <string.h>
#include <math.h>

static float cosine_similarity(const float* vec1, const float* vec2, size_t dim) {
    float dot = 0.0f, norm1 = 0.0f, norm2 = 0.0f;

    for (size_t i = 0; i < dim; i++) {
        dot += vec1[i] * vec2[i];
        norm1 += vec1[i] * vec1[i];
        norm2 += vec2[i] * vec2[i];
    }

    if (norm1 == 0.0f || norm2 == 0.0f) return 0.0f;

    return dot / (sqrtf(norm1) * sqrtf(norm2));
}

static size_t min3(size_t a, size_t b, size_t c) {
    size_t min = a;
    if (b < min) min = b;
    if (c < min) min = c;
    return min;
}

static size_t levenshtein_distance(const char* s1, size_t len1, const char* s2, size_t len2) {
    if (len1 == 0) return len2;
    if (len2 == 0) return len1;

    size_t* prev_row = (size_t*)hala_malloc((len2 + 1) * sizeof(size_t));
    size_t* curr_row = (size_t*)hala_malloc((len2 + 1) * sizeof(size_t));

    if (!prev_row || !curr_row) {
        if (prev_row) hala_free(prev_row);
        if (curr_row) hala_free(curr_row);
        return (size_t)-1;
    }

    for (size_t j = 0; j <= len2; j++) {
        prev_row[j] = j;
    }

    for (size_t i = 1; i <= len1; i++) {
        curr_row[0] = i;

        for (size_t j = 1; j <= len2; j++) {
            size_t cost = (s1[i-1] == s2[j-1]) ? 0 : 1;
            curr_row[j] = min3(
                prev_row[j] + 1,      /* deletion */
                curr_row[j-1] + 1,    /* insertion */
                prev_row[j-1] + cost  /* substitution */
            );
        }

        size_t* temp = prev_row;
        prev_row = curr_row;
        curr_row = temp;
    }

    size_t result = prev_row[len2];
    hala_free(prev_row);
    hala_free(curr_row);

    return result;
}

static float jaccard_similarity(const char* s1, size_t len1, const char* s2, size_t len2) {
    /* Simple character-based Jaccard */
    int char_set1[256] = {0};
    int char_set2[256] = {0};

    for (size_t i = 0; i < len1; i++) {
        char_set1[(unsigned char)s1[i]] = 1;
    }

    for (size_t i = 0; i < len2; i++) {
        char_set2[(unsigned char)s2[i]] = 1;
    }

    size_t intersection = 0;
    size_t union_size = 0;

    for (int i = 0; i < 256; i++) {
        if (char_set1[i] || char_set2[i]) {
            union_size++;
            if (char_set1[i] && char_set2[i]) {
                intersection++;
            }
        }
    }

    return union_size > 0 ? (float)intersection / (float)union_size : 0.0f;
}

static float jaro_winkler_similarity(const char* s1, size_t len1, const char* s2, size_t len2) {
    if (len1 == 0 && len2 == 0) return 1.0f;
    if (len1 == 0 || len2 == 0) return 0.0f;

    size_t match_distance = (len1 > len2 ? len1 : len2) / 2;
    if (match_distance > 0) match_distance--;

    int* s1_matches = (int*)hala_calloc(len1, sizeof(int));
    int* s2_matches = (int*)hala_calloc(len2, sizeof(int));

    if (!s1_matches || !s2_matches) {
        if (s1_matches) hala_free(s1_matches);
        if (s2_matches) hala_free(s2_matches);
        return 0.0f;
    }

    size_t matches = 0;

    for (size_t i = 0; i < len1; i++) {
        size_t start = (i > match_distance) ? i - match_distance : 0;
        size_t end = (i + match_distance + 1 < len2) ? i + match_distance + 1 : len2;

        for (size_t j = start; j < end; j++) {
            if (s2_matches[j] || s1[i] != s2[j]) continue;
            s1_matches[i] = 1;
            s2_matches[j] = 1;
            matches++;
            break;
        }
    }

    if (matches == 0) {
        hala_free(s1_matches);
        hala_free(s2_matches);
        return 0.0f;
    }

    size_t transpositions = 0;
    size_t k = 0;

    for (size_t i = 0; i < len1; i++) {
        if (!s1_matches[i]) continue;
        while (!s2_matches[k]) k++;
        if (s1[i] != s2[k]) transpositions++;
        k++;
    }

    float jaro = ((float)matches / len1 + (float)matches / len2 +
                  (float)(matches - transpositions/2) / matches) / 3.0f;

    /* Winkler modification */
    size_t prefix = 0;
    for (size_t i = 0; i < (len1 < len2 ? len1 : len2) && i < 4; i++) {
        if (s1[i] == s2[i]) prefix++;
        else break;
    }

    float jaro_winkler = jaro + prefix * 0.1f * (1.0f - jaro);

    hala_free(s1_matches);
    hala_free(s2_matches);

    return jaro_winkler;
}

hala_status_t hala_embedding_similarity(
    const float* vec1, const float* vec2, size_t dim,
    float* out_similarity)
{
    if (!vec1 || !vec2 || !out_similarity) {
        return HALA_ERR_NULL_PTR;
    }

    *out_similarity = cosine_similarity(vec1, vec2, dim);
    return HALA_OK;
}

hala_status_t hala_text_similarity(
    const char* text1, size_t len1,
    const char* text2, size_t len2,
    hala_similarity_metric_t metric,
    float* out_score,
    hala_ctx_t* ctx)
{
    if (!text1 || !text2 || !out_score) {
        return HALA_ERR_NULL_PTR;
    }

    switch (metric) {
        case HALA_SIM_JACCARD:
            *out_score = jaccard_similarity(text1, len1, text2, len2);
            return HALA_OK;

        case HALA_SIM_EDIT_DISTANCE:
        case HALA_SIM_LEVENSHTEIN: {
            size_t dist = levenshtein_distance(text1, len1, text2, len2);
            if (dist == (size_t)-1) return HALA_ERR_ALLOC;
            size_t max_len = len1 > len2 ? len1 : len2;
            *out_score = max_len > 0 ? 1.0f - (float)dist / max_len : 1.0f;
            return HALA_OK;
        }

        case HALA_SIM_JARO_WINKLER:
            *out_score = jaro_winkler_similarity(text1, len1, text2, len2);
            return HALA_OK;

        case HALA_SIM_COSINE:
        case HALA_SIM_BM25:
        default:
            return HALA_ERR_NOT_IMPLEMENTED;
    }
}
