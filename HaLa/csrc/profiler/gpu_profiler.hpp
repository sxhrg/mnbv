#pragma once

#include "profiler_types.hpp"
#include <vector>
#include <string>
#include <memory>
#include <mutex>

namespace hala {
namespace profiler {

class GPUProfiler {
public:
    GPUProfiler();
    ~GPUProfiler();

    // 初始化GPU性能分析
    bool initialize();

    // 启动性能分析
    void start();

    // 停止性能分析
    void stop();

    // 是否正在运行
    bool is_running() const { return running_; }

    // 标记GPU事件
    void mark_event(const std::string& name);

    // 开始GPU范围
    void begin_range(const std::string& name);

    // 结束GPU范围
    void end_range();

    // 获取GPU指标
    std::vector<GPUMetrics> get_metrics() const;

    // 获取设备信息
    struct DeviceInfo {
        std::string name;
        int compute_capability_major;
        int compute_capability_minor;
        size_t total_memory;
        int multiprocessor_count;
        int max_threads_per_block;
        int max_threads_per_multiprocessor;
    };
    std::vector<DeviceInfo> get_device_info() const;

    // 同步GPU
    void synchronize();

    // 获取内核执行时间
    std::chrono::nanoseconds get_kernel_time(const std::string& kernel_name) const;

    // 获取内存传输时间
    std::chrono::nanoseconds get_memory_transfer_time() const;

    // 重置统计
    void reset();

private:
    // 更新GPU指标
    void update_metrics();

    // 查询NVIDIA GPU（通过NVML）
    void query_nvidia_gpu();

    // 查询AMD GPU（通过ADL）
    void query_amd_gpu();

    // 查询Intel GPU
    void query_intel_gpu();

    bool running_;
    bool initialized_;
    mutable std::mutex mutex_;

    // GPU指标
    std::vector<GPUMetrics> metrics_;

    // 设备信息
    std::vector<DeviceInfo> devices_;

    // 事件时间戳
    struct EventTimestamp {
        std::string name;
        std::chrono::time_point<std::chrono::high_resolution_clock> timestamp;
        bool is_start;
    };
    std::vector<EventTimestamp> events_;

    // 范围栈
    std::vector<std::string> range_stack_;

    // 内核时间映射
    std::map<std::string, std::chrono::nanoseconds> kernel_times_;

    // NVML句柄（如果使用NVIDIA GPU）
    void* nvml_handle_;
    std::vector<void*> device_handles_;
};

// RAII辅助类用于GPU范围分析
class ScopedGPURange {
public:
    ScopedGPURange(GPUProfiler& profiler, const std::string& name)
        : profiler_(profiler) {
        profiler_.begin_range(name);
    }

    ~ScopedGPURange() {
        profiler_.end_range();
    }

    ScopedGPURange(const ScopedGPURange&) = delete;
    ScopedGPURange& operator=(const ScopedGPURange&) = delete;

private:
    GPUProfiler& profiler_;
};

#define PROFILE_GPU_RANGE(profiler, name) \
    hala::profiler::ScopedGPURange __gpu_profiler_##__LINE__(profiler, name)

} // namespace profiler
} // namespace hala
