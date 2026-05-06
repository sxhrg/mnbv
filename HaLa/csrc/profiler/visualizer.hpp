#pragma once

#include "profiler_types.hpp"
#include "cpu_profiler.hpp"
#include "gpu_profiler.hpp"
#include "memory_profiler.hpp"
#include <string>
#include <vector>
#include <memory>

namespace hala {
namespace profiler {

// 火焰图节点
struct FlameGraphNode {
    std::string name;
    std::string file;
    int line;
    uint64_t value;
    double percentage;
    std::vector<std::shared_ptr<FlameGraphNode>> children;
};

// 时间线事件
struct TimelineEvent {
    std::string name;
    std::string category;
    std::chrono::time_point<std::chrono::high_resolution_clock> start;
    std::chrono::nanoseconds duration;
    std::thread::id thread_id;
    std::map<std::string, std::string> metadata;
};

class Visualizer {
public:
    Visualizer();
    ~Visualizer();

    // 生成火焰图
    std::string generate_flame_graph(const PerformanceReport& report,
                                     const std::string& format = "svg") const;

    // 生成火焰图（从调用树）
    std::string generate_flame_graph_from_call_tree(
        const std::shared_ptr<CallInfo>& root,
        const std::string& format = "svg") const;

    // 生成时间线视图
    std::string generate_timeline(const std::vector<TimelineEvent>& events,
                                  const std::string& format = "html") const;

    // 生成热点报告
    std::string generate_hotspot_report(const std::vector<Hotspot>& hotspots,
                                       const std::string& format = "html") const;

    // 生成调用树
    std::string generate_call_tree(const std::shared_ptr<CallInfo>& root,
                                   const std::string& format = "text") const;

    // 生成性能报告
    std::string generate_performance_report(const PerformanceReport& report,
                                           const std::string& format = "html") const;

    // 生成内存报告
    std::string generate_memory_report(const MemoryStats& stats,
                                       const std::vector<MemoryAllocation>& allocations,
                                       const std::string& format = "html") const;

    // 生成GPU报告
    std::string generate_gpu_report(const std::vector<GPUMetrics>& metrics,
                                   const std::string& format = "html") const;

    // 导出为JSON
    std::string export_to_json(const PerformanceReport& report) const;

    // 导出为Chrome Trace格式
    std::string export_to_chrome_trace(const std::vector<TimelineEvent>& events) const;

    // 保存到文件
    bool save_to_file(const std::string& content,
                     const std::string& filename) const;

private:
    // 构建火焰图节点
    std::shared_ptr<FlameGraphNode> build_flame_graph_node(
        const std::shared_ptr<CallInfo>& call_info) const;

    // 生成SVG火焰图
    std::string generate_svg_flame_graph(
        const std::shared_ptr<FlameGraphNode>& root) const;

    // 生成HTML时间线
    std::string generate_html_timeline(
        const std::vector<TimelineEvent>& events) const;

    // 生成HTML热点报告
    std::string generate_html_hotspot_report(
        const std::vector<Hotspot>& hotspots) const;

    // 生成文本调用树
    std::string generate_text_call_tree(
        const std::shared_ptr<CallInfo>& root,
        int indent = 0) const;

    // 生成HTML性能报告
    std::string generate_html_performance_report(
        const PerformanceReport& report) const;

    // 生成HTML内存报告
    std::string generate_html_memory_report(
        const MemoryStats& stats,
        const std::vector<MemoryAllocation>& allocations) const;

    // 生成HTML GPU报告
    std::string generate_html_gpu_report(
        const std::vector<GPUMetrics>& metrics) const;

    // 辅助函数：格式化时间
    std::string format_duration(std::chrono::nanoseconds duration) const;

    // 辅助函数：格式化大小
    std::string format_size(size_t size) const;

    // 辅助函数：格式化百分比
    std::string format_percentage(double percentage) const;

    // 辅助函数：生成颜色
    std::string generate_color(const std::string& name) const;
};

} // namespace profiler
} // namespace hala
