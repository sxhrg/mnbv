#include "cpu_profiler.hpp"
#include <algorithm>
#include <sstream>
#include <iomanip>

#ifdef _WIN32
#include <windows.h>
#include <pdh.h>
#include <psapi.h>
#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "psapi.lib")
#else
#include <sys/time.h>
#include <sys/resource.h>
#endif

namespace hala {
namespace profiler {

CPUProfiler::CPUProfiler()
    : running_(false),
      paused_(false),
      mode_(SamplingMode::TIME_BASED),
      sampling_interval_us_(1000),
      sample_count_(0),
      perf_query_handle_(nullptr) {

    call_tree_root_ = std::make_shared<CallInfo>();
    call_tree_root_->function_name = "<root>";
    call_tree_root_->file_name = "";
    call_tree_root_->line_number = 0;
    call_tree_root_->call_count = 0;

    init_performance_counters();
}

CPUProfiler::~CPUProfiler() {
    if (running_) {
        stop();
    }

#ifdef _WIN32
    if (perf_query_handle_) {
        PdhCloseQuery((PDH_HQUERY)perf_query_handle_);
    }
#endif
}

void CPUProfiler::init_performance_counters() {
#ifdef _WIN32
    PDH_STATUS status = PdhOpenQuery(NULL, 0, (PDH_HQUERY*)&perf_query_handle_);
    if (status != ERROR_SUCCESS) {
        // 无法初始化性能计数器
        return;
    }

    // 添加处理器时间计数器
    PDH_HCOUNTER counter;
    status = PdhAddCounter((PDH_HQUERY)perf_query_handle_,
                          L"\\Processor(_Total)\\% Processor Time",
                          0, &counter);
    if (status == ERROR_SUCCESS) {
        perf_counter_handles_[EventType::CPU_CYCLES] = counter;
    }
#endif
}

void CPUProfiler::start(SamplingMode mode, int sampling_interval_us) {
    if (running_) {
        return;
    }

    mode_ = mode;
    sampling_interval_us_ = sampling_interval_us;
    running_ = true;
    paused_ = false;
    start_time_ = std::chrono::high_resolution_clock::now();
    sample_count_ = 0;

    // 启动采样线程
    sampling_thread_ = std::thread(&CPUProfiler::sampling_thread, this);
}

void CPUProfiler::stop() {
    if (!running_) {
        return;
    }

    running_ = false;
    cv_.notify_all();

    if (sampling_thread_.joinable()) {
        sampling_thread_.join();
    }

    build_call_tree();
}

void CPUProfiler::pause() {
    paused_ = true;
}

void CPUProfiler::resume() {
    paused_ = false;
    cv_.notify_all();
}

void CPUProfiler::add_counter(EventType type) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (std::find(active_counters_.begin(), active_counters_.end(), type) == active_counters_.end()) {
        active_counters_.push_back(type);
    }
}

void CPUProfiler::remove_counter(EventType type) {
    std::lock_guard<std::mutex> lock(mutex_);
    active_counters_.erase(
        std::remove(active_counters_.begin(), active_counters_.end(), type),
        active_counters_.end()
    );
}

void CPUProfiler::enter_function(const std::string& name, const char* file, int line) {
    if (!running_ || paused_) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    auto thread_id = std::this_thread::get_id();
    auto& stack = thread_stacks_[thread_id];

    CallInfo info;
    info.function_name = name;
    info.file_name = file ? file : "";
    info.line_number = line;
    info.call_count = 1;
    info.total_time = std::chrono::nanoseconds(0);
    info.self_time = std::chrono::nanoseconds(0);

    stack.stack.push_back(info);
    stack.last_sample_time = std::chrono::high_resolution_clock::now();
}

void CPUProfiler::exit_function() {
    if (!running_ || paused_) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    auto thread_id = std::this_thread::get_id();
    auto& stack = thread_stacks_[thread_id];

    if (stack.stack.empty()) {
        return;
    }

    auto now = std::chrono::high_resolution_clock::now();
    auto& info = stack.stack.back();
    info.total_time = std::chrono::duration_cast<std::chrono::nanoseconds>(
        now - stack.last_sample_time
    );

    // 更新热点
    update_hotspots(info.function_name, info.file_name, info.line_number);

    stack.stack.pop_back();
    stack.last_sample_time = now;
}

void CPUProfiler::sampling_thread() {
    while (running_) {
        if (paused_) {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return !paused_ || !running_; });
            continue;
        }

        switch (mode_) {
            case SamplingMode::TIME_BASED:
                time_based_sampling();
                break;
            case SamplingMode::EVENT_BASED:
                event_based_sampling();
                break;
            case SamplingMode::INSTRUMENTATION:
                // 插桩模式不需要采样线程
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                break;
        }
    }
}

void CPUProfiler::time_based_sampling() {
    collect_sample();
    std::this_thread::sleep_for(std::chrono::microseconds(sampling_interval_us_));
}

void CPUProfiler::event_based_sampling() {
    // 基于事件的采样（简化实现）
    collect_sample();
    std::this_thread::sleep_for(std::chrono::microseconds(sampling_interval_us_));
}

