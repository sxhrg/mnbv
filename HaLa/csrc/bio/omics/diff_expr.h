#ifndef HALA_BIO_DIFF_EXPR_H
#define HALA_BIO_DIFF_EXPR_H

#include "../bio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// 差异表达分析方法
typedef enum {
    HALA_DE_TTEST,      // t-test
    HALA_DE_WILCOXON,   // Wilcoxon rank-sum test
    HALA_DE_DESEQ2,     // DESeq2-like method
    HALA_DE_EDGER       // edgeR-like method
} hala_diff_expr_method_t;

// 执行差异表达分析
int hala_diff_expr_analyze(const hala_expression_matrix_t* matrix,
                            const int* group_labels,
                            size_t n_groups,
                            hala_diff_expr_method_t method,
                            hala_diff_expr_result_t* result);

// FDR校正 (Benjamini-Hochberg)
int hala_diff_expr_fdr_correction(hala_diff_expr_result_t* result);

// 火山图数据准备
int hala_diff_expr_volcano_data(const hala_diff_expr_result_t* result,
                                 double pvalue_threshold,
                                 double fc_threshold,
                                 int** significant_flags);

// 筛选显著差异基因
int hala_diff_expr_filter_significant(const hala_diff_expr_result_t* result,
                                       double pvalue_threshold,
                                       double fc_threshold,
                                       char*** gene_ids,
                                       size_t* n_significant);

// 销毁差异表达结果
void hala_diff_expr_result_destroy(hala_diff_expr_result_t* result);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_DIFF_EXPR_H
