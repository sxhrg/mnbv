#include "graph_structure.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace hala {
namespace gnn {

Graph::Graph(int num_nodes, bool directed)
    : num_nodes_(num_nodes), directed_(directed) {
    adj_list_.resize(num_nodes_);
    node_labels_.resize(num_nodes_, -1);
}

void Graph::add_edge(int src, int dst, float weight) {
    if (src < 0 || src >= num_nodes_ || dst < 0 || dst >= num_nodes_) {
        throw std::out_of_range("Node index out of range");
    }

    edges_.emplace_back(src, dst, weight);
    adj_list_[src].push_back(dst);

    if (!directed_) {
        adj_list_[dst].push_back(src);
    }
}

void Graph::add_edge_features(int src, int dst, const std::unordered_map<std::string, float>& features) {
    for (auto& edge : edges_) {
        if (edge.src == src && edge.dst == dst) {
            edge.features = features;
            return;
        }
    }
}

void Graph::set_node_features(int node_id, const Eigen::VectorXf& features) {
    if (node_features_.rows() == 0) {
        node_features_.resize(num_nodes_, features.size());
        node_features_.setZero();
    }
    node_features_.row(node_id) = features;
}

void Graph::set_node_label(int node_id, int label) {
    if (node_id >= 0 && node_id < num_nodes_) {
        node_labels_[node_id] = label;
    }
}

Eigen::MatrixXf Graph::get_adjacency_matrix() const {
    Eigen::MatrixXf adj = Eigen::MatrixXf::Zero(num_nodes_, num_nodes_);

    for (const auto& edge : edges_) {
        adj(edge.src, edge.dst) = edge.weight;
        if (!directed_) {
            adj(edge.dst, edge.src) = edge.weight;
        }
    }

    return adj;
}

Eigen::MatrixXf Graph::get_degree_matrix() const {
    Eigen::MatrixXf degree = Eigen::MatrixXf::Zero(num_nodes_, num_nodes_);

    for (int i = 0; i < num_nodes_; ++i) {
        degree(i, i) = static_cast<float>(adj_list_[i].size());
    }

    return degree;
}

Eigen::MatrixXf Graph::get_laplacian_matrix() const {
    return get_degree_matrix() - get_adjacency_matrix();
}

Eigen::MatrixXf Graph::get_normalized_adjacency() const {
    Eigen::MatrixXf adj = get_adjacency_matrix();
    Eigen::MatrixXf degree = get_degree_matrix();

    // D^(-1/2) * A * D^(-1/2)
    for (int i = 0; i < num_nodes_; ++i) {
        if (degree(i, i) > 0) {
            degree(i, i) = 1.0f / std::sqrt(degree(i, i));
        }
    }

    return degree * adj * degree;
}

std::vector<int> Graph::get_neighbors(int node_id) const {
    if (node_id >= 0 && node_id < num_nodes_) {
        return adj_list_[node_id];
    }
    return {};
}

int Graph::get_degree(int node_id) const {
    if (node_id >= 0 && node_id < num_nodes_) {
        return adj_list_[node_id].size();
    }
    return 0;
}

// GraphBatch implementation
void GraphBatch::add_graph(const Graph& graph) {
    graphs_.push_back(graph);
}

void GraphBatch::clear() {
    graphs_.clear();
}

Eigen::MatrixXf GraphBatch::get_batched_features() const {
    if (graphs_.empty()) {
        return Eigen::MatrixXf();
    }

    int total_nodes = 0;
    int feature_dim = graphs_[0].get_node_features().cols();

    for (const auto& graph : graphs_) {
        total_nodes += graph.num_nodes();
    }

    Eigen::MatrixXf batched(total_nodes, feature_dim);
    int offset = 0;

    for (const auto& graph : graphs_) {
        int n = graph.num_nodes();
        batched.block(offset, 0, n, feature_dim) = graph.get_node_features();
        offset += n;
    }

    return batched;
}

std::vector<int> GraphBatch::get_batched_labels() const {
    std::vector<int> labels;
    for (const auto& graph : graphs_) {
        const auto& graph_labels = graph.get_node_labels();
        labels.insert(labels.end(), graph_labels.begin(), graph_labels.end());
    }
    return labels;
}

std::vector<int> GraphBatch::get_graph_indices() const {
    std::vector<int> indices;
    for (size_t i = 0; i < graphs_.size(); ++i) {
        int n = graphs_[i].num_nodes();
        for (int j = 0; j < n; ++j) {
            indices.push_back(i);
        }
    }
    return indices;
}

} // namespace gnn
} // namespace hala
