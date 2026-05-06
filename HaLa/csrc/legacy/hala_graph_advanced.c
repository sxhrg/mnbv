/**
 * hala_graph_advanced.c -- Connectivity, topological sort, max flow,
 *                          bipartite check, cycle detection, metrics,
 *                          generators, and self-tests.
 *
 * Pure C11, self-contained.
 * Copyright (c) HaLa Project
 */

#include "hala_graph.h"
#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include <stdio.h>
#include <assert.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ================================================================== */
/*  Internal: Simple adjacency list (same pattern as hala_graph_core)  */
/* ================================================================== */

typedef struct {
    int *head;      /* head[node] = first edge index, -1 if none */
    int *next;      /* next[edge] = next edge index from same source */
    int *to;        /* to[edge] = destination */
    double *weight; /* weight[edge] */
    int n_nodes;
    int n_edges;
} AdjList;

static int _adj_build(AdjList *a, const HalaGraph *g)
{
    int n = g->n_nodes;
    int ne = g->n_edges;
    a->n_nodes = n;
    a->n_edges = ne;
    a->head = (int *)malloc(n * sizeof(int));
    a->next = (int *)malloc(ne * sizeof(int));
    a->to = (int *)malloc(ne * sizeof(int));
    a->weight = (double *)malloc(ne * sizeof(double));
    if (!a->head || !a->next || !a->to || !a->weight) return -1;

    memset(a->head, -1, n * sizeof(int));

    int edge_idx = 0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < g->adj_count[i]; j++) {
            if (edge_idx >= ne) break;
            a->to[edge_idx] = g->edges[edge_idx].to;
            a->weight[edge_idx] = g->edges[edge_idx].weight;
            a->next[edge_idx] = a->head[i];
            a->head[i] = edge_idx;
            edge_idx++;
        }
    }
    return 0;
}

static void _adj_free(AdjList *a)
{
    free(a->head); free(a->next); free(a->to); free(a->weight);
}

/* Build a reverse adjacency list (all edges flipped) */
static int _adj_build_reverse(AdjList *a, const HalaGraph *g)
{
    int n = g->n_nodes;
    int ne = g->n_edges;
    a->n_nodes = n;
    a->n_edges = ne;
    a->head = (int *)malloc(n * sizeof(int));
    a->next = (int *)malloc(ne * sizeof(int));
    a->to = (int *)malloc(ne * sizeof(int));
    a->weight = (double *)malloc(ne * sizeof(double));
    if (!a->head || !a->next || !a->to || !a->weight) return -1;

    memset(a->head, -1, n * sizeof(int));

    /* First pass: determine source of each edge */
    int edge_idx = 0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < g->adj_count[i]; j++) {
            if (edge_idx >= ne) break;
            int dest = g->edges[edge_idx].to;
            /* Reverse: edge goes from dest -> i */
            a->to[edge_idx] = i;
            a->weight[edge_idx] = g->edges[edge_idx].weight;
            a->next[edge_idx] = a->head[dest];
            a->head[dest] = edge_idx;
            edge_idx++;
        }
    }
    return 0;
}

/* Build an undirected view: for directed graphs, add both directions */
static int _adj_build_undirected(AdjList *a, const HalaGraph *g)
{
    if (!g->directed) return _adj_build(a, g);

    int n = g->n_nodes;
    int ne = g->n_edges;
    int total = ne * 2;
    a->n_nodes = n;
    a->n_edges = total;
    a->head = (int *)malloc(n * sizeof(int));
    a->next = (int *)malloc(total * sizeof(int));
    a->to = (int *)malloc(total * sizeof(int));
    a->weight = (double *)malloc(total * sizeof(double));
    if (!a->head || !a->next || !a->to || !a->weight) return -1;

    memset(a->head, -1, n * sizeof(int));

    int edge_idx = 0;
    int out_idx = 0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < g->adj_count[i]; j++) {
            if (edge_idx >= ne) break;
            int dest = g->edges[edge_idx].to;
            double w = g->edges[edge_idx].weight;

            /* Forward edge: i -> dest */
            a->to[out_idx] = dest;
            a->weight[out_idx] = w;
            a->next[out_idx] = a->head[i];
            a->head[i] = out_idx;
            out_idx++;

            /* Reverse edge: dest -> i */
            a->to[out_idx] = i;
            a->weight[out_idx] = w;
            a->next[out_idx] = a->head[dest];
            a->head[dest] = out_idx;
            out_idx++;

            edge_idx++;
        }
    }
    a->n_edges = out_idx;
    return 0;
}


/* ================================================================== */
/*  Connectivity                                                       */
/* ================================================================== */

int hala_graph_is_connected(const HalaGraph *g)
{
    int n = g->n_nodes;
    if (n <= 1) return 1;

    /* For undirected: BFS from node 0, check all visited.
       For directed: treat as undirected (weak connectivity). */
    AdjList a;
    if (_adj_build_undirected(&a, g) < 0) return 0;

    int *visited = (int *)calloc(n, sizeof(int));
    int *queue = (int *)malloc(n * sizeof(int));
    if (!visited || !queue) { free(visited); free(queue); _adj_free(&a); return 0; }

    int front = 0, back = 0;
    visited[0] = 1;
    queue[back++] = 0;

    while (front < back) {
        int u = queue[front++];
        for (int e = a.head[u]; e != -1; e = a.next[e]) {
            int v = a.to[e];
            if (!visited[v]) {
                visited[v] = 1;
                queue[back++] = v;
            }
        }
    }

    int connected = (back == n) ? 1 : 0;
    free(visited); free(queue);
    _adj_free(&a);
    return connected;
}

