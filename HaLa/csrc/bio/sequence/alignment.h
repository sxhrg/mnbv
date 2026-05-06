#ifndef HALA_BIO_ALIGNMENT_H
#define HALA_BIO_ALIGNMENT_H

#include "../bio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// 评分矩阵
typedef struct {
    int match;
    int mismatch;
    int gap_open;
    int gap_extend;
} hala_scoring_matrix_t;

// Smith-Waterman局部比对
int hala_align_smith_waterman(const char* query, size_t query_len,
                               const char* target, size_t target_len,
                               const hala_scoring_matrix_t* scoring,
                               hala_alignment_t* result);

// Needleman-Wunsch全局比对
int hala_align_needleman_wunsch(const char* query, size_t query_len,
                                 const char* target, size_t target_len,
                                 const hala_scoring_matrix_t* scoring,
                                 hala_alignment_t* result);

// 快速种子比对
int hala_align_seed_extend(const char* query, size_t query_len,
                            const char* target, size_t target_len,
                            uint32_t seed_length,
                            const hala_scoring_matrix_t* scoring,
                            hala_alignment_t* result);

// 计算比对身份百分比
double hala_alignment_identity(const hala_alignment_t* alignment);

// 销毁比对结果
void hala_alignment_destroy(hala_alignment_t* alignment);

// 默认评分矩阵
hala_scoring_matrix_t hala_scoring_default(void);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_ALIGNMENT_H
