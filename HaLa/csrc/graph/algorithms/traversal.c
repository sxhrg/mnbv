/**
 * 图遍历算法实现
 * BFS (广度优先搜索) 和 DFS (深度优先搜索)
 */

#include "../hala_graph.h"
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

/* ========== 队列数据结构 (用于BFS) ========== */

typedef struct {
    hala_vertex_id_t* data;
    size_t front;
    size_t rear;
    size_t capacity;
} queue_t;

static queue_t* queue_create(size_t capacity) {
    queue_t* q = (queue_t*)malloc(sizeof(queue_t));
    if (!q) return NULL;

    q->data = (hala_vertex_id_t*)malloc(capacity * sizeof(hala_vertex_id_t));
    if (!q->data) {
        free(q);
        return NULL;
    }

    q->front = 0;
    q->rear = 0;
    q->capacity = capacity;
    return q;
}

static void queue_destroy(queue_t* q) {
    if (q) {
        free(q->data);
        free(q);
    }
}

static bool queue_is_empty(queue_t* q) {
    return q->front == q->rear;
}

static int queue_enqueue(queue_t* q, hala_vertex_id_t vertex) {
    if ((q->rear + 1) % q->capacity == q->front) {
        return HALA_GRAPH_ERROR_MEMORY;  /* 队列满 */
    }
    q->data[q->rear] = vertex;
    q->rear = (q->rear + 1) % q->capacity;
    return HALA_GRAPH_SUCCESS;
}

static hala_vertex_id_t queue_dequeue(queue_t* q) {
    hala_vertex_id_t vertex = q->data[q->front];
    q->front = (q->front + 1) % q->capacity;
    return vertex;
}

/* ========== BFS 广度优先搜索 ========== */

int hala_graph_bfs(hala_graph_t* graph, hala_vertex_id_t start,
                   hala_vertex_visitor_t visitor, void* user_data) {
    if (!graph || start >= graph->num_vertices) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;  /* 目前只支持邻接表 */
    }

    bool* visited = (bool*)calloc(graph->num_vertices, sizeof(bool));
    if (!visited) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    queue_t* q = queue_create(graph->num_vertices + 1);
    if (!q) {
        free(visited);
        return HALA_GRAPH_ERROR_MEMORY;
    }

    hala_adjacency_list_t* adj_lists = (hala_adjacency_list_t*)graph->storage;

    /* 开始BFS */
    visited[start] = true;
    queue_enqueue(q, start);

    if (visitor) {
        visitor(start, user_data);
    }

    while (!queue_is_empty(q)) {
        hala_vertex_id_t current = queue_dequeue(q);
        hala_adjacency_list_t* list = &adj_lists[current];

        for (size_t i = 0; i < list->degree; i++) {
            hala_vertex_id_t neighbor = list->neighbors[i];
            if (!visited[neighbor]) {
                visited[neighbor] = true;
                queue_enqueue(q, neighbor);

                if (visitor) {
                    visitor(neighbor, user_data);
                }
            }
        }
    }

    queue_destroy(q);
    free(visited);
    return HALA_GRAPH_SUCCESS;
}

/* ========== DFS 深度优先搜索 (递归实现) ========== */

typedef struct {
    bool* visited;
    hala_adjacency_list_t* adj_lists;
    hala_vertex_visitor_t visitor;
    void* user_data;
} dfs_context_t;

static void dfs_recursive(hala_vertex_id_t vertex, dfs_context_t* ctx) {
    ctx->visited[vertex] = true;

    if (ctx->visitor) {
        ctx->visitor(vertex, ctx->user_data);
    }

    hala_adjacency_list_t* list = &ctx->adj_lists[vertex];
    for (size_t i = 0; i < list->degree; i++) {
        hala_vertex_id_t neighbor = list->neighbors[i];
        if (!ctx->visited[neighbor]) {
            dfs_recursive(neighbor, ctx);
        }
    }
}

int hala_graph_dfs(hala_graph_t* graph, hala_vertex_id_t start,
                   hala_vertex_visitor_t visitor, void* user_data) {
    if (!graph || start >= graph->num_vertices) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    if (graph->storage_format != 0) {
        return HALA_GRAPH_ERROR_INVALID;
    }

    dfs_context_t ctx;
    ctx.visited = (bool*)calloc(graph->num_vertices, sizeof(bool));
    if (!ctx.visited) {
        return HALA_GRAPH_ERROR_MEMORY;
    }

    ctx.adj_lists = (hala_adjacency_list_t*)graph->storage;
    ctx.visitor = visitor;
    ctx.user_data = user_data;

    dfs_recursive(start, &ctx);

    free(ctx.visited);
    return HALA_GRAPH_SUCCESS;
}