void hala_graph_connected_components(const HalaGraph *g, int *comp, int *n_comp)
{
    int n = g->n_nodes;
    *n_comp = 0;
    for (int i = 0; i < n; i++) comp[i] = -1;

    AdjList a;
    if (_adj_build_undirected(&a, g) < 0) return;

    int *queue = (int *)malloc(n * sizeof(int));
    if (!queue) { _adj_free(&a); return; }

    for (int i = 0; i < n; i++) {
        if (comp[i] != -1) continue;
        int cid = (*n_comp)++;
        int front = 0, back = 0;
        comp[i] = cid;
        queue[back++] = i;

        while (front < back) {
            int u = queue[front++];
            for (int e = a.head[u]; e != -1; e = a.next[e]) {
                int v = a.to[e];
                if (comp[v] == -1) {
                    comp[v] = cid;
                    queue[back++] = v;
                }
            }
        }
    }

    free(queue);
    _adj_free(&a);
}

/* ================================================================== */
/*  Tarjan SCC                                                         */
/* ================================================================== */

typedef struct {
    int *disc;
    int *low;
    int *on_stack;
    int *stack;
    int stack_top;
    int timer;
    int *comp;
    int n_comp;
    const AdjList *adj;
} _TarjanCtx;

static void _tarjan_dfs(_TarjanCtx *ctx, int u)
{
    ctx->disc[u] = ctx->low[u] = ctx->timer++;
    ctx->stack[ctx->stack_top++] = u;
    ctx->on_stack[u] = 1;

    for (int e = ctx->adj->head[u]; e != -1; e = ctx->adj->next[e]) {
        int v = ctx->adj->to[e];
        if (ctx->disc[v] == -1) {
            _tarjan_dfs(ctx, v);
            if (ctx->low[v] < ctx->low[u]) ctx->low[u] = ctx->low[v];
        } else if (ctx->on_stack[v]) {
            if (ctx->disc[v] < ctx->low[u]) ctx->low[u] = ctx->disc[v];
        }
    }

    if (ctx->low[u] == ctx->disc[u]) {
        int cid = ctx->n_comp++;
        while (1) {
            int v = ctx->stack[--ctx->stack_top];
            ctx->on_stack[v] = 0;
            ctx->comp[v] = cid;
            if (v == u) break;
        }
    }
}

void hala_graph_scc_tarjan(const HalaGraph *g, int *comp, int *n_comp)
{
    int n = g->n_nodes;
    *n_comp = 0;

    AdjList a;
    if (_adj_build(&a, g) < 0) return;

    _TarjanCtx ctx;
    ctx.disc = (int *)malloc(n * sizeof(int));
    ctx.low = (int *)malloc(n * sizeof(int));
    ctx.on_stack = (int *)calloc(n, sizeof(int));
    ctx.stack = (int *)malloc(n * sizeof(int));
    if (!ctx.disc || !ctx.low || !ctx.on_stack || !ctx.stack) {
        free(ctx.disc); free(ctx.low); free(ctx.on_stack); free(ctx.stack);
        _adj_free(&a); return;
    }

    memset(ctx.disc, -1, n * sizeof(int));
    ctx.stack_top = 0;
    ctx.timer = 0;
    ctx.comp = comp;
    ctx.n_comp = 0;
    ctx.adj = &a;

    for (int i = 0; i < n; i++) {
        if (ctx.disc[i] == -1)
            _tarjan_dfs(&ctx, i);
    }

    *n_comp = ctx.n_comp;
    free(ctx.disc); free(ctx.low); free(ctx.on_stack); free(ctx.stack);
    _adj_free(&a);
}


/* ================================================================== */
/*  DAG check & Topological Sort (Kahn's algorithm)                    */
/* ================================================================== */

int hala_graph_is_dag(const HalaGraph *g)
{
    if (!g->directed) return 0; /* undirected graphs are not DAGs */
    int order_ok = hala_graph_topological_sort(g, NULL);
    return order_ok;
}

int hala_graph_topological_sort(const HalaGraph *g, int *order)
{
    int n = g->n_nodes;
    if (!g->directed) return 0;

    AdjList a;
    if (_adj_build(&a, g) < 0) return 0;

    int *in_deg = (int *)calloc(n, sizeof(int));
    int *queue = (int *)malloc(n * sizeof(int));
    int *tmp_order = NULL;
    if (!in_deg || !queue) {
        free(in_deg); free(queue); _adj_free(&a); return 0;
    }

    /* If caller didn't provide order buffer, use a temp one */
    if (!order) {
        tmp_order = (int *)malloc(n * sizeof(int));
        if (!tmp_order) { free(in_deg); free(queue); _adj_free(&a); return 0; }
        order = tmp_order;
    }

    /* Compute in-degrees */
    for (int u = 0; u < n; u++) {
        for (int e = a.head[u]; e != -1; e = a.next[e]) {
            in_deg[a.to[e]]++;
        }
    }

    /* Enqueue nodes with in-degree 0 */
    int front = 0, back = 0;
    for (int i = 0; i < n; i++) {
        if (in_deg[i] == 0)
            queue[back++] = i;
    }

    int count = 0;
    while (front < back) {
        int u = queue[front++];
        order[count++] = u;
        for (int e = a.head[u]; e != -1; e = a.next[e]) {
            int v = a.to[e];
            in_deg[v]--;
            if (in_deg[v] == 0)
                queue[back++] = v;
        }
    }

    free(in_deg); free(queue);
    free(tmp_order);
    _adj_free(&a);

    return (count == n) ? 1 : 0;
}

