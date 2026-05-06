#include "debug_tools.h"
#include <algorithm>
#include <numeric>
#include <cmath>
#include <sstream>
#include <iomanip>
#include <limits>

namespace hala {
namespace interpretability {

// GradientChecker实现
GradientChecker::GradientChecker(double epsilon, double tolerance)
    : epsilon_(epsilon), tolerance_(tolerance) {}

GradientChecker::GradientCheckResult GradientChecker::check_gradients(
    std::function<double(const std::vector<double>&)> loss_func,
    std::function<std::vector<double>(const std::vector<double>&)> gradient_func,
    const std::vector<double>& parameters) {

    GradientCheckResult result;
    result.passed = true;

    auto analytical_grad = gradient_func(parameters);
    auto numerical_grad = compute_numerical_gradient(loss_func, parameters);

    result.relative_errors.resize(parameters.size());
    double sum_error = 0.0;
    result.max_relative_error = 0.0;

    for (size_t i = 0; i < parameters.size(); ++i) {
        double rel_error = compute_relative_error(analytical_grad[i], numerical_grad[i]);
        result.relative_errors[i] = rel_error;
        sum_error += rel_error;

        if (rel_error > result.max_relative_error) {
            result.max_relative_error = rel_error;
        }

        if (rel_error > tolerance_) {
            result.passed = false;
            result.problematic_parameters.push_back("param_" + std::to_string(i));
        }
    }

    result.avg_relative_error = sum_error / parameters.size();

    return result;
}

std::vector<double> GradientChecker::compute_numerical_gradient(
    std::function<double(const std::vector<double>&)> loss_func,
    const std::vector<double>& parameters) {

    std::vector<double> numerical_grad(parameters.size());

    for (size_t i = 0; i < parameters.size(); ++i) {
        auto params_plus = parameters;
        auto params_minus = parameters;

        params_plus[i] += epsilon_;
        params_minus[i] -= epsilon_;

        double loss_plus = loss_func(params_plus);
        double loss_minus = loss_func(params_minus);

        numerical_grad[i] = (loss_plus - loss_minus) / (2.0 * epsilon_);
    }

    return numerical_grad;
}

double GradientChecker::compute_relative_error(double analytical, double numerical) {
    double numerator = std::abs(analytical - numerical);
    double denominator = std::max(std::abs(analytical), std::abs(numerical));

    if (denominator < 1e-10) {
        return numerator;
    }

    return numerator / denominator;
}

// ActivationStatistics实现
void ActivationStatistics::record(const std::string& layer_name, const std::vector<std::vector<double>>& activations) {
    activations_[layer_name] = activations;
}

ActivationStatistics::Stats ActivationStatistics::get_stats(const std::string& layer_name) {
    if (activations_.find(layer_name) == activations_.end()) {
        return Stats{};
    }

    return compute_stats(activations_[layer_name]);
}

ActivationStatistics::Stats ActivationStatistics::compute_stats(const std::vector<std::vector<double>>& data) {
    Stats stats;

    std::vector<double> flat_data;
    for (const auto& row : data) {
        flat_data.insert(flat_data.end(), row.begin(), row.end());
    }

    if (flat_data.empty()) {
        return stats;
    }

    stats.mean = std::accumulate(flat_data.begin(), flat_data.end(), 0.0) / flat_data.size();

    double sq_sum = std::inner_product(flat_data.begin(), flat_data.end(), flat_data.begin(), 0.0);
    stats.std = std::sqrt(sq_sum / flat_data.size() - stats.mean * stats.mean);

    stats.min = *std::min_element(flat_data.begin(), flat_data.end());
    stats.max = *std::max_element(flat_data.begin(), flat_data.end());

    std::vector<double> sorted_data = flat_data;
    std::sort(sorted_data.begin(), sorted_data.end());
    stats.median = sorted_data[sorted_data.size() / 2];

    stats.percentiles.push_back(sorted_data[sorted_data.size() / 4]);
    stats.percentiles.push_back(stats.median);
    stats.percentiles.push_back(sorted_data[sorted_data.size() * 3 / 4]);

    int zero_count = std::count_if(flat_data.begin(), flat_data.end(),
                                   [](double x) { return std::abs(x) < 1e-10; });
    stats.sparsity = static_cast<double>(zero_count) / flat_data.size();

    return stats;
}

ActivationStatistics::AnomalyReport ActivationStatistics::detect_anomalies(
    double saturation_threshold,
    double dead_threshold) {

    AnomalyReport report;

    for (const auto& [layer_name, activations] : activations_) {
        std::vector<double> flat_data;
        for (const auto& row : activations) {
            flat_data.insert(flat_data.end(), row.begin(), row.end());
        }

        // 检查NaN
        bool has_nan = std::any_of(flat_data.begin(), flat_data.end(),
                                   [](double x) { return std::isnan(x); });
        if (has_nan) {
            report.layers_with_nan.push_back(layer_name);
        }

        // 检查Inf
        bool has_inf = std::any_of(flat_data.begin(), flat_data.end(),
                                   [](double x) { return std::isinf(x); });
        if (has_inf) {
            report.layers_with_inf.push_back(layer_name);
        }

        // 检查饱和
        auto stats = compute_stats(activations);
        if (stats.sparsity > saturation_threshold) {
            report.saturated_layers.push_back(layer_name);
        }

        // 检查死层
        if (stats.max < dead_threshold) {
            report.dead_layers.push_back(layer_name);
        }
    }

    return report;
}

std::map<std::string, double> ActivationStatistics::compare_activations(
    const std::string& checkpoint1,
    const std::string& checkpoint2) {

    std::map<std::string, double> differences;

    if (checkpoints_.find(checkpoint1) == checkpoints_.end() ||
        checkpoints_.find(checkpoint2) == checkpoints_.end()) {
        return differences;
    }

    const auto& acts1 = checkpoints_[checkpoint1];
    const auto& acts2 = checkpoints_[checkpoint2];

    for (const auto& [layer_name, activations1] : acts1) {
        if (acts2.find(layer_name) != acts2.end()) {
            const auto& activations2 = acts2.at(layer_name);

            double diff = 0.0;
            int count = 0;

            for (size_t i = 0; i < std::min(activations1.size(), activations2.size()); ++i) {
                for (size_t j = 0; j < std::min(activations1[i].size(), activations2[i].size()); ++j) {
                    double d = activations1[i][j] - activations2[i][j];
                    diff += d * d;
                    count++;
                }
            }

            differences[layer_name] = std::sqrt(diff / count);
        }
    }

    return differences;
}

std::string ActivationStatistics::export_report() {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6);
    oss << "Activation Statistics Report\n";
    oss << "============================\n\n";

