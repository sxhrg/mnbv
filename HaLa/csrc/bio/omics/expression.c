#include "expression.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

hala_expression_matrix_t* hala_expression_matrix_create(size_t n_genes, size_t n_samples) {
    hala_expression_matrix_t* matrix = (hala_expression_matrix_t*)malloc(sizeof(hala_expression_matrix_t));
    if (!matrix) return NULL;

    matrix->n_genes = n_genes;
    matrix->n_samples = n_samples;

    matrix->data = (double*)calloc(n_genes * n_samples, sizeof(double));
    matrix->gene_names = (char**)calloc(n_genes, sizeof(char*));
    matrix->sample_names = (char**)calloc(n_samples, sizeof(char*));

    if (!matrix->data || !matrix->gene_names || !matrix->sample_names) {
        free(matrix->data);
        free(matrix->gene_names);
        free(matrix->sample_names);
        free(matrix);
        return NULL;
    }

    return matrix;
}

int hala_expression_normalize(hala_expression_matrix_t* matrix,
                               hala_normalization_method_t method) {
    if (!matrix || !matrix->data) return HALA_BIO_ERROR_INVALID_INPUT;

    switch (method) {
        case HALA_NORM_CPM: {
            // Counts Per Million
            for (size_t j = 0; j < matrix->n_samples; j++) {
                double sum = 0.0;
                for (size_t i = 0; i < matrix->n_genes; i++) {
                    sum += matrix->data[i * matrix->n_samples + j];
                }

                if (sum > 0) {
                    double factor = 1e6 / sum;
                    for (size_t i = 0; i < matrix->n_genes; i++) {
                        matrix->data[i * matrix->n_samples + j] *= factor;
                    }
                }
            }
            break;
        }

        case HALA_NORM_TPM: {
            // Transcripts Per Million (简化版，假设基因长度相同)
            for (size_t j = 0; j < matrix->n_samples; j++) {
                double sum = 0.0;
                for (size_t i = 0; i < matrix->n_genes; i++) {
                    sum += matrix->data[i * matrix->n_samples + j];
                }

                if (sum > 0) {
                    double factor = 1e6 / sum;
                    for (size_t i = 0; i < matrix->n_genes; i++) {
                        matrix->data[i * matrix->n_samples + j] *= factor;
                    }
                }
            }
            break;
        }

        case HALA_NORM_QUANTILE: {
            // Quantile normalization (简化版)
            // 计算每个样本的排序索引并取平均
            return HALA_BIO_ERROR_NOT_IMPLEMENTED;
        }

        default:
            return HALA_BIO_ERROR_INVALID_INPUT;
    }

    return HALA_BIO_SUCCESS;
}

int hala_expression_log_transform(hala_expression_matrix_t* matrix, double pseudocount) {
    if (!matrix || !matrix->data) return HALA_BIO_ERROR_INVALID_INPUT;

    size_t total = matrix->n_genes * matrix->n_samples;
    for (size_t i = 0; i < total; i++) {
        matrix->data[i] = log2(matrix->data[i] + pseudocount);
    }

    return HALA_BIO_SUCCESS;
}

int hala_expression_batch_correction(hala_expression_matrix_t* matrix,
                                      const int* batch_labels,
                                      size_t n_batches) {
    if (!matrix || !batch_labels) return HALA_BIO_ERROR_INVALID_INPUT;

    // 简化版批次校正：减去批次均值
    for (size_t b = 0; b < n_batches; b++) {
        // 计算批次内均值
        for (size_t i = 0; i < matrix->n_genes; i++) {
            double sum = 0.0;
            int count = 0;

            for (size_t j = 0; j < matrix->n_samples; j++) {
                if (batch_labels[j] == (int)b) {
                    sum += matrix->data[i * matrix->n_samples + j];
                    count++;
                }
            }

            if (count > 0) {
                double mean = sum / count;

                // 减去批次均值
                for (size_t j = 0; j < matrix->n_samples; j++) {
                    if (batch_labels[j] == (int)b) {
                        matrix->data[i * matrix->n_samples + j] -= mean;
                    }
                }
            }
        }
    }

    return HALA_BIO_SUCCESS;
}

