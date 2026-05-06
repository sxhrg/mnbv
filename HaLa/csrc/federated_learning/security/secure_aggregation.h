#pragma once

#include "../tensor.h"
#include "../federated_types.h"
#include "../privacy/privacy_mechanisms.h"
#include <vector>
#include <algorithm>
#include <cmath>
#include <random>

namespace hala {
namespace federated {
namespace security {

// 拜占庭鲁棒聚合
template<typename T>
class ByzantineRobustAggregation {
public:
    virtual ~ByzantineRobustAggregation() = default;

    virtual ModelParameters<T> aggregate(
        const std::vector<ClientUpdate<T>>& updates) = 0;
};

// Krum聚合
template<typename T>
class Krum : public ByzantineRobustAggregation<T> {
public:
    Krum(int num_byzantine = 0) : num_byzantine_(num_byzantine) {}

    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) override {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        int n = updates.size();
        int m = num_byzantine_;

        // 计算所有更新之间的距离
        std::vector<std::vector<double>> distances(n, std::vector<double>(n, 0.0));

        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                double dist = compute_distance(
                    updates[i].parameters, updates[j].parameters);
                distances[i][j] = dist;
                distances[j][i] = dist;
            }
        }

        // 计算每个更新的得分（到最近n-m-2个邻居的距离和）
        std::vector<double> scores(n, 0.0);
        for (int i = 0; i < n; ++i) {
            std::vector<double> dists = distances[i];
            std::sort(dists.begin(), dists.end());

            for (int j = 0; j < n - m - 2; ++j) {
                scores[i] += dists[j];
            }
        }

        // 选择得分最小的更新
        int best_idx = 0;
        for (int i = 1; i < n; ++i) {
            if (scores[i] < scores[best_idx]) {
                best_idx = i;
            }
        }

        return updates[best_idx].parameters;
    }

private:
    double compute_distance(
        const ModelParameters<T>& p1,
        const ModelParameters<T>& p2
    ) {
        double dist = 0.0;

        for (const auto& [name, param1] : p1.weights) {
            if (p2.weights.find(name) != p2.weights.end()) {
                auto diff = param1 - p2.weights.at(name);
                dist += diff.norm() * diff.norm();
            }
        }

        return std::sqrt(dist);
    }

    int num_byzantine_;
};

// Multi-Krum聚合
template<typename T>
class MultiKrum : public ByzantineRobustAggregation<T> {
public:
    MultiKrum(int num_byzantine = 0, int num_selected = 1)
        : num_byzantine_(num_byzantine), num_selected_(num_selected) {}

    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) override {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        int n = updates.size();
        int m = num_byzantine_;

        // 计算距离矩阵
        std::vector<std::vector<double>> distances(n, std::vector<double>(n, 0.0));

        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                double dist = compute_distance(
                    updates[i].parameters, updates[j].parameters);
                distances[i][j] = dist;
                distances[j][i] = dist;
            }
        }

        // 计算得分
        std::vector<std::pair<double, int>> scores;
        for (int i = 0; i < n; ++i) {
            std::vector<double> dists = distances[i];
            std::sort(dists.begin(), dists.end());

            double score = 0.0;
            for (int j = 0; j < n - m - 2; ++j) {
                score += dists[j];
            }
            scores.push_back({score, i});
        }

        // 选择得分最小的k个更新
        std::sort(scores.begin(), scores.end());

        ModelParameters<T> global_model;
        int k = std::min(num_selected_, n);

        for (int i = 0; i < k; ++i) {
            int idx = scores[i].second;
            double weight = 1.0 / k;

            for (const auto& [name, param] : updates[idx].parameters.weights) {
                if (global_model.weights.find(name) == global_model.weights.end()) {
                    global_model.weights[name] = param * weight;
                } else {
                    global_model.weights[name] += param * weight;
                }
            }
        }

        global_model.version++;
        return global_model;
    }

private:
    double compute_distance(
        const ModelParameters<T>& p1,
        const ModelParameters<T>& p2
    ) {
        double dist = 0.0;

        for (const auto& [name, param1] : p1.weights) {
            if (p2.weights.find(name) != p2.weights.end()) {
                auto diff = param1 - p2.weights.at(name);
                dist += diff.norm() * diff.norm();
            }
        }

        return std::sqrt(dist);
    }

    int num_byzantine_;
    int num_selected_;
};

