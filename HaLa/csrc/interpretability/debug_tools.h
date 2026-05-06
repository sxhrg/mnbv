#ifndef HALA_INTERPRETABILITY_DEBUG_TOOLS_H
#define HALA_INTERPRETABILITY_DEBUG_TOOLS_H

#include <vector>
#include <string>
#include <map>
#include <functional>

namespace hala {
namespace interpretability {

// 梯度检查器
class GradientChecker {
public:
    GradientChecker(double epsilon = 1e-5, double tolerance = 1e-4);

    // 检查梯度
    struct GradientCheckResult {
        bool passed;
        double max_relative_error;
        double avg_relative_error;
        std::vector<double> relative_errors;
        std::vector<std::string> problematic_parameters;
    };

    GradientCheckResult check_gradients(
        std::function<double(const std::vector<double>&)> loss_func,
        std::function<std::vector<double>(const std::vector<double>&)> gradient_func,
        const std::vector<double>& parameters
    );

    // 数值梯度
    std::vector<double> compute_numerical_gradient(
        std::function<double(const std::vector<double>&)> loss_func,
        const std::vector<double>& parameters
    );

    void set_epsilon(double eps) { epsilon_ = eps; }
    void set_tolerance(double tol) { tolerance_ = tol; }

private:
    double epsilon_;
    double tolerance_;

    double compute_relative_error(double analytical, double numerical);
};

// 激活统计分析器
class ActivationStatistics {
public:
    ActivationStatistics() = default;

    // 记录激活
    void record(const std::string& layer_name, const std::vector<std::vector<double>>& activations);

    // 统计信息
    struct Stats {
        double mean;
        double std;
        double min;
        double max;
        double median;
        double sparsity;
        std::vector<double> percentiles;
    };

    Stats get_stats(const std::string& layer_name);

    // 检测异常激活
    struct AnomalyReport {
        std::vector<std::string> layers_with_nan;
        std::vector<std::string> layers_with_inf;
        std::vector<std::string> saturated_layers;
        std::vector<std::string> dead_layers;
    };

    AnomalyReport detect_anomalies(double saturation_threshold = 0.9, double dead_threshold = 0.1);

    // 比较不同时间点的激活
    std::map<std::string, double> compare_activations(const std::string& checkpoint1, const std::string& checkpoint2);

    // 导出统计报告
    std::string export_report();

    void clear();

private:
    std::map<std::string, std::vector<std::vector<double>>> activations_;
    std::map<std::string, std::map<std::string, std::vector<std::vector<double>>>> checkpoints_;

    Stats compute_stats(const std::vector<std::vector<double>>& data);
};

// 权重分布分析器
class WeightDistributionAnalyzer {
public:
    WeightDistributionAnalyzer() = default;

    // 记录权重
    void record(const std::string& layer_name, const std::vector<double>& weights);

    // 分布统计
    struct Distribution {
        double mean;
        double std;
        double min;
        double max;
        double skewness;
        double kurtosis;
        std::vector<int> histogram;
    };

    Distribution get_distribution(const std::string& layer_name, int num_bins = 50);

    // 检测权重问题
    struct WeightIssues {
        std::vector<std::string> layers_with_large_weights;
        std::vector<std::string> layers_with_small_weights;
        std::vector<std::string> layers_with_nan;
        std::map<std::string, int> dead_neurons_count;
    };

    WeightIssues detect_issues(double large_threshold = 10.0, double small_threshold = 1e-5);

    // 权重初始化检查
    bool check_initialization(const std::string& layer_name, const std::string& init_method);

    // 导出分布图数据
    std::string export_distribution_json(const std::string& layer_name);

    void clear();

private:
    std::map<std::string, std::vector<double>> weights_;

    double compute_skewness(const std::vector<double>& data, double mean, double std);
    double compute_kurtosis(const std::vector<double>& data, double mean, double std);
};

// 死神经元检测器
class DeadNeuronDetector {
public:
    DeadNeuronDetector(double threshold = 1e-8);

