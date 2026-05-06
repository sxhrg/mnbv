#include "social_network_analysis.hpp"
#include <random>
#include <algorithm>
#include <queue>
#include <cmath>
#include <set>

namespace hala {
namespace gnn {

// ============================================================================
// InfluencePropagation 实现
// ============================================================================

SocialNetworkAnalysis::InfluencePropagation::InfluencePropagation(Model model)
    : model_(model) {}

std::vector<int> SocialNetworkAnalysis::InfluencePropagation::simulate(
    const Graph& graph, const std::vector<int>& seed_nodes, int num_iterations) {

    std::set<int> activated(seed_nodes.begin(), seed_nodes.end());
    std::queue<int> queue;

    for (int seed : seed_nodes) {
        queue.push(seed);
    }

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);

    // 构建邻接列表
    std::vector<std::vector<std::pair<int, float>>> adj(graph.num_nodes);
    for (const auto& edge : graph.edges) {
        adj[edge.src].push_back({edge.dst, edge.weight});
    }

    int iteration = 0;
    while (!queue.empty() && iteration < num_iterations) {
        int current = queue.front();
        queue.pop();

        for (const auto& [neighbor, weight] : adj[current]) {
            if (activated.find(neighbor) == activated.end()) {
                float prob = (model_ == Model::INDEPENDENT_CASCADE) ? weight : 0.1f;

                if (dist(gen) < prob) {
                    activated.insert(neighbor);
                    queue.push(neighbor);
                }
            }
        }
        iteration++;
    }