// Trimmed Mean聚合
template<typename T>
class TrimmedMean : public ByzantineRobustAggregation<T> {
public:
    TrimmedMean(double trim_ratio = 0.1) : trim_ratio_(trim_ratio) {}

    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) override {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        // 对每个参数分别进行trimmed mean
        for (const auto& [name, _] : updates[0].parameters.weights) {
            std::vector<Tensor<T>> params;
            for (const auto& update : updates) {
                params.push_back(update.parameters.weights.at(name));
            }

            global_model.weights[name] = trimmed_mean(params);
        }

        global_model.version++;
        return global_model;
    }

private:
    Tensor<T> trimmed_mean(const std::vector<Tensor<T>>& tensors) {
        if (tensors.empty()) {
            throw std::runtime_error("Empty tensor list");
        }

        Tensor<T> result(tensors[0].shape(), 0.0);
        int n = tensors.size();
        int trim_count = static_cast<int>(n * trim_ratio_);

        // 对每个元素进行trimmed mean
        for (size_t i = 0; i < result.size(); ++i) {
            std::vector<T> values;
            for (const auto& tensor : tensors) {
                values.push_back(tensor[i]);
            }

            std::sort(values.begin(), values.end());

            // 去掉最大和最小的trim_count个值
            T sum = 0;
            for (int j = trim_count; j < n - trim_count; ++j) {
                sum += values[j];
            }

            result[i] = sum / (n - 2 * trim_count);
        }

        return result;
    }

    double trim_ratio_;
};

// Median聚合
template<typename T>
class MedianAggregation : public ByzantineRobustAggregation<T> {
public:
    MedianAggregation() = default;

    ModelParameters<T> aggregate(const std::vector<ClientUpdate<T>>& updates) override {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        // 对每个参数计算中位数
        for (const auto& [name, _] : updates[0].parameters.weights) {
            std::vector<Tensor<T>> params;
            for (const auto& update : updates) {
                params.push_back(update.parameters.weights.at(name));
            }

            global_model.weights[name] = compute_median(params);
        }

        global_model.version++;
        return global_model;
    }

private:
    Tensor<T> compute_median(const std::vector<Tensor<T>>& tensors) {
        if (tensors.empty()) {
            throw std::runtime_error("Empty tensor list");
        }

        Tensor<T> result(tensors[0].shape());

        // 对每个元素计算中位数
        for (size_t i = 0; i < result.size(); ++i) {
            std::vector<T> values;
            for (const auto& tensor : tensors) {
                values.push_back(tensor[i]);
            }

            std::sort(values.begin(), values.end());

            size_t mid = values.size() / 2;
            if (values.size() % 2 == 0) {
                result[i] = (values[mid - 1] + values[mid]) / 2;
            } else {
                result[i] = values[mid];
            }
        }

        return result;
    }
};

// 异常检测
template<typename T>
class AnomalyDetection {
public:
    AnomalyDetection(double threshold = 3.0) : threshold_(threshold) {}

    // 检测异常客户端
    std::vector<bool> detect_anomalies(const std::vector<ClientUpdate<T>>& updates) {
        std::vector<bool> is_anomaly(updates.size(), false);

        if (updates.size() < 3) {
            return is_anomaly;
        }

        // 计算所有更新的平均值
        ModelParameters<T> mean_model;
        for (const auto& update : updates) {
            for (const auto& [name, param] : update.parameters.weights) {
                if (mean_model.weights.find(name) == mean_model.weights.end()) {
                    mean_model.weights[name] = param * (1.0 / updates.size());
                } else {
                    mean_model.weights[name] += param * (1.0 / updates.size());
                }
            }
        }

        // 计算标准差
        std::map<std::string, double> std_devs;
        for (const auto& [name, mean_param] : mean_model.weights) {
            double variance = 0.0;

            for (const auto& update : updates) {
                auto diff = update.parameters.weights.at(name) - mean_param;
                variance += diff.norm() * diff.norm();
            }

            std_devs[name] = std::sqrt(variance / updates.size());
        }

        // 检测异常
        for (size_t i = 0; i < updates.size(); ++i) {
            double total_deviation = 0.0;

            for (const auto& [name, param] : updates[i].parameters.weights) {
                auto diff = param - mean_model.weights[name];
                double deviation = diff.norm() / (std_devs[name] + 1e-8);
                total_deviation += deviation;
            }

            if (total_deviation > threshold_ * mean_model.weights.size()) {
                is_anomaly[i] = true;
            }
        }

        return is_anomaly;
    }

