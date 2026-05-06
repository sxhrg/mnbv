#ifndef HALA_COMPRESSION_MODEL_COMPRESSOR_HPP
#define HALA_COMPRESSION_MODEL_COMPRESSOR_HPP

#include "quantization.hpp"
#include "pruning.hpp"
#include "distillation.hpp"
#include "decomposition.hpp"
#include <vector>
#include <memory>
#include <string>
#include <unordered_map>

namespace hala {
namespace compression {

// 压缩配置
struct CompressionConfig {
    // 量化配置
    bool enable_quantization = false;
    QuantizationMethod quantization_method = QuantizationMethod::PTQ;
    int quantization_bits = 8;
    QuantizationType quantization_type = QuantizationType::SYMMETRIC;

    // 剪枝配置
    bool enable_pruning = false;
    PruningType pruning_type = PruningType::UNSTRUCTURED;
    PruningStrategy pruning_strategy = PruningStrategy::MAGNITUDE;
    float target_sparsity = 0.5f;

    // 蒸馏配置
    bool enable_distillation = false;
    DistillationType distillation_type = DistillationType::RESPONSE;
    float distillation_temperature = 3.0f;
    float distillation_alpha = 0.5f;

    // 分解配置
    bool enable_decomposition = false;
    LowRankDecomposer::Method decomposition_method = LowRankDecomposer::Method::SVD;
    float compression_ratio = 2.0f;

    // 通用配置
    bool progressive = false;
    size_t num_calibration_batches = 100;
};

// 层信息
struct LayerInfo {
    std::string name;
    std::string type;  // "conv", "fc", "attention"
    std::vector<size_t> shape;
    size_t num_parameters;
    float sensitivity;
};

// 压缩统计
struct CompressionStats {
    size_t original_params = 0;
    size_t compressed_params = 0;
    float compression_ratio = 1.0f;
    float sparsity = 0.0f;
    size_t original_size_bytes = 0;
    size_t compressed_size_bytes = 0;
    float memory_reduction = 0.0f;
    float speedup = 1.0f;
    float accuracy_loss = 0.0f;
};

// 模型压缩器
class ModelCompressor {
private:
    CompressionConfig config_;
    std::unordered_map<std::string, LayerInfo> layers_;
    CompressionStats stats_;

    // 压缩组件
    std::unique_ptr<Quantizer> quantizer_;
    std::unique_ptr<Pruner> pruner_;
    std::unique_ptr<DistillationTrainer> distillation_trainer_;
    std::unique_ptr<LowRankDecomposer> decomposer_;

    void initialize_components() {
        // 初始化量化器
        if (config_.enable_quantization) {
            switch (config_.quantization_type) {
                case QuantizationType::SYMMETRIC:
                    quantizer_ = std::make_unique<SymmetricQuantizer>(config_.quantization_bits);
                    break;
                case QuantizationType::ASYMMETRIC:
                    quantizer_ = std::make_unique<AsymmetricQuantizer>(config_.quantization_bits);
                    break;
                case QuantizationType::DYNAMIC:
                    quantizer_ = std::make_unique<DynamicQuantizer>(config_.quantization_bits);
                    break;
                default:
                    quantizer_ = std::make_unique<SymmetricQuantizer>(config_.quantization_bits);
            }
        }

        // 初始化剪枝器
        if (config_.enable_pruning) {
            switch (config_.pruning_strategy) {
                case PruningStrategy::MAGNITUDE:
                    pruner_ = std::make_unique<MagnitudePruner>();
                    break;
                case PruningStrategy::GRADIENT:
                    pruner_ = std::make_unique<GradientPruner>();
                    break;
                case PruningStrategy::SECOND_ORDER:
                    pruner_ = std::make_unique<SecondOrderPruner>();
                    break;
                default:
                    pruner_ = std::make_unique<MagnitudePruner>();
            }
        }

        // 初始化蒸馏训练器
        if (config_.enable_distillation) {
            distillation_trainer_ = std::make_unique<DistillationTrainer>(
                config_.distillation_alpha, 1.0f - config_.distillation_alpha);
        }

        // 初始化分解器
        if (config_.enable_decomposition) {
            decomposer_ = std::make_unique<LowRankDecomposer>(
                config_.decomposition_method);
        }
    }

public:
    ModelCompressor(const CompressionConfig& config) : config_(config) {
        initialize_components();
    }

    // 添加层信息
    void add_layer(const std::string& name, const std::string& type,
                   const std::vector<size_t>& shape) {
        LayerInfo info;
        info.name = name;
        info.type = type;
        info.shape = shape;

        info.num_parameters = 1;
        for (size_t dim : shape) {
            info.num_parameters *= dim;
        }

        info.sensitivity = 1.0f;  // 默认敏感度
        layers_[name] = info;

        stats_.original_params += info.num_parameters;
    }

