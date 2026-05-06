#include "advanced_layers.hpp"
#include <random>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace hala {
namespace gnn {

// ============================================================================
// GatedGCNLayer 实现
// ============================================================================

GatedGCNLayer::GatedGCNLayer(int in_features, int out_features,
                             Activation activation, bool use_residual, float dropout)
    : in_features_(in_features), out_features_(out_features),
      activation_(activation), use_residual_(use_residual), dropout_(dropout) {
    initialize_weights();
}

void GatedGCNLayer::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float std = std::sqrt(2.0f / (in_features_ + out_features_));
    std::normal_distribution<float> dist(0.0f, std);

    W_node_ = Eigen::MatrixXf(in_features_, out_features_);
    W_gate_ = Eigen::MatrixXf(in_features_ * 2, 1);

    for (int i = 0; i < W_node_.rows(); ++i) {
        for (int j = 0; j < W_node_.cols(); ++j) {
            W_node_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < W_gate_.rows(); ++i) {
        W_gate_(i, 0) = dist(gen);
    }

    b_node_ = Eigen::VectorXf::Zero(out_features_);
    b_gate_ = Eigen::VectorXf::Zero(1);

    if (use_residual_ && in_features_ != out_features_) {
        W_residual_ = Eigen::MatrixXf(in_features_, out_features_);
        for (int i = 0; i < W_residual_.rows(); ++i) {
            for (int j = 0; j < W_residual_.cols(); ++j) {
                W_residual_(i, j) = dist(gen);
            }
        }
    }
}

Eigen::MatrixXf GatedGCNLayer::compute_edge_gates(const Graph& graph,
                                                  const Eigen::MatrixXf& node_features) {
    int num_edges = graph.edges.size();
    Eigen::MatrixXf gates(num_edges, 1);

    for (size_t e = 0; e < graph.edges.size(); ++e) {
        const auto& edge = graph.edges[e];

        // 连接源节点和目标节点特征
        Eigen::VectorXf concat(in_features_ * 2);
        concat.head(in_features_) = node_features.row(edge.src);
        concat.tail(in_features_) = node_features.row(edge.dst);

        // 计算门控值
        float gate_value = concat.dot(W_gate_.col(0)) + b_gate_(0);
        gates(e, 0) = 1.0f / (1.0f + std::exp(-gate_value));  // Sigmoid
    }

    return gates;
}

Eigen::MatrixXf GatedGCNLayer::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    int n = graph.num_nodes;

    // 计算边的门控值
    Eigen::MatrixXf edge_gates = compute_edge_gates(graph, features);

    // 节点特征变换
    Eigen::MatrixXf transformed = features * W_node_;
    transformed.rowwise() += b_node_.transpose();

    // 门控聚合
    Eigen::MatrixXf aggregated = Eigen::MatrixXf::Zero(n, out_features_);
    Eigen::VectorXf degree = Eigen::VectorXf::Zero(n);

    for (size_t e = 0; e < graph.edges.size(); ++e) {
        const auto& edge = graph.edges[e];
        float gate = edge_gates(e, 0);

        aggregated.row(edge.dst) += gate * transformed.row(edge.src);
        degree(edge.dst) += gate;

        if (!graph.directed) {
            aggregated.row(edge.src) += gate * transformed.row(edge.dst);
            degree(edge.src) += gate;
        }
    }

    // 归一化
    for (int i = 0; i < n; ++i) {
        if (degree(i) > 1e-6f) {
            aggregated.row(i) /= degree(i);
        }
    }

    // 残差连接
    if (use_residual_) {
        if (in_features_ == out_features_) {
            aggregated += features;
        } else {
            aggregated += features * W_residual_;
        }
    }

    return apply_activation(aggregated, activation_);
}

// ============================================================================
// PNALayer 实现
// ============================================================================

PNALayer::PNALayer(int in_features, int out_features,
                   const std::vector<Aggregator>& aggregators,
                   const std::vector<Scaler>& scalers,
                   float avg_degree, Activation activation)
    : in_features_(in_features), out_features_(out_features),
      aggregators_(aggregators), scalers_(scalers),
      avg_degree_(avg_degree), activation_(activation) {
    initialize_weights();
}

