#include "advanced_gnn.hpp"
#include <random>
#include <cmath>
#include <algorithm>

namespace hala {
namespace gnn {

// GraphTransformerLayer实现
GraphTransformerLayer::GraphTransformerLayer(int d_model, int num_heads, int d_ff,
                                           float dropout, Activation activation)
    : d_model_(d_model), num_heads_(num_heads), d_ff_(d_ff),
      dropout_(dropout), activation_(activation) {
    initialize_weights();
}

void GraphTransformerLayer::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = std::sqrt(2.0f / d_model_);
    std::normal_distribution<float> dist(0.0f, stddev);

    int d_k = d_model_ / num_heads_;

    // Multi-head attention weights
    W_q_.resize(num_heads_);
    W_k_.resize(num_heads_);
    W_v_.resize(num_heads_);

    for (int h = 0; h < num_heads_; ++h) {
        W_q_[h].resize(d_model_, d_k);
        W_k_[h].resize(d_model_, d_k);
        W_v_[h].resize(d_model_, d_k);

        for (int i = 0; i < d_model_; ++i) {
            for (int j = 0; j < d_k; ++j) {
                W_q_[h](i, j) = dist(gen);
                W_k_[h](i, j) = dist(gen);
                W_v_[h](i, j) = dist(gen);
            }
        }
    }

    W_o_.resize(d_model_, d_model_);
    for (int i = 0; i < d_model_; ++i) {
        for (int j = 0; j < d_model_; ++j) {
            W_o_(i, j) = dist(gen);
        }
    }

    // Feed-forward weights
    W_ff1_.resize(d_model_, d_ff_);
    W_ff2_.resize(d_ff_, d_model_);
    b_ff1_.resize(d_ff_);
    b_ff2_.resize(d_model_);

    for (int i = 0; i < W_ff1_.rows(); ++i) {
        for (int j = 0; j < W_ff1_.cols(); ++j) {
            W_ff1_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < W_ff2_.rows(); ++i) {
        for (int j = 0; j < W_ff2_.cols(); ++j) {
            W_ff2_(i, j) = dist(gen);
        }
    }

    b_ff1_.setZero();
    b_ff2_.setZero();

    // Layer norm parameters
    gamma1_.resize(d_model_);
    beta1_.resize(d_model_);
    gamma2_.resize(d_model_);
    beta2_.resize(d_model_);

    gamma1_.setOnes();
    beta1_.setZero();
    gamma2_.setOnes();
    beta2_.setZero();
}

Eigen::MatrixXf GraphTransformerLayer::layer_norm(const Eigen::MatrixXf& x) {
    Eigen::MatrixXf normalized = x;
    for (int i = 0; i < x.rows(); ++i) {
        float mean = x.row(i).mean();
        float var = (x.row(i).array() - mean).square().mean();
        normalized.row(i) = (x.row(i).array() - mean) / std::sqrt(var + 1e-6f);
    }
    return normalized;
}

Eigen::MatrixXf GraphTransformerLayer::multi_head_attention(const Eigen::MatrixXf& Q,
                                                            const Eigen::MatrixXf& K,
                                                            const Eigen::MatrixXf& V,
                                                            const Eigen::MatrixXf& mask) {
    int n = Q.rows();
    int d_k = d_model_ / num_heads_;
    std::vector<Eigen::MatrixXf> head_outputs;

    for (int h = 0; h < num_heads_; ++h) {
        Eigen::MatrixXf Q_h = Q * W_q_[h];
        Eigen::MatrixXf K_h = K * W_k_[h];
        Eigen::MatrixXf V_h = V * W_v_[h];

        // Scaled dot-product attention
        Eigen::MatrixXf scores = (Q_h * K_h.transpose()) / std::sqrt(d_k);

        // Apply mask
        if (mask.size() > 0) {
            scores = scores.cwiseProduct(mask);
        }

        // Softmax
        for (int i = 0; i < scores.rows(); ++i) {
            float max_score = scores.row(i).maxCoeff();
            Eigen::VectorXf exp_scores = (scores.row(i).array() - max_score).exp();
            float sum_exp = exp_scores.sum();
            scores.row(i) = exp_scores / sum_exp;
        }

        Eigen::MatrixXf attention_output = scores * V_h;
        head_outputs.push_back(attention_output);
    }

    // Concatenate heads
    Eigen::MatrixXf concat(n, d_model_);
    for (int h = 0; h < num_heads_; ++h) {
        int d_k = d_model_ / num_heads_;
        concat.block(0, h * d_k, n, d_k) = head_outputs[h];
    }

    return concat * W_o_;
}

Eigen::MatrixXf GraphTransformerLayer::feed_forward(const Eigen::MatrixXf& x) {
    Eigen::MatrixXf hidden = x * W_ff1_;
    hidden.rowwise() += b_ff1_.transpose();
    hidden = apply_activation(hidden, activation_);

    Eigen::MatrixXf output = hidden * W_ff2_;
    output.rowwise() += b_ff2_.transpose();

    return output;
}

Eigen::MatrixXf GraphTransformerLayer::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    Eigen::MatrixXf mask = graph.get_adjacency_matrix();