    return std::vector<int>(activated.begin(), activated.end());
}

float SocialNetworkAnalysis::InfluencePropagation::compute_influence_spread(
    const Graph& graph, const std::vector<int>& seed_nodes, int num_simulations) {

    float total_spread = 0.0f;

    for (int i = 0; i < num_simulations; ++i) {
        auto activated = simulate(graph, seed_nodes, 100);
        total_spread += activated.size();
    }

    return total_spread / num_simulations;
}

// ============================================================================
// CommunityDetection 实现
// ============================================================================

std::vector<int> SocialNetworkAnalysis::CommunityDetection::louvain(const Graph& graph) {
    int n = graph.num_nodes;
    std::vector<int> communities(n);

    // 初始化：每个节点为一个社区
    for (int i = 0; i < n; ++i) {
        communities[i] = i;
    }

    bool improved = true;
    int max_iterations = 100;
    int iteration = 0;

    while (improved && iteration < max_iterations) {
        improved = false;

        for (int node = 0; node < n; ++node) {
            int best_community = communities[node];
            float best_gain = 0.0f;

            // 尝试将节点移动到邻居的社区
            std::set<int> neighbor_communities;
            for (const auto& edge : graph.edges) {
                if (edge.src == node) {
                    neighbor_communities.insert(communities[edge.dst]);
                } else if (edge.dst == node) {
                    neighbor_communities.insert(communities[edge.src]);
                }
            }

            for (int comm : neighbor_communities) {
                if (comm != communities[node]) {
                    float gain = compute_modularity_gain(graph, communities, node, comm);
                    if (gain > best_gain) {
                        best_gain = gain;
                        best_community = comm;
                    }
                }
            }

            if (best_community != communities[node]) {
                communities[node] = best_community;
                improved = true;
            }
        }

        iteration++;
    }

    // 重新标记社区ID为连续的整数
    std::unordered_map<int, int> community_map;
    int next_id = 0;
    for (int i = 0; i < n; ++i) {
        if (community_map.find(communities[i]) == community_map.end()) {
            community_map[communities[i]] = next_id++;
        }
        communities[i] = community_map[communities[i]];
    }

    return communities;
}

std::vector<int> SocialNetworkAnalysis::CommunityDetection::label_propagation(
    const Graph& graph, int max_iterations) {

    int n = graph.num_nodes;
    std::vector<int> labels(n);

    // 初始化标签
    for (int i = 0; i < n; ++i) {
        labels[i] = i;
    }

    // 构建邻接列表
    std::vector<std::vector<int>> adj(n);
    for (const auto& edge : graph.edges) {
        adj[edge.src].push_back(edge.dst);
        if (!graph.directed) {
            adj[edge.dst].push_back(edge.src);
        }
    }

    std::random_device rd;
    std::mt19937 gen(rd());

    for (int iter = 0; iter < max_iterations; ++iter) {
        // 随机顺序访问节点
        std::vector<int> order(n);
        std::iota(order.begin(), order.end(), 0);
        std::shuffle(order.begin(), order.end(), gen);

        bool changed = false;

        for (int node : order) {
            if (adj[node].empty()) continue;

            // 统计邻居标签
            std::unordered_map<int, int> label_count;
            for (int neighbor : adj[node]) {
                label_count[labels[neighbor]]++;
            }

            // 选择最频繁的标签
            int max_count = 0;
            int best_label = labels[node];
            for (const auto& [label, count] : label_count) {
                if (count > max_count) {
                    max_count = count;
                    best_label = label;
                }
            }

            if (best_label != labels[node]) {
                labels[node] = best_label;
                changed = true;
            }
        }

        if (!changed) break;
    }

    return labels;
}

float SocialNetworkAnalysis::CommunityDetection::compute_modularity(
    const Graph& graph, const std::vector<int>& communities) {

    int m = graph.edges.size();
    if (m == 0) return 0.0f;

    // 计算度数
    std::vector<int> degree(graph.num_nodes, 0);
    for (const auto& edge : graph.edges) {
        degree[edge.src]++;
        degree[edge.dst]++;
    }

    float Q = 0.0f;

    for (const auto& edge : graph.edges) {
        if (communities[edge.src] == communities[edge.dst]) {
            Q += 1.0f - (degree[edge.src] * degree[edge.dst]) / (2.0f * m);
        }
    }

    return Q / (2.0f * m);
}

float SocialNetworkAnalysis::CommunityDetection::compute_modularity_gain(
    const Graph& graph, const std::vector<int>& communities,
    int node, int new_community) {

    // 简化的模块度增益计算
    int old_community = communities[node];
    if (old_community == new_community) return 0.0f;

    int edges_to_new = 0;
    int edges_to_old = 0;

    for (const auto& edge : graph.edges) {
        if (edge.src == node) {
            if (communities[edge.dst] == new_community) edges_to_new++;
            if (communities[edge.dst] == old_community) edges_to_old++;
        } else if (edge.dst == node) {
            if (communities[edge.src] == new_community) edges_to_new++;
            if (communities[edge.src] == old_community) edges_to_old++;
        }
    }

    return static_cast<float>(edges_to_new - edges_to_old);
}

// ============================================================================
// NodeImportance 实现
// ============================================================================

Eigen::VectorXf SocialNetworkAnalysis::NodeImportance::pagerank(
    const Graph& graph, float damping, int max_iterations, float tolerance) {

    int n = graph.num_nodes;
    Eigen::VectorXf pr = Eigen::VectorXf::Constant(n, 1.0f / n);

    // 构建转移矩阵
    Eigen::MatrixXf M = Eigen::MatrixXf::Zero(n, n);
    std::vector<int> out_degree(n, 0);

    for (const auto& edge : graph.edges) {
        out_degree[edge.src]++;
    }

    for (const auto& edge : graph.edges) {
        if (out_degree[edge.src] > 0) {
            M(edge.dst, edge.src) = 1.0f / out_degree[edge.src];
        }
    }

    // 迭代计算PageRank
    for (int iter = 0; iter < max_iterations; ++iter) {
        Eigen::VectorXf pr_new = (1.0f - damping) / n * Eigen::VectorXf::Ones(n) +
                                 damping * M * pr;

        if ((pr_new - pr).norm() < tolerance) {
            return pr_new;
        }

        pr = pr_new;
    }

    return pr;
}

Eigen::VectorXf SocialNetworkAnalysis::NodeImportance::degree_centrality(const Graph& graph) {
    Eigen::VectorXf centrality = Eigen::VectorXf::Zero(graph.num_nodes);

    for (const auto& edge : graph.edges) {
        centrality(edge.src)++;
        if (!graph.directed) {
            centrality(edge.dst)++;
        }
    }

    // 归一化
    float max_degree = centrality.maxCoeff();
    if (max_degree > 0) {
        centrality /= max_degree;
    }

    return centrality;
}

std::vector<float> SocialNetworkAnalysis::NodeImportance::compute_shortest_paths(
    const Graph& graph, int source) {

    std::vector<float> dist(graph.num_nodes, std::numeric_limits<float>::infinity());
    dist[source] = 0.0f;

    // Dijkstra算法
    std::priority_queue<std::pair<float, int>,
                       std::vector<std::pair<float, int>>,
                       std::greater<>> pq;
    pq.push({0.0f, source});

    // 构建邻接列表
    std::vector<std::vector<std::pair<int, float>>> adj(graph.num_nodes);
    for (const auto& edge : graph.edges) {
        adj[edge.src].push_back({edge.dst, edge.weight});
        if (!graph.directed) {
            adj[edge.dst].push_back({edge.src, edge.weight});
        }
    }

    while (!pq.empty()) {
        auto [d, u] = pq.top();
        pq.pop();

        if (d > dist[u]) continue;

        for (const auto& [v, w] : adj[u]) {
            if (dist[u] + w < dist[v]) {
                dist[v] = dist[u] + w;
                pq.push({dist[v], v});
            }
        }
    }

    return dist;
}

Eigen::VectorXf SocialNetworkAnalysis::NodeImportance::closeness_centrality(const Graph& graph) {
    Eigen::VectorXf centrality = Eigen::VectorXf::Zero(graph.num_nodes);

    for (int i = 0; i < graph.num_nodes; ++i) {
        auto distances = compute_shortest_paths(graph, i);

        float sum = 0.0f;
        int reachable = 0;

        for (float d : distances) {
            if (d < std::numeric_limits<float>::infinity() && d > 0) {
                sum += d;
                reachable++;
            }
        }

        if (sum > 0 && reachable > 0) {
            centrality(i) = reachable / sum;
        }
    }

    return centrality;
}

Eigen::VectorXf SocialNetworkAnalysis::NodeImportance::betweenness_centrality(const Graph& graph) {
    Eigen::VectorXf centrality = Eigen::VectorXf::Zero(graph.num_nodes);

    // 简化的介数中心性计算
    for (int s = 0; s < graph.num_nodes; ++s) {
        std::vector<float> dist = compute_shortest_paths(graph, s);

        for (int t = 0; t < graph.num_nodes; ++t) {
            if (s == t) continue;

            // 计算经过每个节点的最短路径数
            for (int v = 0; v < graph.num_nodes; ++v) {
                if (v != s && v != t) {
                    // 简化：如果v在s到t的最短路径上
                    if (dist[v] + compute_shortest_paths(graph, v)[t] == dist[t]) {
                        centrality(v) += 1.0f;
                    }
                }
            }
        }
    }

    // 归一化
    float max_val = centrality.maxCoeff();
    if (max_val > 0) {
        centrality /= max_val;
    }

    return centrality;
}

// ============================================================================
// InformationDiffusion 实现
// ============================================================================

SocialNetworkAnalysis::InformationDiffusion::SIRResult
SocialNetworkAnalysis::InformationDiffusion::simulate_sir(
    const Graph& graph, const std::vector<int>& initial_infected,
    float infection_rate, float recovery_rate, int max_steps) {

    SIRResult result;

    std::set<int> susceptible, infected, recovered;

    // 初始化
    for (int i = 0; i < graph.num_nodes; ++i) {
        susceptible.insert(i);
    }

    for (int node : initial_infected) {
        susceptible.erase(node);
        infected.insert(node);
    }

    // 构建邻接列表
    std::vector<std::vector<int>> adj(graph.num_nodes);
    for (const auto& edge : graph.edges) {
        adj[edge.src].push_back(edge.dst);
        if (!graph.directed) {
            adj[edge.dst].push_back(edge.src);
        }
    }

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);

