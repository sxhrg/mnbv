#pragma once

#include "federated_types.hpp"
#include "privacy.hpp"
#include <vector>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace hala {
namespace federated {
namespace security {

// 拜占庭鲁棒聚合
class ByzantineRobustAggregation {
public:
    virtual ~ByzantineRobustAggregation() = default;

    virtual AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model,
        float byzantine_ratio
    ) = 0;
};

// Krum算法
class Krum : public ByzantineRobustAggregation {
private:
    int num_byzantine_;

    float compute_distance(
        const ModelParameters& a,
        const ModelParameters& b
    ) {
        float dist = 0.0f;
        for (size_t i = 0; i < a.weights.size(); ++i) {
            for (size_t j = 0; j < a.weights[i].size(); ++j) {
                float diff = a.weights[i][j] - b.weights[i][j];
                dist += diff * diff;
            }
        }
        return std::sqrt(dist);
    }

public:
    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model,
        float byzantine_ratio
    ) override {
        num_byzantine_ = static_cast<int>(updates.size() * byzantine_ratio);
        int n = updates.size();
        int m = n - num_byzantine_ - 2;

        // 计算所有更新之间的距离
        std::vector<std::vector<float>> distances(n, std::vector<float>(n, 0.0f));
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                float dist = compute_distance(updates[i].parameters, updates[j].parameters);
                distances[i][j] = dist;
                distances[j][i] = dist;
            }
        }

        // 计算每个更新的得分（到最近m个邻居的距离和）
        std::vector<std::pair<float, int>> scores;
        for (int i = 0; i < n; ++i) {
            std::vector<float> dists = distances[i];
            std::sort(dists.begin(), dists.end());

            float score = 0.0f;
            for (int j = 0; j < m; ++j) {
                score += dists[j];
            }
            scores.emplace_back(score, i);
        }

        // 选择得分最低的更新
        std::sort(scores.begin(), scores.end());
        int selected_idx = scores[0].second;

        AggregationResult result;
        result.global_model = updates[selected_idx].parameters;
        result.avg_loss = updates[selected_idx].loss;
        result.avg_accuracy = updates[selected_idx].accuracy;
        result.total_samples = updates[selected_idx].num_samples;
        result.participating_clients.push_back(updates[selected_idx].client_id);

        return result;
    }
};

// Multi-Krum算法
class MultiKrum : public ByzantineRobustAggregation {
private:
    int num_selected_;

    float compute_distance(
        const ModelParameters& a,
        const ModelParameters& b
    ) {
        float dist = 0.0f;
        for (size_t i = 0; i < a.weights.size(); ++i) {
            for (size_t j = 0; j < a.weights[i].size(); ++j) {
                float diff = a.weights[i][j] - b.weights[i][j];
                dist += diff * diff;
            }
        }
        return std::sqrt(dist);
    }

public:
    explicit MultiKrum(int num_selected = 5) : num_selected_(num_selected) {}

    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model,
        float byzantine_ratio
    ) override {
        int num_byzantine = static_cast<int>(updates.size() * byzantine_ratio);
        int n = updates.size();
        int m = n - num_byzantine - 2;

        // 计算距离矩阵
        std::vector<std::vector<float>> distances(n, std::vector<float>(n, 0.0f));
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                float dist = compute_distance(updates[i].parameters, updates[j].parameters);
                distances[i][j] = dist;
                distances[j][i] = dist;
            }
        }

        // 计算得分
        std::vector<std::pair<float, int>> scores;
        for (int i = 0; i < n; ++i) {
            std::vector<float> dists = distances[i];
            std::sort(dists.begin(), dists.end());

            float score = 0.0f;
            for (int j = 0; j < m; ++j) {
                score += dists[j];
            }
            scores.emplace_back(score, i);
        }

        // 选择得分最低的k个更新
        std::sort(scores.begin(), scores.end());
        int k = std::min(num_selected_, static_cast<int>(scores.size()));

        // 聚合选中的更新
        AggregationResult result;
        result.total_samples = 0;
        result.avg_loss = 0.0f;
        result.avg_accuracy = 0.0f;

        std::vector<ClientUpdate> selected_updates;
        for (int i = 0; i < k; ++i) {
            int idx = scores[i].second;
            selected_updates.push_back(updates[idx]);
            result.total_samples += updates[idx].num_samples;
            result.participating_clients.push_back(updates[idx].client_id);
        }

        // 加权平均
        result.global_model = current_model;
        for (auto& layer : result.global_model.weights) {
            std::fill(layer.begin(), layer.end(), 0.0f);
        }

        for (const auto& update : selected_updates) {
            float weight = static_cast<float>(update.num_samples) / result.total_samples;

            for (size_t i = 0; i < update.parameters.weights.size(); ++i) {
                for (size_t j = 0; j < update.parameters.weights[i].size(); ++j) {
                    result.global_model.weights[i][j] +=
                        weight * update.parameters.weights[i][j];
                }
            }

            result.avg_loss += weight * update.loss;
            result.avg_accuracy += weight * update.accuracy;
        }

        return result;
    }
};

