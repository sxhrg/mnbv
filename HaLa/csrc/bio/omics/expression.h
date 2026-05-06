#ifndef HALA_BIO_EXPRESSION_H
#define HALA_BIO_EXPRESSION_H

#include "../bio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// 创建表达矩阵
hala_expression_matrix_t* hala_expression_matrix_create(size_t n_genes, size_t n_samples);

// 归一化方法
typedef enum {
    HALA_NORM_TPM,      // Transcripts Per Million
    HALA_NORM_RPKM,     // Reads Per Kilobase Million
    HALA_NORM_CPM,      // Counts Per Million
    HALA_NORM_QUANTILE, // Quantile normalization
    HALA_NORM_TMM       // Trimmed Mean of M-values
} hala_normalization_method_t;

// 归一化表达矩阵
int hala_expression_normalize(hala_expression_matrix_t* matrix,
                               hala_normalization_method_t method);

// 对数转换
int hala_expression_log_transform(hala_expression_matrix_t* matrix, double pseudocount);

// 批次效应校正
int hala_expression_batch_correction(hala_expression_matrix_t* matrix,
                                      const int* batch_labels,
                                      size_t n_batches);

// 过滤低表达基因
int hala_expression_filter_low(hala_expression_matrix_t* matrix,
                                double min_expression,
                                double min_samples_fraction);

// 计算基因间相关性
int hala_expression_correlation(const hala_expression_matrix_t* matrix,
                                 double** corr_matrix);

// 销毁表达矩阵
void hala_expression_matrix_destroy(hala_expression_matrix_t* matrix);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_EXPRESSION_H