    // Multi-head attention with residual connection
    Eigen::MatrixXf attn_output = multi_head_attention(features, features, features, mask);
    Eigen::MatrixXf x = layer_norm(features + attn_output);

    // Feed-forward with residual connection
    Eigen::MatrixXf ff_output = feed_forward(x);
    x = layer_norm(x + ff_output);

    return x;
}

// GraphGenerator实现
GraphGenerator::GraphGenerator(int latent_dim, int max_nodes, int node_features)
    : latent_dim_(latent_dim), max_nodes_(max_nodes), node_features_(node_features) {
    initialize_weights();
}

void GraphGenerator::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    int hidden_dim = 256;

    gen_weight1_.resize(latent_dim_, hidden_dim);
    gen_weight2_.resize(hidden_dim, hidden_dim);
    for (int i = 0; i < gen_weight1_.rows(); ++i) {
        for (int j = 0; j < gen_weight1_.cols(); ++j) {
            gen_weight1_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < gen_weight2_.rows(); ++i) {
        for (int j = 0; j < gen_weight2_.cols(); ++j) {
            gen_weight2_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < gen_weight3_.rows(); ++i) {
        for (int j = 0; j < gen_weight3_.cols(); ++j) {
            gen_weight3_(i, j) = dist(gen);
        }
    }

    gen_bias1_.resize(hidden_dim);
    gen_bias2_.resize(hidden_dim);
    gen_bias3_.resize(max_nodes_ * node_features_);

    gen_bias1_.setZero();
    gen_bias2_.setZero();
    gen_bias3_.setZero();

    // Initialize encoder layers
    encoder_layers_.push_back(std::make_shared<GCNLayer>(node_features_, hidden_dim));
    encoder_layers_.push_back(std::make_shared<GCNLayer>(hidden_dim, latent_dim_));
}

Graph GraphGenerator::generate(const Eigen::VectorXf& latent_vector) {
    // Decode latent vector to node features
    Eigen::VectorXf hidden1 = gen_weight1_.transpose() * latent_vector + gen_bias1_;
    hidden1 = apply_activation(hidden1.transpose(), Activation::RELU).transpose();

    Eigen::VectorXf hidden2 = gen_weight2_.transpose() * hidden1 + gen_bias2_;
    hidden2 = apply_activation(hidden2.transpose(), Activation::RELU).transpose();

    Eigen::VectorXf output = gen_weight3_.transpose() * hidden2 + gen_bias3_;

    // Create graph
    Graph graph(max_nodes_);

    // Set node features
    for (int i = 0; i < max_nodes_; ++i) {
        Eigen::VectorXf node_feat = output.segment(i * node_features_, node_features_);
        graph.set_node_features(i, node_feat);
    }

    return graph;
}

Eigen::VectorXf GraphGenerator::encode(const Graph& graph) {
    Eigen::MatrixXf features = graph.get_node_features();

    for (auto& layer : encoder_layers_) {
        features = layer->forward(graph, features);
    }

    // Global pooling
    return features.colwise().mean();
}

// GraphAutoencoder实现
GraphAutoencoder::GraphAutoencoder(int input_dim, int hidden_dim, int latent_dim)
    : input_dim_(input_dim), hidden_dim_(hidden_dim), latent_dim_(latent_dim) {
    initialize_weights();
}

void GraphAutoencoder::initialize_weights() {
    encoder1_ = std::make_shared<GCNLayer>(input_dim_, hidden_dim_, Activation::RELU);
    encoder2_ = std::make_shared<GCNLayer>(hidden_dim_, latent_dim_, Activation::NONE);

    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    decoder_weight_.resize(latent_dim_, input_dim_);
    for (int i = 0; i < decoder_weight_.rows(); ++i) {
        for (int j = 0; j < decoder_weight_.cols(); ++j) {
            decoder_weight_(i, j) = dist(gen);
        }
    }

    decoder_bias_.setZero();
}

Eigen::VectorXf GraphAutoencoder::encode(const Graph& graph, const Eigen::MatrixXf& features) {
    Eigen::MatrixXf h1 = encoder1_->forward(graph, features);
    Eigen::MatrixXf h2 = encoder2_->forward(graph, h1);

    // Global mean pooling
    return h2.colwise().mean();
}

Eigen::MatrixXf GraphAutoencoder::decode(const Graph& graph, const Eigen::VectorXf& latent) {
    int n = graph.num_nodes();
    Eigen::MatrixXf decoded(n, input_dim_);

    for (int i = 0; i < n; ++i) {
        decoded.row(i) = (decoder_weight_.transpose() * latent + decoder_bias_).transpose();
    }

    return decoded;
}

std::pair<Eigen::MatrixXf, Eigen::VectorXf> GraphAutoencoder::forward(
    const Graph& graph, const Eigen::MatrixXf& features) {
    Eigen::VectorXf latent = encode(graph, features);
    Eigen::MatrixXf reconstructed = decode(graph, latent);
    return {reconstructed, latent};
}

// VariationalGraphAutoencoder实现
VariationalGraphAutoencoder::VariationalGraphAutoencoder(int input_dim, int hidden_dim, int latent_dim)
    : input_dim_(input_dim), hidden_dim_(hidden_dim), latent_dim_(latent_dim) {
    initialize_weights();
}

void VariationalGraphAutoencoder::initialize_weights() {
    encoder_ = std::make_shared<GCNLayer>(input_dim_, hidden_dim_, Activation::RELU);
    mu_layer_ = std::make_shared<GCNLayer>(hidden_dim_, latent_dim_, Activation::NONE);
    logvar_layer_ = std::make_shared<GCNLayer>(hidden_dim_, latent_dim_, Activation::NONE);

    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    decoder_weight_.resize(latent_dim_, latent_dim_);
    for (int i = 0; i < decoder_weight_.rows(); ++i) {
        for (int j = 0; j < decoder_weight_.cols(); ++j) {
            decoder_weight_(i, j) = dist(gen);
        }
    }
}

Eigen::VectorXf VariationalGraphAutoencoder::sample_latent(const Eigen::VectorXf& mu,
                                                           const Eigen::VectorXf& logvar) {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<float> dist(0.0f, 1.0f);

    Eigen::VectorXf epsilon(mu.size());
    for (int i = 0; i < epsilon.size(); ++i) {
        epsilon(i) = dist(gen);
    }

    Eigen::VectorXf std_dev = (0.5f * logvar.array()).exp().matrix();
    return mu + std_dev.cwiseProduct(epsilon);
}

std::tuple<Eigen::MatrixXf, Eigen::VectorXf, Eigen::VectorXf>
VariationalGraphAutoencoder::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    Eigen::MatrixXf h = encoder_->forward(graph, features);
    Eigen::MatrixXf mu_mat = mu_layer_->forward(graph, h);
    Eigen::MatrixXf logvar_mat = logvar_layer_->forward(graph, h);

    Eigen::VectorXf mu = mu_mat.colwise().mean();
    Eigen::VectorXf logvar = logvar_mat.colwise().mean();

    Eigen::VectorXf z = sample_latent(mu, logvar);

    // Inner product decoder
    Eigen::MatrixXf z_mat(graph.num_nodes(), latent_dim_);
    for (int i = 0; i < graph.num_nodes(); ++i) {
        z_mat.row(i) = z.transpose();
    }

    Eigen::MatrixXf reconstructed = z_mat * decoder_weight_ * z_mat.transpose();

    return {reconstructed, mu, logvar};
}

float VariationalGraphAutoencoder::compute_loss(const Eigen::MatrixXf& reconstructed,
                                                const Eigen::MatrixXf& original,
                                                const Eigen::VectorXf& mu,
                                                const Eigen::VectorXf& logvar) {
    // Reconstruction loss (binary cross-entropy)
    float recon_loss = 0.0f;
    for (int i = 0; i < reconstructed.rows(); ++i) {
        for (int j = 0; j < reconstructed.cols(); ++j) {
            float pred = 1.0f / (1.0f + std::exp(-reconstructed(i, j)));
            recon_loss -= original(i, j) * std::log(pred + 1e-10f) +
                         (1 - original(i, j)) * std::log(1 - pred + 1e-10f);
        }
    }

    // KL divergence
    float kl_loss = -0.5f * (1.0f + logvar.array() - mu.array().square() - logvar.array().exp()).sum();

    return recon_loss + kl_loss;
}

// SpatioTemporalGNN实现
SpatioTemporalGNN::SpatioTemporalGNN(int node_features, int hidden_dim, int num_timesteps)
    : node_features_(node_features), hidden_dim_(hidden_dim), num_timesteps_(num_timesteps) {
    initialize_weights();
}

void SpatioTemporalGNN::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    // Spatial layers
    spatial_layers_.push_back(std::make_shared<GCNLayer>(node_features_, hidden_dim_));
    spatial_layers_.push_back(std::make_shared<GCNLayer>(hidden_dim_, hidden_dim_));