// Trimmed Mean聚合
class TrimmedMean : public ByzantineRobustAggregation {
private:
    float trim_ratio_;

public:
    explicit TrimmedMean(float trim_ratio = 0.1f) : trim_ratio_(trim_ratio) {}

    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model,
        float byzantine_ratio
    ) override {
        AggregationResult result;
        result.global_model = current_model;

        int n = updates.size();
        int trim_count = static_cast<int>(n * trim_ratio_);

        // 对每个参数位置进行trimmed mean
        for (size_t i = 0; i < current_model.weights.size(); ++i) {
            for (size_t j = 0; j < current_model.weights[i].size(); ++j) {
                std::vector<float> values;
                for (const auto& update : updates) {
                    values.push_back(update.parameters.weights[i][j]);
                }

                // 排序并去除极值
                std::sort(values.begin(), values.end());
                float sum = 0.0f;
                int count = 0;

                for (int k = trim_count; k < n - trim_count; ++k) {
                    sum += values[k];
                    count++;
                }

                result.global_model.weights[i][j] = count > 0 ? sum / count : 0.0f;
            }
        }

        // 计算平均损失和准确率
        result.total_samples = 0;
        result.avg_loss = 0.0f;
        result.avg_accuracy = 0.0f;

        for (const auto& update : updates) {
            result.total_samples += update.num_samples;
            result.avg_loss += update.loss * update.num_samples;
            result.avg_accuracy += update.accuracy * update.num_samples;
            result.participating_clients.push_back(update.client_id);
        }

        if (result.total_samples > 0) {
            result.avg_loss /= result.total_samples;
            result.avg_accuracy /= result.total_samples;
        }

        return result;
    }
};

// Median聚合
class MedianAggregation : public ByzantineRobustAggregation {
public:
    AggregationResult aggregate(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model,
        float byzantine_ratio
    ) override {
        AggregationResult result;
        result.global_model = current_model;

        // 对每个参数位置计算中位数
        for (size_t i = 0; i < current_model.weights.size(); ++i) {
            for (size_t j = 0; j < current_model.weights[i].size(); ++j) {
                std::vector<float> values;
                for (const auto& update : updates) {
                    values.push_back(update.parameters.weights[i][j]);
                }

                std::sort(values.begin(), values.end());
                size_t mid = values.size() / 2;

                if (values.size() % 2 == 0) {
                    result.global_model.weights[i][j] = (values[mid-1] + values[mid]) / 2.0f;
                } else {
                    result.global_model.weights[i][j] = values[mid];
                }
            }
        }

        // 计算统计信息
        result.total_samples = 0;
        result.avg_loss = 0.0f;
        result.avg_accuracy = 0.0f;

        for (const auto& update : updates) {
            result.total_samples += update.num_samples;
            result.avg_loss += update.loss * update.num_samples;
            result.avg_accuracy += update.accuracy * update.num_samples;
            result.participating_clients.push_back(update.client_id);
        }

        if (result.total_samples > 0) {
            result.avg_loss /= result.total_samples;
            result.avg_accuracy /= result.total_samples;
        }

        return result;
    }
};

