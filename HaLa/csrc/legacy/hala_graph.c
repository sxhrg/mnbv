/*
 * HaLa Scientific Computing Library - Graph Module (hala_graph.c)
 *
 * Comprehensive graph algorithms in pure C11.
 * Covers: data structure, traversal, shortest paths, connectivity, MST,
 * topological sort, network flow, matching, coloring, community detection,
 * centrality metrics, graph generators, and spectral analysis.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include <stdio.h>

/* ===================================================================
 * Constants
 * =================================================================== */

#define HALA_GRAPH_MAX_NODES  4096
#define HALA_GRAPH_INF        1e18
#define HALA_GRAPH_EPS        1e-12

/* ===================================================================
 * Core Data Structures
 * =================================================================== */

typedef struct HalaEdge {
    int to;
    double weight;
    struct HalaEdge *next;
} HalaEdge;

typedef struct HalaGraph {
    int n_nodes;
    int n_edges;
    int directed;
    int capacity;
    HalaEdge **adj;
} HalaGraph;

typedef struct {
    double *keys;
    int *nodes;
    int *pos;
    int size;
    int capacity;
} HalaMinHeap;

typedef struct {
    int *data;
    int front, rear, capacity;
} HalaQueue;

typedef struct {
    int *parent;
    int *rank_arr;
    int n;
} HalaUnionFind;

typedef struct {
    int to;
    double cap;
    double flow;
    int rev;
} HalaFlowEdge;

typedef struct {
    HalaFlowEdge **edges;
    int *edge_count;
    int *edge_cap;
    int n;
} HalaFlowNetwork;

typedef struct {
    int to;
    double cap;
    double cost;
    double flow;
    int rev;
} HalaCostFlowEdge;

typedef struct {
    HalaCostFlowEdge **edges;
    int *edge_count;
    int *edge_cap;
    int n;
} HalaCostFlowNetwork;

/* ===================================================================
 * Queue
 * =================================================================== */

static HalaQueue *hala_queue_create(int cap) {
    HalaQueue *q = (HalaQueue *)malloc(sizeof(HalaQueue));
    q->data = (int *)malloc(sizeof(int) * cap);
    q->front = 0; q->rear = 0; q->capacity = cap;
    return q;
}
static void hala_queue_push(HalaQueue *q, int v) { q->data[q->rear++ % q->capacity] = v; }
static int  hala_queue_pop(HalaQueue *q) { return q->data[q->front++ % q->capacity]; }
static int  hala_queue_empty(HalaQueue *q) { return q->front == q->rear; }
static void hala_queue_free(HalaQueue *q) { if(q){free(q->data);free(q);} }

/* ===================================================================
 * Min-Heap
 * =================================================================== */

static HalaMinHeap *hala_heap_create(int cap) {
    HalaMinHeap *h = (HalaMinHeap *)malloc(sizeof(HalaMinHeap));
    h->keys = (double *)malloc(sizeof(double) * cap);
    h->nodes = (int *)malloc(sizeof(int) * cap);
    h->pos = (int *)malloc(sizeof(int) * cap);
    h->size = 0; h->capacity = cap;
    for (int i = 0; i < cap; i++) h->pos[i] = -1;
    return h;
}

static void hala_heap_swap(HalaMinHeap *h, int i, int j) {
    int ni = h->nodes[i], nj = h->nodes[j];
    h->pos[ni] = j; h->pos[nj] = i;
    int tn = h->nodes[i]; h->nodes[i] = h->nodes[j]; h->nodes[j] = tn;
    double tk = h->keys[i]; h->keys[i] = h->keys[j]; h->keys[j] = tk;
}

static void hala_heap_up(HalaMinHeap *h, int i) {
    while (i > 0) {
        int p = (i - 1) / 2;
        if (h->keys[i] < h->keys[p]) { hala_heap_swap(h, i, p); i = p; }
        else break;
    }
}

static void hala_heap_down(HalaMinHeap *h, int i) {
    while (2*i+1 < h->size) {
        int c = 2*i+1;
        if (c+1 < h->size && h->keys[c+1] < h->keys[c]) c++;
        if (h->keys[c] < h->keys[i]) { hala_heap_swap(h, i, c); i = c; }
        else break;
    }
}

static void hala_heap_push(HalaMinHeap *h, int node, double key) {
    h->nodes[h->size] = node; h->keys[h->size] = key;
    h->pos[node] = h->size; h->size++;
    hala_heap_up(h, h->size - 1);
}

static int hala_heap_pop(HalaMinHeap *h) {
    int node = h->nodes[0]; h->pos[node] = -1; h->size--;
    if (h->size > 0) {
        h->nodes[0] = h->nodes[h->size]; h->keys[0] = h->keys[h->size];
        h->pos[h->nodes[0]] = 0; hala_heap_down(h, 0);
    }
    return node;
}

static void hala_heap_decrease(HalaMinHeap *h, int node, double key) {
    int i = h->pos[node];
    if (i >= 0 && key < h->keys[i]) { h->keys[i] = key; hala_heap_up(h, i); }
}

static int hala_heap_empty(HalaMinHeap *h) { return h->size == 0; }
static int hala_heap_contains(HalaMinHeap *h, int n) { return n < h->capacity && h->pos[n] >= 0; }
static void hala_heap_free(HalaMinHeap *h) { if(h){free(h->keys);free(h->nodes);free(h->pos);free(h);} }

/* ===================================================================
 * Union-Find
 * =================================================================== */

static HalaUnionFind *hala_uf_create(int n) {
    HalaUnionFind *uf = (HalaUnionFind *)malloc(sizeof(HalaUnionFind));
    uf->parent = (int *)malloc(sizeof(int) * n);
    uf->rank_arr = (int *)calloc(n, sizeof(int));
    uf->n = n;
    for (int i = 0; i < n; i++) uf->parent[i] = i;
    return uf;
}

static int hala_uf_find(HalaUnionFind *uf, int x) {
    if (uf->parent[x] != x) uf->parent[x] = hala_uf_find(uf, uf->parent[x]);
    return uf->parent[x];
}

static int hala_uf_union(HalaUnionFind *uf, int x, int y) {
    int px = hala_uf_find(uf, x), py = hala_uf_find(uf, y);
    if (px == py) return 0;
    if (uf->rank_arr[px] < uf->rank_arr[py]) { int t=px; px=py; py=t; }
    uf->parent[py] = px;
    if (uf->rank_arr[px] == uf->rank_arr[py]) uf->rank_arr[px]++;
    return 1;
}

static void hala_uf_free(HalaUnionFind *uf) { if(uf){free(uf->parent);free(uf->rank_arr);free(uf);} }

/* ===================================================================
 * Graph Creation / Destruction
 * =================================================================== */

HalaGraph *hala_graph_create(int capacity, int directed) {
    HalaGraph *g = (HalaGraph *)malloc(sizeof(HalaGraph));
    g->n_nodes = 0; g->n_edges = 0;
    g->directed = directed; g->capacity = capacity;
    g->adj = (HalaEdge **)calloc(capacity, sizeof(HalaEdge *));
    return g;
}

void hala_graph_free(HalaGraph *g) {
    if (!g) return;
    for (int i = 0; i < g->capacity; i++) {
        HalaEdge *e = g->adj[i];
        while (e) { HalaEdge *nx = e->next; free(e); e = nx; }
    }
    free(g->adj); free(g);
}

void hala_graph_add_node(HalaGraph *g, int node) {
    if (node >= g->capacity) return;
    if (node >= g->n_nodes) g->n_nodes = node + 1;
}

void hala_graph_add_edge(HalaGraph *g, int u, int v, double w) {
    if (u >= g->capacity || v >= g->capacity) return;
    hala_graph_add_node(g, u); hala_graph_add_node(g, v);
    HalaEdge *e = (HalaEdge *)malloc(sizeof(HalaEdge));
    e->to = v; e->weight = w; e->next = g->adj[u]; g->adj[u] = e;
    if (!g->directed) {
        HalaEdge *e2 = (HalaEdge *)malloc(sizeof(HalaEdge));
        e2->to = u; e2->weight = w; e2->next = g->adj[v]; g->adj[v] = e2;
    }
    g->n_edges++;
}

int hala_graph_has_edge(const HalaGraph *g, int u, int v) {
    for (HalaEdge *e = g->adj[u]; e; e = e->next)
        if (e->to == v) return 1;
    return 0;
}

double hala_graph_edge_weight(const HalaGraph *g, int u, int v) {
    for (HalaEdge *e = g->adj[u]; e; e = e->next)
        if (e->to == v) return e->weight;
    return HALA_GRAPH_INF;
}

void hala_graph_remove_edge(HalaGraph *g, int u, int v) {
    HalaEdge **pp = &g->adj[u];
    while (*pp) {
        if ((*pp)->to == v) { HalaEdge *t = *pp; *pp = t->next; free(t); g->n_edges--; break; }
        pp = &(*pp)->next;
    }
    if (!g->directed) {
        pp = &g->adj[v];
        while (*pp) {
            if ((*pp)->to == u) { HalaEdge *t = *pp; *pp = t->next; free(t); break; }
            pp = &(*pp)->next;
        }
    }
}

int hala_graph_degree(const HalaGraph *g, int node) {
    int d = 0; for (HalaEdge *e = g->adj[node]; e; e = e->next) d++;
    return d;
}

int hala_graph_in_degree(const HalaGraph *g, int node) {
    if (!g->directed) return hala_graph_degree(g, node);
    int d = 0;
    for (int u = 0; u < g->n_nodes; u++)
        for (HalaEdge *e = g->adj[u]; e; e = e->next)
            if (e->to == node) d++;
    return d;
}

int hala_graph_neighbors(const HalaGraph *g, int node, int *out, int mx) {
    int c = 0;
    for (HalaEdge *e = g->adj[node]; e && c < mx; e = e->next) out[c++] = e->to;
    return c;
}

/* ===================================================================
 * BFS (Breadth-First Search)
 * Returns: dist array (hop count), pred array. Caller frees both.
 * =================================================================== */

void hala_graph_bfs(const HalaGraph *g, int src, double *dist, int *pred) {
    int n = g->n_nodes;
    for (int i = 0; i < n; i++) { dist[i] = HALA_GRAPH_INF; pred[i] = -1; }
    dist[src] = 0;
    HalaQueue *q = hala_queue_create(n + 1);
    hala_queue_push(q, src);
    while (!hala_queue_empty(q)) {
        int u = hala_queue_pop(q);
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (dist[e->to] > dist[u] + 1) {
                dist[e->to] = dist[u] + 1;
                pred[e->to] = u;
                hala_queue_push(q, e->to);
            }
        }
    }
    hala_queue_free(q);
}

