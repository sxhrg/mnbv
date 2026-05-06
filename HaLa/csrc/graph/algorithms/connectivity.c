/**
 * 连通性分析算法实现
 * 连通分量、强连通分量
 */

#include "../hala_graph.h"
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

/* ========== 连通分量 (无向图，使用DFS) ========== */

static void dfs_component(hala_graph_t* graph, hala_vertex_id_t vertex,
                         bool* visited, int* component_ids, int component_id) {
    visited[vertex] = true;
    component_ids[vertex] = component_id;

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;
    hala_adjacency_list_t* list = &adj_lists[vertex];

    for (size_t i = 0; i < list->degree; i++) {
        hala_vertex_id_t neighbor = list->neighbors[i];
        if (!visited[neighbor]) {
            dfs_component(graph, neighbor, visited, component_ids, component_id);
        }
    }
}

int hala_graph_connected_components(hala_graph_t* graph,
                                   hala_connectivity_result_t** result) {
    if (!graph || !result) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    size_t n = graph->num_vertices;

    hala_connectivity_result_t* res = (hala_connectivity_result_t*)malloc(
        sizeof(hala_connectivity_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    res->component_ids = (int*)malloc(n * sizeof(int));
    bool* visited = (bool*)calloc(n, sizeof(bool));

    if (!res->component_ids || !visited) {
        free(res->component_ids);
        free(visited);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    /* DFS遍历找连通分量 */
    int num_components = 0;
    for (size_t i = 0; i < n; i++) {
        if (!visited[i]) {
            dfs_component(graph, i, visited, res->component_ids, num_components);
            num_components++;
        }
    }

    res->num_components = num_components;

    /* 统计每个分量的大小 */
    res->component_sizes = (size_t*)calloc(num_components, sizeof(size_t));
    if (!res->component_sizes) {
        free(res->component_ids);
        free(visited);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        res->component_sizes[res->component_ids[i]]++;
    }

    free(visited);
    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== 强连通分量 (有向图，使用Tarjan算法) ========== */

typedef struct {
    int* dfn;           /* DFS序号 */
    int* low;           /* 能回溯到的最小DFS序号 */
    bool* on_stack;     /* 是否在栈中 */
    int* stack;
    int stack_top;
    int* component_ids;
    int index;
    int num_components;
    hala_adjacency_list_t* adj_lists;
} tarjan_context_t;

static void tarjan_dfs(tarjan_context_t* ctx, int v) {
    ctx->dfn[v] = ctx->low[v] = ctx->index++;
    ctx->stack[ctx->stack_top++] = v;
    ctx->on_stack[v] = true;

    hala_adjacency_list_t* list = &ctx->adj_lists[v];
    for (size_t i = 0; i < list->degree; i++) {
        int w = list->neighbors[i];

        if (ctx->dfn[w] == -1) {
            tarjan_dfs(ctx, w);
            if (ctx->low[w] < ctx->low[v]) {
                ctx->low[v] = ctx->low[w];
            }
        } else if (ctx->on_stack[w]) {
            if (ctx->dfn[w] < ctx->low[v]) {
                ctx->low[v] = ctx->dfn[w];
            }
        }
    }

    /* 找到强连通分量的根 */
    if (ctx->dfn[v] == ctx->low[v]) {
        int w;
        do {
            w = ctx->stack[--ctx->stack_top];
            ctx->on_stack[w] = false;
            ctx->component_ids[w] = ctx->num_components;
        } while (w != v);
        ctx->num_components++;
    }
}

int hala_graph_strongly_connected_components(hala_graph_t* graph,
                                            hala_connectivity_result_t** result) {
    if (!graph || !result) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->type != HALA_GRAPH_DIRECTED) {
        /* 无向图直接调用连通分量算法 */
        return hala_graph_connected_components(graph, result);
    }

    size_t n = graph->num_vertices;

    hala_connectivity_result_t* res = (hala_connectivity_result_t*)malloc(
        sizeof(hala_connectivity_result_t));
    if (!res) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    tarjan_context_t ctx;
    ctx.dfn = (int*)malloc(n * sizeof(int));
    ctx.low = (int*)malloc(n * sizeof(int));
    ctx.on_stack = (bool*)calloc(n, sizeof(bool));
    ctx.stack = (int*)malloc(n * sizeof(int));
    ctx.component_ids = (int*)malloc(n * sizeof(int));

    if (!ctx.dfn || !ctx.low || !ctx.on_stack || !ctx.stack || !ctx.component_ids) {
        free(ctx.dfn);
        free(ctx.low);
        free(ctx.on_stack);
        free(ctx.stack);
        free(ctx.component_ids);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        ctx.dfn[i] = -1;
        ctx.low[i] = -1;
    }

    ctx.stack_top = 0;
    ctx.index = 0;
    ctx.num_components = 0;
    ctx.adj_lists = (hala_adjacency_list_t*)graph->storage;

    /* Tarjan算法 */
    for (size_t i = 0; i < n; i++) {
        if (ctx.dfn[i] == -1) {
            tarjan_dfs(&ctx, i);
        }
    }

    res->component_ids = ctx.component_ids;
    res->num_components = ctx.num_components;

    /* 统计每个分量的大小 */
    res->component_sizes = (size_t*)calloc(ctx.num_components, sizeof(size_t));
    if (!res->component_sizes) {
        free(ctx.dfn);
        free(ctx.low);
        free(ctx.on_stack);
        free(ctx.stack);
        free(res->component_ids);
        free(res);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    for (size_t i = 0; i < n; i++) {
        res->component_sizes[res->component_ids[i]]++;
    }

    free(ctx.dfn);
    free(ctx.low);
    free(ctx.on_stack);
    free(ctx.stack);

    *result = res;
    return HALA_GRAPH_SUCCESS;
}

/* ========== 判断图是否连通 ========== */

bool hala_graph_is_connected(hala_graph_t* graph) {
    if (!graph || graph->num_vertices == 0) {
        return false;
    }

    hala_connectivity_result_t* result = NULL;
    int ret = hala_graph_connected_components(graph, &result);

    if (ret != HALA_GRAPH_SUCCESS || !result) {
        return false;
    }

    bool connected = (result->num_components == 1);
    hala_connectivity_result_destroy(result);

    return connected;
}

/* ========== 结果销毁 ========== */

void hala_connectivity_result_destroy(hala_connectivity_result_t* result) {
    if (result) {
        free(result->component_ids);
        free(result->component_sizes);
        free(result);
    }
}
