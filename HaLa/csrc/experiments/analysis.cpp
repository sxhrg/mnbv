#include "analysis.h"
#include <algorithm>
#include <numeric>
#include <cmath>
#include <fstream>
#include <sstream>

namespace hala {
namespace experiments {

// ExperimentAnalyzer 实现
Statistics ExperimentAnalyzer::compute_statistics(const std::vector<double>& values) {
    Statistics stats;

    if (values.empty()) {
        return stats;
    }

    stats.mean = compute_mean(values);
    stats.std = compute_std(values, stats.mean);
    stats.min = *std::min_element(values.begin(), values.end());
    stats.max = *std::max_element(values.begin(), values.end());
    stats.median = compute_median(values);

    stats.percentiles = {
        compute_percentile(values, 0.25),
        compute_percentile(values, 0.50),
        compute_percentile(values, 0.75),
        compute_percentile(values, 0.90),
        compute_percentile(values, 0.95)
    };

    return stats;
}

Statistics ExperimentAnalyzer::analyze_metric(const std::string& experiment_id,
                                             const std::string& metric_name) {
    // 从实验中提取指标值
    std::vector<double> values;
    // TODO: 实际实现需要从存储后端获取数据
    return compute_statistics(values);
}

LearningCurve ExperimentAnalyzer::extract_learning_curve(
    const std::string& experiment_id,
    const std::string& train_metric,
    const std::string& val_metric) {

    LearningCurve curve;
    curve.metric_name = train_metric;

    // TODO: 从存储后端提取数据
    return curve;
}

bool ExperimentAnalyzer::detect_overfitting(const LearningCurve& curve, double threshold) {
    if (curve.train_values.empty() || curve.val_values.empty()) {
        return false;
    }

    size_t n = std::min(curve.train_values.size(), curve.val_values.size());
    if (n < 10) {
        return false;
    }

    // 检查最后几个点的差异
    size_t window = std::min(size_t(10), n / 4);
    double train_avg = 0.0, val_avg = 0.0;

    for (size_t i = n - window; i < n; ++i) {
        train_avg += curve.train_values[i];
        val_avg += curve.val_values[i];
    }

    train_avg /= window;
    val_avg /= window;

    return std::abs(train_avg - val_avg) / std::max(std::abs(train_avg), 1e-10) > threshold;
}

double ExperimentAnalyzer::estimate_convergence_step(const LearningCurve& curve,
                                                     double tolerance) {
    if (curve.train_values.size() < 10) {
        return -1.0;
    }

    size_t n = curve.train_values.size();
    size_t window = std::min(size_t(5), n / 10);

    for (size_t i = window; i < n - window; ++i) {
        double before = 0.0, after = 0.0;

        for (size_t j = 0; j < window; ++j) {
            before += curve.train_values[i - j - 1];
            after += curve.train_values[i + j];
        }

        before /= window;
        after /= window;

        if (std::abs(after - before) / std::max(std::abs(before), 1e-10) < tolerance) {
            return curve.steps[i];
        }
    }

    return -1.0;
}

std::vector<ParameterImportance> ExperimentAnalyzer::analyze_parameter_importance(
    const std::vector<std::string>& experiment_ids,
    const std::string& target_metric) {

    std::vector<ParameterImportance> importance_list;

    // TODO: 实现参数重要性分析
    // 1. 收集所有实验的参数和目标指标
    // 2. 计算每个参数与目标指标的相关性
    // 3. 使用方差分析或随机森林评估重要性

    return importance_list;
}

std::map<std::string, double> ExperimentAnalyzer::compute_parameter_correlations(
    const std::vector<std::string>& experiment_ids,
    const std::string& target_metric) {

    std::map<std::string, double> correlations;

    // TODO: 计算参数相关性

    return correlations;
}

ComparisonResult ExperimentAnalyzer::compare_experiments(
    const std::vector<std::string>& experiment_ids,
    const std::vector<std::string>& metrics) {

    ComparisonResult result;
    result.experiment_ids = experiment_ids;

    // TODO: 实现实验对比逻辑

    return result;
}

std::string ExperimentAnalyzer::find_best_experiment(
    const std::vector<std::string>& experiment_ids,
    const std::string& metric,
    bool maximize) {

    if (experiment_ids.empty()) {
        return "";
    }

    std::string best_id = experiment_ids[0];
    double best_value = maximize ? -std::numeric_limits<double>::infinity()
                                 : std::numeric_limits<double>::infinity();

    // TODO: 从每个实验中获取指标的最终值并比较

    return best_id;
}

double ExperimentAnalyzer::t_test(const std::vector<double>& group1,
                                  const std::vector<double>& group2) {
    if (group1.empty() || group2.empty()) {
        return 1.0;
    }

    double mean1 = compute_mean(group1);
    double mean2 = compute_mean(group2);
    double std1 = compute_std(group1, mean1);
    double std2 = compute_std(group2, mean2);

    size_t n1 = group1.size();
    size_t n2 = group2.size();

    double pooled_std = std::sqrt((std1 * std1 / n1) + (std2 * std2 / n2));
    double t_stat = (mean1 - mean2) / pooled_std;

    // 简化的p值计算（实际应使用t分布）
    return 2.0 * (1.0 - std::erf(std::abs(t_stat) / std::sqrt(2.0)));
}

double ExperimentAnalyzer::anova(const std::vector<std::vector<double>>& groups) {
    if (groups.size() < 2) {
        return 1.0;
    }

    // 计算总体均值
    double grand_mean = 0.0;
    size_t total_n = 0;

    for (const auto& group : groups) {
        grand_mean += std::accumulate(group.begin(), group.end(), 0.0);
        total_n += group.size();
    }
    grand_mean /= total_n;

    // 计算组间和组内平方和
    double ss_between = 0.0;
    double ss_within = 0.0;

    for (const auto& group : groups) {
        double group_mean = compute_mean(group);
        ss_between += group.size() * std::pow(group_mean - grand_mean, 2);

        for (double value : group) {
            ss_within += std::pow(value - group_mean, 2);
        }
    }

    size_t df_between = groups.size() - 1;
    size_t df_within = total_n - groups.size();

    double ms_between = ss_between / df_between;
    double ms_within = ss_within / df_within;

    double f_stat = ms_between / ms_within;

    // 简化的p值计算
    return 1.0 / (1.0 + f_stat);
}

bool ExperimentAnalyzer::is_significantly_different(
    const std::string& exp1, const std::string& exp2,
    const std::string& metric, double alpha) {

    // TODO: 获取两个实验的指标值并进行t检验
    std::vector<double> values1, values2;
    double p_value = t_test(values1, values2);

    return p_value < alpha;
}

std::vector<double> ExperimentAnalyzer::compute_moving_average(
    const std::vector<double>& values, int window_size) {

    std::vector<double> result;
    if (values.size() < static_cast<size_t>(window_size)) {
        return result;
    }

    for (size_t i = 0; i <= values.size() - window_size; ++i) {
        double sum = 0.0;
        for (int j = 0; j < window_size; ++j) {
            sum += values[i + j];
        }
        result.push_back(sum / window_size);
    }

    return result;
}

double ExperimentAnalyzer::compute_trend_slope(const std::vector<double>& steps,
                                               const std::vector<double>& values) {
    if (steps.size() != values.size() || steps.empty()) {
        return 0.0;
    }

    size_t n = steps.size();
    double mean_x = compute_mean(steps);
    double mean_y = compute_mean(values);

    double numerator = 0.0;
    double denominator = 0.0;

    for (size_t i = 0; i < n; ++i) {
        numerator += (steps[i] - mean_x) * (values[i] - mean_y);
        denominator += std::pow(steps[i] - mean_x, 2);
    }

    return denominator > 0 ? numerator / denominator : 0.0;
}

bool ExperimentAnalyzer::is_improving(const std::vector<double>& values, bool maximize) {
    if (values.size() < 2) {
        return false;
    }

    std::vector<double> steps(values.size());
    std::iota(steps.begin(), steps.end(), 0.0);

    double slope = compute_trend_slope(steps, values);

    return maximize ? slope > 0 : slope < 0;
}

std::vector<int> ExperimentAnalyzer::detect_outliers(const std::vector<double>& values,
                                                     double threshold) {
    std::vector<int> outliers;

    if (values.empty()) {
        return outliers;
    }

    double mean = compute_mean(values);
    double std = compute_std(values, mean);

    for (size_t i = 0; i < values.size(); ++i) {
        double z_score = std::abs(values[i] - mean) / std;
        if (z_score > threshold) {
            outliers.push_back(static_cast<int>(i));
        }
    }

    return outliers;
}

std::vector<int> ExperimentAnalyzer::detect_anomalies(const std::string& experiment_id,
                                                      const std::string& metric_name) {
    // TODO: 从实验中获取指标值
    std::vector<double> values;
    return detect_outliers(values);
}

// 辅助函数实现
double ExperimentAnalyzer::compute_mean(const std::vector<double>& values) {
    if (values.empty()) return 0.0;
    return std::accumulate(values.begin(), values.end(), 0.0) / values.size();
}

double ExperimentAnalyzer::compute_std(const std::vector<double>& values, double mean) {
    if (values.empty()) return 0.0;

    double variance = 0.0;
    for (double value : values) {
        variance += std::pow(value - mean, 2);
    }
    return std::sqrt(variance / values.size());
}

double ExperimentAnalyzer::compute_median(std::vector<double> values) {
    if (values.empty()) return 0.0;

    std::sort(values.begin(), values.end());
    size_t n = values.size();

    if (n % 2 == 0) {
        return (values[n / 2 - 1] + values[n / 2]) / 2.0;
    } else {
        return values[n / 2];
    }
}

double ExperimentAnalyzer::compute_percentile(std::vector<double> values, double percentile) {
    if (values.empty()) return 0.0;

    std::sort(values.begin(), values.end());
    size_t index = static_cast<size_t>(percentile * (values.size() - 1));
    return values[index];
}

double ExperimentAnalyzer::compute_correlation(const std::vector<double>& x,
                                               const std::vector<double>& y) {
    if (x.size() != y.size() || x.empty()) {
        return 0.0;
    }

    double mean_x = compute_mean(x);
    double mean_y = compute_mean(y);

    double numerator = 0.0;
    double sum_x_sq = 0.0;
    double sum_y_sq = 0.0;

    for (size_t i = 0; i < x.size(); ++i) {
        double dx = x[i] - mean_x;
        double dy = y[i] - mean_y;
        numerator += dx * dy;
        sum_x_sq += dx * dx;
        sum_y_sq += dy * dy;
    }

    double denominator = std::sqrt(sum_x_sq * sum_y_sq);
    return denominator > 0 ? numerator / denominator : 0.0;
}

// VisualizationGenerator 实现
std::string VisualizationGenerator::generate_learning_curve_plot(
    const LearningCurve& curve, const std::string& output_path) {

    std::ofstream file(output_path);
    if (!file.is_open()) {
        return "";
    }

    // 生成简单的CSV格式数据
    file << "step,train,validation\n";
    for (size_t i = 0; i < curve.steps.size(); ++i) {
        file << curve.steps[i] << ",";
        if (i < curve.train_values.size()) {
            file << curve.train_values[i];
        }
        file << ",";
        if (i < curve.val_values.size()) {
            file << curve.val_values[i];
        }
        file << "\n";
    }

    return output_path;
}

std::string VisualizationGenerator::generate_comparison_plot(
    const ComparisonResult& comparison,
    const std::string& metric,
    const std::string& output_path) {

    std::ofstream file(output_path);
    if (!file.is_open()) {
        return "";
    }

    file << "experiment," << metric << "\n";
    auto it = comparison.metric_values.find(metric);
    if (it != comparison.metric_values.end()) {
        for (size_t i = 0; i < comparison.experiment_ids.size(); ++i) {
            file << comparison.experiment_ids[i] << ",";
            if (i < it->second.size()) {
                file << it->second[i];
            }
            file << "\n";
        }
    }

    return output_path;
}

std::string VisualizationGenerator::generate_parameter_importance_plot(
    const std::vector<ParameterImportance>& importance,
    const std::string& output_path) {

    std::ofstream file(output_path);
    if (!file.is_open()) {
        return "";
    }

    file << "parameter,importance,correlation\n";
    for (const auto& param : importance) {
        file << param.parameter_name << ","
             << param.importance_score << ","
             << param.correlation << "\n";
    }

    return output_path;
}

std::string VisualizationGenerator::generate_html_report(
    const std::vector<std::string>& experiment_ids,
    const std::string& output_path) {

    std::ofstream file(output_path);
    if (!file.is_open()) {
        return "";
    }

    file << generate_html_template();
    file << "<h1>Experiment Report</h1>\n";
    file << "<h2>Experiments</h2>\n<ul>\n";

    for (const auto& id : experiment_ids) {
        file << "<li>" << id << "</li>\n";
    }

    file << "</ul>\n</body>\n</html>";

    return output_path;
}

std::string VisualizationGenerator::generate_comparison_report(
    const ComparisonResult& comparison,
    const std::string& output_path) {

    std::ofstream file(output_path);
    if (!file.is_open()) {
        return "";
    }

    file << generate_html_template();
    file << "<h1>Experiment Comparison</h1>\n";
    file << "<table border='1'>\n<tr><th>Experiment</th>";

    for (const auto& [metric, _] : comparison.metric_values) {
        file << "<th>" << metric << "</th>";
    }
    file << "</tr>\n";

    for (size_t i = 0; i < comparison.experiment_ids.size(); ++i) {
        file << "<tr><td>" << comparison.experiment_ids[i] << "</td>";
        for (const auto& [metric, values] : comparison.metric_values) {
            if (i < values.size()) {
                file << "<td>" << values[i] << "</td>";
            } else {
                file << "<td>-</td>";
            }
        }
        file << "</tr>\n";
    }

    file << "</table>\n</body>\n</html>";

    return output_path;
}

void VisualizationGenerator::export_to_csv(const std::string& experiment_id,
                                          const std::string& output_path) {
    // TODO: 导出完整实验数据到CSV
}

void VisualizationGenerator::export_metrics_to_csv(
    const std::string& experiment_id,
    const std::vector<std::string>& metrics,
    const std::string& output_path) {

    std::ofstream file(output_path);
    if (!file.is_open()) {
        return;
    }

    file << "step";
    for (const auto& metric : metrics) {
        file << "," << metric;
    }
    file << "\n";

    // TODO: 从实验中提取指标数据并写入
}

std::string VisualizationGenerator::generate_plot_data(
    const std::vector<double>& x,
    const std::vector<double>& y,
    const std::string& label) {

    std::stringstream ss;
    ss << "\"" << label << "\": [";
    for (size_t i = 0; i < x.size() && i < y.size(); ++i) {
        if (i > 0) ss << ",";
        ss << "{\"x\":" << x[i] << ",\"y\":" << y[i] << "}";
    }
    ss << "]";
    return ss.str();
}

std::string VisualizationGenerator::generate_html_template() {
    return R"(<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <title>Experiment Report</title>
    <style>
        body { font-family: Arial, sans-serif; margin: 20px; }
        table { border-collapse: collapse; width: 100%; margin: 20px 0; }
        th, td { padding: 8px; text-align: left; }
        th { background-color: #4CAF50; color: white; }
        tr:nth-child(even) { background-color: #f2f2f2; }
    </style>
</head>
<body>
)";
}

// ReportGenerator 实现
std::string ReportGenerator::generate_experiment_report(const std::string& experiment_id) {
    std::stringstream report;

    if (format_ == "markdown") {
        report << "# Experiment Report: " << experiment_id << "\n\n";
        report << "## Overview\n\n";
        report << "Experiment ID: " << experiment_id << "\n\n";
        report << "## Parameters\n\n";
        report << "## Metrics\n\n";
        report << "## Results\n\n";
    } else if (format_ == "html") {
        report << "<h1>Experiment Report: " << experiment_id << "</h1>\n";
        report << "<h2>Overview</h2>\n";
        report << "<p>Experiment ID: " << experiment_id << "</p>\n";
    }

    return report.str();
}

std::string ReportGenerator::generate_summary_report(
    const std::vector<std::string>& experiment_ids) {

    std::stringstream report;

    if (format_ == "markdown") {
        report << "# Experiments Summary\n\n";
        report << "Total experiments: " << experiment_ids.size() << "\n\n";
        report << "## Experiments\n\n";
        for (const auto& id : experiment_ids) {
            report << "- " << id << "\n";
        }
    }

    return report.str();
}

std::string ReportGenerator::generate_comparison_report(
    const std::vector<std::string>& experiment_ids,
    const std::string& target_metric) {

    std::stringstream report;

    if (format_ == "markdown") {
        report << "# Experiment Comparison\n\n";
        report << "Comparing " << experiment_ids.size() << " experiments\n\n";
        report << "Target metric: " << target_metric << "\n\n";
        report << "## Results\n\n";
    }

    return report.str();
}

void ReportGenerator::set_format(const std::string& format) {
    format_ = format;
}

void ReportGenerator::set_template(const std::string& template_path) {
    template_path_ = template_path;
}

void ReportGenerator::add_section(const std::string& title, const std::string& content) {
    sections_.push_back({title, content});
}

void ReportGenerator::add_plot(const std::string& title, const std::string& plot_path) {
    std::string content = "![" + title + "](" + plot_path + ")";
    sections_.push_back({title, content});
}

void ReportGenerator::add_table(const std::string& title,
                               const std::vector<std::vector<std::string>>& data) {
    std::string content = format_table(data);
    sections_.push_back({title, content});
}

std::string ReportGenerator::format_markdown(const std::string& content) {
    return content;
}

std::string ReportGenerator::format_html(const std::string& content) {
    return "<p>" + content + "</p>";
}

std::string ReportGenerator::format_table(const std::vector<std::vector<std::string>>& data) {
    std::stringstream ss;

    if (data.empty()) {
        return "";
    }

    if (format_ == "markdown") {
        // 表头
        ss << "|";
        for (const auto& cell : data[0]) {
            ss << " " << cell << " |";
        }
        ss << "\n|";
        for (size_t i = 0; i < data[0].size(); ++i) {
            ss << " --- |";
        }
        ss << "\n";

        // 数据行
        for (size_t i = 1; i < data.size(); ++i) {
            ss << "|";
            for (const auto& cell : data[i]) {
                ss << " " << cell << " |";
            }
            ss << "\n";
        }
    }

    return ss.str();
}

} // namespace experiments
} // namespace hala