    for (const auto& [layer_name, activations] : activations_) {
        auto stats = compute_stats(activations);
        oss << "Layer: " << layer_name << "\n";
        oss << "  Mean: " << stats.mean << "\n";
        oss << "  Std: " << stats.std << "\n";
        oss << "  Min: " << stats.min << "\n";
        oss << "  Max: " << stats.max << "\n";
        oss << "  Sparsity: " << stats.sparsity << "\n\n";
    }

    return oss.str();
}

void ActivationStatistics::clear() {
    activations_.clear();
    checkpoints_.clear();
}

// WeightDistributionAnalyzer实现
void WeightDistributionAnalyzer::record(const std::string& layer_name, const std::vector<double>& weights) {
    weights_[layer_name] = weights;
}

WeightDistributionAnalyzer::Distribution WeightDistributionAnalyzer::get_distribution(
    const std::string& layer_name,
    int num_bins) {

    Distribution dist;

    if (weights_.find(layer_name) == weights_.end()) {
        return dist;
    }

    const auto& weights = weights_[layer_name];

    if (weights.empty()) {
        return dist;
    }

    dist.mean = std::accumulate(weights.begin(), weights.end(), 0.0) / weights.size();

    double sq_sum = std::inner_product(weights.begin(), weights.end(), weights.begin(), 0.0);
    dist.std = std::sqrt(sq_sum / weights.size() - dist.mean * dist.mean);

    dist.min = *std::min_element(weights.begin(), weights.end());
    dist.max = *std::max_element(weights.begin(), weights.end());

    dist.skewness = compute_skewness(weights, dist.mean, dist.std);
    dist.kurtosis = compute_kurtosis(weights, dist.mean, dist.std);

    // 生成直方图
    double bin_width = (dist.max - dist.min) / num_bins;
    dist.histogram.resize(num_bins, 0);

    for (double w : weights) {
        int bin = static_cast<int>((w - dist.min) / bin_width);
        bin = std::min(bin, num_bins - 1);
        dist.histogram[bin]++;
    }

    return dist;
}

WeightDistributionAnalyzer::WeightIssues WeightDistributionAnalyzer::detect_issues(
    double large_threshold,
    double small_threshold) {

    WeightIssues issues;

    for (const auto& [layer_name, weights] : weights_) {
        // 检查大权重
        bool has_large = std::any_of(weights.begin(), weights.end(),
                                     [large_threshold](double w) { return std::abs(w) > large_threshold; });
        if (has_large) {
            issues.layers_with_large_weights.push_back(layer_name);
        }

        // 检查小权重
        bool all_small = std::all_of(weights.begin(), weights.end(),
                                     [small_threshold](double w) { return std::abs(w) < small_threshold; });
        if (all_small) {
            issues.layers_with_small_weights.push_back(layer_name);
        }

        // 检查NaN
        bool has_nan = std::any_of(weights.begin(), weights.end(),
                                   [](double w) { return std::isnan(w); });
        if (has_nan) {
            issues.layers_with_nan.push_back(layer_name);
        }

        // 统计死神经元
        int dead_count = std::count_if(weights.begin(), weights.end(),
                                       [](double w) { return std::abs(w) < 1e-8; });
        if (dead_count > 0) {
            issues.dead_neurons_count[layer_name] = dead_count;
        }
    }

    return issues;
}

bool WeightDistributionAnalyzer::check_initialization(
    const std::string& layer_name,
    const std::string& init_method) {

    if (weights_.find(layer_name) == weights_.end()) {
        return false;
    }

    auto dist = get_distribution(layer_name);

    // 简单检查：Xavier初始化应该有接近0的均值
    if (init_method == "xavier" || init_method == "glorot") {
        return std::abs(dist.mean) < 0.1 && dist.std > 0.01 && dist.std < 1.0;
    }

    return true;
}

std::string WeightDistributionAnalyzer::export_distribution_json(const std::string& layer_name) {
    auto dist = get_distribution(layer_name);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6);
    oss << "{\n";
    oss << "  \"layer\": \"" << layer_name << "\",\n";
    oss << "  \"mean\": " << dist.mean << ",\n";
    oss << "  \"std\": " << dist.std << ",\n";
    oss << "  \"min\": " << dist.min << ",\n";
    oss << "  \"max\": " << dist.max << ",\n";
    oss << "  \"skewness\": " << dist.skewness << ",\n";
    oss << "  \"kurtosis\": " << dist.kurtosis << "\n";
    oss << "}";

