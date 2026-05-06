#pragma once

#include "federated_types.hpp"
#include <vector>
#include <cmath>
#include <algorithm>
#include <random>

namespace hala {
namespace federated {
namespace communication {

// 梯度压缩基类
class GradientCompressor {
public:
    virtual ~GradientCompressor() = default;

    virtual std::vector<uint8_t> compress(
        const Gradients& gradients,
        CompressionConfig& config
    ) = 0;

    virtual Gradients decompress(
        const std::vector<uint8_t>& compressed,
        const CompressionConfig& config
    ) = 0;

    virtual float compression_ratio() const = 0;
};

// 量化压缩
class QuantizationCompressor : public GradientCompressor {
private:
    int num_bits_;

    float quantize_value(float value, float min_val, float max_val) {
        int levels = (1 << num_bits_) - 1;
        float normalized = (value - min_val) / (max_val - min_val);
        int quantized = static_cast<int>(normalized * levels);
        return min_val + (quantized / static_cast<float>(levels)) * (max_val - min_val);
    }

public:
    explicit QuantizationCompressor(int num_bits = 8) : num_bits_(num_bits) {}

    std::vector<uint8_t> compress(
        const Gradients& gradients,
        CompressionConfig& config
    ) override {
        std::vector<uint8_t> compressed;

        // 找到最小值和最大值
        float min_val = std::numeric_limits<float>::max();
        float max_val = std::numeric_limits<float>::lowest();

        for (const auto& layer : gradients.weights) {
            for (float g : layer) {
                min_val = std::min(min_val, g);
                max_val = std::max(max_val, g);
            }
        }

        // 存储范围信息
        compressed.insert(compressed.end(),
                         reinterpret_cast<uint8_t*>(&min_val),
                         reinterpret_cast<uint8_t*>(&min_val) + sizeof(float));
        compressed.insert(compressed.end(),
                         reinterpret_cast<uint8_t*>(&max_val),
                         reinterpret_cast<uint8_t*>(&max_val) + sizeof(float));

        // 量化并压缩
        int levels = (1 << num_bits_) - 1;
        for (const auto& layer : gradients.weights) {
            for (float g : layer) {
                float normalized = (g - min_val) / (max_val - min_val);
                int quantized = static_cast<int>(normalized * levels);

                if (num_bits_ == 8) {
                    compressed.push_back(static_cast<uint8_t>(quantized));
                } else if (num_bits_ == 4) {
                    // 打包两个4位值到一个字节
                    static uint8_t buffer = 0;
                    static bool high_nibble = true;
                    if (high_nibble) {
                        buffer = (quantized & 0x0F) << 4;
                    } else {
                        buffer |= (quantized & 0x0F);
                        compressed.push_back(buffer);
                    }
                    high_nibble = !high_nibble;
                }
            }
        }

        return compressed;
    }

    Gradients decompress(
        const std::vector<uint8_t>& compressed,
        const CompressionConfig& config
    ) override {
        Gradients gradients;

        // 读取范围信息
        float min_val, max_val;
        std::memcpy(&min_val, compressed.data(), sizeof(float));
        std::memcpy(&max_val, compressed.data() + sizeof(float), sizeof(float));

        size_t offset = 2 * sizeof(float);
        int levels = (1 << num_bits_) - 1;

        // 解压缩（需要知道原始结构）
        // 这里简化处理，实际需要存储结构信息

        return gradients;
    }

    float compression_ratio() const override {
        return 32.0f / num_bits_; // 从32位浮点压缩到num_bits位
    }
};

// 稀疏化压缩（Top-K）
class SparsificationCompressor : public GradientCompressor {
private:
    float sparsity_;

public:
    explicit SparsificationCompressor(float sparsity = 0.9f)
        : sparsity_(sparsity) {}