int hala_expression_filter_low(hala_expression_matrix_t* matrix,
                                double min_expression,
                                double min_samples_fraction) {
    if (!matrix || !matrix->data) return HALA_BIO_ERROR_INVALID_INPUT;

    size_t min_samples = (size_t)(matrix->n_samples * min_samples_fraction);

    // 标记要保留的基因
    int* keep = (int*)calloc(matrix->n_genes, sizeof(int));
    if (!keep) return HALA_BIO_ERROR_MEMORY;

    size_t n_keep = 0;
    for (size_t i = 0; i < matrix->n_genes; i++) {
        size_t count = 0;
        for (size_t j = 0; j < matrix->n_samples; j++) {
            if (matrix->data[i * matrix->n_samples + j] >= min_expression) {
                count++;
            }
        }

        if (count >= min_samples) {
            keep[i] = 1;
            n_keep++;
        }
    }

    // 创建过滤后的矩阵
    double* new_data = (double*)malloc(n_keep * matrix->n_samples * sizeof(double));
    char** new_names = (char**)malloc(n_keep * sizeof(char*));

    if (!new_data || !new_names) {
        free(keep);
        free(new_data);
        free(new_names);
        return HALA_BIO_ERROR_MEMORY;
    }

    size_t idx = 0;
    for (size_t i = 0; i < matrix->n_genes; i++) {
        if (keep[i]) {
            memcpy(new_data + idx * matrix->n_samples,
                   matrix->data + i * matrix->n_samples,
                   matrix->n_samples * sizeof(double));
            new_names[idx] = matrix->gene_names[i];
            idx++;
        } else {
            free(matrix->gene_names[i]);
        }
    }

    free(matrix->data);
    free(matrix->gene_names);
    free(keep);

    matrix->data = new_data;
    matrix->gene_names = new_names;
    matrix->n_genes = n_keep;

    return HALA_BIO_SUCCESS;
}

int hala_expression_correlation(const hala_expression_matrix_t* matrix,
                                 double** corr_matrix) {
    if (!matrix || !corr_matrix) return HALA_BIO_ERROR_INVALID_INPUT;

    size_t n = matrix->n_genes;
    double* corr = (double*)malloc(n * n * sizeof(double));
    if (!corr) return HALA_BIO_ERROR_MEMORY;

    // 计算Pearson相关系数
    for (size_t i = 0; i < n; i++) {
        for (size_t j = i; j < n; j++) {
            double sum_x = 0, sum_y = 0, sum_xy = 0;
            double sum_x2 = 0, sum_y2 = 0;

            for (size_t k = 0; k < matrix->n_samples; k++) {
                double x = matrix->data[i * matrix->n_samples + k];
                double y = matrix->data[j * matrix->n_samples + k];

                sum_x += x;
                sum_y += y;
                sum_xy += x * y;
                sum_x2 += x * x;
                sum_y2 += y * y;
            }

            double n_samples = (double)matrix->n_samples;
            double numerator = n_samples * sum_xy - sum_x * sum_y;
            double denominator = sqrt((n_samples * sum_x2 - sum_x * sum_x) *
                                     (n_samples * sum_y2 - sum_y * sum_y));

            double r = (denominator > 0) ? (numerator / denominator) : 0.0;

            corr[i * n + j] = r;
            corr[j * n + i] = r;
        }
    }

    *corr_matrix = corr;
    return HALA_BIO_SUCCESS;
}

void hala_expression_matrix_destroy(hala_expression_matrix_t* matrix) {
    if (!matrix) return;

    free(matrix->data);

    if (matrix->gene_names) {
        for (size_t i = 0; i < matrix->n_genes; i++) {
            free(matrix->gene_names[i]);
        }
        free(matrix->gene_names);
    }

    if (matrix->sample_names) {
        for (size_t i = 0; i < matrix->n_samples; i++) {
            free(matrix->sample_names[i]);
        }
        free(matrix->sample_names);
    }

    free(matrix);
}