    // Temporal convolution kernels
    int kernel_size = 3;
    for (int i = 0; i < 2; ++i) {
        Eigen::MatrixXf kernel(kernel_size, hidden_dim_);
        Eigen::VectorXf bias(hidden_dim_);

        for (int j = 0; j < kernel.rows(); ++j) {
            for (int k = 0; k < kernel.cols(); ++k) {
                kernel(j, k) = dist(gen);
            }
        }
        bias.setZero();

        temporal_kernels_.push_back(kernel);
        temporal_biases_.push_back(bias);
    }

    // LSTM parameters
    lstm_W_i_.resize(hidden_dim_, hidden_dim_);
    lstm_W_f_.resize(hidden_dim_, hidden_dim_);
    lstm_W_o_.resize(hidden_dim_, hidden_dim_);
    lstm_W_c_.resize(hidden_dim_, hidden_dim_);

    lstm_U_i_.resize(hidden_dim_, hidden_dim_);
    lstm_U_f_.resize(hidden_dim_, hidden_dim_);
    lstm_U_o_.resize(hidden_dim_, hidden_dim_);
    lstm_U_c_.resize(hidden_dim_, hidden_dim_);

    for (int i = 0; i < hidden_dim_; ++i) {
        for (int j = 0; j < hidden_dim_; ++j) {
            lstm_W_i_(i, j) = dist(gen);
            lstm_W_f_(i, j) = dist(gen);
            lstm_W_o_(i, j) = dist(gen);
            lstm_W_c_(i, j) = dist(gen);
            lstm_U_i_(i, j) = dist(gen);
            lstm_U_f_(i, j) = dist(gen);
            lstm_U_o_(i, j) = dist(gen);
            lstm_U_c_(i, j) = dist(gen);
        }
    }

