#include "spatiotemporal_gnn.hpp"
#include <random>
#include <cmath>
#include <algorithm>

namespace hala {
namespace gnn {

// ============================================================================
// STGCNBlock 实现
// ============================================================================

STGCNBlock::STGCNBlock(int in_channels, int spatial_channels, int out_channels,
                       int num_nodes, int kernel_size)
    : in_channels_(in_channels), spatial_channels_(spatial_channels),
      out_channels_(out_channels), num_nodes_(num_nodes), kernel_size_(kernel_size) {
    initialize_weights();
}

void STGCNBlock::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<float> dist(0.0f, 0.01f);

    // 第一个时间卷积层
    temporal_weights_.push_back(Eigen::MatrixXf(kernel_size_ * in_channels_, spatial_channels_));
    temporal_biases_.push_back(Eigen::VectorXf::Zero(spatial_channels_));

    // 空间卷积层
    spatial_weight_ = Eigen::MatrixXf(spatial_channels_, spatial_channels_);
    spatial_bias_ = Eigen::VectorXf::Zero(spatial_channels_);

    // 第二个时间卷积层
    temporal_weights_.push_back(Eigen::MatrixXf(kernel_size_ * spatial_channels_, out_channels_));
    temporal_biases_.push_back(Eigen::VectorXf::Zero(out_channels_));

    // 初始化权重
    for (auto& w : temporal_weights_) {
        for (int i = 0; i < w.rows(); ++i) {
            for (int j = 0; j < w.cols(); ++j) {
                w(i, j) = dist(gen);
            }
        }
    }

