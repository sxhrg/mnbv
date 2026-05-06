#include "graph_tasks.hpp"
#include <random>
#include <cmath>
#include <algorithm>
#include <unordered_set>

namespace hala {
namespace gnn {

// NodeClassification实现
NodeClassification::NodeClassification(int input_dim, int hidden_dim, int num_classes, int num_layers)
    : input_dim_(input_dim), hidden_dim_(hidden_dim), num_classes_(num_classes), num_layers_(num_layers) {
    initialize_weights();
}

void NodeClassification::initialize_weights() {
    // Create GNN layers
    layers_.push_back(std::make_shared<GCNLayer>(input_dim_, hidden_dim_, Activation::RELU));

    for (int i = 1; i < num_layers_; ++i) {
        layers_.push_back(std::make_shared<GCNLayer>(hidden_dim_, hidden_dim_, Activation::RELU));
    }

    // Output layer
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = std::sqrt(2.0f / (hidden_dim_ + num_classes_));
    std::normal_distribution<float> dist(0.0f, stddev);

    output_weight_.resize(hidden_dim_, num_classes_);
    output_bias_.resize(num_classes_);

    for (int i = 0; i < output_weight_.rows(); ++i) {
        for (int j = 0; j < output_weight_.cols(); ++j) {
            output_weight_(i, j) = dist(gen);
        }
    }

    output_bias_.setZero();
}

Eigen::MatrixXf NodeClassification::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    Eigen::MatrixXf h = features;

    // Apply GNN layers
    for (auto& layer : layers_) {
        h = layer->forward(graph, h);
    }

    // Output layer
    Eigen::MatrixXf logits = h * output_weight_;
    logits.rowwise() += output_bias_.transpose();

    return logits;
}

float NodeClassification::compute_loss(const Eigen::MatrixXf& predictions,
                                      const std::vector<int>& labels,
                                      const std::vector<int>& mask) {
    float loss = 0.0f;
    int count = 0;

    for (int idx : mask) {
        if (idx >= 0 && idx < predictions.rows() && labels[idx] >= 0) {
            // Softmax
            Eigen::VectorXf logits = predictions.row(idx).transpose();
            float max_logit = logits.maxCoeff();
            Eigen::VectorXf exp_logits = (logits.array() - max_logit).exp();
            float sum_exp = exp_logits.sum();
            Eigen::VectorXf probs = exp_logits / sum_exp;

            // Cross-entropy loss
            int true_label = labels[idx];
            if (true_label < probs.size()) {
                loss -= std::log(probs(true_label) + 1e-10f);
                count++;
            }
        }
    }

    return count > 0 ? loss / count : 0.0f;
}

std::vector<int> NodeClassification::predict(const Eigen::MatrixXf& logits) {
    std::vector<int> predictions;

    for (int i = 0; i < logits.rows(); ++i) {
        int max_idx = 0;
        float max_val = logits(i, 0);

        for (int j = 1; j < logits.cols(); ++j) {
            if (logits(i, j) > max_val) {
                max_val = logits(i, j);
                max_idx = j;
            }
        }

        predictions.push_back(max_idx);
    }

    return predictions;
}

// GraphClassification实现
GraphClassification::GraphClassification(int input_dim, int hidden_dim, int num_classes,
                                        GlobalPooling::PoolType pool_type)
    : input_dim_(input_dim), hidden_dim_(hidden_dim), num_classes_(num_classes), pool_type_(pool_type) {
    initialize_weights();
}

void GraphClassification::initialize_weights() {
    // GNN layers
    gnn_layers_.push_back(std::make_shared<GCNLayer>(input_dim_, hidden_dim_, Activation::RELU));
    gnn_layers_.push_back(std::make_shared<GCNLayer>(hidden_dim_, hidden_dim_, Activation::RELU));

    // Fully connected layers
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    fc1_weight_.resize(hidden_dim_, hidden_dim_);
    fc2_weight_.resize(hidden_dim_, num_classes_);
    fc1_bias_.resize(hidden_dim_);
    fc2_bias_.resize(num_classes_);

    for (int i = 0; i < fc1_weight_.rows(); ++i) {
        for (int j = 0; j < fc1_weight_.cols(); ++j) {
            fc1_weight_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < fc2_weight_.rows(); ++i) {
        for (int j = 0; j < fc2_weight_.cols(); ++j) {
            fc2_weight_(i, j) = dist(gen);
        }
    }

    fc1_bias_.setZero();
    fc2_bias_.setZero();
}

Eigen::VectorXf GraphClassification::get_logits(const Graph& graph, const Eigen::MatrixXf& features) {
    Eigen::MatrixXf h = features;

    // Apply GNN layers
    for (auto& layer : gnn_layers_) {
        h = layer->forward(graph, h);
    }

    // Global pooling
    Eigen::VectorXf graph_embedding = GlobalPooling::pool(graph, h, pool_type_);

    // Fully connected layers
    Eigen::VectorXf hidden = fc1_weight_.transpose() * graph_embedding + fc1_bias_;
    hidden = apply_activation(hidden.transpose(), Activation::RELU).transpose();

    Eigen::VectorXf logits = fc2_weight_.transpose() * hidden + fc2_bias_;

    return logits;
}

float GraphClassification::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    Eigen::VectorXf logits = get_logits(graph, features);

    // Softmax
    float max_logit = logits.maxCoeff();
    Eigen::VectorXf exp_logits = (logits.array() - max_logit).exp();
    float sum_exp = exp_logits.sum();

    return sum_exp;
}

int GraphClassification::predict(const Graph& graph, const Eigen::MatrixXf& features) {
    Eigen::VectorXf logits = get_logits(graph, features);

    int max_idx = 0;
    float max_val = logits(0);

    for (int i = 1; i < logits.size(); ++i) {
        if (logits(i) > max_val) {
            max_val = logits(i);
            max_idx = i;
        }
    }

    return max_idx;
}

// LinkPrediction实现
LinkPrediction::LinkPrediction(int input_dim, int hidden_dim, int embedding_dim)
    : input_dim_(input_dim), hidden_dim_(hidden_dim), embedding_dim_(embedding_dim) {
    initialize_weights();
}

void LinkPrediction::initialize_weights() {
    encoder_layers_.push_back(std::make_shared<GCNLayer>(input_dim_, hidden_dim_, Activation::RELU));
    encoder_layers_.push_back(std::make_shared<GCNLayer>(hidden_dim_, embedding_dim_, Activation::NONE));
}

Eigen::MatrixXf LinkPrediction::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    Eigen::MatrixXf embeddings = features;

