#include "graph_pooling.hpp"
#include "gnn_layers.hpp"
#include <algorithm>
#include <random>
#include <cmath>

namespace hala {
namespace gnn {

// GlobalPooling实现
Eigen::VectorXf GlobalPooling::pool(const Graph& graph, const Eigen::MatrixXf& features, PoolType type) {
    switch (type) {
        case PoolType::MEAN:
            return mean_pool(features);
        case PoolType::MAX:
            return max_pool(features);
        case PoolType::SUM:
            return sum_pool(features);
        default:
            return mean_pool(features);
    }
}

Eigen::VectorXf GlobalPooling::mean_pool(const Eigen::MatrixXf& features) {
    return features.colwise().mean();
}

Eigen::VectorXf GlobalPooling::max_pool(const Eigen::MatrixXf& features) {
    Eigen::VectorXf result(features.cols());
    for (int j = 0; j < features.cols(); ++j) {
        result(j) = features.col(j).maxCoeff();
    }
    return result;
}

Eigen::VectorXf GlobalPooling::sum_pool(const Eigen::MatrixXf& features) {
    return features.colwise().sum();
}

// DiffPool实现
DiffPool::DiffPool(int input_dim, int num_clusters)
    : input_dim_(input_dim), num_clusters_(num_clusters) {
    initialize_weights();
}

void DiffPool::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = std::sqrt(2.0f / (input_dim_ + num_clusters_));
    std::normal_distribution<float> dist(0.0f, stddev);

    embed_weight_.resize(input_dim_, input_dim_);
    pool_weight_.resize(input_dim_, num_clusters_);
    embed_bias_.resize(input_dim_);
    pool_bias_.resize(num_clusters_);

    for (int i = 0; i < embed_weight_.rows(); ++i) {
        for (int j = 0; j < embed_weight_.cols(); ++j) {
            embed_weight_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < pool_weight_.rows(); ++i) {
        for (int j = 0; j < pool_weight_.cols(); ++j) {
            pool_weight_(i, j) = dist(gen);
        }
    }

    embed_bias_.setZero();
    pool_bias_.setZero();
}

std::pair<Eigen::MatrixXf, Graph> DiffPool::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    // Embedding GNN
    Eigen::MatrixXf Z = features * embed_weight_;
    Z.rowwise() += embed_bias_.transpose();
    Z = apply_activation(Z, Activation::RELU);

    // Pooling GNN - compute soft assignment matrix S
    Eigen::MatrixXf S = features * pool_weight_;
    S.rowwise() += pool_bias_.transpose();

    // Softmax over clusters for each node
    for (int i = 0; i < S.rows(); ++i) {
        float max_val = S.row(i).maxCoeff();
        Eigen::VectorXf exp_vals = (S.row(i).array() - max_val).exp();
        float sum_exp = exp_vals.sum();
        S.row(i) = exp_vals / sum_exp;
    }

    // Coarsened node features: X_new = S^T * Z
    Eigen::MatrixXf X_new = S.transpose() * Z;

    // Coarsened adjacency: A_new = S^T * A * S
    Eigen::MatrixXf adj = graph.get_adjacency_matrix();
    Eigen::MatrixXf A_new = S.transpose() * adj * S;

    // Create coarsened graph
    Graph coarsened_graph(num_clusters_);
    for (int i = 0; i < num_clusters_; ++i) {
        for (int j = 0; j < num_clusters_; ++j) {
            if (A_new(i, j) > 0.5f) {
                coarsened_graph.add_edge(i, j, A_new(i, j));
            }
        }
        coarsened_graph.set_node_features(i, X_new.row(i).transpose());
    }

    return {X_new, coarsened_graph};
}

float DiffPool::compute_link_prediction_loss(const Eigen::MatrixXf& S, const Eigen::MatrixXf& adj) {
    Eigen::MatrixXf pred_adj = S * S.transpose();
    return (pred_adj - adj).array().square().sum();
}

float DiffPool::compute_entropy_loss(const Eigen::MatrixXf& S) {
    float entropy = 0.0f;
    for (int i = 0; i < S.rows(); ++i) {
        for (int j = 0; j < S.cols(); ++j) {
            if (S(i, j) > 1e-10f) {
                entropy -= S(i, j) * std::log(S(i, j));
            }
        }
    }
    return entropy;
}

// TopKPooling实现
TopKPooling::TopKPooling(int input_dim, float ratio)
    : input_dim_(input_dim), ratio_(ratio) {
    initialize_weights();
}

void TopKPooling::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    score_weight_.resize(input_dim_);
    for (int i = 0; i < score_weight_.size(); ++i) {
        score_weight_(i) = dist(gen);
    }