/* BFS returning visited order */
int hala_graph_bfs_order(const HalaGraph *g, int src, int *order) {
    int n = g->n_nodes, cnt = 0;
    int *visited = (int *)calloc(n, sizeof(int));
    HalaQueue *q = hala_queue_create(n + 1);
    visited[src] = 1;
    hala_queue_push(q, src);
    while (!hala_queue_empty(q)) {
        int u = hala_queue_pop(q);
        order[cnt++] = u;
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (!visited[e->to]) {
                visited[e->to] = 1;
                hala_queue_push(q, e->to);
            }
        }
    }
    hala_queue_free(q);
    free(visited);
    return cnt;
}

/* ===================================================================
 * DFS (Depth-First Search) - iterative
 * =================================================================== */

int hala_graph_dfs_order(const HalaGraph *g, int src, int *order) {
    int n = g->n_nodes, cnt = 0;
    int *visited = (int *)calloc(n, sizeof(int));
    int *stack = (int *)malloc(sizeof(int) * n);
    int top = 0;
    stack[top++] = src;
    while (top > 0) {
        int u = stack[--top];
        if (visited[u]) continue;
        visited[u] = 1;
        order[cnt++] = u;
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (!visited[e->to]) stack[top++] = e->to;
        }
    }
    free(stack);
    free(visited);
    return cnt;
}

/* DFS with discovery/finish times */
static void dfs_visit(const HalaGraph *g, int u, int *visited,
                       int *disc, int *fin, int *timer) {
    visited[u] = 1;
    disc[u] = (*timer)++;
    for (HalaEdge *e = g->adj[u]; e; e = e->next) {
        if (!visited[e->to]) dfs_visit(g, e->to, visited, disc, fin, timer);
    }
    fin[u] = (*timer)++;
}

void hala_graph_dfs_times(const HalaGraph *g, int src, int *disc, int *fin) {
    int n = g->n_nodes, timer = 0;
    int *visited = (int *)calloc(n, sizeof(int));
    for (int i = 0; i < n; i++) { disc[i] = -1; fin[i] = -1; }
    dfs_visit(g, src, visited, disc, fin, &timer);
    free(visited);
}

/* ===================================================================
 * Dijkstra's Algorithm
 * =================================================================== */

void hala_graph_dijkstra(const HalaGraph *g, int src, double *dist, int *pred) {
    int n = g->n_nodes;
    for (int i = 0; i < n; i++) { dist[i] = HALA_GRAPH_INF; pred[i] = -1; }
    dist[src] = 0.0;
    HalaMinHeap *h = hala_heap_create(n);
    hala_heap_push(h, src, 0.0);
    while (!hala_heap_empty(h)) {
        int u = hala_heap_pop(h);
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            double nd = dist[u] + e->weight;
            if (nd < dist[e->to]) {
                dist[e->to] = nd;
                pred[e->to] = u;
                if (hala_heap_contains(h, e->to))
                    hala_heap_decrease(h, e->to, nd);
                else
                    hala_heap_push(h, e->to, nd);
            }
        }
    }
    hala_heap_free(h);
}

/* Reconstruct path from pred array. Returns path length, fills path[] */
int hala_graph_reconstruct_path(const int *pred, int src, int dst, int *path) {
    if (pred[dst] == -1 && dst != src) return 0;
    int len = 0, cur = dst;
    while (cur != -1) { path[len++] = cur; cur = pred[cur]; }
    /* reverse */
    for (int i = 0; i < len / 2; i++) {
        int t = path[i]; path[i] = path[len-1-i]; path[len-1-i] = t;
    }
    return len;
}

/* ===================================================================
 * Bellman-Ford Algorithm
 * Returns 1 on success, 0 if negative cycle detected.
 * =================================================================== */

int hala_graph_bellman_ford(const HalaGraph *g, int src, double *dist, int *pred) {
    int n = g->n_nodes;
    for (int i = 0; i < n; i++) { dist[i] = HALA_GRAPH_INF; pred[i] = -1; }
    dist[src] = 0.0;
    for (int iter = 0; iter < n - 1; iter++) {
        int changed = 0;
        for (int u = 0; u < n; u++) {
            if (dist[u] >= HALA_GRAPH_INF) continue;
            for (HalaEdge *e = g->adj[u]; e; e = e->next) {
                double nd = dist[u] + e->weight;
                if (nd < dist[e->to] - HALA_GRAPH_EPS) {
                    dist[e->to] = nd;
                    pred[e->to] = u;
                    changed = 1;
                }
            }
        }
        if (!changed) break;
    }
    /* Check for negative cycles */
    for (int u = 0; u < n; u++) {
        if (dist[u] >= HALA_GRAPH_INF) continue;
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (dist[u] + e->weight < dist[e->to] - HALA_GRAPH_EPS) return 0;
        }
    }
    return 1;
}

/* ===================================================================
 * Floyd-Warshall Algorithm (All-Pairs Shortest Paths)
 * dist and next are n*n matrices (row-major). Caller allocates.
 * =================================================================== */

void hala_graph_floyd_warshall(const HalaGraph *g, double *dist, int *next) {
    int n = g->n_nodes;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            dist[i*n+j] = (i == j) ? 0.0 : HALA_GRAPH_INF;
            next[i*n+j] = -1;
        }
    }
    for (int u = 0; u < n; u++) {
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (e->weight < dist[u*n + e->to]) {
                dist[u*n + e->to] = e->weight;
                next[u*n + e->to] = e->to;
            }
        }
    }
    for (int k = 0; k < n; k++) {
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                double via = dist[i*n+k] + dist[k*n+j];
                if (via < dist[i*n+j]) {
                    dist[i*n+j] = via;
                    next[i*n+j] = next[i*n+k];
                }
            }
        }
    }
}

/* ===================================================================
 * A* Search
 * heuristic: function pointer returning estimated cost from node to goal
 * =================================================================== */

int hala_graph_astar(const HalaGraph *g, int src, int dst,
                     double (*heuristic)(int, int, void*), void *hctx,
                     double *dist, int *pred) {
    int n = g->n_nodes;
    for (int i = 0; i < n; i++) { dist[i] = HALA_GRAPH_INF; pred[i] = -1; }
    dist[src] = 0.0;
    int *closed = (int *)calloc(n, sizeof(int));
    HalaMinHeap *open = hala_heap_create(n);
    hala_heap_push(open, src, heuristic(src, dst, hctx));
    int found = 0;
    while (!hala_heap_empty(open)) {
        int u = hala_heap_pop(open);
        if (u == dst) { found = 1; break; }
        if (closed[u]) continue;
        closed[u] = 1;
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (closed[e->to]) continue;
            double nd = dist[u] + e->weight;
            if (nd < dist[e->to]) {
                dist[e->to] = nd;
                pred[e->to] = u;
                double f = nd + heuristic(e->to, dst, hctx);
                if (hala_heap_contains(open, e->to))
                    hala_heap_decrease(open, e->to, f);
                else
                    hala_heap_push(open, e->to, f);
            }
        }
    }
    hala_heap_free(open);
    free(closed);
    return found;
}

/* ===================================================================
 * Connected Components (undirected) using BFS
 * =================================================================== */

int hala_graph_connected_components(const HalaGraph *g, int *labels) {
    int n = g->n_nodes, nc = 0;
    for (int i = 0; i < n; i++) labels[i] = -1;
    HalaQueue *q = hala_queue_create(n + 1);
    for (int i = 0; i < n; i++) {
        if (labels[i] >= 0) continue;
        labels[i] = nc;
        hala_queue_push(q, i);
        while (!hala_queue_empty(q)) {
            int u = hala_queue_pop(q);
            for (HalaEdge *e = g->adj[u]; e; e = e->next) {
                if (labels[e->to] < 0) {
                    labels[e->to] = nc;
                    hala_queue_push(q, e->to);
                }
            }
        }
        nc++;
    }
    hala_queue_free(q);
    return nc;
}

/* ===================================================================
 * Strongly Connected Components (Tarjan's Algorithm)
 * =================================================================== */

typedef struct {
    const HalaGraph *g;
    int *ids, *low, *on_stack, *stack;
    int *comp;
    int id, top, n_scc;
} TarjanState;

static void tarjan_dfs(TarjanState *s, int u) {
    s->ids[u] = s->low[u] = s->id++;
    s->stack[s->top++] = u;
    s->on_stack[u] = 1;
    for (HalaEdge *e = s->g->adj[u]; e; e = e->next) {
        int v = e->to;
        if (s->ids[v] == -1) {
            tarjan_dfs(s, v);
            if (s->low[v] < s->low[u]) s->low[u] = s->low[v];
        } else if (s->on_stack[v]) {
            if (s->ids[v] < s->low[u]) s->low[u] = s->ids[v];
        }
    }
    if (s->ids[u] == s->low[u]) {
        while (1) {
            int v = s->stack[--s->top];
            s->on_stack[v] = 0;
            s->comp[v] = s->n_scc;
            if (v == u) break;
        }
        s->n_scc++;
    }
}

int hala_graph_tarjan_scc(const HalaGraph *g, int *comp) {
    int n = g->n_nodes;
    TarjanState s;
    s.g = g; s.id = 0; s.top = 0; s.n_scc = 0;
    s.ids = (int *)malloc(sizeof(int) * n);
    s.low = (int *)malloc(sizeof(int) * n);
    s.on_stack = (int *)calloc(n, sizeof(int));
    s.stack = (int *)malloc(sizeof(int) * n);
    s.comp = comp;
    for (int i = 0; i < n; i++) s.ids[i] = -1;
    for (int i = 0; i < n; i++) {
        if (s.ids[i] == -1) tarjan_dfs(&s, i);
    }
    free(s.ids); free(s.low); free(s.on_stack); free(s.stack);
    return s.n_scc;
}

/* ===================================================================
 * Topological Sort (Kahn's Algorithm)
 * Returns number of nodes in order (< n means cycle exists).
 * =================================================================== */

