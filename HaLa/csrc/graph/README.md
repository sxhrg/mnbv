# HaLa Graph Computing Module

图计算与网络分析模块

## 目录结构

```
graph/
├── hala_graph.h              # 主头文件
├── core/                     # 核心数据结构
│   ├── graph_storage.c       # 图存储（邻接表、CSR/CSC）
│   └── dynamic_graph.c       # 动态图与时序图
├── algorithms/               # 图算法
│   ├── traversal.c          # BFS/DFS遍历
│   ├── shortest_path.c      # 最短路径（Dijkstra、Bellman-Ford、Floyd-Warshall、A*）
│   ├── centrality.c         # 中心性度量（PageRank、Betweenness、Closeness、Degree）
│   ├── community.c          # 社区发现（Louvain、Label Propagation）
│   └── connectivity.c       # 连通性分析
├── network/                  # 网络分析
│   └── metrics.c            # 网络指标（聚类系数、度分布）
├── storage/                  # 存储与I/O
│   └── io.c                 # 文件格式支持（边表、邻接矩阵、GraphML）
└── parallel/                 # 并行计算
    └── parallel_config.c    # 并行配置
```

## 功能特性

### 图数据结构
- 邻接表表示
- CSR/CSC压缩存储
- 边表表示
- 有向图/无向图
- 加权图/无权图
- 动态图与时序图

### 基础图算法
- **图遍历**: BFS、DFS
- **最短路径**: Dijkstra、Bellman-Ford、Floyd-Warshall、A*
- **最小生成树**: Kruskal、Prim（待实现）
- **最大流/最小割**: Ford-Fulkerson、Dinic（待实现）
- **拓扑排序**（待实现）

### 高级图算法
- **中心性度量**:
  - PageRank
  - Betweenness Centrality (Brandes算法)
  - Closeness Centrality
  - Degree Centrality

- **社区发现**:
  - Louvain算法
  - Label Propagation
  - 模块度优化

- **连通性分析**:
  - 连通分量（DFS）
  - 强连通分量（Tarjan算法）

- **图着色与匹配**（待实现）
- **图同构与子图匹配**（待实现）
- **图嵌入**: Node2Vec、DeepWalk（待实现）

### 网络分析
- 聚类系数（局部与全局）
- 度分布
- 平均路径长度
- 网络直径
- 综合网络指标

### I/O与格式支持
- 边表格式（文本）
- 邻接矩阵格式
- GraphML格式（基础支持）

### 并行计算支持
- 多线程配置
- GPU加速接口（待实现）

## 使用示例

### 创建图并添加边

```c
#include "hala_graph.h"

// 创建有向图
hala_graph_t* graph = hala_graph_create(5, HALA_GRAPH_DIRECTED);

// 添加边
hala_graph_add_edge(graph, 0, 1, 1.0);
hala_graph_add_edge(graph, 1, 2, 2.0);
hala_graph_add_edge(graph, 2, 3, 1.5);

// 销毁图
hala_graph_destroy(graph);
```

### 最短路径计算

```c
// Dijkstra算法
hala_shortest_path_result_t* result;
hala_graph_dijkstra(graph, 0, &result);

// 访问结果
for (size_t i = 0; i < result->num_vertices; i++) {
    printf("Distance to %zu: %f\n", i, result->distances[i]);
}

hala_shortest_path_result_destroy(result);
```

### PageRank计算

```c
hala_centrality_result_t* pr_result;
hala_graph_pagerank(graph, 0.85, 100, 1e-6, &pr_result);

for (size_t i = 0; i < pr_result->num_vertices; i++) {
    printf("PageRank[%zu] = %f\n", i, pr_result->scores[i]);
}

hala_centrality_result_destroy(pr_result);
```

### 社区发现

```c
hala_community_result_t* comm_result;
hala_graph_louvain(graph, &comm_result);

printf("Found %zu communities\n", comm_result->num_communities);
printf("Modularity: %f\n", comm_result->modularity);

hala_community_result_destroy(comm_result);
```

### 网络分析

```c
hala_network_metrics_t* metrics;
hala_graph_compute_metrics(graph, &metrics);

printf("Global clustering: %f\n", metrics->global_clustering);
printf("Average path length: %f\n", metrics->average_path_length);
printf("Diameter: %f\n", metrics->diameter);

hala_network_metrics_destroy(metrics);
```

### 动态图

```c
hala_dynamic_graph_t* dyn_graph = hala_dynamic_graph_create(10);

// 添加带时间戳的边
hala_dynamic_graph_add_edge_at_time(dyn_graph, 0, 1, 1.0, 100);
hala_dynamic_graph_add_edge_at_time(dyn_graph, 1, 2, 1.0, 200);

// 获取时间戳快照
hala_graph_t* snapshot;
hala_dynamic_graph_snapshot(dyn_graph, 150, &snapshot);

hala_graph_destroy(snapshot);
hala_dynamic_graph_destroy(dyn_graph);
```

## 性能特性

- 支持百万节点级别的大规模图
- CSR/CSC压缩存储减少内存占用
- 优化的算法实现（如Brandes算法用于Betweenness Centrality）
- 并行计算支持（配置接口已就绪）

## 待实现功能

1. **最小生成树**: Kruskal、Prim算法
2. **最大流/最小割**: Ford-Fulkerson、Dinic算法
3. **拓扑排序**
4. **图着色**: 贪心着色算法
5. **图匹配**: 最大匹配算法
6. **图同构**: VF2算法
7. **子图匹配**: 子图同构算法
8. **图嵌入**: Node2Vec、DeepWalk
9. **并行算法**: OpenMP/CUDA实现
10. **高级I/O**: 完整的GraphML解析、Parquet支持

## 集成说明

本模块设计为与HaLa其他模块集成：

- **稀疏矩阵模块**: CSR/CSC格式可与稀疏矩阵运算集成
- **线性代数模块**: PageRank等算法可利用矩阵运算加速
- **优化模块**: 图优化问题可调用优化求解器
- **并行模块**: 统一的并行配置和任务调度

## 错误处理

所有函数返回整数错误码：
- `HALA_GRAPH_SUCCESS (0)`: 成功
- `HALA_GRAPH_ERROR_INVALID (-1)`: 无效参数
- `HALA_GRAPH_ERROR_MEMORY (-2)`: 内存分配失败
- `HALA_GRAPH_ERROR_NOT_FOUND (-3)`: 元素未找到
- `HALA_GRAPH_ERROR_IO (-4)`: I/O错误
- `HALA_GRAPH_ERROR_FORMAT (-5)`: 格式错误
- `HALA_GRAPH_ERROR_CONVERGENCE (-6)`: 算法未收敛

使用 `hala_graph_get_error_string()` 获取错误描述。

## 编译说明

将所有 `.c` 文件编译并链接到HaLa主库。需要C11标准支持。

```bash
gcc -std=c11 -O3 -march=native -c graph/**/*.c
```

## 参考文献

- NetworkX: https://networkx.org/
- igraph: https://igraph.org/
- GraphBLAS: http://graphblas.org/
- Neo4j Graph Data Science: https://neo4j.com/product/graph-data-science/
