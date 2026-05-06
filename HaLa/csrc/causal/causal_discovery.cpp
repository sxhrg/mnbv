#include "causal_discovery.hpp"
#include <cmath>
#include <algorithm>
#include <random>

namespace hala {
namespace causal {

// Fisher Z Test 实现
bool FisherZTest::test(int X, int Y, const std::vector<int>& Z,
                       const Eigen::MatrixXd& data, double alpha) const {
    return p_value(X, Y, Z, data) > alpha;
}

double FisherZTest::p_value(int X, int Y, const std::vector<int>& Z,
                            const Eigen::MatrixXd& data) const {
    double r = partial_correlation(X, Y, Z, data);
    int n = data.rows();
    int k = Z.size();

    // Fisher Z transformation
    double z = 0.5 * std::log((1 + r) / (1 - r));
    double se = 1.0 / std::sqrt(n - k - 3);
    double test_stat = std::abs(z / se);

    // 计算p值（双尾检验）
    // 使用标准正态分布
    double p = 2.0 * (1.0 - 0.5 * (1.0 + std::erf(test_stat / std::sqrt(2.0))));

    return p;
}

double FisherZTest::partial_correlation(int X, int Y, const std::vector<int>& Z,
                                       const Eigen::MatrixXd& data) const {
    if (Z.empty()) {
        // 简单相关系数
        Eigen::VectorXd x = data.col(X);
        Eigen::VectorXd y = data.col(Y);
        x.array() -= x.mean();
        y.array() -= y.mean();
        return (x.dot(y)) / (x.norm() * y.norm());
    }

    // 偏相关系数
    std::vector<int> vars = {X, Y};
    vars.insert(vars.end(), Z.begin(), Z.end());

    Eigen::MatrixXd subset(data.rows(), vars.size());
    for (size_t i = 0; i < vars.size(); ++i) {
        subset.col(i) = data.col(vars[i]);
    }

    // 计算相关矩阵
    Eigen::MatrixXd centered = subset.rowwise() - subset.colwise().mean();
    Eigen::MatrixXd cov = (centered.transpose() * centered) / (data.rows() - 1);

    // 计算精度矩阵（协方差矩阵的逆）
    Eigen::MatrixXd precision = cov.inverse();

    // 偏相关系数
    double r = -precision(0, 1) / std::sqrt(precision(0, 0) * precision(1, 1));

    return r;
}

// PC Algorithm 实现
PCAlgorithm::PCAlgorithm(std::shared_ptr<IndependenceTest> test,
                         double alpha, int max_cond_size)
    : test_(test), alpha_(alpha), max_cond_size_(max_cond_size) {}

PDAG PCAlgorithm::learn(const Eigen::MatrixXd& data) {
    // 第一步：学习骨架
    auto skeleton = learn_skeleton(data);

    // 第二步：定向边
    PDAG pdag = orient_edges(skeleton, data);

    // 第三步：应用Meek规则
    apply_meek_rules(pdag);

    return pdag;
}

std::vector<std::vector<bool>> PCAlgorithm::learn_skeleton(const Eigen::MatrixXd& data) {
    int n_vars = data.cols();
    std::vector<std::vector<bool>> adj(n_vars, std::vector<bool>(n_vars, true));

    // 初始化：完全图（除了自环）
    for (int i = 0; i < n_vars; ++i) {
        adj[i][i] = false;
    }

    int max_size = (max_cond_size_ < 0) ? n_vars : max_cond_size_;

    // 逐步增加条件集大小
    for (int cond_size = 0; cond_size <= max_size; ++cond_size) {
        bool changed = false;

        for (int i = 0; i < n_vars; ++i) {
            // 获取i的邻居
            std::vector<int> neighbors;
            for (int j = 0; j < n_vars; ++j) {
                if (adj[i][j]) {
                    neighbors.push_back(j);
                }
            }

            if (neighbors.size() < static_cast<size_t>(cond_size)) {
                continue;
            }

            for (int j : neighbors) {
                // 生成条件集（从neighbors中选择cond_size个，不包括j）
                std::vector<int> candidates;
                for (int k : neighbors) {
                    if (k != j) {
                        candidates.push_back(k);
                    }
                }

                if (candidates.size() < static_cast<size_t>(cond_size)) {
                    continue;
                }

                // 枚举所有大小为cond_size的子集
                std::vector<bool> selector(candidates.size(), false);
                std::fill(selector.begin(), selector.begin() + cond_size, true);

                do {
                    std::vector<int> cond_set;
                    for (size_t k = 0; k < candidates.size(); ++k) {
                        if (selector[k]) {
                            cond_set.push_back(candidates[k]);
                        }
                    }

                    // 独立性测试
                    if (test_->test(i, j, cond_set, data, alpha_)) {
                        adj[i][j] = false;
                        adj[j][i] = false;
                        changed = true;
                        break;
                    }
                } while (std::prev_permutation(selector.begin(), selector.end()));

                if (!adj[i][j]) {
                    break;
                }
            }
        }

        if (!changed) {
            break;
        }
    }

    return adj;
}

PDAG PCAlgorithm::orient_edges(const std::vector<std::vector<bool>>& skeleton,
                               const Eigen::MatrixXd& data) {
    int n_vars = skeleton.size();
    PDAG pdag(n_vars);

    // 首先添加所有边为无向边
    for (int i = 0; i < n_vars; ++i) {
        for (int j = i + 1; j < n_vars; ++j) {
            if (skeleton[i][j]) {
                pdag.add_undirected_edge(i, j);
            }
        }
    }

    // 定向v-结构 (i -> k <- j, 其中i和j不相邻)
    for (int k = 0; k < n_vars; ++k) {
        std::vector<int> neighbors;
        for (int i = 0; i < n_vars; ++i) {
            if (skeleton[i][k]) {
                neighbors.push_back(i);
            }
        }

        for (size_t idx1 = 0; idx1 < neighbors.size(); ++idx1) {
            for (size_t idx2 = idx1 + 1; idx2 < neighbors.size(); ++idx2) {
                int i = neighbors[idx1];
                int j = neighbors[idx2];

                // 如果i和j不相邻，且k不在分离集中，则形成v-结构
                if (!skeleton[i][j]) {
                    // 简化：直接定向为 i -> k <- j
                    pdag.add_directed_edge(i, k);
                    pdag.add_directed_edge(j, k);
                }
            }
        }
    }

    return pdag;
}

void PCAlgorithm::apply_meek_rules(PDAG& pdag) {
    bool changed = true;
    int n = pdag.num_nodes();

    while (changed) {
        changed = false;

        // Rule 1: i -> j - k => i -> j -> k
        for (int j = 0; j < n; ++j) {
            for (int i = 0; i < n; ++i) {
                if (pdag.has_directed_edge(i, j)) {
                    for (int k = 0; k < n; ++k) {
                        if (k != i && pdag.has_undirected_edge(j, k) &&
                            !pdag.has_directed_edge(k, i) && !pdag.has_directed_edge(i, k)) {
                            pdag.add_directed_edge(j, k);
                            changed = true;
                        }
                    }
                }
            }
        }

        // Rule 2: i -> k -> j and i - j => i -> j
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                if (pdag.has_undirected_edge(i, j)) {
                    for (int k = 0; k < n; ++k) {
                        if (k != i && k != j &&
                            pdag.has_directed_edge(i, k) &&
                            pdag.has_directed_edge(k, j)) {
                            pdag.add_directed_edge(i, j);
                            changed = true;
                        }
                    }
                }
            }
        }