    // 设置层敏感度
    void set_layer_sensitivity(const std::string& name, float sensitivity) {
        if (layers_.find(name) != layers_.end()) {
            layers_[name].sensitivity = sensitivity;
        }
    }

    // 压缩单层
    std::vector<float> compress_layer(const std::string& layer_name,
                                      const std::vector<float>& weights) {
        std::vector<float> compressed = weights;

        // 1. 剪枝
        if (config_.enable_pruning && pruner_) {
            auto mask = pruner_->compute_mask(compressed, config_.target_sparsity);
            compressed = pruner_->apply_mask(compressed, mask);
            stats_.sparsity = mask.sparsity;
        }

        // 2. 量化
        if (config_.enable_quantization && quantizer_) {
            auto quantized = quantizer_->quantize(compressed);
            compressed = quantizer_->dequantize(quantized);
        }

        return compressed;
    }

    // 压缩整个模型
    std::unordered_map<std::string, std::vector<float>> compress_model(
        const std::unordered_map<std::string, std::vector<float>>& model_weights) {

        std::unordered_map<std::string, std::vector<float>> compressed_model;

        for (const auto& [name, weights] : model_weights) {
            compressed_model[name] = compress_layer(name, weights);
        }

        compute_statistics();
        return compressed_model;
    }

    // 量化模型
    std::unordered_map<std::string, std::vector<int8_t>> quantize_model(
        const std::unordered_map<std::string, std::vector<float>>& model_weights) {

        if (!quantizer_) {
            throw std::runtime_error("Quantizer not initialized");
        }

        std::unordered_map<std::string, std::vector<int8_t>> quantized_model;

        for (const auto& [name, weights] : model_weights) {
            quantized_model[name] = quantizer_->quantize(weights);
        }

        return quantized_model;
    }

    // 剪枝模型
    std::unordered_map<std::string, PruningMask> prune_model(
        const std::unordered_map<std::string, std::vector<float>>& model_weights) {

        if (!pruner_) {
            throw std::runtime_error("Pruner not initialized");
        }

        std::unordered_map<std::string, PruningMask> masks;

        for (const auto& [name, weights] : model_weights) {
            float sparsity = config_.target_sparsity;

            // 根据层敏感度调整剪枝率
            if (layers_.find(name) != layers_.end()) {
                float sensitivity = layers_[name].sensitivity;
                sparsity *= (1.0f - sensitivity);
            }

            masks[name] = pruner_->compute_mask(weights, sparsity);
        }

        return masks;
    }

    // 分解模型
    std::unordered_map<std::string, std::pair<Matrix<float>, Matrix<float>>> decompose_model(
        const std::unordered_map<std::string, std::vector<float>>& model_weights) {

        if (!decomposer_) {
            throw std::runtime_error("Decomposer not initialized");
        }

        std::unordered_map<std::string, std::pair<Matrix<float>, Matrix<float>>> decomposed;

        for (const auto& [name, weights] : model_weights) {
            if (layers_.find(name) == layers_.end()) continue;

            const auto& layer_info = layers_[name];

            // 只分解全连接层和卷积层
            if (layer_info.type == "fc" && layer_info.shape.size() == 2) {
                Matrix<float> W(layer_info.shape[0], layer_info.shape[1], weights);

                // 自动选择秩
                size_t rank = decomposer_->auto_select_rank(W, 0.9f);

                decomposed[name] = decomposer_->decompose_matrix(W, rank);
            }
        }

        return decomposed;
    }

    // 计算统计信息
    void compute_statistics() {
        stats_.compressed_params = 0;

        for (const auto& [name, info] : layers_) {
            size_t compressed_size = info.num_parameters;

            // 考虑剪枝
            if (config_.enable_pruning) {
                compressed_size = static_cast<size_t>(
                    compressed_size * (1.0f - stats_.sparsity));
            }

            // 考虑量化
            if (config_.enable_quantization) {
                compressed_size = compressed_size * config_.quantization_bits / 32;
            }

            stats_.compressed_params += compressed_size;
        }

        stats_.compression_ratio = static_cast<float>(stats_.original_params) /
                                   std::max(size_t(1), stats_.compressed_params);

        stats_.original_size_bytes = stats_.original_params * sizeof(float);
        stats_.compressed_size_bytes = stats_.compressed_params * sizeof(float);

        if (config_.enable_quantization) {
            stats_.compressed_size_bytes = stats_.compressed_params *
                                          config_.quantization_bits / 8;
        }

        stats_.memory_reduction = 1.0f - static_cast<float>(stats_.compressed_size_bytes) /
                                         stats_.original_size_bytes;
    }

    // 获取统计信息
    const CompressionStats& get_stats() const {
        return stats_;
    }

    // 更新配置
    void update_config(const CompressionConfig& config) {
        config_ = config;
        initialize_components();
    }

