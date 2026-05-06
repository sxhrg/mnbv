#pragma once

#include <vector>
#include <unordered_map>
#include <memory>
#include <string>
#include <Eigen/Dense>

namespace hala {
namespace gnn {

// 边结构
struct Edge {
    int src;
    int dst;
    float weight;
    std::unordered_map<std::string, float> features;

    Edge(int s, int d, float w = 1.0f) : src(s), dst(d), weight(w) {}
};

// 图结构
class Graph {
public:
    Graph(int num_nodes, bool directed = false);

    void add_edge(int src, int dst, float weight = 1.0f);
    void add_edge_features(int src, int dst, const std::unordered_map<std::string, float>& features);
    void set_node_features(int node_id, const Eigen::VectorXf& features);
    void set_node_label(int node_id, int label);

    const std::vector<Edge>& get_edges() const { return edges_; }
    const std::vector<std::vector<int>>& get_adjacency_list() const { return adj_list_; }
    const Eigen::MatrixXf& get_node_features() const { return node_features_; }
    const std::vector<int>& get_node_labels() const { return node_labels_; }

    Eigen::MatrixXf get_adjacency_matrix() const;
    Eigen::MatrixXf get_degree_matrix() const;
    Eigen::MatrixXf get_laplacian_matrix() const;
    Eigen::MatrixXf get_normalized_adjacency() const;

    int num_nodes() const { return num_nodes_; }
    int num_edges() const { return edges_.size(); }
    bool is_directed() const { return directed_; }

    std::vector<int> get_neighbors(int node_id) const;
    int get_degree(int node_id) const;

private:
    int num_nodes_;
    bool directed_;
    std::vector<Edge> edges_;
    std::vector<std::vector<int>> adj_list_;
    Eigen::MatrixXf node_features_;
    std::vector<int> node_labels_;
};

// 批量图数据
class GraphBatch {
public:
    void add_graph(const Graph& graph);
    void clear();

    int num_graphs() const { return graphs_.size(); }
    const Graph& get_graph(int idx) const { return graphs_[idx]; }

    Eigen::MatrixXf get_batched_features() const;
    std::vector<int> get_batched_labels() const;
    std::vector<int> get_graph_indices() const;

private:
    std::vector<Graph> graphs_;
};

} // namespace gnn
} // namespace hala
