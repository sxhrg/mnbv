/**
 * 最短路径算法实现
 * Dijkstra, Bellman-Ford, Floyd-Warshall, A*
 */

#include "../hala_graph.h"
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include <math.h>
#include <stdbool.h>

#define INFINITY_DIST DBL_MAX

/* ========== 优先队列 (最小堆，用于Dijkstra) ========== */

typedef struct {
    hala_vertex_id_t vertex;
    double distance;
} heap_node_t;

typedef struct {
    heap_node_t* nodes;
    size_t size;
    size_t capacity;
} min_heap_t;

static min_heap_t* min_heap_create(size_t capacity) {
    min_heap_t* heap = (min_heap_t*)malloc(sizeof(min_heap_t));
    if (!heap) return NULL;

    heap->nodes = (heap_node_t*)malloc(capacity * sizeof(heap_node_t));
    if (!heap->nodes) {
        free(heap);
        return NULL;
    }

    heap->size = 0;
    heap->capacity = capacity;
    return heap;
}

static void min_heap_destroy(min_heap_t* heap) {
    if (heap) {
        free(heap->nodes);
        free(heap);
    }
}

static void min_heap_swap(heap_node_t* a, heap_node_t* b) {
    heap_node_t temp = *a;
    *a = *b;
    *b = temp;
}

static void min_heap_heapify_down(min_heap_t* heap, size_t idx) {
    size_t smallest = idx;
    size_t left = 2 * idx + 1;
    size_t right = 2 * idx + 2;

    if (left < heap->size && heap->nodes[left].distance < heap->nodes[smallest].distance) {
        smallest = left;
    }

    if (right < heap->size && heap->nodes[right].distance < heap->nodes[smallest].distance) {
        smallest = right;
    }

    if (smallest != idx) {
        min_heap_swap(&heap->nodes[idx], &heap->nodes[smallest]);
        min_heap_heapify_down(heap, smallest);
    }
}

static void min_heap_heapify_up(min_heap_t* heap, size_t idx) {
    while (idx > 0) {
        size_t parent = (idx - 1) / 2;
        if (heap->nodes[parent].distance <= heap->nodes[idx].distance) {
            break;
        }
        min_heap_swap(&heap->nodes[idx], &heap->nodes[parent]);
        idx = parent;
    }
}

static int min_heap_insert(min_heap_t* heap, hala_vertex_id_t vertex, double distance) {
    if (heap->size >= heap->capacity) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    heap->nodes[heap->size].vertex = vertex;
    heap->nodes[heap->size].distance = distance;
    min_heap_heapify_up(heap, heap->size);
    heap->size++;

    return HALA_GRAPH_SUCCESS;
}

static heap_node_t min_heap_extract_min(min_heap_t* heap) {
    heap_node_t min = heap->nodes[0];
    heap->nodes[0] = heap->nodes[heap->size - 1];
    heap->size--;
    min_heap_heapify_down(heap, 0);
    return min;
}

static bool min_heap_is_empty(min_heap_t* heap) {
    return heap->size == 0;
}

/* ========== Dijkstra 算法 ========== */