/* ================================================================== */
/*  Max Flow: Edmonds-Karp (BFS-based Ford-Fulkerson)                  */
/* ================================================================== */

/* Internal flow network: adjacency list with capacity and flow */
typedef struct {
    int *head;
    int *next;
    int *to;
    double *cap;
    int n_nodes;
    int n_edges; /* total edge slots (including reverse edges) */
} FlowNet;

static int _flow_add_edge(FlowNet *fn, int *eidx, int u, int v, double cap)
{
    int e = *eidx;
    /* Forward edge */
    fn->to[e] = v;
    fn->cap[e] = cap;
    fn->next[e] = fn->head[u];
    fn->head[u] = e;
    e++;
    /* Reverse edge */
    fn->to[e] = u;
    fn->cap[e] = 0;
    fn->next[e] = fn->head[v];
    fn->head[v] = e;
    e++;
    *eidx = e;
    return 0;
}

static int _flow_build(FlowNet *fn, const HalaGraph *g)
{
    int n = g->n_nodes;
    int ne = g->n_edges;
    /* Each original edge becomes 2 slots (forward + reverse) */
    int total = ne * 2;
    fn->n_nodes = n;
    fn->n_edges = total;
    fn->head = (int *)malloc(n * sizeof(int));
    fn->next = (int *)malloc(total * sizeof(int));
    fn->to = (int *)malloc(total * sizeof(int));
    fn->cap = (double *)malloc(total * sizeof(double));
    if (!fn->head || !fn->next || !fn->to || !fn->cap) return -1;

    memset(fn->head, -1, n * sizeof(int));

    int eidx = 0;
    int edge_idx = 0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < g->adj_count[i]; j++) {
            if (edge_idx >= ne) break;
            int dest = g->edges[edge_idx].to;
            double w = g->edges[edge_idx].weight;
            _flow_add_edge(fn, &eidx, i, dest, w);
            edge_idx++;
        }
    }
    fn->n_edges = eidx;
    return 0;
}

static void _flow_free(FlowNet *fn)
{
    free(fn->head); free(fn->next); free(fn->to); free(fn->cap);
}

double hala_graph_max_flow_ek(const HalaGraph *g, int source, int sink)
{
    int n = g->n_nodes;
    FlowNet fn;
    if (_flow_build(&fn, g) < 0) return 0;

    int *parent_edge = (int *)malloc(n * sizeof(int));
    int *queue = (int *)malloc(n * sizeof(int));
    if (!parent_edge || !queue) {
        free(parent_edge); free(queue); _flow_free(&fn); return 0;
    }

    double total_flow = 0;

    while (1) {
        /* BFS to find augmenting path */
        memset(parent_edge, -1, n * sizeof(int));
        int front = 0, back = 0;
        parent_edge[source] = -2; /* mark visited */
        queue[back++] = source;

        while (front < back && parent_edge[sink] == -1) {
            int u = queue[front++];
            for (int e = fn.head[u]; e != -1; e = fn.next[e]) {
                int v = fn.to[e];
                if (parent_edge[v] == -1 && fn.cap[e] > 1e-12) {
                    parent_edge[v] = e;
                    queue[back++] = v;
                }
            }
        }

        if (parent_edge[sink] == -1) break; /* no augmenting path */

        /* Find bottleneck */
        double bottleneck = DBL_MAX;
        for (int v = sink; v != source; ) {
            int e = parent_edge[v];
            if (fn.cap[e] < bottleneck) bottleneck = fn.cap[e];
            v = fn.to[e ^ 1]; /* reverse edge leads to predecessor */
        }

        /* Update residual capacities */
        for (int v = sink; v != source; ) {
            int e = parent_edge[v];
            fn.cap[e] -= bottleneck;
            fn.cap[e ^ 1] += bottleneck;
            v = fn.to[e ^ 1];
        }

        total_flow += bottleneck;
    }

    free(parent_edge); free(queue);
    _flow_free(&fn);
    return total_flow;
}


/* ================================================================== */
/*  Max Flow: Dinic's Algorithm                                        */
/* ================================================================== */

static int _dinic_bfs(FlowNet *fn, int source, int sink, int *level)
{
    int n = fn->n_nodes;
    memset(level, -1, n * sizeof(int));
    level[source] = 0;

    int *queue = (int *)malloc(n * sizeof(int));
    if (!queue) return 0;
    int front = 0, back = 0;
    queue[back++] = source;

    while (front < back) {
        int u = queue[front++];
        for (int e = fn->head[u]; e != -1; e = fn->next[e]) {
            int v = fn->to[e];
            if (level[v] == -1 && fn->cap[e] > 1e-12) {
                level[v] = level[u] + 1;
                queue[back++] = v;
            }
        }
    }

    free(queue);
    return level[sink] != -1;
}

