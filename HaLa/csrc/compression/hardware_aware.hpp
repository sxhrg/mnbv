#ifndef HALA_COMPRESSION_HARDWARE_AWARE_HPP
#define HALA_COMPRESSION_HARDWARE_AWARE_HPP

#include <vector>
#include <memory>
#include <string>
#include <unordered_map>
#include <cmath>
#include <algorithm>

namespace hala {
namespace compression {

// 延迟预测器
class LatencyPredictor {
public:
    struct LayerLatency {
        float compute_time;    // 计算时间
        float memory_time;     // 内存访问时间
        float total_time;      // 总时间
    };

    struct HardwareSpec {
        float compute_throughput;  // GFLOPS
        float memory_bandwidth;    // GB/s
        int num_cores;
        std::string device_type;   // "cpu", "gpu", "npu"
    };

private:
    HardwareSpec hardware_;
    std::unordered_map<std::string, LayerLatency> latency_cache_;

public:
    LatencyPredictor(const HardwareSpec& hardware = HardwareSpec())
        : hardware_(hardware) {
        // 默认硬件规格
        if (hardware_.compute_throughput == 0) {
            hardware_.compute_throughput = 100.0f;  // 100 GFLOPS
        }
        if (hardware_.memory_bandwidth == 0) {
            hardware_.memory_bandwidth = 50.0f;  // 50 GB/s
        }
    }

    // 预测卷积层延迟
    LayerLatency predict_conv_latency(
        int batch_size,
        int in_channels,
        int out_channels,
        int input_h,
        int input_w,
        int kernel_size,
        int stride = 1,
        int padding = 0) {

        LayerLatency latency;

        // 计算FLOPs
        int output_h = (input_h + 2 * padding - kernel_size) / stride + 1;
        int output_w = (input_w + 2 * padding - kernel_size) / stride + 1;

        float flops = 2.0f * batch_size * out_channels * output_h * output_w *
                     in_channels * kernel_size * kernel_size;

        // 计算时间 (ms)
        latency.compute_time = flops / (hardware_.compute_throughput * 1e9f) * 1000.0f;

        // 内存访问量 (bytes)
        float memory_access = (batch_size * in_channels * input_h * input_w +
                              out_channels * in_channels * kernel_size * kernel_size +
                              batch_size * out_channels * output_h * output_w) * sizeof(float);

        // 内存时间 (ms)
        latency.memory_time = memory_access / (hardware_.memory_bandwidth * 1e9f) * 1000.0f;

        // 总时间（考虑并行）
        latency.total_time = std::max(latency.compute_time, latency.memory_time);

        return latency;
    }

    // 预测全连接层延迟
    LayerLatency predict_fc_latency(
        int batch_size,
        int input_size,
        int output_size) {

        LayerLatency latency;

        // 计算FLOPs
        float flops = 2.0f * batch_size * input_size * output_size;

        latency.compute_time = flops / (hardware_.compute_throughput * 1e9f) * 1000.0f;

        // 内存访问
        float memory_access = (batch_size * input_size +
                              input_size * output_size +
                              batch_size * output_size) * sizeof(float);

        latency.memory_time = memory_access / (hardware_.memory_bandwidth * 1e9f) * 1000.0f;

        latency.total_time = std::max(latency.compute_time, latency.memory_time);

        return latency;
    }

    // 预测整个网络延迟
    float predict_network_latency(
        const std::vector<std::pair<std::string, LayerLatency>>& layers) {

        float total_latency = 0.0f;

        for (const auto& [name, latency] : layers) {
            total_latency += latency.total_time;
        }

        return total_latency;
    }

    // 查找延迟瓶颈
    std::vector<std::string> find_bottleneck_layers(
        const std::vector<std::pair<std::string, LayerLatency>>& layers,
        float threshold_ratio = 0.1f) {

        std::vector<std::string> bottlenecks;
        float total_latency = predict_network_latency(layers);

        for (const auto& [name, latency] : layers) {
            if (latency.total_time / total_latency > threshold_ratio) {
                bottlenecks.push_back(name);
            }
        }

        return bottlenecks;
    }
};

// 能耗模型
class EnergyModel {
public:
    struct EnergyConsumption {
        float compute_energy;   // 计算能耗 (mJ)
        float memory_energy;    // 内存能耗 (mJ)
        float total_energy;     // 总能耗 (mJ)
    };