        // Rule 3: i - k -> j and i - l -> j and k - l => i -> j
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                if (pdag.has_undirected_edge(i, j)) {
                    std::vector<int> candidates;
                    for (int k = 0; k < n; ++k) {
                        if (k != i && k != j &&
                            pdag.has_undirected_edge(i, k) &&
                            pdag.has_directed_edge(k, j)) {
                            candidates.push_back(k);
                        }
                    }

                    if (candidates.size() >= 2) {
                        for (size_t idx1 = 0; idx1 < candidates.size(); ++idx1) {
                            for (size_t idx2 = idx1 + 1; idx2 < candidates.size(); ++idx2) {
                                int k = candidates[idx1];
                                int l = candidates[idx2];
                                if (!pdag.has_directed_edge(k, l) &&
                                    !pdag.has_directed_edge(l, k) &&
                                    !pdag.has_undirected_edge(k, l)) {
                                    pdag.add_directed_edge(i, j);
                                    changed = true;
                                    break;
                                }
                            }
                            if (changed) break;
                        }
                    }
                }
            }
        }
    }
}

// GES Algorithm 实现
GESAlgorithm::GESAlgorithm(std::shared_ptr<ScoreFunction> score, int max_parents)
    : score_(score), max_parents_(max_parents) {}

DAG GESAlgorithm::learn(const Eigen::MatrixXd& data) {
    int n_vars = data.cols();
    DAG dag(n_vars);

    // 前向阶段：贪心添加边
    forward_phase(dag, data);

    // 后向阶段：贪心删除边
    backward_phase(dag, data);

    return dag;
}

