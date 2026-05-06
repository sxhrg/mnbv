/**
 * 网络分析指标实现
 * 聚类系数、度分布、网络直径等
 */

#include "../hala_graph.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

/* ========== 聚类系数 ========== */

double hala_graph_clustering_coefficient(hala_graph_t* graph,
                                         hala_vertex_id_t vertex) {
    if (!graph || vertex >= graph->num_vertices) {
        return 0.0;
    }

    if (graph->storage_format != 0) {
        return 0.0;
    }

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;
    hala_adjacency_list_t* list = &adj_lists[vertex];

    size_t k = list->degree;
    if (k < 2) {
        return 0.0;  /* 度小于2的节点聚类系数为0 */
    }

    /* 统计邻居之间的边数 */
    size_t triangles = 0;

    for (size_t i = 0; i < k; i++) {
        hala_vertex_id_t neighbor1 = list->neighbors[i];
        hala_adjacency_list_t* neighbor1_list = &adj_lists[neighbor1];

        for (size_t j = i + 1; j < k; j++) {
            hala_vertex_id_t neighbor2 = list->neighbors[j];

            /* 检查neighbor1和neighbor2之间是否有边 */
            for (size_t m = 0; m < neighbor1_list->degree; m++) {
                if (neighbor1_list->neighbors[m] == neighbor2) {
                    triangles++;
                    break;
                }
            }
        }
    }

    /* 聚类系数 = 实际三角形数 / 可能的三角形数 */
    double possible_triangles = k * (k - 1) / 2.0;
    return triangles / possible_triangles;
}

/* ========== 度分布 ========== */

int hala_graph_degree_distribution(hala_graph_t* graph,
                                   size_t** degrees, size_t** counts,
                                   size_t* num_bins) {
    if (!graph || !degrees || !counts || !num_bins) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    size_t n = graph->num_vertices;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    /* 找到最大度 */
    size_t max_degree = 0;
    for (size_t i = 0; i < n; i++) {
        if (adj_lists[i].degree > max_degree) {
            max_degree = adj_lists[i].degree;
        }
    }

    /* 统计每个度的节点数 */
    size_t* degree_counts = (size_t*)calloc(max_degree + 1, sizeof(size_t));
    if (!degree_counts) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        degree_counts[adj_lists[i].degree]++;
    }

    /* 压缩结果（只保留非零项） */
    size_t non_zero = 0;
    for (size_t i = 0; i <= max_degree; i++) {
        if (degree_counts[i] > 0) {
            non_zero++;
        }
    }

    size_t* deg_array = (size_t*)malloc(non_zero * sizeof(size_t));
    size_t* cnt_array = (size_t*)malloc(non_zero * sizeof(size_t));

    if (!deg_array || !cnt_array) {
        free(degree_counts);
        free(deg_array);
        free(cnt_array);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    size_t idx = 0;
    for (size_t i = 0; i <= max_degree; i++) {
        if (degree_counts[i] > 0) {
            deg_array[idx] = i;
            cnt_array[idx] = degree_counts[i];
            idx++;
        }
    }

    free(degree_counts);

    *degrees = deg_array;
    *counts = cnt_array;
    *num_bins = non_zero;

    return HALA_GRAPH_SUCCESS;
}

/* ========== 综合网络指标 ========== */

int hala_graph_compute_metrics(hala_graph_t* graph,
                               hala_network_metrics_t** metrics) {
    if (!graph || !metrics) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    size_t n = graph->num_vertices;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_network_metrics_t* m = (hala_network_metrics_t*)malloc(
        sizeof(hala_network_metrics_t));
    if (!m) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    m->local_clustering = (double*)malloc(n * sizeof(double));
    if (!m->local_clustering) {
        free(m);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 计算局部聚类系数 */
    double total_clustering = 0.0;
    for (size_t i = 0; i < n; i++) {
        m->local_clustering[i] = hala_graph_clustering_coefficient(graph, i);
        total_clustering += m->local_clustering[i];
    }
    m->global_clustering = total_clustering / n;

    /* 计算平均路径长度和直径 (使用BFS) */
    double total_path_length = 0.0;
    size_t path_count = 0;
    m->diameter = 0.0;

    for (size_t s = 0; s < n; s++) {
        int* dist = (int*)malloc(n * sizeof(int));
        if (!dist) continue;

        for (size_t i = 0; i < n; i++) {
            dist[i] = -1;
        }
        dist[s] = 0;

        /* BFS */
        size_t* queue = (size_t*)malloc(n * sizeof(size_t));
        if (!queue) {
            free(dist);
            continue;
        }

        size_t queue_front = 0, queue_rear = 0;
        queue[queue_rear++] = s;

        while (queue_front < queue_rear) {
            size_t v = queue[queue_front++];

            hala_adjacency_list_t* list = &adj_lists[v];
            for (size_t i = 0; i < list->degree; i++) {
                size_t w = list->neighbors[i];
                if (dist[w] < 0) {
                    dist[w] = dist[v] + 1;
                    queue[queue_rear++] = w;
                }
            }
        }

        /* 统计距离 */
        for (size_t i = 0; i < n; i++) {
            if (i != s && dist[i] >= 0) {
                total_path_length += dist[i];
                path_count++;
                if (dist[i] > m->diameter) {
                    m->diameter = dist[i];
                }
            }
        }

        free(dist);
        free(queue);
    }

    m->average_path_length = (path_count > 0) ? (total_path_length / path_count) : 0.0;

    /* 计算度分布 */
    m->max_degree = 0;
    for (size_t i = 0; i < n; i++) {
        if (adj_lists[i].degree > m->max_degree) {
            m->max_degree = adj_lists[i].degree;
        }
    }

    m->degree_distribution = (double*)calloc(m->max_degree + 1, sizeof(double));
    if (!m->degree_distribution) {
        free(m->local_clustering);
        free(m);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        m->degree_distribution[adj_lists[i].degree] += 1.0;
    }

    /* 归一化度分布 */
    for (size_t i = 0; i <= m->max_degree; i++) {
        m->degree_distribution[i] /= n;
    }

    *metrics = m;
    return HALA_GRAPH_SUCCESS;
}

void hala_network_metrics_destroy(hala_network_metrics_t* metrics) {
    if (metrics) {
        free(metrics->local_clustering);
        free(metrics->degree_distribution);
        free(metrics);
    }
}
