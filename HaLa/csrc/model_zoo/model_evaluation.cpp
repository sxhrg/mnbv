#include "model_evaluation.h"
#include <algorithm>
#include <numeric>
#include <cmath>
#include <stdexcept>

namespace hala {
namespace model_zoo {

// ModelEvaluator Implementation
ModelEvaluator::ModelEvaluator() = default;
ModelEvaluator::~ModelEvaluator() = default;

EvaluationMetrics ModelEvaluator::evaluate_classification(
    Model& model,
    const std::vector<Tensor>& inputs,
    const std::vector<int>& labels,
    int num_classes) {

    EvaluationMetrics metrics;

    // 初始化混淆矩阵
    metrics.confusion_matrix.resize(num_classes, std::vector<int>(num_classes, 0));

    int correct = 0;
    auto start = std::chrono::high_resolution_clock::now();

    for (size_t i = 0; i < inputs.size(); ++i) {
        auto output = model.forward(inputs[i]);
        // 简化：假设输出是类别索引
        int predicted = 0;  // 实际需要从output中提取

        if (predicted == labels[i]) {
            correct++;
        }

        metrics.confusion_matrix[labels[i]][predicted]++;
    }

    auto end = std::chrono::high_resolution_clock::now();
    metrics.inference_time_ms = std::chrono::duration<float, std::milli>(end - start).count();

    metrics.accuracy = static_cast<float>(correct) / inputs.size();

    // 计算precision, recall, f1
    // 简化实现
    metrics.precision = metrics.accuracy;
    metrics.recall = metrics.accuracy;
    metrics.f1_score = 2 * (metrics.precision * metrics.recall) / (metrics.precision + metrics.recall);

    return metrics;
}

EvaluationMetrics ModelEvaluator::evaluate_regression(
    Model& model,
    const std::vector<Tensor>& inputs,
    const std::vector<float>& targets) {

    EvaluationMetrics metrics;

    std::vector<float> predictions;
    predictions.reserve(inputs.size());

    auto start = std::chrono::high_resolution_clock::now();

    for (const auto& input : inputs) {
        auto output = model.forward(input);
        // 简化：假设输出是单个值
        predictions.push_back(0.0f);  // 实际需要从output中提取
    }

    auto end = std::chrono::high_resolution_clock::now();
    metrics.inference_time_ms = std::chrono::duration<float, std::milli>(end - start).count();

    // 计算MSE
    float sum_squared_error = 0.0f;
    float sum_absolute_error = 0.0f;

    for (size_t i = 0; i < predictions.size(); ++i) {
        float error = predictions[i] - targets[i];
        sum_squared_error += error * error;
        sum_absolute_error += std::abs(error);
    }

    metrics.mse = sum_squared_error / predictions.size();
    metrics.rmse = std::sqrt(metrics.mse);
    metrics.mae = sum_absolute_error / predictions.size();

    // 计算R²
    float mean_target = std::accumulate(targets.begin(), targets.end(), 0.0f) / targets.size();
    float ss_tot = 0.0f;
    for (float target : targets) {
        float diff = target - mean_target;
        ss_tot += diff * diff;
    }
    metrics.r2_score = 1.0f - (sum_squared_error / ss_tot);

    return metrics;
}

ModelEvaluator::DetectionMetrics ModelEvaluator::evaluate_detection(
    Model& model,
    const std::vector<Tensor>& inputs,
    const std::vector<std::vector<BBox>>& ground_truth) {

    DetectionMetrics metrics;
    // 简化实现
    metrics.map = 0.0f;
    metrics.map50 = 0.0f;
    metrics.map75 = 0.0f;

    return metrics;
}

ModelEvaluator::SegmentationMetrics ModelEvaluator::evaluate_segmentation(
    Model& model,
    const std::vector<Tensor>& inputs,
    const std::vector<Tensor>& masks) {

    SegmentationMetrics metrics;
    // 简化实现
    metrics.pixel_accuracy = 0.0f;
    metrics.mean_iou = 0.0f;
    metrics.mean_dice = 0.0f;

    return metrics;
}

ModelEvaluator::PerformanceMetrics ModelEvaluator::evaluate_performance(
    Model& model,
    const std::vector<Tensor>& inputs,
    int num_iterations) {

    PerformanceMetrics metrics;
    std::vector<float> latencies;
    latencies.reserve(num_iterations);

    // 预热
    for (int i = 0; i < 10; ++i) {
        model.forward(inputs[0]);
    }

    // 测量
    for (int i = 0; i < num_iterations; ++i) {
        auto start = std::chrono::high_resolution_clock::now();
        model.forward(inputs[i % inputs.size()]);
        auto end = std::chrono::high_resolution_clock::now();

        float latency = std::chrono::duration<float, std::milli>(end - start).count();
        latencies.push_back(latency);
    }

    // 计算统计
    std::sort(latencies.begin(), latencies.end());

    metrics.avg_latency_ms = std::accumulate(latencies.begin(), latencies.end(), 0.0f) / latencies.size();
    metrics.p50_latency_ms = latencies[latencies.size() / 2];
    metrics.p95_latency_ms = latencies[static_cast<size_t>(latencies.size() * 0.95)];
    metrics.p99_latency_ms = latencies[static_cast<size_t>(latencies.size() * 0.99)];
    metrics.throughput = 1000.0f / metrics.avg_latency_ms;
    metrics.peak_memory_bytes = 0;  // 需要实际测量

    return metrics;
}

std::vector<ModelEvaluator::PerformanceMetrics> ModelEvaluator::analyze_batch_sizes(
    Model& model,
    const Tensor& sample_input,
    const std::vector<int>& batch_sizes) {

    std::vector<PerformanceMetrics> results;

    for (int batch_size : batch_sizes) {
        std::vector<Tensor> batch_inputs(batch_size, sample_input);
        auto metrics = evaluate_performance(model, batch_inputs, 100);
        results.push_back(metrics);
    }

    return results;
}

float ModelEvaluator::compute_iou(const BBox& box1, const BBox& box2) {
    float x1 = std::max(box1.x, box2.x);
    float y1 = std::max(box1.y, box2.y);
    float x2 = std::min(box1.x + box1.w, box2.x + box2.w);
    float y2 = std::min(box1.y + box1.h, box2.y + box2.h);

    if (x2 < x1 || y2 < y1) {
        return 0.0f;
    }

    float intersection = (x2 - x1) * (y2 - y1);
    float union_area = box1.w * box1.h + box2.w * box2.h - intersection;

    return intersection / union_area;
}

float ModelEvaluator::compute_ap(const std::vector<float>& precisions,
                                const std::vector<float>& recalls) {
    // 简化实现
    return 0.0f;
}

// ModelComparator Implementation
ModelComparator::ModelComparator() = default;
ModelComparator::~ModelComparator() = default;

std::vector<ModelComparator::ComparisonResult> ModelComparator::compare_models(
    const std::vector<std::shared_ptr<Model>>& models,
    const std::vector<std::string>& model_names,
    const std::vector<Tensor>& test_inputs,
    const std::vector<int>& test_labels) {

    std::vector<ComparisonResult> results;

    for (size_t i = 0; i < models.size(); ++i) {
        ComparisonResult result;
        result.model_name = model_names[i];
        result.metrics = evaluator_.evaluate_classification(*models[i], test_inputs, test_labels, 10);
        result.relative_performance = 1.0f;  // 相对于基准
        results.push_back(result);
    }

    return results;
}

std::string ModelComparator::generate_report(const std::vector<ComparisonResult>& results) {
    std::string report = "Model Comparison Report\n";
    report += "========================\n\n";

    for (const auto& result : results) {
        report += "Model: " + result.model_name + "\n";
        report += "  Accuracy: " + std::to_string(result.metrics.accuracy) + "\n";
        report += "  F1 Score: " + std::to_string(result.metrics.f1_score) + "\n";
        report += "  Inference Time: " + std::to_string(result.metrics.inference_time_ms) + " ms\n\n";
    }

    return report;
}

void ModelComparator::plot_comparison(const std::vector<ComparisonResult>& results,
                                     const std::string& output_path) {
    // 实现图表绘制
    throw std::runtime_error("plot_comparison not implemented yet");
}

// CrossValidator Implementation
CrossValidator::CrossValidator(Strategy strategy, int n_splits)
    : strategy_(strategy), n_splits_(n_splits) {
}

CrossValidator::~CrossValidator() = default;

CrossValidator::CVResult CrossValidator::cross_validate(
    Model& model,
    const std::vector<Tensor>& inputs,
    const std::vector<int>& labels) {

    CVResult result;

    auto splits = generate_splits(inputs.size());

    for (const auto& [train_indices, val_indices] : splits) {
        // 训练和评估每个fold
        // 简化实现
        EvaluationMetrics metrics;
        result.fold_metrics.push_back(metrics);
    }

    // 计算平均指标
    result.mean_metrics = result.fold_metrics[0];  // 简化
    result.std_metrics = result.fold_metrics[0];   // 简化

    return result;
}

std::vector<std::pair<std::vector<int>, std::vector<int>>>
CrossValidator::generate_splits(int n_samples) {
    std::vector<std::pair<std::vector<int>, std::vector<int>>> splits;

    int fold_size = n_samples / n_splits_;

    for (int i = 0; i < n_splits_; ++i) {
        std::vector<int> train_indices, val_indices;

        for (int j = 0; j < n_samples; ++j) {
            if (j >= i * fold_size && j < (i + 1) * fold_size) {
                val_indices.push_back(j);
            } else {
                train_indices.push_back(j);
            }
        }

        splits.push_back({train_indices, val_indices});
    }

    return splits;
}

// ModelExplainer Implementation
ModelExplainer::ModelExplainer() = default;
ModelExplainer::~ModelExplainer() = default;

std::vector<float> ModelExplainer::compute_feature_importance(
    Model& model,
    const std::vector<Tensor>& inputs,
    const std::vector<int>& labels) {
    throw std::runtime_error("compute_feature_importance not implemented yet");
}

Tensor ModelExplainer::compute_gradcam(
    Model& model,
    const Tensor& input,
    const std::string& target_layer) {
    throw std::runtime_error("compute_gradcam not implemented yet");
}

std::vector<float> ModelExplainer::compute_shap_values(
    Model& model,
    const Tensor& input,
    const std::vector<Tensor>& background_data) {
    throw std::runtime_error("compute_shap_values not implemented yet");
}

Tensor ModelExplainer::visualize_attention(
    Model& model,
    const Tensor& input) {
    throw std::runtime_error("visualize_attention not implemented yet");
}

Tensor ModelExplainer::generate_adversarial_example(
    Model& model,
    const Tensor& input,
    int target_class,
    const AdversarialConfig& config) {
    throw std::runtime_error("generate_adversarial_example not implemented yet");
}

ModelExplainer::RobustnessMetrics ModelExplainer::test_robustness(
    Model& model,
    const std::vector<Tensor>& inputs,
    const std::vector<int>& labels) {
    throw std::runtime_error("test_robustness not implemented yet");
}

// BenchmarkSuite Implementation
BenchmarkSuite::BenchmarkSuite(const BenchmarkConfig& config)
    : config_(config) {
}

BenchmarkSuite::~BenchmarkSuite() = default;

std::vector<BenchmarkSuite::BenchmarkResult> BenchmarkSuite::run_benchmark(
    Model& model,
    const std::string& model_name,
    const Tensor& sample_input) {

    std::vector<BenchmarkResult> results;

    for (const auto& device : config_.devices) {
        model.set_device(device);

        for (int batch_size : config_.batch_sizes) {
            BenchmarkResult result;
            result.model_name = model_name;
            result.device = device;
            result.batch_size = batch_size;

            // 预热
            for (int i = 0; i < config_.warmup_iterations; ++i) {
                model.forward(sample_input);
            }

            // 基准测试
            std::vector<float> latencies;
            for (int i = 0; i < config_.benchmark_iterations; ++i) {
                auto start = std::chrono::high_resolution_clock::now();
                model.forward(sample_input);
                auto end = std::chrono::high_resolution_clock::now();

                float latency = std::chrono::duration<float, std::milli>(end - start).count();
                latencies.push_back(latency);
            }

            result.avg_latency_ms = std::accumulate(latencies.begin(), latencies.end(), 0.0f) / latencies.size();
            result.throughput = 1000.0f * batch_size / result.avg_latency_ms;
            result.memory_usage_bytes = 0;  // 需要实际测量

            results.push_back(result);
        }
    }

    return results;
}

std::string BenchmarkSuite::generate_report(const std::vector<BenchmarkResult>& results) {
    std::string report = "Benchmark Report\n";
    report += "================\n\n";

    for (const auto& result : results) {
        report += "Model: " + result.model_name + "\n";
        report += "  Device: " + result.device + "\n";
        report += "  Batch Size: " + std::to_string(result.batch_size) + "\n";
        report += "  Avg Latency: " + std::to_string(result.avg_latency_ms) + " ms\n";
        report += "  Throughput: " + std::to_string(result.throughput) + " samples/s\n\n";
    }

    return report;
}

void BenchmarkSuite::export_results(const std::vector<BenchmarkResult>& results,
                                   const std::string& output_path,
                                   const std::string& format) {
    // 实现结果导出
    throw std::runtime_error("export_results not implemented yet");
}

} // namespace model_zoo
} // namespace hala