int hala_graph_topological_sort(const HalaGraph *g, int *order) {
    int n = g->n_nodes, cnt = 0;
    int *indeg = (int *)calloc(n, sizeof(int));
    for (int u = 0; u < n; u++)
        for (HalaEdge *e = g->adj[u]; e; e = e->next)
            indeg[e->to]++;
    HalaQueue *q = hala_queue_create(n + 1);
    for (int i = 0; i < n; i++)
        if (indeg[i] == 0) hala_queue_push(q, i);
    while (!hala_queue_empty(q)) {
        int u = hala_queue_pop(q);
        order[cnt++] = u;
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            indeg[e->to]--;
            if (indeg[e->to] == 0) hala_queue_push(q, e->to);
        }
    }
    hala_queue_free(q);
    free(indeg);
    return cnt;
}

/* ===================================================================
 * Minimum Spanning Tree - Kruskal's Algorithm
 * Returns total MST weight. mst_edges: pairs (u,v) of MST edges.
 * =================================================================== */

typedef struct { int u, v; double w; } KruskalEdge;

static int kruskal_cmp(const void *a, const void *b) {
    double d = ((const KruskalEdge *)a)->w - ((const KruskalEdge *)b)->w;
    return (d < 0) ? -1 : (d > 0) ? 1 : 0;
}

double hala_graph_kruskal(const HalaGraph *g, int *mst_u, int *mst_v, int *mst_count) {
    int n = g->n_nodes;
    /* Collect all edges */
    int ecap = g->n_edges * 2 + 1;
    KruskalEdge *edges = (KruskalEdge *)malloc(sizeof(KruskalEdge) * ecap);
    int ne = 0;
    for (int u = 0; u < n; u++) {
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (!g->directed && u > e->to) continue; /* avoid duplicates */
            edges[ne].u = u; edges[ne].v = e->to; edges[ne].w = e->weight;
            ne++;
        }
    }
    qsort(edges, ne, sizeof(KruskalEdge), kruskal_cmp);
    HalaUnionFind *uf = hala_uf_create(n);
    double total = 0.0;
    int cnt = 0;
    for (int i = 0; i < ne && cnt < n - 1; i++) {
        if (hala_uf_union(uf, edges[i].u, edges[i].v)) {
            if (mst_u) mst_u[cnt] = edges[i].u;
            if (mst_v) mst_v[cnt] = edges[i].v;
            total += edges[i].w;
            cnt++;
        }
    }
    if (mst_count) *mst_count = cnt;
    hala_uf_free(uf);
    free(edges);
    return total;
}

/* ===================================================================
 * Minimum Spanning Tree - Prim's Algorithm
 * =================================================================== */

double hala_graph_prim(const HalaGraph *g, int *parent) {
    int n = g->n_nodes;
    double *key = (double *)malloc(sizeof(double) * n);
    int *in_mst = (int *)calloc(n, sizeof(int));
    for (int i = 0; i < n; i++) { key[i] = HALA_GRAPH_INF; parent[i] = -1; }
    key[0] = 0.0;
    HalaMinHeap *h = hala_heap_create(n);
    hala_heap_push(h, 0, 0.0);
    double total = 0.0;
    while (!hala_heap_empty(h)) {
        int u = hala_heap_pop(h);
        if (in_mst[u]) continue;
        in_mst[u] = 1;
        total += key[u];
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (!in_mst[e->to] && e->weight < key[e->to]) {
                key[e->to] = e->weight;
                parent[e->to] = u;
                if (hala_heap_contains(h, e->to))
                    hala_heap_decrease(h, e->to, e->weight);
                else
                    hala_heap_push(h, e->to, e->weight);
            }
        }
    }
    hala_heap_free(h);
    free(key); free(in_mst);
    return total;
}

/* ===================================================================
 * Bipartite Check
 * =================================================================== */

int hala_graph_is_bipartite(const HalaGraph *g, int *color) {
    int n = g->n_nodes;
    for (int i = 0; i < n; i++) color[i] = -1;
    HalaQueue *q = hala_queue_create(n + 1);
    for (int s = 0; s < n; s++) {
        if (color[s] >= 0) continue;
        color[s] = 0;
        hala_queue_push(q, s);
        while (!hala_queue_empty(q)) {
            int u = hala_queue_pop(q);
            for (HalaEdge *e = g->adj[u]; e; e = e->next) {
                if (color[e->to] < 0) {
                    color[e->to] = 1 - color[u];
                    hala_queue_push(q, e->to);
                } else if (color[e->to] == color[u]) {
                    hala_queue_free(q);
                    return 0;
                }
            }
        }
    }
    hala_queue_free(q);
    return 1;
}

/* ===================================================================
 * Cycle Detection
 * =================================================================== */

static int cycle_dfs(const HalaGraph *g, int u, int *color) {
    color[u] = 1; /* gray */
    for (HalaEdge *e = g->adj[u]; e; e = e->next) {
        if (color[e->to] == 1) return 1; /* back edge */
        if (color[e->to] == 0 && cycle_dfs(g, e->to, color)) return 1;
    }
    color[u] = 2; /* black */
    return 0;
}

int hala_graph_has_cycle(const HalaGraph *g) {
    int n = g->n_nodes;
    int *color = (int *)calloc(n, sizeof(int));
    int result = 0;
    for (int i = 0; i < n; i++) {
        if (color[i] == 0 && cycle_dfs(g, i, color)) { result = 1; break; }
    }
    free(color);
    return result;
}

/* ===================================================================
 * Bridge Detection (undirected)
 * =================================================================== */

typedef struct {
    const HalaGraph *g;
    int *disc, *low, *visited;
    int *bridge_u, *bridge_v;
    int timer, n_bridges;
} BridgeState;

static void bridge_dfs(BridgeState *s, int u, int parent) {
    s->visited[u] = 1;
    s->disc[u] = s->low[u] = s->timer++;
    for (HalaEdge *e = s->g->adj[u]; e; e = e->next) {
        int v = e->to;
        if (!s->visited[v]) {
            bridge_dfs(s, v, u);
            if (s->low[v] < s->low[u]) s->low[u] = s->low[v];
            if (s->low[v] > s->disc[u]) {
                s->bridge_u[s->n_bridges] = u;
                s->bridge_v[s->n_bridges] = v;
                s->n_bridges++;
            }
        } else if (v != parent) {
            if (s->disc[v] < s->low[u]) s->low[u] = s->disc[v];
        }
    }
}

int hala_graph_find_bridges(const HalaGraph *g, int *bridge_u, int *bridge_v) {
    int n = g->n_nodes;
    BridgeState s;
    s.g = g; s.timer = 0; s.n_bridges = 0;
    s.disc = (int *)malloc(sizeof(int) * n);
    s.low = (int *)malloc(sizeof(int) * n);
    s.visited = (int *)calloc(n, sizeof(int));
    s.bridge_u = bridge_u; s.bridge_v = bridge_v;
    for (int i = 0; i < n; i++) {
        if (!s.visited[i]) bridge_dfs(&s, i, -1);
    }
    free(s.disc); free(s.low); free(s.visited);
    return s.n_bridges;
}

/* ===================================================================
 * Articulation Points
 * =================================================================== */

typedef struct {
    const HalaGraph *g;
    int *disc, *low, *visited, *is_ap;
    int timer;
} APState;

static void ap_dfs(APState *s, int u, int parent) {
    s->visited[u] = 1;
    s->disc[u] = s->low[u] = s->timer++;
    int children = 0;
    for (HalaEdge *e = s->g->adj[u]; e; e = e->next) {
        int v = e->to;
        if (!s->visited[v]) {
            children++;
            ap_dfs(s, v, u);
            if (s->low[v] < s->low[u]) s->low[u] = s->low[v];
            if (parent == -1 && children > 1) s->is_ap[u] = 1;
            if (parent != -1 && s->low[v] >= s->disc[u]) s->is_ap[u] = 1;
        } else if (v != parent) {
            if (s->disc[v] < s->low[u]) s->low[u] = s->disc[v];
        }
    }
}

int hala_graph_articulation_points(const HalaGraph *g, int *is_ap) {
    int n = g->n_nodes;
    APState s;
    s.g = g; s.timer = 0; s.is_ap = is_ap;
    s.disc = (int *)malloc(sizeof(int) * n);
    s.low = (int *)malloc(sizeof(int) * n);
    s.visited = (int *)calloc(n, sizeof(int));
    for (int i = 0; i < n; i++) is_ap[i] = 0;
    for (int i = 0; i < n; i++) {
        if (!s.visited[i]) ap_dfs(&s, i, -1);
    }
    int count = 0;
    for (int i = 0; i < n; i++) if (is_ap[i]) count++;
    free(s.disc); free(s.low); free(s.visited);
    return count;
}

/* ===================================================================
 * Flow Network Helpers
 * =================================================================== */

static HalaFlowNetwork *hala_flow_create(int n) {
    HalaFlowNetwork *fn = (HalaFlowNetwork *)malloc(sizeof(HalaFlowNetwork));
    fn->n = n;
    fn->edges = (HalaFlowEdge **)malloc(sizeof(HalaFlowEdge *) * n);
    fn->edge_count = (int *)calloc(n, sizeof(int));
    fn->edge_cap = (int *)malloc(sizeof(int) * n);
    for (int i = 0; i < n; i++) {
        fn->edge_cap[i] = 8;
        fn->edges[i] = (HalaFlowEdge *)malloc(sizeof(HalaFlowEdge) * 8);
    }
    return fn;
}

static void hala_flow_add_edge(HalaFlowNetwork *fn, int u, int v, double cap) {
    /* Grow if needed */
    if (fn->edge_count[u] >= fn->edge_cap[u]) {
        fn->edge_cap[u] *= 2;
        fn->edges[u] = (HalaFlowEdge *)realloc(fn->edges[u],
            sizeof(HalaFlowEdge) * fn->edge_cap[u]);
    }
    if (fn->edge_count[v] >= fn->edge_cap[v]) {
        fn->edge_cap[v] *= 2;
        fn->edges[v] = (HalaFlowEdge *)realloc(fn->edges[v],
            sizeof(HalaFlowEdge) * fn->edge_cap[v]);
    }
    int iu = fn->edge_count[u], iv = fn->edge_count[v];
    fn->edges[u][iu] = (HalaFlowEdge){v, cap, 0.0, iv};
    fn->edges[v][iv] = (HalaFlowEdge){u, 0.0, 0.0, iu}; /* reverse edge */
    fn->edge_count[u]++;
    fn->edge_count[v]++;
}

