#ifndef HALA_BIO_NETWORK_H
#define HALA_BIO_NETWORK_H

#include "../bio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// 创建生物网络
hala_bio_network_t* hala_network_create(size_t n_nodes, size_t n_edges);

// 添加节点
int hala_network_add_node(hala_bio_network_t* network, const char* id,
                          const char* name, const double* attributes,
                          size_t n_attributes);

// 添加边
int hala_network_add_edge(hala_bio_network_t* network, size_t source,
                          size_t target, double weight, const char* type);

// 计算节点度
int hala_network_degree(const hala_bio_network_t* network, size_t node_id);

// 计算中心性
int hala_network_centrality(const hala_bio_network_t* network,
                             double** betweenness,
                             double** closeness);

// 社区检测
int hala_network_community_detection(const hala_bio_network_t* network,
                                      int** communities,
                                      size_t* n_communities);

// 通路富集分析
int hala_network_pathway_enrichment(const hala_bio_network_t* network,
                                     const char** gene_set,
                                     size_t n_genes,
                                     double** enrichment_scores,
                                     double** p_values);

// 基因调控网络推断
int hala_network_grn_inference(const hala_expression_matrix_t* expr_matrix,
                                hala_bio_network_t** network,
                                double correlation_threshold);

// 代谢网络分析
int hala_network_metabolic_flux(const hala_bio_network_t* network,
                                 const double* constraints,
                                 double** flux_values);

// 销毁网络
void hala_network_destroy(hala_bio_network_t* network);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_NETWORK_H