void GESAlgorithm::forward_phase(DAG& dag, const Eigen::MatrixXd& data) {
    bool improved = true;
    double current_score = score_->score(dag, data);

    while (improved) {
        improved = false;
        double best_score = current_score;
        int best_from = -1, best_to = -1;

        int n = dag.num_nodes();
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                if (i == j || dag.has_edge(i, j)) {
                    continue;
                }

                // 检查父节点数量限制
                if (max_parents_ > 0 && dag.get_parents(j).size() >= static_cast<size_t>(max_parents_)) {
                    continue;
                }

                double new_score = evaluate_edge_addition(dag, i, j, data);
                if (new_score > best_score) {
                    best_score = new_score;
                    best_from = i;
                    best_to = j;
                    improved = true;
                }
            }
        }

        if (improved) {
            try {
                dag.add_edge(best_from, best_to);
                current_score = best_score;
            } catch (...) {
                improved = false;
            }
        }
    }
}

void GESAlgorithm::backward_phase(DAG& dag, const Eigen::MatrixXd& data) {
    bool improved = true;
    double current_score = score_->score(dag, data);

    while (improved) {
        improved = false;
        double best_score = current_score;
        int best_from = -1, best_to = -1;

        int n = dag.num_nodes();
        for (int i = 0; i < n; ++i) {
            for (int j : dag.get_children(i)) {
                double new_score = evaluate_edge_deletion(dag, i, j, data);
                if (new_score > best_score) {
                    best_score = new_score;
                    best_from = i;
                    best_to = j;
                    improved = true;
                }
            }
        }

        if (improved) {
            dag.remove_edge(best_from, best_to);
            current_score = best_score;
        }
    }
}

double GESAlgorithm::evaluate_edge_addition(const DAG& dag, int from, int to,
                                            const Eigen::MatrixXd& data) {
    DAG temp_dag = dag;
    try {
        temp_dag.add_edge(from, to);
        return score_->score(temp_dag, data);
    } catch (...) {
        return -std::numeric_limits<double>::infinity();
    }
}

double GESAlgorithm::evaluate_edge_deletion(const DAG& dag, int from, int to,
                                            const Eigen::MatrixXd& data) {
    DAG temp_dag = dag;
    temp_dag.remove_edge(from, to);
    return score_->score(temp_dag, data);
}

// BIC Score 实现
double BICScore::score(const DAG& dag, const Eigen::MatrixXd& data) const {
    double total_score = 0.0;
    int n_vars = dag.num_nodes();

    for (int i = 0; i < n_vars; ++i) {
        auto parents = dag.get_parents(i);
        total_score += local_score(i, parents, data);
    }

    return total_score;
}

double BICScore::local_score(int node, const std::vector<int>& parents,
                             const Eigen::MatrixXd& data) const {
    int n = data.rows();
    int k = parents.size() + 1;  // 参数数量（包括截距）

    // 计算残差平方和
    Eigen::VectorXd y = data.col(node);
    Eigen::MatrixXd X(n, k);
    X.col(0) = Eigen::VectorXd::Ones(n);

    for (size_t i = 0; i < parents.size(); ++i) {
        X.col(i + 1) = data.col(parents[i]);
    }

    // 最小二乘估计
    Eigen::VectorXd beta = (X.transpose() * X).ldlt().solve(X.transpose() * y);
    Eigen::VectorXd residuals = y - X * beta;
    double rss = residuals.squaredNorm();

    // BIC = -2 * log-likelihood + k * log(n)
    double log_likelihood = -0.5 * n * std::log(2 * M_PI) - 0.5 * n * std::log(rss / n) - 0.5 * n;
    double bic = -2 * log_likelihood + k * std::log(n);

    return -bic;  // 返回负BIC（因为我们要最大化）
}

