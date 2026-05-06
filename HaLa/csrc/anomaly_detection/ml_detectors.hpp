#pragma once

#include "anomaly_base.hpp"
#include <random>
#include <queue>
#include <set>
#include <map>

namespace hala {
namespace anomaly {

// 孤立森林节点
struct IsolationTreeNode {
    bool is_leaf;
    size_t split_feature;
    double split_value;
    size_t size;
    std::unique_ptr<IsolationTreeNode> left;
    std::unique_ptr<IsolationTreeNode> right;

    IsolationTreeNode() : is_leaf(true), split_feature(0), split_value(0.0), size(0) {}
};

// 孤立森林
class IsolationForest : public AnomalyDetectorBase {
public:
    IsolationForest(size_t n_trees = 100, size_t max_samples = 256, size_t max_depth = 10)
        : n_trees_(n_trees), max_samples_(max_samples), max_depth_(max_depth) {
        rng_.seed(42);
    }

    void fit(const std::vector<std::vector<double>>& data) override {
        trees_.clear();
        size_t n_samples = data.size();

        for (size_t t = 0; t < n_trees_; ++t) {
            // 随机采样
            size_t sample_size = std::min(max_samples_, n_samples);
            std::vector<size_t> indices(n_samples);
            std::iota(indices.begin(), indices.end(), 0);
            std::shuffle(indices.begin(), indices.end(), rng_);
            indices.resize(sample_size);

            std::vector<std::vector<double>> sample_data;
            for (size_t idx : indices) {
                sample_data.push_back(data[idx]);
            }

            // 构建树
            trees_.push_back(build_tree(sample_data, 0));
        }
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        return AnomalyResult();
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "Isolation Forest";

        if (trees_.empty()) {
            fit(data);
        }

        size_t n_samples = data.size();
        result.scores.resize(n_samples);
        result.is_anomaly.resize(n_samples);

        // 计算异常分数
        for (size_t i = 0; i < n_samples; ++i) {
            double avg_path_length = 0.0;
            for (const auto& tree : trees_) {
                avg_path_length += compute_path_length(tree.get(), data[i], 0);
            }
            avg_path_length /= n_trees_;

            // 归一化分数
            double c = compute_c(max_samples_);
            result.scores[i] = std::pow(2.0, -avg_path_length / c);
        }

        // 根据contamination确定阈值
        std::vector<double> sorted_scores = result.scores;
        std::sort(sorted_scores.begin(), sorted_scores.end(), std::greater<double>());
        size_t threshold_idx = static_cast<size_t>(contamination_ * n_samples);
        result.threshold = sorted_scores[threshold_idx];

        for (size_t i = 0; i < n_samples; ++i) {
            result.is_anomaly[i] = result.scores[i] > result.threshold;
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    size_t n_trees_;
    size_t max_samples_;
    size_t max_depth_;
    std::mt19937 rng_;
    std::vector<std::unique_ptr<IsolationTreeNode>> trees_;

    std::unique_ptr<IsolationTreeNode> build_tree(
        const std::vector<std::vector<double>>& data, size_t depth) {

        auto node = std::make_unique<IsolationTreeNode>();
        node->size = data.size();

        if (depth >= max_depth_ || data.size() <= 1) {
            node->is_leaf = true;
            return node;
        }

        // 随机选择特征和分割点
        size_t n_features = data[0].size();
        std::uniform_int_distribution<size_t> feature_dist(0, n_features - 1);
        node->split_feature = feature_dist(rng_);

        // 找到该特征的范围
        double min_val = data[0][node->split_feature];
        double max_val = data[0][node->split_feature];
        for (const auto& sample : data) {
            min_val = std::min(min_val, sample[node->split_feature]);
            max_val = std::max(max_val, sample[node->split_feature]);
        }

        if (max_val - min_val < 1e-10) {
            node->is_leaf = true;
            return node;
        }

        std::uniform_real_distribution<double> split_dist(min_val, max_val);
        node->split_value = split_dist(rng_);
        node->is_leaf = false;

        // 分割数据
        std::vector<std::vector<double>> left_data, right_data;
        for (const auto& sample : data) {
            if (sample[node->split_feature] < node->split_value) {
                left_data.push_back(sample);
            } else {
                right_data.push_back(sample);
            }
        }

        if (!left_data.empty()) {
            node->left = build_tree(left_data, depth + 1);
        }
        if (!right_data.empty()) {
            node->right = build_tree(right_data, depth + 1);
        }

        return node;
    }

    double compute_path_length(IsolationTreeNode* node,
                               const std::vector<double>& sample,
                               size_t depth) {
        if (node->is_leaf) {
            return depth + compute_c(node->size);
        }

        if (sample[node->split_feature] < node->split_value && node->left) {
            return compute_path_length(node->left.get(), sample, depth + 1);
        } else if (node->right) {
            return compute_path_length(node->right.get(), sample, depth + 1);
        }

        return depth;
    }

    double compute_c(size_t n) {
        if (n <= 1) return 0.0;
        return 2.0 * (std::log(n - 1) + 0.5772156649) - 2.0 * (n - 1) / n;
    }
};

// LOF (局部离群因子)
class LOFDetector : public AnomalyDetectorBase {
public:
    explicit LOFDetector(size_t n_neighbors = 20) : n_neighbors_(n_neighbors) {}

    void fit(const std::vector<std::vector<double>>& data) override {
        training_data_ = data;
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        return AnomalyResult();
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "LOF";

        if (data.empty()) return result;

        size_t n_samples = data.size();
        result.scores.resize(n_samples);
        result.is_anomaly.resize(n_samples);

        // 计算每个点的LOF
        for (size_t i = 0; i < n_samples; ++i) {
            result.scores[i] = compute_lof(data, i);
        }

        // 根据contamination确定阈值
        std::vector<double> sorted_scores = result.scores;
        std::sort(sorted_scores.begin(), sorted_scores.end(), std::greater<double>());
        size_t threshold_idx = static_cast<size_t>(contamination_ * n_samples);
        result.threshold = sorted_scores[threshold_idx];

        for (size_t i = 0; i < n_samples; ++i) {
            result.is_anomaly[i] = result.scores[i] > result.threshold;
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    size_t n_neighbors_;
    std::vector<std::vector<double>> training_data_;

    double euclidean_distance(const std::vector<double>& a,
                             const std::vector<double>& b) {
        double sum = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            double diff = a[i] - b[i];
            sum += diff * diff;
        }
        return std::sqrt(sum);
    }

    std::vector<std::pair<size_t, double>> find_k_neighbors(
        const std::vector<std::vector<double>>& data,
        size_t idx) {

        std::vector<std::pair<size_t, double>> distances;
        for (size_t i = 0; i < data.size(); ++i) {
            if (i != idx) {
                double dist = euclidean_distance(data[idx], data[i]);
                distances.push_back({i, dist});
            }
        }

        std::sort(distances.begin(), distances.end(),
                 [](const auto& a, const auto& b) { return a.second < b.second; });

        size_t k = std::min(n_neighbors_, distances.size());
        distances.resize(k);
        return distances;
    }

    double compute_lrd(const std::vector<std::vector<double>>& data,
                      size_t idx,
                      const std::vector<std::pair<size_t, double>>& neighbors) {
        double sum_reachability = 0.0;

        for (const auto& [neighbor_idx, dist] : neighbors) {
            auto neighbor_neighbors = find_k_neighbors(data, neighbor_idx);
            double k_distance = neighbor_neighbors.back().second;
            double reachability_dist = std::max(dist, k_distance);
            sum_reachability += reachability_dist;
        }

        return neighbors.size() / (sum_reachability + 1e-10);
    }

    double compute_lof(const std::vector<std::vector<double>>& data, size_t idx) {
        auto neighbors = find_k_neighbors(data, idx);
        double lrd_p = compute_lrd(data, idx, neighbors);

        double sum_lrd_ratio = 0.0;
        for (const auto& [neighbor_idx, _] : neighbors) {
            auto neighbor_neighbors = find_k_neighbors(data, neighbor_idx);
            double lrd_o = compute_lrd(data, neighbor_idx, neighbor_neighbors);
            sum_lrd_ratio += lrd_o / (lrd_p + 1e-10);
        }

        return sum_lrd_ratio / neighbors.size();
    }
};

// DBSCAN聚类异常检测
class DBSCANDetector : public AnomalyDetectorBase {
public:
    DBSCANDetector(double eps = 0.5, size_t min_samples = 5)
        : eps_(eps), min_samples_(min_samples) {}

    AnomalyResult detect(const std::vector<double>& data) override {
        return AnomalyResult();
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "DBSCAN";
        result.threshold = eps_;

        if (data.empty()) return result;

        size_t n_samples = data.size();
        std::vector<int> labels(n_samples, -1); // -1表示噪声点
        int cluster_id = 0;

        for (size_t i = 0; i < n_samples; ++i) {
            if (labels[i] != -1) continue;

            auto neighbors = find_neighbors(data, i);
            if (neighbors.size() < min_samples_) {
                labels[i] = -1; // 噪声点
                continue;
            }

            // 扩展聚类
            labels[i] = cluster_id;
            std::queue<size_t> seed_queue;
            for (size_t neighbor : neighbors) {
                seed_queue.push(neighbor);
            }

            while (!seed_queue.empty()) {
                size_t current = seed_queue.front();
                seed_queue.pop();

                if (labels[current] == -1) {
                    labels[current] = cluster_id;
                } else if (labels[current] != -1) {
                    continue;
                }

                labels[current] = cluster_id;
                auto current_neighbors = find_neighbors(data, current);
                if (current_neighbors.size() >= min_samples_) {
                    for (size_t neighbor : current_neighbors) {
                        if (labels[neighbor] == -1) {
                            seed_queue.push(neighbor);
                        }
                    }
                }
            }

            cluster_id++;
        }

        // 噪声点为异常
        result.scores.resize(n_samples, 0.0);
        result.is_anomaly.resize(n_samples, false);

        for (size_t i = 0; i < n_samples; ++i) {
            result.is_anomaly[i] = (labels[i] == -1);
            result.scores[i] = result.is_anomaly[i] ? 1.0 : 0.0;
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    double eps_;
    size_t min_samples_;

    double euclidean_distance(const std::vector<double>& a,
                             const std::vector<double>& b) {
        double sum = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            double diff = a[i] - b[i];
            sum += diff * diff;
        }
        return std::sqrt(sum);
    }

    std::vector<size_t> find_neighbors(const std::vector<std::vector<double>>& data,
                                       size_t idx) {
        std::vector<size_t> neighbors;
        for (size_t i = 0; i < data.size(); ++i) {
            if (i != idx && euclidean_distance(data[idx], data[i]) <= eps_) {
                neighbors.push_back(i);
            }
        }
        return neighbors;
    }
};

// K-means异常检测
class KMeansAnomalyDetector : public AnomalyDetectorBase {
public:
    KMeansAnomalyDetector(size_t n_clusters = 8, size_t max_iters = 100)
        : n_clusters_(n_clusters), max_iters_(max_iters) {
        rng_.seed(42);
    }

    void fit(const std::vector<std::vector<double>>& data) override {
        if (data.empty()) return;

        size_t n_samples = data.size();
        size_t n_features = data[0].size();

        // 初始化聚类中心
        centroids_.clear();
        std::vector<size_t> indices(n_samples);
        std::iota(indices.begin(), indices.end(), 0);
        std::shuffle(indices.begin(), indices.end(), rng_);

        for (size_t i = 0; i < n_clusters_ && i < n_samples; ++i) {
            centroids_.push_back(data[indices[i]]);
        }

        // K-means迭代
        for (size_t iter = 0; iter < max_iters_; ++iter) {
            std::vector<std::vector<size_t>> clusters(n_clusters_);

            // 分配样本到最近的聚类中心
            for (size_t i = 0; i < n_samples; ++i) {
                size_t nearest_cluster = 0;
                double min_dist = euclidean_distance(data[i], centroids_[0]);

                for (size_t j = 1; j < n_clusters_; ++j) {
                    double dist = euclidean_distance(data[i], centroids_[j]);
                    if (dist < min_dist) {
                        min_dist = dist;
                        nearest_cluster = j;
                    }
                }

                clusters[nearest_cluster].push_back(i);
            }

            // 更新聚类中心
            bool changed = false;
            for (size_t j = 0; j < n_clusters_; ++j) {
                if (clusters[j].empty()) continue;

                std::vector<double> new_centroid(n_features, 0.0);
                for (size_t idx : clusters[j]) {
                    for (size_t k = 0; k < n_features; ++k) {
                        new_centroid[k] += data[idx][k];
                    }
                }

                for (size_t k = 0; k < n_features; ++k) {
                    new_centroid[k] /= clusters[j].size();
                }

                if (euclidean_distance(new_centroid, centroids_[j]) > 1e-6) {
                    changed = true;
                    centroids_[j] = new_centroid;
                }
            }

            if (!changed) break;
        }
    }

    AnomalyResult detect(const std::vector<double>& data) override {
        return AnomalyResult();
    }

    AnomalyResult detect(const std::vector<std::vector<double>>& data) override {
        AnomalyResult result;
        result.method = "K-Means Anomaly Detection";

        if (centroids_.empty()) {
            fit(data);
        }

        size_t n_samples = data.size();
        result.scores.resize(n_samples);
        result.is_anomaly.resize(n_samples);

        // 计算每个点到最近聚类中心的距离
        for (size_t i = 0; i < n_samples; ++i) {
            double min_dist = euclidean_distance(data[i], centroids_[0]);
            for (size_t j = 1; j < centroids_.size(); ++j) {
                double dist = euclidean_distance(data[i], centroids_[j]);
                min_dist = std::min(min_dist, dist);
            }
            result.scores[i] = min_dist;
        }

        // 根据contamination确定阈值
        std::vector<double> sorted_scores = result.scores;
        std::sort(sorted_scores.begin(), sorted_scores.end(), std::greater<double>());
        size_t threshold_idx = static_cast<size_t>(contamination_ * n_samples);
        result.threshold = sorted_scores[threshold_idx];

        for (size_t i = 0; i < n_samples; ++i) {
            result.is_anomaly[i] = result.scores[i] > result.threshold;
            if (result.is_anomaly[i]) {
                result.anomaly_indices.push_back(i);
            }
        }

        return result;
    }

private:
    size_t n_clusters_;
    size_t max_iters_;
    std::mt19937 rng_;
    std::vector<std::vector<double>> centroids_;

    double euclidean_distance(const std::vector<double>& a,
                             const std::vector<double>& b) {
        double sum = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            double diff = a[i] - b[i];
            sum += diff * diff;
        }
        return std::sqrt(sum);
    }
};

} // namespace anomaly
} // namespace hala