    score_bias_ = 0.0f;
}

std::pair<Eigen::MatrixXf, std::vector<int>> TopKPooling::forward(const Graph& graph,
                                                                   const Eigen::MatrixXf& features) {
    int n = graph.num_nodes();
    int k = static_cast<int>(n * ratio_);

    // Compute scores for each node
    Eigen::VectorXf scores = features * score_weight_;
    scores.array() += score_bias_;
    scores = apply_activation(scores.transpose(), Activation::TANH).transpose();

    // Get top-k nodes
    std::vector<std::pair<float, int>> score_idx;
    for (int i = 0; i < n; ++i) {
        score_idx.push_back({scores(i), i});
    }

    std::partial_sort(score_idx.begin(), score_idx.begin() + k, score_idx.end(),
                     [](const auto& a, const auto& b) { return a.first > b.first; });

    std::vector<int> selected_nodes;
    for (int i = 0; i < k; ++i) {
        selected_nodes.push_back(score_idx[i].second);
    }

    // Extract features of selected nodes
    Eigen::MatrixXf pooled_features(k, features.cols());
    for (int i = 0; i < k; ++i) {
        int node_idx = selected_nodes[i];
        pooled_features.row(i) = features.row(node_idx) * scores(node_idx);
    }

    return {pooled_features, selected_nodes};
}

// Set2Set实现
Set2Set::Set2Set(int input_dim, int num_steps)
    : input_dim_(input_dim), num_steps_(num_steps) {
    initialize_weights();
}

void Set2Set::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    int hidden_dim = input_dim_;

    lstm_W_i_.resize(input_dim_, hidden_dim);
    lstm_W_f_.resize(input_dim_, hidden_dim);
    lstm_W_o_.resize(input_dim_, hidden_dim);
    lstm_W_c_.resize(input_dim_, hidden_dim);

    lstm_U_i_.resize(hidden_dim, hidden_dim);
    lstm_U_f_.resize(hidden_dim, hidden_dim);
    lstm_U_o_.resize(hidden_dim, hidden_dim);
    lstm_U_c_.resize(hidden_dim, hidden_dim);

    for (int i = 0; i < input_dim_; ++i) {
        for (int j = 0; j < hidden_dim; ++j) {
            lstm_W_i_(i, j) = dist(gen);
            lstm_W_f_(i, j) = dist(gen);
            lstm_W_o_(i, j) = dist(gen);
            lstm_W_c_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < hidden_dim; ++i) {
        for (int j = 0; j < hidden_dim; ++j) {
            lstm_U_i_(i, j) = dist(gen);
            lstm_U_f_(i, j) = dist(gen);
            lstm_U_o_(i, j) = dist(gen);
            lstm_U_c_(i, j) = dist(gen);
        }
    }

    lstm_b_i_.resize(hidden_dim);
    lstm_b_f_.resize(hidden_dim);
    lstm_b_o_.resize(hidden_dim);
    lstm_b_c_.resize(hidden_dim);

    lstm_b_i_.setZero();
    lstm_b_f_.setZero();
    lstm_b_o_.setZero();
    lstm_b_c_.setZero();
}