void PNALayer::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());

    int num_towers = aggregators_.size() * scalers_.size();
    float std = std::sqrt(2.0f / (in_features_ + out_features_));
    std::normal_distribution<float> dist(0.0f, std);

    // 为每个聚合器-缩放器组合创建权重
    weights_.resize(num_towers);
    for (int i = 0; i < num_towers; ++i) {
        weights_[i] = Eigen::MatrixXf(in_features_, out_features_ / num_towers);
        for (int r = 0; r < weights_[i].rows(); ++r) {
            for (int c = 0; c < weights_[i].cols(); ++c) {
                weights_[i](r, c) = dist(gen);
            }
        }
    }

    bias_ = Eigen::VectorXf::Zero(out_features_);

    // 后处理MLP
    W_post_ = Eigen::MatrixXf(out_features_, out_features_);
    for (int i = 0; i < W_post_.rows(); ++i) {
        for (int j = 0; j < W_post_.cols(); ++j) {
            W_post_(i, j) = dist(gen);
        }
    }
    b_post_ = Eigen::VectorXf::Zero(out_features_);
}

Eigen::MatrixXf PNALayer::apply_aggregator(const Graph& graph,
                                           const Eigen::MatrixXf& features,
                                           Aggregator agg) {
    int n = graph.num_nodes;
    Eigen::MatrixXf result = Eigen::MatrixXf::Zero(n, features.cols());

    // 构建邻接列表
    std::vector<std::vector<int>> adj_list(n);
    for (const auto& edge : graph.edges) {
        adj_list[edge.dst].push_back(edge.src);
        if (!graph.directed) {
            adj_list[edge.src].push_back(edge.dst);
        }
    }

    for (int i = 0; i < n; ++i) {
        if (adj_list[i].empty()) {
            continue;
        }

        // 收集邻居特征
        Eigen::MatrixXf neighbor_features(adj_list[i].size(), features.cols());
        for (size_t j = 0; j < adj_list[i].size(); ++j) {
            neighbor_features.row(j) = features.row(adj_list[i][j]);
        }

        // 应用聚合器
        switch (agg) {
            case Aggregator::MEAN:
                result.row(i) = neighbor_features.colwise().mean();
                break;
            case Aggregator::MAX:
                result.row(i) = neighbor_features.colwise().maxCoeff();
                break;
            case Aggregator::MIN:
                result.row(i) = neighbor_features.colwise().minCoeff();
                break;
            case Aggregator::STD: {
                Eigen::VectorXf mean = neighbor_features.colwise().mean();
                Eigen::MatrixXf centered = neighbor_features.rowwise() - mean.transpose();
                result.row(i) = (centered.array().square().colwise().sum() /
                                adj_list[i].size()).sqrt();
                break;
            }
            case Aggregator::SUM:
                result.row(i) = neighbor_features.colwise().sum();
                break;
        }
    }

    return result;
}

Eigen::MatrixXf PNALayer::apply_scaler(const Eigen::MatrixXf& aggregated,
                                       const std::vector<int>& degrees,
                                       Scaler scaler) {
    Eigen::MatrixXf result = aggregated;

    for (size_t i = 0; i < degrees.size(); ++i) {
        float scale = 1.0f;
        float deg = static_cast<float>(degrees[i]);

        switch (scaler) {
            case Scaler::IDENTITY:
                scale = 1.0f;
                break;
            case Scaler::AMPLIFICATION:
                scale = std::log(deg + 1.0f) / std::log(avg_degree_ + 1.0f);
                break;
            case Scaler::ATTENUATION:
                scale = std::log(avg_degree_ + 1.0f) / std::log(deg + 1.0f);
                break;
            case Scaler::LINEAR:
                scale = deg / avg_degree_;
                break;
        }

        result.row(i) *= scale;
    }

    return result;
}

Eigen::MatrixXf PNALayer::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    // 计算节点度数
    std::vector<int> degrees(graph.num_nodes, 0);
    for (const auto& edge : graph.edges) {
        degrees[edge.dst]++;
        if (!graph.directed) {
            degrees[edge.src]++;
        }
    }

    // 应用所有聚合器和缩放器组合
    std::vector<Eigen::MatrixXf> tower_outputs;
    int tower_idx = 0;

    for (const auto& agg : aggregators_) {
        Eigen::MatrixXf aggregated = apply_aggregator(graph, features, agg);

        for (const auto& scaler : scalers_) {
            Eigen::MatrixXf scaled = apply_scaler(aggregated, degrees, scaler);

            // 应用权重变换
            Eigen::MatrixXf transformed = scaled * weights_[tower_idx];
            tower_outputs.push_back(transformed);
            tower_idx++;
        }
    }

    // 连接所有tower输出
    int total_cols = 0;
    for (const auto& output : tower_outputs) {
        total_cols += output.cols();
    }

    Eigen::MatrixXf concatenated(graph.num_nodes, total_cols);
    int col_offset = 0;
    for (const auto& output : tower_outputs) {
        concatenated.middleCols(col_offset, output.cols()) = output;
        col_offset += output.cols();
    }

    // 添加偏置
    concatenated.rowwise() += bias_.transpose();

    // 后处理MLP
    Eigen::MatrixXf output = concatenated * W_post_;
    output.rowwise() += b_post_.transpose();

    return apply_activation(output, activation_);
}

