#ifndef HALA_COMPRESSION_NAS_COMPRESSION_HPP
#define HALA_COMPRESSION_NAS_COMPRESSION_HPP

#include <vector>
#include <memory>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <random>

namespace hala {
namespace compression {

// Once-for-All Networks
class OnceForAllNetwork {
public:
    struct SubnetConfig {
        std::vector<int> depths;        // 每个stage的深度
        std::vector<int> widths;        // 每个stage的宽度
        std::vector<int> kernel_sizes;  // 卷积核大小
        std::vector<int> expand_ratios; // 扩展比率
    };

    struct SearchSpace {
        std::vector<int> depth_choices = {2, 3, 4};
        std::vector<int> width_choices = {3, 4, 6};
        std::vector<int> kernel_choices = {3, 5, 7};
        std::vector<int> expand_choices = {3, 4, 6};
        int num_stages = 5;
    };

private:
    SearchSpace search_space_;
    std::vector<SubnetConfig> sampled_subnets_;
    std::mt19937 rng_;

public:
    OnceForAllNetwork(const SearchSpace& space = SearchSpace())
        : search_space_(space), rng_(std::random_device{}()) {}

    // 采样子网络
    SubnetConfig sample_subnet() {
        SubnetConfig config;
        std::uniform_int_distribution<> depth_dist(0, search_space_.depth_choices.size() - 1);
        std::uniform_int_distribution<> width_dist(0, search_space_.width_choices.size() - 1);
        std::uniform_int_distribution<> kernel_dist(0, search_space_.kernel_choices.size() - 1);
        std::uniform_int_distribution<> expand_dist(0, search_space_.expand_choices.size() - 1);

        for (int i = 0; i < search_space_.num_stages; ++i) {
            config.depths.push_back(search_space_.depth_choices[depth_dist(rng_)]);
            config.widths.push_back(search_space_.width_choices[width_dist(rng_)]);
            config.kernel_sizes.push_back(search_space_.kernel_choices[kernel_dist(rng_)]);
            config.expand_ratios.push_back(search_space_.expand_choices[expand_dist(rng_)]);
        }

        return config;
    }

    // 渐进式收缩训练
    std::vector<SubnetConfig> progressive_shrinking(int num_stages = 4) {
        std::vector<SubnetConfig> configs;

        // 从最大网络开始逐步收缩
        for (int stage = 0; stage < num_stages; ++stage) {
            SubnetConfig config;
            float shrink_ratio = 1.0f - (stage * 0.2f);

            for (int i = 0; i < search_space_.num_stages; ++i) {
                int depth_idx = static_cast<int>(
                    (search_space_.depth_choices.size() - 1) * shrink_ratio);
                int width_idx = static_cast<int>(
                    (search_space_.width_choices.size() - 1) * shrink_ratio);

                config.depths.push_back(search_space_.depth_choices[depth_idx]);
                config.widths.push_back(search_space_.width_choices[width_idx]);
                config.kernel_sizes.push_back(search_space_.kernel_choices.back());
                config.expand_ratios.push_back(search_space_.expand_choices.back());
            }

            configs.push_back(config);
        }

        return configs;
    }

    // 计算子网络参数量
    size_t compute_subnet_params(const SubnetConfig& config) const {
        size_t total_params = 0;

        for (size_t i = 0; i < config.depths.size(); ++i) {
            int depth = config.depths[i];
            int width = config.widths[i];
            int kernel = config.kernel_sizes[i];
            int expand = config.expand_ratios[i];

            // 简化的参数计算
            size_t block_params = width * width * kernel * kernel * expand * depth;
            total_params += block_params;
        }

        return total_params;
    }

