#include "profiler.hpp"

namespace hala {
namespace profiler {

Profiler::Profiler() {
}

Profiler::~Profiler() {
    stop_all();
}

Profiler& Profiler::instance() {
    static Profiler instance;
    return instance;
}

void Profiler::start_all() {
    cpu_profiler_.start();
    gpu_profiler_.start();
    memory_profiler_.start();
}

void Profiler::stop_all() {
    cpu_profiler_.stop();
    gpu_profiler_.stop();
    memory_profiler_.stop();
}

PerformanceReport Profiler::generate_full_report() const {
    PerformanceReport report = cpu_profiler_.generate_report();

    // 添加GPU指标
    report.gpu_metrics = gpu_profiler_.get_metrics();

    // 添加内存统计
    report.memory_stats = memory_profiler_.get_stats();

    return report;
}

bool Profiler::save_report(const std::string& filename, const std::string& format) const {
    PerformanceReport report = generate_full_report();

    std::string content;
    if (format == "html") {
        content = visualizer_.generate_performance_report(report, "html");
    } else if (format == "json") {
        content = visualizer_.export_to_json(report);
    } else {
        return false;
    }

    return visualizer_.save_to_file(content, filename);
}

} // namespace profiler
} // namespace hala