    // 基于损失的异常检测
    std::vector<bool> detect_by_loss(
        const std::vector<ClientUpdate<T>>& updates,
        double loss_threshold = 2.0
    ) {
        std::vector<bool> is_anomaly(updates.size(), false);

        // 计算平均损失
        double mean_loss = 0.0;
        for (const auto& update : updates) {
            mean_loss += update.loss;
        }
        mean_loss /= updates.size();

        // 计算损失标准差
        double variance = 0.0;
        for (const auto& update : updates) {
            double diff = update.loss - mean_loss;
            variance += diff * diff;
        }
        double std_dev = std::sqrt(variance / updates.size());

        // 检测异常
        for (size_t i = 0; i < updates.size(); ++i) {
            double z_score = std::abs(updates[i].loss - mean_loss) / (std_dev + 1e-8);
            if (z_score > loss_threshold) {
                is_anomaly[i] = true;
            }
        }

        return is_anomaly;
    }

private:
    double threshold_;
};

// 客户端选择
template<typename T>
class ClientSelection {
public:
    ClientSelection(double selection_ratio = 1.0)
        : selection_ratio_(selection_ratio), rng_(std::random_device{}()) {}

    // 随机选择
    std::vector<int> random_selection(int num_clients) {
        int num_selected = static_cast<int>(num_clients * selection_ratio_);
        if (num_selected == 0) num_selected = 1;

        std::vector<int> all_clients(num_clients);
        for (int i = 0; i < num_clients; ++i) {
            all_clients[i] = i;
        }

        std::shuffle(all_clients.begin(), all_clients.end(), rng_);

        return std::vector<int>(all_clients.begin(),
                               all_clients.begin() + num_selected);
    }

    // 基于数据量的选择
    std::vector<int> data_based_selection(
        const std::vector<int>& data_sizes,
        int num_to_select
    ) {
        std::vector<std::pair<int, int>> clients;
        for (size_t i = 0; i < data_sizes.size(); ++i) {
            clients.push_back({data_sizes[i], i});
        }

        std::sort(clients.begin(), clients.end(), std::greater<>());

        std::vector<int> selected;
        for (int i = 0; i < std::min(num_to_select, static_cast<int>(clients.size())); ++i) {
            selected.push_back(clients[i].second);
        }

        return selected;
    }

    // 基于重要性的选择
    std::vector<int> importance_based_selection(
        const std::vector<double>& importance_scores,
        int num_to_select
    ) {
        std::vector<std::pair<double, int>> clients;
        for (size_t i = 0; i < importance_scores.size(); ++i) {
            clients.push_back({importance_scores[i], i});
        }

        std::sort(clients.begin(), clients.end(), std::greater<>());

        std::vector<int> selected;
        for (int i = 0; i < std::min(num_to_select, static_cast<int>(clients.size())); ++i) {
            selected.push_back(clients[i].second);
        }

        return selected;
    }

private:
    double selection_ratio_;
    std::mt19937 rng_;
};

// 公平性保证
template<typename T>
class FairnessGuarantee {
public:
    FairnessGuarantee(double fairness_weight = 0.1)
        : fairness_weight_(fairness_weight) {}

    // 计算公平性损失
    double compute_fairness_loss(const std::vector<double>& client_losses) {
        if (client_losses.empty()) {
            return 0.0;
        }

        double mean_loss = 0.0;
        for (double loss : client_losses) {
            mean_loss += loss;
        }
        mean_loss /= client_losses.size();

        // 计算方差
        double variance = 0.0;
        for (double loss : client_losses) {
            double diff = loss - mean_loss;
            variance += diff * diff;
        }

        return variance / client_losses.size();
    }

    // q-FFL: q-Fair Federated Learning
    ModelParameters<T> q_fair_aggregate(
        const std::vector<ClientUpdate<T>>& updates,
        double q = 0.5
    ) {
        if (updates.empty()) {
            throw std::runtime_error("No client updates to aggregate");
        }

        ModelParameters<T> global_model;

        // 计算每个客户端的权重（基于损失）
        std::vector<double> weights;
        double total_weight = 0.0;

        for (const auto& update : updates) {
            double weight = std::pow(update.loss, q) * update.num_samples;
            weights.push_back(weight);
            total_weight += weight;
        }

        // 归一化权重
        for (auto& w : weights) {
            w /= total_weight;
        }

        // 加权聚合
        for (size_t i = 0; i < updates.size(); ++i) {
            for (const auto& [name, param] : updates[i].parameters.weights) {
                if (global_model.weights.find(name) == global_model.weights.end()) {
                    global_model.weights[name] = param * weights[i];
                } else {
                    global_model.weights[name] += param * weights[i];
                }
            }
        }

        global_model.version++;
        return global_model;
    }

private:
    double fairness_weight_;
};

} // namespace security
} // namespace federated
} // namespace hala