    // 搜索最优子网络
    SubnetConfig search_optimal_subnet(
        std::function<float(const SubnetConfig&)> eval_fn,
        size_t target_params,
        int num_samples = 1000) {

        SubnetConfig best_config;
        float best_accuracy = 0.0f;

        for (int i = 0; i < num_samples; ++i) {
            SubnetConfig config = sample_subnet();
            size_t params = compute_subnet_params(config);

            if (params <= target_params) {
                float accuracy = eval_fn(config);
                if (accuracy > best_accuracy) {
                    best_accuracy = accuracy;
                    best_config = config;
                }
            }
        }

        return best_config;
    }
};

// AutoSlim
class AutoSlim {
public:
    struct ChannelConfig {
        std::vector<float> channel_ratios;  // 每层保留的通道比例
    };

private:
    std::vector<std::string> layer_names_;
    std::unordered_map<std::string, std::vector<float>> channel_importance_;

public:
    // 计算通道重要性
    void compute_channel_importance(
        const std::string& layer_name,
        const std::vector<float>& weights,
        const std::vector<size_t>& shape) {

        if (shape.size() < 2) return;

        size_t num_channels = shape[0];
        size_t channel_size = 1;
        for (size_t i = 1; i < shape.size(); ++i) {
            channel_size *= shape[i];
        }

        std::vector<float> importance(num_channels, 0.0f);

        for (size_t c = 0; c < num_channels; ++c) {
            float sum = 0.0f;
            for (size_t i = 0; i < channel_size; ++i) {
                float val = weights[c * channel_size + i];
                sum += std::abs(val);
            }
            importance[c] = sum / channel_size;
        }

        channel_importance_[layer_name] = importance;
        layer_names_.push_back(layer_name);
    }

    // 生成通道配置
    ChannelConfig generate_channel_config(float target_ratio) {
        ChannelConfig config;

        for (const auto& layer_name : layer_names_) {
            if (channel_importance_.find(layer_name) == channel_importance_.end()) {
                config.channel_ratios.push_back(1.0f);
                continue;
            }

            const auto& importance = channel_importance_[layer_name];

            // 根据重要性排序
            std::vector<size_t> indices(importance.size());
            std::iota(indices.begin(), indices.end(), 0);
            std::sort(indices.begin(), indices.end(),
                [&importance](size_t a, size_t b) {
                    return importance[a] > importance[b];
                });

            // 保留最重要的通道
            size_t keep_channels = static_cast<size_t>(importance.size() * target_ratio);
            float ratio = static_cast<float>(keep_channels) / importance.size();
            config.channel_ratios.push_back(ratio);
        }

        return config;
    }

    // 应用通道剪枝
    std::vector<float> apply_channel_pruning(
        const std::vector<float>& weights,
        const std::vector<size_t>& shape,
        float keep_ratio) {

        if (shape.size() < 2) return weights;

        size_t num_channels = shape[0];
        size_t channel_size = 1;
        for (size_t i = 1; i < shape.size(); ++i) {
            channel_size *= shape[i];
        }

        size_t keep_channels = static_cast<size_t>(num_channels * keep_ratio);
        std::vector<float> pruned_weights;
        pruned_weights.reserve(keep_channels * channel_size);

        // 简单保留前N个通道
        for (size_t c = 0; c < keep_channels; ++c) {
            for (size_t i = 0; i < channel_size; ++i) {
                pruned_weights.push_back(weights[c * channel_size + i]);
            }
        }

        return pruned_weights;
    }
};

// MobileNet搜索空间
class MobileNetSearchSpace {
public:
    struct MobileBlockConfig {
        int expansion;      // 扩展因子
        int out_channels;   // 输出通道数
        int kernel_size;    // 卷积核大小
        int stride;         // 步长
        bool use_se;        // 是否使用SE模块
    };

    struct MobileNetConfig {
        std::vector<MobileBlockConfig> blocks;
        int input_channels = 32;
        int num_classes = 1000;
    };

private:
    std::vector<int> expansion_choices_ = {1, 3, 6};
    std::vector<int> channel_choices_ = {16, 24, 32, 40, 64, 96, 128, 160, 192, 320};
    std::vector<int> kernel_choices_ = {3, 5, 7};
    std::mt19937 rng_;

public:
    MobileNetSearchSpace() : rng_(std::random_device{}()) {}

