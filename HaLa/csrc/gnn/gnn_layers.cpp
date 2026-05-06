#include "gnn_layers.hpp"
#include <random>
#include <cmath>
#include <algorithm>

namespace hala {
namespace gnn {

// 激活函数实现
Eigen::MatrixXf apply_activation(const Eigen::MatrixXf& x, Activation act) {
    Eigen::MatrixXf result = x;

    switch (act) {
        case Activation::RELU:
            result = x.cwiseMax(0.0f);
            break;
        case Activation::SIGMOID:
            result = (1.0f / (1.0f + (-x.array()).exp())).matrix();
            break;
        case Activation::TANH:
            result = x.array().tanh().matrix();
            break;
        case Activation::LEAKY_RELU:
            for (int i = 0; i < x.rows(); ++i) {
                for (int j = 0; j < x.cols(); ++j) {
                    result(i, j) = x(i, j) > 0 ? x(i, j) : 0.01f * x(i, j);
                }
            }
            break;
        case Activation::ELU:
            for (int i = 0; i < x.rows(); ++i) {
                for (int j = 0; j < x.cols(); ++j) {
                    result(i, j) = x(i, j) > 0 ? x(i, j) : (std::exp(x(i, j)) - 1.0f);
                }
            }
            break;
        case Activation::NONE:
            break;
    }

    return result;
}

// GCN Layer实现
GCNLayer::GCNLayer(int in_features, int out_features, Activation activation,
                   bool use_bias, float dropout)
    : in_features_(in_features), out_features_(out_features),
      activation_(activation), use_bias_(use_bias), dropout_(dropout) {
    initialize_weights();
}

void GCNLayer::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = std::sqrt(2.0f / (in_features_ + out_features_));
    std::normal_distribution<float> dist(0.0f, stddev);

    weight_.resize(in_features_, out_features_);
    for (int i = 0; i < weight_.rows(); ++i) {
        for (int j = 0; j < weight_.cols(); ++j) {
            weight_(i, j) = dist(gen);
        }
    }

    if (use_bias_) {
        bias_.resize(out_features_);
        bias_.setZero();
    }
}

Eigen::MatrixXf GCNLayer::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    // 获取归一化邻接矩阵 A_hat = D^(-1/2) * (A + I) * D^(-1/2)
    Eigen::MatrixXf adj = graph.get_adjacency_matrix();
    int n = graph.num_nodes();

    // 添加自环
    adj += Eigen::MatrixXf::Identity(n, n);

    // 计算度矩阵
    Eigen::VectorXf degree = adj.rowwise().sum();
    Eigen::MatrixXf D_inv_sqrt = Eigen::MatrixXf::Zero(n, n);
    for (int i = 0; i < n; ++i) {
        if (degree(i) > 0) {
            D_inv_sqrt(i, i) = 1.0f / std::sqrt(degree(i));
        }
    }

    // 归一化邻接矩阵
    Eigen::MatrixXf adj_norm = D_inv_sqrt * adj * D_inv_sqrt;

    // GCN传播: H' = A_hat * H * W
    Eigen::MatrixXf output = adj_norm * features * weight_;

    if (use_bias_) {
        output.rowwise() += bias_.transpose();
    }

    // 应用dropout
    if (training_ && dropout_ > 0.0f) {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::bernoulli_distribution dist(1.0f - dropout_);

        for (int i = 0; i < output.rows(); ++i) {
            for (int j = 0; j < output.cols(); ++j) {
                if (!dist(gen)) {
                    output(i, j) = 0.0f;
                } else {
                    output(i, j) /= (1.0f - dropout_);
                }
            }
        }
    }

    return apply_activation(output, activation_);
}

// GAT Layer实现
GATLayer::GATLayer(int in_features, int out_features, int num_heads,
                   Activation activation, float dropout, float alpha, bool concat)
    : in_features_(in_features), out_features_(out_features), num_heads_(num_heads),
      activation_(activation), dropout_(dropout), alpha_(alpha), concat_(concat) {
    initialize_weights();
}

void GATLayer::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = std::sqrt(2.0f / (in_features_ + out_features_));
    std::normal_distribution<float> dist(0.0f, stddev);

    weight_heads_.resize(num_heads_);
    attention_weights_.resize(num_heads_);

    for (int h = 0; h < num_heads_; ++h) {
        weight_heads_[h].resize(in_features_, out_features_);
        for (int i = 0; i < weight_heads_[h].rows(); ++i) {
            for (int j = 0; j < weight_heads_[h].cols(); ++j) {
                weight_heads_[h](i, j) = dist(gen);
            }
        }

        attention_weights_[h].resize(2 * out_features_);
        for (int i = 0; i < attention_weights_[h].size(); ++i) {
            attention_weights_[h](i) = dist(gen);
        }
    }
}