    for (int i = 0; i < spatial_weight_.rows(); ++i) {
        for (int j = 0; j < spatial_weight_.cols(); ++j) {
            spatial_weight_(i, j) = dist(gen);
        }
    }
}

Eigen::MatrixXf STGCNBlock::temporal_conv(const Eigen::MatrixXf& x, int layer) {
    // 简化的1D卷积实现
    int time_steps = x.cols() / in_channels_;
    int out_time = time_steps - kernel_size_ + 1;

    Eigen::MatrixXf output = Eigen::MatrixXf::Zero(x.rows(),
                                                   temporal_weights_[layer].cols() * out_time);

    for (int t = 0; t < out_time; ++t) {
        Eigen::MatrixXf window(x.rows(), kernel_size_ * in_channels_);
        for (int k = 0; k < kernel_size_; ++k) {
            window.middleCols(k * in_channels_, in_channels_) =
                x.middleCols((t + k) * in_channels_, in_channels_);
        }

        Eigen::MatrixXf conv_out = window * temporal_weights_[layer];
        conv_out.rowwise() += temporal_biases_[layer].transpose();
        output.middleCols(t * conv_out.cols(), conv_out.cols()) = conv_out;
    }

    return output;
}

Eigen::MatrixXf STGCNBlock::spatial_conv(const Graph& graph, const Eigen::MatrixXf& x) {
    // 计算归一化的邻接矩阵
    int n = graph.num_nodes;
    Eigen::MatrixXf A = Eigen::MatrixXf::Identity(n, n);

    for (const auto& edge : graph.edges) {
        A(edge.src, edge.dst) = edge.weight;
        if (!graph.directed) {
            A(edge.dst, edge.src) = edge.weight;
        }
    }

    // 度矩阵归一化
    Eigen::VectorXf degree = A.rowwise().sum();
    for (int i = 0; i < n; ++i) {
        if (degree(i) > 1e-6f) {
            A.row(i) /= std::sqrt(degree(i));
            A.col(i) /= std::sqrt(degree(i));
        }
    }

    // 图卷积
    Eigen::MatrixXf output = A * x * spatial_weight_;
    output.rowwise() += spatial_bias_.transpose();

    // ReLU激活
    output = output.cwiseMax(0.0f);

    return output;
}

Eigen::MatrixXf STGCNBlock::forward(const Graph& graph,
                                    const std::vector<Eigen::MatrixXf>& temporal_features) {
    // 将时间序列特征拼接
    Eigen::MatrixXf x(temporal_features[0].rows(),
                     temporal_features.size() * temporal_features[0].cols());
    for (size_t t = 0; t < temporal_features.size(); ++t) {
        x.middleCols(t * temporal_features[0].cols(), temporal_features[0].cols()) =
            temporal_features[t];
    }

    // 第一个时间卷积
    x = temporal_conv(x, 0);

    // 空间图卷积
    x = spatial_conv(graph, x);

    // 第二个时间卷积
    x = temporal_conv(x, 1);

    return x;
}

// ============================================================================
// STGCN 实现
// ============================================================================

STGCN::STGCN(int num_nodes, int num_features, int num_timesteps_input,
             int num_timesteps_output)
    : num_nodes_(num_nodes), num_features_(num_features),
      num_timesteps_input_(num_timesteps_input),
      num_timesteps_output_(num_timesteps_output) {
    initialize_weights();
}

void STGCN::initialize_weights() {
    // 创建两个STGCN块
    blocks_.push_back(std::make_shared<STGCNBlock>(num_features_, 64, 64, num_nodes_));
    blocks_.push_back(std::make_shared<STGCNBlock>(64, 128, 128, num_nodes_));

    // 输出层
    output_layer_ = Eigen::MatrixXf::Random(128, num_timesteps_output_);
}

Eigen::MatrixXf STGCN::predict(const Graph& graph,
                               const std::vector<Eigen::MatrixXf>& history) {
    Eigen::MatrixXf x = blocks_[0]->forward(graph, history);

    // 将输出重新组织为时间序列
    std::vector<Eigen::MatrixXf> intermediate;
    int time_steps = x.cols() / 64;
    for (int t = 0; t < time_steps; ++t) {
        intermediate.push_back(x.middleCols(t * 64, 64));
    }

    x = blocks_[1]->forward(graph, intermediate);

    // 全局平均池化并投影到输出维度
    Eigen::VectorXf pooled = x.rowwise().mean();
    Eigen::MatrixXf output = pooled * output_layer_.transpose();

    return output;
}

// ============================================================================
// DCRNNCell 实现
// ============================================================================

DCRNNCell::DCRNNCell(int num_nodes, int input_dim, int hidden_dim, int max_diffusion_step)
    : num_nodes_(num_nodes), input_dim_(input_dim), hidden_dim_(hidden_dim),
      max_diffusion_step_(max_diffusion_step) {
    initialize_weights();
}

void DCRNNCell::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float std = 0.01f;
    std::normal_distribution<float> dist(0.0f, std);

    auto init_matrix = [&](Eigen::MatrixXf& mat, int rows, int cols) {
        mat = Eigen::MatrixXf(rows, cols);
        for (int i = 0; i < rows; ++i) {
            for (int j = 0; j < cols; ++j) {
                mat(i, j) = dist(gen);
            }
        }
    };

    // 重置门
    init_matrix(W_r_, input_dim_, hidden_dim_);
    init_matrix(U_r_, hidden_dim_, hidden_dim_);
    b_r_ = Eigen::VectorXf::Zero(hidden_dim_);

    // 更新门
    init_matrix(W_u_, input_dim_, hidden_dim_);
    init_matrix(U_u_, hidden_dim_, hidden_dim_);
    b_u_ = Eigen::VectorXf::Zero(hidden_dim_);

    // 候选状态
    init_matrix(W_c_, input_dim_, hidden_dim_);
    init_matrix(U_c_, hidden_dim_, hidden_dim_);
    b_c_ = Eigen::VectorXf::Zero(hidden_dim_);
}

