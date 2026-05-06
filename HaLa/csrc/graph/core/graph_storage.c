/**
 * 图存储结构实现
 * 支持邻接表、CSR/CSC压缩存储、边表等多种格式
 */

#include "../hala_graph.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ========== 图对象创建与销毁 ========== */

hala_graph_t* hala_graph_create(size_t num_vertices, hala_graph_type_t type) {
    if (num_vertices == 0) {
        return NULL;
    }

    hala_graph_t* graph = (hala_graph_t*)calloc(1, sizeof(hala_graph_t));
    if (!graph) {
        return NULL;
    }

    graph->num_vertices = num_vertices;
    graph->num_edges = 0;
    graph->type = type;
    graph->weight_type = HALA_GRAPH_UNWEIGHTED;
    graph->temporal_type = HALA_GRAPH_STATIC;
    graph->storage_format = 0;  /* 默认邻接表 */

    /* 分配邻接表存储 */
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)calloc(
        num_vertices, sizeof(hala_adjacency_list_t));

    if (!adj_lists) {
        free(graph);
        return NULL;
    }

    for (size_t i = 0; i < num_vertices; i++) {
        adj_lists[i].capacity = 8;  /* 初始容量 */
        adj_lists[i].degree = 0;
        adj_lists[i].neighbors = (hala_vertex_id_t*)malloc(
            adj_lists[i].capacity * sizeof(hala_vertex_id_t));
        adj_lists[i].weights = (double*)malloc(
            adj_lists[i].capacity * sizeof(double));

        if (!adj_lists[i].neighbors || !adj_lists[i].weights) {
            for (size_t j = 0; j <= i; j++) {
                free(adj_lists[j].neighbors);
                free(adj_lists[j].weights);
            }
            free(adj_lists);
            free(graph);
            return NULL;
        }
    }

    graph->storage = adj_lists;
    return graph;
}

void hala_graph_destroy(hala_graph_t* graph) {
    if (!graph) return;

    if (graph->storage_format == 0) {  /* 邻接表 */
        hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;
        if (adj_lists) {
            for (size_t i = 0; i < graph->num_vertices; i++) {
                free(adj_lists[i].neighbors);
                free(adj_lists[i].weights);
            }
            free(adj_lists);
        }
    } else if (graph->storage_format == 1) {  /* CSR */
        hala_graph_csr_t* csr = (hala_graph_csr_t*)graph->storage;
        if (csr) {
            free(csr->col_indices);
            free(csr->row_ptr);
            free(csr->values);
            free(csr);
        }
    } else if (graph->storage_format == 2) {  /* CSC */
        hala_graph_csc_t* csc = (hala_graph_csc_t*)graph->storage;
        if (csc) {
            free(csc->row_indices);
            free(csc->col_ptr);
            free(csc->values);
            free(csc);
        }
    } else if (graph->storage_format == 3) {  /* 边表 */
        hala_edge_list_t* edges = (hala_edge_list_t*)graph->storage;
        if (edges) {
            free(edges->edges);
            free(edges);
        }
    }

    free(graph->metadata);
    free(graph);
}

/* ========== 边操作 ========== */

int hala_graph_add_edge(hala_graph_t* graph, hala_vertex_id_t src,
                        hala_vertex_id_t dst, double weight) {
    if (!graph || src >= graph->num_vertices || dst >= graph->num_vertices) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;  /* 只支持邻接表格式的动态添加 */
    }

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;
    hala_adjacency_list_t* list = &adj_lists[src];

    /* 检查是否需要扩容 */
    if (list->degree >= list->capacity) {
        size_t new_capacity = list->capacity * 2;
        hala_vertex_id_t* new_neighbors = (hala_vertex_id_t*)realloc(
            list->neighbors, new_capacity * sizeof(hala_vertex_id_t));
        double* new_weights = (double*)realloc(
            list->weights, new_capacity * sizeof(double));

        if (!new_neighbors || !new_weights) {
            return HALA_GRAPH_ERROR_MEMORY;
        }

        list->neighbors = new_neighbors;
        list->weights = new_weights;
        list->capacity = new_capacity;
    }

    /* 添加边 */
    list->neighbors[list->degree] = dst;
    list->weights[list->degree] = weight;
    list->degree++;
    graph->num_edges++;

    /* 无向图需要添加反向边 */
    if (graph->type == HALA_GRAPH_UNDIRECTED && src != dst) {
        hala_adjacency_list_t* rev_list = &adj_lists[dst];

        if (rev_list->degree >= rev_list->capacity) {
            size_t new_capacity = rev_list->capacity * 2;
            hala_vertex_id_t* new_neighbors = (hala_vertex_id_t*)realloc(
                rev_list->neighbors, new_capacity * sizeof(hala_vertex_id_t));
            double* new_weights = (double*)realloc(
                rev_list->weights, new_capacity * sizeof(double));

            if (!new_neighbors || !new_weights) {
                return HALA_GRAPH_ERROR_MEMORY;
            }

            rev_list->neighbors = new_neighbors;
            rev_list->weights = new_weights;
            rev_list->capacity = new_capacity;
        }

        rev_list->neighbors[rev_list->degree] = src;
        rev_list->weights[rev_list->degree] = weight;
        rev_list->degree++;
    }

    return HALA_GRAPH_SUCCESS;
}