    return oss.str();
}

void WeightDistributionAnalyzer::clear() {
    weights_.clear();
}

double WeightDistributionAnalyzer::compute_skewness(
    const std::vector<double>& data,
    double mean,
    double std) {

    if (std < 1e-10) return 0.0;

    double skew = 0.0;
    for (double x : data) {
        double z = (x - mean) / std;
        skew += z * z * z;
    }

    return skew / data.size();
}

double WeightDistributionAnalyzer::compute_kurtosis(
    const std::vector<double>& data,
    double mean,
    double std) {

    if (std < 1e-10) return 0.0;

    double kurt = 0.0;
    for (double x : data) {
        double z = (x - mean) / std;
        kurt += z * z * z * z;
    }

    return kurt / data.size() - 3.0;  // 超额峰度
}

// DeadNeuronDetector实现
DeadNeuronDetector::DeadNeuronDetector(double threshold)
    : threshold_(threshold) {}

DeadNeuronDetector::DeadNeuronReport DeadNeuronDetector::detect_from_activations(
    const std::map<std::string, std::vector<std::vector<double>>>& activations) {

    DeadNeuronReport report;
    report.total_dead = 0;
    report.total_neurons = 0;

    for (const auto& [layer_name, acts] : activations) {
        std::vector<int> dead_indices;

        if (acts.empty() || acts[0].empty()) continue;

        size_t n_neurons = acts[0].size();
        report.total_neurons += n_neurons;

        for (size_t neuron = 0; neuron < n_neurons; ++neuron) {
            double max_activation = 0.0;

            for (const auto& sample : acts) {
                if (neuron < sample.size()) {
                    max_activation = std::max(max_activation, std::abs(sample[neuron]));
                }
            }

            if (max_activation < threshold_) {
                dead_indices.push_back(neuron);
                report.total_dead++;
            }
        }

        if (!dead_indices.empty()) {
            report.dead_neurons[layer_name] = dead_indices;
            report.dead_ratio[layer_name] = static_cast<double>(dead_indices.size()) / n_neurons;
        }
    }

    return report;
}