    lstm_b_i_.resize(hidden_dim_);
    lstm_b_f_.resize(hidden_dim_);
    lstm_b_o_.resize(hidden_dim_);
    lstm_b_c_.resize(hidden_dim_);

    lstm_b_i_.setZero();
    lstm_b_f_.setZero();
    lstm_b_o_.setZero();
    lstm_b_c_.setZero();
}

Eigen::MatrixXf SpatioTemporalGNN::temporal_convolution(const Eigen::MatrixXf& features, int kernel_size) {
    return features;  // Simplified implementation
}

Eigen::MatrixXf SpatioTemporalGNN::forward(const std::vector<Graph>& temporal_graphs,
                                          const std::vector<Eigen::MatrixXf>& temporal_features) {
    std::vector<Eigen::MatrixXf> spatial_outputs;

    // Apply spatial GNN to each timestep
    for (size_t t = 0; t < temporal_graphs.size(); ++t) {
        Eigen::MatrixXf h = temporal_features[t];
        for (auto& layer : spatial_layers_) {
            h = layer->forward(temporal_graphs[t], h);
        }
        spatial_outputs.push_back(h);
    }

    // LSTM for temporal modeling
    int n_nodes = spatial_outputs[0].rows();
    Eigen::MatrixXf h_t = Eigen::MatrixXf::Zero(n_nodes, hidden_dim_);
    Eigen::MatrixXf c_t = Eigen::MatrixXf::Zero(n_nodes, hidden_dim_);

    for (const auto& x_t : spatial_outputs) {
        Eigen::MatrixXf i_t = apply_activation((x_t * lstm_W_i_ + h_t * lstm_U_i_).rowwise() + lstm_b_i_.transpose(), Activation::SIGMOID);
        Eigen::MatrixXf f_t = apply_activation((x_t * lstm_W_f_ + h_t * lstm_U_f_).rowwise() + lstm_b_f_.transpose(), Activation::SIGMOID);
        Eigen::MatrixXf o_t = apply_activation((x_t * lstm_W_o_ + h_t * lstm_U_o_).rowwise() + lstm_b_o_.transpose(), Activation::SIGMOID);
        Eigen::MatrixXf c_tilde = apply_activation((x_t * lstm_W_c_ + h_t * lstm_U_c_).rowwise() + lstm_b_c_.transpose(), Activation::TANH);

        c_t = f_t.cwiseProduct(c_t) + i_t.cwiseProduct(c_tilde);
        h_t = o_t.cwiseProduct(apply_activation(c_t, Activation::TANH));
    }

    return h_t;
}