int hala_graph_remove_edge(hala_graph_t* graph, hala_vertex_id_t src,
                           hala_vertex_id_t dst) {
    if (!graph || src >= graph->num_vertices || dst >= graph->num_vertices) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;
    hala_adjacency_list_t* list = &adj_lists[src];

    /* 查找并删除边 */
    for (size_t i = 0; i < list->degree; i++) {
        if (list->neighbors[i] == dst) {
            /* 移动后续元素 */
            memmove(&list->neighbors[i], &list->neighbors[i + 1],
                    (list->degree - i - 1) * sizeof(hala_vertex_id_t));
            memmove(&list->weights[i], &list->weights[i + 1],
                    (list->degree - i - 1) * sizeof(double));
            list->degree--;
            graph->num_edges--;

            /* 无向图删除反向边 */
            if (graph->type == HALA_GRAPH_UNDIRECTED && src != dst) {
                hala_adjacency_list_t* rev_list = &adj_lists[dst];
                for (size_t j = 0; j < rev_list->degree; j++) {
                    if (rev_list->neighbors[j] == src) {
                        memmove(&rev_list->neighbors[j], &rev_list->neighbors[j + 1],
                                (rev_list->degree - j - 1) * sizeof(hala_vertex_id_t));
                        memmove(&rev_list->weights[j], &rev_list->weights[j + 1],
                                (rev_list->degree - j - 1) * sizeof(double));
                        rev_list->degree--;
                        break;
                    }
                }
            }

            return HALA_GRAPH_SUCCESS;
        }
    }

    return HALA_GRAPH_ERROR_NOT_FOUND;
}

/* ========== 格式转换 ========== */

