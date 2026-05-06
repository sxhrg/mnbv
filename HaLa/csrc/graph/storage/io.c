/**
 * 图I/O与格式支持
 * 边表、邻接矩阵、GraphML等格式的读写
 */

#include "../hala_graph.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ========== 边表格式 ========== */

int hala_graph_load_edge_list(const char* filename, hala_graph_t** graph) {
    if (!filename || !graph) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    FILE* fp = fopen(filename, "r");
    if (!fp) {
        return HALA_GRAPH_ERROR_IO;
    }

    /* 第一遍：统计边数和最大顶点ID */
    size_t num_edges = 0;
    hala_vertex_id_t max_vertex = 0;
    hala_vertex_id_t src, dst;
    double weight;

    while (fscanf(fp, "%llu %llu %lf", &src, &dst, &weight) == 3) {
        num_edges++;
        if (src > max_vertex) max_vertex = src;
        if (dst > max_vertex) max_vertex = dst;
    }

    if (num_edges == 0) {
        fclose(fp);
        return HALA_GRAPH_ERROR_FORMAT;
    }

    size_t num_vertices = max_vertex + 1;

    /* 创建图 */
    hala_graph_t* g = hala_graph_create(num_vertices, HALA_GRAPH_DIRECTED);
    if (!g) {
        fclose(fp);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 第二遍：添加边 */
    rewind(fp);
    while (fscanf(fp, "%llu %llu %lf", &src, &dst, &weight) == 3) {
        int ret = hala_graph_add_edge(g, src, dst, weight);
        if (ret != HALA_GRAPH_SUCCESS) {
            hala_graph_destroy(g);
            fclose(fp);
            return ret;
        }
    }

    fclose(fp);
    *graph = g;
    return HALA_GRAPH_SUCCESS;
}

int hala_graph_save_edge_list(hala_graph_t* graph, const char* filename) {
    if (!graph || !filename) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    FILE* fp = fopen(filename, "w");
    if (!fp) {
        return HALA_GRAPH_ERROR_IO;
    }

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    for (size_t u = 0; u < graph->num_vertices; u++) {
        hala_adjacency_list_t* list = &adj_lists[u];
        for (size_t i = 0; i < list->degree; i++) {
            fprintf(fp, "%llu %llu %.6f\n", u, list->neighbors[i], list->weights[i]);
        }
    }

    fclose(fp);
    return HALA_GRAPH_SUCCESS;
}

/* ========== 邻接矩阵格式 ========== */

int hala_graph_load_adjacency_matrix(const char* filename, hala_graph_t** graph) {
    if (!filename || !graph) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    FILE* fp = fopen(filename, "r");
    if (!fp) {
        return HALA_GRAPH_ERROR_IO;
    }

    /* 读取矩阵维度 */
    size_t n;
    if (fscanf(fp, "%zu", &n) != 1 || n == 0) {
        fclose(fp);
        return HALA_GRAPH_ERROR_FORMAT;
    }

    /* 创建图 */
    hala_graph_t* g = hala_graph_create(n, HALA_GRAPH_DIRECTED);
    if (!g) {
        fclose(fp);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* 读取邻接矩阵 */
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            double weight;
            if (fscanf(fp, "%lf", &weight) != 1) {
                hala_graph_destroy(g);
                fclose(fp);
                return HALA_GRAPH_ERROR_FORMAT;
            }

            if (weight != 0.0) {
                int ret = hala_graph_add_edge(g, i, j, weight);
                if (ret != HALA_GRAPH_SUCCESS) {
                    hala_graph_destroy(g);
                    fclose(fp);
                    return ret;
                }
            }
        }
    }

    fclose(fp);
    *graph = g;
    return HALA_GRAPH_SUCCESS;
}

int hala_graph_save_adjacency_matrix(hala_graph_t* graph, const char* filename) {
    if (!graph || !filename) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    FILE* fp = fopen(filename, "w");
    if (!fp) {
        return HALA_GRAPH_ERROR_IO;
    }

    size_t n = graph->num_vertices;
    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    /* 写入维度 */
    fprintf(fp, "%zu\n", n);

    /* 构建邻接矩阵 */
    double** matrix = (double**)calloc(n, sizeof(double*));
    if (!matrix) {
        fclose(fp);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        matrix[i] = (double*)calloc(n, sizeof(double));
        if (!matrix[i]) {
            for (size_t j = 0; j < i; j++) {
                free(matrix[j]);
            }
            free(matrix);
            fclose(fp);
            return HALA_GRAPH_ERROR_MEMORY;
        }
    }

    /* 填充矩阵 */
    for (size_t u = 0; u < n; u++) {
        hala_adjacency_list_t* list = &adj_lists[u];
        for (size_t i = 0; i < list->degree; i++) {
            matrix[u][list->neighbors[i]] = list->weights[i];
        }
    }

    /* 写入矩阵 */
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            fprintf(fp, "%.6f ", matrix[i][j]);
        }
        fprintf(fp, "\n");
    }

    /* 清理 */
    for (size_t i = 0; i < n; i++) {
        free(matrix[i]);
    }
    free(matrix);

    fclose(fp);
    return HALA_GRAPH_SUCCESS;
}

/* ========== GraphML格式 (简化版) ========== */

int hala_graph_load_graphml(const char* filename, hala_graph_t** graph) {
    /* TODO: 实现完整的GraphML解析 */
    if (!filename || !graph) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    /* 暂时返回未实现 */
    return HALA_GRAPH_ERROR_FORMAT;
}

int hala_graph_save_graphml(hala_graph_t* graph, const char* filename) {
    if (!graph || !filename) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    FILE* fp = fopen(filename, "w");
    if (!fp) {
        return HALA_GRAPH_ERROR_IO;
    }

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    /* 写入GraphML头 */
    fprintf(fp, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    fprintf(fp, "<graphml xmlns=\"http://graphml.graphdrawing.org/xmlns\">\n");
    fprintf(fp, "  <key id=\"weight\" for=\"edge\" attr.name=\"weight\" attr.type=\"double\"/>\n");
    fprintf(fp, "  <graph id=\"G\" edgedefault=\"%s\">\n",
            graph->type == HALA_GRAPH_DIRECTED ? "directed" : "undirected");

    /* 写入节点 */
    for (size_t i = 0; i < graph->num_vertices; i++) {
        fprintf(fp, "    <node id=\"n%zu\"/>\n", i);
    }

    /* 写入边 */
    for (size_t u = 0; u < graph->num_vertices; u++) {
        hala_adjacency_list_t* list = &adj_lists[u];
        for (size_t i = 0; i < list->degree; i++) {
            fprintf(fp, "    <edge source=\"n%zu\" target=\"n%llu\">\n", u, list->neighbors[i]);
            fprintf(fp, "      <data key=\"weight\">%.6f</data>\n", list->weights[i]);
            fprintf(fp, "    </edge>\n");
        }
    }

    fprintf(fp, "  </graph>\n");
    fprintf(fp, "</graphml>\n");

    fclose(fp);
    return HALA_GRAPH_SUCCESS;
}