static void hala_flow_free(HalaFlowNetwork *fn) {
    if (!fn) return;
    for (int i = 0; i < fn->n; i++) free(fn->edges[i]);
    free(fn->edges); free(fn->edge_count); free(fn->edge_cap); free(fn);
}

/* ===================================================================
 * Dinic's Max-Flow Algorithm
 * =================================================================== */

static int dinic_bfs(HalaFlowNetwork *fn, int s, int t, int *level) {
    for (int i = 0; i < fn->n; i++) level[i] = -1;
    level[s] = 0;
    HalaQueue *q = hala_queue_create(fn->n + 1);
    hala_queue_push(q, s);
    while (!hala_queue_empty(q)) {
        int u = hala_queue_pop(q);
        for (int i = 0; i < fn->edge_count[u]; i++) {
            HalaFlowEdge *e = &fn->edges[u][i];
            if (level[e->to] < 0 && e->cap - e->flow > HALA_GRAPH_EPS) {
                level[e->to] = level[u] + 1;
                hala_queue_push(q, e->to);
            }
        }
    }
    hala_queue_free(q);
    return level[t] >= 0;
}

static double dinic_dfs(HalaFlowNetwork *fn, int u, int t, double pushed,
                         int *level, int *iter) {
    if (u == t) return pushed;
    for (; iter[u] < fn->edge_count[u]; iter[u]++) {
        HalaFlowEdge *e = &fn->edges[u][iter[u]];
        if (level[e->to] != level[u] + 1 || e->cap - e->flow <= HALA_GRAPH_EPS)
            continue;
        double d = dinic_dfs(fn, e->to, t, fmin(pushed, e->cap - e->flow), level, iter);
        if (d > HALA_GRAPH_EPS) {
            e->flow += d;
            fn->edges[e->to][e->rev].flow -= d;
            return d;
        }
    }
    return 0.0;
}

double hala_graph_max_flow_dinic(const HalaGraph *g, int s, int t) {
    int n = g->n_nodes;
    HalaFlowNetwork *fn = hala_flow_create(n);
    /* Build flow network from graph */
    for (int u = 0; u < n; u++) {
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            hala_flow_add_edge(fn, u, e->to, e->weight);
        }
    }
    int *level = (int *)malloc(sizeof(int) * n);
    int *iter = (int *)malloc(sizeof(int) * n);
    double flow = 0.0;
    while (dinic_bfs(fn, s, t, level)) {
        for (int i = 0; i < n; i++) iter[i] = 0;
        double d;
        while ((d = dinic_dfs(fn, s, t, HALA_GRAPH_INF, level, iter)) > HALA_GRAPH_EPS) {
            flow += d;
        }
    }
    free(level); free(iter);
    hala_flow_free(fn);
    return flow;
}

/* ===================================================================
 * Edmonds-Karp Max-Flow (BFS-based Ford-Fulkerson)
 * =================================================================== */

double hala_graph_max_flow_ek(const HalaGraph *g, int s, int t) {
    int n = g->n_nodes;
    HalaFlowNetwork *fn = hala_flow_create(n);
    for (int u = 0; u < n; u++)
        for (HalaEdge *e = g->adj[u]; e; e = e->next)
            hala_flow_add_edge(fn, u, e->to, e->weight);

    double flow = 0.0;
    int *pred_node = (int *)malloc(sizeof(int) * n);
    int *pred_edge = (int *)malloc(sizeof(int) * n);
    HalaQueue *q = hala_queue_create(n + 1);

    while (1) {
        for (int i = 0; i < n; i++) pred_node[i] = -1;
        pred_node[s] = s;
        q->front = q->rear = 0;
        hala_queue_push(q, s);
        while (!hala_queue_empty(q) && pred_node[t] == -1) {
            int u = hala_queue_pop(q);
            for (int i = 0; i < fn->edge_count[u]; i++) {
                HalaFlowEdge *e = &fn->edges[u][i];
                if (pred_node[e->to] == -1 && e->cap - e->flow > HALA_GRAPH_EPS) {
                    pred_node[e->to] = u;
                    pred_edge[e->to] = i;
                    hala_queue_push(q, e->to);
                }
            }
        }
        if (pred_node[t] == -1) break;
        /* Find bottleneck */
        double aug = HALA_GRAPH_INF;
        for (int v = t; v != s; v = pred_node[v]) {
            HalaFlowEdge *e = &fn->edges[pred_node[v]][pred_edge[v]];
            if (e->cap - e->flow < aug) aug = e->cap - e->flow;
        }
        /* Augment */
        for (int v = t; v != s; v = pred_node[v]) {
            HalaFlowEdge *e = &fn->edges[pred_node[v]][pred_edge[v]];
            e->flow += aug;
            fn->edges[e->to][e->rev].flow -= aug;
        }
        flow += aug;
    }
    free(pred_node); free(pred_edge);
    hala_queue_free(q);
    hala_flow_free(fn);
    return flow;
}

/* ===================================================================
 * Min-Cost Max-Flow (SPFA / Bellman-Ford based)
 * =================================================================== */

static HalaCostFlowNetwork *hala_cflow_create(int n) {
    HalaCostFlowNetwork *fn = (HalaCostFlowNetwork *)malloc(sizeof(HalaCostFlowNetwork));
    fn->n = n;
    fn->edges = (HalaCostFlowEdge **)malloc(sizeof(HalaCostFlowEdge *) * n);
    fn->edge_count = (int *)calloc(n, sizeof(int));
    fn->edge_cap = (int *)malloc(sizeof(int) * n);
    for (int i = 0; i < n; i++) {
        fn->edge_cap[i] = 8;
        fn->edges[i] = (HalaCostFlowEdge *)malloc(sizeof(HalaCostFlowEdge) * 8);
    }
    return fn;
}

static void hala_cflow_add_edge(HalaCostFlowNetwork *fn, int u, int v, double cap, double cost) {
    if (fn->edge_count[u] >= fn->edge_cap[u]) {
        fn->edge_cap[u] *= 2;
        fn->edges[u] = (HalaCostFlowEdge *)realloc(fn->edges[u],
            sizeof(HalaCostFlowEdge) * fn->edge_cap[u]);
    }
    if (fn->edge_count[v] >= fn->edge_cap[v]) {
        fn->edge_cap[v] *= 2;
        fn->edges[v] = (HalaCostFlowEdge *)realloc(fn->edges[v],
            sizeof(HalaCostFlowEdge) * fn->edge_cap[v]);
    }
    int iu = fn->edge_count[u], iv = fn->edge_count[v];
    fn->edges[u][iu] = (HalaCostFlowEdge){v, cap, cost, 0.0, iv};
    fn->edges[v][iv] = (HalaCostFlowEdge){u, 0.0, -cost, 0.0, iu};
    fn->edge_count[u]++;
    fn->edge_count[v]++;
}

static void hala_cflow_free(HalaCostFlowNetwork *fn) {
    if (!fn) return;
    for (int i = 0; i < fn->n; i++) free(fn->edges[i]);
    free(fn->edges); free(fn->edge_count); free(fn->edge_cap); free(fn);
}

double hala_graph_min_cost_flow(const HalaGraph *g, int s, int t,
                                 double max_flow_limit, double *out_flow) {
    int n = g->n_nodes;
    HalaCostFlowNetwork *fn = hala_cflow_create(n);
    /* Build: edge weight = capacity, we need cost info too.
       Convention: for this function, edge weight = capacity, cost = 1.0 per unit */
    for (int u = 0; u < n; u++)
        for (HalaEdge *e = g->adj[u]; e; e = e->next)
            hala_cflow_add_edge(fn, u, e->to, e->weight, 1.0);

    double total_flow = 0.0, total_cost = 0.0;
    double *dist = (double *)malloc(sizeof(double) * n);
    int *in_queue = (int *)calloc(n, sizeof(int));
    int *prev_node = (int *)malloc(sizeof(int) * n);
    int *prev_edge = (int *)malloc(sizeof(int) * n);
    HalaQueue *q = hala_queue_create(n * n + 1);

    while (total_flow < max_flow_limit - HALA_GRAPH_EPS) {
        /* SPFA to find shortest path by cost */
        for (int i = 0; i < n; i++) { dist[i] = HALA_GRAPH_INF; prev_node[i] = -1; in_queue[i] = 0; }
        dist[s] = 0.0; in_queue[s] = 1;
        q->front = q->rear = 0;
        hala_queue_push(q, s);
        while (!hala_queue_empty(q)) {
            int u = hala_queue_pop(q);
            in_queue[u] = 0;
            for (int i = 0; i < fn->edge_count[u]; i++) {
                HalaCostFlowEdge *e = &fn->edges[u][i];
                if (e->cap - e->flow > HALA_GRAPH_EPS && dist[u] + e->cost < dist[e->to] - HALA_GRAPH_EPS) {
                    dist[e->to] = dist[u] + e->cost;
                    prev_node[e->to] = u;
                    prev_edge[e->to] = i;
                    if (!in_queue[e->to]) { in_queue[e->to] = 1; hala_queue_push(q, e->to); }
                }
            }
        }
        if (dist[t] >= HALA_GRAPH_INF) break;
        /* Find bottleneck */
        double aug = max_flow_limit - total_flow;
        for (int v = t; v != s; v = prev_node[v]) {
            HalaCostFlowEdge *e = &fn->edges[prev_node[v]][prev_edge[v]];
            if (e->cap - e->flow < aug) aug = e->cap - e->flow;
        }
        /* Augment */
        for (int v = t; v != s; v = prev_node[v]) {
            HalaCostFlowEdge *e = &fn->edges[prev_node[v]][prev_edge[v]];
            e->flow += aug;
            fn->edges[e->to][e->rev].flow -= aug;
        }
        total_flow += aug;
        total_cost += aug * dist[t];
    }
    if (out_flow) *out_flow = total_flow;
    free(dist); free(in_queue); free(prev_node); free(prev_edge);
    hala_queue_free(q);
    hala_cflow_free(fn);
    return total_cost;
}

/* ===================================================================
 * Bipartite Matching (Hopcroft-Karp)
 * g must be bipartite. left_size = number of left nodes (0..left_size-1).
 * match_l[i] = matched right node for left i, or -1.
 * match_r[j] = matched left node for right j, or -1.
 * Returns size of maximum matching.
 * =================================================================== */

