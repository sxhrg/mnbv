#pragma once

#include "gnn_layers.hpp"
#include "graph_structure.hpp"
#include <Eigen/Dense>
#include <memory>

namespace hala {
namespace gnn {

/**
 * @brief 门控图卷积网络（Gated GCN）
 *
 * 使用门控机制控制信息流，提高模型表达能力
 * 参考: Bresson & Laurent "Residual Gated Graph ConvNets"
 */
class GatedGCNLayer : public GNNLayer {
public:
    GatedGCNLayer(int in_features, int out_features,
                  Activation activation = Activation::RELU,
                  bool use_residual = true, float dropout = 0.0f);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features) override;
    int output_dim() const override { return out_features_; }

    void initialize_weights();

private:
    // 计算边的门控值
    Eigen::MatrixXf compute_edge_gates(const Graph& graph,
                                       const Eigen::MatrixXf& node_features);

    int in_features_;
    int out_features_;
    Activation activation_;
    bool use_residual_;
    float dropout_;

    // 节点特征变换
    Eigen::MatrixXf W_node_;
    Eigen::VectorXf b_node_;

    // 边门控机制
    Eigen::MatrixXf W_gate_;
    Eigen::VectorXf b_gate_;

    // 残差连接
    Eigen::MatrixXf W_residual_;
};

/**
 * @brief 主成分聚合网络（Principal Neighbourhood Aggregation, PNA）
 *
 * 使用多种聚合器和缩放器的组合，提高表达能力
 * 参考: Corso et al. "Principal Neighbourhood Aggregation for Graph Nets"
 */
class PNALayer : public GNNLayer {
public:
    enum class Aggregator {
        MEAN,
        MAX,
        MIN,
        STD,
        SUM
    };

    enum class Scaler {
        IDENTITY,
        AMPLIFICATION,
        ATTENUATION,
        LINEAR
    };

    PNALayer(int in_features, int out_features,
             const std::vector<Aggregator>& aggregators = {
                 Aggregator::MEAN, Aggregator::MAX, Aggregator::MIN, Aggregator::STD
             },
             const std::vector<Scaler>& scalers = {
                 Scaler::IDENTITY, Scaler::AMPLIFICATION, Scaler::ATTENUATION
             },
             float avg_degree = 1.0f,
             Activation activation = Activation::RELU);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features) override;
    int output_dim() const override { return out_features_; }

    void initialize_weights();

private:
    // 应用单个聚合器
    Eigen::MatrixXf apply_aggregator(const Graph& graph,
                                     const Eigen::MatrixXf& features,
                                     Aggregator agg);

    // 应用单个缩放器
    Eigen::MatrixXf apply_scaler(const Eigen::MatrixXf& aggregated,
                                 const std::vector<int>& degrees,
                                 Scaler scaler);

    int in_features_;
    int out_features_;
    std::vector<Aggregator> aggregators_;
    std::vector<Scaler> scalers_;
    float avg_degree_;
    Activation activation_;

    // 每个聚合器-缩放器组合的权重
    std::vector<Eigen::MatrixXf> weights_;
    Eigen::VectorXf bias_;

    // 后处理MLP
    Eigen::MatrixXf W_post_;
    Eigen::VectorXf b_post_;
};

/**
 * @brief 图归一化层
 */
class GraphNorm {
public:
    enum class NormType {
        BATCH_NORM,      // 批归一化
        LAYER_NORM,      // 层归一化
        INSTANCE_NORM,   // 实例归一化
        GRAPH_NORM       // 图归一化
    };

    GraphNorm(int num_features, NormType type = NormType::BATCH_NORM,
              float eps = 1e-5f, float momentum = 0.1f);

    Eigen::MatrixXf forward(const Eigen::MatrixXf& features, bool training = true);
    Eigen::MatrixXf forward_graph(const Graph& graph, const Eigen::MatrixXf& features,
                                  bool training = true);

    void initialize_parameters();

private:
    int num_features_;
    NormType type_;
    float eps_;
    float momentum_;

    // 可学习参数
    Eigen::VectorXf gamma_;  // 缩放
    Eigen::VectorXf beta_;   // 偏移

    // 运行时统计（用于批归一化）
    Eigen::VectorXf running_mean_;
    Eigen::VectorXf running_var_;
};

/**
 * @brief 边归一化层
 */
class EdgeNorm {
public:
    EdgeNorm(int num_features, float eps = 1e-5f);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& edge_features);
    void initialize_parameters();

private:
    int num_features_;
    float eps_;

    Eigen::VectorXf gamma_;
    Eigen::VectorXf beta_;
};

/**
 * @brief 图大小归一化
 *
 * 根据图的大小调整特征，使不同大小的图具有可比性
 */
class GraphSizeNorm {
public:
    enum class NormMode {
        NODE_COUNT,      // 按节点数归一化
        EDGE_COUNT,      // 按边数归一化
        SQRT_NODE_COUNT  // 按节点数平方根归一化
    };

    GraphSizeNorm(NormMode mode = NormMode::SQRT_NODE_COUNT);

    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);

private:
    NormMode mode_;
};

} // namespace gnn
} // namespace hala