    std::vector<uint8_t> compress(
        const Gradients& gradients,
        CompressionConfig& config
    ) override {
        std::vector<uint8_t> compressed;

        // 收集所有梯度及其索引
        std::vector<std::pair<float, size_t>> grad_indices;
        size_t total_idx = 0;

        for (const auto& layer : gradients.weights) {
            for (float g : layer) {
                grad_indices.emplace_back(std::abs(g), total_idx++);
            }
        }

        // 选择Top-K
        size_t k = static_cast<size_t>((1.0f - sparsity_) * grad_indices.size());
        std::partial_sort(grad_indices.begin(),
                         grad_indices.begin() + k,
                         grad_indices.end(),
                         [](const auto& a, const auto& b) {
                             return a.first > b.first;
                         });

        // 存储稀疏表示
        uint32_t num_elements = static_cast<uint32_t>(k);
        compressed.insert(compressed.end(),
                         reinterpret_cast<uint8_t*>(&num_elements),
                         reinterpret_cast<uint8_t*>(&num_elements) + sizeof(uint32_t));

        for (size_t i = 0; i < k; ++i) {
            uint32_t idx = static_cast<uint32_t>(grad_indices[i].second);
            compressed.insert(compressed.end(),
                            reinterpret_cast<uint8_t*>(&idx),
                            reinterpret_cast<uint8_t*>(&idx) + sizeof(uint32_t));

            // 获取原始值（带符号）
            float value = 0.0f;
            size_t current_idx = 0;
            for (const auto& layer : gradients.weights) {
                for (float g : layer) {
                    if (current_idx == grad_indices[i].second) {
                        value = g;
                        break;
                    }
                    current_idx++;
                }
            }

            compressed.insert(compressed.end(),
                            reinterpret_cast<uint8_t*>(&value),
                            reinterpret_cast<uint8_t*>(&value) + sizeof(float));
        }

        return compressed;
    }

    Gradients decompress(
        const std::vector<uint8_t>& compressed,
        const CompressionConfig& config
    ) override {
        Gradients gradients;
        // 解压缩稀疏表示
        return gradients;
    }

    float compression_ratio() const override {
        return 1.0f / (1.0f - sparsity_);
    }
};

// 低秩分解压缩
class LowRankCompressor : public GradientCompressor {
private:
    int rank_;

    void svd_decompose(
        const std::vector<std::vector<float>>& matrix,
        std::vector<std::vector<float>>& U,
        std::vector<float>& S,
        std::vector<std::vector<float>>& V
    ) {
        // 简化的SVD实现（实际应使用高效的线性代数库）
        // 这里仅作为接口示例
    }

public:
    explicit LowRankCompressor(int rank = 10) : rank_(rank) {}

    std::vector<uint8_t> compress(
        const Gradients& gradients,
        CompressionConfig& config
    ) override {
        std::vector<uint8_t> compressed;

        // 对每一层进行低秩分解
        for (const auto& layer : gradients.weights) {
            // 将层重塑为矩阵并进行SVD
            // 只保留前rank个奇异值和对应的向量
            // 存储压缩后的U, S, V
        }

        return compressed;
    }

    Gradients decompress(
        const std::vector<uint8_t>& compressed,
        const CompressionConfig& config
    ) override {
        Gradients gradients;
        // 从U, S, V重构矩阵
        return gradients;
    }

    float compression_ratio() const override {
        // 假设矩阵大小为m×n，秩为r
        // 原始: m*n, 压缩后: r*(m+n+1)
        return 2.0f; // 简化估计
    }
};

// 知识蒸馏压缩
class KnowledgeDistillation {
private:
    float temperature_;
    float alpha_; // 蒸馏损失权重

public:
    KnowledgeDistillation(float temperature = 3.0f, float alpha = 0.5f)
        : temperature_(temperature), alpha_(alpha) {}

    // 计算蒸馏损失
    float compute_distillation_loss(
        const std::vector<float>& student_logits,
        const std::vector<float>& teacher_logits,
        const std::vector<float>& true_labels
    ) {
        float kd_loss = 0.0f;

        // 软目标损失
        std::vector<float> student_soft = softmax(student_logits, temperature_);
        std::vector<float> teacher_soft = softmax(teacher_logits, temperature_);

        for (size_t i = 0; i < student_soft.size(); ++i) {
            kd_loss += -teacher_soft[i] * std::log(student_soft[i] + 1e-10f);
        }

        // 硬目标损失
        float ce_loss = 0.0f;
        std::vector<float> student_pred = softmax(student_logits, 1.0f);
        for (size_t i = 0; i < student_pred.size(); ++i) {
            ce_loss += -true_labels[i] * std::log(student_pred[i] + 1e-10f);
        }

        return alpha_ * kd_loss * temperature_ * temperature_ + (1 - alpha_) * ce_loss;
    }

private:
    std::vector<float> softmax(const std::vector<float>& logits, float temperature) {
        std::vector<float> result(logits.size());
        float max_logit = *std::max_element(logits.begin(), logits.end());
        float sum = 0.0f;

        for (size_t i = 0; i < logits.size(); ++i) {
            result[i] = std::exp((logits[i] - max_logit) / temperature);
            sum += result[i];
        }

        for (auto& r : result) {
            r /= sum;
        }

        return result;
    }
};

// 分层聚合
class HierarchicalAggregation {
private:
    int num_levels_;
    std::vector<int> nodes_per_level_;

public:
    explicit HierarchicalAggregation(int num_levels = 3)
        : num_levels_(num_levels) {
        // 构建层次结构
        nodes_per_level_.resize(num_levels);
        nodes_per_level_[0] = 1; // 根节点
        for (int i = 1; i < num_levels; ++i) {
            nodes_per_level_[i] = nodes_per_level_[i-1] * 4; // 每层4倍
        }
    }