Eigen::MatrixXf DCRNNCell::diffusion_conv(const Graph& graph,
                                          const Eigen::MatrixXf& x,
                                          const Eigen::MatrixXf& weight) {
    // 构建转移矩阵
    int n = graph.num_nodes;
    Eigen::MatrixXf P = Eigen::MatrixXf::Zero(n, n);

    for (const auto& edge : graph.edges) {
        P(edge.src, edge.dst) = edge.weight;
    }

    // 行归一化
    for (int i = 0; i < n; ++i) {
        float row_sum = P.row(i).sum();
        if (row_sum > 1e-6f) {
            P.row(i) /= row_sum;
        }
    }

    // 扩散过程
    Eigen::MatrixXf output = x * weight;
    Eigen::MatrixXf diffused = x;

    for (int k = 0; k < max_diffusion_step_; ++k) {
        diffused = P * diffused;
        output += diffused * weight;
    }

    return output;
}

Eigen::MatrixXf DCRNNCell::forward(const Graph& graph,
                                   const Eigen::MatrixXf& input,
                                   const Eigen::MatrixXf& hidden_state) {
    // 重置门
    Eigen::MatrixXf r = diffusion_conv(graph, input, W_r_) +
                       diffusion_conv(graph, hidden_state, U_r_);
    r.rowwise() += b_r_.transpose();
    r = (1.0f / (1.0f + (-r.array()).exp())).matrix();  // Sigmoid

    // 更新门
    Eigen::MatrixXf u = diffusion_conv(graph, input, W_u_) +
                       diffusion_conv(graph, hidden_state, U_u_);
    u.rowwise() += b_u_.transpose();
    u = (1.0f / (1.0f + (-u.array()).exp())).matrix();  // Sigmoid

    // 候选状态
    Eigen::MatrixXf c = diffusion_conv(graph, input, W_c_) +
                       diffusion_conv(graph, r.cwiseProduct(hidden_state), U_c_);
    c.rowwise() += b_c_.transpose();
    c = c.array().tanh().matrix();

    // 新状态
    Eigen::MatrixXf new_h = u.cwiseProduct(hidden_state) +
                           (1.0f - u.array()).matrix().cwiseProduct(c);

    return new_h;
}

// ============================================================================
// DCRNN 实现
// ============================================================================

DCRNN::DCRNN(int num_nodes, int input_dim, int hidden_dim, int num_layers, int horizon)
    : num_nodes_(num_nodes), input_dim_(input_dim), hidden_dim_(hidden_dim),
      num_layers_(num_layers), horizon_(horizon) {
    initialize_weights();
}

void DCRNN::initialize_weights() {
    // 编码器
    for (int i = 0; i < num_layers_; ++i) {
        int in_dim = (i == 0) ? input_dim_ : hidden_dim_;
        encoder_cells_.push_back(
            std::make_shared<DCRNNCell>(num_nodes_, in_dim, hidden_dim_));
    }

    // 解码器
    for (int i = 0; i < num_layers_; ++i) {
        decoder_cells_.push_back(
            std::make_shared<DCRNNCell>(num_nodes_, hidden_dim_, hidden_dim_));
    }

    // 输出投影
    output_projection_ = Eigen::MatrixXf::Random(hidden_dim_, input_dim_);
}

