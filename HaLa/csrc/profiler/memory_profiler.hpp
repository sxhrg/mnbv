#pragma once

#include "profiler_types.hpp"
#include <atomic>
#include <mutex>
#include <unordered_map>

namespace hala {
namespace profiler {

class MemoryProfiler {
public:
    MemoryProfiler();
    ~MemoryProfiler();

    // 启动内存分析
    void start();

    // 停止内存分析
    void stop();

    // 是否正在运行
    bool is_running() const { return running_.load(); }

    // 记录内存分配
    void record_allocation(void* ptr, size_t size, const std::string& allocator = "malloc");

    // 记录内存释放
    void record_deallocation(void* ptr);

    // 获取内存统计
    MemoryStats get_stats() const;

    // 获取当前内存使用
    size_t get_current_usage() const { return current_usage_.load(); }

    // 获取峰值内存使用
    size_t get_peak_usage() const { return peak_usage_.load(); }

    // 获取活跃分配
    std::vector<MemoryAllocation> get_active_allocations() const;

    // 检测内存泄漏
    std::vector<MemoryAllocation> detect_leaks() const;

    // 获取内存热图
    std::map<size_t, uint64_t> get_size_distribution() const;

    // 获取分配器统计
    std::map<std::string, MemoryStats> get_allocator_stats() const;

    // 重置统计
    void reset();

    // 启用栈跟踪
    void enable_stack_trace(bool enable) { stack_trace_enabled_ = enable; }

    // 设置采样率（0.0-1.0）
    void set_sampling_rate(double rate) { sampling_rate_ = rate; }

private:
    // 捕获栈跟踪
    std::vector<std::string> capture_stack_trace() const;

    // 更新统计
    void update_stats(size_t size, bool is_allocation);

    std::atomic<bool> running_;
    std::atomic<size_t> current_usage_;
    std::atomic<size_t> peak_usage_;
    std::atomic<uint64_t> allocation_count_;
    std::atomic<uint64_t> deallocation_count_;

    mutable std::mutex mutex_;

    // 活跃分配映射
    std::unordered_map<void*, MemoryAllocation> allocations_;

    // 大小分布
    std::map<size_t, uint64_t> size_distribution_;

    // 分配器统计
    std::map<std::string, MemoryStats> allocator_stats_;

    // 总分配/释放
    size_t total_allocated_;
    size_t total_freed_;

    // 配置
    bool stack_trace_enabled_;
    double sampling_rate_;
};

// 内存分配钩子
class MemoryHooks {
public:
    static void install(MemoryProfiler* profiler);
    static void uninstall();

    static void* malloc_hook(size_t size);
    static void free_hook(void* ptr);
    static void* realloc_hook(void* ptr, size_t size);
    static void* calloc_hook(size_t nmemb, size_t size);

private:
    static MemoryProfiler* profiler_;
    static std::mutex hook_mutex_;

    // 原始函数指针
    static void* (*original_malloc_)(size_t);
    static void (*original_free_)(void*);
    static void* (*original_realloc_)(void*, size_t);
    static void* (*original_calloc_)(size_t, size_t);
};

// RAII辅助类用于内存分析
class ScopedMemoryProfiler {
public:
    explicit ScopedMemoryProfiler(MemoryProfiler& profiler)
        : profiler_(profiler) {
        profiler_.start();
    }

    ~ScopedMemoryProfiler() {
        profiler_.stop();
    }

    ScopedMemoryProfiler(const ScopedMemoryProfiler&) = delete;
    ScopedMemoryProfiler& operator=(const ScopedMemoryProfiler&) = delete;

private:
    MemoryProfiler& profiler_;
};

} // namespace profiler
} // namespace hala
