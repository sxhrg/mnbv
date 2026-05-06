#pragma once

#include "gnn_layers.hpp"
#include "graph_structure.hpp"
#include <Eigen/Dense>
#include <vector>

namespace hala {
namespace gnn {

/**
 * @brief 切比雪夫图卷积网络（ChebNet）
 *
 * 使用切比雪夫多项式近似图卷积，避免计算图拉普拉斯矩阵的特征分解
 * 参考: Defferrard et al. "Convolutional Neural Networks on Graphs with Fast Localized Spectral Filtering"
 */
class ChebNetLayer : public GNNLayer {
public:
    /**
     * @param in_features 输入特征维度
     * @param out_features 输出特征维度
     * @param K 切比雪夫多项式的阶数
     * @param activation 激活函数
     * @param use_bias 是否使用偏置
     */
    ChebNetLayer(int in_features, int out_features, int K = 3,
                 Activation activation = Activation::RELU, bool use_bias = true);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features) override;
    int output_dim() const override { return out_features_; }

    void initialize_weights();

private:
    // 计算归一化的拉普拉斯矩阵
    Eigen::MatrixXf compute_normalized_laplacian(const Graph& graph);

    // 计算切比雪夫多项式
    std::vector<Eigen::MatrixXf> compute_chebyshev_polynomials(
        const Eigen::MatrixXf& L_norm, const Eigen::MatrixXf& features);

    int in_features_;
    int out_features_;
    int K_;  // 切比雪夫多项式阶数
    Activation activation_;
    bool use_bias_;

    // 每个切比雪夫多项式的权重矩阵
    std::vector<Eigen::MatrixXf> weights_;
    Eigen::VectorXf bias_;
};

/**
 * @brief 多层ChebNet网络
 */
class ChebNet {
public:
    ChebNet(int input_dim, const std::vector<int>& hidden_dims, int output_dim, int K = 3);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
    void initialize_weights();

private:
    std::vector<std::shared_ptr<ChebNetLayer>> layers_;
    int K_;
};

} // namespace gnn
} // namespace hala
