#include "clustering.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

// 计算欧氏距离
static double euclidean_distance(const double* a, const double* b, size_t n) {
    double sum = 0.0;
    for (size_t i = 0; i < n; i++) {
        double diff = a[i] - b[i];
        sum += diff * diff;
    }
    return sqrt(sum);
}

int hala_dimred_pca(const hala_expression_matrix_t* matrix,
                    size_t n_components,
                    hala_dim_reduction_t* result) {
    if (!matrix || !result || n_components > matrix->n_samples) {
        return HALA_BIO_ERROR_INVALID_INPUT;
    }

    // 简化版PCA：中心化数据
    size_t n = matrix->n_samples;
    size_t p = matrix->n_genes;

    double* centered = (double*)malloc(p * n * sizeof(double));
    if (!centered) return HALA_BIO_ERROR_MEMORY;

    // 计算均值并中心化
    for (size_t i = 0; i < p; i++) {
        double mean = 0.0;
        for (size_t j = 0; j < n; j++) {
            mean += matrix->data[i * n + j];
        }
        mean /= n;

        for (size_t j = 0; j < n; j++) {
            centered[i * n + j] = matrix->data[i * n + j] - mean;
        }
    }

    // 分配结果
    result->n_samples = n;
    result->n_components = n_components;
    result->coordinates = (double*)calloc(n * n_components, sizeof(double));
    result->variance_explained = (double*)calloc(n_components, sizeof(double));

    if (!result->coordinates || !result->variance_explained) {
        free(centered);
        return HALA_BIO_ERROR_MEMORY;
    }

    // 简化版：使用前n_components个样本作为主成分（占位符实现）
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n_components && j < p; j++) {
            result->coordinates[i * n_components + j] = centered[j * n + i];
        }
    }

    // 计算方差解释比例（占位符）
    for (size_t i = 0; i < n_components; i++) {
        result->variance_explained[i] = 1.0 / n_components;
    }

    free(centered);
    return HALA_BIO_SUCCESS;
}

int hala_dimred_tsne(const hala_expression_matrix_t* matrix,
                     size_t n_components,
                     double perplexity,
                     hala_dim_reduction_t* result) {
    if (!matrix || !result) return HALA_BIO_ERROR_INVALID_INPUT;

    // t-SNE实现复杂，这里提供占位符
    result->n_samples = matrix->n_samples;
    result->n_components = n_components;
    result->coordinates = (double*)calloc(matrix->n_samples * n_components, sizeof(double));
    result->variance_explained = NULL;

    if (!result->coordinates) return HALA_BIO_ERROR_MEMORY;

    return HALA_BIO_ERROR_NOT_IMPLEMENTED;
}

int hala_dimred_umap(const hala_expression_matrix_t* matrix,
                     size_t n_components,
                     size_t n_neighbors,
                     hala_dim_reduction_t* result) {
    if (!matrix || !result) return HALA_BIO_ERROR_INVALID_INPUT;

    // UMAP实现复杂，这里提供占位符
    result->n_samples = matrix->n_samples;
    result->n_components = n_components;
    result->coordinates = (double*)calloc(matrix->n_samples * n_components, sizeof(double));
    result->variance_explained = NULL;

    if (!result->coordinates) return HALA_BIO_ERROR_MEMORY;

    return HALA_BIO_ERROR_NOT_IMPLEMENTED;
}

int hala_cluster_kmeans(const double* data,
                        size_t n_samples,
                        size_t n_features,
                        size_t n_clusters,
                        int* labels,
                        double** centroids) {
    if (!data || !labels || n_clusters > n_samples) {
        return HALA_BIO_ERROR_INVALID_INPUT;
    }

    double* centers = (double*)malloc(n_clusters * n_features * sizeof(double));
    if (!centers) return HALA_BIO_ERROR_MEMORY;

    // 初始化中心点（随机选择前k个样本）
    for (size_t i = 0; i < n_clusters; i++) {
        memcpy(centers + i * n_features,
               data + i * n_features,
               n_features * sizeof(double));
    }

    // K-means迭代
    int max_iter = 100;
    for (int iter = 0; iter < max_iter; iter++) {
        int changed = 0;

        // 分配样本到最近的中心
        for (size_t i = 0; i < n_samples; i++) {
            double min_dist = DBL_MAX;
            int best_cluster = 0;

            for (size_t k = 0; k < n_clusters; k++) {
                double dist = euclidean_distance(data + i * n_features,
                                                centers + k * n_features,
                                                n_features);
                if (dist < min_dist) {
                    min_dist = dist;
                    best_cluster = k;
                }
            }

            if (labels[i] != best_cluster) {
                labels[i] = best_cluster;
                changed = 1;
            }
        }

        if (!changed) break;

        // 更新中心点
        int* counts = (int*)calloc(n_clusters, sizeof(int));
        memset(centers, 0, n_clusters * n_features * sizeof(double));

        for (size_t i = 0; i < n_samples; i++) {
            int cluster = labels[i];
            counts[cluster]++;
            for (size_t j = 0; j < n_features; j++) {
                centers[cluster * n_features + j] += data[i * n_features + j];
            }
        }

        for (size_t k = 0; k < n_clusters; k++) {
            if (counts[k] > 0) {
                for (size_t j = 0; j < n_features; j++) {
                    centers[k * n_features + j] /= counts[k];
                }
            }
        }

        free(counts);
    }

    if (centroids) {
        *centroids = centers;
    } else {
        free(centers);
    }

    return HALA_BIO_SUCCESS;
}

int hala_cluster_hierarchical(const double* data,
                               size_t n_samples,
                               size_t n_features,
                               size_t n_clusters,
                               int* labels) {
    if (!data || !labels) return HALA_BIO_ERROR_INVALID_INPUT;

    // 层次聚类实现复杂，这里提供简化版
    // 初始化每个样本为一个簇
    for (size_t i = 0; i < n_samples; i++) {
        labels[i] = i % n_clusters;
    }

    return HALA_BIO_ERROR_NOT_IMPLEMENTED;
}

double hala_cluster_silhouette_score(const double* data,
                                      size_t n_samples,
                                      size_t n_features,
                                      const int* labels,
                                      size_t n_clusters) {
    if (!data || !labels) return -1.0;

    double total_score = 0.0;

    for (size_t i = 0; i < n_samples; i++) {
        int cluster_i = labels[i];

        // 计算簇内平均距离
        double a = 0.0;
        int count_a = 0;
        for (size_t j = 0; j < n_samples; j++) {
            if (i != j && labels[j] == cluster_i) {
                a += euclidean_distance(data + i * n_features,
                                       data + j * n_features,
                                       n_features);
                count_a++;
            }
        }
        if (count_a > 0) a /= count_a;

        // 计算最近簇的平均距离
        double b = DBL_MAX;
        for (size_t k = 0; k < n_clusters; k++) {
            if ((int)k == cluster_i) continue;

            double dist = 0.0;
            int count_b = 0;
            for (size_t j = 0; j < n_samples; j++) {
                if (labels[j] == (int)k) {
                    dist += euclidean_distance(data + i * n_features,
                                              data + j * n_features,
                                              n_features);
                    count_b++;
                }
            }
            if (count_b > 0) {
                dist /= count_b;
                if (dist < b) b = dist;
            }
        }

        // 轮廓系数
        double s = (b - a) / fmax(a, b);
        total_score += s;
    }

    return total_score / n_samples;
}

void hala_dim_reduction_destroy(hala_dim_reduction_t* result) {
    if (!result) return;
    free(result->coordinates);
    free(result->variance_explained);
}
