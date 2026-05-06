/**
 * HaLa Graph Computing and Network Analysis Module
 * 图计算与网络分析模块主头文件
 *
 * 目标：百万节点级别大规模图算法与网络分析
 * 实现：C11/C++/Rust混合实现，支持并行计算
 */

#ifndef HALA_GRAPH_H
#define HALA_GRAPH_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========== 图数据结构类型 ========== */

typedef enum {
    HALA_GRAPH_UNDIRECTED = 0,
    HALA_GRAPH_DIRECTED = 1
} hala_graph_type_t;

typedef enum {
    HALA_GRAPH_UNWEIGHTED = 0,
    HALA_GRAPH_WEIGHTED = 1
} hala_graph_weight_t;

typedef enum {
    HALA_GRAPH_STATIC = 0,
    HALA_GRAPH_DYNAMIC = 1,
    HALA_GRAPH_TEMPORAL = 2
} hala_graph_temporal_t;

typedef uint64_t hala_vertex_id_t;
typedef uint64_t hala_edge_id_t;

/* ========== 图存储格式 ========== */

/* 邻接表表示 */
typedef struct {
    hala_vertex_id_t* neighbors;
    double* weights;
    size_t degree;
    size_t capacity;
} hala_adjacency_list_t;

/* CSR (Compressed Sparse Row) 压缩存储 */
typedef struct {
    hala_vertex_id_t* col_indices;    /* 列索引 */
    size_t* row_ptr;                   /* 行指针 */
    double* values;                    /* 边权重 */
    size_t num_vertices;
    size_t num_edges;
} hala_graph_csr_t;

/* CSC (Compressed Sparse Column) 压缩存储 */
typedef struct {
    hala_vertex_id_t* row_indices;    /* 行索引 */
    size_t* col_ptr;                   /* 列指针 */
    double* values;                    /* 边权重 */
    size_t num_vertices;
    size_t num_edges;
} hala_graph_csc_t;

/* 边表表示 */
typedef struct {
    hala_vertex_id_t src;
    hala_vertex_id_t dst;
    double weight;
    int64_t timestamp;  /* 用于时序图 */
} hala_edge_t;

typedef struct {
    hala_edge_t* edges;
    size_t num_edges;
    size_t capacity;
    size_t num_vertices;
} hala_edge_list_t;

/* 统一图对象 */
typedef struct {
    hala_graph_type_t type;
    hala_graph_weight_t weight_type;
    hala_graph_temporal_t temporal_type;

    void* storage;  /* 指向具体存储结构 */
    int storage_format;  /* 0=邻接表, 1=CSR, 2=CSC, 3=边表 */

    size_t num_vertices;
    size_t num_edges;

    void* metadata;  /* 扩展元数据 */
} hala_graph_t;

/* ========== 图构建与管理 ========== */

hala_graph_t* hala_graph_create(size_t num_vertices, hala_graph_type_t type);
void hala_graph_destroy(hala_graph_t* graph);

int hala_graph_add_edge(hala_graph_t* graph, hala_vertex_id_t src,
                        hala_vertex_id_t dst, double weight);
int hala_graph_remove_edge(hala_graph_t* graph, hala_vertex_id_t src,
                           hala_vertex_id_t dst);

/* 格式转换 */
int hala_graph_to_csr(hala_graph_t* graph, hala_graph_csr_t** csr);
int hala_graph_to_csc(hala_graph_t* graph, hala_graph_csc_t** csc);
int hala_graph_from_edge_list(hala_edge_list_t* edges, hala_graph_t** graph);

/* ========== 基础图遍历 ========== */

typedef void (*hala_vertex_visitor_t)(hala_vertex_id_t vertex, void* user_data);

int hala_graph_bfs(hala_graph_t* graph, hala_vertex_id_t start,
                   hala_vertex_visitor_t visitor, void* user_data);
int hala_graph_dfs(hala_graph_t* graph, hala_vertex_id_t start,
                   hala_vertex_visitor_t visitor, void* user_data);

/* ========== 最短路径算法 ========== */

typedef struct {
    double* distances;
    hala_vertex_id_t* predecessors;
    size_t num_vertices;
} hala_shortest_path_result_t;

