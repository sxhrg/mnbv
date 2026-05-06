/**
 * 动态图与时序图支持
 */

#include "../hala_graph.h"
#include <stdlib.h>
#include <string.h>

/* 动态图内部结构 */
struct hala_dynamic_graph {
    hala_edge_t* edges;
    size_t num_edges;
    size_t capacity;
    size_t num_vertices;
    int64_t min_timestamp;
    int64_t max_timestamp;
};

hala_dynamic_graph_t* hala_dynamic_graph_create(size_t initial_vertices) {
    hala_dynamic_graph_t* graph = (hala_dynamic_graph_t*)malloc(
        sizeof(hala_dynamic_graph_t));
    if (!graph) {
        return NULL;
    }

    graph->capacity = 1024;
    graph->edges = (hala_edge_t*)malloc(graph->capacity * sizeof(hala_edge_t));
    if (!graph->edges) {
        free(graph);
        return NULL;
    }

    graph->num_edges = 0;
    graph->num_vertices = initial_vertices;
    graph->min_timestamp = 0;
    graph->max_timestamp = 0;

    return graph;
}

void hala_dynamic_graph_destroy(hala_dynamic_graph_t* graph) {
    if (graph) {
        free(graph->edges);
        free(graph);
    }
}

int hala_dynamic_graph_add_edge_at_time(hala_dynamic_graph_t* graph,
                                       hala_vertex_id_t src,
                                       hala_vertex_id_t dst,
                                       double weight,
                                       int64_t timestamp) {
    if (!graph) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    /* 扩容 */
    if (graph->num_edges >= graph->capacity) {
        size_t new_capacity = graph->capacity * 2;
        hala_edge_t* new_edges = (hala_edge_t*)realloc(
            graph->edges, new_capacity * sizeof(hala_edge_t));
        if (!new_edges) {
            return HALA_GRAPH_ERROR_MEMORY;
        }
        graph->edges = new_edges;
        graph->capacity = new_capacity;
    }

    /* 添加边 */
    graph->edges[graph->num_edges].src = src;
    graph->edges[graph->num_edges].dst = dst;
    graph->edges[graph->num_edges].weight = weight;
    graph->edges[graph->num_edges].timestamp = timestamp;
    graph->num_edges++;

    /* 更新顶点数 */
    if (src >= graph->num_vertices) {
        graph->num_vertices = src + 1;
    }
    if (dst >= graph->num_vertices) {
        graph->num_vertices = dst + 1;
    }

    /* 更新时间戳范围 */
    if (graph->num_edges == 1) {
        graph->min_timestamp = timestamp;
        graph->max_timestamp = timestamp;
    } else {
        if (timestamp < graph->min_timestamp) {
            graph->min_timestamp = timestamp;
        }
        if (timestamp > graph->max_timestamp) {
            graph->max_timestamp = timestamp;
        }
    }

    return HALA_GRAPH_SUCCESS;
}

int hala_dynamic_graph_snapshot(hala_dynamic_graph_t* graph,
                               int64_t timestamp,
                               hala_graph_t** snapshot) {
    if (!graph || !snapshot) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    /* 创建静态图快照 */
    hala_graph_t* g = hala_graph_create(graph->num_vertices, HALA_GRAPH_DIRECTED);
    if (!g) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 添加时间戳之前的所有边 */
    for (size_t i = 0; i < graph->num_edges; i++) {
        if (graph->edges[i].timestamp <= timestamp) {
            int ret = hala_graph_add_edge(g,
                                         graph->edges[i].src,
                                         graph->edges[i].dst,
                                         graph->edges[i].weight);
            if (ret != HALA_GRAPH_SUCCESS) {
                hala_graph_destroy(g);
                return ret;
            }
        }
    }

    *snapshot = g;
    return HALA_GRAPH_SUCCESS;
}