Eigen::MatrixXf DCRNN::forward(const Graph& graph,
                               const std::vector<Eigen::MatrixXf>& inputs) {
    // 编码器
    std::vector<Eigen::MatrixXf> hidden_states(num_layers_);
    for (int i = 0; i < num_layers_; ++i) {
        hidden_states[i] = Eigen::MatrixXf::Zero(num_nodes_, hidden_dim_);
    }

    for (const auto& input : inputs) {
        Eigen::MatrixXf x = input;
        for (int i = 0; i < num_layers_; ++i) {
            hidden_states[i] = encoder_cells_[i]->forward(graph, x, hidden_states[i]);
            x = hidden_states[i];
        }
    }

    // 解码器
    std::vector<Eigen::MatrixXf> outputs;
    Eigen::MatrixXf decoder_input = Eigen::MatrixXf::Zero(num_nodes_, hidden_dim_);

    for (int t = 0; t < horizon_; ++t) {
        Eigen::MatrixXf x = decoder_input;
        for (int i = 0; i < num_layers_; ++i) {
            hidden_states[i] = decoder_cells_[i]->forward(graph, x, hidden_states[i]);
            x = hidden_states[i];
        }

        // 投影到输出空间
        Eigen::MatrixXf output = x * output_projection_;
        outputs.push_back(output);
        decoder_input = x;
    }

    // 拼接输出
    Eigen::MatrixXf result(num_nodes_, horizon_ * input_dim_);
    for (int t = 0; t < horizon_; ++t) {
        result.middleCols(t * input_dim_, input_dim_) = outputs[t];
    }

    return result;
}

// ============================================================================
// GraphWaveNet 实现
// ============================================================================

GraphWaveNet::GraphWaveNet(int num_nodes, int in_dim, int residual_channels,
                           int dilation_channels, int skip_channels, int end_channels,
                           int num_layers, int kernel_size)
    : num_nodes_(num_nodes), in_dim_(in_dim), residual_channels_(residual_channels),
      dilation_channels_(dilation_channels), skip_channels_(skip_channels),
      end_channels_(end_channels), num_layers_(num_layers), kernel_size_(kernel_size) {
    initialize_weights();
}

void GraphWaveNet::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<float> dist(0.0f, 0.01f);

    // 自适应图学习
    source_embeddings_ = Eigen::MatrixXf::Random(num_nodes_, 10);
    target_embeddings_ = Eigen::MatrixXf::Random(10, num_nodes_);

    // 时间卷积层
    for (int i = 0; i < num_layers_; ++i) {
        filter_convs_.push_back(Eigen::MatrixXf::Random(residual_channels_, dilation_channels_));
        gate_convs_.push_back(Eigen::MatrixXf::Random(residual_channels_, dilation_channels_));
        graph_convs_.push_back(Eigen::MatrixXf::Random(dilation_channels_, residual_channels_));
        residual_convs_.push_back(Eigen::MatrixXf::Random(dilation_channels_, residual_channels_));
        skip_convs_.push_back(Eigen::MatrixXf::Random(dilation_channels_, skip_channels_));
    }

    // 输出层
    end_conv_1_ = Eigen::MatrixXf::Random(skip_channels_, end_channels_);
    end_conv_2_ = Eigen::MatrixXf::Random(end_channels_, in_dim_);
}

Eigen::MatrixXf GraphWaveNet::learn_adaptive_graph() {
    // 学习自适应邻接矩阵
    Eigen::MatrixXf adj = source_embeddings_ * target_embeddings_;

    // Softmax归一化
    for (int i = 0; i < adj.rows(); ++i) {
        float max_val = adj.row(i).maxCoeff();
        adj.row(i) = (adj.row(i).array() - max_val).exp();
        float sum = adj.row(i).sum();
        adj.row(i) /= sum;
    }

    return adj;
}

Eigen::MatrixXf GraphWaveNet::graph_conv(const Eigen::MatrixXf& adj,
                                         const Eigen::MatrixXf& x,
                                         const Eigen::MatrixXf& weight) {
    return adj * x * weight;
}