    for (auto& layer : encoder_layers_) {
        embeddings = layer->forward(graph, embeddings);
    }

    return embeddings;
}

float LinkPrediction::predict_edge(const Eigen::VectorXf& src_embedding,
                                   const Eigen::VectorXf& dst_embedding) {
    // Dot product decoder
    float score = src_embedding.dot(dst_embedding);

    // Sigmoid
    return 1.0f / (1.0f + std::exp(-score));
}

float LinkPrediction::compute_loss(const Graph& graph, const Eigen::MatrixXf& embeddings,
                                   const std::vector<Edge>& positive_edges,
                                   const std::vector<Edge>& negative_edges) {
    float loss = 0.0f;

    // Positive edges
    for (const auto& edge : positive_edges) {
        float prob = predict_edge(embeddings.row(edge.src).transpose(),
                                 embeddings.row(edge.dst).transpose());
        loss -= std::log(prob + 1e-10f);
    }

    // Negative edges
    for (const auto& edge : negative_edges) {
        float prob = predict_edge(embeddings.row(edge.src).transpose(),
                                 embeddings.row(edge.dst).transpose());
        loss -= std::log(1.0f - prob + 1e-10f);
    }

    return loss / (positive_edges.size() + negative_edges.size());
}

// GraphGeneration实现
GraphGeneration::GraphGeneration(int latent_dim, int max_nodes, int node_features)
    : latent_dim_(latent_dim), max_nodes_(max_nodes), node_features_(node_features) {
    initialize_weights();
}

