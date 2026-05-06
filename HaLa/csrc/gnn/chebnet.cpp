#include "chebnet.hpp"
#include <cmath>
#include <random>
#include <algorithm>

namespace hala {
namespace gnn {

ChebNetLayer::ChebNetLayer(int in_features, int out_features, int K,
                           Activation activation, bool use_bias)
    : in_features_(in_features), out_features_(out_features), K_(K),
      activation_(activation), use_bias_(use_bias) {
    initialize_weights();
}

void ChebNetLayer::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());

    // Xavier初始化
    float std = std::sqrt(2.0f / (in_features_ + out_features_));
    std::normal_distribution<float> dist(0.0f, std);

    // 为每个切比雪夫多项式初始化权重
    weights_.resize(K_);
    for (int k = 0; k < K_; ++k) {
        weights_[k] = Eigen::MatrixXf(in_features_, out_features_);
        for (int i = 0; i < in_features_; ++i) {
            for (int j = 0; j < out_features_; ++j) {
                weights_[k](i, j) = dist(gen);
            }
        }
    }

    if (use_bias_) {
        bias_ = Eigen::VectorXf::Zero(out_features_);
    }
}

Eigen::MatrixXf ChebNetLayer::compute_normalized_laplacian(const Graph& graph) {
    int n = graph.num_nodes;
    Eigen::MatrixXf A = Eigen::MatrixXf::Zero(n, n);

    // 构建邻接矩阵
    for (const auto& edge : graph.edges) {
        A(edge.src, edge.dst) = edge.weight;
        if (!graph.directed) {
            A(edge.dst, edge.src) = edge.weight;
        }
    }

    // 计算度矩阵
    Eigen::VectorXf degree = A.rowwise().sum();

    // 计算D^{-1/2}
    Eigen::VectorXf D_inv_sqrt = Eigen::VectorXf::Zero(n);
    for (int i = 0; i < n; ++i) {
        if (degree(i) > 1e-6f) {
            D_inv_sqrt(i) = 1.0f / std::sqrt(degree(i));
        }
    }

    // L_norm = I - D^{-1/2} A D^{-1/2}
    Eigen::MatrixXf L_norm = Eigen::MatrixXf::Identity(n, n);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            L_norm(i, j) -= D_inv_sqrt(i) * A(i, j) * D_inv_sqrt(j);
        }
    }

    // 重新缩放到[-1, 1]
    // L_scaled = 2 * L_norm / lambda_max - I
    // 简化：假设lambda_max = 2
    L_norm = L_norm - Eigen::MatrixXf::Identity(n, n);

    return L_norm;
}

std::vector<Eigen::MatrixXf> ChebNetLayer::compute_chebyshev_polynomials(
    const Eigen::MatrixXf& L_norm, const Eigen::MatrixXf& features) {

    std::vector<Eigen::MatrixXf> T_k;
    T_k.reserve(K_);

    // T_0(L) = I
    T_k.push_back(features);

    if (K_ > 1) {
        // T_1(L) = L
        T_k.push_back(L_norm * features);
    }

    // T_k(L) = 2 * L * T_{k-1}(L) - T_{k-2}(L)
    for (int k = 2; k < K_; ++k) {
        Eigen::MatrixXf T_new = 2.0f * L_norm * T_k[k-1] - T_k[k-2];
        T_k.push_back(T_new);
    }

    return T_k;
}

Eigen::MatrixXf ChebNetLayer::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    // 计算归一化拉普拉斯矩阵
    Eigen::MatrixXf L_norm = compute_normalized_laplacian(graph);

    // 计算切比雪夫多项式
    std::vector<Eigen::MatrixXf> T_k = compute_chebyshev_polynomials(L_norm, features);

    // 聚合所有切比雪夫多项式
    Eigen::MatrixXf output = Eigen::MatrixXf::Zero(features.rows(), out_features_);

    for (int k = 0; k < K_; ++k) {
        output += T_k[k] * weights_[k];
    }

    // 添加偏置
    if (use_bias_) {
        output.rowwise() += bias_.transpose();
    }

    // 应用激活函数
    return apply_activation(output, activation_);
}

// ChebNet多层网络实现
ChebNet::ChebNet(int input_dim, const std::vector<int>& hidden_dims, int output_dim, int K)
    : K_(K) {

    // 输入层
    layers_.push_back(std::make_shared<ChebNetLayer>(input_dim, hidden_dims[0], K));

    // 隐藏层
    for (size_t i = 1; i < hidden_dims.size(); ++i) {
        layers_.push_back(std::make_shared<ChebNetLayer>(hidden_dims[i-1], hidden_dims[i], K));
    }

    // 输出层
    layers_.push_back(std::make_shared<ChebNetLayer>(
        hidden_dims.back(), output_dim, K, Activation::NONE));
}

void ChebNet::initialize_weights() {
    for (auto& layer : layers_) {
        layer->initialize_weights();
    }
}

Eigen::MatrixXf ChebNet::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    Eigen::MatrixXf x = features;
    for (auto& layer : layers_) {
        x = layer->forward(graph, x);
    }
    return x;
}

} // namespace gnn
} // namespace hala