static double _dinic_dfs(FlowNet *fn, int u, int sink, double pushed,
                          int *level, int *iter)
{
    if (u == sink) return pushed;
    for (int *e = &iter[u]; *e != -1; *e = fn->next[*e]) {
        int v = fn->to[*e];
        if (level[v] != level[u] + 1 || fn->cap[*e] < 1e-12) continue;
        double d = _dinic_dfs(fn, v, sink, 
                              (pushed < fn->cap[*e]) ? pushed : fn->cap[*e],
                              level, iter);
        if (d > 1e-12) {
            fn->cap[*e] -= d;
            fn->cap[*e ^ 1] += d;
            return d;
        }
    }
    return 0;
}

double hala_graph_max_flow_dinic(const HalaGraph *g, int source, int sink)
{
    int n = g->n_nodes;
    FlowNet fn;
    if (_flow_build(&fn, g) < 0) return 0;

    int *level = (int *)malloc(n * sizeof(int));
    int *iter = (int *)malloc(n * sizeof(int));
    if (!level || !iter) {
        free(level); free(iter); _flow_free(&fn); return 0;
    }

    double total_flow = 0;

    while (_dinic_bfs(&fn, source, sink, level)) {
        /* Reset iterators to head of adjacency list */
        memcpy(iter, fn.head, n * sizeof(int));

        double d;
        while ((d = _dinic_dfs(&fn, source, sink, DBL_MAX, level, iter)) > 1e-12) {
            total_flow += d;
        }
    }

    free(level); free(iter);
    _flow_free(&fn);
    return total_flow;
}

/* ================================================================== */
/*  Bipartite Check (2-coloring via BFS)                               */
/* ================================================================== */

int hala_graph_is_bipartite(const HalaGraph *g, int *color)
{
    int n = g->n_nodes;
    int *local_color = NULL;

    if (!color) {
        local_color = (int *)malloc(n * sizeof(int));
        if (!local_color) return 0;
        color = local_color;
    }

    AdjList a;
    if (_adj_build_undirected(&a, g) < 0) { free(local_color); return 0; }

    for (int i = 0; i < n; i++) color[i] = -1;

    int *queue = (int *)malloc(n * sizeof(int));
    if (!queue) { free(local_color); _adj_free(&a); return 0; }

    int bipartite = 1;
    for (int start = 0; start < n && bipartite; start++) {
        if (color[start] != -1) continue;
        color[start] = 0;
        int front = 0, back = 0;
        queue[back++] = start;

        while (front < back && bipartite) {
            int u = queue[front++];
            for (int e = a.head[u]; e != -1; e = a.next[e]) {
                int v = a.to[e];
                if (color[v] == -1) {
                    color[v] = 1 - color[u];
                    queue[back++] = v;
                } else if (color[v] == color[u]) {
                    bipartite = 0;
                }
            }
        }
    }

    free(queue);
    free(local_color);
    _adj_free(&a);
    return bipartite;
}

/* ================================================================== */
/*  Cycle Detection (DFS-based)                                        */
/* ================================================================== */

int hala_graph_has_cycle(const HalaGraph *g)
{
    int n = g->n_nodes;

    AdjList a;
    if (_adj_build(&a, g) < 0) return 0;

    /* state: 0=white, 1=gray, 2=black */
    int *state = (int *)calloc(n, sizeof(int));
    int *stack = (int *)malloc(n * sizeof(int));
    int *edge_iter = (int *)malloc(n * sizeof(int));
    int *parent = (int *)malloc(n * sizeof(int));
    if (!state || !stack || !edge_iter || !parent) {
        free(state); free(stack); free(edge_iter); free(parent);
        _adj_free(&a); return 0;
    }

    int has_cycle = 0;

    for (int start = 0; start < n && !has_cycle; start++) {
        if (state[start] != 0) continue;

        /* Iterative DFS */
        int top = 0;
        stack[top] = start;
        edge_iter[top] = a.head[start];
        parent[top] = -1;
        state[start] = 1; /* gray */

        while (top >= 0 && !has_cycle) {
            int u = stack[top];
            int e = edge_iter[top];

            if (e == -1) {
                /* Done with this node */
                state[u] = 2; /* black */
                top--;
                continue;
            }

            edge_iter[top] = a.next[e];
            int v = a.to[e];

            if (g->directed) {
                if (state[v] == 1) {
                    has_cycle = 1; /* back edge in directed graph */
                } else if (state[v] == 0) {
                    state[v] = 1;
                    top++;
                    stack[top] = v;
                    edge_iter[top] = a.head[v];
                    parent[top] = u;
                }
            } else {
                /* Undirected: skip the edge back to parent */
                if (state[v] == 1 && (top == 0 || v != parent[top])) {
                    has_cycle = 1;
                } else if (state[v] == 0) {
                    state[v] = 1;
                    top++;
                    stack[top] = v;
                    edge_iter[top] = a.head[v];
                    parent[top] = u;
                }
            }
        }
    }

    free(state); free(stack); free(edge_iter); free(parent);
    _adj_free(&a);
    return has_cycle;
}


/* ================================================================== */
/*  Graph Metrics: Degree                                              */
/* ================================================================== */