    // 导出压缩模型
    bool export_compressed_model(const std::string& path) {
        // 实现模型导出
        return true;
    }

    // 加载压缩模型
    bool load_compressed_model(const std::string& path) {
        // 实现模型加载
        return true;
    }
};

// 自动压缩器
class AutoCompressor {
private:
    CompressionConfig base_config_;
    std::vector<CompressionConfig> candidate_configs_;
    float target_accuracy_;

public:
    AutoCompressor(float target_accuracy = 0.95f)
        : target_accuracy_(target_accuracy) {}

    // 生成候选配置
    void generate_candidates() {
        candidate_configs_.clear();

        // 只量化
        CompressionConfig quant_config;
        quant_config.enable_quantization = true;
        quant_config.quantization_bits = 8;
        candidate_configs_.push_back(quant_config);

        // 只剪枝
        CompressionConfig prune_config;
        prune_config.enable_pruning = true;
        prune_config.target_sparsity = 0.5f;
        candidate_configs_.push_back(prune_config);

        // 量化 + 剪枝
        CompressionConfig combined_config;
        combined_config.enable_quantization = true;
        combined_config.enable_pruning = true;
        combined_config.quantization_bits = 8;
        combined_config.target_sparsity = 0.3f;
        candidate_configs_.push_back(combined_config);

        // 分解 + 量化
        CompressionConfig decomp_config;
        decomp_config.enable_decomposition = true;
        decomp_config.enable_quantization = true;
        decomp_config.compression_ratio = 2.0f;
        decomp_config.quantization_bits = 8;
        candidate_configs_.push_back(decomp_config);
    }

    // 搜索最佳配置
    CompressionConfig search_best_config(
        const std::unordered_map<std::string, std::vector<float>>& model_weights,
        std::function<float(const std::unordered_map<std::string, std::vector<float>>&)> eval_fn) {

        generate_candidates();

        CompressionConfig best_config;
        float best_compression_ratio = 1.0f;
        float best_accuracy = 0.0f;

        for (const auto& config : candidate_configs_) {
            ModelCompressor compressor(config);

            // 添加层信息
            for (const auto& [name, weights] : model_weights) {
                compressor.add_layer(name, "fc", {weights.size(), 1});
            }

            // 压缩模型
            auto compressed = compressor.compress_model(model_weights);

            // 评估精度
            float accuracy = eval_fn(compressed);

            // 获取压缩率
            const auto& stats = compressor.get_stats();

            // 选择满足精度要求且压缩率最高的配置
            if (accuracy >= target_accuracy_ &&
                stats.compression_ratio > best_compression_ratio) {
                best_config = config;
                best_compression_ratio = stats.compression_ratio;
                best_accuracy = accuracy;
            }
        }

        return best_config;
    }

    void set_target_accuracy(float accuracy) {
        target_accuracy_ = accuracy;
    }
};

// 渐进式压缩器
class ProgressiveCompressor {
private:
    ModelCompressor compressor_;
    size_t num_stages_;
    size_t current_stage_;
    std::vector<CompressionConfig> stage_configs_;

public:
    ProgressiveCompressor(const CompressionConfig& initial_config, size_t num_stages)
        : compressor_(initial_config), num_stages_(num_stages), current_stage_(0) {

        // 生成渐进式配置
        for (size_t i = 0; i < num_stages; ++i) {
            CompressionConfig config = initial_config;

            float progress = static_cast<float>(i + 1) / num_stages;

            // 逐步增加压缩强度
            if (config.enable_pruning) {
                config.target_sparsity = initial_config.target_sparsity * progress;
            }

            if (config.enable_quantization) {
                // 逐步降低量化位数
                config.quantization_bits = 8 - static_cast<int>(progress * 4);
                config.quantization_bits = std::max(4, config.quantization_bits);
            }

            stage_configs_.push_back(config);
        }
    }

    // 执行当前阶段的压缩
    std::unordered_map<std::string, std::vector<float>> compress_stage(
        const std::unordered_map<std::string, std::vector<float>>& model_weights) {

        if (current_stage_ >= num_stages_) {
            current_stage_ = num_stages_ - 1;
        }

        compressor_.update_config(stage_configs_[current_stage_]);
        return compressor_.compress_model(model_weights);
    }

    // 前进到下一阶段
    void advance_stage() {
        if (current_stage_ < num_stages_ - 1) {
            current_stage_++;
        }
    }

    // 重置
    void reset() {
        current_stage_ = 0;
    }

    size_t get_current_stage() const {
        return current_stage_;
    }

    const CompressionStats& get_stats() const {
        return compressor_.get_stats();
    }
};

} // namespace compression
} // namespace hala

#endif // HALA_COMPRESSION_MODEL_COMPRESSOR_HPP