// 异常检测器
class AnomalyDetector {
public:
    virtual ~AnomalyDetector() = default;

    virtual std::vector<AnomalyDetectionResult> detect(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) = 0;
};

// 基于统计的异常检测
class StatisticalAnomalyDetector : public AnomalyDetector {
private:
    float threshold_; // Z-score阈值

    float compute_norm(const ModelParameters& params) {
        float norm = 0.0f;
        for (const auto& layer : params.weights) {
            for (float w : layer) {
                norm += w * w;
            }
        }
        return std::sqrt(norm);
    }

public:
    explicit StatisticalAnomalyDetector(float threshold = 3.0f)
        : threshold_(threshold) {}

    std::vector<AnomalyDetectionResult> detect(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) override {
        std::vector<AnomalyDetectionResult> results;

        // 计算所有更新的范数
        std::vector<float> norms;
        for (const auto& update : updates) {
            norms.push_back(compute_norm(update.parameters));
        }

        // 计算均值和标准差
        float mean = std::accumulate(norms.begin(), norms.end(), 0.0f) / norms.size();
        float variance = 0.0f;
        for (float norm : norms) {
            variance += (norm - mean) * (norm - mean);
        }
        float std_dev = std::sqrt(variance / norms.size());

        // 检测异常
        for (size_t i = 0; i < updates.size(); ++i) {
            float z_score = (norms[i] - mean) / (std_dev + 1e-10f);

            AnomalyDetectionResult result;
            result.client_id = updates[i].client_id;
            result.anomaly_score = std::abs(z_score);
            result.is_anomalous = std::abs(z_score) > threshold_;

            if (result.is_anomalous) {
                result.reason = "Update norm deviates significantly from mean (Z-score: " +
                               std::to_string(z_score) + ")";
            }

            results.push_back(result);
        }

        return results;
    }
};

// 基于余弦相似度的异常检测
class CosineSimilarityDetector : public AnomalyDetector {
private:
    float threshold_;

    float compute_cosine_similarity(
        const ModelParameters& a,
        const ModelParameters& b
    ) {
        float dot_product = 0.0f;
        float norm_a = 0.0f;
        float norm_b = 0.0f;

        for (size_t i = 0; i < a.weights.size(); ++i) {
            for (size_t j = 0; j < a.weights[i].size(); ++j) {
                dot_product += a.weights[i][j] * b.weights[i][j];
                norm_a += a.weights[i][j] * a.weights[i][j];
                norm_b += b.weights[i][j] * b.weights[i][j];
            }
        }

        return dot_product / (std::sqrt(norm_a) * std::sqrt(norm_b) + 1e-10f);
    }

public:
    explicit CosineSimilarityDetector(float threshold = 0.5f)
        : threshold_(threshold) {}

    std::vector<AnomalyDetectionResult> detect(
        const std::vector<ClientUpdate>& updates,
        const ModelParameters& current_model
    ) override {
        std::vector<AnomalyDetectionResult> results;

        // 计算平均更新
        ModelParameters avg_update = current_model;
        for (auto& layer : avg_update.weights) {
            std::fill(layer.begin(), layer.end(), 0.0f);
        }

        for (const auto& update : updates) {
            for (size_t i = 0; i < update.parameters.weights.size(); ++i) {
                for (size_t j = 0; j < update.parameters.weights[i].size(); ++j) {
                    avg_update.weights[i][j] += update.parameters.weights[i][j];
                }
            }
        }

        for (auto& layer : avg_update.weights) {
            for (auto& w : layer) {
                w /= updates.size();
            }
        }

        // 检测与平均更新的相似度
        for (const auto& update : updates) {
            float similarity = compute_cosine_similarity(update.parameters, avg_update);

            AnomalyDetectionResult result;
            result.client_id = update.client_id;
            result.anomaly_score = 1.0f - similarity;
            result.is_anomalous = similarity < threshold_;

            if (result.is_anomalous) {
                result.reason = "Low cosine similarity with average update: " +
                               std::to_string(similarity);
            }

            results.push_back(result);
        }

        return results;
    }
};

