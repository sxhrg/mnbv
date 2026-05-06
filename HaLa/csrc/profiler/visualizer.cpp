#include "visualizer.hpp"
#include <sstream>
#include <iomanip>
#include <fstream>
#include <cmath>
#include <algorithm>

namespace hala {
namespace profiler {

Visualizer::Visualizer() {
}

Visualizer::~Visualizer() {
}

std::string Visualizer::generate_flame_graph(const PerformanceReport& report,
                                            const std::string& format) const {
    if (report.call_tree.empty()) {
        return "";
    }

    // 从调用树构建火焰图
    auto root = std::make_shared<CallInfo>(report.call_tree[0]);
    return generate_flame_graph_from_call_tree(root, format);
}

std::string Visualizer::generate_flame_graph_from_call_tree(
    const std::shared_ptr<CallInfo>& root,
    const std::string& format) const {

    auto flame_node = build_flame_graph_node(root);

    if (format == "svg") {
        return generate_svg_flame_graph(flame_node);
    }

    return "";
}

std::shared_ptr<FlameGraphNode> Visualizer::build_flame_graph_node(
    const std::shared_ptr<CallInfo>& call_info) const {

    auto node = std::make_shared<FlameGraphNode>();
    node->name = call_info->function_name;
    node->file = call_info->file_name;
    node->line = call_info->line_number;
    node->value = call_info->total_time.count();

    for (const auto& child : call_info->children) {
        node->children.push_back(build_flame_graph_node(child));
    }

    return node;
}

std::string Visualizer::generate_svg_flame_graph(
    const std::shared_ptr<FlameGraphNode>& root) const {

    std::ostringstream svg;

    const int width = 1200;
    const int height = 800;
    const int frame_height = 16;

    svg << "<?xml version=\"1.0\" standalone=\"no\"?>\n";
    svg << "<!DOCTYPE svg PUBLIC \"-//W3C//DTD SVG 1.1//EN\" "
        << "\"http://www.w3.org/Graphics/SVG/1.1/DTD/svg11.dtd\">\n";
    svg << "<svg version=\"1.1\" width=\"" << width << "\" height=\"" << height
        << "\" xmlns=\"http://www.w3.org/2000/svg\">\n";

    // 标题
    svg << "<text x=\"" << width/2 << "\" y=\"24\" text-anchor=\"middle\" "
        << "font-size=\"17\" font-family=\"Verdana\">Flame Graph</text>\n";

    // 递归绘制火焰图
    std::function<void(const std::shared_ptr<FlameGraphNode>&, int, int, int, uint64_t)> draw_frame;
    draw_frame = [&](const std::shared_ptr<FlameGraphNode>& node, int x, int y, int w, uint64_t total) {
        if (w < 1) return;

        std::string color = generate_color(node->name);
        std::string title = node->name + " (" + format_duration(std::chrono::nanoseconds(node->value)) + ")";

        svg << "<g>\n";
        svg << "<rect x=\"" << x << "\" y=\"" << y << "\" width=\"" << w
            << "\" height=\"" << frame_height << "\" fill=\"" << color
            << "\" stroke=\"white\"/>\n";
        svg << "<title>" << title << "</title>\n";

        if (w > 20) {
            svg << "<text x=\"" << (x + 3) << "\" y=\"" << (y + 12)
                << "\" font-size=\"12\" font-family=\"Verdana\" fill=\"black\">"
                << node->name << "</text>\n";
        }
        svg << "</g>\n";

        // 绘制子节点
        int child_x = x;
        for (const auto& child : node->children) {
            int child_w = static_cast<int>(w * child->value / static_cast<double>(node->value));
            draw_frame(child, child_x, y + frame_height, child_w, node->value);
            child_x += child_w;
        }
    };

    draw_frame(root, 0, 40, width, root->value);

    svg << "</svg>\n";

    return svg.str();
}

std::string Visualizer::generate_timeline(const std::vector<TimelineEvent>& events,
                                         const std::string& format) const {
    if (format == "html") {
        return generate_html_timeline(events);
    }

    return "";
}

std::string Visualizer::generate_html_timeline(
    const std::vector<TimelineEvent>& events) const {

    std::ostringstream html;

    html << "<!DOCTYPE html>\n<html>\n<head>\n";
    html << "<title>Performance Timeline</title>\n";
    html << "<style>\n";
    html << "body { font-family: Arial, sans-serif; margin: 20px; }\n";
    html << ".timeline { position: relative; height: 600px; border: 1px solid #ccc; }\n";
    html << ".event { position: absolute; height: 20px; background: #4CAF50; "
         << "border: 1px solid #333; cursor: pointer; }\n";
    html << ".event:hover { opacity: 0.8; }\n";
    html << "</style>\n";
    html << "</head>\n<body>\n";
    html << "<h1>Performance Timeline</h1>\n";

    if (!events.empty()) {
        auto min_time = events[0].start;
        auto max_time = events[0].start + events[0].duration;

        for (const auto& event : events) {
            if (event.start < min_time) min_time = event.start;
            auto end = event.start + event.duration;
            if (end > max_time) max_time = end;
        }

        auto total_duration = std::chrono::duration_cast<std::chrono::nanoseconds>(max_time - min_time);

        html << "<div class=\"timeline\">\n";

        int y = 10;
        for (const auto& event : events) {
            auto start_offset = std::chrono::duration_cast<std::chrono::nanoseconds>(event.start - min_time);
            double x_percent = 100.0 * start_offset.count() / total_duration.count();
            double width_percent = 100.0 * event.duration.count() / total_duration.count();

            html << "<div class=\"event\" style=\"left: " << x_percent << "%; "
                 << "width: " << width_percent << "%; top: " << y << "px;\" "
                 << "title=\"" << event.name << " - " << format_duration(event.duration) << "\">"
                 << event.name << "</div>\n";

            y += 25;
            if (y > 550) y = 10;
        }

        html << "</div>\n";
    }

    html << "</body>\n</html>\n";

    return html.str();
}

std::string Visualizer::generate_hotspot_report(const std::vector<Hotspot>& hotspots,
                                               const std::string& format) const {
    if (format == "html") {
        return generate_html_hotspot_report(hotspots);
    }

    return "";
}

std::string Visualizer::generate_html_hotspot_report(
    const std::vector<Hotspot>& hotspots) const {

    std::ostringstream html;

    html << "<!DOCTYPE html>\n<html>\n<head>\n";
    html << "<title>Hotspot Analysis</title>\n";
    html << "<style>\n";
    html << "body { font-family: Arial, sans-serif; margin: 20px; }\n";
    html << "table { border-collapse: collapse; width: 100%; }\n";
    html << "th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }\n";
    html << "th { background-color: #4CAF50; color: white; }\n";
    html << "tr:nth-child(even) { background-color: #f2f2f2; }\n";
    html << ".bar { background-color: #4CAF50; height: 20px; }\n";
    html << "</style>\n";
    html << "</head>\n<body>\n";
    html << "<h1>Hotspot Analysis</h1>\n";

    html << "<table>\n";
    html << "<tr><th>Rank</th><th>Function</th><th>File:Line</th>"
         << "<th>CPU %</th><th>Samples</th><th>Time</th></tr>\n";

    int rank = 1;
    for (const auto& hotspot : hotspots) {
        html << "<tr>\n";
        html << "<td>" << rank++ << "</td>\n";
        html << "<td>" << hotspot.function_name << "</td>\n";
        html << "<td>" << hotspot.file_name << ":" << hotspot.line_number << "</td>\n";
        html << "<td>\n";
        html << "<div style=\"display: flex; align-items: center;\">\n";
        html << "<div class=\"bar\" style=\"width: " << hotspot.cpu_percentage << "%; margin-right: 5px;\"></div>\n";
        html << format_percentage(hotspot.cpu_percentage) << "\n";
        html << "</div>\n";
        html << "</td>\n";
        html << "<td>" << hotspot.sample_count << "</td>\n";
        html << "<td>" << format_duration(hotspot.total_time) << "</td>\n";
        html << "</tr>\n";
    }

    html << "</table>\n";
    html << "</body>\n</html>\n";

    return html.str();
}

std::string Visualizer::generate_call_tree(const std::shared_ptr<CallInfo>& root,
                                          const std::string& format) const {
    if (format == "text") {
        return generate_text_call_tree(root);
    }

    return "";
}

std::string Visualizer::generate_text_call_tree(
    const std::shared_ptr<CallInfo>& root,
    int indent) const {

    std::ostringstream text;

    std::string prefix(indent * 2, ' ');
    text << prefix << root->function_name << " - "
         << format_duration(root->total_time) << " ("
         << root->call_count << " calls)\n";

    for (const auto& child : root->children) {
        text << generate_text_call_tree(child, indent + 1);
    }

    return text.str();
}

std::string Visualizer::generate_performance_report(const PerformanceReport& report,
                                                   const std::string& format) const {
    if (format == "html") {
        return generate_html_performance_report(report);
    }

    return "";
}

std::string Visualizer::generate_html_performance_report(
    const PerformanceReport& report) const {

    std::ostringstream html;

    html << "<!DOCTYPE html>\n<html>\n<head>\n";
    html << "<title>Performance Report</title>\n";
    html << "<style>\n";
    html << "body { font-family: Arial, sans-serif; margin: 20px; background: #f5f5f5; }\n";
    html << ".section { background: white; padding: 20px; margin: 20px 0; border-radius: 5px; }\n";
    html << "h1 { color: #333; }\n";
    html << "h2 { color: #666; border-bottom: 2px solid #4CAF50; padding-bottom: 10px; }\n";
    html << "table { border-collapse: collapse; width: 100%; margin: 10px 0; }\n";
    html << "th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }\n";
    html << "th { background-color: #4CAF50; color: white; }\n";
    html << ".metric { display: inline-block; margin: 10px 20px; }\n";
    html << ".metric-label { font-weight: bold; color: #666; }\n";
    html << ".metric-value { font-size: 24px; color: #4CAF50; }\n";
    html << "</style>\n";
    html << "</head>\n<body>\n";

    html << "<h1>Performance Analysis Report</h1>\n";

    // 概览
    html << "<div class=\"section\">\n";
    html << "<h2>Overview</h2>\n";
    html << "<div class=\"metric\">\n";
    html << "<div class=\"metric-label\">Total Duration</div>\n";
    html << "<div class=\"metric-value\">" << format_duration(report.total_duration) << "</div>\n";
    html << "</div>\n";
    html << "</div>\n";

    // 性能计数器
    if (!report.counters.empty()) {
        html << "<div class=\"section\">\n";
        html << "<h2>Performance Counters</h2>\n";
        html << "<table>\n";
        html << "<tr><th>Counter</th><th>Count</th><th>Rate</th></tr>\n";

        for (const auto& [type, counter] : report.counters) {
            html << "<tr>\n";
            html << "<td>Counter " << static_cast<int>(type) << "</td>\n";
            html << "<td>" << counter.count << "</td>\n";
            html << "<td>" << std::fixed << std::setprecision(2) << counter.rate << " /sec</td>\n";
            html << "</tr>\n";
        }

        html << "</table>\n";
        html << "</div>\n";
    }

    // 热点
    if (!report.hotspots.empty()) {
        html << "<div class=\"section\">\n";
        html << "<h2>Top Hotspots</h2>\n";
        html << generate_html_hotspot_report(report.hotspots);
        html << "</div>\n";
    }

    // 内存统计
    html << "<div class=\"section\">\n";
    html << "<h2>Memory Statistics</h2>\n";
    html << "<div class=\"metric\">\n";
    html << "<div class=\"metric-label\">Current Usage</div>\n";
    html << "<div class=\"metric-value\">" << format_size(report.memory_stats.current_usage) << "</div>\n";
    html << "</div>\n";
    html << "<div class=\"metric\">\n";
    html << "<div class=\"metric-label\">Peak Usage</div>\n";
    html << "<div class=\"metric-value\">" << format_size(report.memory_stats.peak_usage) << "</div>\n";
    html << "</div>\n";
    html << "</div>\n";

    html << "</body>\n</html>\n";

    return html.str();
}

std::string Visualizer::generate_memory_report(const MemoryStats& stats,
                                              const std::vector<MemoryAllocation>& allocations,
                                              const std::string& format) const {
    if (format == "html") {
        return generate_html_memory_report(stats, allocations);
    }

    return "";
}

std::string Visualizer::generate_html_memory_report(
    const MemoryStats& stats,
    const std::vector<MemoryAllocation>& allocations) const {

    std::ostringstream html;

    html << "<!DOCTYPE html>\n<html>\n<head>\n";
    html << "<title>Memory Report</title>\n";
    html << "<style>\n";
    html << "body { font-family: Arial, sans-serif; margin: 20px; }\n";
    html << ".metric { display: inline-block; margin: 10px 20px; padding: 15px; "
         << "background: #f0f0f0; border-radius: 5px; }\n";
    html << ".metric-label { font-weight: bold; color: #666; }\n";
    html << ".metric-value { font-size: 24px; color: #4CAF50; }\n";
    html << "table { border-collapse: collapse; width: 100%; margin-top: 20px; }\n";
    html << "th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }\n";
    html << "th { background-color: #4CAF50; color: white; }\n";
    html << "</style>\n";
    html << "</head>\n<body>\n";

    html << "<h1>Memory Analysis Report</h1>\n";

    // 统计信息
    html << "<div>\n";
    html << "<div class=\"metric\">\n";
    html << "<div class=\"metric-label\">Total Allocated</div>\n";
    html << "<div class=\"metric-value\">" << format_size(stats.total_allocated) << "</div>\n";
    html << "</div>\n";
    html << "<div class=\"metric\">\n";
    html << "<div class=\"metric-label\">Total Freed</div>\n";
    html << "<div class=\"metric-value\">" << format_size(stats.total_freed) << "</div>\n";
    html << "</div>\n";
    html << "<div class=\"metric\">\n";
    html << "<div class=\"metric-label\">Current Usage</div>\n";
    html << "<div class=\"metric-value\">" << format_size(stats.current_usage) << "</div>\n";
    html << "</div>\n";
    html << "<div class=\"metric\">\n";
    html << "<div class=\"metric-label\">Peak Usage</div>\n";
    html << "<div class=\"metric-value\">" << format_size(stats.peak_usage) << "</div>\n";
    html << "</div>\n";
    html << "</div>\n";

    // 活跃分配
    if (!allocations.empty()) {
        html << "<h2>Active Allocations (Top 20)</h2>\n";
        html << "<table>\n";
        html << "<tr><th>Address</th><th>Size</th><th>Allocator</th></tr>\n";

        int count = 0;
        for (const auto& alloc : allocations) {
            if (count++ >= 20) break;

            html << "<tr>\n";
            html << "<td>" << alloc.address << "</td>\n";
            html << "<td>" << format_size(alloc.size) << "</td>\n";
            html << "<td>" << alloc.allocator << "</td>\n";
            html << "</tr>\n";
        }

        html << "</table>\n";
    }

    html << "</body>\n</html>\n";

    return html.str();
}

std::string Visualizer::generate_gpu_report(const std::vector<GPUMetrics>& metrics,
                                           const std::string& format) const {
    if (format == "html") {
        return generate_html_gpu_report(metrics);
    }

    return "";
}

std::string Visualizer::generate_html_gpu_report(
    const std::vector<GPUMetrics>& metrics) const {

    std::ostringstream html;

    html << "<!DOCTYPE html>\n<html>\n<head>\n";
    html << "<title>GPU Report</title>\n";
    html << "<style>\n";
    html << "body { font-family: Arial, sans-serif; margin: 20px; }\n";
    html << "table { border-collapse: collapse; width: 100%; }\n";
    html << "th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }\n";
    html << "th { background-color: #4CAF50; color: white; }\n";
    html << "</style>\n";
    html << "</head>\n<body>\n";

    html << "<h1>GPU Performance Report</h1>\n";

    html << "<table>\n";
    html << "<tr><th>Device</th><th>Utilization</th><th>Memory</th>"
         << "<th>Temperature</th><th>Power</th></tr>\n";

    for (const auto& metric : metrics) {
        html << "<tr>\n";
        html << "<td>" << metric.device_name << "</td>\n";
        html << "<td>" << format_percentage(metric.utilization) << "</td>\n";
        html << "<td>" << format_size(metric.memory_used) << " / "
             << format_size(metric.memory_total) << "</td>\n";
        html << "<td>" << std::fixed << std::setprecision(1)
             << metric.temperature << " °C</td>\n";
        html << "<td>" << std::fixed << std::setprecision(1)
             << metric.power_usage << " W</td>\n";
        html << "</tr>\n";
    }

    html << "</table>\n";
    html << "</body>\n</html>\n";

    return html.str();
}

std::string Visualizer::export_to_json(const PerformanceReport& report) const {
    std::ostringstream json;

    json << "{\n";
    json << "  \"duration_ns\": " << report.total_duration.count() << ",\n";
    json << "  \"hotspots\": [\n";

    for (size_t i = 0; i < report.hotspots.size(); i++) {
        const auto& hotspot = report.hotspots[i];
        json << "    {\n";
        json << "      \"function\": \"" << hotspot.function_name << "\",\n";
        json << "      \"file\": \"" << hotspot.file_name << "\",\n";
        json << "      \"line\": " << hotspot.line_number << ",\n";
        json << "      \"cpu_percentage\": " << hotspot.cpu_percentage << ",\n";
        json << "      \"sample_count\": " << hotspot.sample_count << "\n";
        json << "    }" << (i < report.hotspots.size() - 1 ? "," : "") << "\n";
    }

    json << "  ]\n";
    json << "}\n";

    return json.str();
}

std::string Visualizer::export_to_chrome_trace(const std::vector<TimelineEvent>& events) const {
    std::ostringstream json;

    json << "[\n";

    for (size_t i = 0; i < events.size(); i++) {
        const auto& event = events[i];

        auto start_us = std::chrono::duration_cast<std::chrono::microseconds>(
            event.start.time_since_epoch()
        ).count();

        auto duration_us = std::chrono::duration_cast<std::chrono::microseconds>(
            event.duration
        ).count();

        json << "  {\n";
        json << "    \"name\": \"" << event.name << "\",\n";
        json << "    \"cat\": \"" << event.category << "\",\n";
        json << "    \"ph\": \"X\",\n";
        json << "    \"ts\": " << start_us << ",\n";
        json << "    \"dur\": " << duration_us << ",\n";
        json << "    \"pid\": 1,\n";
        json << "    \"tid\": " << std::hash<std::thread::id>{}(event.thread_id) << "\n";
        json << "  }" << (i < events.size() - 1 ? "," : "") << "\n";
    }

    json << "]\n";

    return json.str();
}

bool Visualizer::save_to_file(const std::string& content,
                              const std::string& filename) const {
    std::ofstream file(filename);
    if (!file.is_open()) {
        return false;
    }

    file << content;
    file.close();

    return true;
}

std::string Visualizer::format_duration(std::chrono::nanoseconds duration) const {
    auto ns = duration.count();

    if (ns < 1000) {
        return std::to_string(ns) + " ns";
    } else if (ns < 1000000) {
        return std::to_string(ns / 1000.0) + " μs";
    } else if (ns < 1000000000) {
        return std::to_string(ns / 1000000.0) + " ms";
    } else {
        return std::to_string(ns / 1000000000.0) + " s";
    }
}

std::string Visualizer::format_size(size_t size) const {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int unit = 0;
    double s = static_cast<double>(size);

    while (s >= 1024.0 && unit < 4) {
        s /= 1024.0;
        unit++;
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << s << " " << units[unit];
    return oss.str();
}

std::string Visualizer::format_percentage(double percentage) const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << percentage << "%";
    return oss.str();
}

std::string Visualizer::generate_color(const std::string& name) const {
    // 基于名称生成一致的颜色
    std::hash<std::string> hasher;
    size_t hash = hasher(name);

    int r = 180 + (hash % 76);
    int g = 100 + ((hash >> 8) % 100);
    int b = 50 + ((hash >> 16) % 100);

    std::ostringstream oss;
    oss << "rgb(" << r << "," << g << "," << b << ")";
    return oss.str();
}

} // namespace profiler
} // namespace hala
