#pragma once

#include "graph_structure.hpp"
#include <Eigen/Dense>
#include <memory>
#include <functional>

namespace hala {
namespace gnn {

// 激活函数
enum class Activation {
    RELU,
    SIGMOID,
    TANH,
    LEAKY_RELU,
    ELU,
    NONE
};

Eigen::MatrixXf apply_activation(const Eigen::MatrixXf& x, Activation act);

// 基础GNN层接口
class GNNLayer {
public:
    virtual ~GNNLayer() = default;
    virtual Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features) = 0;
    virtual void set_training(bool training) { training_ = training; }
    virtual int output_dim() const = 0;

protected:
    bool training_ = true;
};

// 1. 图卷积网络（GCN）层
class GCNLayer : public GNNLayer {
public:
    GCNLayer(int in_features, int out_features, Activation activation = Activation::RELU,
             bool use_bias = true, float dropout = 0.0f);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features) override;
    int output_dim() const override { return out_features_; }

    void initialize_weights();

private:
    int in_features_;
    int out_features_;
    Activation activation_;
    bool use_bias_;
    float dropout_;

    Eigen::MatrixXf weight_;
    Eigen::VectorXf bias_;
};

// 2. 图注意力网络（GAT）层
class GATLayer : public GNNLayer {
public:
    GATLayer(int in_features, int out_features, int num_heads = 1,
             Activation activation = Activation::RELU, float dropout = 0.0f,
             float alpha = 0.2f, bool concat = true);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features) override;
    int output_dim() const override { return concat_ ? out_features_ * num_heads_ : out_features_; }

    void initialize_weights();

private:
    Eigen::MatrixXf compute_attention(const Graph& graph, const Eigen::MatrixXf& features);

    int in_features_;
    int out_features_;
    int num_heads_;
    Activation activation_;
    float dropout_;
    float alpha_;  // LeakyReLU negative slope
    bool concat_;

    std::vector<Eigen::MatrixXf> weight_heads_;
    std::vector<Eigen::VectorXf> attention_weights_;
};

// 3. GraphSAGE层
class GraphSAGELayer : public GNNLayer {
public:
    enum class Aggregator {
        MEAN,
        MAX,
        LSTM,
        POOL
    };

    GraphSAGELayer(int in_features, int out_features, Aggregator aggregator = Aggregator::MEAN,
                   Activation activation = Activation::RELU, bool normalize = true);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features) override;
    int output_dim() const override { return out_features_; }

    void initialize_weights();

private:
    Eigen::MatrixXf aggregate_neighbors(const Graph& graph, const Eigen::MatrixXf& features);

    int in_features_;
    int out_features_;
    Aggregator aggregator_;
    Activation activation_;
    bool normalize_;

    Eigen::MatrixXf weight_self_;
    Eigen::MatrixXf weight_neigh_;
    Eigen::VectorXf bias_;
};

// 4. 图同构网络（GIN）层
class GINLayer : public GNNLayer {
public:
    GINLayer(int in_features, int out_features, float epsilon = 0.0f,
             Activation activation = Activation::RELU, bool train_epsilon = false);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features) override;
    int output_dim() const override { return out_features_; }

    void initialize_weights();

private:
    int in_features_;
    int out_features_;
    float epsilon_;
    bool train_epsilon_;
    Activation activation_;

    Eigen::MatrixXf mlp_weight1_;
    Eigen::MatrixXf mlp_weight2_;
    Eigen::VectorXf mlp_bias1_;
    Eigen::VectorXf mlp_bias2_;
};

// 5. 消息传递神经网络（MPNN）层
class MPNNLayer : public GNNLayer {
public:
    MPNNLayer(int node_features, int edge_features, int out_features,
              Activation activation = Activation::RELU);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features) override;
    int output_dim() const override { return out_features_; }

    void initialize_weights();

private:
    Eigen::MatrixXf message_function(const Eigen::VectorXf& src_features,
                                     const Eigen::VectorXf& dst_features,
                                     const Eigen::VectorXf& edge_features);
    Eigen::VectorXf update_function(const Eigen::VectorXf& node_features,
                                    const Eigen::VectorXf& aggregated_messages);

    int node_features_;
    int edge_features_;
    int out_features_;
    Activation activation_;

    Eigen::MatrixXf message_weight_;
    Eigen::MatrixXf update_weight_;
    Eigen::VectorXf message_bias_;
    Eigen::VectorXf update_bias_;
};

} // namespace gnn
} // namespace hala
