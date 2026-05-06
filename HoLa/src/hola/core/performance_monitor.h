// hola/core/performance_monitor.h - 性能监控
// 对标 DaVinci Resolve 性能面板 / AE 性能分析：
// - CPU/GPU/内存使用率监控
// - 帧率统计（实时/平均/最低）
// - 渲染管线瓶颈分析
// - 节点图性能热力图
// - 内存泄漏检测
// - 性能日志与导出

#pragma once

#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <array>
#include <algorithm>
#include <sstream>
#include <fstream>
#include <cstdint>

#include "hola/core/types.h"
#include "hola/core/signal.h"

namespace hola {

// ============================================================
// TimePoint - high-resolution time point
// ============================================================
class TimePoint {
public:
    TimePoint() : nanos_(0) {}
    explicit TimePoint(i64 nanoseconds_since_epoch) : nanos_(nanoseconds_since_epoch) {}

    static TimePoint now() {
        auto tp = std::chrono::steady_clock::now();
        auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(tp.time_since_epoch()).count();
        return TimePoint(static_cast<i64>(ns));
    }

    i64 nanoseconds() const { return nanos_; }
    f64 milliseconds() const { return static_cast<f64>(nanos_) / 1e6; }
    f64 seconds() const { return static_cast<f64>(nanos_) / 1e9; }

    f64 elapsed_ms_since(const TimePoint& earlier) const {
        return static_cast<f64>(nanos_ - earlier.nanos_) / 1e6;
    }

    bool operator<(const TimePoint& other) const { return nanos_ < other.nanos_; }
    bool operator>(const TimePoint& other) const { return nanos_ > other.nanos_; }
    bool operator==(const TimePoint& other) const { return nanos_ == other.nanos_; }

private:
    i64 nanos_;
};

// ============================================================
// Forward declarations
// ============================================================
class PerformanceMonitor;

// ============================================================
// ScopedTimer - RAII timer
// ============================================================
class ScopedTimer {
public:
    ScopedTimer(const std::string& name, PerformanceMonitor* monitor = nullptr);
    ~ScopedTimer();

    ScopedTimer(const ScopedTimer&) = delete;
    ScopedTimer& operator=(const ScopedTimer&) = delete;

    f64 elapsed_ms() const;

private:
    std::string name_;
    TimePoint start_;
    PerformanceMonitor* monitor_;
};

// ============================================================
// FrameStats - per-frame statistics
// ============================================================
struct FrameStats {
    i64 frame_number = 0;
    f64 total_ms = 0.0;
    f64 decode_ms = 0.0;
    f64 effects_ms = 0.0;
    f64 composite_ms = 0.0;
    f64 render_ms = 0.0;
    f64 encode_ms = 0.0;
    f64 gpu_ms = 0.0;
    i64 memory_bytes = 0;
    i64 gpu_memory_bytes = 0;
};

// ============================================================
// FPSCounter - frame rate tracking
// ============================================================
class FPSCounter {
public:
    static constexpr i32 HISTORY_SIZE = 300;

    FPSCounter();

    void update(f64 frame_time_ms);
    void reset();

    f64 current_fps() const { return current_fps_; }
    f64 average_fps() const { return average_fps_; }
    f64 min_fps() const { return min_fps_; }
    f64 max_fps() const { return max_fps_; }
    f64 percentile_99() const { return percentile_99_; }
    f64 percentile_95() const { return percentile_95_; }

    const std::array<f64, HISTORY_SIZE>& frame_time_history() const { return history_; }
    i32 history_count() const { return history_count_; }

private:
    void recalculate_stats();

    std::array<f64, HISTORY_SIZE> history_;
    i32 history_index_ = 0;
    i32 history_count_ = 0;

    f64 current_fps_ = 0.0;
    f64 average_fps_ = 0.0;
    f64 min_fps_ = 0.0;
    f64 max_fps_ = 0.0;
    f64 percentile_99_ = 0.0;
    f64 percentile_95_ = 0.0;
};

// ============================================================
// MemoryTracker - memory usage tracking
// ============================================================
class MemoryTracker {
public:
    struct AllocationRecord {
        void* ptr = nullptr;
        i64 size = 0;
        std::string tag;
        TimePoint timestamp;
        std::string callsite;
    };

    void track_alloc(void* ptr, i64 size, const std::string& tag, const std::string& callsite = "");
    void track_free(void* ptr);

    i64 current_usage() const { return current_usage_; }
    i64 peak_usage() const { return peak_usage_; }

    const std::unordered_map<std::string, i64>& per_tag_usage() const { return per_tag_usage_; }

    std::vector<AllocationRecord> detect_leaks() const;

