#include "memory_profiler.hpp"
#include <algorithm>
#include <random>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#else
#include <execinfo.h>
#include <cxxabi.h>
#endif

namespace hala {
namespace profiler {

MemoryProfiler::MemoryProfiler()
    : running_(false),
      current_usage_(0),
      peak_usage_(0),
      allocation_count_(0),
      deallocation_count_(0),
      total_allocated_(0),
      total_freed_(0),
      stack_trace_enabled_(false),
      sampling_rate_(1.0) {
}

MemoryProfiler::~MemoryProfiler() {
    if (running_) {
        stop();
    }
}

void MemoryProfiler::start() {
    if (running_) {
        return;
    }

    running_ = true;
    reset();
}

void MemoryProfiler::stop() {
    running_ = false;
}

void MemoryProfiler::record_allocation(void* ptr, size_t size, const std::string& allocator) {
    if (!running_ || !ptr) {
        return;
    }

    // 采样检查
    if (sampling_rate_ < 1.0) {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<> dis(0.0, 1.0);

        if (dis(gen) > sampling_rate_) {
            return;
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);

    MemoryAllocation alloc;
    alloc.address = ptr;
    alloc.size = size;
    alloc.allocator = allocator;
    alloc.timestamp = std::chrono::high_resolution_clock::now();

    if (stack_trace_enabled_) {
        alloc.stack_trace = capture_stack_trace();
    }

    allocations_[ptr] = alloc;

    // 更新统计
    update_stats(size, true);

    // 更新分配器统计
    auto& stats = allocator_stats_[allocator];
    stats.total_allocated += size;
    stats.current_usage += size;
    stats.allocation_count++;
    if (stats.current_usage > stats.peak_usage) {
        stats.peak_usage = stats.current_usage;
    }

    // 更新大小分布
    size_t bucket = size;
    if (size > 1024) {
        bucket = (size / 1024) * 1024; // 1KB桶
    }
    size_distribution_[bucket]++;
}

void MemoryProfiler::record_deallocation(void* ptr) {
    if (!running_ || !ptr) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = allocations_.find(ptr);
    if (it != allocations_.end()) {
        size_t size = it->second.size;
        std::string allocator = it->second.allocator;

        allocations_.erase(it);

        // 更新统计
        update_stats(size, false);

        // 更新分配器统计
        auto& stats = allocator_stats_[allocator];
        stats.total_freed += size;
        stats.current_usage -= size;
        stats.deallocation_count++;
    }
}

void MemoryProfiler::update_stats(size_t size, bool is_allocation) {
    if (is_allocation) {
        total_allocated_ += size;
        size_t new_usage = current_usage_.fetch_add(size) + size;
        allocation_count_++;

        // 更新峰值
        size_t current_peak = peak_usage_.load();
        while (new_usage > current_peak) {
            if (peak_usage_.compare_exchange_weak(current_peak, new_usage)) {
                break;
            }
        }
    } else {
        total_freed_ += size;
        current_usage_.fetch_sub(size);
        deallocation_count_++;
    }
}

MemoryStats MemoryProfiler::get_stats() const {
    std::lock_guard<std::mutex> lock(mutex_);

    MemoryStats stats;
    stats.total_allocated = total_allocated_;
    stats.total_freed = total_freed_;
    stats.current_usage = current_usage_.load();
    stats.peak_usage = peak_usage_.load();
    stats.allocation_count = allocation_count_.load();
    stats.deallocation_count = deallocation_count_.load();
    stats.size_distribution = size_distribution_;

    return stats;
}

std::vector<MemoryAllocation> MemoryProfiler::get_active_allocations() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<MemoryAllocation> result;
    result.reserve(allocations_.size());

    for (const auto& [ptr, alloc] : allocations_) {
        result.push_back(alloc);
    }

    // 按大小排序
    std::sort(result.begin(), result.end(),
              [](const MemoryAllocation& a, const MemoryAllocation& b) {
                  return a.size > b.size;
              });

    return result;
}

std::vector<MemoryAllocation> MemoryProfiler::detect_leaks() const {
    // 返回所有未释放的分配
    return get_active_allocations();
}

std::map<size_t, uint64_t> MemoryProfiler::get_size_distribution() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return size_distribution_;
}

std::map<std::string, MemoryStats> MemoryProfiler::get_allocator_stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return allocator_stats_;
}

