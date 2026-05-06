#include "diff_expr.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

// 比较函数用于排序
static int compare_double(const void* a, const void* b) {
    double diff = *(double*)a - *(double*)b;
    return (diff > 0) - (diff < 0);
}

// t-test统计量计算
static double compute_ttest(const double* group1, size_t n1,
                            const double* group2, size_t n2) {
    double mean1 = 0, mean2 = 0;
    for (size_t i = 0; i < n1; i++) mean1 += group1[i];
    for (size_t i = 0; i < n2; i++) mean2 += group2[i];
    mean1 /= n1;
    mean2 /= n2;

    double var1 = 0, var2 = 0;
    for (size_t i = 0; i < n1; i++) {
        double diff = group1[i] - mean1;
        var1 += diff * diff;
    }
    for (size_t i = 0; i < n2; i++) {
        double diff = group2[i] - mean2;
        var2 += diff * diff;
    }
    var1 /= (n1 - 1);
    var2 /= (n2 - 1);

    double pooled_var = sqrt(var1 / n1 + var2 / n2);
    if (pooled_var == 0) return 0;

    return (mean1 - mean2) / pooled_var;
}

// 简化的p值计算 (基于t分布近似)
static double compute_pvalue(double t_stat, size_t df) {
    // 简化版：使用正态分布近似
    double z = fabs(t_stat);
    double p = 2.0 * (1.0 - 0.5 * (1.0 + erf(z / sqrt(2.0))));
    return p;
}

int hala_diff_expr_analyze(const hala_expression_matrix_t* matrix,
                            const int* group_labels,
                            size_t n_groups,
                            hala_diff_expr_method_t method,
                            hala_diff_expr_result_t* result) {
    if (!matrix || !group_labels || !result || n_groups < 2) {
        return HALA_BIO_ERROR_INVALID_INPUT;
    }

    result->n_genes = matrix->n_genes;
    result->gene_ids = (char**)malloc(matrix->n_genes * sizeof(char*));
    result->log_fold_change = (double*)malloc(matrix->n_genes * sizeof(double));
    result->p_values = (double*)malloc(matrix->n_genes * sizeof(double));
    result->adj_p_values = (double*)malloc(matrix->n_genes * sizeof(double));

    if (!result->gene_ids || !result->log_fold_change ||
        !result->p_values || !result->adj_p_values) {
        return HALA_BIO_ERROR_MEMORY;
    }

    // 分配样本到组
    size_t* group_sizes = (size_t*)calloc(n_groups, sizeof(size_t));
    for (size_t i = 0; i < matrix->n_samples; i++) {
        if (group_labels[i] >= 0 && group_labels[i] < (int)n_groups) {
            group_sizes[group_labels[i]]++;
        }
    }

    // 对每个基因进行差异分析
    for (size_t g = 0; g < matrix->n_genes; g++) {
        result->gene_ids[g] = matrix->gene_names[g] ? strdup(matrix->gene_names[g]) : NULL;

        // 提取两组数据 (简化为前两组)
        double* group1 = (double*)malloc(group_sizes[0] * sizeof(double));
        double* group2 = (double*)malloc(group_sizes[1] * sizeof(double));

        size_t idx1 = 0, idx2 = 0;
        for (size_t s = 0; s < matrix->n_samples; s++) {
            double value = matrix->data[g * matrix->n_samples + s];
            if (group_labels[s] == 0) {
                group1[idx1++] = value;
            } else if (group_labels[s] == 1) {
                group2[idx2++] = value;
            }
        }

        // 计算log fold change
        double mean1 = 0, mean2 = 0;
        for (size_t i = 0; i < idx1; i++) mean1 += group1[i];
        for (size_t i = 0; i < idx2; i++) mean2 += group2[i];
        mean1 /= idx1;
        mean2 /= idx2;

        result->log_fold_change[g] = log2((mean2 + 1e-6) / (mean1 + 1e-6));

        // 计算统计量和p值
        switch (method) {
            case HALA_DE_TTEST: {
                double t_stat = compute_ttest(group1, idx1, group2, idx2);
                result->p_values[g] = compute_pvalue(t_stat, idx1 + idx2 - 2);
                break;
            }

            case HALA_DE_WILCOXON:
                // Wilcoxon test (简化版)
                result->p_values[g] = 0.05;  // 占位符
                break;

            default:
                result->p_values[g] = 1.0;
                break;
        }

        free(group1);
        free(group2);
    }

    free(group_sizes);

    // 初始化调整后的p值
    memcpy(result->adj_p_values, result->p_values, matrix->n_genes * sizeof(double));

    return HALA_BIO_SUCCESS;
}