    void reset();

private:
    std::unordered_map<uintptr_t, AllocationRecord> allocations_;
    std::unordered_map<std::string, i64> per_tag_usage_;
    i64 current_usage_ = 0;
    i64 peak_usage_ = 0;
    mutable std::mutex mutex_;
};

// ============================================================
// CPUProfiler - CPU profiling with hierarchical sections
// ============================================================
class CPUProfiler {
public:
    struct SectionStats {
        std::string name;
        f64 total_ms = 0.0;
        i32 call_count = 0;
        f64 avg_ms = 0.0;
        f64 min_ms = 1e12;
        f64 max_ms = 0.0;
        std::string parent;
    };

    void begin_section(const std::string& name);
    void end_section(const std::string& name);

    const std::unordered_map<std::string, SectionStats>& sections() const { return sections_; }

    std::vector<std::string> get_hot_path() const;

    void reset_stats();

private:
    struct ActiveSection {
        std::string name;
        TimePoint start;
    };

    std::unordered_map<std::string, SectionStats> sections_;
    std::vector<ActiveSection> section_stack_;
    mutable std::mutex mutex_;
};

// ============================================================
// NodeProfiler - per-node performance profiling
// ============================================================
class NodeProfiler {
public:
    struct NodePerfData {
        i32 node_id = 0;
        std::string node_name;
        f64 process_ms = 0.0;
        i64 memory_bytes = 0;
        i32 cache_hits = 0;
        i32 cache_misses = 0;
    };

    struct HeatmapEntry {
        i32 node_id = 0;
        std::string node_name;
        f64 intensity = 0.0;  // 0.0 - 1.0
    };

    void record(i32 node_id, const std::string& node_name, f64 process_time_ms, i64 memory_bytes);
    void record_cache_hit(i32 node_id);
    void record_cache_miss(i32 node_id);

    std::vector<NodePerfData> get_hottest_nodes(i32 top_n) const;
    std::vector<HeatmapEntry> generate_heatmap_data() const;

    void reset();

private:
    std::unordered_map<i32, NodePerfData> node_data_;
    mutable std::mutex mutex_;
};

// ============================================================
// PerformanceLog - log and export performance data
// ============================================================
class PerformanceLog {
public:
    void log_frame(const FrameStats& stats);

    bool export_csv(const std::string& path) const;
    bool export_json(const std::string& path) const;

    std::string summary() const;

    const std::vector<FrameStats>& frames() const { return frames_; }
    void clear();

private:
    std::vector<FrameStats> frames_;
    mutable std::mutex mutex_;
};

// ============================================================
// PerformanceMonitor - central performance monitor
// ============================================================
class PerformanceMonitor {
public:
    PerformanceMonitor();
    ~PerformanceMonitor() = default;

    // Frame lifecycle
    void begin_frame();
    void end_frame();

    // Sub-profilers
    FPSCounter& fps_counter() { return fps_counter_; }
    MemoryTracker& memory_tracker() { return memory_tracker_; }
    CPUProfiler& cpu_profiler() { return cpu_profiler_; }
    NodeProfiler& node_profiler() { return node_profiler_; }
    PerformanceLog& perf_log() { return perf_log_; }

    const FPSCounter& fps_counter() const { return fps_counter_; }
    const MemoryTracker& memory_tracker() const { return memory_tracker_; }
    const CPUProfiler& cpu_profiler() const { return cpu_profiler_; }
    const NodeProfiler& node_profiler() const { return node_profiler_; }
    const PerformanceLog& perf_log() const { return perf_log_; }

    // Enable/disable
    bool is_enabled() const { return is_enabled_; }
    void set_enabled(bool enabled) { is_enabled_ = enabled; }

    // Sampling rate (1 = every frame, 2 = every other frame, etc.)
    i32 sampling_rate() const { return sampling_rate_; }
    void set_sampling_rate(i32 rate) { sampling_rate_ = std::max(1, rate); }

    // Bottleneck detection
    std::string get_bottleneck() const;

    // Report scoped timer result
    void report_scoped_timer(const std::string& name, f64 elapsed_ms);

    // Signals
    Signal<const FrameStats&> on_frame_complete;

private:
    FPSCounter fps_counter_;
    MemoryTracker memory_tracker_;
    CPUProfiler cpu_profiler_;
    NodeProfiler node_profiler_;
    PerformanceLog perf_log_;

    bool is_enabled_ = true;
    i32 sampling_rate_ = 1;
    i64 frame_number_ = 0;
    i32 sample_counter_ = 0;
    TimePoint frame_start_;

    FrameStats current_frame_stats_;
};

// ============================================================
// HOLA_PROFILE_SCOPE macro
// ============================================================
#define HOLA_PROFILE_SCOPE(name) \
    ::hola::ScopedTimer _hola_scoped_timer_##__LINE__(name)

#define HOLA_PROFILE_SCOPE_MONITOR(name, monitor) \
    ::hola::ScopedTimer _hola_scoped_timer_##__LINE__(name, monitor)

} // namespace hola
