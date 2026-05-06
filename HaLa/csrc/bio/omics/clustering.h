#ifndef HALA_BIO_CLUSTERING_H
#define HALA_BIO_CLUSTERING_H

#include "../bio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// 聚类方法
typedef enum {
    HALA_CLUSTER_KMEANS,
    HALA_CLUSTER_HIERARCHICAL,
    HALA_CLUSTER_DBSCAN
} hala_clustering_method_t;

// 降维方法
typedef enum {
    HALA_DIMRED_PCA,
    HALA_DIMRED_TSNE,
    HALA_DIMRED_UMAP
} hala_dim_reduction_method_t;

// PCA降维
int hala_dimred_pca(const hala_expression_matrix_t* matrix,
                    size_t n_components,
                    hala_dim_reduction_t* result);

// t-SNE降维
int hala_dimred_tsne(const hala_expression_matrix_t* matrix,
                     size_t n_components,
                     double perplexity,
                     hala_dim_reduction_t* result);

// UMAP降维
int hala_dimred_umap(const hala_expression_matrix_t* matrix,
                     size_t n_components,
                     size_t n_neighbors,
                     hala_dim_reduction_t* result);

// K-means聚类
int hala_cluster_kmeans(const double* data,
                        size_t n_samples,
                        size_t n_features,
                        size_t n_clusters,
                        int* labels,
                        double** centroids);

// 层次聚类
int hala_cluster_hierarchical(const double* data,
                               size_t n_samples,
                               size_t n_features,
                               size_t n_clusters,
                               int* labels);

// 计算轮廓系数
double hala_cluster_silhouette_score(const double* data,
                                      size_t n_samples,
                                      size_t n_features,
                                      const int* labels,
                                      size_t n_clusters);

// 销毁降维结果
void hala_dim_reduction_destroy(hala_dim_reduction_t* result);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_CLUSTERING_H