int hala_graph_dijkstra(hala_graph_t* graph, hala_vertex_id_t source,
                        hala_shortest_path_result_t** result);

int hala_graph_bellman_ford(hala_graph_t* graph, hala_vertex_id_t source,
                            hala_shortest_path_result_t** result);

int hala_graph_floyd_warshall(hala_graph_t* graph, double** dist_matrix);

int hala_graph_astar(hala_graph_t* graph, hala_vertex_id_t source,
                     hala_vertex_id_t target, double (*heuristic)(hala_vertex_id_t),
                     hala_shortest_path_result_t** result);

void hala_shortest_path_result_destroy(hala_shortest_path_result_t* result);

/* ========== 最小生成树 ========== */

typedef struct {
    hala_edge_t* edges;
    size_t num_edges;
    double total_weight;
} hala_mst_result_t;

int hala_graph_kruskal(hala_graph_t* graph, hala_mst_result_t** result);
int hala_graph_prim(hala_graph_t* graph, hala_mst_result_t** result);

void hala_mst_result_destroy(hala_mst_result_t* result);

/* ========== 最大流/最小割 ========== */

typedef struct {
    double max_flow;
    int* cut_vertices;  /* 最小割顶点集 */
    size_t cut_size;
} hala_flow_result_t;

int hala_graph_max_flow_ford_fulkerson(hala_graph_t* graph,
                                       hala_vertex_id_t source,
                                       hala_vertex_id_t sink,
                                       hala_flow_result_t** result);

int hala_graph_max_flow_dinic(hala_graph_t* graph,
                              hala_vertex_id_t source,
                              hala_vertex_id_t sink,
                              hala_flow_result_t** result);

void hala_flow_result_destroy(hala_flow_result_t* result);

/* ========== 拓扑排序 ========== */

int hala_graph_topological_sort(hala_graph_t* graph,
                                hala_vertex_id_t** sorted_vertices,
                                size_t* num_vertices);

/* ========== 连通性分析 ========== */

typedef struct {
    int* component_ids;  /* 每个顶点的连通分量ID */
    size_t num_components;
    size_t* component_sizes;
} hala_connectivity_result_t;

int hala_graph_connected_components(hala_graph_t* graph,
                                   hala_connectivity_result_t** result);

int hala_graph_strongly_connected_components(hala_graph_t* graph,
                                            hala_connectivity_result_t** result);

bool hala_graph_is_connected(hala_graph_t* graph);

void hala_connectivity_result_destroy(hala_connectivity_result_t* result);

/* ========== 中心性度量 ========== */

typedef struct {
    double* scores;
    size_t num_vertices;
} hala_centrality_result_t;

int hala_graph_pagerank(hala_graph_t* graph, double damping, int max_iter,
                       double tolerance, hala_centrality_result_t** result);

int hala_graph_betweenness_centrality(hala_graph_t* graph,
                                     hala_centrality_result_t** result);

int hala_graph_closeness_centrality(hala_graph_t* graph,
                                   hala_centrality_result_t** result);

int hala_graph_degree_centrality(hala_graph_t* graph,
                                 hala_centrality_result_t** result);

void hala_centrality_result_destroy(hala_centrality_result_t* result);

/* ========== 社区发现 ========== */

typedef struct {
    int* community_ids;
    size_t num_communities;
    double modularity;
} hala_community_result_t;

int hala_graph_louvain(hala_graph_t* graph, hala_community_result_t** result);

int hala_graph_label_propagation(hala_graph_t* graph, int max_iter,
                                 hala_community_result_t** result);

int hala_graph_modularity_optimization(hala_graph_t* graph,
                                      hala_community_result_t** result);

void hala_community_result_destroy(hala_community_result_t* result);

/* ========== 图着色与匹配 ========== */

typedef struct {
    int* colors;
    size_t num_colors;
} hala_coloring_result_t;

int hala_graph_greedy_coloring(hala_graph_t* graph,
                               hala_coloring_result_t** result);

void hala_coloring_result_destroy(hala_coloring_result_t* result);

typedef struct {
    hala_edge_t* matched_edges;
    size_t num_matched;
} hala_matching_result_t;

int hala_graph_maximum_matching(hala_graph_t* graph,
                               hala_matching_result_t** result);

