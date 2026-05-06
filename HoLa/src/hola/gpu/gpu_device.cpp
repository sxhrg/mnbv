// hola/gpu/gpu_device.cpp
#include "hola/gpu/gpu_device.h"
#include "hola/core/logger.h"

#include <algorithm>
#include <string>

#ifdef HOLA_WITH_VULKAN
#include "hola/gpu/vulkan_device.h"
#endif

namespace hola {

namespace {

const char* vendor_name(u32 vendor_id) {
    switch (vendor_id) {
        case 0x10DE: return "NVIDIA";
        case 0x1002:
        case 0x1022: return "AMD";
        case 0x8086: return "Intel";
        case 0x13B5: return "ARM";
        case 0x5143: return "Qualcomm";
        case 0x106B: return "Apple";
        default: return "Unknown";
    }
}

GpuDeviceInfo::Tier tier_from_vram(u64 vram_bytes) {
    constexpr u64 kGiB = 1024ULL * 1024ULL * 1024ULL;
    if (vram_bytes >= 16 * kGiB) return GpuDeviceInfo::Tier::Ultra;
    if (vram_bytes >= 8 * kGiB) return GpuDeviceInfo::Tier::High;
    if (vram_bytes >= 4 * kGiB) return GpuDeviceInfo::Tier::Standard;
    if (vram_bytes >= 1 * kGiB) return GpuDeviceInfo::Tier::Basic;
    return GpuDeviceInfo::Tier::Unsupported;
}

#ifdef HOLA_WITH_VULKAN
std::string format_vulkan_version(u32 version) {
    return std::to_string(VK_VERSION_MAJOR(version))
        + "."
        + std::to_string(VK_VERSION_MINOR(version))
        + "."
        + std::to_string(VK_VERSION_PATCH(version));
}
#endif

} // namespace

std::unique_ptr<GpuDevice> GpuDevice::create(const GpuDeviceRequest& request) {
    switch (request.backend) {
#ifdef HOLA_WITH_VULKAN
        case GpuBackend::Vulkan: {
            auto dev = std::make_unique<VulkanDevice>(request);
            if (dev->vk_device() != VK_NULL_HANDLE) return dev;
            HOLA_ERROR("Vulkan device creation failed");
            return nullptr;
        }
#endif
#ifdef HOLA_WITH_D3D12
        case GpuBackend::D3D12:
            HOLA_INFO("D3D12 backend selected (stub)");
            break;
#endif
#ifdef HOLA_WITH_METAL
        case GpuBackend::Metal:
            HOLA_INFO("Metal backend selected (stub)");
            break;
#endif
        default:
            HOLA_ERROR("Unsupported GPU backend: %d", static_cast<int>(request.backend));
            break;
    }
    return nullptr;
}

std::unique_ptr<GpuDevice> GpuDevice::create(GpuBackend backend) {
    GpuDeviceRequest request;
    request.backend = backend;
    return create(request);
}

std::vector<GpuDeviceInfo> GpuDevice::enumerate() {
    std::vector<GpuDeviceInfo> devices;

#ifdef HOLA_WITH_VULKAN
    // Enumerate Vulkan physical devices
    {
        VkInstance tmp_instance = VK_NULL_HANDLE;
        VkApplicationInfo app_info{};
        app_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app_info.apiVersion = VK_API_VERSION_1_2;
        VkInstanceCreateInfo ci{};
        ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        ci.pApplicationInfo = &app_info;

        if (vkCreateInstance(&ci, nullptr, &tmp_instance) == VK_SUCCESS) {
            uint32_t count = 0;
            vkEnumeratePhysicalDevices(tmp_instance, &count, nullptr);
            std::vector<VkPhysicalDevice> phys(count);
            vkEnumeratePhysicalDevices(tmp_instance, &count, phys.data());

            for (auto& pd : phys) {
                VkPhysicalDeviceProperties props;
                vkGetPhysicalDeviceProperties(pd, &props);
                VkPhysicalDeviceFeatures features;
                vkGetPhysicalDeviceFeatures(pd, &features);

                GpuDeviceInfo info;
                info.name = props.deviceName;
                info.vendor = vendor_name(props.vendorID);
                info.driver_version = format_vulkan_version(props.driverVersion);
                info.api = "Vulkan " + format_vulkan_version(props.apiVersion);
                info.backend = GpuBackend::Vulkan;
                info.max_texture_size = static_cast<i32>(props.limits.maxImageDimension2D);
                info.max_compute_work_group_size =
                    static_cast<i32>(props.limits.maxComputeWorkGroupInvocations);
                info.max_compute_work_groups = static_cast<i32>(std::max({
                    props.limits.maxComputeWorkGroupCount[0],
                    props.limits.maxComputeWorkGroupCount[1],
                    props.limits.maxComputeWorkGroupCount[2],
                }));
                info.supports_f64 = features.shaderFloat64 == VK_TRUE;
                info.supports_bc_compression = features.textureCompressionBC == VK_TRUE;
                info.supports_astc_compression =
                    features.textureCompressionASTC_LDR == VK_TRUE;

                VkPhysicalDeviceMemoryProperties mem;
                vkGetPhysicalDeviceMemoryProperties(pd, &mem);
                info.vram_bytes = 0;
                info.shared_memory_bytes = 0;
                for (uint32_t i = 0; i < mem.memoryHeapCount; i++) {
                    if (mem.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
                        info.vram_bytes = std::max(info.vram_bytes, (u64)mem.memoryHeaps[i].size);
                    } else {
                        info.shared_memory_bytes =
                            std::max(info.shared_memory_bytes, (u64)mem.memoryHeaps[i].size);
                    }
                }
                info.tier = tier_from_vram(info.vram_bytes);

                uint32_t qf_count = 0;
                vkGetPhysicalDeviceQueueFamilyProperties(pd, &qf_count, nullptr);
                std::vector<VkQueueFamilyProperties> qf(qf_count);
                vkGetPhysicalDeviceQueueFamilyProperties(pd, &qf_count, qf.data());
                for (auto& q : qf) {
                    if (q.queueFlags & VK_QUEUE_COMPUTE_BIT) {
                        info.supports_compute = true;
                    }
                    info.compute_units += static_cast<i32>(q.queueCount);
                }

                uint32_t ext_count = 0;
                vkEnumerateDeviceExtensionProperties(pd, nullptr, &ext_count, nullptr);
                std::vector<VkExtensionProperties> exts(ext_count);
                vkEnumerateDeviceExtensionProperties(pd, nullptr, &ext_count, exts.data());
                for (const auto& extension : exts) {
                    const std::string extension_name(extension.extensionName);
                    if (extension_name.find("video_decode") != std::string::npos) {
                        info.supports_video_decode = true;
                    }
                    if (extension_name.find("video_encode") != std::string::npos) {
                        info.supports_video_encode = true;
                    }
                    if (extension_name.find("shader_float16") != std::string::npos) {
                        info.supports_f16 = true;
                    }
                }

                devices.push_back(std::move(info));
            }
            vkDestroyInstance(tmp_instance, nullptr);
        }
    }
#endif

    return devices;
}

} // namespace hola