    for (int step = 0; step < max_steps; ++step) {
        result.susceptible.push_back(std::vector<int>(susceptible.begin(), susceptible.end()));
        result.infected.push_back(std::vector<int>(infected.begin(), infected.end()));
        result.recovered.push_back(std::vector<int>(recovered.begin(), recovered.end()));

        if (infected.empty()) break;

        std::set<int> newly_infected;
        std::set<int> newly_recovered;

        // 感染传播
        for (int inf_node : infected) {
            for (int neighbor : adj[inf_node]) {
                if (susceptible.find(neighbor) != susceptible.end()) {
                    if (dist(gen) < infection_rate) {
                        newly_infected.insert(neighbor);
                    }
                }
            }

            // 恢复
            if (dist(gen) < recovery_rate) {
                newly_recovered.insert(inf_node);
            }
        }

        // 更新状态
        for (int node : newly_infected) {
            susceptible.erase(node);
            infected.insert(node);
        }

        for (int node : newly_recovered) {
            infected.erase(node);
            recovered.insert(node);
        }
    }

    return result;
}

// ============================================================================
// UserBehaviorPrediction 实现
// ============================================================================

SocialNetworkAnalysis::UserBehaviorPrediction::UserBehaviorPrediction(
    int feature_dim, int hidden_dim)
    : feature_dim_(feature_dim), hidden_dim_(hidden_dim) {
    initialize_weights();
}