static int hk_bfs(const HalaGraph *g, int left_size, int *match_l, int *match_r,
                   int *dist_l) {
    int n = g->n_nodes;
    HalaQueue *q = hala_queue_create(n + 1);
    int found = 0;
    for (int u = 0; u < left_size; u++) {
        if (match_l[u] == -1) {
            dist_l[u] = 0;
            hala_queue_push(q, u);
        } else {
            dist_l[u] = (int)HALA_GRAPH_MAX_NODES + 1;
        }
    }
    while (!hala_queue_empty(q)) {
        int u = hala_queue_pop(q);
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            int v = e->to;
            int w = match_r[v - left_size];
            if (w == -1) {
                found = 1;
            } else if (dist_l[w] > dist_l[u] + 1) {
                dist_l[w] = dist_l[u] + 1;
                hala_queue_push(q, w);
            }
        }
    }
    hala_queue_free(q);
    return found;
}

static int hk_dfs(const HalaGraph *g, int u, int left_size, int *match_l,
                   int *match_r, int *dist_l) {
    for (HalaEdge *e = g->adj[u]; e; e = e->next) {
        int v = e->to;
        int w = match_r[v - left_size];
        if (w == -1 || (dist_l[w] == dist_l[u] + 1 &&
            hk_dfs(g, w, left_size, match_l, match_r, dist_l))) {
            match_l[u] = v;
            match_r[v - left_size] = u;
            return 1;
        }
    }
    dist_l[u] = (int)HALA_GRAPH_MAX_NODES + 1;
    return 0;
}

int hala_graph_hopcroft_karp(const HalaGraph *g, int left_size,
                              int *match_l, int *match_r) {
    int right_size = g->n_nodes - left_size;
    for (int i = 0; i < left_size; i++) match_l[i] = -1;
    for (int i = 0; i < right_size; i++) match_r[i] = -1;
    int *dist_l = (int *)malloc(sizeof(int) * left_size);
    int matching = 0;
    while (hk_bfs(g, left_size, match_l, match_r, dist_l)) {
        for (int u = 0; u < left_size; u++) {
            if (match_l[u] == -1) {
                matching += hk_dfs(g, u, left_size, match_l, match_r, dist_l);
            }
        }
    }
    free(dist_l);
    return matching;
}

/* ===================================================================
 * Hungarian Algorithm (min-cost bipartite matching)
 * cost[i*n+j] = cost of assigning left i to right j.
 * assignment[i] = column assigned to row i. Returns total cost.
 * =================================================================== */

double hala_graph_hungarian(const double *cost, int n, int *assignment) {
    double *u = (double *)calloc(n + 1, sizeof(double));
    double *v = (double *)calloc(n + 1, sizeof(double));
    int *p = (int *)calloc(n + 1, sizeof(int));
    int *way = (int *)calloc(n + 1, sizeof(int));

    for (int i = 1; i <= n; i++) {
        p[0] = i;
        int j0 = 0;
        double *minv = (double *)malloc(sizeof(double) * (n + 1));
        int *used = (int *)calloc(n + 1, sizeof(int));
        for (int j = 0; j <= n; j++) minv[j] = HALA_GRAPH_INF;

        do {
            used[j0] = 1;
            int i0 = p[j0], j1 = 0;
            double delta = HALA_GRAPH_INF;
            for (int j = 1; j <= n; j++) {
                if (used[j]) continue;
                double cur = cost[(i0-1)*n + (j-1)] - u[i0] - v[j];
                if (cur < minv[j]) { minv[j] = cur; way[j] = j0; }
                if (minv[j] < delta) { delta = minv[j]; j1 = j; }
            }
            for (int j = 0; j <= n; j++) {
                if (used[j]) { u[p[j]] += delta; v[j] -= delta; }
                else minv[j] -= delta;
            }
            j0 = j1;
        } while (p[j0] != 0);

        do {
            int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0);

        free(minv); free(used);
    }

    double total = 0.0;
    for (int j = 1; j <= n; j++) {
        if (p[j] != 0) {
            assignment[p[j] - 1] = j - 1;
            total += cost[(p[j]-1)*n + (j-1)];
        }
    }
    free(u); free(v); free(p); free(way);
    return total;
}

/* ===================================================================
 * Graph Coloring - Greedy (Welsh-Powell)
 * Returns number of colors used.
 * =================================================================== */

int hala_graph_greedy_coloring(const HalaGraph *g, int *colors) {
    int n = g->n_nodes;
    /* Sort nodes by degree descending */
    int *order = (int *)malloc(sizeof(int) * n);
    int *deg = (int *)malloc(sizeof(int) * n);
    for (int i = 0; i < n; i++) { order[i] = i; deg[i] = hala_graph_degree(g, i); }
    /* Simple insertion sort by degree desc */
    for (int i = 1; i < n; i++) {
        int key_o = order[i], key_d = deg[order[i]];
        int j = i - 1;
        while (j >= 0 && deg[order[j]] < key_d) { order[j+1] = order[j]; j--; }
        order[j+1] = key_o;
    }
    for (int i = 0; i < n; i++) colors[i] = -1;
    int *used = (int *)calloc(n, sizeof(int));
    int max_color = 0;
    for (int idx = 0; idx < n; idx++) {
        int u = order[idx];
        /* Mark colors used by neighbors */
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (colors[e->to] >= 0) used[colors[e->to]] = 1;
        }
        /* Find smallest available color */
        int c = 0;
        while (used[c]) c++;
        colors[u] = c;
        if (c + 1 > max_color) max_color = c + 1;
        /* Reset used array */
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (colors[e->to] >= 0) used[colors[e->to]] = 0;
        }
    }
    free(order); free(deg); free(used);
    return max_color;
}

/* ===================================================================
 * DSatur Coloring (Degree of Saturation)
 * =================================================================== */

int hala_graph_dsatur_coloring(const HalaGraph *g, int *colors) {
    int n = g->n_nodes;
    int *sat = (int *)calloc(n, sizeof(int)); /* saturation degree */
    int *deg = (int *)malloc(sizeof(int) * n);
    int *done = (int *)calloc(n, sizeof(int));
    for (int i = 0; i < n; i++) { colors[i] = -1; deg[i] = hala_graph_degree(g, i); }
    int *used = (int *)calloc(n, sizeof(int));
    int max_color = 0;

    for (int step = 0; step < n; step++) {
        /* Pick uncolored node with max saturation, break ties by degree */
        int best = -1;
        for (int i = 0; i < n; i++) {
            if (done[i]) continue;
            if (best == -1 || sat[i] > sat[best] ||
                (sat[i] == sat[best] && deg[i] > deg[best])) {
                best = i;
            }
        }
        /* Find smallest available color */
        for (HalaEdge *e = g->adj[best]; e; e = e->next)
            if (colors[e->to] >= 0) used[colors[e->to]] = 1;
        int c = 0;
        while (used[c]) c++;
        colors[best] = c;
        done[best] = 1;
        if (c + 1 > max_color) max_color = c + 1;
        /* Update saturation of neighbors */
        for (HalaEdge *e = g->adj[best]; e; e = e->next) {
            if (!done[e->to]) sat[e->to]++;
        }
        /* Reset used */
        for (HalaEdge *e = g->adj[best]; e; e = e->next)
            if (colors[e->to] >= 0) used[colors[e->to]] = 0;
    }
    free(sat); free(deg); free(done); free(used);
    return max_color;
}

/* ===================================================================
 * Label Propagation (Community Detection)
 * labels[i] = community label for node i. Returns number of communities.
 * =================================================================== */

int hala_graph_label_propagation(const HalaGraph *g, int *labels, int max_iter) {
    int n = g->n_nodes;
    for (int i = 0; i < n; i++) labels[i] = i;
    int *order = (int *)malloc(sizeof(int) * n);
    int *counts = (int *)calloc(n, sizeof(int));

    for (int iter = 0; iter < max_iter; iter++) {
        /* Shuffle order (simple Fisher-Yates with deterministic seed) */
        for (int i = 0; i < n; i++) order[i] = i;
        for (int i = n - 1; i > 0; i--) {
            int j = (i * 7 + iter * 13) % (i + 1);
            int t = order[i]; order[i] = order[j]; order[j] = t;
        }
        int changed = 0;
        for (int idx = 0; idx < n; idx++) {
            int u = order[idx];
            if (!g->adj[u]) continue;
            /* Count neighbor labels */
            for (HalaEdge *e = g->adj[u]; e; e = e->next)
                counts[labels[e->to]]++;
            /* Find most frequent label */
            int best_label = labels[u], best_count = 0;
            for (HalaEdge *e = g->adj[u]; e; e = e->next) {
                int lbl = labels[e->to];
                if (counts[lbl] > best_count) {
                    best_count = counts[lbl];
                    best_label = lbl;
                }
                counts[lbl] = 0; /* reset */
            }
            if (best_label != labels[u]) { labels[u] = best_label; changed = 1; }
        }
        if (!changed) break;
    }
    /* Count distinct communities */
    int *seen = (int *)calloc(n, sizeof(int));
    int nc = 0;
    for (int i = 0; i < n; i++) {
        if (!seen[labels[i]]) { seen[labels[i]] = 1; nc++; }
    }
    free(order); free(counts); free(seen);
    return nc;
}

/* ===================================================================
 * Modularity Calculation
 * =================================================================== */

double hala_graph_modularity(const HalaGraph *g, const int *labels) {
    int n = g->n_nodes;
    double m = 0.0;
    for (int u = 0; u < n; u++)
        for (HalaEdge *e = g->adj[u]; e; e = e->next)
            m += 1.0;
    if (!g->directed) m /= 2.0;
    if (m < HALA_GRAPH_EPS) return 0.0;

    double Q = 0.0;
    int *deg = (int *)malloc(sizeof(int) * n);
    for (int i = 0; i < n; i++) deg[i] = hala_graph_degree(g, i);

    for (int u = 0; u < n; u++) {
        for (HalaEdge *e = g->adj[u]; e; e = e->next) {
            if (labels[u] == labels[e->to]) {
                Q += 1.0 - (double)(deg[u] * deg[e->to]) / (2.0 * m);
            }
        }
    }
    free(deg);
    return Q / (2.0 * m);
}

/* ===================================================================
 * Bron-Kerbosch (Maximal Cliques)
 * Calls callback for each maximal clique found.
 * =================================================================== */

typedef struct {
    void (*callback)(const int *clique, int size, void *ctx);
    void *ctx;
} BKContext;