void hala_matching_result_destroy(hala_matching_result_t* result);

/* ========== 图同构与子图匹配 ========== */

bool hala_graph_is_isomorphic(hala_graph_t* g1, hala_graph_t* g2);

typedef struct {
    hala_vertex_id_t* pattern_vertices;
    hala_vertex_id_t* graph_vertices;
    size_t match_size;
} hala_subgraph_match_t;

int hala_graph_subgraph_isomorphism(hala_graph_t* graph, hala_graph_t* pattern,
                                   hala_subgraph_match_t*** matches,
                                   size_t* num_matches);

void hala_subgraph_match_destroy(hala_subgraph_match_t* match);

/* ========== 图嵌入 ========== */

typedef struct {
    double** embeddings;  /* [num_vertices][embedding_dim] */
    size_t num_vertices;
    size_t embedding_dim;
} hala_embedding_result_t;

int hala_graph_node2vec(hala_graph_t* graph, size_t embedding_dim,
                       size_t walk_length, size_t num_walks,
                       double p, double q,
                       hala_embedding_result_t** result);

int hala_graph_deepwalk(hala_graph_t* graph, size_t embedding_dim,
                       size_t walk_length, size_t num_walks,
                       hala_embedding_result_t** result);

void hala_embedding_result_destroy(hala_embedding_result_t* result);

/* ========== 网络分析指标 ========== */

typedef struct {
    double global_clustering;
    double* local_clustering;
    double average_path_length;
    double diameter;
    double* degree_distribution;
    size_t max_degree;
} hala_network_metrics_t;

int hala_graph_compute_metrics(hala_graph_t* graph,
                               hala_network_metrics_t** metrics);

double hala_graph_clustering_coefficient(hala_graph_t* graph,
                                         hala_vertex_id_t vertex);

int hala_graph_degree_distribution(hala_graph_t* graph,
                                   size_t** degrees, size_t** counts,
                                   size_t* num_bins);

void hala_network_metrics_destroy(hala_network_metrics_t* metrics);

/* ========== 动态图与时序图 ========== */

typedef struct hala_dynamic_graph hala_dynamic_graph_t;

hala_dynamic_graph_t* hala_dynamic_graph_create(size_t initial_vertices);
void hala_dynamic_graph_destroy(hala_dynamic_graph_t* graph);

int hala_dynamic_graph_add_edge_at_time(hala_dynamic_graph_t* graph,
                                       hala_vertex_id_t src,
                                       hala_vertex_id_t dst,
                                       double weight,
                                       int64_t timestamp);

int hala_dynamic_graph_snapshot(hala_dynamic_graph_t* graph,
                               int64_t timestamp,
                               hala_graph_t** snapshot);

/* ========== 并行计算支持 ========== */

typedef struct {
    int num_threads;
    bool use_gpu;
    int gpu_device_id;
} hala_graph_parallel_config_t;

void hala_graph_set_parallel_config(hala_graph_parallel_config_t* config);
hala_graph_parallel_config_t* hala_graph_get_parallel_config(void);

/* ========== I/O 与格式支持 ========== */

int hala_graph_load_edge_list(const char* filename, hala_graph_t** graph);
int hala_graph_save_edge_list(hala_graph_t* graph, const char* filename);

int hala_graph_load_adjacency_matrix(const char* filename, hala_graph_t** graph);
int hala_graph_save_adjacency_matrix(hala_graph_t* graph, const char* filename);

int hala_graph_load_graphml(const char* filename, hala_graph_t** graph);
int hala_graph_save_graphml(hala_graph_t* graph, const char* filename);

/* ========== 错误处理 ========== */

const char* hala_graph_get_error_string(int error_code);

#define HALA_GRAPH_SUCCESS           0
#define HALA_GRAPH_ERROR_INVALID     -1
#define HALA_GRAPH_ERROR_MEMORY      -2
#define HALA_GRAPH_ERROR_NOT_FOUND   -3
#define HALA_GRAPH_ERROR_IO          -4
#define HALA_GRAPH_ERROR_FORMAT      -5
#define HALA_GRAPH_ERROR_CONVERGENCE -6

#ifdef __cplusplus
}
#endif

#endif /* HALA_GRAPH_H */