void MemoryProfiler::reset() {
    std::lock_guard<std::mutex> lock(mutex_);

    allocations_.clear();
    size_distribution_.clear();
    allocator_stats_.clear();

    current_usage_ = 0;
    peak_usage_ = 0;
    allocation_count_ = 0;
    deallocation_count_ = 0;
    total_allocated_ = 0;
    total_freed_ = 0;
}

std::vector<std::string> MemoryProfiler::capture_stack_trace() const {
    std::vector<std::string> trace;

#ifdef _WIN32
    const int max_frames = 64;
    void* stack[max_frames];

    HANDLE process = GetCurrentProcess();
    SymInitialize(process, NULL, TRUE);

    WORD frames = CaptureStackBackTrace(0, max_frames, stack, NULL);

    SYMBOL_INFO* symbol = (SYMBOL_INFO*)calloc(sizeof(SYMBOL_INFO) + 256 * sizeof(char), 1);
    symbol->MaxNameLen = 255;
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);

    for (WORD i = 0; i < frames; i++) {
        if (SymFromAddr(process, (DWORD64)stack[i], 0, symbol)) {
            IMAGEHLP_LINE64 line;
            line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

            DWORD displacement;
            if (SymGetLineFromAddr64(process, (DWORD64)stack[i], &displacement, &line)) {
                std::ostringstream oss;
                oss << symbol->Name << " at " << line.FileName << ":" << line.LineNumber;
                trace.push_back(oss.str());
            } else {
                trace.push_back(symbol->Name);
            }
        }
    }

    free(symbol);
    SymCleanup(process);

#else
    const int max_frames = 64;
    void* buffer[max_frames];

    int frames = backtrace(buffer, max_frames);
    char** symbols = backtrace_symbols(buffer, frames);

    for (int i = 0; i < frames; i++) {
        std::string symbol = symbols[i];

        // 尝试解析符号
        size_t start = symbol.find('(');
        size_t end = symbol.find('+', start);

        if (start != std::string::npos && end != std::string::npos) {
            std::string mangled = symbol.substr(start + 1, end - start - 1);

            int status;
            char* demangled = abi::__cxa_demangle(mangled.c_str(), nullptr, nullptr, &status);

            if (status == 0 && demangled) {
                trace.push_back(demangled);
                free(demangled);
            } else {
                trace.push_back(symbol);
            }
        } else {
            trace.push_back(symbol);
        }
    }

    free(symbols);
#endif

    return trace;
}

// MemoryHooks实现
MemoryProfiler* MemoryHooks::profiler_ = nullptr;
std::mutex MemoryHooks::hook_mutex_;

void* (*MemoryHooks::original_malloc_)(size_t) = nullptr;
void (*MemoryHooks::original_free_)(void*) = nullptr;
void* (*MemoryHooks::original_realloc_)(void*, size_t) = nullptr;
void* (*MemoryHooks::original_calloc_)(size_t, size_t) = nullptr;

void MemoryHooks::install(MemoryProfiler* profiler) {
    std::lock_guard<std::mutex> lock(hook_mutex_);
    profiler_ = profiler;

    // 在Windows上，可以使用Detours或其他钩子库
    // 这里是一个简化的实现
}

void MemoryHooks::uninstall() {
    std::lock_guard<std::mutex> lock(hook_mutex_);
    profiler_ = nullptr;
}

void* MemoryHooks::malloc_hook(size_t size) {
    void* ptr = malloc(size);

    if (profiler_ && ptr) {
        profiler_->record_allocation(ptr, size, "malloc");
    }

    return ptr;
}

void MemoryHooks::free_hook(void* ptr) {
    if (profiler_ && ptr) {
        profiler_->record_deallocation(ptr);
    }

    free(ptr);
}

void* MemoryHooks::realloc_hook(void* ptr, size_t size) {
    if (profiler_ && ptr) {
        profiler_->record_deallocation(ptr);
    }

    void* new_ptr = realloc(ptr, size);

    if (profiler_ && new_ptr) {
        profiler_->record_allocation(new_ptr, size, "realloc");
    }

    return new_ptr;
}

void* MemoryHooks::calloc_hook(size_t nmemb, size_t size) {
    void* ptr = calloc(nmemb, size);

    if (profiler_ && ptr) {
        profiler_->record_allocation(ptr, nmemb * size, "calloc");
    }

    return ptr;
}

} // namespace profiler
} // namespace hala