static void bk_pivot(const HalaGraph *g, int *R, int rsize, int *P, int psize,
                      int *X, int xsize, BKContext *bk) {
    if (psize == 0 && xsize == 0) {
        bk->callback(R, rsize, bk->ctx);
        return;
    }
    /* Choose pivot from P union X with max connections to P */
    int pivot = -1, max_conn = -1;
    for (int i = 0; i < psize; i++) {
        int conn = 0;
        for (int j = 0; j < psize; j++)
            if (hala_graph_has_edge(g, P[i], P[j])) conn++;
        if (conn > max_conn) { max_conn = conn; pivot = P[i]; }
    }
    for (int i = 0; i < xsize; i++) {
        int conn = 0;
        for (int j = 0; j < psize; j++)
            if (hala_graph_has_edge(g, X[i], P[j])) conn++;
        if (conn > max_conn) { max_conn = conn; pivot = X[i]; }
    }

    int *newP = (int *)malloc(sizeof(int) * psize);
    int *newX = (int *)malloc(sizeof(int) * xsize);

    for (int i = 0; i < psize; i++) {
        int v = P[i];
        if (pivot >= 0 && hala_graph_has_edge(g, pivot, v)) continue;
        /* R' = R + {v} */
        R[rsize] = v;
        /* P' = P intersect N(v) */
        int np = 0;
        for (int j = 0; j < psize; j++)
            if (hala_graph_has_edge(g, v, P[j])) newP[np++] = P[j];
        /* X' = X intersect N(v) */
        int nx = 0;
        for (int j = 0; j < xsize; j++)
            if (hala_graph_has_edge(g, v, X[j])) newX[nx++] = X[j];

        bk_pivot(g, R, rsize + 1, newP, np, newX, nx, bk);

        /* Move v from P to X */
        for (int j = i; j < psize - 1; j++) P[j] = P[j+1];
        psize--;
        X[xsize++] = v;
        i--;
    }
    free(newP); free(newX);
}

void hala_graph_bron_kerbosch(const HalaGraph *g,
                               void (*callback)(const int*, int, void*), void *ctx) {
    int n = g->n_nodes;
    int *R = (int *)malloc(sizeof(int) * n);
    int *P = (int *)malloc(sizeof(int) * n);
    int *X = (int *)malloc(sizeof(int) * n);
    for (int i = 0; i < n; i++) P[i] = i;
    BKContext bk = {callback, ctx};
    bk_pivot(g, R, 0, P, n, X, 0, &bk);
    free(R); free(P); free(X);
}

/* ===================================================================
 * Degree Centrality
 * =================================================================== */

void hala_graph_degree_centrality(const HalaGraph *g, double *centrality) {
    int n = g->n_nodes;
    double denom = (n > 1) ? (double)(n - 1) : 1.0;
    for (int i = 0; i < n; i++)
        centrality[i] = (double)hala_graph_degree(g, i) / denom;
}

/* ===================================================================
 * Betweenness Centrality (Brandes' Algorithm)
 * =================================================================== */

void hala_graph_betweenness_centrality(const HalaGraph *g, double *bc) {
    int n = g->n_nodes;
    for (int i = 0; i < n; i++) bc[i] = 0.0;

    double *sigma = (double *)malloc(sizeof(double) * n);
    double *delta = (double *)malloc(sizeof(double) * n);
    double *dist = (double *)malloc(sizeof(double) * n);
    int *stack = (int *)malloc(sizeof(int) * n);
    int **pred = (int **)malloc(sizeof(int *) * n);
    int *pred_count = (int *)malloc(sizeof(int) * n);
    for (int i = 0; i < n; i++)
        pred[i] = (int *)malloc(sizeof(int) * n);

    HalaQueue *q = hala_queue_create(n + 1);

    for (int s = 0; s < n; s++) {
        int top = 0;
        for (int i = 0; i < n; i++) {
            sigma[i] = 0.0; delta[i] = 0.0;
            dist[i] = -1.0; pred_count[i] = 0;
        }
        sigma[s] = 1.0; dist[s] = 0.0;
        q->front = q->rear = 0;
        hala_queue_push(q, s);

        while (!hala_queue_empty(q)) {
            int v = hala_queue_pop(q);
            stack[top++] = v;
            for (HalaEdge *e = g->adj[v]; e; e = e->next) {
                int w = e->to;
                if (dist[w] < 0) {
                    dist[w] = dist[v] + 1;
                    hala_queue_push(q, w);
                }
                if (dist[w] == dist[v] + 1) {
                    sigma[w] += sigma[v];
                    pred[w][pred_count[w]++] = v;
                }
            }
        }

        while (top > 0) {
            int w = stack[--top];
            for (int i = 0; i < pred_count[w]; i++) {
                int v = pred[w][i];
                delta[v] += (sigma[v] / sigma[w]) * (1.0 + delta[w]);
            }
            if (w != s) bc[w] += delta[w];
        }
    }

    /* Normalize for undirected graphs */
    if (!g->directed) {
        for (int i = 0; i < n; i++) bc[i] /= 2.0;
    }

    for (int i = 0; i < n; i++) free(pred[i]);
    free(pred); free(pred_count);
    free(sigma); free(delta); free(dist); free(stack);
    hala_queue_free(q);
}

/* ===================================================================
 * Closeness Centrality
 * =================================================================== */

void hala_graph_closeness_centrality(const HalaGraph *g, double *cc) {
    int n = g->n_nodes;
    double *dist = (double *)malloc(sizeof(double) * n);
    int *pred = (int *)malloc(sizeof(int) * n);

    for (int s = 0; s < n; s++) {
        hala_graph_bfs(g, s, dist, pred);
        double sum = 0.0;
        int reachable = 0;
        for (int i = 0; i < n; i++) {
            if (i != s && dist[i] < HALA_GRAPH_INF) {
                sum += dist[i];
                reachable++;
            }
        }
        cc[s] = (reachable > 0) ? (double)reachable / sum : 0.0;
    }
    free(dist); free(pred);
}

/* ===================================================================
 * PageRank
 * =================================================================== */

void hala_graph_pagerank(const HalaGraph *g, double damping, int max_iter,
                          double tol, double *rank) {
    int n = g->n_nodes;
    double *new_rank = (double *)malloc(sizeof(double) * n);
    double init = 1.0 / n;
    for (int i = 0; i < n; i++) rank[i] = init;

    int *out_deg = (int *)malloc(sizeof(int) * n);
    for (int i = 0; i < n; i++) out_deg[i] = hala_graph_degree(g, i);

    for (int iter = 0; iter < max_iter; iter++) {
        double dangling = 0.0;
        for (int i = 0; i < n; i++) {
            if (out_deg[i] == 0) dangling += rank[i];
        }
        for (int i = 0; i < n; i++)
            new_rank[i] = (1.0 - damping) / n + damping * dangling / n;

        for (int u = 0; u < n; u++) {
            if (out_deg[u] == 0) continue;
            double contrib = damping * rank[u] / out_deg[u];
            for (HalaEdge *e = g->adj[u]; e; e = e->next)
                new_rank[e->to] += contrib;
        }

        double diff = 0.0;
        for (int i = 0; i < n; i++) {
            double d = new_rank[i] - rank[i];
            diff += d * d;
            rank[i] = new_rank[i];
        }
        if (sqrt(diff) < tol) break;
    }
    free(new_rank); free(out_deg);
}

/* ===================================================================
 * Eccentricity, Radius, Diameter
 * =================================================================== */

int hala_graph_eccentricity(const HalaGraph *g, int node) {
    int n = g->n_nodes;
    double *dist = (double *)malloc(sizeof(double) * n);
    int *pred = (int *)malloc(sizeof(int) * n);
    hala_graph_bfs(g, node, dist, pred);
    int ecc = 0;
    for (int i = 0; i < n; i++) {
        if (dist[i] < HALA_GRAPH_INF && (int)dist[i] > ecc)
            ecc = (int)dist[i];
    }
    free(dist); free(pred);
    return ecc;
}

int hala_graph_radius(const HalaGraph *g) {
    int n = g->n_nodes, rad = n + 1;
    for (int i = 0; i < n; i++) {
        int e = hala_graph_eccentricity(g, i);
        if (e < rad) rad = e;
    }
    return rad;
}

int hala_graph_diameter(const HalaGraph *g) {
    int n = g->n_nodes, diam = 0;
    for (int i = 0; i < n; i++) {
        int e = hala_graph_eccentricity(g, i);
        if (e > diam) diam = e;
    }
    return diam;
}

/* ===================================================================
 * Graph Density
 * =================================================================== */

double hala_graph_density(const HalaGraph *g) {
    int n = g->n_nodes;
    if (n <= 1) return 0.0;
    double max_edges = g->directed ? (double)n * (n - 1) : (double)n * (n - 1) / 2.0;
    return (double)g->n_edges / max_edges;
}

/* ===================================================================
 * Graph Transpose (directed)
 * =================================================================== */

HalaGraph *hala_graph_transpose(const HalaGraph *g) {
    HalaGraph *gt = hala_graph_create(g->capacity, g->directed);
    for (int u = 0; u < g->n_nodes; u++) {
        hala_graph_add_node(gt, u);
        for (HalaEdge *e = g->adj[u]; e; e = e->next)
            hala_graph_add_edge(gt, e->to, u, e->weight);
    }
    return gt;
}

/* ===================================================================
 * Graph Generators
 * =================================================================== */

HalaGraph *hala_graph_gen_complete(int n) {
    HalaGraph *g = hala_graph_create(n, 0);
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            hala_graph_add_edge(g, i, j, 1.0);
    return g;
}

HalaGraph *hala_graph_gen_cycle(int n) {
    HalaGraph *g = hala_graph_create(n, 0);
    for (int i = 0; i < n; i++)
        hala_graph_add_edge(g, i, (i + 1) % n, 1.0);
    return g;
}

HalaGraph *hala_graph_gen_path(int n) {
    HalaGraph *g = hala_graph_create(n, 0);
    for (int i = 0; i < n - 1; i++)
        hala_graph_add_edge(g, i, i + 1, 1.0);
    return g;
}

HalaGraph *hala_graph_gen_star(int n) {
    HalaGraph *g = hala_graph_create(n, 0);
    for (int i = 1; i < n; i++)
        hala_graph_add_edge(g, 0, i, 1.0);
    return g;
}