void SocialNetworkAnalysis::UserBehaviorPrediction::initialize_weights() {
    gnn_layers_.push_back(std::make_shared<GCNLayer>(feature_dim_, hidden_dim_));
    gnn_layers_.push_back(std::make_shared<GCNLayer>(hidden_dim_, hidden_dim_));

    prediction_weight_ = Eigen::MatrixXf::Random(hidden_dim_, 1);
}

float SocialNetworkAnalysis::UserBehaviorPrediction::predict_click(
    const Graph& graph, const Eigen::MatrixXf& user_features,
    int user_id, int item_id) {

    // 通过GNN编码用户特征
    Eigen::MatrixXf h = user_features;
    for (auto& layer : gnn_layers_) {
        h = layer->forward(graph, h);
    }

    // 简化的点击预测
    float score = h.row(user_id).dot(prediction_weight_.col(0));
    return 1.0f / (1.0f + std::exp(-score));  // Sigmoid
}

std::vector<float> SocialNetworkAnalysis::UserBehaviorPrediction::predict_churn(
    const Graph& graph, const Eigen::MatrixXf& user_features) {

    Eigen::MatrixXf h = user_features;
    for (auto& layer : gnn_layers_) {
        h = layer->forward(graph, h);
    }

    Eigen::VectorXf scores = h * prediction_weight_;

    std::vector<float> probabilities(scores.size());
    for (int i = 0; i < scores.size(); ++i) {
        probabilities[i] = 1.0f / (1.0f + std::exp(-scores(i)));
    }

    return probabilities;
}

// ============================================================================
// BotDetection 实现
// ============================================================================

SocialNetworkAnalysis::BotDetection::BotDetection(int feature_dim, int hidden_dim)
    : feature_dim_(feature_dim), hidden_dim_(hidden_dim) {
    initialize_weights();
}