int hala_diff_expr_fdr_correction(hala_diff_expr_result_t* result) {
    if (!result || !result->p_values || !result->adj_p_values) {
        return HALA_BIO_ERROR_INVALID_INPUT;
    }

    size_t n = result->n_genes;

    // 创建排序索引
    size_t* indices = (size_t*)malloc(n * sizeof(size_t));
    double* sorted_p = (double*)malloc(n * sizeof(double));

    if (!indices || !sorted_p) {
        free(indices);
        free(sorted_p);
        return HALA_BIO_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        indices[i] = i;
        sorted_p[i] = result->p_values[i];
    }

    // 简化的排序和FDR校正
    for (size_t i = 0; i < n; i++) {
        for (size_t j = i + 1; j < n; j++) {
            if (sorted_p[i] > sorted_p[j]) {
                double tmp_p = sorted_p[i];
                sorted_p[i] = sorted_p[j];
                sorted_p[j] = tmp_p;

                size_t tmp_idx = indices[i];
                indices[i] = indices[j];
                indices[j] = tmp_idx;
            }
        }
    }

    // Benjamini-Hochberg校正
    double* adj_p = (double*)malloc(n * sizeof(double));
    if (!adj_p) {
        free(indices);
        free(sorted_p);
        return HALA_BIO_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        adj_p[i] = sorted_p[i] * n / (i + 1);
        if (adj_p[i] > 1.0) adj_p[i] = 1.0;
    }

    // 确保单调性
    for (int i = n - 2; i >= 0; i--) {
        if (adj_p[i] > adj_p[i + 1]) {
            adj_p[i] = adj_p[i + 1];
        }
    }

    // 恢复原始顺序
    for (size_t i = 0; i < n; i++) {
        result->adj_p_values[indices[i]] = adj_p[i];
    }

    free(indices);
    free(sorted_p);
    free(adj_p);

    return HALA_BIO_SUCCESS;
}

int hala_diff_expr_volcano_data(const hala_diff_expr_result_t* result,
                                 double pvalue_threshold,
                                 double fc_threshold,
                                 int** significant_flags) {
    if (!result || !significant_flags) return HALA_BIO_ERROR_INVALID_INPUT;

    int* flags = (int*)malloc(result->n_genes * sizeof(int));
    if (!flags) return HALA_BIO_ERROR_MEMORY;

    for (size_t i = 0; i < result->n_genes; i++) {
        double log_p = -log10(result->adj_p_values[i]);
        double abs_fc = fabs(result->log_fold_change[i]);

        flags[i] = (log_p >= -log10(pvalue_threshold) && abs_fc >= fc_threshold) ? 1 : 0;
    }

    *significant_flags = flags;
    return HALA_BIO_SUCCESS;
}

int hala_diff_expr_filter_significant(const hala_diff_expr_result_t* result,
                                       double pvalue_threshold,
                                       double fc_threshold,
                                       char*** gene_ids,
                                       size_t* n_significant) {
    if (!result || !gene_ids || !n_significant) return HALA_BIO_ERROR_INVALID_INPUT;

    // 计数显著基因
    size_t count = 0;
    for (size_t i = 0; i < result->n_genes; i++) {
        if (result->adj_p_values[i] < pvalue_threshold &&
            fabs(result->log_fold_change[i]) >= fc_threshold) {
            count++;
        }
    }

    char** sig_genes = (char**)malloc(count * sizeof(char*));
    if (!sig_genes) return HALA_BIO_ERROR_MEMORY;

    size_t idx = 0;
    for (size_t i = 0; i < result->n_genes; i++) {
        if (result->adj_p_values[i] < pvalue_threshold &&
            fabs(result->log_fold_change[i]) >= fc_threshold) {
            sig_genes[idx++] = result->gene_ids[i] ? strdup(result->gene_ids[i]) : NULL;
        }
    }

    *gene_ids = sig_genes;
    *n_significant = count;

    return HALA_BIO_SUCCESS;
}

void hala_diff_expr_result_destroy(hala_diff_expr_result_t* result) {
    if (!result) return;

    if (result->gene_ids) {
        for (size_t i = 0; i < result->n_genes; i++) {
            free(result->gene_ids[i]);
        }
        free(result->gene_ids);
    }

    free(result->log_fold_change);
    free(result->p_values);
    free(result->adj_p_values);
}