HalaGraph *hala_graph_gen_grid(int rows, int cols) {
    int n = rows * cols;
    HalaGraph *g = hala_graph_create(n, 0);
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int u = r * cols + c;
            if (c + 1 < cols) hala_graph_add_edge(g, u, u + 1, 1.0);
            if (r + 1 < rows) hala_graph_add_edge(g, u, u + cols, 1.0);
        }
    }
    return g;
}

HalaGraph *hala_graph_gen_bipartite_complete(int m, int n) {
    HalaGraph *g = hala_graph_create(m + n, 0);
    for (int i = 0; i < m; i++)
        for (int j = 0; j < n; j++)
            hala_graph_add_edge(g, i, m + j, 1.0);
    return g;
}

HalaGraph *hala_graph_gen_tree(int n) {
    HalaGraph *g = hala_graph_create(n, 0);
    for (int i = 1; i < n; i++) {
        int parent = (i - 1) / 2; /* binary tree */
        hala_graph_add_edge(g, parent, i, 1.0);
    }
    return g;
}

/* ===================================================================
 * Adjacency Matrix Conversion
 * =================================================================== */

void hala_graph_to_adj_matrix(const HalaGraph *g, double *mat) {
    int n = g->n_nodes;
    for (int i = 0; i < n * n; i++) mat[i] = 0.0;
    for (int u = 0; u < n; u++)
        for (HalaEdge *e = g->adj[u]; e; e = e->next)
            mat[u * n + e->to] = e->weight;
}

HalaGraph *hala_graph_from_adj_matrix(const double *mat, int n, int directed) {
    HalaGraph *g = hala_graph_create(n, directed);
    for (int i = 0; i < n; i++) {
        for (int j = (directed ? 0 : i + 1); j < n; j++) {
            if (mat[i * n + j] != 0.0)
                hala_graph_add_edge(g, i, j, mat[i * n + j]);
        }
    }
    return g;
}

/* ===================================================================
 * Test Suite
 * =================================================================== */

static int test_pass = 0, test_fail = 0;

#define HALA_TEST(cond, name) do { \
    if (cond) { test_pass++; } \
    else { test_fail++; fprintf(stderr, "  FAIL: %s\n", name); } \
} while(0)

#define HALA_TEST_NEAR(a, b, eps, name) HALA_TEST(fabs((a)-(b)) < (eps), name)

static void test_basic_graph(void) {
    HalaGraph *g = hala_graph_create(10, 0);
    hala_graph_add_edge(g, 0, 1, 1.0);
    hala_graph_add_edge(g, 1, 2, 2.0);
    hala_graph_add_edge(g, 2, 3, 3.0);
    HALA_TEST(g->n_nodes == 4, "basic: n_nodes == 4");
    HALA_TEST(g->n_edges == 3, "basic: n_edges == 3");
    HALA_TEST(hala_graph_has_edge(g, 0, 1), "basic: has_edge(0,1)");
    HALA_TEST(hala_graph_has_edge(g, 1, 0), "basic: has_edge(1,0) undirected");
    HALA_TEST(!hala_graph_has_edge(g, 0, 3), "basic: !has_edge(0,3)");
    HALA_TEST_NEAR(hala_graph_edge_weight(g, 1, 2), 2.0, 1e-9, "basic: weight(1,2)");
    HALA_TEST(hala_graph_degree(g, 1) == 2, "basic: degree(1) == 2");

    hala_graph_remove_edge(g, 1, 2);
    HALA_TEST(!hala_graph_has_edge(g, 1, 2), "basic: removed edge");
    HALA_TEST(g->n_edges == 2, "basic: n_edges after remove");
    hala_graph_free(g);
}

static void test_bfs_dfs(void) {
    HalaGraph *g = hala_graph_create(10, 0);
    hala_graph_add_edge(g, 0, 1, 1.0);
    hala_graph_add_edge(g, 0, 2, 1.0);
    hala_graph_add_edge(g, 1, 3, 1.0);
    hala_graph_add_edge(g, 2, 3, 1.0);
    int n = g->n_nodes;
    double *dist = (double *)malloc(sizeof(double) * n);
    int *pred = (int *)malloc(sizeof(int) * n);

    hala_graph_bfs(g, 0, dist, pred);
    HALA_TEST_NEAR(dist[0], 0.0, 1e-9, "bfs: dist[0] == 0");
    HALA_TEST_NEAR(dist[1], 1.0, 1e-9, "bfs: dist[1] == 1");
    HALA_TEST_NEAR(dist[3], 2.0, 1e-9, "bfs: dist[3] == 2");

    int *order = (int *)malloc(sizeof(int) * n);
    int cnt = hala_graph_bfs_order(g, 0, order);
    HALA_TEST(cnt == 4, "bfs_order: visited all 4 nodes");
    HALA_TEST(order[0] == 0, "bfs_order: starts at 0");

    cnt = hala_graph_dfs_order(g, 0, order);
    HALA_TEST(cnt == 4, "dfs_order: visited all 4 nodes");
    HALA_TEST(order[0] == 0, "dfs_order: starts at 0");

    free(dist); free(pred); free(order);
    hala_graph_free(g);
}

static void test_dijkstra(void) {
    HalaGraph *g = hala_graph_create(10, 1);
    hala_graph_add_edge(g, 0, 1, 4.0);
    hala_graph_add_edge(g, 0, 2, 1.0);
    hala_graph_add_edge(g, 2, 1, 2.0);
    hala_graph_add_edge(g, 1, 3, 1.0);
    hala_graph_add_edge(g, 2, 3, 5.0);
    int n = g->n_nodes;
    double *dist = (double *)malloc(sizeof(double) * n);
    int *pred = (int *)malloc(sizeof(int) * n);

    hala_graph_dijkstra(g, 0, dist, pred);
    HALA_TEST_NEAR(dist[0], 0.0, 1e-9, "dijkstra: dist[0] == 0");
    HALA_TEST_NEAR(dist[1], 3.0, 1e-9, "dijkstra: dist[1] == 3 (via 2)");
    HALA_TEST_NEAR(dist[3], 4.0, 1e-9, "dijkstra: dist[3] == 4");

    int path[10];
    int plen = hala_graph_reconstruct_path(pred, 0, 3, path);
    HALA_TEST(plen == 3, "dijkstra: path len 0->3 == 3");
    HALA_TEST(path[0] == 0 && path[1] == 2 && path[2] == 1, "dijkstra: path 0->2->1");

    free(dist); free(pred);
    hala_graph_free(g);
}

static void test_bellman_ford(void) {
    HalaGraph *g = hala_graph_create(10, 1);
    hala_graph_add_edge(g, 0, 1, 1.0);
    hala_graph_add_edge(g, 1, 2, -3.0);
    hala_graph_add_edge(g, 0, 2, 4.0);
    int n = g->n_nodes;
    double *dist = (double *)malloc(sizeof(double) * n);
    int *pred = (int *)malloc(sizeof(int) * n);

    int ok = hala_graph_bellman_ford(g, 0, dist, pred);
    HALA_TEST(ok == 1, "bellman_ford: no negative cycle");
    HALA_TEST_NEAR(dist[2], -2.0, 1e-9, "bellman_ford: dist[2] == -2");

    free(dist); free(pred);
    hala_graph_free(g);
}

static void test_floyd_warshall(void) {
    HalaGraph *g = hala_graph_create(10, 1);
    hala_graph_add_edge(g, 0, 1, 3.0);
    hala_graph_add_edge(g, 0, 2, 8.0);
    hala_graph_add_edge(g, 1, 2, 2.0);
    int n = g->n_nodes;
    double *dist = (double *)malloc(sizeof(double) * n * n);
    int *next = (int *)malloc(sizeof(int) * n * n);

    hala_graph_floyd_warshall(g, dist, next);
    HALA_TEST_NEAR(dist[0*n+2], 5.0, 1e-9, "floyd: dist[0][2] == 5 (via 1)");
    HALA_TEST_NEAR(dist[0*n+0], 0.0, 1e-9, "floyd: dist[0][0] == 0");

    free(dist); free(next);
    hala_graph_free(g);
}

static void test_connected_components(void) {
    HalaGraph *g = hala_graph_create(10, 0);
    hala_graph_add_edge(g, 0, 1, 1.0);
    hala_graph_add_edge(g, 2, 3, 1.0);
    hala_graph_add_node(g, 4);
    int n = g->n_nodes;
    int *labels = (int *)malloc(sizeof(int) * n);
    int nc = hala_graph_connected_components(g, labels);
    HALA_TEST(nc == 3, "cc: 3 components");
    HALA_TEST(labels[0] == labels[1], "cc: 0 and 1 same component");
    HALA_TEST(labels[2] == labels[3], "cc: 2 and 3 same component");
    HALA_TEST(labels[0] != labels[2], "cc: different components");
    free(labels);
    hala_graph_free(g);
}

static void test_tarjan_scc(void) {
    HalaGraph *g = hala_graph_create(10, 1);
    hala_graph_add_edge(g, 0, 1, 1.0);
    hala_graph_add_edge(g, 1, 2, 1.0);
    hala_graph_add_edge(g, 2, 0, 1.0);
    hala_graph_add_edge(g, 2, 3, 1.0);
    int n = g->n_nodes;
    int *comp = (int *)malloc(sizeof(int) * n);
    int nscc = hala_graph_tarjan_scc(g, comp);
    HALA_TEST(nscc == 2, "tarjan: 2 SCCs");
    HALA_TEST(comp[0] == comp[1] && comp[1] == comp[2], "tarjan: 0,1,2 same SCC");
    HALA_TEST(comp[3] != comp[0], "tarjan: 3 different SCC");
    free(comp);
    hala_graph_free(g);
}

static void test_topological_sort(void) {
    HalaGraph *g = hala_graph_create(10, 1);
    hala_graph_add_edge(g, 0, 1, 1.0);
    hala_graph_add_edge(g, 0, 2, 1.0);
    hala_graph_add_edge(g, 1, 3, 1.0);
    hala_graph_add_edge(g, 2, 3, 1.0);
    int n = g->n_nodes;
    int *order = (int *)malloc(sizeof(int) * n);
    int cnt = hala_graph_topological_sort(g, order);
    HALA_TEST(cnt == 4, "topo: all nodes sorted");
    HALA_TEST(order[0] == 0, "topo: 0 first");
    HALA_TEST(order[3] == 3, "topo: 3 last");
    free(order);
    hala_graph_free(g);
}