// ============================================================================
// GraphNorm 实现
// ============================================================================

GraphNorm::GraphNorm(int num_features, NormType type, float eps, float momentum)
    : num_features_(num_features), type_(type), eps_(eps), momentum_(momentum) {
    initialize_parameters();
}

void GraphNorm::initialize_parameters() {
    gamma_ = Eigen::VectorXf::Ones(num_features_);
    beta_ = Eigen::VectorXf::Zero(num_features_);
    running_mean_ = Eigen::VectorXf::Zero(num_features_);
    running_var_ = Eigen::VectorXf::Ones(num_features_);
}

Eigen::MatrixXf GraphNorm::forward(const Eigen::MatrixXf& features, bool training) {
    Eigen::MatrixXf normalized = features;

    switch (type_) {
        case NormType::BATCH_NORM: {
            Eigen::VectorXf mean = features.colwise().mean();
            Eigen::VectorXf var = ((features.rowwise() - mean.transpose()).array().square()
                                  .colwise().sum() / features.rows()).matrix();

            if (training) {
                running_mean_ = (1.0f - momentum_) * running_mean_ + momentum_ * mean;
                running_var_ = (1.0f - momentum_) * running_var_ + momentum_ * var;
            } else {
                mean = running_mean_;
                var = running_var_;
            }

            normalized = (features.rowwise() - mean.transpose()).array().rowwise() /
                        (var.array() + eps_).sqrt().transpose();
            break;
        }
        case NormType::LAYER_NORM: {
            for (int i = 0; i < features.rows(); ++i) {
                float mean = features.row(i).mean();
                float var = (features.row(i).array() - mean).square().mean();
                normalized.row(i) = (features.row(i).array() - mean) / std::sqrt(var + eps_);
            }
            break;
        }
        case NormType::INSTANCE_NORM: {
            for (int j = 0; j < features.cols(); ++j) {
                float mean = features.col(j).mean();
                float var = (features.col(j).array() - mean).square().mean();
                normalized.col(j) = (features.col(j).array() - mean) / std::sqrt(var + eps_);
            }
            break;
        }
        case NormType::GRAPH_NORM: {
            // 图归一化：对整个图的所有特征进行归一化
            float mean = features.mean();
            float var = (features.array() - mean).square().mean();
            normalized = (features.array() - mean) / std::sqrt(var + eps_);
            break;
        }
    }

    // 应用可学习参数
    normalized = normalized.array().rowwise() * gamma_.transpose().array();
    normalized.rowwise() += beta_.transpose();

    return normalized;
}

Eigen::MatrixXf GraphNorm::forward_graph(const Graph& graph,
                                         const Eigen::MatrixXf& features,
                                         bool training) {
    return forward(features, training);
}

// ============================================================================
// EdgeNorm 实现
// ============================================================================

EdgeNorm::EdgeNorm(int num_features, float eps)
    : num_features_(num_features), eps_(eps) {
    initialize_parameters();
}

void EdgeNorm::initialize_parameters() {
    gamma_ = Eigen::VectorXf::Ones(num_features_);
    beta_ = Eigen::VectorXf::Zero(num_features_);
}

Eigen::MatrixXf EdgeNorm::forward(const Graph& graph, const Eigen::MatrixXf& edge_features) {
    // 对每条边的特征进行归一化
    Eigen::MatrixXf normalized = edge_features;

    for (int i = 0; i < edge_features.rows(); ++i) {
        float mean = edge_features.row(i).mean();
        float var = (edge_features.row(i).array() - mean).square().mean();
        normalized.row(i) = (edge_features.row(i).array() - mean) / std::sqrt(var + eps_);
    }

    // 应用可学习参数
    normalized = normalized.array().rowwise() * gamma_.transpose().array();
    normalized.rowwise() += beta_.transpose();

    return normalized;
}

// ============================================================================
// GraphSizeNorm 实现
// ============================================================================

GraphSizeNorm::GraphSizeNorm(NormMode mode) : mode_(mode) {}

Eigen::MatrixXf GraphSizeNorm::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    float scale = 1.0f;

    switch (mode_) {
        case NormMode::NODE_COUNT:
            scale = 1.0f / static_cast<float>(graph.num_nodes);
            break;
        case NormMode::EDGE_COUNT:
            scale = 1.0f / static_cast<float>(graph.edges.size());
            break;
        case NormMode::SQRT_NODE_COUNT:
            scale = 1.0f / std::sqrt(static_cast<float>(graph.num_nodes));
            break;
    }

    return features * scale;
}

} // namespace gnn
} // namespace hala