Eigen::MatrixXf GATLayer::compute_attention(const Graph& graph, const Eigen::MatrixXf& features) {
    int n = graph.num_nodes();
    Eigen::MatrixXf attention = Eigen::MatrixXf::Zero(n, n);

    for (int i = 0; i < n; ++i) {
        const auto& neighbors = graph.get_neighbors(i);

        for (int j : neighbors) {
            // 计算注意力系数
            Eigen::VectorXf concat_features(2 * out_features_);
            concat_features.head(out_features_) = features.row(i).transpose();
            concat_features.tail(out_features_) = features.row(j).transpose();

            float e_ij = attention_weights_[0].dot(concat_features);
            e_ij = (e_ij > 0) ? e_ij : alpha_ * e_ij;  // LeakyReLU

            attention(i, j) = e_ij;
        }

        // Softmax归一化
        float sum_exp = 0.0f;
        for (int j : neighbors) {
            attention(i, j) = std::exp(attention(i, j));
            sum_exp += attention(i, j);
        }

        if (sum_exp > 0) {
            for (int j : neighbors) {
                attention(i, j) /= sum_exp;
            }
        }
    }

    return attention;
}

Eigen::MatrixXf GATLayer::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    int n = graph.num_nodes();
    std::vector<Eigen::MatrixXf> head_outputs;

    for (int h = 0; h < num_heads_; ++h) {
        // 线性变换
        Eigen::MatrixXf transformed = features * weight_heads_[h];

        // 计算注意力
        Eigen::MatrixXf attention = compute_attention(graph, transformed);

        // 聚合邻居特征
        Eigen::MatrixXf output = attention * transformed;

        head_outputs.push_back(output);
    }

    // 合并多头输出
    Eigen::MatrixXf result;
    if (concat_) {
        result.resize(n, out_features_ * num_heads_);
        for (int h = 0; h < num_heads_; ++h) {
            result.block(0, h * out_features_, n, out_features_) = head_outputs[h];
        }
    } else {
        result = head_outputs[0];
        for (int h = 1; h < num_heads_; ++h) {
            result += head_outputs[h];
        }
        result /= num_heads_;
    }

    return apply_activation(result, activation_);
}

// GraphSAGE Layer实现
GraphSAGELayer::GraphSAGELayer(int in_features, int out_features, Aggregator aggregator,
                               Activation activation, bool normalize)
    : in_features_(in_features), out_features_(out_features), aggregator_(aggregator),
      activation_(activation), normalize_(normalize) {
    initialize_weights();
}

void GraphSAGELayer::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = std::sqrt(2.0f / (in_features_ + out_features_));
    std::normal_distribution<float> dist(0.0f, stddev);

    weight_self_.resize(in_features_, out_features_);
    weight_neigh_.resize(in_features_, out_features_);
    bias_.resize(out_features_);

    for (int i = 0; i < weight_self_.rows(); ++i) {
        for (int j = 0; j < weight_self_.cols(); ++j) {
            weight_self_(i, j) = dist(gen);
            weight_neigh_(i, j) = dist(gen);
        }
    }

    bias_.setZero();
}

Eigen::MatrixXf GraphSAGELayer::aggregate_neighbors(const Graph& graph, const Eigen::MatrixXf& features) {
    int n = graph.num_nodes();
    Eigen::MatrixXf aggregated(n, features.cols());

    for (int i = 0; i < n; ++i) {
        const auto& neighbors = graph.get_neighbors(i);

        if (neighbors.empty()) {
            aggregated.row(i).setZero();
            continue;
        }

        switch (aggregator_) {
            case Aggregator::MEAN: {
                Eigen::VectorXf sum = Eigen::VectorXf::Zero(features.cols());
                for (int j : neighbors) {
                    sum += features.row(j).transpose();
                }
                aggregated.row(i) = (sum / neighbors.size()).transpose();
                break;
            }
            case Aggregator::MAX: {
                Eigen::VectorXf max_val = features.row(neighbors[0]).transpose();
                for (size_t k = 1; k < neighbors.size(); ++k) {
                    max_val = max_val.cwiseMax(features.row(neighbors[k]).transpose());
                }
                aggregated.row(i) = max_val.transpose();
                break;
            }
            default:
                aggregated.row(i).setZero();
        }
    }

    return aggregated;
}

Eigen::MatrixXf GraphSAGELayer::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    // 聚合邻居特征
    Eigen::MatrixXf neigh_features = aggregate_neighbors(graph, features);

    // 组合自身和邻居特征
    Eigen::MatrixXf output = features * weight_self_ + neigh_features * weight_neigh_;
    output.rowwise() += bias_.transpose();

    // L2归一化
    if (normalize_) {
        for (int i = 0; i < output.rows(); ++i) {
            float norm = output.row(i).norm();
            if (norm > 0) {
                output.row(i) /= norm;
            }
        }
    }

    return apply_activation(output, activation_);
}

