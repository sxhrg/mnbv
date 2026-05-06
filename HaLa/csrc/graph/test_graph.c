/**
 * HaLa图计算模块测试程序
 */

#include "../hala_graph.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

void test_graph_creation() {
    printf("Testing graph creation...\n");

    hala_graph_t* graph = hala_graph_create(5, HALA_GRAPH_DIRECTED);
    assert(graph != NULL);
    assert(graph->num_vertices == 5);
    assert(graph->num_edges == 0);

    hala_graph_destroy(graph);
    printf("  PASSED\n");
}

void test_add_edges() {
    printf("Testing edge addition...\n");

    hala_graph_t* graph = hala_graph_create(5, HALA_GRAPH_DIRECTED);

    int ret = hala_graph_add_edge(graph, 0, 1, 1.0);
    assert(ret == HALA_GRAPH_SUCCESS);
    assert(graph->num_edges == 1);

    ret = hala_graph_add_edge(graph, 1, 2, 2.0);
    assert(ret == HALA_GRAPH_SUCCESS);
    assert(graph->num_edges == 2);

    ret = hala_graph_add_edge(graph, 2, 3, 1.5);
    assert(ret == HALA_GRAPH_SUCCESS);

    hala_graph_destroy(graph);
    printf("  PASSED\n");
}

void test_bfs() {
    printf("Testing BFS traversal...\n");

    hala_graph_t* graph = hala_graph_create(5, HALA_GRAPH_DIRECTED);
    hala_graph_add_edge(graph, 0, 1, 1.0);
    hala_graph_add_edge(graph, 0, 2, 1.0);
    hala_graph_add_edge(graph, 1, 3, 1.0);
    hala_graph_add_edge(graph, 2, 4, 1.0);

    int visited_count = 0;
    void visitor(hala_vertex_id_t v, void* data) {
        (*(int*)data)++;
    }

    int ret = hala_graph_bfs(graph, 0, visitor, &visited_count);
    assert(ret == HALA_GRAPH_SUCCESS);
    assert(visited_count == 5);

    hala_graph_destroy(graph);
    printf("  PASSED\n");
}

void test_dijkstra() {
    printf("Testing Dijkstra shortest path...\n");

    hala_graph_t* graph = hala_graph_create(5, HALA_GRAPH_DIRECTED);
    hala_graph_add_edge(graph, 0, 1, 1.0);
    hala_graph_add_edge(graph, 0, 2, 4.0);
    hala_graph_add_edge(graph, 1, 2, 2.0);
    hala_graph_add_edge(graph, 1, 3, 5.0);
    hala_graph_add_edge(graph, 2, 3, 1.0);

    hala_shortest_path_result_t* result;
    int ret = hala_graph_dijkstra(graph, 0, &result);
    assert(ret == HALA_GRAPH_SUCCESS);
    assert(result != NULL);

    // 检查距离
    assert(result->distances[0] == 0.0);
    assert(result->distances[1] == 1.0);
    assert(result->distances[2] == 3.0);
    assert(result->distances[3] == 4.0);

    hala_shortest_path_result_destroy(result);
    hala_graph_destroy(graph);
    printf("  PASSED\n");
}

void test_pagerank() {
    printf("Testing PageRank...\n");

    hala_graph_t* graph = hala_graph_create(4, HALA_GRAPH_DIRECTED);
    hala_graph_add_edge(graph, 0, 1, 1.0);
    hala_graph_add_edge(graph, 1, 2, 1.0);
    hala_graph_add_edge(graph, 2, 0, 1.0);
    hala_graph_add_edge(graph, 1, 3, 1.0);

    hala_centrality_result_t* result;
    int ret = hala_graph_pagerank(graph, 0.85, 100, 1e-6, &result);
    assert(ret == HALA_GRAPH_SUCCESS);
    assert(result != NULL);

    // 检查分数总和约为1
    double sum = 0.0;
    for (size_t i = 0; i < result->num_vertices; i++) {
        sum += result->scores[i];
        printf("  PageRank[%zu] = %f\n", i, result->scores[i]);
    }
    assert(sum > 0.99 && sum < 1.01);

    hala_centrality_result_destroy(result);
    hala_graph_destroy(graph);
    printf("  PASSED\n");
}