Eigen::MatrixXf GraphWaveNet::forward(const Graph& graph,
                                      const std::vector<Eigen::MatrixXf>& inputs) {
    // 学习自适应图
    Eigen::MatrixXf adaptive_adj = learn_adaptive_graph();

    // 拼接输入
    Eigen::MatrixXf x(inputs[0].rows(), inputs.size() * inputs[0].cols());
    for (size_t t = 0; t < inputs.size(); ++t) {
        x.middleCols(t * inputs[0].cols(), inputs[0].cols()) = inputs[t];
    }

    Eigen::MatrixXf skip_sum = Eigen::MatrixXf::Zero(x.rows(), skip_channels_);

    // WaveNet层
    for (int i = 0; i < num_layers_; ++i) {
        int dilation = std::pow(2, i);

        // 扩张卷积（简化版）
        Eigen::MatrixXf filter = x * filter_convs_[i];
        Eigen::MatrixXf gate = x * gate_convs_[i];

        filter = filter.array().tanh().matrix();
        gate = (1.0f / (1.0f + (-gate.array()).exp())).matrix();

        Eigen::MatrixXf gated = filter.cwiseProduct(gate);

        // 图卷积
        gated = graph_conv(adaptive_adj, gated, graph_convs_[i]);

        // 跳跃连接
        Eigen::MatrixXf skip = gated * skip_convs_[i];
        skip_sum += skip;

        // 残差连接
        x = (gated * residual_convs_[i]) + x;
    }

    // 输出层
    Eigen::MatrixXf output = skip_sum * end_conv_1_;
    output = output.array().cwiseMax(0.0f);  // ReLU
    output = output * end_conv_2_;

    return output;
}

// ============================================================================
// 注意力机制实现
// ============================================================================

TemporalAttention::TemporalAttention(int num_nodes, int num_features, int num_timesteps)
    : num_nodes_(num_nodes), num_features_(num_features), num_timesteps_(num_timesteps) {
    initialize_weights();
}

void TemporalAttention::initialize_weights() {
    W_q_ = Eigen::MatrixXf::Random(num_features_, num_features_);
    W_k_ = Eigen::MatrixXf::Random(num_features_, num_features_);
    W_v_ = Eigen::MatrixXf::Random(num_features_, num_features_);
    b_q_ = Eigen::VectorXf::Zero(num_features_);
    b_k_ = Eigen::VectorXf::Zero(num_features_);
    b_v_ = Eigen::VectorXf::Zero(num_features_);
}

Eigen::MatrixXf TemporalAttention::forward(const std::vector<Eigen::MatrixXf>& temporal_features) {
    // 简化的时间注意力实现
    int T = temporal_features.size();
    Eigen::MatrixXf output = Eigen::MatrixXf::Zero(temporal_features[0].rows(),
                                                   temporal_features[0].cols());

    for (const auto& feat : temporal_features) {
        output += feat;
    }

    return output / static_cast<float>(T);
}

SpatialAttention::SpatialAttention(int num_nodes, int num_features)
    : num_nodes_(num_nodes), num_features_(num_features) {
    initialize_weights();
}

void SpatialAttention::initialize_weights() {
    W_s1_ = Eigen::MatrixXf::Random(num_features_, num_features_);
    W_s2_ = Eigen::MatrixXf::Random(num_features_, num_features_);
    W_s3_ = Eigen::MatrixXf::Random(num_features_, num_features_);
    b_s_ = Eigen::VectorXf::Zero(num_features_);
}

Eigen::MatrixXf SpatialAttention::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    // 简化的空间注意力
    return features * W_s1_;
}

SpatioTemporalAttention::SpatioTemporalAttention(int num_nodes, int num_features, int num_timesteps)
    : temporal_attention_(std::make_shared<TemporalAttention>(num_nodes, num_features, num_timesteps)),
      spatial_attention_(std::make_shared<SpatialAttention>(num_nodes, num_features)) {
}

void SpatioTemporalAttention::initialize_weights() {
    temporal_attention_->initialize_weights();
    spatial_attention_->initialize_weights();
}

Eigen::MatrixXf SpatioTemporalAttention::forward(const Graph& graph,
                                                 const std::vector<Eigen::MatrixXf>& temporal_features) {
    Eigen::MatrixXf temporal_out = temporal_attention_->forward(temporal_features);
    return spatial_attention_->forward(graph, temporal_out);
}

} // namespace gnn
} // namespace hala