void SocialNetworkAnalysis::BotDetection::initialize_weights() {
    gat_layers_.push_back(std::make_shared<GATLayer>(feature_dim_, hidden_dim_, 4));
    gat_layers_.push_back(std::make_shared<GATLayer>(hidden_dim_ * 4, hidden_dim_, 1));

    classifier_weight_ = Eigen::MatrixXf::Random(hidden_dim_, 1);
}

std::vector<float> SocialNetworkAnalysis::BotDetection::detect_bots(
    const Graph& graph, const Eigen::MatrixXf& features) {

    Eigen::MatrixXf h = features;
    for (auto& layer : gat_layers_) {
        h = layer->forward(graph, h);
    }

    Eigen::VectorXf scores = h * classifier_weight_;

    std::vector<float> probabilities(scores.size());
    for (int i = 0; i < scores.size(); ++i) {
        probabilities[i] = 1.0f / (1.0f + std::exp(-scores(i)));
    }

    return probabilities;
}

Eigen::MatrixXf SocialNetworkAnalysis::BotDetection::extract_bot_features(
    const Graph& graph, const Eigen::MatrixXf& raw_features) {

    // 提取图结构特征
    int n = graph.num_nodes;
    Eigen::MatrixXf features(n, raw_features.cols() + 3);

    features.leftCols(raw_features.cols()) = raw_features;

    // 添加度数特征
    std::vector<int> in_degree(n, 0), out_degree(n, 0);
    for (const auto& edge : graph.edges) {
        out_degree[edge.src]++;
        in_degree[edge.dst]++;
    }

    for (int i = 0; i < n; ++i) {
        features(i, raw_features.cols()) = out_degree[i];
        features(i, raw_features.cols() + 1) = in_degree[i];
        features(i, raw_features.cols() + 2) =
            (out_degree[i] > 0) ? static_cast<float>(in_degree[i]) / out_degree[i] : 0.0f;
    }

    return features;
}

// ============================================================================
// NetworkVisualization 实现
// ============================================================================

Eigen::MatrixXf SocialNetworkAnalysis::NetworkVisualization::compute_layout(
    const Graph& graph, int dimensions) {

    int n = graph.num_nodes;
    Eigen::MatrixXf positions = Eigen::MatrixXf::Random(n, dimensions);

    // 简化的力导向布局
    float k = std::sqrt(1.0f / n);  // 理想距离
    int iterations = 100;

    for (int iter = 0; iter < iterations; ++iter) {
        Eigen::MatrixXf forces = Eigen::MatrixXf::Zero(n, dimensions);

        // 排斥力
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                Eigen::VectorXf delta = positions.row(i) - positions.row(j);
                float dist = delta.norm();
                if (dist > 0) {
                    Eigen::VectorXf force = delta / dist * (k * k / dist);
                    forces.row(i) += force;
                    forces.row(j) -= force;
                }
            }
        }

        // 吸引力（边）
        for (const auto& edge : graph.edges) {
            Eigen::VectorXf delta = positions.row(edge.dst) - positions.row(edge.src);
            float dist = delta.norm();
            if (dist > 0) {
                Eigen::VectorXf force = delta / dist * (dist * dist / k);
                forces.row(edge.src) += force;
                forces.row(edge.dst) -= force;
            }
        }

        // 更新位置
        float temperature = 1.0f / (iter + 1);
        positions += temperature * forces;
    }

    return positions;
}

Eigen::MatrixXf SocialNetworkAnalysis::NetworkVisualization::reduce_dimensions(
    const Eigen::MatrixXf& embeddings, int target_dim) {

    // 简化的PCA降维
    Eigen::MatrixXf centered = embeddings.rowwise() - embeddings.colwise().mean();

    Eigen::MatrixXf cov = (centered.transpose() * centered) / (embeddings.rows() - 1);

    Eigen::SelfAdjointEigenSolver<Eigen::MatrixXf> solver(cov);
    Eigen::MatrixXf eigenvectors = solver.eigenvectors().rightCols(target_dim);

    return centered * eigenvectors;
}

} // namespace gnn
} // namespace hala
