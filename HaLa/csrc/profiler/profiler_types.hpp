#pragma once

#include <string>
#include <vector>
#include <map>
#include <chrono>
#include <cstdint>
#include <memory>

namespace hala {
namespace profiler {

// 性能事件类型
enum class EventType {
    CPU_CYCLES,
    INSTRUCTIONS,
    CACHE_REFERENCES,
    CACHE_MISSES,
    BRANCH_INSTRUCTIONS,
    BRANCH_MISSES,
    PAGE_FAULTS,
    CONTEXT_SWITCHES,
    CPU_MIGRATIONS,
    L1_DCACHE_LOADS,
    L1_DCACHE_LOAD_MISSES,
    L1_ICACHE_LOAD_MISSES,
    LLC_LOADS,
    LLC_LOAD_MISSES,
    DTLB_LOADS,
    DTLB_LOAD_MISSES,
    ITLB_LOADS,
    ITLB_LOAD_MISSES
};

// 采样模式
enum class SamplingMode {
    TIME_BASED,      // 基于时间采样
    EVENT_BASED,     // 基于事件采样
    INSTRUMENTATION  // 插桩模式
};

// 性能计数器数据
struct PerfCounter {
    EventType type;
    uint64_t count;
    double rate;
    std::chrono::nanoseconds duration;
};

// 函数调用信息
struct CallInfo {
    std::string function_name;
    std::string file_name;
    int line_number;
    uint64_t call_count;
    std::chrono::nanoseconds total_time;
    std::chrono::nanoseconds self_time;
    std::chrono::nanoseconds min_time;
    std::chrono::nanoseconds max_time;
    double avg_time_ms;
    std::vector<std::shared_ptr<CallInfo>> children;
    std::map<EventType, uint64_t> counters;
};

// 内存分配信息
struct MemoryAllocation {
    void* address;
    size_t size;
    std::string allocator;
    std::chrono::time_point<std::chrono::high_resolution_clock> timestamp;
    std::vector<std::string> stack_trace;
};

// 内存统计
struct MemoryStats {
    size_t total_allocated;
    size_t total_freed;
    size_t current_usage;
    size_t peak_usage;
    uint64_t allocation_count;
    uint64_t deallocation_count;
    std::map<size_t, uint64_t> size_distribution;
};

// GPU性能数据
struct GPUMetrics {
    std::string device_name;
    double utilization;
    double memory_utilization;
    size_t memory_used;
    size_t memory_total;
    double temperature;
    double power_usage;
    std::chrono::nanoseconds kernel_time;
    std::chrono::nanoseconds memory_transfer_time;
};

// I/O操作统计
struct IOStats {
    uint64_t read_count;
    uint64_t write_count;
    uint64_t read_bytes;
    uint64_t write_bytes;
    std::chrono::nanoseconds read_time;
    std::chrono::nanoseconds write_time;
    std::map<std::string, uint64_t> file_operations;
};

// 热点信息
struct Hotspot {
    std::string function_name;
    std::string file_name;
    int line_number;
    double cpu_percentage;
    uint64_t sample_count;
    std::chrono::nanoseconds total_time;
    std::map<EventType, uint64_t> event_counts;
};

// 性能报告
struct PerformanceReport {
    std::chrono::time_point<std::chrono::high_resolution_clock> start_time;
    std::chrono::time_point<std::chrono::high_resolution_clock> end_time;
    std::chrono::nanoseconds total_duration;

    std::vector<CallInfo> call_tree;
    std::vector<Hotspot> hotspots;
    std::map<EventType, PerfCounter> counters;
    MemoryStats memory_stats;
    std::vector<GPUMetrics> gpu_metrics;
    IOStats io_stats;

    std::map<std::string, double> optimization_suggestions;
};

// 调优参数
struct TuningParameters {
    int thread_count;
    int vector_width;
    bool enable_simd;
    bool enable_prefetch;
    std::string memory_layout;
    int cache_line_size;
    int unroll_factor;
};

// 调优结果
struct TuningResult {
    TuningParameters parameters;
    double performance_score;
    std::chrono::nanoseconds execution_time;
    std::map<std::string, double> metrics;
};

} // namespace profiler
} // namespace hala