    struct PowerProfile {
        float compute_power;    // 计算功率 (W)
        float memory_power;     // 内存功率 (W)
        float idle_power;       // 空闲功率 (W)
    };

private:
    PowerProfile power_profile_;

public:
    EnergyModel(const PowerProfile& profile = PowerProfile())
        : power_profile_(profile) {
        // 默认功率配置
        if (power_profile_.compute_power == 0) {
            power_profile_.compute_power = 10.0f;  // 10W
        }
        if (power_profile_.memory_power == 0) {
            power_profile_.memory_power = 5.0f;   // 5W
        }
        if (power_profile_.idle_power == 0) {
            power_profile_.idle_power = 1.0f;     // 1W
        }
    }

    // 计算层的能耗
    EnergyConsumption compute_layer_energy(
        float compute_time_ms,
        float memory_time_ms) {

        EnergyConsumption energy;

        // 能耗 = 功率 × 时间
        energy.compute_energy = power_profile_.compute_power * compute_time_ms;
        energy.memory_energy = power_profile_.memory_power * memory_time_ms;
        energy.total_energy = energy.compute_energy + energy.memory_energy;

        return energy;
    }

    // 计算网络总能耗
    float compute_network_energy(
        const std::vector<EnergyConsumption>& layer_energies) {

        float total_energy = 0.0f;
        for (const auto& energy : layer_energies) {
            total_energy += energy.total_energy;
        }

        return total_energy;
    }

    // 比较不同配置的能耗
    struct EnergyComparison {
        float baseline_energy;
        float optimized_energy;
        float energy_reduction;
        float efficiency_gain;
    };

    EnergyComparison compare_configurations(
        float baseline_energy,
        float optimized_energy,
        float baseline_accuracy,
        float optimized_accuracy) {

        EnergyComparison comparison;
        comparison.baseline_energy = baseline_energy;
        comparison.optimized_energy = optimized_energy;
        comparison.energy_reduction = (baseline_energy - optimized_energy) / baseline_energy;

        // 能效增益 = 精度保持率 / 能耗比
        float accuracy_retention = optimized_accuracy / baseline_accuracy;
        float energy_ratio = optimized_energy / baseline_energy;
        comparison.efficiency_gain = accuracy_retention / energy_ratio;

        return comparison;
    }
};

// 内存优化器
class MemoryOptimizer {
public:
    struct MemoryUsage {
        size_t activation_memory;   // 激活值内存
        size_t weight_memory;       // 权重内存
        size_t gradient_memory;     // 梯度内存
        size_t total_memory;        // 总内存
    };

    struct OptimizationStrategy {
        bool enable_activation_checkpointing = false;
        bool enable_gradient_accumulation = false;
        bool enable_mixed_precision = false;
        int gradient_accumulation_steps = 1;
    };

private:
    OptimizationStrategy strategy_;
    std::vector<MemoryUsage> memory_snapshots_;

public:
    MemoryOptimizer(const OptimizationStrategy& strategy = OptimizationStrategy())
        : strategy_(strategy) {}

    // 计算层的内存使用
    MemoryUsage compute_layer_memory(
        int batch_size,
        const std::vector<size_t>& activation_shape,
        const std::vector<size_t>& weight_shape,
        bool training = false) {

        MemoryUsage usage;

        // 激活值内存
        size_t activation_size = batch_size;
        for (size_t dim : activation_shape) {
            activation_size *= dim;
        }
        usage.activation_memory = activation_size * sizeof(float);

        // 权重内存
        size_t weight_size = 1;
        for (size_t dim : weight_shape) {
            weight_size *= dim;
        }
        usage.weight_memory = weight_size * sizeof(float);

        // 梯度内存（训练时）
        if (training) {
            usage.gradient_memory = usage.weight_memory;
        } else {
            usage.gradient_memory = 0;
        }

        // 应用优化策略
        if (strategy_.enable_activation_checkpointing) {
            usage.activation_memory /= 2;  // 简化：减半
        }

        if (strategy_.enable_gradient_accumulation) {
            usage.gradient_memory /= strategy_.gradient_accumulation_steps;
        }

        if (strategy_.enable_mixed_precision) {
            usage.activation_memory /= 2;  // FP16
            usage.gradient_memory /= 2;
        }

        usage.total_memory = usage.activation_memory +
                            usage.weight_memory +
                            usage.gradient_memory;

        return usage;
    }