int hala_graph_to_csr(hala_graph_t* graph, hala_graph_csr_t** csr) {
    if (!graph || !csr) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    hala_graph_csr_t* result = (hala_graph_csr_t*)malloc(sizeof(hala_graph_csr_t));
    if (!result) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    result->num_vertices = graph->num_vertices;
    result->num_edges = graph->num_edges;

    result->row_ptr = (size_t*)malloc((graph->num_vertices + 1) * sizeof(size_t));
    result->col_indices = (hala_vertex_id_t*)malloc(graph->num_edges * sizeof(hala_vertex_id_t));
    result->values = (double*)malloc(graph->num_edges * sizeof(double));

    if (!result->row_ptr || !result->col_indices || !result->values) {
        free(result->row_ptr);
        free(result->col_indices);
        free(result->values);
        free(result);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 构建CSR */
    size_t edge_idx = 0;
    result->row_ptr[0] = 0;

    for (size_t i = 0; i < graph->num_vertices; i++) {
        for (size_t j = 0; j < adj_lists[i].degree; j++) {
            result->col_indices[edge_idx] = adj_lists[i].neighbors[j];
            result->values[edge_idx] = adj_lists[i].weights[j];
            edge_idx++;
        }
        result->row_ptr[i + 1] = edge_idx;
    }

    *csr = result;
    return HALA_GRAPH_SUCCESS;
}

int hala_graph_to_csc(hala_graph_t* graph, hala_graph_csc_t** csc) {
    if (!graph || !csc) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    /* 先转换为CSR，再转置为CSC */
    hala_graph_csr_t* csr_temp = NULL;
    int ret = hala_graph_to_csr(graph, &csr_temp);
    if (ret != HALA_GRAPH_SUCCESS) {
        return ret;
    }

    hala_graph_csc_t* result = (hala_graph_csc_t*)malloc(sizeof(hala_graph_csc_t));
    if (!result) {
        free(csr_temp->row_ptr);
        free(csr_temp->col_indices);
        free(csr_temp->values);
        free(csr_temp);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    result->num_vertices = graph->num_vertices;
    result->num_edges = graph->num_edges;

    result->col_ptr = (size_t*)calloc(graph->num_vertices + 1, sizeof(size_t));
    result->row_indices = (hala_vertex_id_t*)malloc(graph->num_edges * sizeof(hala_vertex_id_t));
    result->values = (double*)malloc(graph->num_edges * sizeof(double));

    if (!result->col_ptr || !result->row_indices || !result->values) {
        free(result->col_ptr);
        free(result->row_indices);
        free(result->values);
        free(result);
        free(csr_temp->row_ptr);
        free(csr_temp->col_indices);
        free(csr_temp->values);
        free(csr_temp);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 计算每列的度数 */
    for (size_t i = 0; i < graph->num_edges; i++) {
        result->col_ptr[csr_temp->col_indices[i] + 1]++;
    }

    /* 累加得到列指针 */
    for (size_t i = 1; i <= graph->num_vertices; i++) {
        result->col_ptr[i] += result->col_ptr[i - 1];
    }

    /* 填充行索引和值 */
    size_t* col_counters = (size_t*)calloc(graph->num_vertices, sizeof(size_t));
    if (!col_counters) {
        free(result->col_ptr);
        free(result->row_indices);
        free(result->values);
        free(result);
        free(csr_temp->row_ptr);
        free(csr_temp->col_indices);
        free(csr_temp->values);
        free(csr_temp);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t row = 0; row < graph->num_vertices; row++) {
        for (size_t idx = csr_temp->row_ptr[row]; idx < csr_temp->row_ptr[row + 1]; idx++) {
            hala_vertex_id_t col = csr_temp->col_indices[idx];
            size_t pos = result->col_ptr[col] + col_counters[col];
            result->row_indices[pos] = row;
            result->values[pos] = csr_temp->values[idx];
            col_counters[col]++;
        }
    }

    free(col_counters);
    free(csr_temp->row_ptr);
    free(csr_temp->col_indices);
    free(csr_temp->values);
    free(csr_temp);

    *csc = result;
    return HALA_GRAPH_SUCCESS;
}

int hala_graph_from_edge_list(hala_edge_list_t* edges, hala_graph_t** graph) {
    if (!edges || !graph || edges->num_edges == 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    /* 确定顶点数 */
    size_t max_vertex = 0;
    for (size_t i = 0; i < edges->num_edges; i++) {
        if (edges->edges[i].src > max_vertex) {
            max_vertex = edges->edges[i].src;
        }
        if (edges->edges[i].dst > max_vertex) {
            max_vertex = edges->edges[i].dst;
        }
    }

    size_t num_vertices = (edges->num_vertices > 0) ? edges->num_vertices : (max_vertex + 1);

    hala_graph_t* g = hala_graph_create(num_vertices, HALA_GRAPH_DIRECTED);
    if (!g) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 添加所有边 */
    for (size_t i = 0; i < edges->num_edges; i++) {
        int ret = hala_graph_add_edge(g, edges->edges[i].src,
                                     edges->edges[i].dst,
                                     edges->edges[i].weight);
        if (ret != HALA_GRAPH_SUCCESS) {
            hala_graph_destroy(g);
            return ret;
        }
    }

    *graph = g;
    return HALA_GRAPH_SUCCESS;
}

/* ========== 错误处理 ========== */

const char* hala_graph_get_error_string(int error_code) {
    switch (error_code) {
        case HALA_GRAPH_SUCCESS:
            return "Success";
        case HALA_GRAPH_ERROR_INVALID:
            return "Invalid argument";
        case HALA_GRAPH_ERROR_MEMORY:
            return "Memory allocation failed";
        case HALA_GRAPH_ERROR_NOT_FOUND:
            return "Element not found";
        case HALA_GRAPH_ERROR_IO:
            return "I/O error";
        case HALA_GRAPH_ERROR_FORMAT:
            return "Format error";
        case HALA_GRAPH_ERROR_CONVERGENCE:
            return "Algorithm did not converge";
        default:
            return "Unknown error";
    }
}