DeadNeuronDetector::DeadNeuronReport DeadNeuronDetector::detect_from_weights(
    const std::map<std::string, std::vector<double>>& weights) {

    DeadNeuronReport report;
    report.total_dead = 0;
    report.total_neurons = 0;

    for (const auto& [layer_name, w] : weights) {
        std::vector<int> dead_indices;
        report.total_neurons += w.size();

        for (size_t i = 0; i < w.size(); ++i) {
            if (std::abs(w[i]) < threshold_) {
                dead_indices.push_back(i);
                report.total_dead++;
            }
        }

        if (!dead_indices.empty()) {
            report.dead_neurons[layer_name] = dead_indices;
            report.dead_ratio[layer_name] = static_cast<double>(dead_indices.size()) / w.size();
        }
    }

    return report;
}

std::vector<int> DeadNeuronDetector::find_never_activated(
    const std::vector<std::vector<double>>& activations,
    double threshold) {

    std::vector<int> never_activated;

    if (activations.empty() || activations[0].empty()) {
        return never_activated;
    }

    size_t n_neurons = activations[0].size();

    for (size_t neuron = 0; neuron < n_neurons; ++neuron) {
        bool ever_activated = false;

        for (const auto& sample : activations) {
            if (neuron < sample.size() && sample[neuron] > threshold) {
                ever_activated = true;
                break;
            }
        }

        if (!ever_activated) {
            never_activated.push_back(neuron);
        }
    }

    return never_activated;
}

std::vector<int> DeadNeuronDetector::find_saturated(
    const std::vector<std::vector<double>>& activations,
    double saturation_value,
    double tolerance) {

    std::vector<int> saturated;

    if (activations.empty() || activations[0].empty()) {
        return saturated;
    }

    size_t n_neurons = activations[0].size();

    for (size_t neuron = 0; neuron < n_neurons; ++neuron) {
        bool always_saturated = true;

        for (const auto& sample : activations) {
            if (neuron < sample.size() &&
                std::abs(sample[neuron] - saturation_value) > tolerance) {
                always_saturated = false;
                break;
            }
        }

        if (always_saturated) {
            saturated.push_back(neuron);
        }
    }

    return saturated;
}

// GradientFlowAnalyzer实现
void GradientFlowAnalyzer::record(const std::string& layer_name, const std::vector<std::vector<double>>& gradients) {
    gradients_[layer_name] = gradients;
}

GradientFlowAnalyzer::GradientFlow GradientFlowAnalyzer::analyze(
    double vanishing_threshold,
    double exploding_threshold) {

    GradientFlow flow;
    flow.healthy = true;
    flow.gradient_ratio = 1.0;

    flow.layer_gradient_norms = compute_gradient_norms();

    double first_norm = 0.0, last_norm = 0.0;
    bool first_set = false;

    for (const auto& [layer_name, norm] : flow.layer_gradient_norms) {
        if (!first_set) {
            first_norm = norm;
            first_set = true;
        }
        last_norm = norm;

        if (norm < vanishing_threshold) {
            flow.vanishing_layers.push_back(layer_name);
            flow.healthy = false;
        }

        if (norm > exploding_threshold) {
            flow.exploding_layers.push_back(layer_name);
            flow.healthy = false;
        }
    }

    if (first_norm > 1e-10) {
        flow.gradient_ratio = last_norm / first_norm;
    }

    return flow;
}