// LiNGAM 实现
LiNGAM::LiNGAM(Method method, double threshold)
    : method_(method), threshold_(threshold) {}

DAG LiNGAM::learn(const Eigen::MatrixXd& data) {
    switch (method_) {
        case Method::DirectLiNGAM:
            return learn_direct(data);
        case Method::ICA:
            return learn_ica(data);
        default:
            return learn_direct(data);
    }
}

std::vector<int> LiNGAM::get_causal_order(const Eigen::MatrixXd& data) {
    int n_vars = data.cols();
    std::vector<int> order;
    std::vector<bool> used(n_vars, false);

    for (int iter = 0; iter < n_vars; ++iter) {
        double min_score = std::numeric_limits<double>::infinity();
        int best_var = -1;

        for (int i = 0; i < n_vars; ++i) {
            if (used[i]) continue;

            // 计算残差独立性
            double score = 0.0;
            for (int j = 0; j < n_vars; ++j) {
                if (i == j || used[j]) continue;

                Eigen::VectorXd xi = data.col(i);
                Eigen::VectorXd xj = data.col(j);

                // 回归xj对xi
                double beta = (xi.transpose() * xj)(0) / (xi.transpose() * xi)(0);
                Eigen::VectorXd residual = xj - beta * xi;

                // 计算独立性度量
                score += std::abs(independence_measure(xi, residual));
            }

            if (score < min_score) {
                min_score = score;
                best_var = i;
            }
        }

        order.push_back(best_var);
        used[best_var] = true;
    }

    return order;
}

DAG LiNGAM::learn_direct(const Eigen::MatrixXd& data) {
    int n_vars = data.cols();
    auto order = get_causal_order(data);

    DAG dag(n_vars);

    // 根据因果顺序构建DAG
    for (size_t i = 0; i < order.size(); ++i) {
        int target = order[i];

        for (size_t j = 0; j < i; ++j) {
            int source = order[j];

            // 回归检验
            Eigen::VectorXd y = data.col(target);
            Eigen::VectorXd x = data.col(source);

            double beta = (x.transpose() * y)(0) / (x.transpose() * x)(0);

            if (std::abs(beta) > threshold_) {
                dag.add_edge(source, target);
            }
        }
    }

    prune_edges(dag, data);
    return dag;
}

DAG LiNGAM::learn_ica(const Eigen::MatrixXd& data) {
    // 简化的ICA-based LiNGAM
    return learn_direct(data);
}

double LiNGAM::independence_measure(const Eigen::VectorXd& x, const Eigen::VectorXd& y) {
    // 使用相关系数作为独立性度量
    Eigen::VectorXd x_centered = x.array() - x.mean();
    Eigen::VectorXd y_centered = y.array() - y.mean();

    double corr = (x_centered.dot(y_centered)) / (x_centered.norm() * y_centered.norm());
    return corr;
}

void LiNGAM::prune_edges(DAG& dag, const Eigen::MatrixXd& data) {
    // 剪枝弱边
    int n = dag.num_nodes();
    std::vector<std::pair<int, int>> edges_to_remove;

    for (int i = 0; i < n; ++i) {
        for (int j : dag.get_children(i)) {
            // 计算边的强度
            Eigen::VectorXd y = data.col(j);
            Eigen::VectorXd x = data.col(i);

            double beta = (x.transpose() * y)(0) / (x.transpose() * x)(0);

            if (std::abs(beta) < threshold_) {
                edges_to_remove.push_back({i, j});
            }
        }
    }

    for (const auto& edge : edges_to_remove) {
        dag.remove_edge(edge.first, edge.second);
    }
}

} // namespace causal
} // namespace hala