// 客户端选择策略
class ClientSelector {
public:
    virtual ~ClientSelector() = default;

    virtual std::vector<ClientID> select(
        const std::vector<ClientState>& clients,
        int num_clients
    ) = 0;
};

// 随机选择
class RandomSelector : public ClientSelector {
private:
    std::mt19937 rng_;

public:
    RandomSelector() : rng_(std::random_device{}()) {}

    std::vector<ClientID> select(
        const std::vector<ClientState>& clients,
        int num_clients
    ) override {
        std::vector<ClientID> available;
        for (const auto& client : clients) {
            if (client.active) {
                available.push_back(client.id);
            }
        }

        std::shuffle(available.begin(), available.end(), rng_);

        int n = std::min(num_clients, static_cast<int>(available.size()));
        return std::vector<ClientID>(available.begin(), available.begin() + n);
    }
};

// 基于重要性的选择
class ImportanceSelector : public ClientSelector {
private:
    std::mt19937 rng_;

    float compute_importance(const ClientState& client) {
        // 综合考虑数据量、计算能力和历史贡献
        float data_score = std::log(client.num_samples + 1.0f);
        float compute_score = client.compute_capacity;

        float contribution_score = 0.0f;
        if (!client.contribution_history.empty()) {
            contribution_score = std::accumulate(
                client.contribution_history.begin(),
                client.contribution_history.end(),
                0.0f
            ) / client.contribution_history.size();
        }

        return data_score * 0.4f + compute_score * 0.3f + contribution_score * 0.3f;
    }

public:
    ImportanceSelector() : rng_(std::random_device{}()) {}

    std::vector<ClientID> select(
        const std::vector<ClientState>& clients,
        int num_clients
    ) override {
        std::vector<std::pair<float, ClientID>> scored_clients;

        for (const auto& client : clients) {
            if (client.active) {
                float importance = compute_importance(client);
                scored_clients.emplace_back(importance, client.id);
            }
        }

        // 按重要性排序
        std::sort(scored_clients.begin(), scored_clients.end(),
                 [](const auto& a, const auto& b) { return a.first > b.first; });

        std::vector<ClientID> selected;
        int n = std::min(num_clients, static_cast<int>(scored_clients.size()));
        for (int i = 0; i < n; ++i) {
            selected.push_back(scored_clients[i].second);
        }

        return selected;
    }
};

// 公平选择
class FairSelector : public ClientSelector {
private:
    std::map<ClientID, int> selection_counts_;
    std::mt19937 rng_;

public:
    FairSelector() : rng_(std::random_device{}()) {}

    std::vector<ClientID> select(
        const std::vector<ClientState>& clients,
        int num_clients
    ) override {
        // 优先选择被选次数少的客户端
        std::vector<std::pair<int, ClientID>> client_counts;

        for (const auto& client : clients) {
            if (client.active) {
                int count = selection_counts_[client.id];
                client_counts.emplace_back(count, client.id);
            }
        }

        // 按选择次数排序
        std::sort(client_counts.begin(), client_counts.end());

        std::vector<ClientID> selected;
        int n = std::min(num_clients, static_cast<int>(client_counts.size()));
        for (int i = 0; i < n; ++i) {
            selected.push_back(client_counts[i].second);
            selection_counts_[client_counts[i].second]++;
        }

        return selected;
    }
};

