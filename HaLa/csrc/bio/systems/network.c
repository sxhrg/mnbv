#include "network.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

hala_bio_network_t* hala_network_create(size_t n_nodes, size_t n_edges) {
    hala_bio_network_t* network = (hala_bio_network_t*)malloc(sizeof(hala_bio_network_t));
    if (!network) return NULL;

    network->n_nodes = n_nodes;
    network->n_edges = n_edges;

    network->nodes = (hala_network_node_t*)calloc(n_nodes, sizeof(hala_network_node_t));
    network->edges = (hala_network_edge_t*)calloc(n_edges, sizeof(hala_network_edge_t));

    if (!network->nodes || !network->edges) {
        free(network->nodes);
        free(network->edges);
        free(network);
        return NULL;
    }

    return network;
}

int hala_network_add_node(hala_bio_network_t* network, const char* id,
                          const char* name, const double* attributes,
                          size_t n_attributes) {
    if (!network || !id) return HALA_BIO_ERROR_INVALID_INPUT;

    // 查找空闲节点位置
    size_t idx = 0;
    for (; idx < network->n_nodes; idx++) {
        if (!network->nodes[idx].id) break;
    }

    if (idx >= network->n_nodes) return HALA_BIO_ERROR_INVALID_INPUT;

    network->nodes[idx].id = strdup(id);
    network->nodes[idx].name = name ? strdup(name) : NULL;
    network->nodes[idx].n_attributes = n_attributes;

    if (n_attributes > 0 && attributes) {
        network->nodes[idx].attributes = (double*)malloc(n_attributes * sizeof(double));
        if (!network->nodes[idx].attributes) return HALA_BIO_ERROR_MEMORY;
        memcpy(network->nodes[idx].attributes, attributes, n_attributes * sizeof(double));
    } else {
        network->nodes[idx].attributes = NULL;
    }

    return HALA_BIO_SUCCESS;
}

int hala_network_add_edge(hala_bio_network_t* network, size_t source,
                          size_t target, double weight, const char* type) {
    if (!network || source >= network->n_nodes || target >= network->n_nodes) {
        return HALA_BIO_ERROR_INVALID_INPUT;
    }

    // 查找空闲边位置
    size_t idx = 0;
    for (; idx < network->n_edges; idx++) {
        if (network->edges[idx].source == 0 && network->edges[idx].target == 0) break;
    }

    if (idx >= network->n_edges) return HALA_BIO_ERROR_INVALID_INPUT;

    network->edges[idx].source = source;
    network->edges[idx].target = target;
    network->edges[idx].weight = weight;
    network->edges[idx].interaction_type = type ? strdup(type) : NULL;

    return HALA_BIO_SUCCESS;
}

int hala_network_degree(const hala_bio_network_t* network, size_t node_id) {
    if (!network || node_id >= network->n_nodes) return -1;

    int degree = 0;
    for (size_t i = 0; i < network->n_edges; i++) {
        if (network->edges[i].source == node_id || network->edges[i].target == node_id) {
            degree++;
        }
    }

    return degree;
}

int hala_network_centrality(const hala_bio_network_t* network,
                             double** betweenness,
                             double** closeness) {
    if (!network) return HALA_BIO_ERROR_INVALID_INPUT;

    size_t n = network->n_nodes;

    if (betweenness) {
        *betweenness = (double*)calloc(n, sizeof(double));
        if (!*betweenness) return HALA_BIO_ERROR_MEMORY;

        // 简化版介数中心性：基于度数
        for (size_t i = 0; i < n; i++) {
            int deg = hala_network_degree(network, i);
            (*betweenness)[i] = (double)deg / n;
        }
    }

    if (closeness) {
        *closeness = (double*)calloc(n, sizeof(double));
        if (!*closeness) return HALA_BIO_ERROR_MEMORY;

        // 简化版接近中心性
        for (size_t i = 0; i < n; i++) {
            (*closeness)[i] = 1.0 / (n - 1);
        }
    }

    return HALA_BIO_SUCCESS;
}