void test_connected_components() {
    printf("Testing connected components...\n");

    hala_graph_t* graph = hala_graph_create(6, HALA_GRAPH_UNDIRECTED);
    hala_graph_add_edge(graph, 0, 1, 1.0);
    hala_graph_add_edge(graph, 1, 2, 1.0);
    hala_graph_add_edge(graph, 3, 4, 1.0);
    // 节点5孤立

    hala_connectivity_result_t* result;
    int ret = hala_graph_connected_components(graph, &result);
    assert(ret == HALA_GRAPH_SUCCESS);
    assert(result->num_components == 3);

    hala_connectivity_result_destroy(result);
    hala_graph_destroy(graph);
    printf("  PASSED\n");
}

void test_clustering_coefficient() {
    printf("Testing clustering coefficient...\n");

    hala_graph_t* graph = hala_graph_create(4, HALA_GRAPH_UNDIRECTED);
    hala_graph_add_edge(graph, 0, 1, 1.0);
    hala_graph_add_edge(graph, 0, 2, 1.0);
    hala_graph_add_edge(graph, 1, 2, 1.0);
    hala_graph_add_edge(graph, 0, 3, 1.0);

    double cc = hala_graph_clustering_coefficient(graph, 0);
    printf("  Clustering coefficient of node 0: %f\n", cc);
    assert(cc > 0.3 && cc < 0.4);  // 应该约为1/3

    hala_graph_destroy(graph);
    printf("  PASSED\n");
}

void test_csr_conversion() {
    printf("Testing CSR conversion...\n");

    hala_graph_t* graph = hala_graph_create(3, HALA_GRAPH_DIRECTED);
    hala_graph_add_edge(graph, 0, 1, 1.0);
    hala_graph_add_edge(graph, 0, 2, 2.0);
    hala_graph_add_edge(graph, 1, 2, 3.0);

    hala_graph_csr_t* csr;
    int ret = hala_graph_to_csr(graph, &csr);
    assert(ret == HALA_GRAPH_SUCCESS);
    assert(csr->num_vertices == 3);
    assert(csr->num_edges == 3);

    free(csr->col_indices);
    free(csr->row_ptr);
    free(csr->values);
    free(csr);

    hala_graph_destroy(graph);
    printf("  PASSED\n");
}

void test_dynamic_graph() {
    printf("Testing dynamic graph...\n");

    hala_dynamic_graph_t* dyn_graph = hala_dynamic_graph_create(5);
    assert(dyn_graph != NULL);

    int ret = hala_dynamic_graph_add_edge_at_time(dyn_graph, 0, 1, 1.0, 100);
    assert(ret == HALA_GRAPH_SUCCESS);

    ret = hala_dynamic_graph_add_edge_at_time(dyn_graph, 1, 2, 1.0, 200);
    assert(ret == HALA_GRAPH_SUCCESS);

    hala_graph_t* snapshot;
    ret = hala_dynamic_graph_snapshot(dyn_graph, 150, &snapshot);
    assert(ret == HALA_GRAPH_SUCCESS);
    assert(snapshot->num_edges == 1);  // 只有第一条边

    hala_graph_destroy(snapshot);
    hala_dynamic_graph_destroy(dyn_graph);
    printf("  PASSED\n");
}

int main() {
    printf("=== HaLa Graph Module Tests ===\n\n");

    test_graph_creation();
    test_add_edges();
    test_bfs();
    test_dijkstra();
    test_pagerank();
    test_connected_components();
    test_clustering_coefficient();
    test_csr_conversion();
    test_dynamic_graph();

    printf("\n=== All tests passed! ===\n");
    return 0;
}