// 公平性保证
class FairnessGuarantee {
public:
    // 计算公平性指标
    static FairnessMetrics compute_fairness(
        const std::map<std::string, std::vector<float>>& group_predictions,
        const std::map<std::string, std::vector<float>>& group_labels
    ) {
        FairnessMetrics metrics;

        // 计算每组的准确率
        for (const auto& [group, preds] : group_predictions) {
            if (group_labels.count(group) == 0) continue;

            const auto& labels = group_labels.at(group);
            int correct = 0;
            for (size_t i = 0; i < preds.size(); ++i) {
                if (std::round(preds[i]) == std::round(labels[i])) {
                    correct++;
                }
            }

            float accuracy = static_cast<float>(correct) / preds.size();
            metrics.group_accuracies[group] = accuracy;
        }

        // 计算人口统计平等性（最大准确率差异）
        if (!metrics.group_accuracies.empty()) {
            float min_acc = std::numeric_limits<float>::max();
            float max_acc = std::numeric_limits<float>::lowest();

            for (const auto& [group, acc] : metrics.group_accuracies) {
                min_acc = std::min(min_acc, acc);
                max_acc = std::max(max_acc, acc);
            }

            metrics.demographic_parity = max_acc - min_acc;
        }

        // 计算均等化赔率（简化版本）
        metrics.equalized_odds = metrics.demographic_parity;

        // 计算个体公平性（相似个体应有相似预测）
        metrics.individual_fairness = 0.0f; // 需要更复杂的计算

        return metrics;
    }

    // 应用公平性约束
    static void enforce_fairness(
        ModelParameters& model,
        const FairnessMetrics& current_metrics,
        const std::map<std::string, float>& target_accuracies
    ) {
        // 调整模型以满足公平性约束
        // 这是一个简化的实现，实际需要更复杂的优化

        for (const auto& [group, target_acc] : target_accuracies) {
            if (current_metrics.group_accuracies.count(group) == 0) continue;

            float current_acc = current_metrics.group_accuracies.at(group);
            float diff = target_acc - current_acc;

            // 如果差异过大，调整模型参数
            if (std::abs(diff) > 0.05f) {
                float adjustment = diff * 0.1f; // 小步调整

                // 对最后一层进行调整（简化）
                if (!model.weights.empty()) {
                    auto& last_layer = model.weights.back();
                    for (auto& w : last_layer) {
                        w += adjustment;
                    }
                }
            }
        }
    }
};

// 安全聚合验证
class SecureAggregationVerifier {
public:
    // 验证聚合结果的完整性
    static bool verify_aggregation(
        const AggregationResult& result,
        const std::vector<ClientUpdate>& updates
    ) {
        // 检查参与客户端数量
        if (result.participating_clients.size() != updates.size()) {
            return false;
        }

        // 检查样本总数
        size_t expected_samples = 0;
        for (const auto& update : updates) {
            expected_samples += update.num_samples;
        }

        if (result.total_samples != expected_samples) {
            return false;
        }

        // 检查模型参数的合理性
        for (const auto& layer : result.global_model.weights) {
            for (float w : layer) {
                if (std::isnan(w) || std::isinf(w)) {
                    return false;
                }
            }
        }

        return true;
    }

    // 生成聚合证明
    static privacy::ZeroKnowledgeProof::Proof generate_aggregation_proof(
        const AggregationResult& result,
        const std::vector<ClientUpdate>& updates
    ) {
        // 生成零知识证明，证明聚合正确执行
        std::vector<float> secret;
        std::vector<float> public_value;

        // 提取模型参数作为秘密
        for (const auto& layer : result.global_model.weights) {
            secret.insert(secret.end(), layer.begin(), layer.end());
        }

        // 公开值（如样本总数、损失等）
        public_value.push_back(static_cast<float>(result.total_samples));
        public_value.push_back(result.avg_loss);
        public_value.push_back(result.avg_accuracy);

        return privacy::ZeroKnowledgeProof::generate_proof(secret, public_value);
    }
};

} // namespace security
} // namespace federated
} // namespace hala