    // 分层聚合客户端更新
    AggregationResult hierarchical_aggregate(
        const std::vector<ClientUpdate>& updates
    ) {
        // 将客户端分组
        int clients_per_group = updates.size() / nodes_per_level_[num_levels_ - 1];
        std::vector<std::vector<ClientUpdate>> groups;

        for (size_t i = 0; i < updates.size(); i += clients_per_group) {
            std::vector<ClientUpdate> group;
            for (size_t j = i; j < std::min(i + clients_per_group, updates.size()); ++j) {
                group.push_back(updates[j]);
            }
            groups.push_back(group);
        }

        // 逐层聚合
        std::vector<ClientUpdate> current_level = updates;

        for (int level = num_levels_ - 1; level > 0; --level) {
            std::vector<ClientUpdate> next_level;
            int group_size = nodes_per_level_[level] / nodes_per_level_[level - 1];

            for (size_t i = 0; i < current_level.size(); i += group_size) {
                // 聚合一组
                ClientUpdate aggregated;
                aggregated.num_samples = 0;
                aggregated.loss = 0.0f;
                aggregated.accuracy = 0.0f;

                for (size_t j = i; j < std::min(i + group_size, current_level.size()); ++j) {
                    aggregated.num_samples += current_level[j].num_samples;
                    aggregated.loss += current_level[j].loss * current_level[j].num_samples;
                    aggregated.accuracy += current_level[j].accuracy * current_level[j].num_samples;
                }

                if (aggregated.num_samples > 0) {
                    aggregated.loss /= aggregated.num_samples;
                    aggregated.accuracy /= aggregated.num_samples;
                }

                next_level.push_back(aggregated);
            }

            current_level = next_level;
        }

        // 最终聚合
        AggregationResult result;
        result.total_samples = 0;
        result.avg_loss = 0.0f;
        result.avg_accuracy = 0.0f;

        for (const auto& update : current_level) {
            result.total_samples += update.num_samples;
            result.avg_loss += update.loss * update.num_samples;
            result.avg_accuracy += update.accuracy * update.num_samples;
        }

        if (result.total_samples > 0) {
            result.avg_loss /= result.total_samples;
            result.avg_accuracy /= result.total_samples;
        }

        return result;
    }
};

// 自适应通信调度
class AdaptiveCommunication {
private:
    std::map<ClientID, float> client_bandwidths_;
    std::map<ClientID, float> client_latencies_;

public:
    void update_client_stats(
        const ClientID& client_id,
        float bandwidth,
        float latency
    ) {
        client_bandwidths_[client_id] = bandwidth;
        client_latencies_[client_id] = latency;
    }

    // 选择最佳客户端进行通信
    std::vector<ClientID> select_clients(
        const std::vector<ClientID>& available_clients,
        int num_clients
    ) {
        std::vector<std::pair<ClientID, float>> client_scores;

        for (const auto& client_id : available_clients) {
            float bandwidth = client_bandwidths_[client_id];
            float latency = client_latencies_[client_id];

            // 综合评分：带宽高、延迟低的客户端得分高
            float score = bandwidth / (latency + 1.0f);
            client_scores.emplace_back(client_id, score);
        }

        // 选择得分最高的客户端
        std::partial_sort(client_scores.begin(),
                         client_scores.begin() + std::min(num_clients, (int)client_scores.size()),
                         client_scores.end(),
                         [](const auto& a, const auto& b) {
                             return a.second > b.second;
                         });

        std::vector<ClientID> selected;
        for (int i = 0; i < std::min(num_clients, (int)client_scores.size()); ++i) {
            selected.push_back(client_scores[i].first);
        }

        return selected;
    }

    // 估计通信时间
    double estimate_communication_time(
        const ClientID& client_id,
        size_t data_size
    ) {
        float bandwidth = client_bandwidths_[client_id];
        float latency = client_latencies_[client_id];

        return latency + (data_size / bandwidth);
    }
};

} // namespace communication
} // namespace federated
} // namespace hala
