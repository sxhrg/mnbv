#pragma once

#include "gnn_layers.hpp"
#include "graph_structure.hpp"
#include <Eigen/Dense>
#include <vector>
#include <memory>

namespace hala {
namespace gnn {

/**
 * @brief 时空图卷积网络（Spatio-Temporal Graph Convolutional Network, STGCN）
 *
 * 结合时间卷积和图卷积，用于交通预测等时空数据
 * 参考: Yu et al. "Spatio-Temporal Graph Convolutional Networks"
 */
class STGCNBlock {
public:
    STGCNBlock(int in_channels, int spatial_channels, int out_channels,
               int num_nodes, int kernel_size = 3);

    // 输入: [batch_size, num_nodes, in_channels, time_steps]
    // 输出: [batch_size, num_nodes, out_channels, time_steps - 2*(kernel_size-1)]
    Eigen::MatrixXf forward(const Graph& graph,
                           const std::vector<Eigen::MatrixXf>& temporal_features);

    void initialize_weights();

private:
    // 时间卷积
    Eigen::MatrixXf temporal_conv(const Eigen::MatrixXf& x, int layer);

    // 空间图卷积
    Eigen::MatrixXf spatial_conv(const Graph& graph, const Eigen::MatrixXf& x);

    int in_channels_;
    int spatial_channels_;
    int out_channels_;
    int num_nodes_;
    int kernel_size_;

    // 时间卷积层权重
    std::vector<Eigen::MatrixXf> temporal_weights_;
    std::vector<Eigen::VectorXf> temporal_biases_;

    // 空间卷积层权重
    Eigen::MatrixXf spatial_weight_;
    Eigen::VectorXf spatial_bias_;

    // 输出层权重
    Eigen::MatrixXf output_weight_;
    Eigen::VectorXf output_bias_;
};

class STGCN {
public:
    STGCN(int num_nodes, int num_features, int num_timesteps_input,
          int num_timesteps_output);

    // 预测未来时间步
    Eigen::MatrixXf predict(const Graph& graph,
                           const std::vector<Eigen::MatrixXf>& history);

    void initialize_weights();

private:
    int num_nodes_;
    int num_features_;
    int num_timesteps_input_;
    int num_timesteps_output_;

    std::vector<std::shared_ptr<STGCNBlock>> blocks_;
    Eigen::MatrixXf output_layer_;
};

/**
 * @brief 扩散卷积循环神经网络（Diffusion Convolutional Recurrent Neural Network, DCRNN）
 *
 * 使用扩散卷积和GRU，捕捉时空依赖关系
 * 参考: Li et al. "Diffusion Convolutional Recurrent Neural Network"
 */
class DCRNNCell {
public:
    DCRNNCell(int num_nodes, int input_dim, int hidden_dim, int max_diffusion_step = 2);

    // GRU单元的前向传播
    Eigen::MatrixXf forward(const Graph& graph,
                           const Eigen::MatrixXf& input,
                           const Eigen::MatrixXf& hidden_state);

    void initialize_weights();

private:
    // 扩散卷积
    Eigen::MatrixXf diffusion_conv(const Graph& graph,
                                   const Eigen::MatrixXf& x,
                                   const Eigen::MatrixXf& weight);

    int num_nodes_;
    int input_dim_;
    int hidden_dim_;
    int max_diffusion_step_;

    // GRU门控权重
    Eigen::MatrixXf W_r_, U_r_;  // 重置门
    Eigen::MatrixXf W_u_, U_u_;  // 更新门
    Eigen::MatrixXf W_c_, U_c_;  // 候选状态
    Eigen::VectorXf b_r_, b_u_, b_c_;
};

class DCRNN {
public:
    DCRNN(int num_nodes, int input_dim, int hidden_dim,
          int num_layers, int horizon);

    // 编码器-解码器架构
    Eigen::MatrixXf forward(const Graph& graph,
                           const std::vector<Eigen::MatrixXf>& inputs);

    void initialize_weights();

private:
    int num_nodes_;
    int input_dim_;
    int hidden_dim_;
    int num_layers_;
    int horizon_;  // 预测时间步数

    std::vector<std::shared_ptr<DCRNNCell>> encoder_cells_;
    std::vector<std::shared_ptr<DCRNNCell>> decoder_cells_;

    Eigen::MatrixXf output_projection_;
};

/**
 * @brief Graph WaveNet
 *
 * 结合自适应图学习和时间卷积网络
 * 参考: Wu et al. "Graph WaveNet for Deep Spatial-Temporal Graph Modeling"
 */
class GraphWaveNet {
public:
    GraphWaveNet(int num_nodes, int in_dim, int residual_channels,
                 int dilation_channels, int skip_channels, int end_channels,
                 int num_layers, int kernel_size = 2);

    Eigen::MatrixXf forward(const Graph& graph,
                           const std::vector<Eigen::MatrixXf>& inputs);

    void initialize_weights();

private:
    // 自适应邻接矩阵学习
    Eigen::MatrixXf learn_adaptive_graph();

    // 扩张因果卷积
    Eigen::MatrixXf dilated_causal_conv(const Eigen::MatrixXf& x,
                                        int layer, int dilation);

    // 图卷积
    Eigen::MatrixXf graph_conv(const Eigen::MatrixXf& adj,
                              const Eigen::MatrixXf& x,
                              const Eigen::MatrixXf& weight);

    int num_nodes_;
    int in_dim_;
    int residual_channels_;
    int dilation_channels_;
    int skip_channels_;
    int end_channels_;
    int num_layers_;
    int kernel_size_;

    // 自适应图学习参数
    Eigen::MatrixXf source_embeddings_;
    Eigen::MatrixXf target_embeddings_;

    // 时间卷积层
    std::vector<Eigen::MatrixXf> filter_convs_;
    std::vector<Eigen::MatrixXf> gate_convs_;

    // 图卷积层
    std::vector<Eigen::MatrixXf> graph_convs_;

    // 残差和跳跃连接
    std::vector<Eigen::MatrixXf> residual_convs_;
    std::vector<Eigen::MatrixXf> skip_convs_;

    // 输出层
    Eigen::MatrixXf end_conv_1_;
    Eigen::MatrixXf end_conv_2_;
};

/**
 * @brief 时间注意力层
 */
class TemporalAttention {
public:
    TemporalAttention(int num_nodes, int num_features, int num_timesteps);

    // 计算时间注意力权重
    Eigen::MatrixXf forward(const std::vector<Eigen::MatrixXf>& temporal_features);

    void initialize_weights();

private:
    int num_nodes_;
    int num_features_;
    int num_timesteps_;

    Eigen::MatrixXf W_q_, W_k_, W_v_;
    Eigen::VectorXf b_q_, b_k_, b_v_;
};

/**
 * @brief 空间注意力层
 */
class SpatialAttention {
public:
    SpatialAttention(int num_nodes, int num_features);

    // 计算空间注意力权重
    Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);

    void initialize_weights();

private:
    int num_nodes_;
    int num_features_;

    Eigen::MatrixXf W_s1_, W_s2_, W_s3_;
    Eigen::VectorXf b_s_;
};

/**
 * @brief 时空注意力网络
 */
class SpatioTemporalAttention {
public:
    SpatioTemporalAttention(int num_nodes, int num_features, int num_timesteps);

    Eigen::MatrixXf forward(const Graph& graph,
                           const std::vector<Eigen::MatrixXf>& temporal_features);

    void initialize_weights();

private:
    std::shared_ptr<TemporalAttention> temporal_attention_;
    std::shared_ptr<SpatialAttention> spatial_attention_;
};

} // namespace gnn
} // namespace hala