std::map<std::string, double> GradientFlowAnalyzer::compute_gradient_norms() {
    std::map<std::string, double> norms;

    for (const auto& [layer_name, gradients] : gradients_) {
        norms[layer_name] = compute_l2_norm(gradients);
    }

    return norms;
}

double GradientFlowAnalyzer::compute_l2_norm(const std::vector<std::vector<double>>& data) {
    double sum = 0.0;

    for (const auto& row : data) {
        for (double val : row) {
            sum += val * val;
        }
    }

    return std::sqrt(sum);
}

std::string GradientFlowAnalyzer::generate_flow_visualization() {
    auto norms = compute_gradient_norms();

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6);
    oss << "{\n";
    oss << "  \"layers\": [\n";

    size_t idx = 0;
    for (const auto& [layer_name, norm] : norms) {
        oss << "    {\"name\": \"" << layer_name << "\", \"norm\": " << norm << "}";
        if (++idx < norms.size()) oss << ",";
        oss << "\n";
    }

    oss << "  ]\n";
    oss << "}";

    return oss.str();
}

std::vector<std::string> GradientFlowAnalyzer::get_recommendations(const GradientFlow& flow) {
    std::vector<std::string> recommendations;

    if (!flow.vanishing_layers.empty()) {
        recommendations.push_back("Consider using residual connections or batch normalization");
        recommendations.push_back("Try using ReLU or LeakyReLU activation functions");
        recommendations.push_back("Reduce network depth or use gradient clipping");
    }

    if (!flow.exploding_layers.empty()) {
        recommendations.push_back("Apply gradient clipping");
        recommendations.push_back("Reduce learning rate");
        recommendations.push_back("Use batch normalization or layer normalization");
    }

    if (flow.gradient_ratio < 0.01) {
        recommendations.push_back("Gradient vanishing detected: consider skip connections");
    }

    if (flow.gradient_ratio > 100.0) {
        recommendations.push_back("Gradient exploding detected: apply gradient clipping");
    }

    return recommendations;
}

void GradientFlowAnalyzer::clear() {
    gradients_.clear();
}

// TrainingMonitor实现
void TrainingMonitor::record_epoch(int epoch, const std::map<std::string, double>& metrics) {
    epochs_.push_back(epoch);
    metrics_history_.push_back(metrics);
}

TrainingMonitor::TrainingIssues TrainingMonitor::detect_issues(int lookback_window) {
    TrainingIssues issues;
    issues.overfitting = false;
    issues.underfitting = false;
    issues.oscillating = false;
    issues.plateaued = false;

    if (metrics_history_.size() < lookback_window) {
        return issues;
    }

    // 提取训练和验证损失
    std::vector<double> train_loss, val_loss;
    for (const auto& metrics : metrics_history_) {
        if (metrics.find("train_loss") != metrics.end()) {
            train_loss.push_back(metrics.at("train_loss"));
        }
        if (metrics.find("val_loss") != metrics.end()) {
            val_loss.push_back(metrics.at("val_loss"));
        }
    }

    // 检测过拟合
    if (train_loss.size() >= lookback_window && val_loss.size() >= lookback_window) {
        double recent_train = train_loss.back();
        double recent_val = val_loss.back();

        if (recent_val > recent_train * 1.5) {
            issues.overfitting = true;
            issues.warnings.push_back("Validation loss significantly higher than training loss");
        }
    }

    // 检测欠拟合
    if (train_loss.size() >= lookback_window) {
        double recent_train = train_loss.back();
        if (recent_train > 1.0) {  // 简化判断
            issues.underfitting = true;
            issues.warnings.push_back("Training loss remains high");
        }
    }

    // 检测震荡
    if (train_loss.size() >= lookback_window) {
        issues.oscillating = is_oscillating(train_loss, lookback_window);
        if (issues.oscillating) {
            issues.warnings.push_back("Training loss is oscillating");
        }
    }

    // 检测平台期
    if (train_loss.size() >= lookback_window) {
        issues.plateaued = is_plateaued(train_loss, lookback_window, 1e-4);
        if (issues.plateaued) {
            issues.warnings.push_back("Training has plateaued");
        }
    }

    return issues;
}