void hala_graph_degree(const HalaGraph *g, int *in_deg, int *out_deg)
{
    int n = g->n_nodes;

    if (out_deg) memset(out_deg, 0, n * sizeof(int));
    if (in_deg)  memset(in_deg, 0, n * sizeof(int));

    AdjList a;
    if (_adj_build(&a, g) < 0) return;

    for (int u = 0; u < n; u++) {
        for (int e = a.head[u]; e != -1; e = a.next[e]) {
            if (out_deg) out_deg[u]++;
            if (in_deg)  in_deg[a.to[e]]++;
        }
    }

    /* For undirected graphs, in_deg == out_deg == degree.
       The adjacency list already stores both directions, so each
       undirected edge is counted once per endpoint in out_deg. */

    _adj_free(&a);
}

/* ================================================================== */
/*  Graph Metrics: Density                                             */
/* ================================================================== */

double hala_graph_density(const HalaGraph *g)
{
    int n = g->n_nodes;
    if (n <= 1) return 0.0;

    /* Count actual unique edges */
    int ne;
    if (g->directed) {
        ne = g->n_edges;
    } else {
        ne = g->n_edges / 2; /* each undirected edge stored twice */
    }

    double max_edges;
    if (g->directed) {
        max_edges = (double)n * (n - 1);
    } else {
        max_edges = (double)n * (n - 1) / 2.0;
    }

    return (max_edges > 0) ? (double)ne / max_edges : 0.0;
}

/* ================================================================== */
/*  Graph Metrics: Betweenness Centrality (Brandes algorithm)          */
/* ================================================================== */

void hala_graph_betweenness(const HalaGraph *g, double *centrality)
{
    int n = g->n_nodes;
    memset(centrality, 0, n * sizeof(double));

    AdjList a;
    if (_adj_build(&a, g) < 0) return;

    /* Allocate working arrays */
    int *queue = (int *)malloc(n * sizeof(int));
    int *stack = (int *)malloc(n * sizeof(int));
    int *dist = (int *)malloc(n * sizeof(int));
    double *sigma = (double *)malloc(n * sizeof(double));
    double *delta = (double *)malloc(n * sizeof(double));
    /* Predecessor lists: use flat array with offsets */
    int *pred = (int *)malloc(n * g->n_edges * sizeof(int)); /* over-allocate */
    int *pred_count = (int *)malloc(n * sizeof(int));

    if (!queue || !stack || !dist || !sigma || !delta || !pred || !pred_count) {
        free(queue); free(stack); free(dist); free(sigma);
        free(delta); free(pred); free(pred_count);
        _adj_free(&a); return;
    }

    for (int s = 0; s < n; s++) {
        /* Initialize */
        int stack_top = 0;
        for (int i = 0; i < n; i++) {
            dist[i] = -1;
            sigma[i] = 0;
            delta[i] = 0;
            pred_count[i] = 0;
        }
        dist[s] = 0;
        sigma[s] = 1.0;

        /* BFS from s */
        int front = 0, back = 0;
        queue[back++] = s;

        while (front < back) {
            int u = queue[front++];
            stack[stack_top++] = u;

            for (int e = a.head[u]; e != -1; e = a.next[e]) {
                int v = a.to[e];
                if (dist[v] == -1) {
                    dist[v] = dist[u] + 1;
                    queue[back++] = v;
                }
                if (dist[v] == dist[u] + 1) {
                    sigma[v] += sigma[u];
                    pred[v * n + pred_count[v]++] = u;
                }
            }
        }

        /* Back-propagation */
        while (stack_top > 0) {
            int w = stack[--stack_top];
            for (int i = 0; i < pred_count[w]; i++) {
                int v = pred[w * n + i];
                delta[v] += (sigma[v] / sigma[w]) * (1.0 + delta[w]);
            }
            if (w != s) {
                centrality[w] += delta[w];
            }
        }
    }

    /* For undirected graphs, each pair counted twice */
    if (!g->directed) {
        for (int i = 0; i < n; i++)
            centrality[i] /= 2.0;
    }

    free(queue); free(stack); free(dist); free(sigma);
    free(delta); free(pred); free(pred_count);
    _adj_free(&a);
}

/* ================================================================== */
/*  Graph Metrics: PageRank                                            */
/* ================================================================== */

void hala_graph_pagerank(const HalaGraph *g, double *rank, double damping,
                          int max_iter, double tol)
{
    int n = g->n_nodes;
    if (n == 0) return;

    AdjList a;
    if (_adj_build(&a, g) < 0) return;

    /* Compute out-degree */
    int *out_deg = (int *)calloc(n, sizeof(int));
    double *new_rank = (double *)malloc(n * sizeof(double));
    if (!out_deg || !new_rank) {
        free(out_deg); free(new_rank); _adj_free(&a); return;
    }

    for (int u = 0; u < n; u++) {
        for (int e = a.head[u]; e != -1; e = a.next[e]) {
            out_deg[u]++;
        }
    }

    /* Initialize ranks uniformly */
    double init_rank = 1.0 / n;
    for (int i = 0; i < n; i++) rank[i] = init_rank;

    for (int iter = 0; iter < max_iter; iter++) {
        /* Collect dangling node mass */
        double dangling = 0;
        for (int i = 0; i < n; i++) {
            if (out_deg[i] == 0) dangling += rank[i];
        }

        for (int i = 0; i < n; i++) {
            new_rank[i] = (1.0 - damping) / n + damping * dangling / n;
        }

        /* Add contributions from incoming edges */
        for (int u = 0; u < n; u++) {
            if (out_deg[u] == 0) continue;
            double contrib = damping * rank[u] / out_deg[u];
            for (int e = a.head[u]; e != -1; e = a.next[e]) {
                new_rank[a.to[e]] += contrib;
            }
        }

        /* Check convergence */
        double diff = 0;
        for (int i = 0; i < n; i++) {
            double d = new_rank[i] - rank[i];
            diff += (d < 0) ? -d : d;
        }

        memcpy(rank, new_rank, n * sizeof(double));

        if (diff < tol) break;
    }

    free(out_deg); free(new_rank);
    _adj_free(&a);
}