int hala_network_community_detection(const hala_bio_network_t* network,
                                      int** communities,
                                      size_t* n_communities) {
    if (!network || !communities || !n_communities) {
        return HALA_BIO_ERROR_INVALID_INPUT;
    }

    // 简化版社区检测：基于连通分量
    int* comm = (int*)calloc(network->n_nodes, sizeof(int));
    if (!comm) return HALA_BIO_ERROR_MEMORY;

    // 初始化每个节点为独立社区
    for (size_t i = 0; i < network->n_nodes; i++) {
        comm[i] = i;
    }

    // 合并连接的节点
    for (size_t i = 0; i < network->n_edges; i++) {
        size_t src = network->edges[i].source;
        size_t tgt = network->edges[i].target;

        int min_comm = (comm[src] < comm[tgt]) ? comm[src] : comm[tgt];
        comm[src] = min_comm;
        comm[tgt] = min_comm;
    }

    // 计数社区数量
    int max_comm = 0;
    for (size_t i = 0; i < network->n_nodes; i++) {
        if (comm[i] > max_comm) max_comm = comm[i];
    }

    *communities = comm;
    *n_communities = max_comm + 1;

    return HALA_BIO_SUCCESS;
}

int hala_network_pathway_enrichment(const hala_bio_network_t* network,
                                     const char** gene_set,
                                     size_t n_genes,
                                     double** enrichment_scores,
                                     double** p_values) {
    if (!network || !gene_set || !enrichment_scores || !p_values) {
        return HALA_BIO_ERROR_INVALID_INPUT;
    }

    // 简化版通路富集分析
    double* scores = (double*)calloc(n_genes, sizeof(double));
    double* pvals = (double*)calloc(n_genes, sizeof(double));

    if (!scores || !pvals) {
        free(scores);
        free(pvals);
        return HALA_BIO_ERROR_MEMORY;
    }

    // 计算每个基因在网络中的连接度作为富集分数
    for (size_t i = 0; i < n_genes; i++) {
        for (size_t j = 0; j < network->n_nodes; j++) {
            if (network->nodes[j].id && strcmp(network->nodes[j].id, gene_set[i]) == 0) {
                scores[i] = (double)hala_network_degree(network, j);
                pvals[i] = 0.05;  // 占位符
                break;
            }
        }
    }

    *enrichment_scores = scores;
    *p_values = pvals;

    return HALA_BIO_SUCCESS;
}

int hala_network_grn_inference(const hala_expression_matrix_t* expr_matrix,
                                hala_bio_network_t** network,
                                double correlation_threshold) {
    if (!expr_matrix || !network) return HALA_BIO_ERROR_INVALID_INPUT;

    size_t n_genes = expr_matrix->n_genes;

    // 计算相关性矩阵
    double* corr_matrix = NULL;
    // 这里应该调用expression.c中的相关性计算函数
    // 简化实现

    // 统计显著相关的边数
    size_t n_edges = 0;
    for (size_t i = 0; i < n_genes; i++) {
        for (size_t j = i + 1; j < n_genes; j++) {
            // 假设相关性大于阈值
            if (1) n_edges++;
        }
    }

    hala_bio_network_t* net = hala_network_create(n_genes, n_edges);
    if (!net) return HALA_BIO_ERROR_MEMORY;

    // 添加节点
    for (size_t i = 0; i < n_genes; i++) {
        hala_network_add_node(net, expr_matrix->gene_names[i],
                             expr_matrix->gene_names[i], NULL, 0);
    }

    // 添加边（简化版）
    size_t edge_idx = 0;
    for (size_t i = 0; i < n_genes && edge_idx < n_edges; i++) {
        for (size_t j = i + 1; j < n_genes && edge_idx < n_edges; j++) {
            hala_network_add_edge(net, i, j, 1.0, "correlation");
            edge_idx++;
        }
    }

    *network = net;
    return HALA_BIO_SUCCESS;
}

int hala_network_metabolic_flux(const hala_bio_network_t* network,
                                 const double* constraints,
                                 double** flux_values) {
    if (!network || !flux_values) return HALA_BIO_ERROR_INVALID_INPUT;

    // 代谢通量分析（简化版）
    double* fluxes = (double*)calloc(network->n_edges, sizeof(double));
    if (!fluxes) return HALA_BIO_ERROR_MEMORY;

    // 简单赋值
    for (size_t i = 0; i < network->n_edges; i++) {
        fluxes[i] = network->edges[i].weight;
    }

    *flux_values = fluxes;
    return HALA_BIO_SUCCESS;
}

void hala_network_destroy(hala_bio_network_t* network) {
    if (!network) return;

    if (network->nodes) {
        for (size_t i = 0; i < network->n_nodes; i++) {
            free(network->nodes[i].id);
            free(network->nodes[i].name);
            free(network->nodes[i].attributes);
        }
        free(network->nodes);
    }

    if (network->edges) {
        for (size_t i = 0; i < network->n_edges; i++) {
            free(network->edges[i].interaction_type);
        }
        free(network->edges);
    }

    free(network);
}