    // 采样MobileNet配置
    MobileNetConfig sample_config(int num_blocks = 7) {
        MobileNetConfig config;
        std::uniform_int_distribution<> exp_dist(0, expansion_choices_.size() - 1);
        std::uniform_int_distribution<> ch_dist(0, channel_choices_.size() - 1);
        std::uniform_int_distribution<> kernel_dist(0, kernel_choices_.size() - 1);
        std::uniform_int_distribution<> se_dist(0, 1);

        for (int i = 0; i < num_blocks; ++i) {
            MobileBlockConfig block;
            block.expansion = expansion_choices_[exp_dist(rng_)];
            block.out_channels = channel_choices_[ch_dist(rng_)];
            block.kernel_size = kernel_choices_[kernel_dist(rng_)];
            block.stride = (i % 2 == 0) ? 2 : 1;
            block.use_se = se_dist(rng_) == 1;

            config.blocks.push_back(block);
        }

        return config;
    }

    // 计算FLOPs
    size_t compute_flops(const MobileNetConfig& config, int input_size = 224) {
        size_t total_flops = 0;
        int current_size = input_size;
        int in_channels = config.input_channels;

        for (const auto& block : config.blocks) {
            // 扩展层
            size_t expand_flops = in_channels * block.expansion * in_channels *
                                 current_size * current_size;

            // 深度卷积
            size_t dw_flops = block.expansion * in_channels * block.kernel_size *
                             block.kernel_size * current_size * current_size;

            // 投影层
            current_size /= block.stride;
            size_t proj_flops = block.expansion * in_channels * block.out_channels *
                               current_size * current_size;

            total_flops += expand_flops + dw_flops + proj_flops;
            in_channels = block.out_channels;
        }

        return total_flops;
    }

    // 进化搜索
    MobileNetConfig evolutionary_search(
        std::function<float(const MobileNetConfig&)> eval_fn,
        size_t target_flops,
        int population_size = 50,
        int num_generations = 20) {

        // 初始化种群
        std::vector<MobileNetConfig> population;
        for (int i = 0; i < population_size; ++i) {
            population.push_back(sample_config());
        }

        MobileNetConfig best_config;
        float best_score = 0.0f;

        for (int gen = 0; gen < num_generations; ++gen) {
            // 评估种群
            std::vector<std::pair<float, int>> scores;
            for (size_t i = 0; i < population.size(); ++i) {
                size_t flops = compute_flops(population[i]);
                if (flops <= target_flops) {
                    float score = eval_fn(population[i]);
                    scores.push_back({score, i});

                    if (score > best_score) {
                        best_score = score;
                        best_config = population[i];
                    }
                }
            }

            // 选择和变异
            std::sort(scores.begin(), scores.end(),
                [](const auto& a, const auto& b) { return a.first > b.first; });

            std::vector<MobileNetConfig> new_population;
            int keep_size = population_size / 2;

            for (int i = 0; i < keep_size && i < scores.size(); ++i) {
                new_population.push_back(population[scores[i].second]);
            }

            // 变异生成新个体
            while (new_population.size() < population_size) {
                int parent_idx = std::uniform_int_distribution<>(0, keep_size - 1)(rng_);
                MobileNetConfig mutated = mutate_config(new_population[parent_idx]);
                new_population.push_back(mutated);
            }

            population = new_population;
        }

        return best_config;
    }

private:
    MobileNetConfig mutate_config(const MobileNetConfig& config) {
        MobileNetConfig mutated = config;
        std::uniform_int_distribution<> block_dist(0, mutated.blocks.size() - 1);
        int block_idx = block_dist(rng_);

        std::uniform_int_distribution<> mutation_type(0, 3);
        switch (mutation_type(rng_)) {
            case 0: // 改变扩展因子
                mutated.blocks[block_idx].expansion =
                    expansion_choices_[std::uniform_int_distribution<>(
                        0, expansion_choices_.size() - 1)(rng_)];
                break;
            case 1: // 改变通道数
                mutated.blocks[block_idx].out_channels =
                    channel_choices_[std::uniform_int_distribution<>(
                        0, channel_choices_.size() - 1)(rng_)];
                break;
            case 2: // 改变卷积核大小
                mutated.blocks[block_idx].kernel_size =
                    kernel_choices_[std::uniform_int_distribution<>(
                        0, kernel_choices_.size() - 1)(rng_)];
                break;
            case 3: // 切换SE模块
                mutated.blocks[block_idx].use_se = !mutated.blocks[block_idx].use_se;
                break;
        }

        return mutated;
    }
};

} // namespace compression
} // namespace hala

#endif // HALA_COMPRESSION_NAS_COMPRESSION_HPP
