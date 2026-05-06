#pragma once

#include "gnn_layers.hpp"
#include "graph_structure.hpp"
#include <vector>
#include <memory>

namespace hala {
namespace gnn {

// 图Transformer层
class GraphTransformerLayer : public GNNLayer {
public:
    GraphTransformerLayer(int d_model, int num_heads, int d_ff,
                         float dropout = 0.1f, Activation activation = Activation::RELU);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features) override;
    int output_dim() const override { return d_model_; }

    void initialize_weights();

private:
    Eigen::MatrixXf multi_head_attention(const Eigen::MatrixXf& Q,
                                         const Eigen::MatrixXf& K,
                                         const Eigen::MatrixXf& V,
                                         const Eigen::MatrixXf& mask);
    Eigen::MatrixXf feed_forward(const Eigen::MatrixXf& x);
    Eigen::MatrixXf layer_norm(const Eigen::MatrixXf& x);

    int d_model_;
    int num_heads_;
    int d_ff_;
    float dropout_;
    Activation activation_;

    // Multi-head attention weights
    std::vector<Eigen::MatrixXf> W_q_, W_k_, W_v_;
    Eigen::MatrixXf W_o_;

    // Feed-forward weights
    Eigen::MatrixXf W_ff1_, W_ff2_;
    Eigen::VectorXf b_ff1_, b_ff2_;

    // Layer norm parameters
    Eigen::VectorXf gamma1_, beta1_, gamma2_, beta2_;
};

// 图生成网络
class GraphGenerator {
public:
    GraphGenerator(int latent_dim, int max_nodes, int node_features);

    Graph generate(const Eigen::VectorXf& latent_vector);
    Eigen::VectorXf encode(const Graph& graph);

    void initialize_weights();

private:
    int latent_dim_;
    int max_nodes_;
    int node_features_;

    // 生成器网络
    Eigen::MatrixXf gen_weight1_, gen_weight2_, gen_weight3_;
    Eigen::VectorXf gen_bias1_, gen_bias2_, gen_bias3_;

    // 编码器网络
    std::vector<std::shared_ptr<GNNLayer>> encoder_layers_;
};

// 图自编码器
class GraphAutoencoder {
public:
    GraphAutoencoder(int input_dim, int hidden_dim, int latent_dim);

    Eigen::VectorXf encode(const Graph& graph, const Eigen::MatrixXf& features);
    Eigen::MatrixXf decode(const Graph& graph, const Eigen::VectorXf& latent);

    std::pair<Eigen::MatrixXf, Eigen::VectorXf> forward(const Graph& graph,
                                                         const Eigen::MatrixXf& features);

    void initialize_weights();

private:
    int input_dim_;
    int hidden_dim_;
    int latent_dim_;

    // 编码器
    std::shared_ptr<GCNLayer> encoder1_;
    std::shared_ptr<GCNLayer> encoder2_;

    // 解码器
    Eigen::MatrixXf decoder_weight_;
    Eigen::VectorXf decoder_bias_;
};

// 变分图自编码器（VGAE）
class VariationalGraphAutoencoder {
public:
    VariationalGraphAutoencoder(int input_dim, int hidden_dim, int latent_dim);

    std::tuple<Eigen::MatrixXf, Eigen::VectorXf, Eigen::VectorXf>
    forward(const Graph& graph, const Eigen::MatrixXf& features);

    Eigen::VectorXf sample_latent(const Eigen::VectorXf& mu, const Eigen::VectorXf& logvar);
    float compute_loss(const Eigen::MatrixXf& reconstructed, const Eigen::MatrixXf& original,
                      const Eigen::VectorXf& mu, const Eigen::VectorXf& logvar);

    void initialize_weights();

private:
    int input_dim_;
    int hidden_dim_;
    int latent_dim_;

    std::shared_ptr<GCNLayer> encoder_;
    std::shared_ptr<GCNLayer> mu_layer_;
    std::shared_ptr<GCNLayer> logvar_layer_;

    Eigen::MatrixXf decoder_weight_;
};

// 时空图网络
class SpatioTemporalGNN {
public:
    SpatioTemporalGNN(int node_features, int hidden_dim, int num_timesteps);

    Eigen::MatrixXf forward(const std::vector<Graph>& temporal_graphs,
                           const std::vector<Eigen::MatrixXf>& temporal_features);

    void initialize_weights();

private:
    Eigen::MatrixXf temporal_convolution(const Eigen::MatrixXf& features, int kernel_size);

    int node_features_;
    int hidden_dim_;
    int num_timesteps_;

    // 空间GNN层
    std::vector<std::shared_ptr<GCNLayer>> spatial_layers_;

    // 时间卷积层
    std::vector<Eigen::MatrixXf> temporal_kernels_;
    std::vector<Eigen::VectorXf> temporal_biases_;

    // LSTM参数
    Eigen::MatrixXf lstm_W_i_, lstm_W_f_, lstm_W_o_, lstm_W_c_;
    Eigen::MatrixXf lstm_U_i_, lstm_U_f_, lstm_U_o_, lstm_U_c_;
    Eigen::VectorXf lstm_b_i_, lstm_b_f_, lstm_b_o_, lstm_b_c_;
};

// 异构图网络
class HeterogeneousGNN {
public:
    struct NodeType {
        std::string name;
        int feature_dim;
        std::vector<int> node_ids;
    };

    struct EdgeType {
        std::string name;
        std::string src_type;
        std::string dst_type;
        std::vector<Edge> edges;
    };

    HeterogeneousGNN(int hidden_dim, int output_dim);

    void add_node_type(const std::string& name, int feature_dim);
    void add_edge_type(const std::string& name, const std::string& src_type,
                      const std::string& dst_type);

    Eigen::MatrixXf forward(const Graph& graph,
                           const std::unordered_map<std::string, Eigen::MatrixXf>& node_features);

    void initialize_weights();

private:
    Eigen::MatrixXf aggregate_by_relation(const EdgeType& edge_type,
                                         const Eigen::MatrixXf& src_features,
                                         const Eigen::MatrixXf& dst_features);

    int hidden_dim_;
    int output_dim_;

    std::vector<NodeType> node_types_;
    std::vector<EdgeType> edge_types_;

    // 每种关系的权重矩阵
    std::unordered_map<std::string, Eigen::MatrixXf> relation_weights_;
    std::unordered_map<std::string, Eigen::VectorXf> relation_biases_;

    // 注意力权重
    std::unordered_map<std::string, Eigen::VectorXf> attention_weights_;
};

// 图注意力池化
class GraphAttentionPooling {
public:
    GraphAttentionPooling(int input_dim, int attention_dim);

    Eigen::VectorXf forward(const Graph& graph, const Eigen::MatrixXf& features);
    void initialize_weights();

private:
    int input_dim_;
    int attention_dim_;

    Eigen::MatrixXf attention_weight_;
    Eigen::VectorXf attention_vector_;
    Eigen::VectorXf bias_;
};

} // namespace gnn
} // namespace hala