TrainingMonitor::LearningRateAdvice TrainingMonitor::suggest_learning_rate(double current_lr) {
    LearningRateAdvice advice;
    advice.should_decrease = false;
    advice.should_increase = false;
    advice.suggested_lr = current_lr;

    auto issues = detect_issues();

    if (issues.oscillating) {
        advice.should_decrease = true;
        advice.suggested_lr = current_lr * 0.5;
        advice.reason = "Oscillating loss suggests learning rate is too high";
    } else if (issues.plateaued) {
        advice.should_decrease = true;
        advice.suggested_lr = current_lr * 0.1;
        advice.reason = "Plateaued training suggests need for learning rate reduction";
    }

    return advice;
}

bool TrainingMonitor::should_stop_early(int patience, double min_delta) {
    if (metrics_history_.size() < patience) {
        return false;
    }

    // 检查验证损失
    std::vector<double> val_loss;
    for (const auto& metrics : metrics_history_) {
        if (metrics.find("val_loss") != metrics.end()) {
            val_loss.push_back(metrics.at("val_loss"));
        }
    }

    if (val_loss.size() < patience) {
        return false;
    }

    double best_loss = *std::min_element(val_loss.end() - patience, val_loss.end());
    double current_loss = val_loss.back();

    return (current_loss - best_loss) > min_delta;
}

std::string TrainingMonitor::export_training_curves() {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6);
    oss << "{\n";
    oss << "  \"epochs\": [";

    for (size_t i = 0; i < epochs_.size(); ++i) {
        oss << epochs_[i];
        if (i < epochs_.size() - 1) oss << ", ";
    }

    oss << "],\n";
    oss << "  \"metrics\": [\n";

    for (size_t i = 0; i < metrics_history_.size(); ++i) {
        oss << "    {";
        size_t j = 0;
        for (const auto& [key, value] : metrics_history_[i]) {
            oss << "\"" << key << "\": " << value;
            if (++j < metrics_history_[i].size()) oss << ", ";
        }
        oss << "}";
        if (i < metrics_history_.size() - 1) oss << ",";
        oss << "\n";
    }

    oss << "  ]\n";
    oss << "}";

    return oss.str();
}

void TrainingMonitor::clear() {
    epochs_.clear();
    metrics_history_.clear();
}

bool TrainingMonitor::is_oscillating(const std::vector<double>& values, int window) {
    if (values.size() < window) return false;

    int sign_changes = 0;
    for (size_t i = values.size() - window + 1; i < values.size(); ++i) {
        double diff1 = values[i-1] - values[i-2];
        double diff2 = values[i] - values[i-1];
        if (diff1 * diff2 < 0) sign_changes++;
    }

    return sign_changes > window / 2;
}

bool TrainingMonitor::is_plateaued(const std::vector<double>& values, int window, double threshold) {
    if (values.size() < window) return false;

    double max_change = 0.0;
    for (size_t i = values.size() - window + 1; i < values.size(); ++i) {
        max_change = std::max(max_change, std::abs(values[i] - values[i-1]));
    }

    return max_change < threshold;
}

