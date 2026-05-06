#ifndef HALA_COMPRESSION_QUANTIZATION_HPP
#define HALA_COMPRESSION_QUANTIZATION_HPP

#include <vector>
#include <memory>
#include <cmath>
#include <algorithm>
#include <stdexcept>

namespace hala {
namespace compression {

// 量化参数
struct QuantizationParams {
    float scale;
    int zero_point;
    int bits;
    float min_val;
    float max_val;
};

// 量化类型
enum class QuantizationType {
    SYMMETRIC,
    ASYMMETRIC,
    PER_CHANNEL,
    PER_TENSOR,
    DYNAMIC
};

// 量化方法
enum class QuantizationMethod {
    PTQ,        // 训练后量化
    QAT,        // 量化感知训练
    DYNAMIC,    // 动态量化
    MIXED,      // 混合精度
    BINARY      // 二值化
};

// 量化器基类
class Quantizer {
public:
    virtual ~Quantizer() = default;

    virtual std::vector<int8_t> quantize(const std::vector<float>& data) = 0;
    virtual std::vector<float> dequantize(const std::vector<int8_t>& data) = 0;
    virtual QuantizationParams get_params() const = 0;
};

// 对称量化
class SymmetricQuantizer : public Quantizer {
private:
    int bits_;
    float scale_;

public:
    SymmetricQuantizer(int bits = 8) : bits_(bits), scale_(0.0f) {}

    std::vector<int8_t> quantize(const std::vector<float>& data) override {
        if (data.empty()) return {};

        // 计算缩放因子
        float max_abs = 0.0f;
        for (float val : data) {
            max_abs = std::max(max_abs, std::abs(val));
        }

        int qmax = (1 << (bits_ - 1)) - 1;
        scale_ = max_abs / qmax;

        if (scale_ == 0.0f) scale_ = 1.0f;

        // 量化
        std::vector<int8_t> quantized(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            float qval = std::round(data[i] / scale_);
            quantized[i] = static_cast<int8_t>(std::max(-128.0f, std::min(127.0f, qval)));
        }

        return quantized;
    }

    std::vector<float> dequantize(const std::vector<int8_t>& data) override {
        std::vector<float> dequantized(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            dequantized[i] = data[i] * scale_;
        }
        return dequantized;
    }

    QuantizationParams get_params() const override {
        return {scale_, 0, bits_, 0.0f, 0.0f};
    }
};

// 非对称量化
class AsymmetricQuantizer : public Quantizer {
private:
    int bits_;
    float scale_;
    int zero_point_;

public:
    AsymmetricQuantizer(int bits = 8) : bits_(bits), scale_(0.0f), zero_point_(0) {}

    std::vector<int8_t> quantize(const std::vector<float>& data) override {
        if (data.empty()) return {};

        // 计算最小值和最大值
        float min_val = *std::min_element(data.begin(), data.end());
        float max_val = *std::max_element(data.begin(), data.end());

        // 计算缩放因子和零点
        int qmin = -(1 << (bits_ - 1));
        int qmax = (1 << (bits_ - 1)) - 1;

        scale_ = (max_val - min_val) / (qmax - qmin);
        if (scale_ == 0.0f) scale_ = 1.0f;

        zero_point_ = qmin - static_cast<int>(std::round(min_val / scale_));
        zero_point_ = std::max(qmin, std::min(qmax, zero_point_));

        // 量化
        std::vector<int8_t> quantized(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            float qval = std::round(data[i] / scale_) + zero_point_;
            quantized[i] = static_cast<int8_t>(std::max(-128.0f, std::min(127.0f, qval)));
        }

        return quantized;
    }

    std::vector<float> dequantize(const std::vector<int8_t>& data) override {
        std::vector<float> dequantized(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            dequantized[i] = (data[i] - zero_point_) * scale_;
        }
        return dequantized;
    }

    QuantizationParams get_params() const override {
        return {scale_, zero_point_, bits_, 0.0f, 0.0f};
    }
};

// Per-channel量化
class PerChannelQuantizer : public Quantizer {
private:
    int bits_;
    std::vector<float> scales_;
    std::vector<int> zero_points_;
    size_t num_channels_;

public:
    PerChannelQuantizer(int bits = 8) : bits_(bits), num_channels_(0) {}

    std::vector<int8_t> quantize(const std::vector<float>& data) override {
        // 假设数据按通道组织
        return {};
    }

    std::vector<float> dequantize(const std::vector<int8_t>& data) override {
        return {};
    }

    QuantizationParams get_params() const override {
        return {0.0f, 0, bits_, 0.0f, 0.0f};
    }
};

// 动态量化
class DynamicQuantizer : public Quantizer {
private:
    int bits_;

public:
    DynamicQuantizer(int bits = 8) : bits_(bits) {}

