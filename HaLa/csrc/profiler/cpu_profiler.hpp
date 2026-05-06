#pragma once

#include "profiler_types.hpp"
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>

namespace hala {
namespace profiler {

class CPUProfiler {
public:
    CPUProfiler();
    ~CPUProfiler();

    // 启动性能分析
    void start(SamplingMode mode = SamplingMode::TIME_BASED,
               int sampling_interval_us = 1000);

    // 停止性能分析
    void stop();

    // 暂停/恢复
    void pause();
    void resume();

    // 是否正在运行
    bool is_running() const { return running_.load(); }

    // 添加性能计数器
    void add_counter(EventType type);
    void remove_counter(EventType type);

    // 手动标记函数进入/退出（用于插桩）
    void enter_function(const std::string& name, const char* file, int line);
    void exit_function();

    // 获取当前调用栈
    std::vector<std::string> get_call_stack() const;

    // 获取性能报告
    PerformanceReport generate_report() const;

    // 获取热点
    std::vector<Hotspot> get_hotspots(int top_n = 10) const;

    // 获取调用树
    std::shared_ptr<CallInfo> get_call_tree() const;

    // 重置统计数据
    void reset();

    // 设置采样回调
    void set_sample_callback(std::function<void(const CallInfo&)> callback);

private:
    // 采样线程
    void sampling_thread();

    // 时间采样
    void time_based_sampling();

    // 事件采样
    void event_based_sampling();

    // 收集样本
    void collect_sample();

    // 读取性能计数器
    uint64_t read_counter(EventType type) const;

    // 初始化性能计数器（Windows）
    void init_performance_counters();

    // 获取当前线程的CPU时间
    std::chrono::nanoseconds get_thread_cpu_time() const;

    // 构建调用树
    void build_call_tree();

    // 更新热点
    void update_hotspots(const std::string& function,
                        const std::string& file,
                        int line);

    std::atomic<bool> running_;
    std::atomic<bool> paused_;
    SamplingMode mode_;
    int sampling_interval_us_;

    std::thread sampling_thread_;
    std::mutex mutex_;
    std::condition_variable cv_;

    // 调用栈（每个线程）
    struct ThreadCallStack {
        std::vector<CallInfo> stack;
        std::chrono::time_point<std::chrono::high_resolution_clock> last_sample_time;
    };
    std::map<std::thread::id, ThreadCallStack> thread_stacks_;

    // 性能计数器
    std::vector<EventType> active_counters_;
    std::map<EventType, uint64_t> counter_values_;

    // 调用树根节点
    std::shared_ptr<CallInfo> call_tree_root_;

    // 热点映射
    std::map<std::string, Hotspot> hotspots_;

    // 采样计数
    std::atomic<uint64_t> sample_count_;

    // 开始时间
    std::chrono::time_point<std::chrono::high_resolution_clock> start_time_;

    // 采样回调
    std::function<void(const CallInfo&)> sample_callback_;

    // Windows性能计数器句柄
    void* perf_query_handle_;
    std::map<EventType, void*> perf_counter_handles_;
};

// RAII辅助类用于函数性能分析
class ScopedProfiler {
public:
    ScopedProfiler(CPUProfiler& profiler,
                   const std::string& name,
                   const char* file = __builtin_FILE(),
                   int line = __builtin_LINE())
        : profiler_(profiler) {
        profiler_.enter_function(name, file, line);
    }

    ~ScopedProfiler() {
        profiler_.exit_function();
    }

    ScopedProfiler(const ScopedProfiler&) = delete;
    ScopedProfiler& operator=(const ScopedProfiler&) = delete;

private:
    CPUProfiler& profiler_;
};

// 宏定义简化使用
#define PROFILE_FUNCTION(profiler) \
    hala::profiler::ScopedProfiler __profiler_##__LINE__(profiler, __FUNCTION__, __FILE__, __LINE__)

#define PROFILE_SCOPE(profiler, name) \
    hala::profiler::ScopedProfiler __profiler_##__LINE__(profiler, name, __FILE__, __LINE__)

} // namespace profiler
} // namespace hala