Eigen::VectorXf Set2Set::forward(const Eigen::MatrixXf& features) {
    int n = features.rows();
    Eigen::VectorXf q_star = Eigen::VectorXf::Zero(input_dim_);
    Eigen::VectorXf h = Eigen::VectorXf::Zero(input_dim_);
    Eigen::VectorXf c = Eigen::VectorXf::Zero(input_dim_);

    for (int step = 0; step < num_steps_; ++step) {
        // Attention mechanism
        Eigen::VectorXf attention_scores(n);
        for (int i = 0; i < n; ++i) {
            attention_scores(i) = features.row(i).dot(q_star);
        }

        // Softmax
        float max_score = attention_scores.maxCoeff();
        Eigen::VectorXf exp_scores = (attention_scores.array() - max_score).exp();
        float sum_exp = exp_scores.sum();
        Eigen::VectorXf attention_weights = exp_scores / sum_exp;

        // Read vector
        Eigen::VectorXf r = Eigen::VectorXf::Zero(input_dim_);
        for (int i = 0; i < n; ++i) {
            r += attention_weights(i) * features.row(i).transpose();
        }

        // LSTM update
        Eigen::VectorXf i_t = apply_activation((r.transpose() * lstm_W_i_ + h.transpose() * lstm_U_i_).transpose() + lstm_b_i_, Activation::SIGMOID);
        Eigen::VectorXf f_t = apply_activation((r.transpose() * lstm_W_f_ + h.transpose() * lstm_U_f_).transpose() + lstm_b_f_, Activation::SIGMOID);
        Eigen::VectorXf o_t = apply_activation((r.transpose() * lstm_W_o_ + h.transpose() * lstm_U_o_).transpose() + lstm_b_o_, Activation::SIGMOID);
        Eigen::VectorXf c_tilde = apply_activation((r.transpose() * lstm_W_c_ + h.transpose() * lstm_U_c_).transpose() + lstm_b_c_, Activation::TANH);

        c = f_t.cwiseProduct(c) + i_t.cwiseProduct(c_tilde);
        h = o_t.cwiseProduct(apply_activation(c.transpose(), Activation::TANH).transpose());

        q_star = h;
    }

    return q_star;
}

// SAGPooling实现
SAGPooling::SAGPooling(int input_dim, float ratio)
    : input_dim_(input_dim), ratio_(ratio) {
    initialize_weights();
}

void SAGPooling::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    float stddev = 0.1f;
    std::normal_distribution<float> dist(0.0f, stddev);

    gnn_weight_.resize(input_dim_, input_dim_);
    gnn_bias_.resize(input_dim_);
    attention_weight_.resize(input_dim_);

    for (int i = 0; i < gnn_weight_.rows(); ++i) {
        for (int j = 0; j < gnn_weight_.cols(); ++j) {
            gnn_weight_(i, j) = dist(gen);
        }
    }

    for (int i = 0; i < attention_weight_.size(); ++i) {
        attention_weight_(i) = dist(gen);
    }

    gnn_bias_.setZero();
}

std::pair<Eigen::MatrixXf, Graph> SAGPooling::forward(const Graph& graph, const Eigen::MatrixXf& features) {
    // Apply GNN
    Eigen::MatrixXf adj_norm = graph.get_normalized_adjacency();
    Eigen::MatrixXf Z = adj_norm * features * gnn_weight_;
    Z.rowwise() += gnn_bias_.transpose();

    // Compute attention scores
    Eigen::VectorXf scores = Z * attention_weight_;
    scores = apply_activation(scores.transpose(), Activation::TANH).transpose();

    // Select top-k nodes
    int n = graph.num_nodes();
    int k = static_cast<int>(n * ratio_);

    std::vector<std::pair<float, int>> score_idx;
    for (int i = 0; i < n; ++i) {
        score_idx.push_back({scores(i), i});
    }

    std::partial_sort(score_idx.begin(), score_idx.begin() + k, score_idx.end(),
                     [](const auto& a, const auto& b) { return a.first > b.first; });

    // Create pooled graph
    Graph pooled_graph(k);
    Eigen::MatrixXf pooled_features(k, features.cols());

    std::unordered_map<int, int> old_to_new;
    for (int i = 0; i < k; ++i) {
        int old_idx = score_idx[i].second;
        old_to_new[old_idx] = i;
        pooled_features.row(i) = features.row(old_idx) * scores(old_idx);
        pooled_graph.set_node_features(i, pooled_features.row(i).transpose());
    }

    // Add edges between selected nodes
    for (int i = 0; i < k; ++i) {
        int old_i = score_idx[i].second;
        const auto& neighbors = graph.get_neighbors(old_i);

        for (int old_j : neighbors) {
            if (old_to_new.find(old_j) != old_to_new.end()) {
                int new_j = old_to_new[old_j];
                pooled_graph.add_edge(i, new_j);
            }
        }
    }

    return {pooled_features, pooled_graph};
}

} // namespace gnn
} // namespace hala