    // 计算峰值内存
    size_t compute_peak_memory(const std::vector<MemoryUsage>& layer_memories) {
        size_t peak = 0;
        size_t current = 0;

        for (const auto& usage : layer_memories) {
            current += usage.total_memory;
            peak = std::max(peak, current);
        }

        return peak;
    }

    // 优化内存布局
    std::vector<int> optimize_memory_layout(
        const std::vector<MemoryUsage>& layer_memories,
        size_t memory_budget) {

        std::vector<int> execution_order;

        // 简单的贪心策略：优先执行内存占用小的层
        std::vector<std::pair<size_t, int>> sorted_layers;
        for (size_t i = 0; i < layer_memories.size(); ++i) {
            sorted_layers.push_back({layer_memories[i].total_memory, i});
        }

        std::sort(sorted_layers.begin(), sorted_layers.end());

        size_t current_memory = 0;
        for (const auto& [memory, idx] : sorted_layers) {
            if (current_memory + memory <= memory_budget) {
                execution_order.push_back(idx);
                current_memory += memory;
            }
        }

        return execution_order;
    }

    // 内存分析报告
    struct MemoryReport {
        size_t total_memory;
        size_t peak_memory;
        float memory_efficiency;
        std::vector<std::string> optimization_suggestions;
    };

    MemoryReport generate_report(const std::vector<MemoryUsage>& layer_memories) {
        MemoryReport report;

        report.total_memory = 0;
        for (const auto& usage : layer_memories) {
            report.total_memory += usage.total_memory;
        }

        report.peak_memory = compute_peak_memory(layer_memories);
        report.memory_efficiency = static_cast<float>(report.total_memory) / report.peak_memory;

        // 生成优化建议
        if (!strategy_.enable_activation_checkpointing) {
            report.optimization_suggestions.push_back("Enable activation checkpointing");
        }
        if (!strategy_.enable_mixed_precision) {
            report.optimization_suggestions.push_back("Enable mixed precision training");
        }
        if (strategy_.gradient_accumulation_steps == 1) {
            report.optimization_suggestions.push_back("Use gradient accumulation");
        }

        return report;
    }
};

// 批处理优化器
class BatchOptimizer {
public:
    struct BatchConfig {
        int batch_size;
        int micro_batch_size;
        int num_micro_batches;
        bool dynamic_batching = false;
    };

private:
    BatchConfig config_;
    std::vector<float> throughput_history_;

public:
    BatchOptimizer(const BatchConfig& config = BatchConfig())
        : config_(config) {
        if (config_.batch_size == 0) {
            config_.batch_size = 32;
        }
        if (config_.micro_batch_size == 0) {
            config_.micro_batch_size = config_.batch_size;
        }
        config_.num_micro_batches = config_.batch_size / config_.micro_batch_size;
    }

    // 寻找最优批大小
    int find_optimal_batch_size(
        std::function<float(int)> throughput_fn,
        size_t memory_budget,
        int min_batch = 1,
        int max_batch = 256) {

        int optimal_batch = min_batch;
        float best_throughput = 0.0f;

        for (int batch = min_batch; batch <= max_batch; batch *= 2) {
            float throughput = throughput_fn(batch);

            if (throughput > best_throughput) {
                best_throughput = throughput;
                optimal_batch = batch;
            }

            // 如果吞吐量开始下降，停止搜索
            if (throughput < best_throughput * 0.9f) {
                break;
            }
        }

        return optimal_batch;
    }

    // 动态批处理
    std::vector<int> dynamic_batching(
        const std::vector<int>& input_sizes,
        int max_batch_size) {

        std::vector<int> batch_assignments;
        int current_batch = 0;
        int current_size = 0;

        for (int size : input_sizes) {
            if (current_size + size > max_batch_size) {
                current_batch++;
                current_size = 0;
            }

            batch_assignments.push_back(current_batch);
            current_size += size;
        }

        return batch_assignments;
    }

    // 计算批处理效率
    float compute_batch_efficiency(
        int batch_size,
        float throughput,
        float latency) {

        // 效率 = 吞吐量 / (批大小 × 延迟)
        return throughput / (batch_size * latency);
    }

