// tests/test_gpu_device2.cpp - GPU设备发现与能力查询测试
#include "test_framework.h"

#include "hola/gpu/gpu_device2.h"

#include <memory>
#include <string>

using namespace hola;
using namespace hola::gpu;

// ============================================================
// SoftwareDevice 测试
// ============================================================

TEST(gpu2_software_device_is_available) {
    SoftwareDevice dev;
    ASSERT_TRUE(dev.is_available());
    return true;
}

TEST(gpu2_software_device_vendor_is_software) {
    SoftwareDevice dev;
    ASSERT_EQ(dev.capabilities().vendor, GpuVendor::Software);
    return true;
}

TEST(gpu2_software_device_backend_is_none) {
    SoftwareDevice dev;
    ASSERT_EQ(dev.capabilities().backend, GpuBackend::None);
    return true;
}

TEST(gpu2_software_device_name_not_empty) {
    SoftwareDevice dev;
    ASSERT_TRUE(!dev.name().empty());
    ASSERT_TRUE(!dev.capabilities().device_name.empty());
    return true;
}

TEST(gpu2_software_device_has_basic_caps) {
    SoftwareDevice dev;
    auto& c = dev.capabilities();
    ASSERT_TRUE(c.vram_bytes > 0);
    ASSERT_TRUE(c.max_texture_size > 0);
    ASSERT_TRUE(c.max_compute_workgroup_size > 0);
    ASSERT_TRUE(c.supports_fp16);
    ASSERT_TRUE(c.supports_fp64);
    ASSERT_TRUE(c.compute_queue_count >= 1);
    return true;
}

// ============================================================
// GpuDeviceRegistry 测试
// ============================================================

TEST(gpu2_registry_default_has_software_device) {
    auto& reg = GpuDeviceRegistry::instance();
    // 清空后重建以隔离测试
    reg.clear();
    // clear后为空
    ASSERT_EQ(reg.size(), 0);
    // 重新注册一个SoftwareDevice
    auto sw = std::make_shared<SoftwareDevice>();
    auto s = reg.register_device(sw);
    ASSERT_TRUE(s.ok());
    ASSERT_EQ(reg.size(), 1);
    return true;
}

TEST(gpu2_registry_enumerate) {
    auto& reg = GpuDeviceRegistry::instance();
    reg.clear();
    auto sw = std::make_shared<SoftwareDevice>();
    reg.register_device(sw);

    auto devices = reg.enumerate();
    ASSERT_EQ(static_cast<i32>(devices.size()), 1);
    ASSERT_TRUE(devices[0] != nullptr);
    ASSERT_EQ(devices[0]->capabilities().vendor, GpuVendor::Software);
    return true;
}

TEST(gpu2_registry_reject_null) {
    auto& reg = GpuDeviceRegistry::instance();
    auto s = reg.register_device(nullptr);
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(gpu2_registry_reject_duplicate_name) {
    auto& reg = GpuDeviceRegistry::instance();
    reg.clear();
    auto sw1 = std::make_shared<SoftwareDevice>();
    auto sw2 = std::make_shared<SoftwareDevice>();
    auto s1 = reg.register_device(sw1);
    ASSERT_TRUE(s1.ok());
    auto s2 = reg.register_device(sw2);
    ASSERT_TRUE(!s2.ok());
    ASSERT_EQ(s2.code(), StatusCode::AlreadyExists);
    return true;
}

// 自定义测试设备
class FakeNvidiaDevice : public IGpuDevice {
public:
    FakeNvidiaDevice() {
        caps_.device_name = "Fake RTX 5090";
        caps_.vendor = GpuVendor::Nvidia;
        caps_.backend = GpuBackend::Vulkan;
        caps_.vram_bytes = 24LL * 1024 * 1024 * 1024; // 24GB
        caps_.max_texture_size = 32768;
        caps_.max_compute_workgroup_size = 1024;
        caps_.supports_fp16 = true;
        caps_.supports_fp64 = true;
        caps_.supports_raytracing = true;
        caps_.supports_mesh_shaders = true;
        caps_.compute_queue_count = 8;
    }
    const GpuCapabilities& capabilities() const override { return caps_; }
    bool is_available() const override { return true; }
    std::string_view name() const override { return caps_.device_name; }
private:
    GpuCapabilities caps_;
};

TEST(gpu2_registry_find_best_prefers_real_gpu) {
    auto& reg = GpuDeviceRegistry::instance();
    reg.clear();
    auto sw = std::make_shared<SoftwareDevice>();
    auto nv = std::make_shared<FakeNvidiaDevice>();
    reg.register_device(sw);
    reg.register_device(nv);

    auto* best = reg.find_best();
    ASSERT_TRUE(best != nullptr);
    ASSERT_EQ(best->capabilities().vendor, GpuVendor::Nvidia);
    return true;
}

TEST(gpu2_registry_find_by_backend) {
    auto& reg = GpuDeviceRegistry::instance();
    reg.clear();
    auto sw = std::make_shared<SoftwareDevice>();
    auto nv = std::make_shared<FakeNvidiaDevice>();
    reg.register_device(sw);
    reg.register_device(nv);

    auto* vk = reg.find_by_backend(GpuBackend::Vulkan);
    ASSERT_TRUE(vk != nullptr);
    ASSERT_EQ(vk->capabilities().vendor, GpuVendor::Nvidia);

    auto* d3d = reg.find_by_backend(GpuBackend::D3D12);
    ASSERT_TRUE(d3d == nullptr);
    return true;
}

TEST(gpu2_registry_find_best_only_software) {
    auto& reg = GpuDeviceRegistry::instance();
    reg.clear();
    auto sw = std::make_shared<SoftwareDevice>();
    reg.register_device(sw);

    auto* best = reg.find_best();
    ASSERT_TRUE(best != nullptr);
    ASSERT_EQ(best->capabilities().vendor, GpuVendor::Software);
    return true;
}

TEST(gpu2_registry_clear_and_size) {
    auto& reg = GpuDeviceRegistry::instance();
    reg.clear();
    ASSERT_EQ(reg.size(), 0);
    ASSERT_TRUE(reg.enumerate().empty());
    ASSERT_TRUE(reg.find_best() == nullptr);

    reg.register_device(std::make_shared<SoftwareDevice>());
    ASSERT_EQ(reg.size(), 1);
    reg.clear();
    ASSERT_EQ(reg.size(), 0);
    return true;
}