    // 检测死神经元
    struct DeadNeuronReport {
        std::map<std::string, std::vector<int>> dead_neurons;  // layer -> neuron indices
        std::map<std::string, double> dead_ratio;
        int total_dead;
        int total_neurons;
    };

    DeadNeuronReport detect_from_activations(
        const std::map<std::string, std::vector<std::vector<double>>>& activations
    );

    DeadNeuronReport detect_from_weights(
        const std::map<std::string, std::vector<double>>& weights
    );

    // 检测从未激活的神经元
    std::vector<int> find_never_activated(
        const std::vector<std::vector<double>>& activations,
        double threshold = 0.0
    );

    // 检测总是饱和的神经元
    std::vector<int> find_saturated(
        const std::vector<std::vector<double>>& activations,
        double saturation_value = 1.0,
        double tolerance = 0.01
    );

    void set_threshold(double t) { threshold_ = t; }

private:
    double threshold_;
};

// 梯度消失/爆炸检测器
class GradientFlowAnalyzer {
public:
    GradientFlowAnalyzer() = default;

    // 记录梯度
    void record(const std::string& layer_name, const std::vector<std::vector<double>>& gradients);

    // 梯度流分析
    struct GradientFlow {
        std::map<std::string, double> layer_gradient_norms;
        std::vector<std::string> vanishing_layers;
        std::vector<std::string> exploding_layers;
        double gradient_ratio;  // 最后层/第一层
        bool healthy;
    };

    GradientFlow analyze(double vanishing_threshold = 1e-7, double exploding_threshold = 1e3);

    // 计算梯度范数
    std::map<std::string, double> compute_gradient_norms();

    // 梯度流可视化数据
    std::string generate_flow_visualization();

    // 建议
    std::vector<std::string> get_recommendations(const GradientFlow& flow);

    void clear();

private:
    std::map<std::string, std::vector<std::vector<double>>> gradients_;

    double compute_l2_norm(const std::vector<std::vector<double>>& data);
};

// 训练监控器
class TrainingMonitor {
public:
    TrainingMonitor() = default;

    // 记录训练指标
    void record_epoch(int epoch, const std::map<std::string, double>& metrics);

    // 检测训练问题
    struct TrainingIssues {
        bool overfitting;
        bool underfitting;
        bool oscillating;
        bool plateaued;
        std::vector<std::string> warnings;
    };

    TrainingIssues detect_issues(int lookback_window = 10);

    // 学习率建议
    struct LearningRateAdvice {
        bool should_decrease;
        bool should_increase;
        double suggested_lr;
        std::string reason;
    };

    LearningRateAdvice suggest_learning_rate(double current_lr);

    // 早停建议
    bool should_stop_early(int patience = 10, double min_delta = 1e-4);

    // 导出训练曲线
    std::string export_training_curves();

    void clear();

private:
    std::vector<int> epochs_;
    std::vector<std::map<std::string, double>> metrics_history_;

    bool is_oscillating(const std::vector<double>& values, int window);
    bool is_plateaued(const std::vector<double>& values, int window, double threshold);
};

// 模型健康检查器
class ModelHealthChecker {
public:
    ModelHealthChecker() = default;

    // 全面健康检查
    struct HealthReport {
        bool overall_healthy;
        std::vector<std::string> errors;
        std::vector<std::string> warnings;
        std::vector<std::string> suggestions;
        std::map<std::string, bool> checks;
    };

    HealthReport run_full_check(
        const std::map<std::string, std::vector<double>>& weights,
        const std::map<std::string, std::vector<std::vector<double>>>& activations,
        const std::map<std::string, std::vector<std::vector<double>>>& gradients
    );

    // 单项检查
    bool check_weights(const std::map<std::string, std::vector<double>>& weights);
    bool check_activations(const std::map<std::string, std::vector<std::vector<double>>>& activations);
    bool check_gradients(const std::map<std::string, std::vector<std::vector<double>>>& gradients);

    // 生成诊断报告
    std::string generate_diagnostic_report(const HealthReport& report);
};

} // namespace interpretability
} // namespace hala

#endif // HALA_INTERPRETABILITY_DEBUG_TOOLS_H
