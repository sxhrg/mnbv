/**
 * hala_graph.h -- Graph algorithms C API
 *
 * Adjacency-list graph representation with BFS, DFS, Dijkstra,
 * Bellman-Ford, Floyd-Warshall, A*, Kruskal/Prim MST, topological sort,
 * connected components, SCC (Tarjan), max flow (Edmonds-Karp/Dinic),
 * bipartite check, cycle detection, graph generators.
 *
 * Pure C11, no external dependencies.
 * Copyright (c) HaLa Project
 */

#ifndef HALA_GRAPH_H
#define HALA_GRAPH_H

#include "hala_graph_freeze.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Graph Data Structure                                               */
/* ================================================================== */

typedef struct {
    int to;
    double weight;
} HalaEdge;

typedef struct {
    int n_nodes;
    int n_edges;
    int directed;
    int capacity;       /* allocated edge capacity */
    int *adj_offset;    /* CSR: offset[i] .. offset[i+1] are edges of node i */
    int *adj_count;     /* number of edges per node (build phase) */
    HalaEdge *edges;    /* edge array */
} HalaGraph;

/* Create/destroy */
int  hala_graph_create(HalaGraph *g, int n_nodes, int max_edges, int directed);
void hala_graph_free(HalaGraph *g);
void hala_graph_add_edge(HalaGraph *g, int from, int to, double weight);
void hala_graph_finalize(HalaGraph *g); /* Build CSR from added edges */

/* ================================================================== */
/*  Traversal                                                          */
/* ================================================================== */

void hala_graph_bfs(const HalaGraph *g, int source, int *dist, int *parent);
void hala_graph_dfs(const HalaGraph *g, int source, int *order, int *n_visited,
                     int *parent);

/* ================================================================== */
/*  Shortest Paths                                                     */
/* ================================================================== */

void hala_graph_dijkstra(const HalaGraph *g, int source,
                          double *dist, int *parent);
int  hala_graph_bellman_ford(const HalaGraph *g, int source,
                              double *dist, int *parent);
void hala_graph_floyd_warshall(const HalaGraph *g, double *dist, int *next);

/* A* (requires heuristic function) */
typedef double (*HalaHeuristicFn)(int node, int target, void *ctx);
double hala_graph_astar(const HalaGraph *g, int source, int target,
                         HalaHeuristicFn heuristic, void *ctx,
                         int *path, int *path_len);

/* ================================================================== */
/*  Minimum Spanning Tree                                              */
/* ================================================================== */

typedef struct { int u, v; double w; } HalaMSTEdge;

double hala_graph_kruskal(const HalaGraph *g, HalaMSTEdge *mst, int *n_mst);
double hala_graph_prim(const HalaGraph *g, HalaMSTEdge *mst, int *n_mst);

/* ================================================================== */
/*  Connectivity                                                       */
/* ================================================================== */

int  hala_graph_is_connected(const HalaGraph *g);
void hala_graph_connected_components(const HalaGraph *g, int *comp, int *n_comp);
void hala_graph_scc_tarjan(const HalaGraph *g, int *comp, int *n_comp);

/* ================================================================== */
/*  Topological Sort & DAG                                             */
/* ================================================================== */

int  hala_graph_is_dag(const HalaGraph *g);
int  hala_graph_topological_sort(const HalaGraph *g, int *order);

/* ================================================================== */
/*  Max Flow                                                           */
/* ================================================================== */

double hala_graph_max_flow_ek(const HalaGraph *g, int source, int sink);
double hala_graph_max_flow_dinic(const HalaGraph *g, int source, int sink);

/* ================================================================== */
/*  Bipartite & Cycle                                                  */
/* ================================================================== */

int  hala_graph_is_bipartite(const HalaGraph *g, int *color);
int  hala_graph_has_cycle(const HalaGraph *g);

/* ================================================================== */
/*  Graph Metrics                                                      */
/* ================================================================== */

void hala_graph_degree(const HalaGraph *g, int *in_deg, int *out_deg);
double hala_graph_density(const HalaGraph *g);
void hala_graph_betweenness(const HalaGraph *g, double *centrality);
void hala_graph_pagerank(const HalaGraph *g, double *rank, double damping,
                          int max_iter, double tol);

/* ================================================================== */
/*  Graph Generators                                                   */
/* ================================================================== */

void hala_graph_complete(HalaGraph *g, int n);
void hala_graph_cycle(HalaGraph *g, int n);
void hala_graph_path(HalaGraph *g, int n);
void hala_graph_star(HalaGraph *g, int n);
void hala_graph_grid(HalaGraph *g, int rows, int cols);
void hala_graph_random_erdos(HalaGraph *g, int n, double p, uint64_t seed);

/* ================================================================== */
/*  Self-test                                                          */
/* ================================================================== */

void hala_graph_run_tests(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_GRAPH_H */
