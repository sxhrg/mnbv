#include "alignment.h"
#include <stdlib.h>
#include <string.h>

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MAX3(a, b, c) MAX(MAX(a, b), c)
#define MAX4(a, b, c, d) MAX(MAX(a, b), MAX(c, d))

hala_scoring_matrix_t hala_scoring_default(void) {
    hala_scoring_matrix_t scoring;
    scoring.match = 2;
    scoring.mismatch = -1;
    scoring.gap_open = -5;
    scoring.gap_extend = -1;
    return scoring;
}

int hala_align_smith_waterman(const char* query, size_t query_len,
                               const char* target, size_t target_len,
                               const hala_scoring_matrix_t* scoring,
                               hala_alignment_t* result) {
    if (!query || !target || !scoring || !result) return HALA_BIO_ERROR_INVALID_INPUT;

    // 分配DP矩阵
    int** H = (int**)malloc((query_len + 1) * sizeof(int*));
    if (!H) return HALA_BIO_ERROR_MEMORY;

    for (size_t i = 0; i <= query_len; i++) {
        H[i] = (int*)calloc(target_len + 1, sizeof(int));
        if (!H[i]) {
            for (size_t j = 0; j < i; j++) free(H[j]);
            free(H);
            return HALA_BIO_ERROR_MEMORY;
        }
    }

    // 填充DP矩阵
    int max_score = 0;
    size_t max_i = 0, max_j = 0;

    for (size_t i = 1; i <= query_len; i++) {
        for (size_t j = 1; j <= target_len; j++) {
            int match = H[i-1][j-1] + (query[i-1] == target[j-1] ? scoring->match : scoring->mismatch);
            int delete = H[i-1][j] + scoring->gap_open;
            int insert = H[i][j-1] + scoring->gap_open;

            H[i][j] = MAX4(0, match, delete, insert);

            if (H[i][j] > max_score) {
                max_score = H[i][j];
                max_i = i;
                max_j = j;
            }
        }
    }

    // 回溯
    result->score = max_score;
    result->query_end = max_i - 1;
    result->target_end = max_j - 1;

    size_t i = max_i, j = max_j;
    while (i > 0 && j > 0 && H[i][j] > 0) {
        i--;
        j--;
    }

    result->query_start = i;
    result->target_start = j;
    result->cigar = strdup("M");  // 简化版CIGAR

    // 释放内存
    for (size_t k = 0; k <= query_len; k++) {
        free(H[k]);
    }
    free(H);

    return HALA_BIO_SUCCESS;
}

int hala_align_needleman_wunsch(const char* query, size_t query_len,
                                 const char* target, size_t target_len,
                                 const hala_scoring_matrix_t* scoring,
                                 hala_alignment_t* result) {
    if (!query || !target || !scoring || !result) return HALA_BIO_ERROR_INVALID_INPUT;

    // 分配DP矩阵
    int** F = (int**)malloc((query_len + 1) * sizeof(int*));
    if (!F) return HALA_BIO_ERROR_MEMORY;

    for (size_t i = 0; i <= query_len; i++) {
        F[i] = (int*)malloc((target_len + 1) * sizeof(int));
        if (!F[i]) {
            for (size_t j = 0; j < i; j++) free(F[j]);
            free(F);
            return HALA_BIO_ERROR_MEMORY;
        }
    }

    // 初始化
    F[0][0] = 0;
    for (size_t i = 1; i <= query_len; i++) {
        F[i][0] = scoring->gap_open + (i - 1) * scoring->gap_extend;
    }
    for (size_t j = 1; j <= target_len; j++) {
        F[0][j] = scoring->gap_open + (j - 1) * scoring->gap_extend;
    }

    // 填充DP矩阵
    for (size_t i = 1; i <= query_len; i++) {
        for (size_t j = 1; j <= target_len; j++) {
            int match = F[i-1][j-1] + (query[i-1] == target[j-1] ? scoring->match : scoring->mismatch);
            int delete = F[i-1][j] + scoring->gap_extend;
            int insert = F[i][j-1] + scoring->gap_extend;

            F[i][j] = MAX3(match, delete, insert);
        }
    }

    // 结果
    result->score = F[query_len][target_len];
    result->query_start = 0;
    result->query_end = query_len - 1;
    result->target_start = 0;
    result->target_end = target_len - 1;
    result->cigar = strdup("M");

    // 释放内存
    for (size_t i = 0; i <= query_len; i++) {
        free(F[i]);
    }
    free(F);

    return HALA_BIO_SUCCESS;
}

int hala_align_seed_extend(const char* query, size_t query_len,
                            const char* target, size_t target_len,
                            uint32_t seed_length,
                            const hala_scoring_matrix_t* scoring,
                            hala_alignment_t* result) {
    if (!query || !target || !scoring || !result) return HALA_BIO_ERROR_INVALID_INPUT;
    if (seed_length > query_len || seed_length > target_len) return HALA_BIO_ERROR_INVALID_INPUT;

    // 查找种子匹配
    int best_score = 0;
    size_t best_pos = 0;

    for (size_t i = 0; i <= target_len - seed_length; i++) {
        int matches = 0;
        for (size_t j = 0; j < seed_length; j++) {
            if (query[j] == target[i + j]) matches++;
        }

        if (matches > best_score) {
            best_score = matches;
            best_pos = i;
        }
    }

    // 扩展比对
    result->score = best_score * scoring->match;
    result->query_start = 0;
    result->query_end = seed_length - 1;
    result->target_start = best_pos;
    result->target_end = best_pos + seed_length - 1;
    result->cigar = strdup("M");

    return HALA_BIO_SUCCESS;
}

double hala_alignment_identity(const hala_alignment_t* alignment) {
    if (!alignment) return 0.0;

    size_t query_len = alignment->query_end - alignment->query_start + 1;
    size_t target_len = alignment->target_end - alignment->target_start + 1;
    size_t align_len = MAX(query_len, target_len);

    if (align_len == 0) return 0.0;

    return (double)alignment->score / (double)align_len;
}

void hala_alignment_destroy(hala_alignment_t* alignment) {
    if (!alignment) return;
    free(alignment->cigar);
}
