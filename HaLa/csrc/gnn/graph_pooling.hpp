#pragma once

#include "graph_structure.hpp"
#include <Eigen/Dense>

namespace hala {
namespace gnn {

// 全局池化
class GlobalPooling {
public:
    enum class PoolType {
        MEAN,
        MAX,
        SUM,
        ATTENTION
    };

    static Eigen::VectorXf pool(const Graph& graph, const Eigen::MatrixXf& features, PoolType type);

private:
    static Eigen::VectorXf mean_pool(const Eigen::MatrixXf& features);
    static Eigen::VectorXf max_pool(const Eigen::MatrixXf& features);
    static Eigen::VectorXf sum_pool(const Eigen::MatrixXf& features);
};

// DiffPool层次池化
class DiffPool {
public:
    DiffPool(int input_dim, int num_clusters);

    std::pair<Eigen::MatrixXf, Graph> forward(const Graph& graph, const Eigen::MatrixXf& features);
    void initialize_weights();

    float compute_link_prediction_loss(const Eigen::MatrixXf& S, const Eigen::MatrixXf& adj);
    float compute_entropy_loss(const Eigen::MatrixXf& S);

private:
    int input_dim_;
    int num_clusters_;

    Eigen::MatrixXf embed_weight_;
    Eigen::MatrixXf pool_weight_;
    Eigen::VectorXf embed_bias_;
    Eigen::VectorXf pool_bias_;
};

// TopK池化
class TopKPooling {
public:
    TopKPooling(int input_dim, float ratio = 0.5f);

    std::pair<Eigen::MatrixXf, std::vector<int>> forward(const Graph& graph,
                                                          const Eigen::MatrixXf& features);
    void initialize_weights();

private:
    int input_dim_;
    float ratio_;

    Eigen::VectorXf score_weight_;
    float score_bias_;
};

// Set2Set池化
class Set2Set {
public:
    Set2Set(int input_dim, int num_steps = 3);

    Eigen::VectorXf forward(const Eigen::MatrixXf& features);
    void initialize_weights();

private:
    int input_dim_;
    int num_steps_;

    // LSTM parameters
    Eigen::MatrixXf lstm_W_i_, lstm_W_f_, lstm_W_o_, lstm_W_c_;
    Eigen::MatrixXf lstm_U_i_, lstm_U_f_, lstm_U_o_, lstm_U_c_;
    Eigen::VectorXf lstm_b_i_, lstm_b_f_, lstm_b_o_, lstm_b_c_;
};

// SAG池化（Self-Attention Graph Pooling）
class SAGPooling {
public:
    SAGPooling(int input_dim, float ratio = 0.5f);

    std::pair<Eigen::MatrixXf, Graph> forward(const Graph& graph, const Eigen::MatrixXf& features);
    void initialize_weights();

private:
    int input_dim_;
    float ratio_;

    Eigen::MatrixXf gnn_weight_;
    Eigen::VectorXf gnn_bias_;
    Eigen::VectorXf attention_weight_;
};

} // namespace gnn
} // namespace hala