int hala_graph_dijkstra(hala_graph_t* graph, hala_vertex_id_t source,
                        hala_shortest_path_result_t** result) {
    if (!graph || source >= graph->num_vertices || !result) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_shortest_path_result_t* res = (hala_shortest_path_result_t*)malloc(
        sizeof(hala_shortest_path_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    res->num_vertices = graph->num_vertices;
    res->distances = (double*)malloc(graph->num_vertices * sizeof(double));
    res->predecessors = (hala_vertex_id_t*)malloc(graph->num_vertices * sizeof(hala_vertex_id_t));

    if (!res->distances || !res->predecessors) {
        free(res->distances);
        free(res->predecessors);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 初始化 */
    for (size_t i = 0; i < graph->num_vertices; i++) {
        res->distances[i] = INFINITY_DIST;
        res->predecessors[i] = (hala_vertex_id_t)-1;
    }
    res->distances[source] = 0.0;

    min_heap_t* heap = min_heap_create(graph->num_vertices * 2);
    if (!heap) {
        free(res->distances);
        free(res->predecessors);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    bool* visited = (bool*)calloc(graph->num_vertices, sizeof(bool));
    if (!visited) {
        min_heap_destroy(heap);
        free(res->distances);
        free(res->predecessors);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    min_heap_insert(heap, source, 0.0);

    while (!min_heap_is_empty(heap)) {
        heap_node_t node = min_heap_extract_min(heap);
        hala_vertex_id_t u = node.vertex;

        if (visited[u]) continue;
        visited[u] = true;

        hala_adjacency_list_t* list = &adj_lists[u];
        for (size_t i = 0; i < list->degree; i++) {
            hala_vertex_id_t v = list->neighbors[i];
            double weight = list->weights[i];

            if (weight < 0) {
                /* Dijkstra不支持负权边 */
                free(visited);
                min_heap_destroy(heap);
                free(res->distances);
                free(res->predecessors);
                free(res);
                return HALA_GRAPH_ERROR_INVALID;
            }

            double new_dist = res->distances[u] + weight;
            if (new_dist < res->distances[v]) {
                res->distances[v] = new_dist;
                res->predecessors[v] = u;
                min_heap_insert(heap, v, new_dist);
            }
        }
    }

    free(visited);
    min_heap_destroy(heap);
    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== Bellman-Ford 算法 ========== */

int hala_graph_bellman_ford(hala_graph_t* graph, hala_vertex_id_t source,
                            hala_shortest_path_result_t** result) {
    if (!graph || source >= graph->num_vertices || !result) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_shortest_path_result_t* res = (hala_shortest_path_result_t*)malloc(
        sizeof(hala_shortest_path_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    res->num_vertices = graph->num_vertices;
    res->distances = (double*)malloc(graph->num_vertices * sizeof(double));
    res->predecessors = (hala_vertex_id_t*)malloc(graph->num_vertices * sizeof(hala_vertex_id_t));

    if (!res->distances || !res->predecessors) {
        free(res->distances);
        free(res->predecessors);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 初始化 */
    for (size_t i = 0; i < graph->num_vertices; i++) {
        res->distances[i] = INFINITY_DIST;
        res->predecessors[i] = (hala_vertex_id_t)-1;
    }
    res->distances[source] = 0.0;

    /* 松弛操作 V-1 次 */
    for (size_t iter = 0; iter < graph->num_vertices - 1; iter++) {
        bool updated = false;

        for (size_t u = 0; u < graph->num_vertices; u++) {
            if (res->distances[u] == INFINITY_DIST) continue;

            hala_adjacency_list_t* list = &adj_lists[u];
            for (size_t i = 0; i < list->degree; i++) {
                hala_vertex_id_t v = list->neighbors[i];
                double weight = list->weights[i];

                double new_dist = res->distances[u] + weight;
                if (new_dist < res->distances[v]) {
                    res->distances[v] = new_dist;
                    res->predecessors[v] = u;
                    updated = true;
                }
            }
        }

        if (!updated) break;  /* 提前终止 */
    }

    /* 检测负权环 */
    for (size_t u = 0; u < graph->num_vertices; u++) {
        if (res->distances[u] == INFINITY_DIST) continue;

        hala_adjacency_list_t* list = &adj_lists[u];
        for (size_t i = 0; i < list->degree; i++) {
            hala_vertex_id_t v = list->neighbors[i];
            double weight = list->weights[i];

            if (res->distances[u] + weight < res->distances[v]) {
                /* 存在负权环 */
                free(res->distances);
                free(res->predecessors);
                free(res);
                return HALA_GRAPH_ERROR_INVALID;
            }
        }
    }

    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== Floyd-Warshall 算法 ========== */

int hala_graph_floyd_warshall(hala_graph_t* graph, double** dist_matrix) {
    if (!graph || !dist_matrix) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    size_t n = graph->num_vertices;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    /* 分配距离矩阵 */
    double* dist = (double*)malloc(n * n * sizeof(double));
    if (!dist) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 初始化 */
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            if (i == j) {
                dist[i * n + j] = 0.0;
            } else {
                dist[i * n + j] = INFINITY_DIST;
            }
        }
    }

    /* 填充边权重 */
    for (size_t u = 0; u < n; u++) {
        hala_adjacency_list_t* list = &adj_lists[u];
        for (size_t i = 0; i < list->degree; i++) {
            hala_vertex_id_t v = list->neighbors[i];
            dist[u * n + v] = list->weights[i];
        }
    }

    /* Floyd-Warshall 动态规划 */
    for (size_t k = 0; k < n; k++) {
        for (size_t i = 0; i < n; i++) {
            for (size_t j = 0; j < n; j++) {
                if (dist[i * n + k] != INFINITY_DIST &&
                    dist[k * n + j] != INFINITY_DIST) {
                    double new_dist = dist[i * n + k] + dist[k * n + j];
                    if (new_dist < dist[i * n + j]) {
                        dist[i * n + j] = new_dist;
                    }
                }
            }
        }
    }

    *dist_matrix = dist;
    return HALA_GRAPH_SUCCESS;
}

/* ========== A* 算法 ========== */

int hala_graph_astar(hala_graph_t* graph, hala_vertex_id_t source,
                     hala_vertex_id_t target, double (*heuristic)(hala_vertex_id_t),
                     hala_shortest_path_result_t** result) {
    if (!graph || source >= graph->num_vertices ||
        target >= graph->num_vertices || !heuristic || !result) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_shortest_path_result_t* res = (hala_shortest_path_result_t*)malloc(
        sizeof(hala_shortest_path_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    res->num_vertices = graph->num_vertices;
    res->distances = (double*)malloc(graph->num_vertices * sizeof(double));
    res->predecessors = (hala_vertex_id_t*)malloc(graph->num_vertices * sizeof(hala_vertex_id_t));

    if (!res->distances || !res->predecessors) {
        free(res->distances);
        free(res->predecessors);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 初始化 */
    for (size_t i = 0; i < graph->num_vertices; i++) {
        res->distances[i] = INFINITY_DIST;
        res->predecessors[i] = (hala_vertex_id_t)-1;
    }
    res->distances[source] = 0.0;

    min_heap_t* heap = min_heap_create(graph->num_vertices * 2);
    if (!heap) {
        free(res->distances);
        free(res->predecessors);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    bool* visited = (bool*)calloc(graph->num_vertices, sizeof(bool));
    if (!visited) {
        min_heap_destroy(heap);
        free(res->distances);
        free(res->predecessors);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    double h_source = heuristic(source);
    min_heap_insert(heap, source, h_source);

    while (!min_heap_is_empty(heap)) {
        heap_node_t node = min_heap_extract_min(heap);
        hala_vertex_id_t u = node.vertex;

        if (u == target) {
            break;  /* 找到目标 */
        }

        if (visited[u]) continue;
        visited[u] = true;

        hala_adjacency_list_t* list = &adj_lists[u];
        for (size_t i = 0; i < list->degree; i++) {
            hala_vertex_id_t v = list->neighbors[i];
            double weight = list->weights[i];

            double new_dist = res->distances[u] + weight;
            if (new_dist < res->distances[v]) {
                res->distances[v] = new_dist;
                res->predecessors[v] = u;
                double f_score = new_dist + heuristic(v);
                min_heap_insert(heap, v, f_score);
            }
        }
    }

    free(visited);
    min_heap_destroy(heap);
    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== 结果销毁 ========== */

void hala_shortest_path_result_destroy(hala_shortest_path_result_t* result) {
    if (result) {
        free(result->distances);
        free(result->predecessors);
        free(result);
    }
}
