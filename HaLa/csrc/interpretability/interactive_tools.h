#ifndef HALA_INTERPRETABILITY_INTERACTIVE_TOOLS_H
#define HALA_INTERPRETABILITY_INTERACTIVE_TOOLS_H

#include <vector>
#include <string>
#include <map>
#include <functional>
#include <memory>

namespace hala {
namespace interpretability {

// Web界面服务器
class WebInterface {
public:
    WebInterface(int port = 8080);

    // 启动服务器
    bool start();

    // 停止服务器
    void stop();

    // 注册可视化端点
    void register_visualization(
        const std::string& name,
        std::function<std::string()> data_provider
    );

    // 注册交互式控制
    void register_control(
        const std::string& name,
        std::function<void(const std::map<std::string, std::string>&)> handler
    );

    // 设置静态文件目录
    void set_static_dir(const std::string& dir);

    // 生成HTML页面
    std::string generate_dashboard_html();

    bool is_running() const { return running_; }

private:
    int port_;
    bool running_;
    std::string static_dir_;
    std::map<std::string, std::function<std::string()>> visualizations_;
    std::map<std::string, std::function<void(const std::map<std::string, std::string>&)>> controls_;
};

// 实时可视化器
class RealtimeVisualizer {
public:
    RealtimeVisualizer();

    // 开始实时监控
    void start_monitoring(int update_interval_ms = 100);

    // 停止监控
    void stop_monitoring();

    // 添加数据流
    void add_stream(
        const std::string& name,
        std::function<std::vector<double>()> data_source
    );

    // 移除数据流
    void remove_stream(const std::string& name);

    // 获取最新数据
    std::map<std::string, std::vector<double>> get_latest_data();

    // 导出为JSON
    std::string export_json();

    // 设置缓冲区大小
    void set_buffer_size(size_t size) { buffer_size_ = size; }

private:
    bool monitoring_;
    size_t buffer_size_;
    std::map<std::string, std::function<std::vector<double>()>> data_sources_;
    std::map<std::string, std::vector<std::vector<double>>> data_buffers_;

    void update_loop();
};

// 交互式探索器
class InteractiveExplorer {
public:
    InteractiveExplorer();

    // 设置模型
    void set_model(std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model);

    // 探索特征空间
    struct ExplorationResult {
        std::vector<std::vector<double>> samples;
        std::vector<double> predictions;
        std::vector<std::string> insights;
    };

    ExplorationResult explore_feature_space(
        const std::vector<double>& center,
        double radius,
        int num_samples = 100
    );

    // 交互式特征调整
    std::vector<double> adjust_features(
        const std::vector<double>& x,
        const std::map<int, double>& feature_adjustments
    );

    // 预测并解释
    struct PredictionExplanation {
        double prediction;
        std::vector<double> feature_contributions;
        std::string explanation_text;
    };

    PredictionExplanation predict_and_explain(const std::vector<double>& x);

    // 比较样本
    struct SampleComparison {
        std::vector<double> sample1;
        std::vector<double> sample2;
        double prediction1;
        double prediction2;
        std::vector<double> feature_differences;
        std::string comparison_summary;
    };

    SampleComparison compare_samples(
        const std::vector<double>& x1,
        const std::vector<double>& x2
    );

private:
    std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_;
};

// 报告生成器
class ReportGenerator {
public:
    ReportGenerator();

    // 生成HTML报告
    std::string generate_html_report(
        const std::string& title,
        const std::map<std::string, std::string>& sections
    );

    // 生成PDF报告
    bool generate_pdf_report(
        const std::string& title,
        const std::map<std::string, std::string>& sections,
        const std::string& output_path
    );

    // 生成Markdown报告
    std::string generate_markdown_report(
        const std::string& title,
        const std::map<std::string, std::string>& sections
    );

    // 添加图表
    void add_chart(
        const std::string& name,
        const std::string& chart_type,
        const std::vector<std::vector<double>>& data
    );

    // 添加表格
    void add_table(
        const std::string& name,
        const std::vector<std::string>& headers,
        const std::vector<std::vector<std::string>>& rows
    );

    // 导出报告
    bool export_report(const std::string& format, const std::string& output_path);

private:
    std::map<std::string, std::string> charts_;
    std::map<std::string, std::string> tables_;

    std::string generate_chart_html(const std::string& chart_type, const std::vector<std::vector<double>>& data);
    std::string generate_table_html(const std::vector<std::string>& headers, const std::vector<std::vector<std::string>>& rows);
};

// 交互式调试器
class InteractiveDebugger {
public:
    InteractiveDebugger();

    // 设置断点
    void set_breakpoint(const std::string& layer_name);

    // 移除断点
    void remove_breakpoint(const std::string& layer_name);

    // 单步执行
    void step();

    // 继续执行
    void continue_execution();

    // 检查变量
    std::map<std::string, std::string> inspect_variables();

    // 检查层输出
    std::vector<std::vector<double>> inspect_layer_output(const std::string& layer_name);

    // 修改激活值
    void modify_activation(
        const std::string& layer_name,
        const std::vector<std::vector<double>>& new_activations
    );

    // 获取调用栈
    std::vector<std::string> get_call_stack();

private:
    std::vector<std::string> breakpoints_;
    std::map<std::string, std::vector<std::vector<double>>> layer_outputs_;
    bool paused_;
};

// 可视化配置
struct VisualizationConfig {
    std::string color_scheme;
    int width;
    int height;
    bool show_legend;
    bool show_grid;
    std::string font_family;
    int font_size;
};

// 通用可视化工具
class VisualizationTools {
public:
    static std::string create_line_plot(
        const std::vector<double>& x,
        const std::vector<double>& y,
        const std::string& title,
        const VisualizationConfig& config = VisualizationConfig{}
    );

    static std::string create_scatter_plot(
        const std::vector<double>& x,
        const std::vector<double>& y,
        const std::string& title,
        const VisualizationConfig& config = VisualizationConfig{}
    );

    static std::string create_heatmap(
        const std::vector<std::vector<double>>& data,
        const std::string& title,
        const VisualizationConfig& config = VisualizationConfig{}
    );

    static std::string create_bar_chart(
        const std::vector<std::string>& labels,
        const std::vector<double>& values,
        const std::string& title,
        const VisualizationConfig& config = VisualizationConfig{}
    );

    static std::string create_histogram(
        const std::vector<double>& data,
        int num_bins,
        const std::string& title,
        const VisualizationConfig& config = VisualizationConfig{}
    );
};

} // namespace interpretability
} // namespace hala

#endif // HALA_INTERPRETABILITY_INTERACTIVE_TOOLS_H