static void test_kruskal_prim(void) {
    HalaGraph *g = hala_graph_create(10, 0);
    hala_graph_add_edge(g, 0, 1, 1.0);
    hala_graph_add_edge(g, 1, 2, 2.0);
    hala_graph_add_edge(g, 0, 2, 3.0);
    hala_graph_add_edge(g, 2, 3, 4.0);
    int n = g->n_nodes;
    int *mu = (int *)malloc(sizeof(int) * n);
    int *mv = (int *)malloc(sizeof(int) * n);
    int mc;
    double w = hala_graph_kruskal(g, mu, mv, &mc);
    HALA_TEST_NEAR(w, 7.0, 1e-9, "kruskal: MST weight == 7");
    HALA_TEST(mc == 3, "kruskal: 3 MST edges");

    int *parent = (int *)malloc(sizeof(int) * n);
    double pw = hala_graph_prim(g, parent);
    HALA_TEST_NEAR(pw, 7.0, 1e-9, "prim: MST weight == 7");

    free(mu); free(mv); free(parent);
    hala_graph_free(g);
}

static void test_max_flow(void) {
    HalaGraph *g = hala_graph_create(10, 1);
    hala_graph_add_edge(g, 0, 1, 10.0);
    hala_graph_add_edge(g, 0, 2, 10.0);
    hala_graph_add_edge(g, 1, 3, 4.0);
    hala_graph_add_edge(g, 1, 2, 2.0);
    hala_graph_add_edge(g, 2, 4, 8.0);
    hala_graph_add_edge(g, 3, 5, 10.0);
    hala_graph_add_edge(g, 4, 3, 6.0);
    hala_graph_add_edge(g, 4, 5, 10.0);

    double f1 = hala_graph_max_flow_dinic(g, 0, 5);
    HALA_TEST_NEAR(f1, 19.0, 1e-6, "dinic: max flow == 19");

    double f2 = hala_graph_max_flow_ek(g, 0, 5);
    HALA_TEST_NEAR(f2, 19.0, 1e-6, "ek: max flow == 19");

    hala_graph_free(g);
}

static void test_bipartite(void) {
    HalaGraph *g = hala_graph_create(10, 0);
    hala_graph_add_edge(g, 0, 2, 1.0);
    hala_graph_add_edge(g, 0, 3, 1.0);
    hala_graph_add_edge(g, 1, 2, 1.0);
    hala_graph_add_edge(g, 1, 3, 1.0);
    int n = g->n_nodes;
    int *color = (int *)malloc(sizeof(int) * n);
    HALA_TEST(hala_graph_is_bipartite(g, color), "bipartite: K2,2 is bipartite");
    free(color);
    hala_graph_free(g);

    /* Triangle is not bipartite */
    g = hala_graph_create(10, 0);
    hala_graph_add_edge(g, 0, 1, 1.0);
    hala_graph_add_edge(g, 1, 2, 1.0);
    hala_graph_add_edge(g, 2, 0, 1.0);
    color = (int *)malloc(sizeof(int) * 3);
    HALA_TEST(!hala_graph_is_bipartite(g, color), "bipartite: triangle not bipartite");
    free(color);
    hala_graph_free(g);
}

static void test_cycle_detection(void) {
    HalaGraph *g = hala_graph_create(10, 1);
    hala_graph_add_edge(g, 0, 1, 1.0);
    hala_graph_add_edge(g, 1, 2, 1.0);
    HALA_TEST(!hala_graph_has_cycle(g), "cycle: DAG has no cycle");
    hala_graph_add_edge(g, 2, 0, 1.0);
    HALA_TEST(hala_graph_has_cycle(g), "cycle: cycle detected");
    hala_graph_free(g);
}

static void test_bridges_aps(void) {
    /* Path graph: every edge is a bridge */
    HalaGraph *g = hala_graph_gen_path(4);
    int bu[10], bv[10];
    int nb = hala_graph_find_bridges(g, bu, bv);
    HALA_TEST(nb == 3, "bridges: path(4) has 3 bridges");

    int *is_ap = (int *)calloc(4, sizeof(int));
    int nap = hala_graph_articulation_points(g, is_ap);
    HALA_TEST(nap == 2, "ap: path(4) has 2 articulation points");
    HALA_TEST(is_ap[1] && is_ap[2], "ap: nodes 1,2 are APs");
    free(is_ap);
    hala_graph_free(g);
}

static void test_coloring(void) {
    HalaGraph *g = hala_graph_gen_complete(4);
    int n = g->n_nodes;
    int *colors = (int *)malloc(sizeof(int) * n);

    int nc1 = hala_graph_greedy_coloring(g, colors);
    HALA_TEST(nc1 == 4, "greedy_color: K4 needs 4 colors");

    int nc2 = hala_graph_dsatur_coloring(g, colors);
    HALA_TEST(nc2 == 4, "dsatur: K4 needs 4 colors");

    free(colors);
    hala_graph_free(g);
}

static void test_pagerank(void) {
    HalaGraph *g = hala_graph_create(10, 1);
    hala_graph_add_edge(g, 0, 1, 1.0);
    hala_graph_add_edge(g, 1, 2, 1.0);
    hala_graph_add_edge(g, 2, 0, 1.0);
    int n = g->n_nodes;
    double *rank = (double *)malloc(sizeof(double) * n);
    hala_graph_pagerank(g, 0.85, 100, 1e-10, rank);
    /* Symmetric cycle: all ranks should be equal */
    HALA_TEST_NEAR(rank[0], rank[1], 1e-6, "pagerank: symmetric cycle equal ranks");
    HALA_TEST_NEAR(rank[1], rank[2], 1e-6, "pagerank: symmetric cycle equal ranks 2");
    HALA_TEST_NEAR(rank[0], 1.0/3.0, 1e-6, "pagerank: rank ~= 1/3");
    free(rank);
    hala_graph_free(g);
}

static void test_generators(void) {
    HalaGraph *g;

    g = hala_graph_gen_complete(5);
    HALA_TEST(g->n_nodes == 5, "gen: complete(5) nodes");
    HALA_TEST(g->n_edges == 10, "gen: complete(5) edges");
    hala_graph_free(g);

    g = hala_graph_gen_cycle(6);
    HALA_TEST(g->n_nodes == 6, "gen: cycle(6) nodes");
    HALA_TEST(g->n_edges == 6, "gen: cycle(6) edges");
    hala_graph_free(g);

    g = hala_graph_gen_star(5);
    HALA_TEST(g->n_nodes == 5, "gen: star(5) nodes");
    HALA_TEST(g->n_edges == 4, "gen: star(5) edges");
    hala_graph_free(g);

    g = hala_graph_gen_grid(3, 3);
    HALA_TEST(g->n_nodes == 9, "gen: grid(3,3) nodes");
    HALA_TEST(g->n_edges == 12, "gen: grid(3,3) edges");
    hala_graph_free(g);

    g = hala_graph_gen_tree(7);
    HALA_TEST(g->n_nodes == 7, "gen: tree(7) nodes");
    HALA_TEST(g->n_edges == 6, "gen: tree(7) edges");
    hala_graph_free(g);
}

static void test_metrics(void) {
    HalaGraph *g = hala_graph_gen_path(5);
    HALA_TEST(hala_graph_diameter(g) == 4, "metrics: path(5) diameter == 4");
    HALA_TEST(hala_graph_radius(g) == 2, "metrics: path(5) radius == 2");
    HALA_TEST(hala_graph_eccentricity(g, 0) == 4, "metrics: ecc(0) == 4");
    HALA_TEST(hala_graph_eccentricity(g, 2) == 2, "metrics: ecc(2) == 2");

    double d = hala_graph_density(g);
    HALA_TEST_NEAR(d, 4.0 / 10.0, 1e-9, "metrics: density path(5)");
    hala_graph_free(g);
}

static void test_adj_matrix(void) {
    HalaGraph *g = hala_graph_create(10, 1);
    hala_graph_add_edge(g, 0, 1, 5.0);
    hala_graph_add_edge(g, 1, 2, 3.0);
    int n = g->n_nodes;
    double *mat = (double *)calloc(n * n, sizeof(double));
    hala_graph_to_adj_matrix(g, mat);
    HALA_TEST_NEAR(mat[0*n+1], 5.0, 1e-9, "adj_matrix: mat[0][1] == 5");
    HALA_TEST_NEAR(mat[1*n+2], 3.0, 1e-9, "adj_matrix: mat[1][2] == 3");
    HALA_TEST_NEAR(mat[1*n+0], 0.0, 1e-9, "adj_matrix: mat[1][0] == 0 (directed)");

    HalaGraph *g2 = hala_graph_from_adj_matrix(mat, n, 1);
    HALA_TEST(hala_graph_has_edge(g2, 0, 1), "from_matrix: has edge 0->1");
    HALA_TEST(!hala_graph_has_edge(g2, 1, 0), "from_matrix: no edge 1->0");

    free(mat);
    hala_graph_free(g);
    hala_graph_free(g2);
}

static void test_transpose(void) {
    HalaGraph *g = hala_graph_create(10, 1);
    hala_graph_add_edge(g, 0, 1, 2.0);
    hala_graph_add_edge(g, 1, 2, 3.0);
    HalaGraph *gt = hala_graph_transpose(g);
    HALA_TEST(hala_graph_has_edge(gt, 1, 0), "transpose: reversed 0->1");
    HALA_TEST(hala_graph_has_edge(gt, 2, 1), "transpose: reversed 1->2");
    HALA_TEST(!hala_graph_has_edge(gt, 0, 1), "transpose: no forward edge");
    hala_graph_free(g);
    hala_graph_free(gt);
}

void hala_graph_run_tests(void) {
    test_pass = 0; test_fail = 0;
    fprintf(stderr, "[hala_graph] Running tests...\n");

    test_basic_graph();
    test_bfs_dfs();
    test_dijkstra();
    test_bellman_ford();
    test_floyd_warshall();
    test_connected_components();
    test_tarjan_scc();
    test_topological_sort();
    test_kruskal_prim();
    test_max_flow();
    test_bipartite();
    test_cycle_detection();
    test_bridges_aps();
    test_coloring();
    test_pagerank();
    test_generators();
    test_metrics();
    test_adj_matrix();
    test_transpose();

    fprintf(stderr, "[hala_graph] Tests: %d passed, %d failed, %d total\n",
            test_pass, test_fail, test_pass + test_fail);
}