/* ================================================================== */
/*  Graph Generators                                                   */
/* ================================================================== */

void hala_graph_complete(HalaGraph *g, int n)
{
    int max_edges = n * (n - 1); /* undirected: stored as 2 * n*(n-1)/2 */
    hala_graph_create(g, n, max_edges, 0);
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            hala_graph_add_edge(g, i, j, 1.0);
    hala_graph_finalize(g);
}

void hala_graph_cycle(HalaGraph *g, int n)
{
    int max_edges = n * 2; /* undirected: each edge stored twice */
    hala_graph_create(g, n, max_edges, 0);
    for (int i = 0; i < n; i++)
        hala_graph_add_edge(g, i, (i + 1) % n, 1.0);
    hala_graph_finalize(g);
}

void hala_graph_path(HalaGraph *g, int n)
{
    int max_edges = (n - 1) * 2;
    hala_graph_create(g, n, max_edges, 0);
    for (int i = 0; i < n - 1; i++)
        hala_graph_add_edge(g, i, i + 1, 1.0);
    hala_graph_finalize(g);
}

void hala_graph_star(HalaGraph *g, int n)
{
    /* Node 0 is the center, connected to all others */
    int max_edges = (n - 1) * 2;
    hala_graph_create(g, n, max_edges, 0);
    for (int i = 1; i < n; i++)
        hala_graph_add_edge(g, 0, i, 1.0);
    hala_graph_finalize(g);
}

void hala_graph_grid(HalaGraph *g, int rows, int cols)
{
    int n = rows * cols;
    /* Horizontal edges: rows * (cols-1), Vertical edges: (rows-1) * cols */
    int unique_edges = rows * (cols - 1) + (rows - 1) * cols;
    int max_edges = unique_edges * 2; /* undirected */
    hala_graph_create(g, n, max_edges, 0);

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int u = r * cols + c;
            /* Right neighbor */
            if (c + 1 < cols)
                hala_graph_add_edge(g, u, u + 1, 1.0);
            /* Down neighbor */
            if (r + 1 < rows)
                hala_graph_add_edge(g, u, u + cols, 1.0);
        }
    }
    hala_graph_finalize(g);
}

/* Simple xorshift64 PRNG */
static uint64_t _xorshift64(uint64_t *state)
{
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return x;
}

void hala_graph_random_erdos(HalaGraph *g, int n, double p, uint64_t seed)
{
    /* Erdos-Renyi G(n, p): each possible edge included with probability p */
    if (seed == 0) seed = 0x12345678ABCDEF01ULL;
    uint64_t rng = seed;

    /* Estimate expected edges, allocate with margin */
    double expected = p * n * (n - 1) / 2.0;
    int max_edges = (int)(expected * 3) + n + 100;
    max_edges *= 2; /* undirected: each edge stored twice */

    hala_graph_create(g, n, max_edges, 0);

    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            uint64_t r = _xorshift64(&rng);
            double val = (double)(r & 0xFFFFFFFF) / (double)0xFFFFFFFF;
            if (val < p) {
                if (g->n_edges + 2 <= g->capacity)
                    hala_graph_add_edge(g, i, j, 1.0);
            }
        }
    }
    hala_graph_finalize(g);
}


/* ================================================================== */
/*  Self-test                                                          */
/* ================================================================== */

