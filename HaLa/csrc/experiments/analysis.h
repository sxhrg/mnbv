#ifndef HALA_EXPERIMENTS_ANALYSIS_H
#define HALA_EXPERIMENTS_ANALYSIS_H

#include "experiment.h"
#include <vector>
#include <map>
#include <functional>

namespace hala {
namespace experiments {

// 统计信息
struct Statistics {
    double mean;
    double std;
    double min;
    double max;
    double median;
    std::vector<double> percentiles;
};

// 学习曲线数据
struct LearningCurve {
    std::vector<double> steps;
    std::vector<double> train_values;
    std::vector<double> val_values;
    std::string metric_name;
};

// 参数重要性
struct ParameterImportance {
    std::string parameter_name;
    double importance_score;
    double correlation;
    std::vector<std::pair<std::any, double>> value_impact;
};

// 实验对比结果
struct ComparisonResult {
    std::vector<std::string> experiment_ids;
    std::map<std::string, std::vector<double>> metric_values;
    std::map<std::string, Statistics> metric_stats;
    std::map<std::string, std::vector<std::any>> parameter_values;
};

// 实验分析器
class ExperimentAnalyzer {
public:
    ExperimentAnalyzer() = default;

    // 统计分析
    Statistics compute_statistics(const std::vector<double>& values);
    Statistics analyze_metric(const std::string& experiment_id,
                             const std::string& metric_name);

    // 学习曲线分析
    LearningCurve extract_learning_curve(const std::string& experiment_id,
                                         const std::string& train_metric,
                                         const std::string& val_metric = "");
    bool detect_overfitting(const LearningCurve& curve, double threshold = 0.1);
    double estimate_convergence_step(const LearningCurve& curve, double tolerance = 0.01);

    // 参数分析
    std::vector<ParameterImportance> analyze_parameter_importance(
        const std::vector<std::string>& experiment_ids,
        const std::string& target_metric);

    std::map<std::string, double> compute_parameter_correlations(
        const std::vector<std::string>& experiment_ids,
        const std::string& target_metric);

    // 实验对比
    ComparisonResult compare_experiments(const std::vector<std::string>& experiment_ids,
                                        const std::vector<std::string>& metrics = {});

    std::string find_best_experiment(const std::vector<std::string>& experiment_ids,
                                    const std::string& metric,
                                    bool maximize = true);

    // 统计显著性测试
    double t_test(const std::vector<double>& group1, const std::vector<double>& group2);
    double anova(const std::vector<std::vector<double>>& groups);
    bool is_significantly_different(const std::string& exp1, const std::string& exp2,
                                   const std::string& metric, double alpha = 0.05);

    // 趋势分析
    std::vector<double> compute_moving_average(const std::vector<double>& values,
                                               int window_size);
    double compute_trend_slope(const std::vector<double>& steps,
                              const std::vector<double>& values);
    bool is_improving(const std::vector<double>& values, bool maximize = true);

    // 异常检测
    std::vector<int> detect_outliers(const std::vector<double>& values,
                                    double threshold = 3.0);
    std::vector<int> detect_anomalies(const std::string& experiment_id,
                                     const std::string& metric_name);

private:
    double compute_mean(const std::vector<double>& values);
    double compute_std(const std::vector<double>& values, double mean);
    double compute_median(std::vector<double> values);
    double compute_percentile(std::vector<double> values, double percentile);
    double compute_correlation(const std::vector<double>& x, const std::vector<double>& y);
};

// 可视化生成器
class VisualizationGenerator {
public:
    VisualizationGenerator() = default;

    // 生成图表数据
    std::string generate_learning_curve_plot(const LearningCurve& curve,
                                            const std::string& output_path);

    std::string generate_comparison_plot(const ComparisonResult& comparison,
                                        const std::string& metric,
                                        const std::string& output_path);

    std::string generate_parameter_importance_plot(
        const std::vector<ParameterImportance>& importance,
        const std::string& output_path);

    // 生成HTML报告
    std::string generate_html_report(const std::vector<std::string>& experiment_ids,
                                    const std::string& output_path);

    std::string generate_comparison_report(const ComparisonResult& comparison,
                                          const std::string& output_path);

    // 导出数据
    void export_to_csv(const std::string& experiment_id,
                      const std::string& output_path);
    void export_metrics_to_csv(const std::string& experiment_id,
                              const std::vector<std::string>& metrics,
                              const std::string& output_path);

private:
    std::string generate_plot_data(const std::vector<double>& x,
                                  const std::vector<double>& y,
                                  const std::string& label);
    std::string generate_html_template();
};

// 报告生成器
class ReportGenerator {
public:
    ReportGenerator() = default;

    // 生成实验报告
    std::string generate_experiment_report(const std::string& experiment_id);
    std::string generate_summary_report(const std::vector<std::string>& experiment_ids);
    std::string generate_comparison_report(const std::vector<std::string>& experiment_ids,
                                          const std::string& target_metric);

    // 设置报告格式
    void set_format(const std::string& format); // "markdown", "html", "pdf"
    void set_template(const std::string& template_path);

    // 添加自定义部分
    void add_section(const std::string& title, const std::string& content);
    void add_plot(const std::string& title, const std::string& plot_path);
    void add_table(const std::string& title,
                  const std::vector<std::vector<std::string>>& data);

private:
    std::string format_;
    std::string template_path_;
    std::vector<std::pair<std::string, std::string>> sections_;

    std::string format_markdown(const std::string& content);
    std::string format_html(const std::string& content);
    std::string format_table(const std::vector<std::vector<std::string>>& data);
};

} // namespace experiments
} // namespace hala

#endif // HALA_EXPERIMENTS_ANALYSIS_H