    std::vector<int8_t> quantize(const std::vector<float>& data) override {
        // 每次量化时动态计算参数
        SymmetricQuantizer quantizer(bits_);
        return quantizer.quantize(data);
    }

    std::vector<float> dequantize(const std::vector<int8_t>& data) override {
        return {};
    }

    QuantizationParams get_params() const override {
        return {0.0f, 0, bits_, 0.0f, 0.0f};
    }
};

// 二值化量化
class BinaryQuantizer : public Quantizer {
private:
    float scale_;

public:
    BinaryQuantizer() : scale_(0.0f) {}

    std::vector<int8_t> quantize(const std::vector<float>& data) override {
        if (data.empty()) return {};

        // 计算平均值作为阈值
        float sum = 0.0f;
        for (float val : data) {
            sum += std::abs(val);
        }
        scale_ = sum / data.size();

        // 二值化
        std::vector<int8_t> quantized(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            quantized[i] = data[i] >= 0 ? 1 : -1;
        }

        return quantized;
    }

    std::vector<float> dequantize(const std::vector<int8_t>& data) override {
        std::vector<float> dequantized(data.size());
        for (size_t i = 0; i < data.size(); ++i) {
            dequantized[i] = data[i] * scale_;
        }
        return dequantized;
    }

    QuantizationParams get_params() const override {
        return {scale_, 0, 1, 0.0f, 0.0f};
    }
};

// 量化校准器
class QuantizationCalibrator {
private:
    std::vector<float> min_vals_;
    std::vector<float> max_vals_;
    size_t num_batches_;

public:
    QuantizationCalibrator() : num_batches_(0) {}

    void collect_stats(const std::vector<float>& data) {
        if (data.empty()) return;

        float min_val = *std::min_element(data.begin(), data.end());
        float max_val = *std::max_element(data.begin(), data.end());

        min_vals_.push_back(min_val);
        max_vals_.push_back(max_val);
        num_batches_++;
    }

    QuantizationParams compute_params(int bits = 8) {
        if (min_vals_.empty()) {
            return {1.0f, 0, bits, 0.0f, 0.0f};
        }

        // 使用移动平均
        float min_val = 0.0f, max_val = 0.0f;
        for (size_t i = 0; i < min_vals_.size(); ++i) {
            min_val += min_vals_[i];
            max_val += max_vals_[i];
        }
        min_val /= min_vals_.size();
        max_val /= max_vals_.size();

        int qmin = -(1 << (bits - 1));
        int qmax = (1 << (bits - 1)) - 1;

        float scale = (max_val - min_val) / (qmax - qmin);
        if (scale == 0.0f) scale = 1.0f;

        int zero_point = qmin - static_cast<int>(std::round(min_val / scale));

        return {scale, zero_point, bits, min_val, max_val};
    }

    void reset() {
        min_vals_.clear();
        max_vals_.clear();
        num_batches_ = 0;
    }
};

// 量化感知训练
class QATSimulator {
private:
    QuantizationParams params_;

public:
    QATSimulator(const QuantizationParams& params) : params_(params) {}

    std::vector<float> simulate_quantization(const std::vector<float>& data) {
        std::vector<float> simulated(data.size());

        int qmin = -(1 << (params_.bits - 1));
        int qmax = (1 << (params_.bits - 1)) - 1;

        for (size_t i = 0; i < data.size(); ++i) {
            // 量化
            float qval = std::round(data[i] / params_.scale) + params_.zero_point;
            qval = std::max(static_cast<float>(qmin), std::min(static_cast<float>(qmax), qval));

            // 反量化
            simulated[i] = (qval - params_.zero_point) * params_.scale;
        }

        return simulated;
    }

    std::vector<float> compute_gradient(const std::vector<float>& grad_output) {
        // 直通估计器（Straight-Through Estimator）
        return grad_output;
    }
};

// 混合精度量化
class MixedPrecisionQuantizer {
private:
    struct LayerConfig {
        std::string name;
        int bits;
        QuantizationType type;
    };

    std::vector<LayerConfig> configs_;

public:
    void add_layer_config(const std::string& name, int bits, QuantizationType type) {
        configs_.push_back({name, bits, type});
    }

    std::unique_ptr<Quantizer> get_quantizer(const std::string& layer_name) {
        for (const auto& config : configs_) {
            if (config.name == layer_name) {
                switch (config.type) {
                    case QuantizationType::SYMMETRIC:
                        return std::make_unique<SymmetricQuantizer>(config.bits);
                    case QuantizationType::ASYMMETRIC:
                        return std::make_unique<AsymmetricQuantizer>(config.bits);
                    case QuantizationType::DYNAMIC:
                        return std::make_unique<DynamicQuantizer>(config.bits);
                    default:
                        break;
                }
            }
        }
        return std::make_unique<SymmetricQuantizer>(8);
    }
};

} // namespace compression
} // namespace hala

#endif // HALA_COMPRESSION_QUANTIZATION_HPP
