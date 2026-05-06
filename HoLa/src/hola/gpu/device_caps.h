#pragma once
#include "hola/core/status.h"
#include "hola/gpu/gpu_device.h"

namespace hola {

// Enumerate available GPU devices
Result<std::vector<GpuDeviceInfo>> enumerate_devices();

// Get the best available device
Result<GpuDeviceInfo> get_best_device();

// Get CPU fallback device info
GpuDeviceInfo get_cpu_device();

// Check if GPU acceleration is available
bool is_gpu_available();

// Format VRAM size for display
std::string format_vram(i64 bytes);

} // namespace hola
