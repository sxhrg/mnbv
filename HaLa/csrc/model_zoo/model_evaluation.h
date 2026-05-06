#ifndef HALA_MODEL_EVALUATION_H
#define HALA_MODEL_EVALUATION_H

#include "model_registry.h"
#include <vector>
#include <string>
#include <unordered_map>

namespace hala {
namespace model_zoo {

// 评估指标
struct EvaluationMetrics {
    // 分类指标
    float accuracy = 0.0f;
    float precision = 0.0f;
    float recall = 0.0f;
    float f1_score = 0.0f;
    std::vector<std::vector<int>> confusion_matrix;

    // 回归指标
    float mse = 0.0f;
    float rmse = 0.0f;
    float mae = 0.0f;
    float r2_score = 0.0f;

    // 性能指标
    float inference_time_ms = 0.0f;
    float throughput = 0.0f;
    size_t memory_usage_bytes = 0.0f;

    // 自定义指标
    std::unordered_map<std::string, float> custom_metrics;
};

// 模型评估器
class ModelEvaluator {
public:
    ModelEvaluator();
    ~ModelEvaluator();

    // 评估分类模型
    EvaluationMetrics evaluate_classification(
        Model& model,
        const std::vector<Tensor>& inputs,
        const std::vector<int>& labels,
        int num_classes);

    // 评估回归模型
    EvaluationMetrics evaluate_regression(
        Model& model,
        const std::vector<Tensor>& inputs,
        const std::vector<float>& targets);

    // 评估检测模型
    struct DetectionMetrics {
        float map;  // Mean Average Precision
        float map50;
        float map75;
        std::unordered_map<int, float> per_class_ap;
    };

    DetectionMetrics evaluate_detection(
        Model& model,
        const std::vector<Tensor>& inputs,
        const std::vector<std::vector<BBox>>& ground_truth);

    // 评估分割模型
    struct SegmentationMetrics {
        float pixel_accuracy;
        float mean_iou;
        float mean_dice;
        std::vector<float> per_class_iou;
    };

    SegmentationMetrics evaluate_segmentation(
        Model& model,
        const std::vector<Tensor>& inputs,
        const std::vector<Tensor>& masks);

    // 性能评估
    struct PerformanceMetrics {
        float avg_latency_ms;
        float p50_latency_ms;
        float p95_latency_ms;
        float p99_latency_ms;
        float throughput;
        size_t peak_memory_bytes;
    };

    PerformanceMetrics evaluate_performance(
        Model& model,
        const std::vector<Tensor>& inputs,
        int num_iterations = 100);

    // 批量大小性能分析
    std::vector<PerformanceMetrics> analyze_batch_sizes(
        Model& model,
        const Tensor& sample_input,
        const std::vector<int>& batch_sizes);

private:
    struct BBox {
        float x, y, w, h;
        int class_id;
        float confidence;
    };

    float compute_iou(const BBox& box1, const BBox& box2);
    float compute_ap(const std::vector<float>& precisions,
                    const std::vector<float>& recalls);
};

// 模型对比器
class ModelComparator {
public:
    struct ComparisonResult {
        std::string model_name;
        EvaluationMetrics metrics;
        float relative_performance;  // 相对于基准模型
    };

    ModelComparator();
    ~ModelComparator();

    // 对比多个模型
    std::vector<ComparisonResult> compare_models(
        const std::vector<std::shared_ptr<Model>>& models,
        const std::vector<std::string>& model_names,
        const std::vector<Tensor>& test_inputs,
        const std::vector<int>& test_labels);

    // 生成对比报告
    std::string generate_report(const std::vector<ComparisonResult>& results);

    // 绘制对比图表
    void plot_comparison(const std::vector<ComparisonResult>& results,
                        const std::string& output_path);

private:
    ModelEvaluator evaluator_;
};

// 交叉验证
class CrossValidator {
public:
    enum class Strategy {
        K_FOLD,
        STRATIFIED_K_FOLD,
        LEAVE_ONE_OUT,
        TIME_SERIES_SPLIT
    };

    CrossValidator(Strategy strategy = Strategy::K_FOLD, int n_splits = 5);
    ~CrossValidator();

    // 执行交叉验证
    struct CVResult {
        std::vector<EvaluationMetrics> fold_metrics;
        EvaluationMetrics mean_metrics;
        EvaluationMetrics std_metrics;
    };

    CVResult cross_validate(
        Model& model,
        const std::vector<Tensor>& inputs,
        const std::vector<int>& labels);

private:
    Strategy strategy_;
    int n_splits_;

    std::vector<std::pair<std::vector<int>, std::vector<int>>>
    generate_splits(int n_samples);
};

// 模型可解释性
class ModelExplainer {
public:
    ModelExplainer();
    ~ModelExplainer();

    // 特征重要性
    std::vector<float> compute_feature_importance(
        Model& model,
        const std::vector<Tensor>& inputs,
        const std::vector<int>& labels);

    // 梯度类激活映射 (Grad-CAM)
    Tensor compute_gradcam(
        Model& model,
        const Tensor& input,
        const std::string& target_layer);

    // SHAP值
    std::vector<float> compute_shap_values(
        Model& model,
        const Tensor& input,
        const std::vector<Tensor>& background_data);

    // 注意力可视化
    Tensor visualize_attention(
        Model& model,
        const Tensor& input);

    // 对抗样本生成
    struct AdversarialConfig {
        float epsilon = 0.01f;
        int num_iterations = 10;
        float step_size = 0.001f;
    };

    Tensor generate_adversarial_example(
        Model& model,
        const Tensor& input,
        int target_class,
        const AdversarialConfig& config);

    // 模型鲁棒性测试
    struct RobustnessMetrics {
        float adversarial_accuracy;
        float noise_robustness;
        float rotation_robustness;
        float scale_robustness;
    };

    RobustnessMetrics test_robustness(
        Model& model,
        const std::vector<Tensor>& inputs,
        const std::vector<int>& labels);
};

// 基准测试套件
class BenchmarkSuite {
public:
    struct BenchmarkConfig {
        std::vector<int> batch_sizes = {1, 8, 16, 32};
        std::vector<std::string> devices = {"cpu"};
        int warmup_iterations = 10;
        int benchmark_iterations = 100;
        bool measure_memory = true;
    };

    BenchmarkSuite(const BenchmarkConfig& config = BenchmarkConfig());
    ~BenchmarkSuite();

    // 运行基准测试
    struct BenchmarkResult {
        std::string model_name;
        std::string device;
        int batch_size;
        float avg_latency_ms;
        float throughput;
        size_t memory_usage_bytes;
    };

    std::vector<BenchmarkResult> run_benchmark(
        Model& model,
        const std::string& model_name,
        const Tensor& sample_input);

    // 生成基准测试报告
    std::string generate_report(const std::vector<BenchmarkResult>& results);

    // 导出结果
    void export_results(const std::vector<BenchmarkResult>& results,
                       const std::string& output_path,
                       const std::string& format = "json");

private:
    BenchmarkConfig config_;
};

} // namespace model_zoo
} // namespace hala

#endif // HALA_MODEL_EVALUATION_H