void GraphGeneration::initialize_weights() {
    // Encoder
    encoder_.push_back(std::make_shared<GCNLayer>(node_features_, 128, Activation::RELU));
    encoder_.push_back(std::make_shared<GCNLayer>(128, 64, Activation::RELU));

    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    // VAE parameters
    mu_weight_.resize(64, latent_dim_);
    logvar_weight_.resize(64, latent_dim_);
    mu_bias_.resize(latent_dim_);
    logvar_bias_.resize(latent_dim_);

    for (int i = 0; i < mu_weight_.rows(); ++i) {
        for (int j = 0; j < mu_weight_.cols(); ++j) {
            mu_weight_(i, j) = dist(gen);
            logvar_weight_(i, j) = dist(gen);
        }
    }

    mu_bias_.setZero();
    logvar_bias_.setZero();

    // Decoder
    decoder_weight1_.resize(latent_dim_, 128);
    decoder_weight2_.resize(128, max_nodes_ * node_features_);
    decoder_bias1_.resize(128);
    decoder_bias2_.resize(max_nodes_ * node_features_);

    for (int i = 0; i < decoder_weight1_.rows(); ++i) {
        for (int j = 0; j < decoder_weight1_.cols(); ++j) {
            decoder_weight1_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < decoder_weight2_.rows(); ++i) {
        for (int j = 0; j < decoder_weight2_.cols(); ++j) {
            decoder_weight2_(i, j) = dist(gen);
        }
    }

    decoder_bias1_.setZero();
    decoder_bias2_.setZero();
}

Eigen::VectorXf GraphGeneration::encode_graph(const Graph& graph) {
    Eigen::MatrixXf h = graph.get_node_features();

    for (auto& layer : encoder_) {
        h = layer->forward(graph, h);
    }

    // Global pooling
    Eigen::VectorXf pooled = h.colwise().mean();

    // Compute mu
    Eigen::VectorXf mu = mu_weight_.transpose() * pooled + mu_bias_;

    return mu;
}

Graph GraphGeneration::generate_graph(const Eigen::VectorXf& latent_vector) {
    // Decode
    Eigen::VectorXf hidden = decoder_weight1_.transpose() * latent_vector + decoder_bias1_;
    hidden = apply_activation(hidden.transpose(), Activation::RELU).transpose();

    Eigen::VectorXf output = decoder_weight2_.transpose() * hidden + decoder_bias2_;

    // Create graph
    Graph graph(max_nodes_);

    for (int i = 0; i < max_nodes_; ++i) {
        Eigen::VectorXf node_feat = output.segment(i * node_features_, node_features_);
        graph.set_node_features(i, node_feat);
    }

    return graph;
}

float GraphGeneration::compute_reconstruction_loss(const Graph& original, const Graph& reconstructed) {
    Eigen::MatrixXf orig_feat = original.get_node_features();
    Eigen::MatrixXf recon_feat = reconstructed.get_node_features();

    return (orig_feat - recon_feat).array().square().sum();
}

// CommunityDetection实现
CommunityDetection::CommunityDetection(int input_dim, int num_communities)
    : input_dim_(input_dim), num_communities_(num_communities) {
    initialize_weights();
}

void CommunityDetection::initialize_weights() {
    gnn_layers_.push_back(std::make_shared<GCNLayer>(input_dim_, 64, Activation::RELU));
    gnn_layers_.push_back(std::make_shared<GCNLayer>(64, 32, Activation::RELU));

    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    cluster_weight_.resize(32, num_communities_);
    cluster_bias_.resize(num_communities_);

    for (int i = 0; i < cluster_weight_.rows(); ++i) {
        for (int j = 0; j < cluster_weight_.cols(); ++j) {
            cluster_weight_(i, j) = dist(gen);
        }
    }

    cluster_bias_.setZero();
}

std::vector<int> CommunityDetection::detect_communities(const Graph& graph,
                                                        const Eigen::MatrixXf& features) {
    Eigen::MatrixXf h = features;

    // Apply GNN layers
    for (auto& layer : gnn_layers_) {
        h = layer->forward(graph, h);
    }

    // Cluster assignment
    Eigen::MatrixXf logits = h * cluster_weight_;
    logits.rowwise() += cluster_bias_.transpose();

    // Assign each node to the cluster with highest score
    std::vector<int> communities;
    for (int i = 0; i < logits.rows(); ++i) {
        int max_idx = 0;
        float max_val = logits(i, 0);

        for (int j = 1; j < logits.cols(); ++j) {
            if (logits(i, j) > max_val) {
                max_val = logits(i, j);
                max_idx = j;
            }
        }

        communities.push_back(max_idx);
    }

    return communities;
}

float CommunityDetection::compute_modularity(const Graph& graph, const std::vector<int>& communities) {
    int m = graph.num_edges();
    if (m == 0) return 0.0f;

    float Q = 0.0f;
    Eigen::MatrixXf adj = graph.get_adjacency_matrix();

    for (int i = 0; i < graph.num_nodes(); ++i) {
        for (int j = 0; j < graph.num_nodes(); ++j) {
            if (communities[i] == communities[j]) {
                int k_i = graph.get_degree(i);
                int k_j = graph.get_degree(j);
                Q += adj(i, j) - (k_i * k_j) / (2.0f * m);
            }
        }
    }

    return Q / (2.0f * m);
}

} // namespace gnn
} // namespace hala
