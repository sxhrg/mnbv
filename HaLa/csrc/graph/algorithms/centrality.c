/**
 * 中心性度量算法实现
 * PageRank, Betweenness Centrality, Closeness Centrality, Degree Centrality
 */

#include "../hala_graph.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>

/* ========== PageRank 算法 ========== */

int hala_graph_pagerank(hala_graph_t* graph, double damping, int max_iter,
                       double tolerance, hala_centrality_result_t** result) {
    if (!graph || !result || damping < 0.0 || damping > 1.0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    size_t n = graph->num_vertices;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_centrality_result_t* res = (hala_centrality_result_t*)malloc(
        sizeof(hala_centrality_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    res->num_vertices = n;
    res->scores = (double*)malloc(n * sizeof(double));
    double* new_scores = (double*)malloc(n * sizeof(double));

    if (!res->scores || !new_scores) {
        free(res->scores);
        free(new_scores);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 初始化：均匀分布 */
    double init_score = 1.0 / n;
    for (size_t i = 0; i < n; i++) {
        res->scores[i] = init_score;
    }

    /* 计算出度 */
    size_t* out_degrees = (size_t*)calloc(n, sizeof(size_t));
    if (!out_degrees) {
        free(res->scores);
        free(new_scores);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        out_degrees[i] = adj_lists[i].degree;
    }

    /* 迭代计算 */
    bool converged = false;
    for (int iter = 0; iter < max_iter; iter++) {
        /* 初始化新分数 */
        double dangling_sum = 0.0;
        for (size_t i = 0; i < n; i++) {
            if (out_degrees[i] == 0) {
                dangling_sum += res->scores[i];
            }
            new_scores[i] = 0.0;
        }

        /* 分配分数 */
        for (size_t u = 0; u < n; u++) {
            if (out_degrees[u] > 0) {
                double contrib = res->scores[u] / out_degrees[u];
                hala_adjacency_list_t* list = &adj_lists[u];
                for (size_t i = 0; i < list->degree; i++) {
                    hala_vertex_id_t v = list->neighbors[i];
                    new_scores[v] += contrib;
                }
            }
        }

        /* 应用阻尼因子和悬挂节点贡献 */
        double dangling_contrib = dangling_sum / n;
        double diff = 0.0;
        for (size_t i = 0; i < n; i++) {
            new_scores[i] = (1.0 - damping) / n + damping * (new_scores[i] + dangling_contrib);
            diff += fabs(new_scores[i] - res->scores[i]);
        }

        /* 交换分数 */
        double* temp = res->scores;
        res->scores = new_scores;
        new_scores = temp;

        /* 检查收敛 */
        if (diff < tolerance) {
            converged = true;
            break;
        }
    }

    free(new_scores);
    free(out_degrees);

    if (!converged) {
        free(res->scores);
        free(res);
        return HALA_GRAPH_ERROR_CONVERGENCE;
    }

    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== Betweenness Centrality (基于Brandes算法) ========== */

int hala_graph_betweenness_centrality(hala_graph_t* graph,
                                     hala_centrality_result_t** result) {
    if (!graph || !result) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    size_t n = graph->num_vertices;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_centrality_result_t* res = (hala_centrality_result_t*)malloc(
        sizeof(hala_centrality_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    res->num_vertices = n;
    res->scores = (double*)calloc(n, sizeof(double));
    if (!res->scores) {
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 为每个源节点运行BFS */
    for (size_t s = 0; s < n; s++) {
        /* 初始化 */
        double* sigma = (double*)calloc(n, sizeof(double));  /* 最短路径数 */
        int* dist = (int*)malloc(n * sizeof(int));
        double* delta = (double*)calloc(n, sizeof(double));  /* 依赖性 */

        if (!sigma || !dist || !delta) {
            free(sigma);
            free(dist);
            free(delta);
            free(res->scores);
            free(res);
            return HALA_GRAPH_ERROR_MEMORY;
        }

        for (size_t i = 0; i < n; i++) {
            dist[i] = -1;
        }

        sigma[s] = 1.0;
        dist[s] = 0;

        /* BFS */
        size_t* queue = (size_t*)malloc(n * sizeof(size_t));
        size_t* stack = (size_t*)malloc(n * sizeof(size_t));
        if (!queue || !stack) {
            free(sigma);
            free(dist);
            free(delta);
            free(queue);
            free(stack);
            free(res->scores);
            free(res);
            return HALA_GRAPH_ERROR_MEMORY;
        }

        size_t queue_front = 0, queue_rear = 0;
        size_t stack_top = 0;

        queue[queue_rear++] = s;

        while (queue_front < queue_rear) {
            size_t v = queue[queue_front++];
            stack[stack_top++] = v;

            hala_adjacency_list_t* list = &adj_lists[v];
            for (size_t i = 0; i < list->degree; i++) {
                size_t w = list->neighbors[i];

                /* 第一次发现w */
                if (dist[w] < 0) {
                    queue[queue_rear++] = w;
                    dist[w] = dist[v] + 1;
                }

                /* 最短路径经过v到w */
                if (dist[w] == dist[v] + 1) {
                    sigma[w] += sigma[v];
                }
            }
        }

        /* 反向累积依赖性 */
        while (stack_top > 0) {
            size_t w = stack[--stack_top];

            hala_adjacency_list_t* list = &adj_lists[w];
            for (size_t i = 0; i < list->degree; i++) {
                size_t v = list->neighbors[i];

                if (dist[v] == dist[w] - 1) {
                    delta[v] += (sigma[v] / sigma[w]) * (1.0 + delta[w]);
                }
            }

            if (w != s) {
                res->scores[w] += delta[w];
            }
        }

        free(sigma);
        free(dist);
        free(delta);
        free(queue);
        free(stack);
    }

    /* 无向图需要除以2 */
    if (graph->type == HALA_GRAPH_UNDIRECTED) {
        for (size_t i = 0; i < n; i++) {
            res->scores[i] /= 2.0;
        }
    }

    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== Closeness Centrality ========== */

int hala_graph_closeness_centrality(hala_graph_t* graph,
                                   hala_centrality_result_t** result) {
    if (!graph || !result) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    size_t n = graph->num_vertices;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_centrality_result_t* res = (hala_centrality_result_t*)malloc(
        sizeof(hala_centrality_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    res->num_vertices = n;
    res->scores = (double*)calloc(n, sizeof(double));
    if (!res->scores) {
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 为每个节点计算到其他节点的最短距离和 */
    for (size_t s = 0; s < n; s++) {
        int* dist = (int*)malloc(n * sizeof(int));
        if (!dist) {
            free(res->scores);
            free(res);
            return HALA_GRAPH_ERROR_MEMORY;
        }

        for (size_t i = 0; i < n; i++) {
            dist[i] = -1;
        }
        dist[s] = 0;

        /* BFS计算最短距离 */
        size_t* queue = (size_t*)malloc(n * sizeof(size_t));
        if (!queue) {
            free(dist);
            free(res->scores);
            free(res);
            return HALA_GRAPH_ERROR_MEMORY;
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

        /* 计算距离和 */
        double total_dist = 0.0;
        size_t reachable = 0;
        for (size_t i = 0; i < n; i++) {
            if (i != s && dist[i] >= 0) {
                total_dist += dist[i];
                reachable++;
            }
        }

        /* Closeness = (n-1) / sum(distances) */
        if (total_dist > 0.0 && reachable > 0) {
            res->scores[s] = reachable / total_dist;
        } else {
            res->scores[s] = 0.0;
        }

        free(dist);
        free(queue);
    }

    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== Degree Centrality ========== */

int hala_graph_degree_centrality(hala_graph_t* graph,
                                 hala_centrality_result_t** result) {
    if (!graph || !result) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    size_t n = graph->num_vertices;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_centrality_result_t* res = (hala_centrality_result_t*)malloc(
        sizeof(hala_centrality_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    res->num_vertices = n;
    res->scores = (double*)malloc(n * sizeof(double));
    if (!res->scores) {
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 计算归一化度中心性 */
    double norm_factor = (n > 1) ? (1.0 / (n - 1)) : 1.0;

    for (size_t i = 0; i < n; i++) {
        res->scores[i] = adj_lists[i].degree * norm_factor;
    }

    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== 结果销毁 ========== */

void hala_centrality_result_destroy(hala_centrality_result_t* result) {
    if (result) {
        free(result->scores);
        free(result);
    }
}
