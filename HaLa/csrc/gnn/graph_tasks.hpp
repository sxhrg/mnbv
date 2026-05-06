#pragma once

#include "graph_structure.hpp"
#include "gnn_layers.hpp"
#include "graph_pooling.hpp"
#include <memory>
#include <vector>

namespace hala {
namespace gnn {

// 节点分类任务
class NodeClassification {
public:
    NodeClassification(int input_dim, int hidden_dim, int num_classes, int num_layers = 2);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
    float compute_loss(const Eigen::MatrixXf& predictions, const std::vector<int>& labels,
                      const std::vector<int>& mask);
    std::vector<int> predict(const Eigen::MatrixXf& logits);

    void initialize_weights();

private:
    int input_dim_;
    int hidden_dim_;
    int num_classes_;
    int num_layers_;

    std::vector<std::shared_ptr<GNNLayer>> layers_;
    Eigen::MatrixXf output_weight_;
    Eigen::VectorXf output_bias_;
};

// 图分类任务
class GraphClassification {
public:
    GraphClassification(int input_dim, int hidden_dim, int num_classes,
                       GlobalPooling::PoolType pool_type = GlobalPooling::PoolType::MEAN);

    float forward(const Graph& graph, const Eigen::MatrixXf& features);
    Eigen::VectorXf get_logits(const Graph& graph, const Eigen::MatrixXf& features);
    int predict(const Graph& graph, const Eigen::MatrixXf& features);

    void initialize_weights();

private:
    int input_dim_;
    int hidden_dim_;
    int num_classes_;
    GlobalPooling::PoolType pool_type_;

    std::vector<std::shared_ptr<GNNLayer>> gnn_layers_;
    Eigen::MatrixXf fc1_weight_;
    Eigen::MatrixXf fc2_weight_;
    Eigen::VectorXf fc1_bias_;
    Eigen::VectorXf fc2_bias_;
};

// 链接预测任务
class LinkPrediction {
public:
    LinkPrediction(int input_dim, int hidden_dim, int embedding_dim);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
    float predict_edge(const Eigen::VectorXf& src_embedding, const Eigen::VectorXf& dst_embedding);
    float compute_loss(const Graph& graph, const Eigen::MatrixXf& embeddings,
                      const std::vector<Edge>& positive_edges,
                      const std::vector<Edge>& negative_edges);

    void initialize_weights();

private:
    int input_dim_;
    int hidden_dim_;
    int embedding_dim_;

    std::vector<std::shared_ptr<GNNLayer>> encoder_layers_;
};

// 图生成任务
class GraphGeneration {
public:
    GraphGeneration(int latent_dim, int max_nodes, int node_features);

    Graph generate_graph(const Eigen::VectorXf& latent_vector);
    Eigen::VectorXf encode_graph(const Graph& graph);
    float compute_reconstruction_loss(const Graph& original, const Graph& reconstructed);

    void initialize_weights();

private:
    int latent_dim_;
    int max_nodes_;
    int node_features_;

    // VAE components
    std::vector<std::shared_ptr<GNNLayer>> encoder_;
    Eigen::MatrixXf mu_weight_;
    Eigen::MatrixXf logvar_weight_;
    Eigen::VectorXf mu_bias_;
    Eigen::VectorXf logvar_bias_;

    // Decoder
    Eigen::MatrixXf decoder_weight1_;
    Eigen::MatrixXf decoder_weight2_;
    Eigen::VectorXf decoder_bias1_;
    Eigen::VectorXf decoder_bias2_;
};

// 社区检测任务
class CommunityDetection {
public:
    CommunityDetection(int input_dim, int num_communities);

    std::vector<int> detect_communities(const Graph& graph, const Eigen::MatrixXf& features);
    float compute_modularity(const Graph& graph, const std::vector<int>& communities);

    void initialize_weights();

private:
    int input_dim_;
    int num_communities_;

    std::vector<std::shared_ptr<GNNLayer>> gnn_layers_;
    Eigen::MatrixXf cluster_weight_;
    Eigen::VectorXf cluster_bias_;
};

} // namespace gnn
} // namespace hala