void CPUProfiler::collect_sample() {
    std::lock_guard<std::mutex> lock(mutex_);

    sample_count_++;

    // 读取性能计数器
    for (auto type : active_counters_) {
        counter_values_[type] += read_counter(type);
    }

    // 采样所有线程的调用栈
    for (auto& [thread_id, stack] : thread_stacks_) {
        if (!stack.stack.empty()) {
            auto& top = stack.stack.back();

            // 调用回调
            if (sample_callback_) {
                sample_callback_(top);
            }
        }
    }
}

uint64_t CPUProfiler::read_counter(EventType type) const {
#ifdef _WIN32
    auto it = perf_counter_handles_.find(type);
    if (it != perf_counter_handles_.end()) {
        PDH_FMT_COUNTERVALUE value;
        PDH_STATUS status = PdhGetFormattedCounterValue(
            (PDH_HCOUNTER)it->second,
            PDH_FMT_LARGE,
            NULL,
            &value
        );
        if (status == ERROR_SUCCESS) {
            return value.largeValue;
        }
    }
#endif
    return 0;
}

std::chrono::nanoseconds CPUProfiler::get_thread_cpu_time() const {
#ifdef _WIN32
    FILETIME creation_time, exit_time, kernel_time, user_time;
    if (GetThreadTimes(GetCurrentThread(), &creation_time, &exit_time,
                      &kernel_time, &user_time)) {
        ULARGE_INTEGER kt, ut;
        kt.LowPart = kernel_time.dwLowDateTime;
        kt.HighPart = kernel_time.dwHighDateTime;
        ut.LowPart = user_time.dwLowDateTime;
        ut.HighPart = user_time.dwHighDateTime;

        // 转换为纳秒（100纳秒单位）
        return std::chrono::nanoseconds((kt.QuadPart + ut.QuadPart) * 100);
    }
#else
    struct rusage usage;
    if (getrusage(RUSAGE_THREAD, &usage) == 0) {
        auto sec = std::chrono::seconds(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec);
        auto usec = std::chrono::microseconds(usage.ru_utime.tv_usec + usage.ru_stime.tv_usec);
        return std::chrono::duration_cast<std::chrono::nanoseconds>(sec + usec);
    }
#endif
    return std::chrono::nanoseconds(0);
}

void CPUProfiler::build_call_tree() {
    // 从采样数据构建调用树（简化实现）
    std::lock_guard<std::mutex> lock(mutex_);

    for (auto& [thread_id, stack] : thread_stacks_) {
        // 处理每个线程的调用栈
        // 这里可以实现更复杂的调用树构建逻辑
    }
}

void CPUProfiler::update_hotspots(const std::string& function,
                                  const std::string& file,
                                  int line) {
    std::string key = function + ":" + file + ":" + std::to_string(line);

    auto& hotspot = hotspots_[key];
    hotspot.function_name = function;
    hotspot.file_name = file;
    hotspot.line_number = line;
    hotspot.sample_count++;
}

std::vector<Hotspot> CPUProfiler::get_hotspots(int top_n) const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<Hotspot> result;
    result.reserve(hotspots_.size());

    for (const auto& [key, hotspot] : hotspots_) {
        result.push_back(hotspot);
    }

    // 按采样计数排序
    std::sort(result.begin(), result.end(),
              [](const Hotspot& a, const Hotspot& b) {
                  return a.sample_count > b.sample_count;
              });

    if (result.size() > static_cast<size_t>(top_n)) {
        result.resize(top_n);
    }

    // 计算百分比
    uint64_t total_samples = sample_count_.load();
    for (auto& hotspot : result) {
        hotspot.cpu_percentage = total_samples > 0 ?
            (100.0 * hotspot.sample_count / total_samples) : 0.0;
    }

    return result;
}

std::shared_ptr<CallInfo> CPUProfiler::get_call_tree() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return call_tree_root_;
}

PerformanceReport CPUProfiler::generate_report() const {
    std::lock_guard<std::mutex> lock(mutex_);

    PerformanceReport report;
    report.start_time = start_time_;
    report.end_time = std::chrono::high_resolution_clock::now();
    report.total_duration = std::chrono::duration_cast<std::chrono::nanoseconds>(
        report.end_time - report.start_time
    );

    // 填充性能计数器
    for (const auto& [type, count] : counter_values_) {
        PerfCounter counter;
        counter.type = type;
        counter.count = count;
        counter.duration = report.total_duration;
        counter.rate = report.total_duration.count() > 0 ?
            (static_cast<double>(count) / report.total_duration.count() * 1e9) : 0.0;
        report.counters[type] = counter;
    }

    // 填充热点
    report.hotspots = get_hotspots(20);

    return report;
}

void CPUProfiler::reset() {
    std::lock_guard<std::mutex> lock(mutex_);

    thread_stacks_.clear();
    counter_values_.clear();
    hotspots_.clear();
    sample_count_ = 0;

    call_tree_root_ = std::make_shared<CallInfo>();
    call_tree_root_->function_name = "<root>";
}

void CPUProfiler::set_sample_callback(std::function<void(const CallInfo&)> callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    sample_callback_ = callback;
}

std::vector<std::string> CPUProfiler::get_call_stack() const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto thread_id = std::this_thread::get_id();
    auto it = thread_stacks_.find(thread_id);

    std::vector<std::string> result;
    if (it != thread_stacks_.end()) {
        for (const auto& info : it->second.stack) {
            result.push_back(info.function_name);
        }
    }

    return result;
}

} // namespace profiler
} // namespace hala
