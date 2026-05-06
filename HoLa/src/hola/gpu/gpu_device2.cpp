// hola/gpu/gpu_device2.cpp - GPU设备发现与能力查询实现
#include "hola/gpu/gpu_device2.h"

#include <algorithm>

namespace hola::gpu {

// ---- SoftwareDevice ----

SoftwareDevice::SoftwareDevice() {
    caps_.device_name                = "HoLa Software Rasterizer";
    caps_.vendor                     = GpuVendor::Software;
    caps_.backend                    = GpuBackend::None;
    caps_.vram_bytes                 = 512LL * 1024 * 1024;
    caps_.max_texture_size           = 16384;
    caps_.max_compute_workgroup_size = 1024;
    caps_.supports_fp16              = true;
    caps_.supports_fp64              = true;
    caps_.supports_raytracing        = false;
    caps_.supports_mesh_shaders      = false;
    caps_.compute_queue_count        = 1;
}

// ---- GpuDeviceRegistry ----

GpuDeviceRegistry& GpuDeviceRegistry::instance() {
    static GpuDeviceRegistry reg;
    return reg;
}

GpuDeviceRegistry::GpuDeviceRegistry() {
    // 默认注册一个SoftwareDevice
    devices_.push_back(std::make_shared<SoftwareDevice>());
}

Status GpuDeviceRegistry::register_device(std::shared_ptr<IGpuDevice> device) {
    if (!device) {
        return Status::invalid_argument("device is null", "gpu");
    }
    std::lock_guard lock(mutex_);
    // 检查重名
    for (auto& d : devices_) {
        if (d->name() == device->name()) {
            return Status(StatusCode::AlreadyExists,
                          std::string("device already registered: ") + std::string(device->name()),
                          "gpu");
        }
    }
    devices_.push_back(std::move(device));
    return {};
}

std::vector<IGpuDevice*> GpuDeviceRegistry::enumerate() const {
    std::lock_guard lock(mutex_);
    std::vector<IGpuDevice*> result;
    result.reserve(devices_.size());
    for (auto& d : devices_) {
        result.push_back(d.get());
    }
    return result;
}

// 评分函数：vram + 能力加权
static i64 score_device(const IGpuDevice* dev) {
    if (!dev || !dev->is_available()) return -1;
    auto& c = dev->capabilities();
    i64 s = 0;
    // 真实GPU优先于软件设备
    if (c.vendor != GpuVendor::Software) s += 1000000000LL;
    // VRAM（按GB计）
    s += (c.vram_bytes / (1024LL * 1024 * 1024)) * 100;
    // 能力加分
    if (c.supports_fp16)         s += 50;
    if (c.supports_fp64)         s += 30;
    if (c.supports_raytracing)   s += 80;
    if (c.supports_mesh_shaders) s += 40;
    s += c.compute_queue_count * 10;
    s += c.max_texture_size / 1024;
    return s;
}

IGpuDevice* GpuDeviceRegistry::find_best() const {
    std::lock_guard lock(mutex_);
    if (devices_.empty()) return nullptr;

    IGpuDevice* best = nullptr;
    i64 best_score = -1;
    for (auto& d : devices_) {
        i64 sc = score_device(d.get());
        if (sc > best_score) {
            best_score = sc;
            best = d.get();
        }
    }
    return best;
}

IGpuDevice* GpuDeviceRegistry::find_by_backend(GpuBackend backend) const {
    std::lock_guard lock(mutex_);
    for (auto& d : devices_) {
        if (d->capabilities().backend == backend) return d.get();
    }
    return nullptr;
}

i32 GpuDeviceRegistry::size() const {
    std::lock_guard lock(mutex_);
    return static_cast<i32>(devices_.size());
}

void GpuDeviceRegistry::clear() {
    std::lock_guard lock(mutex_);
    devices_.clear();
}

} // namespace hola::gpu
