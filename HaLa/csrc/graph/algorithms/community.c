/**
 * 社区发现算法实现
 * Louvain, Label Propagation, Modularity Optimization
 */

#include "../hala_graph.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>
#include <time.h>

/* ========== 模块度计算 ========== */

static double compute_modularity(hala_graph_t* graph, int* communities, size_t num_communities) {
    if (!graph || !communities) return 0.0;

    size_t n = graph->num_vertices;
    size_t m = graph->num_edges;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    if (m == 0) return 0.0;

    double modularity = 0.0;
    double inv_2m = 1.0 / (2.0 * m);

    /* 计算每个节点的度 */
    size_t* degrees = (size_t*)calloc(n, sizeof(size_t));
    if (!degrees) return 0.0;

    for (size_t i = 0; i < n; i++) {
        degrees[i] = adj_lists[i].degree;
    }

    /* 计算模块度 */
    for (size_t i = 0; i < n; i++) {
        hala_adjacency_list_t* list = &adj_lists[i];
        for (size_t k = 0; k < list->degree; k++) {
            size_t j = list->neighbors[k];
            if (communities[i] == communities[j]) {
                double aij = 1.0;  /* 邻接矩阵元素 */
                double kikj = (double)degrees[i] * degrees[j];
                modularity += (aij - kikj * inv_2m);
            }
        }
    }

    free(degrees);
    return modularity * inv_2m;
}

/* ========== Louvain 算法 ========== */

int hala_graph_louvain(hala_graph_t* graph, hala_community_result_t** result) {
    if (!graph || !result) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    size_t n = graph->num_vertices;
    size_t m = graph->num_edges;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_community_result_t* res = (hala_community_result_t*)malloc(
        sizeof(hala_community_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    res->community_ids = (int*)malloc(n * sizeof(int));
    if (!res->community_ids) {
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 初始化：每个节点自成一个社区 */
    for (size_t i = 0; i < n; i++) {
        res->community_ids[i] = i;
    }

    /* 计算节点度 */
    double* degrees = (double*)malloc(n * sizeof(double));
    if (!degrees) {
        free(res->community_ids);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        degrees[i] = (double)adj_lists[i].degree;
    }

    double inv_2m = 1.0 / (2.0 * m);
    bool improved = true;
    int max_passes = 10;

    /* 迭代优化 */
    for (int pass = 0; pass < max_passes && improved; pass++) {
        improved = false;

        for (size_t i = 0; i < n; i++) {
            int old_comm = res->community_ids[i];
            double best_gain = 0.0;
            int best_comm = old_comm;

            /* 计算邻居社区的权重 */
            double* comm_weights = (double*)calloc(n, sizeof(double));
            if (!comm_weights) continue;

            hala_adjacency_list_t* list = &adj_lists[i];
            for (size_t k = 0; k < list->degree; k++) {
                size_t j = list->neighbors[k];
                int comm_j = res->community_ids[j];
                comm_weights[comm_j] += list->weights[k];
            }

            /* 尝试移动到邻居社区 */
            for (size_t j = 0; j < n; j++) {
                if (comm_weights[j] > 0.0) {
                    int new_comm = res->community_ids[j];
                    if (new_comm == old_comm) continue;

                    /* 计算模块度增益 */
                    double ki_in = comm_weights[new_comm];
                    double gain = ki_in - degrees[i] * degrees[j] * inv_2m;

                    if (gain > best_gain) {
                        best_gain = gain;
                        best_comm = new_comm;
                    }
                }
            }

            free(comm_weights);

            /* 移动到最佳社区 */
            if (best_comm != old_comm && best_gain > 1e-10) {
                res->community_ids[i] = best_comm;
                improved = true;
            }
        }
    }

    /* 重新标记社区ID为连续整数 */
    int* comm_map = (int*)malloc(n * sizeof(int));
    if (!comm_map) {
        free(degrees);
        free(res->community_ids);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        comm_map[i] = -1;
    }

    int num_comms = 0;
    for (size_t i = 0; i < n; i++) {
        int old_id = res->community_ids[i];
        if (comm_map[old_id] < 0) {
            comm_map[old_id] = num_comms++;
        }
        res->community_ids[i] = comm_map[old_id];
    }

    res->num_communities = num_comms;
    res->modularity = compute_modularity(graph, res->community_ids, num_comms);

    free(comm_map);
    free(degrees);

    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== Label Propagation 算法 ========== */

int hala_graph_label_propagation(hala_graph_t* graph, int max_iter,
                                 hala_community_result_t** result) {
    if (!graph || !result) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    size_t n = graph->num_vertices;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_community_result_t* res = (hala_community_result_t*)malloc(
        sizeof(hala_community_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    res->community_ids = (int*)malloc(n * sizeof(int));
    if (!res->community_ids) {
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 初始化：每个节点的标签为其ID */
    for (size_t i = 0; i < n; i++) {
        res->community_ids[i] = i;
    }

    /* 随机访问顺序 */
    size_t* order = (size_t*)malloc(n * sizeof(size_t));
    if (!order) {
        free(res->community_ids);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        order[i] = i;
    }

    srand(time(NULL));

    /* 迭代传播标签 */
    bool changed = true;
    for (int iter = 0; iter < max_iter && changed; iter++) {
        changed = false;

        /* 随机打乱访问顺序 */
        for (size_t i = n - 1; i > 0; i--) {
            size_t j = rand() % (i + 1);
            size_t temp = order[i];
            order[i] = order[j];
            order[j] = temp;
        }

        for (size_t idx = 0; idx < n; idx++) {
            size_t i = order[idx];

            /* 统计邻居标签频率 */
            int* label_counts = (int*)calloc(n, sizeof(int));
            if (!label_counts) continue;

            hala_adjacency_list_t* list = &adj_lists[i];
            for (size_t k = 0; k < list->degree; k++) {
                size_t j = list->neighbors[k];
                label_counts[res->community_ids[j]]++;
            }

            /* 找到最频繁的标签 */
            int max_count = 0;
            int best_label = res->community_ids[i];

            for (size_t j = 0; j < n; j++) {
                if (label_counts[j] > max_count) {
                    max_count = label_counts[j];
                    best_label = j;
                }
            }

            free(label_counts);

            /* 更新标签 */
            if (best_label != res->community_ids[i]) {
                res->community_ids[i] = best_label;
                changed = true;
            }
        }
    }

    free(order);

    /* 重新标记社区ID */
    int* comm_map = (int*)malloc(n * sizeof(int));
    if (!comm_map) {
        free(res->community_ids);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        comm_map[i] = -1;
    }

    int num_comms = 0;
    for (size_t i = 0; i < n; i++) {
        int old_id = res->community_ids[i];
        if (comm_map[old_id] < 0) {
            comm_map[old_id] = num_comms++;
        }
        res->community_ids[i] = comm_map[old_id];
    }

    res->num_communities = num_comms;
    res->modularity = compute_modularity(graph, res->community_ids, num_comms);

    free(comm_map);

    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== Modularity Optimization (贪心算法) ========== */

int hala_graph_modularity_optimization(hala_graph_t* graph,
                                      hala_community_result_t** result) {
    /* 使用Louvain算法作为模块度优化的实现 */
    return hala_graph_louvain(graph, result);
}

/* ========== 结果销毁 ========== */

void hala_community_result_destroy(hala_community_result_t* result) {
    if (result) {
        free(result->community_ids);
        free(result);
    }
}