// HeterogeneousGNN实现
HeterogeneousGNN::HeterogeneousGNN(int hidden_dim, int output_dim)
    : hidden_dim_(hidden_dim), output_dim_(output_dim) {
}

void HeterogeneousGNN::add_node_type(const std::string& name, int feature_dim) {
    NodeType node_type;
    node_type.name = name;
    node_type.feature_dim = feature_dim;
    node_types_.push_back(node_type);
}

void HeterogeneousGNN::add_edge_type(const std::string& name, const std::string& src_type,
                                    const std::string& dst_type) {
    EdgeType edge_type;
    edge_type.name = name;
    edge_type.src_type = src_type;
    edge_type.dst_type = dst_type;
    edge_types_.push_back(edge_type);
}

void HeterogeneousGNN::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    for (const auto& edge_type : edge_types_) {
        Eigen::MatrixXf weight(hidden_dim_, hidden_dim_);
        Eigen::VectorXf bias(hidden_dim_);
        Eigen::VectorXf attention(hidden_dim_);

        for (int i = 0; i < weight.rows(); ++i) {
            for (int j = 0; j < weight.cols(); ++j) {
                weight(i, j) = dist(gen);
            }
            attention(i) = dist(gen);
        }
        bias.setZero();

        relation_weights_[edge_type.name] = weight;
        relation_biases_[edge_type.name] = bias;
        attention_weights_[edge_type.name] = attention;
    }
}

Eigen::MatrixXf HeterogeneousGNN::aggregate_by_relation(const EdgeType& edge_type,
                                                        const Eigen::MatrixXf& src_features,
                                                        const Eigen::MatrixXf& dst_features) {
    Eigen::MatrixXf weight = relation_weights_[edge_type.name];
    Eigen::VectorXf bias = relation_biases_[edge_type.name];

    Eigen::MatrixXf transformed = src_features * weight;
    transformed.rowwise() += bias.transpose();

    return transformed;
}

Eigen::MatrixXf HeterogeneousGNN::forward(const Graph& graph,
                                         const std::unordered_map<std::string, Eigen::MatrixXf>& node_features) {
    // Simplified implementation - aggregate features from different node types
    int total_nodes = graph.num_nodes();
    Eigen::MatrixXf output = Eigen::MatrixXf::Zero(total_nodes, hidden_dim_);

    for (const auto& edge_type : edge_types_) {
        if (node_features.find(edge_type.src_type) != node_features.end()) {
            const auto& src_feat = node_features.at(edge_type.src_type);
            Eigen::MatrixXf aggregated = aggregate_by_relation(edge_type, src_feat, src_feat);
            output += aggregated;
        }
    }

    return output;
}

// GraphAttentionPooling实现
GraphAttentionPooling::GraphAttentionPooling(int input_dim, int attention_dim)
    : input_dim_(input_dim), attention_dim_(attention_dim) {
    initialize_weights();
}

void GraphAttentionPooling::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    attention_weight_.resize(input_dim_, attention_dim_);
    attention_vector_.resize(attention_dim_);
    bias_.resize(attention_dim_);

    for (int i = 0; i < attention_weight_.rows(); ++i) {
        for (int j = 0; j < attention_weight_.cols(); ++j) {
            attention_weight_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < attention_vector_.size(); ++i) {
        attention_vector_(i) = dist(gen);
    }

    bias_.setZero();
}

Eigen::VectorXf GraphAttentionPooling::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    // Compute attention scores
    Eigen::MatrixXf attention_hidden = features * attention_weight_;
    attention_hidden.rowwise() += bias_.transpose();
    attention_hidden = apply_activation(attention_hidden, Activation::TANH);

    Eigen::VectorXf scores = attention_hidden * attention_vector_;

    // Softmax
    float max_score = scores.maxCoeff();
    Eigen::VectorXf exp_scores = (scores.array() - max_score).exp();
    float sum_exp = exp_scores.sum();
    Eigen::VectorXf attention_weights = exp_scores / sum_exp;

    // Weighted sum
    Eigen::VectorXf pooled = Eigen::VectorXf::Zero(features.cols());
    for (int i = 0; i < features.rows(); ++i) {
        pooled += attention_weights(i) * features.row(i).transpose();
    }

    return pooled;
}

} // namespace gnn
} // namespace hala

