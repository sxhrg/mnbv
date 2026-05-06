#include "gpu_profiler.hpp"
#include <algorithm>

#ifdef _WIN32
#include <windows.h>
#endif

// NVML头文件（如果可用）
#ifdef HALA_USE_NVML
#include <nvml.h>
#pragma comment(lib, "nvml.lib")
#endif

namespace hala {
namespace profiler {

GPUProfiler::GPUProfiler()
    : running_(false),
      initialized_(false),
      nvml_handle_(nullptr) {
}

GPUProfiler::~GPUProfiler() {
    if (running_) {
        stop();
    }

#ifdef HALA_USE_NVML
    if (initialized_) {
        nvmlShutdown();
    }
#endif
}

bool GPUProfiler::initialize() {
    if (initialized_) {
        return true;
    }

#ifdef HALA_USE_NVML
    nvmlReturn_t result = nvmlInit();
    if (result != NVML_SUCCESS) {
        return false;
    }

    // 获取设备数量
    unsigned int device_count = 0;
    result = nvmlDeviceGetCount(&device_count);
    if (result != NVML_SUCCESS) {
        nvmlShutdown();
        return false;
    }

    // 获取每个设备的句柄
    device_handles_.resize(device_count);
    devices_.resize(device_count);

    for (unsigned int i = 0; i < device_count; i++) {
        nvmlDevice_t device;
        result = nvmlDeviceGetHandleByIndex(i, &device);
        if (result == NVML_SUCCESS) {
            device_handles_[i] = device;

            // 获取设备信息
            char name[NVML_DEVICE_NAME_BUFFER_SIZE];
            nvmlDeviceGetName(device, name, NVML_DEVICE_NAME_BUFFER_SIZE);
            devices_[i].name = name;

            int major, minor;
            nvmlDeviceGetCudaComputeCapability(device, &major, &minor);
            devices_[i].compute_capability_major = major;
            devices_[i].compute_capability_minor = minor;

            nvmlMemory_t memory;
            nvmlDeviceGetMemoryInfo(device, &memory);
            devices_[i].total_memory = memory.total;

            nvmlDeviceGetMultiprocessorCount(device, &devices_[i].multiprocessor_count);
            nvmlDeviceGetMaxThreadsPerMultiProcessor(device, &devices_[i].max_threads_per_multiprocessor);
        }
    }

    initialized_ = true;
    return true;
#else
    // 没有NVML支持，尝试其他方法
    initialized_ = true;
    return true;
#endif
}

void GPUProfiler::start() {
    if (!initialized_) {
        initialize();
    }

    running_ = true;
    update_metrics();
}

void GPUProfiler::stop() {
    running_ = false;
    update_metrics();
}

void GPUProfiler::mark_event(const std::string& name) {
    if (!running_) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    EventTimestamp event;
    event.name = name;
    event.timestamp = std::chrono::high_resolution_clock::now();
    event.is_start = false;

    events_.push_back(event);
}

void GPUProfiler::begin_range(const std::string& name) {
    if (!running_) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    EventTimestamp event;
    event.name = name;
    event.timestamp = std::chrono::high_resolution_clock::now();
    event.is_start = true;

    events_.push_back(event);
    range_stack_.push_back(name);
}

void GPUProfiler::end_range() {
    if (!running_ || range_stack_.empty()) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    std::string name = range_stack_.back();
    range_stack_.pop_back();

    EventTimestamp event;
    event.name = name;
    event.timestamp = std::chrono::high_resolution_clock::now();
    event.is_start = false;

    events_.push_back(event);

    // 计算范围时间
    auto it = std::find_if(events_.rbegin(), events_.rend(),
                          [&name](const EventTimestamp& e) {
                              return e.name == name && e.is_start;
                          });

    if (it != events_.rend()) {
        auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(
            event.timestamp - it->timestamp
        );
        kernel_times_[name] += duration;
    }
}

void GPUProfiler::update_metrics() {
    std::lock_guard<std::mutex> lock(mutex_);

#ifdef HALA_USE_NVML
    metrics_.clear();
    metrics_.resize(device_handles_.size());

    for (size_t i = 0; i < device_handles_.size(); i++) {
        nvmlDevice_t device = (nvmlDevice_t)device_handles_[i];
        GPUMetrics& metrics = metrics_[i];

        metrics.device_name = devices_[i].name;

        // 获取GPU利用率
        nvmlUtilization_t utilization;
        if (nvmlDeviceGetUtilizationRates(device, &utilization) == NVML_SUCCESS) {
            metrics.utilization = utilization.gpu;
            metrics.memory_utilization = utilization.memory;
        }

        // 获取内存信息
        nvmlMemory_t memory;
        if (nvmlDeviceGetMemoryInfo(device, &memory) == NVML_SUCCESS) {
            metrics.memory_used = memory.used;
            metrics.memory_total = memory.total;
        }

        // 获取温度
        unsigned int temp;
        if (nvmlDeviceGetTemperature(device, NVML_TEMPERATURE_GPU, &temp) == NVML_SUCCESS) {
            metrics.temperature = temp;
        }

        // 获取功耗
        unsigned int power;
        if (nvmlDeviceGetPowerUsage(device, &power) == NVML_SUCCESS) {
            metrics.power_usage = power / 1000.0; // 转换为瓦特
        }
    }
#else
    // 使用Windows性能计数器或其他方法
    query_nvidia_gpu();
    query_amd_gpu();
    query_intel_gpu();
#endif
}

void GPUProfiler::query_nvidia_gpu() {
    // 通过WMI或其他Windows API查询NVIDIA GPU
    // 这是一个简化的实现
}

void GPUProfiler::query_amd_gpu() {
    // 通过ADL查询AMD GPU
}

void GPUProfiler::query_intel_gpu() {
    // 查询Intel GPU
}

std::vector<GPUMetrics> GPUProfiler::get_metrics() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return metrics_;
}

std::vector<GPUProfiler::DeviceInfo> GPUProfiler::get_device_info() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return devices_;
}

void GPUProfiler::synchronize() {
#ifdef __CUDACC__
    cudaDeviceSynchronize();
#endif
}

std::chrono::nanoseconds GPUProfiler::get_kernel_time(const std::string& kernel_name) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = kernel_times_.find(kernel_name);
    if (it != kernel_times_.end()) {
        return it->second;
    }

    return std::chrono::nanoseconds(0);
}

std::chrono::nanoseconds GPUProfiler::get_memory_transfer_time() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::chrono::nanoseconds total(0);

    // 累加所有内存传输相关的事件时间
    for (const auto& [name, time] : kernel_times_) {
        if (name.find("memcpy") != std::string::npos ||
            name.find("transfer") != std::string::npos) {
            total += time;
        }
    }

    return total;
}

void GPUProfiler::reset() {
    std::lock_guard<std::mutex> lock(mutex_);

    events_.clear();
    range_stack_.clear();
    kernel_times_.clear();
    metrics_.clear();
}

} // namespace profiler
} // namespace hala
