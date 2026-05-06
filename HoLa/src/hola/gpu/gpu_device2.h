// hola/gpu/gpu_device2.h - GPU设备发现与能力查询抽象
// 家族13"渲染与GPU抽象库"奠基组件A
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace hola::gpu {

// GPU厂商
enum class GpuVendor : i32 {
    Unknown = 0,
    Nvidia,
    AMD,
    Intel,
    Apple,
    Software,
};

// GPU能力描述
struct GpuCapabilities {
    std::string device_name;
    GpuVendor   vendor              = GpuVendor::Unknown;
    GpuBackend  backend             = GpuBackend::None;
    i64         vram_bytes          = 0;
    i32         max_texture_size    = 0;
    i32         max_compute_workgroup_size = 0;
    bool        supports_fp16       = false;
    bool        supports_fp64       = false;
    bool        supports_raytracing = false;
    bool        supports_mesh_shaders = false;
    i32         compute_queue_count = 0;
};

// GPU设备虚基类
class IGpuDevice {
public:
    virtual ~IGpuDevice() = default;
    virtual const GpuCapabilities& capabilities() const = 0;
    virtual bool is_available() const = 0;
    virtual std::string_view name() const = 0;
};

// 软件模拟设备（测试和低配回退）
class SoftwareDevice final : public IGpuDevice {
public:
    SoftwareDevice();

    const GpuCapabilities& capabilities() const override { return caps_; }
    bool is_available() const override { return true; }
    std::string_view name() const override { return caps_.device_name; }

private:
    GpuCapabilities caps_;
};

// GPU设备注册表（单例）
class GpuDeviceRegistry {
public:
    static GpuDeviceRegistry& instance();

    Status register_device(std::shared_ptr<IGpuDevice> device);
    std::vector<IGpuDevice*> enumerate() const;
    IGpuDevice* find_best() const;
    IGpuDevice* find_by_backend(GpuBackend backend) const;
    i32 size() const;
    void clear();

private:
    GpuDeviceRegistry();
    GpuDeviceRegistry(const GpuDeviceRegistry&) = delete;
    GpuDeviceRegistry& operator=(const GpuDeviceRegistry&) = delete;

    mutable std::mutex mutex_;
    std::vector<std::shared_ptr<IGpuDevice>> devices_;
};

} // namespace hola::gpu