    // 自适应批大小调整
    int adapt_batch_size(float current_throughput, float target_throughput) {
        throughput_history_.push_back(current_throughput);

        if (throughput_history_.size() < 10) {
            return config_.batch_size;
        }

        // 计算平均吞吐量
        float avg_throughput = 0.0f;
        for (float t : throughput_history_) {
            avg_throughput += t;
        }
        avg_throughput /= throughput_history_.size();

        // 调整批大小
        if (avg_throughput < target_throughput * 0.9f) {
            config_.batch_size = std::max(1, config_.batch_size / 2);
        } else if (avg_throughput > target_throughput * 1.1f) {
            config_.batch_size *= 2;
        }

        return config_.batch_size;
    }
};

// 硬件感知压缩器
class HardwareAwareCompressor {
private:
    LatencyPredictor latency_predictor_;
    EnergyModel energy_model_;
    MemoryOptimizer memory_optimizer_;
    BatchOptimizer batch_optimizer_;

public:
    struct HardwareConstraints {
        float max_latency_ms = 100.0f;
        float max_energy_mj = 1000.0f;
        size_t max_memory_bytes = 1024 * 1024 * 1024;  // 1GB
        int min_batch_size = 1;
    };

    struct CompressionResult {
        float compression_ratio;
        float latency_ms;
        float energy_mj;
        size_t memory_bytes;
        float accuracy;
        bool meets_constraints;
    };

private:
    HardwareConstraints constraints_;

public:
    HardwareAwareCompressor(const HardwareConstraints& constraints = HardwareConstraints())
        : constraints_(constraints) {}

    // 评估压缩配置
    CompressionResult evaluate_compression(
        const std::vector<std::pair<std::string, LatencyPredictor::LayerLatency>>& layers,
        float compression_ratio,
        float accuracy) {

        CompressionResult result;
        result.compression_ratio = compression_ratio;
        result.accuracy = accuracy;

        // 计算延迟
        result.latency_ms = latency_predictor_.predict_network_latency(layers);

        // 计算能耗
        std::vector<EnergyModel::EnergyConsumption> energies;
        for (const auto& [name, latency] : layers) {
            energies.push_back(energy_model_.compute_layer_energy(
                latency.compute_time, latency.memory_time));
        }
        result.energy_mj = energy_model_.compute_network_energy(energies);

        // 计算内存（简化）
        result.memory_bytes = static_cast<size_t>(1e9 / compression_ratio);

        // 检查约束
        result.meets_constraints = (result.latency_ms <= constraints_.max_latency_ms) &&
                                   (result.energy_mj <= constraints_.max_energy_mj) &&
                                   (result.memory_bytes <= constraints_.max_memory_bytes);

        return result;
    }

    // 搜索满足硬件约束的最佳压缩配置
    CompressionResult search_optimal_compression(
        std::function<CompressionResult(float)> compression_fn,
        float min_compression = 1.0f,
        float max_compression = 10.0f,
        int num_trials = 20) {

        CompressionResult best_result;
        best_result.meets_constraints = false;
        best_result.compression_ratio = 1.0f;

        for (int i = 0; i < num_trials; ++i) {
            float compression = min_compression +
                (max_compression - min_compression) * i / (num_trials - 1);

            CompressionResult result = compression_fn(compression);

            if (result.meets_constraints) {
                if (!best_result.meets_constraints ||
                    result.compression_ratio > best_result.compression_ratio) {
                    best_result = result;
                }
            }
        }

        return best_result;
    }

    // 生成硬件感知优化报告
    struct OptimizationReport {
        std::vector<std::string> bottlenecks;
        std::vector<std::string> recommendations;
        float estimated_speedup;
        float estimated_energy_saving;
    };

    OptimizationReport generate_optimization_report(
        const std::vector<std::pair<std::string, LatencyPredictor::LayerLatency>>& layers) {

        OptimizationReport report;

        // 找到瓶颈层
        report.bottlenecks = latency_predictor_.find_bottleneck_layers(layers);

        // 生成优化建议
        for (const auto& bottleneck : report.bottlenecks) {
            report.recommendations.push_back("Optimize layer: " + bottleneck);
        }

        // 估计加速比
        report.estimated_speedup = 1.5f;  // 简化估计
        report.estimated_energy_saving = 0.3f;  // 30%节能

        return report;
    }
};

} // namespace compression
} // namespace hala

#endif // HALA_COMPRESSION_HARDWARE_AWARE_HPP
