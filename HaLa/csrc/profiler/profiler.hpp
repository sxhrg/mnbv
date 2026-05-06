#pragma once

#include "cpu_profiler.hpp"
#include "gpu_profiler.hpp"
#include "memory_profiler.hpp"
#include "visualizer.hpp"
#include "auto_tuner.hpp"

namespace hala {
namespace profiler {

// 统一的性能分析器接口
class Profiler {
public:
    Profiler();
    ~Profiler();

    // 获取单例
    static Profiler& instance();

    // CPU性能分析
    CPUProfiler& cpu() { return cpu_profiler_; }
    const CPUProfiler& cpu() const { return cpu_profiler_; }

    // GPU性能分析
    GPUProfiler& gpu() { return gpu_profiler_; }
    const GPUProfiler& gpu() const { return gpu_profiler_; }

    // 内存分析
    MemoryProfiler& memory() { return memory_profiler_; }
    const MemoryProfiler& memory() const { return memory_profiler_; }

    // 可视化
    Visualizer& visualizer() { return visualizer_; }
    const Visualizer& visualizer() const { return visualizer_; }

    // 自动调优
    AutoTuner& tuner() { return auto_tuner_; }
    const AutoTuner& tuner() const { return auto_tuner_; }

    // 启动所有分析器
    void start_all();

    // 停止所有分析器
    void stop_all();

    // 生成完整报告
    PerformanceReport generate_full_report() const;

    // 保存报告到文件
    bool save_report(const std::string& filename, const std::string& format = "html") const;

private:
    CPUProfiler cpu_profiler_;
    GPUProfiler gpu_profiler_;
    MemoryProfiler memory_profiler_;
    Visualizer visualizer_;
    AutoTuner auto_tuner_;
};

// 全局便捷函数
inline Profiler& profiler() {
    return Profiler::instance();
}

} // namespace profiler
} // namespace hala