// ModelHealthChecker实现
ModelHealthChecker::HealthReport ModelHealthChecker::run_full_check(
    const std::map<std::string, std::vector<double>>& weights,
    const std::map<std::string, std::vector<std::vector<double>>>& activations,
    const std::map<std::string, std::vector<std::vector<double>>>& gradients) {

    HealthReport report;
    report.overall_healthy = true;

    // 检查权重
    report.checks["weights"] = check_weights(weights);
    if (!report.checks["weights"]) {
        report.overall_healthy = false;
        report.errors.push_back("Weight issues detected");
    }

    // 检查激活
    report.checks["activations"] = check_activations(activations);
    if (!report.checks["activations"]) {
        report.overall_healthy = false;
        report.errors.push_back("Activation issues detected");
    }

    // 检查梯度
    report.checks["gradients"] = check_gradients(gradients);
    if (!report.checks["gradients"]) {
        report.overall_healthy = false;
        report.errors.push_back("Gradient issues detected");
    }

    // 生成建议
    if (!report.overall_healthy) {
        report.suggestions.push_back("Review layer configurations");
        report.suggestions.push_back("Check learning rate and optimization settings");
        report.suggestions.push_back("Consider using batch normalization");
    }

    return report;
}

bool ModelHealthChecker::check_weights(const std::map<std::string, std::vector<double>>& weights) {
    for (const auto& [layer_name, w] : weights) {
        // 检查NaN
        bool has_nan = std::any_of(w.begin(), w.end(), [](double x) { return std::isnan(x); });
        if (has_nan) return false;

        // 检查Inf
        bool has_inf = std::any_of(w.begin(), w.end(), [](double x) { return std::isinf(x); });
        if (has_inf) return false;

        // 检查异常大的权重
        bool has_large = std::any_of(w.begin(), w.end(), [](double x) { return std::abs(x) > 100.0; });
        if (has_large) return false;
    }

    return true;
}

bool ModelHealthChecker::check_activations(
    const std::map<std::string, std::vector<std::vector<double>>>& activations) {

    for (const auto& [layer_name, acts] : activations) {
        for (const auto& row : acts) {
            // 检查NaN
            bool has_nan = std::any_of(row.begin(), row.end(), [](double x) { return std::isnan(x); });
            if (has_nan) return false;

            // 检查Inf
            bool has_inf = std::any_of(row.begin(), row.end(), [](double x) { return std::isinf(x); });
            if (has_inf) return false;
        }
    }

    return true;
}

bool ModelHealthChecker::check_gradients(
    const std::map<std::string, std::vector<std::vector<double>>>& gradients) {

    for (const auto& [layer_name, grads] : gradients) {
        for (const auto& row : grads) {
            // 检查NaN
            bool has_nan = std::any_of(row.begin(), row.end(), [](double x) { return std::isnan(x); });
            if (has_nan) return false;

            // 检查Inf
            bool has_inf = std::any_of(row.begin(), row.end(), [](double x) { return std::isinf(x); });
            if (has_inf) return false;

            // 检查梯度范数
            double norm = 0.0;
            for (double g : row) {
                norm += g * g;
            }
            norm = std::sqrt(norm);

            if (norm > 1e3) return false;  // 梯度爆炸
            if (norm < 1e-7) return false;  // 梯度消失
        }
    }

    return true;
}

std::string ModelHealthChecker::generate_diagnostic_report(const HealthReport& report) {
    std::ostringstream oss;

    oss << "Model Health Diagnostic Report\n";
    oss << "==============================\n\n";

    oss << "Overall Status: " << (report.overall_healthy ? "HEALTHY" : "ISSUES DETECTED") << "\n\n";

    if (!report.errors.empty()) {
        oss << "Errors:\n";
        for (const auto& error : report.errors) {
            oss << "  - " << error << "\n";
        }
        oss << "\n";
    }

    if (!report.warnings.empty()) {
        oss << "Warnings:\n";
        for (const auto& warning : report.warnings) {
            oss << "  - " << warning << "\n";
        }
        oss << "\n";
    }

    if (!report.suggestions.empty()) {
        oss << "Suggestions:\n";
        for (const auto& suggestion : report.suggestions) {
            oss << "  - " << suggestion << "\n";
        }
        oss << "\n";
    }

    oss << "Check Results:\n";
    for (const auto& [check_name, passed] : report.checks) {
        oss << "  " << check_name << ": " << (passed ? "PASSED" : "FAILED") << "\n";
    }

    return oss.str();
}

} // namespace interpretability
} // namespace hala