#define _TEST_ASSERT(cond, msg) \
    do { if (!(cond)) { fprintf(stderr, "FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); fail++; } else { pass++; } } while(0)

void hala_graph_run_tests(void)
{
    int pass = 0, fail = 0;

    printf("=== hala_graph_advanced self-test ===\n");

    /* ---- Test connected components on undirected graph ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 5, 20, 0);
        hala_graph_add_edge(&g, 0, 1, 1.0);
        hala_graph_add_edge(&g, 1, 2, 1.0);
        hala_graph_add_edge(&g, 3, 4, 1.0);
        hala_graph_finalize(&g);

        _TEST_ASSERT(!hala_graph_is_connected(&g), "5-node 2-component graph not connected");

        int comp[5], n_comp;
        hala_graph_connected_components(&g, comp, &n_comp);
        _TEST_ASSERT(n_comp == 2, "should have 2 components");
        _TEST_ASSERT(comp[0] == comp[1] && comp[1] == comp[2], "0,1,2 same component");
        _TEST_ASSERT(comp[3] == comp[4], "3,4 same component");
        _TEST_ASSERT(comp[0] != comp[3], "different components");

        hala_graph_free(&g);
    }

    /* ---- Test connectivity on connected graph ---- */
    {
        HalaGraph g;
        hala_graph_path(&g, 5);
        _TEST_ASSERT(hala_graph_is_connected(&g), "path graph is connected");
        hala_graph_free(&g);
    }

    /* ---- Test Tarjan SCC ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 5, 10, 1);
        hala_graph_add_edge(&g, 0, 1, 1.0);
        hala_graph_add_edge(&g, 1, 2, 1.0);
        hala_graph_add_edge(&g, 2, 0, 1.0);
        hala_graph_add_edge(&g, 2, 3, 1.0);
        hala_graph_add_edge(&g, 3, 4, 1.0);
        hala_graph_finalize(&g);

        int comp[5], n_comp;
        hala_graph_scc_tarjan(&g, comp, &n_comp);
        _TEST_ASSERT(n_comp == 3, "3 SCCs: {0,1,2}, {3}, {4}");
        _TEST_ASSERT(comp[0] == comp[1] && comp[1] == comp[2], "0,1,2 same SCC");
        _TEST_ASSERT(comp[3] != comp[0], "3 different SCC from 0");
        _TEST_ASSERT(comp[4] != comp[3], "4 different SCC from 3");

        hala_graph_free(&g);
    }

    /* ---- Test DAG and topological sort ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 4, 10, 1);
        hala_graph_add_edge(&g, 0, 1, 1.0);
        hala_graph_add_edge(&g, 0, 2, 1.0);
        hala_graph_add_edge(&g, 1, 3, 1.0);
        hala_graph_add_edge(&g, 2, 3, 1.0);
        hala_graph_finalize(&g);

        _TEST_ASSERT(hala_graph_is_dag(&g), "diamond DAG is acyclic");

        int order[4];
        int ok = hala_graph_topological_sort(&g, order);
        _TEST_ASSERT(ok == 1, "topological sort succeeds on DAG");
        int pos[4];
        for (int i = 0; i < 4; i++) pos[order[i]] = i;
        _TEST_ASSERT(pos[0] < pos[1] && pos[0] < pos[2], "0 before 1 and 2");
        _TEST_ASSERT(pos[1] < pos[3] && pos[2] < pos[3], "1,2 before 3");

        hala_graph_free(&g);
    }

    /* ---- Test non-DAG ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 3, 10, 1);
        hala_graph_add_edge(&g, 0, 1, 1.0);
        hala_graph_add_edge(&g, 1, 2, 1.0);
        hala_graph_add_edge(&g, 2, 0, 1.0);
        hala_graph_finalize(&g);

        _TEST_ASSERT(!hala_graph_is_dag(&g), "cycle is not a DAG");
        hala_graph_free(&g);
    }

    /* ---- Test max flow (Edmonds-Karp) ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 4, 20, 1);
        hala_graph_add_edge(&g, 0, 1, 10.0);
        hala_graph_add_edge(&g, 0, 2, 8.0);
        hala_graph_add_edge(&g, 1, 2, 3.0);
        hala_graph_add_edge(&g, 1, 3, 5.0);
        hala_graph_add_edge(&g, 2, 3, 7.0);
        hala_graph_finalize(&g);

        double flow_ek = hala_graph_max_flow_ek(&g, 0, 3);
        _TEST_ASSERT(fabs(flow_ek - 13.0) < 1e-9, "EK max flow = 13");

        hala_graph_free(&g);
    }

    /* ---- Test max flow (Dinic) ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 4, 20, 1);
        hala_graph_add_edge(&g, 0, 1, 10.0);
        hala_graph_add_edge(&g, 0, 2, 8.0);
        hala_graph_add_edge(&g, 1, 2, 3.0);
        hala_graph_add_edge(&g, 1, 3, 5.0);
        hala_graph_add_edge(&g, 2, 3, 7.0);
        hala_graph_finalize(&g);

        double flow_dinic = hala_graph_max_flow_dinic(&g, 0, 3);
        _TEST_ASSERT(fabs(flow_dinic - 13.0) < 1e-9, "Dinic max flow = 13");

        hala_graph_free(&g);
    }

    /* ---- Test bipartite ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 4, 20, 0);
        hala_graph_add_edge(&g, 0, 1, 1.0);
        hala_graph_add_edge(&g, 0, 3, 1.0);
        hala_graph_add_edge(&g, 2, 1, 1.0);
        hala_graph_add_edge(&g, 2, 3, 1.0);
        hala_graph_finalize(&g);

        int color[4];
        _TEST_ASSERT(hala_graph_is_bipartite(&g, color), "K2,2 is bipartite");
        _TEST_ASSERT(color[0] != color[1], "adjacent nodes different colors");

        hala_graph_free(&g);
    }

    /* ---- Test non-bipartite (triangle) ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 3, 10, 0);
        hala_graph_add_edge(&g, 0, 1, 1.0);
        hala_graph_add_edge(&g, 1, 2, 1.0);
        hala_graph_add_edge(&g, 0, 2, 1.0);
        hala_graph_finalize(&g);

        _TEST_ASSERT(!hala_graph_is_bipartite(&g, NULL), "triangle not bipartite");
        hala_graph_free(&g);
    }

    /* ---- Test cycle detection ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 3, 10, 0);
        hala_graph_add_edge(&g, 0, 1, 1.0);
        hala_graph_add_edge(&g, 1, 2, 1.0);
        hala_graph_add_edge(&g, 2, 0, 1.0);
        hala_graph_finalize(&g);

        _TEST_ASSERT(hala_graph_has_cycle(&g), "triangle has cycle");
        hala_graph_free(&g);
    }

    /* ---- Test no cycle (tree) ---- */
    {
        HalaGraph g;
        hala_graph_star(&g, 4);
        _TEST_ASSERT(!hala_graph_has_cycle(&g), "star graph has no cycle");
        hala_graph_free(&g);
    }

    /* ---- Test directed cycle detection ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 3, 10, 1);
        hala_graph_add_edge(&g, 0, 1, 1.0);
        hala_graph_add_edge(&g, 1, 2, 1.0);
        hala_graph_add_edge(&g, 2, 0, 1.0);
        hala_graph_finalize(&g);

        _TEST_ASSERT(hala_graph_has_cycle(&g), "directed cycle detected");
        hala_graph_free(&g);
    }

    /* ---- Test degree ---- */
    {
        HalaGraph g;
        hala_graph_star(&g, 4);
        int in_deg[4], out_deg[4];
        hala_graph_degree(&g, in_deg, out_deg);
        _TEST_ASSERT(out_deg[0] == 3, "star center out-degree 3");
        _TEST_ASSERT(out_deg[1] == 1, "star leaf out-degree 1");
        hala_graph_free(&g);
    }

    /* ---- Test density ---- */
    {
        HalaGraph g;
        hala_graph_complete(&g, 4);
        double d = hala_graph_density(&g);
        _TEST_ASSERT(fabs(d - 1.0) < 1e-9, "complete graph density = 1.0");
        hala_graph_free(&g);
    }

    /* ---- Test PageRank ---- */
    {
        HalaGraph g;
        hala_graph_create(&g, 3, 10, 1);
        hala_graph_add_edge(&g, 0, 1, 1.0);
        hala_graph_add_edge(&g, 1, 2, 1.0);
        hala_graph_add_edge(&g, 2, 0, 1.0);
        hala_graph_finalize(&g);

        double rank[3];
        hala_graph_pagerank(&g, rank, 0.85, 100, 1e-8);
        _TEST_ASSERT(fabs(rank[0] - rank[1]) < 1e-6, "symmetric cycle: equal ranks 0,1");
        _TEST_ASSERT(fabs(rank[1] - rank[2]) < 1e-6, "symmetric cycle: equal ranks 1,2");
        double sum = rank[0] + rank[1] + rank[2];
        _TEST_ASSERT(fabs(sum - 1.0) < 1e-6, "PageRank sums to 1");

        hala_graph_free(&g);
    }

    /* ---- Test betweenness centrality ---- */
    {
        HalaGraph g;
        hala_graph_path(&g, 4);
        double bc[4];
        hala_graph_betweenness(&g, bc);
        _TEST_ASSERT(bc[1] > bc[0], "interior node higher betweenness than endpoint");
        _TEST_ASSERT(bc[2] > bc[3], "interior node higher betweenness than endpoint");
        _TEST_ASSERT(fabs(bc[1] - bc[2]) < 1e-9, "symmetric interior nodes equal betweenness");
        hala_graph_free(&g);
    }

    /* ---- Test generators ---- */
    {
        HalaGraph g;

        hala_graph_complete(&g, 5);
        _TEST_ASSERT(g.n_nodes == 5, "complete(5) has 5 nodes");
        _TEST_ASSERT(g.n_edges == 20, "complete(5) has 20 edges");
        _TEST_ASSERT(hala_graph_is_connected(&g), "complete graph connected");
        hala_graph_free(&g);

        hala_graph_cycle(&g, 6);
        _TEST_ASSERT(g.n_nodes == 6, "cycle(6) has 6 nodes");
        _TEST_ASSERT(hala_graph_is_connected(&g), "cycle graph connected");
        _TEST_ASSERT(hala_graph_has_cycle(&g), "cycle graph has cycle");
        hala_graph_free(&g);

        hala_graph_path(&g, 5);
        _TEST_ASSERT(g.n_nodes == 5, "path(5) has 5 nodes");
        _TEST_ASSERT(hala_graph_is_connected(&g), "path graph connected");
        _TEST_ASSERT(!hala_graph_has_cycle(&g), "path graph has no cycle");
        hala_graph_free(&g);

        hala_graph_star(&g, 5);
        _TEST_ASSERT(g.n_nodes == 5, "star(5) has 5 nodes");
        _TEST_ASSERT(hala_graph_is_connected(&g), "star graph connected");
        hala_graph_free(&g);

        hala_graph_grid(&g, 3, 4);
        _TEST_ASSERT(g.n_nodes == 12, "grid(3,4) has 12 nodes");
        _TEST_ASSERT(hala_graph_is_connected(&g), "grid graph connected");
        hala_graph_free(&g);

        hala_graph_random_erdos(&g, 10, 0.5, 42);
        _TEST_ASSERT(g.n_nodes == 10, "erdos(10) has 10 nodes");
        hala_graph_free(&g);
    }

    printf("hala_graph_advanced: %d passed, %d failed\n", pass, fail);
    if (fail == 0) printf("ALL TESTS PASSED.\n");
}