// GIN Layer实现
GINLayer::GINLayer(int in_features, int out_features, float epsilon,
                   Activation activation, bool train_epsilon)
    : in_features_(in_features), out_features_(out_features), epsilon_(epsilon),
      train_epsilon_(train_epsilon), activation_(activation) {
    initialize_weights();
}

void GINLayer::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = std::sqrt(2.0f / (in_features_ + out_features_));
    std::normal_distribution<float> dist(0.0f, stddev);

    int hidden_dim = std::max(in_features_, out_features_);

    mlp_weight1_.resize(in_features_, hidden_dim);
    mlp_weight2_.resize(hidden_dim, out_features_);
    mlp_bias1_.resize(hidden_dim);
    mlp_bias2_.resize(out_features_);

    for (int i = 0; i < mlp_weight1_.rows(); ++i) {
        for (int j = 0; j < mlp_weight1_.cols(); ++j) {
            mlp_weight1_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < mlp_weight2_.rows(); ++i) {
        for (int j = 0; j < mlp_weight2_.cols(); ++j) {
            mlp_weight2_(i, j) = dist(gen);
        }
    }

    mlp_bias1_.setZero();
    mlp_bias2_.setZero();
}

Eigen::MatrixXf GINLayer::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    int n = graph.num_nodes();

    // 聚合邻居特征
    Eigen::MatrixXf aggregated(n, features.cols());
    for (int i = 0; i < n; ++i) {
        const auto& neighbors = graph.get_neighbors(i);
        Eigen::VectorXf sum = Eigen::VectorXf::Zero(features.cols());

        for (int j : neighbors) {
            sum += features.row(j).transpose();
        }

        aggregated.row(i) = sum.transpose();
    }

    // GIN更新: h_i' = MLP((1 + epsilon) * h_i + sum(h_j))
    Eigen::MatrixXf combined = (1.0f + epsilon_) * features + aggregated;

    // 两层MLP
    Eigen::MatrixXf hidden = combined * mlp_weight1_;
    hidden.rowwise() += mlp_bias1_.transpose();
    hidden = apply_activation(hidden, activation_);

    Eigen::MatrixXf output = hidden * mlp_weight2_;
    output.rowwise() += mlp_bias2_.transpose();

    return output;
}

// MPNN Layer实现
MPNNLayer::MPNNLayer(int node_features, int edge_features, int out_features,
                     Activation activation)
    : node_features_(node_features), edge_features_(edge_features),
      out_features_(out_features), activation_(activation) {
    initialize_weights();
}

void MPNNLayer::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    int message_dim = node_features_ * 2 + edge_features_;

    message_weight_.resize(message_dim, out_features_);
    update_weight_.resize(node_features_ + out_features_, out_features_);
    message_bias_.resize(out_features_);
    update_bias_.resize(out_features_);

    for (int i = 0; i < message_weight_.rows(); ++i) {
        for (int j = 0; j < message_weight_.cols(); ++j) {
            message_weight_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < update_weight_.rows(); ++i) {
        for (int j = 0; j < update_weight_.cols(); ++j) {
            update_weight_(i, j) = dist(gen);
        }
    }

    message_bias_.setZero();
    update_bias_.setZero();
}

Eigen::MatrixXf MPNNLayer::message_function(const Eigen::VectorXf& src_features,
                                            const Eigen::VectorXf& dst_features,
                                            const Eigen::VectorXf& edge_features) {
    Eigen::VectorXf concat(src_features.size() + dst_features.size() + edge_features.size());
    concat << src_features, dst_features, edge_features;

    Eigen::VectorXf message = message_weight_.transpose() * concat + message_bias_;
    return apply_activation(message.transpose(), activation_);
}

Eigen::VectorXf MPNNLayer::update_function(const Eigen::VectorXf& node_features,
                                           const Eigen::VectorXf& aggregated_messages) {
    Eigen::VectorXf concat(node_features.size() + aggregated_messages.size());
    concat << node_features, aggregated_messages;

    Eigen::VectorXf updated = update_weight_.transpose() * concat + update_bias_;
    return apply_activation(updated.transpose(), activation_).transpose();
}

Eigen::MatrixXf MPNNLayer::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    int n = graph.num_nodes();
    Eigen::MatrixXf output(n, out_features_);

    for (int i = 0; i < n; ++i) {
        const auto& neighbors = graph.get_neighbors(i);
        Eigen::VectorXf aggregated = Eigen::VectorXf::Zero(out_features_);

        for (int j : neighbors) {
            Eigen::VectorXf edge_feat = Eigen::VectorXf::Zero(edge_features_);
            Eigen::MatrixXf msg = message_function(features.row(j).transpose(),
                                                   features.row(i).transpose(),
                                                   edge_feat);
            aggregated += msg.transpose();
        }

        if (!neighbors.empty()) {
            aggregated /= neighbors.size();
        }

        output.row(i) = update_function(features.row(i).transpose(), aggregated).transpose();
    }

    return output;
}

} // namespace gnn
} // namespace hala
