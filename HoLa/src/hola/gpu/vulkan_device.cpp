// hola/gpu/vulkan_device.cpp - Vulkan backend implementation
#include "hola/gpu/vulkan_device.h"
#include "hola/core/logger.h"

#ifdef HOLA_WITH_VULKAN

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <optional>
#include <utility>

#ifdef HOLA_WITH_SHADERC
#include <shaderc/shaderc.hpp>
#endif

namespace hola {

static VKAPI_ATTR VkBool32 VKAPI_CALL vk_debug_callback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT /*type*/,
    const VkDebugUtilsMessengerCallbackDataEXT* data,
    void* /*user_data*/)
{
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        HOLA_ERROR("[Vulkan] %s", data->pMessage);
    } else if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        HOLA_WARN("[Vulkan] %s", data->pMessage);
    } else {
        HOLA_DEBUG("[Vulkan] %s", data->pMessage);
    }
    return VK_FALSE;
}

static VkResult create_debug_utils_messenger(VkInstance instance,
    const VkDebugUtilsMessengerCreateInfoEXT* ci, const VkAllocationCallbacks* a,
    VkDebugUtilsMessengerEXT* m) {
    auto fn = (PFN_vkCreateDebugUtilsMessengerEXT)
        vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT");
    return fn ? fn(instance, ci, a, m) : VK_ERROR_EXTENSION_NOT_PRESENT;
}

static void destroy_debug_utils_messenger(VkInstance instance,
    VkDebugUtilsMessengerEXT m, const VkAllocationCallbacks* a) {
    auto fn = (PFN_vkDestroyDebugUtilsMessengerEXT)
        vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT");
    if (fn) fn(instance, m, a);
}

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

std::string format_vulkan_version(u32 version) {
    return std::to_string(VK_VERSION_MAJOR(version))
        + "."
        + std::to_string(VK_VERSION_MINOR(version))
        + "."
        + std::to_string(VK_VERSION_PATCH(version));
}

struct VulkanPhysicalDeviceCandidate {
    VkPhysicalDevice device = VK_NULL_HANDLE;
    VkPhysicalDeviceType type = VK_PHYSICAL_DEVICE_TYPE_OTHER;
    u32 queue_family = 0;
    GpuDeviceInfo info;
};

bool request_has_identity_hint(const GpuDeviceRequest& request) {
    return !request.device_name.empty() || request.device_vram_bytes > 0;
}

bool populate_candidate(VkPhysicalDevice device, VulkanPhysicalDeviceCandidate* candidate) {
    if (!candidate) {
        return false;
    }

    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(device, &props);
    VkPhysicalDeviceFeatures features;
    vkGetPhysicalDeviceFeatures(device, &features);

    candidate->device = device;
    candidate->type = props.deviceType;
    candidate->info.name = props.deviceName;
    candidate->info.vendor = vendor_name(props.vendorID);
    candidate->info.driver_version = format_vulkan_version(props.driverVersion);
    candidate->info.api = "Vulkan " + format_vulkan_version(props.apiVersion);
    candidate->info.backend = GpuBackend::Vulkan;
    candidate->info.max_texture_size = static_cast<i32>(props.limits.maxImageDimension2D);
    candidate->info.max_compute_work_group_size =
        static_cast<i32>(props.limits.maxComputeWorkGroupInvocations);
    candidate->info.max_compute_work_groups = static_cast<i32>(std::max({
        props.limits.maxComputeWorkGroupCount[0],
        props.limits.maxComputeWorkGroupCount[1],
        props.limits.maxComputeWorkGroupCount[2],
    }));
    candidate->info.supports_f64 = features.shaderFloat64 == VK_TRUE;
    candidate->info.supports_bc_compression = features.textureCompressionBC == VK_TRUE;
    candidate->info.supports_astc_compression =
        features.textureCompressionASTC_LDR == VK_TRUE;

    VkPhysicalDeviceMemoryProperties mem_props;
    vkGetPhysicalDeviceMemoryProperties(device, &mem_props);
    candidate->info.vram_bytes = 0;
    candidate->info.shared_memory_bytes = 0;
    for (uint32_t i = 0; i < mem_props.memoryHeapCount; i++) {
        if (mem_props.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
            candidate->info.vram_bytes =
                std::max(candidate->info.vram_bytes, static_cast<u64>(mem_props.memoryHeaps[i].size));
        } else {
            candidate->info.shared_memory_bytes = std::max(
                candidate->info.shared_memory_bytes,
                static_cast<u64>(mem_props.memoryHeaps[i].size));
        }
    }
    candidate->info.tier = tier_from_vram(candidate->info.vram_bytes);

    uint32_t qf_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &qf_count, nullptr);
    std::vector<VkQueueFamilyProperties> qf_props(qf_count);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &qf_count, qf_props.data());

    bool has_graphics_queue = false;
    candidate->queue_family = 0;
    candidate->info.supports_compute = false;
    candidate->info.compute_units = 0;
    for (uint32_t i = 0; i < qf_count; i++) {
        if (qf_props[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            candidate->queue_family = i;
            candidate->info.supports_compute =
                (qf_props[i].queueFlags & VK_QUEUE_COMPUTE_BIT) != 0;
            candidate->info.compute_units = static_cast<i32>(qf_props[i].queueCount);
            has_graphics_queue = true;
            break;
        }
    }
    if (!has_graphics_queue) {
        return false;
    }

    uint32_t ext_count = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &ext_count, nullptr);
    std::vector<VkExtensionProperties> exts(ext_count);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &ext_count, exts.data());
    for (const auto& extension : exts) {
        const std::string extension_name(extension.extensionName);
        if (extension_name.find("video_decode") != std::string::npos) {
            candidate->info.supports_video_decode = true;
        }
        if (extension_name.find("video_encode") != std::string::npos) {
            candidate->info.supports_video_encode = true;
        }
        if (extension_name.find("shader_float16") != std::string::npos) {
            candidate->info.supports_f16 = true;
        }
    }

    return true;
}

i64 candidate_score(
    const VulkanPhysicalDeviceCandidate& candidate,
    const GpuDeviceRequest& request) {
    const bool name_matches =
        request.device_name.empty() || candidate.info.name == request.device_name;
    const bool vram_matches =
        request.device_vram_bytes == 0 || candidate.info.vram_bytes == request.device_vram_bytes;

    if (request.strict_identity_match && (!name_matches || !vram_matches)) {
        return std::numeric_limits<i64>::min();
    }

    i64 score = 0;
    if (!request.device_name.empty()) {
        score += name_matches ? 1'000'000'000'000LL : -1'000'000'000LL;
    }
    if (request.device_vram_bytes > 0) {
        score += vram_matches ? 100'000'000'000LL : -100'000'000LL;
    }

    if (candidate.type == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
        score += 10'000'000LL;
    } else if (candidate.type == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
        score += 5'000'000LL;
    }

    score += static_cast<i64>(candidate.info.tier) * 1'000'000LL;
    score += static_cast<i64>(std::min<u64>(
        candidate.info.vram_bytes / (1024ULL * 1024ULL),
        1'000'000ULL));
    score += candidate.info.supports_compute ? 100'000LL : 0;
    score += candidate.info.compute_units;
    return score;
}

// ============================================================================
// VulkanTexture
// ============================================================================

VulkanTexture::VulkanTexture(VkDevice device, VkPhysicalDevice phys_device,
                             VkCommandPool cmd_pool, VkQueue queue,
                             i32 w, i32 h, PixelFormat fmt)
    : device_(device), phys_device_(phys_device),
      cmd_pool_(cmd_pool), queue_(queue),
      width_(w), height_(h), format_(fmt)
{
    switch (fmt) {
        case PixelFormat::RGBA8:   vk_format_ = VK_FORMAT_R8G8B8A8_UNORM; break;
        case PixelFormat::BGRA8:   vk_format_ = VK_FORMAT_B8G8R8A8_UNORM; break;
        case PixelFormat::RGB8:    vk_format_ = VK_FORMAT_R8G8B8_UNORM; break;
        case PixelFormat::RGBA16F: vk_format_ = VK_FORMAT_R16G16B16A16_SFLOAT; break;
        case PixelFormat::RGB16F:  vk_format_ = VK_FORMAT_R16G16B16_SFLOAT; break;
        case PixelFormat::RGBA32F: vk_format_ = VK_FORMAT_R32G32B32A32_SFLOAT; break;
        case PixelFormat::RGB32F:  vk_format_ = VK_FORMAT_R32G32B32_SFLOAT; break;
        case PixelFormat::R32F:    vk_format_ = VK_FORMAT_R32_SFLOAT; break;
        case PixelFormat::Alpha8:  vk_format_ = VK_FORMAT_R8_UNORM; break;
        case PixelFormat::Alpha16F:vk_format_ = VK_FORMAT_R16_SFLOAT; break;
        case PixelFormat::NV12:    vk_format_ = VK_FORMAT_G8_B8R8_2PLANE_420_UNORM; break;
        default:                   vk_format_ = VK_FORMAT_R8G8B8A8_UNORM; break;
    }
    if (!create_image()) {
        HOLA_ERROR("VulkanTexture: create_image failed %dx%d", w, h);
    }
}

VulkanTexture::~VulkanTexture() {
    if (device_ == VK_NULL_HANDLE) return;
    vkDeviceWaitIdle(device_);
    if (sampler_ != VK_NULL_HANDLE) vkDestroySampler(device_, sampler_, nullptr);
    if (view_    != VK_NULL_HANDLE) vkDestroyImageView(device_, view_, nullptr);
    if (memory_  != VK_NULL_HANDLE) vkFreeMemory(device_, memory_, nullptr);
    if (image_   != VK_NULL_HANDLE) vkDestroyImage(device_, image_, nullptr);
}

bool VulkanTexture::create_image() {
    VkImageCreateInfo ii{};
    ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ii.imageType = VK_IMAGE_TYPE_2D;
    ii.format = vk_format_;
    ii.extent = { static_cast<uint32_t>(width_), static_cast<uint32_t>(height_), 1 };
    ii.mipLevels = 1; ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.tiling = VK_IMAGE_TILING_OPTIMAL;
    ii.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT
             | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    ii.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vkCreateImage(device_, &ii, nullptr, &image_) != VK_SUCCESS) {
        HOLA_ERROR("VulkanTexture: vkCreateImage failed"); return false;
    }

    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(device_, image_, &mr);
    VkMemoryAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = find_memory_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (vkAllocateMemory(device_, &ai, nullptr, &memory_) != VK_SUCCESS) {
        HOLA_ERROR("VulkanTexture: vkAllocateMemory failed"); return false;
    }
    vkBindImageMemory(device_, image_, memory_, 0);

    VkImageViewCreateInfo vi{};
    vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vi.image = image_;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = vk_format_;
    vi.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    if (vkCreateImageView(device_, &vi, nullptr, &view_) != VK_SUCCESS) {
        HOLA_ERROR("VulkanTexture: vkCreateImageView failed"); return false;
    }

    VkSamplerCreateInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    si.magFilter = VK_FILTER_LINEAR; si.minFilter = VK_FILTER_LINEAR;
    si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.maxAnisotropy = 1.0f; si.maxLod = 1.0f;
    si.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
    if (vkCreateSampler(device_, &si, nullptr, &sampler_) != VK_SUCCESS) {
        HOLA_ERROR("VulkanTexture: vkCreateSampler failed"); return false;
    }
    layout_ = VK_IMAGE_LAYOUT_UNDEFINED;
    return true;
}

u32 VulkanTexture::find_memory_type(u32 type_filter, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(phys_device_, &mp);
    for (u32 i = 0; i < mp.memoryTypeCount; i++) {
        if ((type_filter & (1 << i)) && (mp.memoryTypes[i].propertyFlags & props) == props)
            return i;
    }
    HOLA_ERROR("VulkanTexture: no suitable memory type");
    return 0;
}

VkCommandBuffer VulkanTexture::begin_single_command() {
    VkCommandBufferAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    ai.commandPool = cmd_pool_;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = 1;
    VkCommandBuffer cmd;
    vkAllocateCommandBuffers(device_, &ai, &cmd);
    VkCommandBufferBeginInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd, &bi);
    return cmd;
}

void VulkanTexture::end_single_command(VkCommandBuffer cmd) {
    vkEndCommandBuffer(cmd);
    VkSubmitInfo si{}; si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1; si.pCommandBuffers = &cmd;
    vkQueueSubmit(queue_, 1, &si, VK_NULL_HANDLE);
    vkQueueWaitIdle(queue_);
    vkFreeCommandBuffers(device_, cmd_pool_, 1, &cmd);
}

void VulkanTexture::transition_layout(VkCommandBuffer cmd, VkImageLayout new_layout) {
    if (layout_ == new_layout) return;
    VkImageMemoryBarrier b{};
    b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b.oldLayout = layout_; b.newLayout = new_layout;
    b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = image_;
    b.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    VkPipelineStageFlags ss = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkPipelineStageFlags ds = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    switch (layout_) {
        case VK_IMAGE_LAYOUT_UNDEFINED: b.srcAccessMask = 0; ss = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT; break;
        case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL: b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; ss = VK_PIPELINE_STAGE_TRANSFER_BIT; break;
        case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL: b.srcAccessMask = VK_ACCESS_SHADER_READ_BIT; ss = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT; break;
        case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL: b.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; ss = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; break;
        default: b.srcAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT; break;
    }
    switch (new_layout) {
        case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL: b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; ds = VK_PIPELINE_STAGE_TRANSFER_BIT; break;
        case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL: b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT; ds = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT; break;
        case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL: b.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; ds = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; break;
        default: b.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT; break;
    }
    vkCmdPipelineBarrier(cmd, ss, ds, 0, 0, nullptr, 0, nullptr, 1, &b);
    layout_ = new_layout;
}

bool VulkanTexture::upload(const u8* data, size_t size) {
    // Create staging buffer
    VkBufferCreateInfo bi{}; bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bi.size = size; bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer staging = VK_NULL_HANDLE;
    VkDeviceMemory staging_mem = VK_NULL_HANDLE;
    if (vkCreateBuffer(device_, &bi, nullptr, &staging) != VK_SUCCESS) {
        HOLA_ERROR("VulkanTexture::upload: vkCreateBuffer failed"); return false;
    }
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(device_, staging, &mr);
    VkMemoryAllocateInfo ai{}; ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = find_memory_type(mr.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (vkAllocateMemory(device_, &ai, nullptr, &staging_mem) != VK_SUCCESS) {
        vkDestroyBuffer(device_, staging, nullptr);
        HOLA_ERROR("VulkanTexture::upload: alloc failed"); return false;
    }
    vkBindBufferMemory(device_, staging, staging_mem, 0);
    void* mapped = nullptr;
    vkMapMemory(device_, staging_mem, 0, size, 0, &mapped);
    std::memcpy(mapped, data, size);
    vkUnmapMemory(device_, staging_mem);

    auto cmd = begin_single_command();
    transition_layout(cmd, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy region{};
    region.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    region.imageExtent = { static_cast<uint32_t>(width_), static_cast<uint32_t>(height_), 1 };
    vkCmdCopyBufferToImage(cmd, staging, image_, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    transition_layout(cmd, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    end_single_command(cmd);

    vkFreeMemory(device_, staging_mem, nullptr);
    vkDestroyBuffer(device_, staging, nullptr);
    return true;
}

bool VulkanTexture::download(u8* data, size_t size) {
    VkBufferCreateInfo bi{}; bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bi.size = size; bi.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer staging = VK_NULL_HANDLE;
    VkDeviceMemory staging_mem = VK_NULL_HANDLE;
    if (vkCreateBuffer(device_, &bi, nullptr, &staging) != VK_SUCCESS) {
        HOLA_ERROR("VulkanTexture::download: vkCreateBuffer failed"); return false;
    }
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(device_, staging, &mr);
    VkMemoryAllocateInfo ai{}; ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = find_memory_type(mr.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (vkAllocateMemory(device_, &ai, nullptr, &staging_mem) != VK_SUCCESS) {
        vkDestroyBuffer(device_, staging, nullptr);
        HOLA_ERROR("VulkanTexture::download: alloc failed"); return false;
    }
    vkBindBufferMemory(device_, staging, staging_mem, 0);

    auto cmd = begin_single_command();
    transition_layout(cmd, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy region{};
    region.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    region.imageExtent = { static_cast<uint32_t>(width_), static_cast<uint32_t>(height_), 1 };
    vkCmdCopyImageToBuffer(cmd, image_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, staging, 1, &region);
    end_single_command(cmd);

    void* mapped = nullptr;
    vkMapMemory(device_, staging_mem, 0, size, 0, &mapped);
    std::memcpy(data, mapped, size);
    vkUnmapMemory(device_, staging_mem);

    vkFreeMemory(device_, staging_mem, nullptr);
    vkDestroyBuffer(device_, staging, nullptr);
    return true;
}

// ============================================================================
// VulkanShader
// ============================================================================

VulkanShader::VulkanShader(VkDevice device, const std::string& name,
                           VkShaderModule vert, VkShaderModule frag,
                           VkPipelineLayout layout, VkPipeline pipeline,
                           VkDescriptorSetLayout desc_layout, VkDescriptorPool desc_pool)
    : device_(device), name_(name), vert_module_(vert), frag_module_(frag),
      layout_(layout), pipeline_(pipeline), desc_layout_(desc_layout), desc_pool_(desc_pool)
{
    // Allocate one descriptor set from the pool
    VkDescriptorSetAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    ai.descriptorPool = desc_pool_;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &desc_layout_;
    vkAllocateDescriptorSets(device_, &ai, &desc_set_);
}

VulkanShader::~VulkanShader() {
    if (device_ == VK_NULL_HANDLE) return;
    vkDeviceWaitIdle(device_);
    if (pipeline_    != VK_NULL_HANDLE) vkDestroyPipeline(device_, pipeline_, nullptr);
    if (layout_      != VK_NULL_HANDLE) vkDestroyPipelineLayout(device_, layout_, nullptr);
    if (desc_pool_   != VK_NULL_HANDLE) vkDestroyDescriptorPool(device_, desc_pool_, nullptr);
    if (desc_layout_ != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(device_, desc_layout_, nullptr);
    if (vert_module_ != VK_NULL_HANDLE) vkDestroyShaderModule(device_, vert_module_, nullptr);
    if (frag_module_ != VK_NULL_HANDLE) vkDestroyShaderModule(device_, frag_module_, nullptr);
}

void VulkanShader::set_int(const std::string& /*n*/, i32 value) {
    if (push_offset_ + sizeof(i32) <= sizeof(push_data_)) {
        std::memcpy(push_data_ + push_offset_, &value, sizeof(i32));
        push_offset_ += sizeof(i32);
    }
}

void VulkanShader::set_float(const std::string& /*n*/, f32 value) {
    if (push_offset_ + sizeof(f32) <= sizeof(push_data_)) {
        std::memcpy(push_data_ + push_offset_, &value, sizeof(f32));
        push_offset_ += sizeof(f32);
    }
}

void VulkanShader::set_vec2(const std::string& /*n*/, f32 x, f32 y) {
    f32 v[2] = { x, y };
    if (push_offset_ + sizeof(v) <= sizeof(push_data_)) {
        std::memcpy(push_data_ + push_offset_, v, sizeof(v));
        push_offset_ += sizeof(v);
    }
}

void VulkanShader::set_vec4(const std::string& /*n*/, f32 x, f32 y, f32 z, f32 w) {
    f32 v[4] = { x, y, z, w };
    if (push_offset_ + sizeof(v) <= sizeof(push_data_)) {
        std::memcpy(push_data_ + push_offset_, v, sizeof(v));
        push_offset_ += sizeof(v);
    }
}

void VulkanShader::set_mat4(const std::string& /*n*/, const f32* data) {
    constexpr size_t sz = 16 * sizeof(f32);
    if (push_offset_ + sz <= sizeof(push_data_)) {
        std::memcpy(push_data_ + push_offset_, data, sz);
        push_offset_ += sz;
    }
}

void VulkanShader::set_texture(const std::string& /*n*/, GpuTexturePtr tex, i32 unit) {
    auto vt = std::dynamic_pointer_cast<VulkanTexture>(tex);
    if (!vt) return;
    VkDescriptorImageInfo img_info{};
    img_info.sampler = vt->vk_sampler();
    img_info.imageView = vt->vk_image_view();
    img_info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet wd{};
    wd.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    wd.dstSet = desc_set_;
    wd.dstBinding = static_cast<uint32_t>(unit);
    wd.dstArrayElement = 0;
    wd.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    wd.descriptorCount = 1;
    wd.pImageInfo = &img_info;
    vkUpdateDescriptorSets(device_, 1, &wd, 0, nullptr);
}

// ============================================================================
// VulkanFramebuffer
// ============================================================================

VulkanFramebuffer::VulkanFramebuffer(VkDevice device, VkPhysicalDevice phys_device,
                                     VkCommandPool cmd_pool, VkQueue queue,
                                     i32 w, i32 h, PixelFormat fmt, VkRenderPass render_pass)
    : device_(device), width_(w), height_(h), render_pass_(render_pass)
{
    color_tex_ = std::make_shared<VulkanTexture>(device, phys_device, cmd_pool, queue, w, h, fmt);
    auto vt = std::static_pointer_cast<VulkanTexture>(color_tex_);

    VkFramebufferCreateInfo fi{};
    fi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fi.renderPass = render_pass_;
    VkImageView attachments[] = { vt->vk_image_view() };
    fi.attachmentCount = 1;
    fi.pAttachments = attachments;
    fi.width = static_cast<uint32_t>(w);
    fi.height = static_cast<uint32_t>(h);
    fi.layers = 1;
    if (vkCreateFramebuffer(device_, &fi, nullptr, &framebuffer_) != VK_SUCCESS) {
        HOLA_ERROR("VulkanFramebuffer: vkCreateFramebuffer failed");
    }
}

VulkanFramebuffer::~VulkanFramebuffer() {
    if (device_ == VK_NULL_HANDLE) return;
    vkDeviceWaitIdle(device_);
    if (framebuffer_ != VK_NULL_HANDLE) vkDestroyFramebuffer(device_, framebuffer_, nullptr);
}

GpuTexturePtr VulkanFramebuffer::color_attachment(i32 /*index*/) const {
    return color_tex_;
}

// ============================================================================
// VulkanCommandBuffer
// ============================================================================

VulkanCommandBuffer::VulkanCommandBuffer(VkDevice device, VkCommandPool pool, VkQueue queue)
    : device_(device), pool_(pool), queue_(queue)
{
    VkCommandBufferAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    ai.commandPool = pool_;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = 1;
    vkAllocateCommandBuffers(device_, &ai, &cmd_);

    VkFenceCreateInfo fi{};
    fi.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fi.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    vkCreateFence(device_, &fi, nullptr, &fence_);
}

VulkanCommandBuffer::~VulkanCommandBuffer() {
    if (device_ == VK_NULL_HANDLE) return;
    vkDeviceWaitIdle(device_);
    if (fence_ != VK_NULL_HANDLE) vkDestroyFence(device_, fence_, nullptr);
    if (cmd_   != VK_NULL_HANDLE) vkFreeCommandBuffers(device_, pool_, 1, &cmd_);
}

void VulkanCommandBuffer::begin() {
    vkWaitForFences(device_, 1, &fence_, VK_TRUE, UINT64_MAX);
    vkResetFences(device_, 1, &fence_);
    vkResetCommandBuffer(cmd_, 0);
    VkCommandBufferBeginInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd_, &bi);
}

void VulkanCommandBuffer::end() {
    vkEndCommandBuffer(cmd_);
}

void VulkanCommandBuffer::draw_fullscreen(GpuShaderPtr shader, GpuFramebufferPtr target) {
    auto vs = std::dynamic_pointer_cast<VulkanShader>(shader);
    auto vf = std::dynamic_pointer_cast<VulkanFramebuffer>(target);
    if (!vs || !vf) return;

    auto color_tex = std::dynamic_pointer_cast<VulkanTexture>(vf->color_attachment(0));
    if (color_tex) color_tex->transition_layout(cmd_, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

    VkRenderPassBeginInfo rp{};
    rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rp.renderPass = vf->vk_render_pass();
    rp.framebuffer = vf->vk_framebuffer();
    rp.renderArea.extent = { static_cast<uint32_t>(vf->width()), static_cast<uint32_t>(vf->height()) };
    VkClearValue clear{}; clear.color = {{0.0f, 0.0f, 0.0f, 1.0f}};
    rp.clearValueCount = 1; rp.pClearValues = &clear;
    vkCmdBeginRenderPass(cmd_, &rp, VK_SUBPASS_CONTENTS_INLINE);

    vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, vs->vk_pipeline());
    if (vs->push_size() > 0) {
        vkCmdPushConstants(cmd_, vs->vk_pipeline_layout(), VK_SHADER_STAGE_ALL, 0,
                           static_cast<uint32_t>(vs->push_size()), vs->push_data());
    }
    VkDescriptorSet ds = vs->vk_descriptor_set();
    if (ds != VK_NULL_HANDLE) {
        vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                vs->vk_pipeline_layout(), 0, 1, &ds, 0, nullptr);
    }

    VkViewport vp{}; vp.width = (float)vf->width(); vp.height = (float)vf->height();
    vp.maxDepth = 1.0f;
    vkCmdSetViewport(cmd_, 0, 1, &vp);
    VkRect2D sc{}; sc.extent = { static_cast<uint32_t>(vf->width()), static_cast<uint32_t>(vf->height()) };
    vkCmdSetScissor(cmd_, 0, 1, &sc);

    vkCmdDraw(cmd_, 3, 1, 0, 0);  // fullscreen triangle
    vkCmdEndRenderPass(cmd_);

    if (color_tex) color_tex->transition_layout(cmd_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void VulkanCommandBuffer::blit(GpuTexturePtr src, GpuTexturePtr dst) {
    auto vs = std::dynamic_pointer_cast<VulkanTexture>(src);
    auto vd = std::dynamic_pointer_cast<VulkanTexture>(dst);
    if (!vs || !vd) return;

    vs->transition_layout(cmd_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    vd->transition_layout(cmd_, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

    VkImageBlit region{};
    region.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    region.srcOffsets[1] = { vs->width(), vs->height(), 1 };
    region.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    region.dstOffsets[1] = { vd->width(), vd->height(), 1 };
    vkCmdBlitImage(cmd_, vs->vk_image(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                   vd->vk_image(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                   1, &region, VK_FILTER_LINEAR);

    vs->transition_layout(cmd_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    vd->transition_layout(cmd_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void VulkanCommandBuffer::submit_and_wait() {
    VkSubmitInfo si{}; si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1; si.pCommandBuffers = &cmd_;
    vkQueueSubmit(queue_, 1, &si, fence_);
    vkWaitForFences(device_, 1, &fence_, VK_TRUE, UINT64_MAX);
}

// ============================================================================
// VulkanDevice
// ============================================================================

VulkanDevice::VulkanDevice(GpuDeviceRequest request)
    : request_(std::move(request)) {
    request_.backend = GpuBackend::Vulkan;
    valid_ = init_instance() && pick_physical_device() && init_device() && init_command_pool();
    if (valid_) {
        HOLA_INFO("VulkanDevice: initialized [%s]", info_.name.c_str());
    } else {
        HOLA_ERROR("VulkanDevice: initialization failed");
    }
}

VulkanDevice::~VulkanDevice() {
    if (device_ != VK_NULL_HANDLE) vkDeviceWaitIdle(device_);
    for (auto& [fmt, rp] : render_pass_cache_) {
        if (rp != VK_NULL_HANDLE) vkDestroyRenderPass(device_, rp, nullptr);
    }
    if (command_pool_     != VK_NULL_HANDLE) vkDestroyCommandPool(device_, command_pool_, nullptr);
    if (device_           != VK_NULL_HANDLE) vkDestroyDevice(device_, nullptr);
    if (debug_messenger_  != VK_NULL_HANDLE) destroy_debug_utils_messenger(instance_, debug_messenger_, nullptr);
    if (instance_         != VK_NULL_HANDLE) vkDestroyInstance(instance_, nullptr);
}

GpuDeviceInfo VulkanDevice::info() const { return info_; }
void VulkanDevice::wait_idle() { if (device_ != VK_NULL_HANDLE) vkDeviceWaitIdle(device_); }

bool VulkanDevice::init_instance() {
    VkApplicationInfo app_info{};
    app_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app_info.pApplicationName = "Hola";
    app_info.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    app_info.pEngineName = "Hola";
    app_info.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    app_info.apiVersion = VK_API_VERSION_1_2;

    std::vector<const char*> extensions;
    std::vector<const char*> layers;

#ifndef NDEBUG
    extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    layers.push_back("VK_LAYER_KHRONOS_validation");
#endif

    VkInstanceCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ci.pApplicationInfo = &app_info;
    ci.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    ci.ppEnabledExtensionNames = extensions.data();
    ci.enabledLayerCount = static_cast<uint32_t>(layers.size());
    ci.ppEnabledLayerNames = layers.data();

    if (vkCreateInstance(&ci, nullptr, &instance_) != VK_SUCCESS) {
        HOLA_ERROR("VulkanDevice: vkCreateInstance failed");
        return false;
    }

#ifndef NDEBUG
    VkDebugUtilsMessengerCreateInfoEXT di{};
    di.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    di.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT
                       | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    di.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT
                   | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT
                   | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    di.pfnUserCallback = vk_debug_callback;
    create_debug_utils_messenger(instance_, &di, nullptr, &debug_messenger_);
#endif

    return true;
}

bool VulkanDevice::pick_physical_device() {
    uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance_, &count, nullptr);
    if (count == 0) {
        HOLA_ERROR("VulkanDevice: no Vulkan physical devices found");
        return false;
    }
    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(instance_, &count, devices.data());

    std::optional<VulkanPhysicalDeviceCandidate> best_candidate;
    i64 best_score = std::numeric_limits<i64>::min();
    for (auto& device : devices) {
        VulkanPhysicalDeviceCandidate candidate;
        if (!populate_candidate(device, &candidate)) {
            continue;
        }

        const i64 score = candidate_score(candidate, request_);
        if (score > best_score) {
            best_score = score;
            best_candidate = std::move(candidate);
        }
    }

    if (!best_candidate.has_value()) {
        if (request_has_identity_hint(request_)) {
            HOLA_ERROR(
                "VulkanDevice: requested device '%s' with vram=%lluMB was not found",
                request_.device_name.c_str(),
                static_cast<unsigned long long>(request_.device_vram_bytes / (1024ULL * 1024ULL)));
        } else {
            HOLA_ERROR("VulkanDevice: no Vulkan physical device matched the request");
        }
        return false;
    }

    physical_device_ = best_candidate->device;
    queue_family_ = best_candidate->queue_family;
    info_ = std::move(best_candidate->info);

    HOLA_INFO("VulkanDevice: selected [%s] VRAM=%lluMB compute=%d",
             info_.name.c_str(), (unsigned long long)(info_.vram_bytes / (1024*1024)),
             info_.supports_compute);
    return true;
}

bool VulkanDevice::init_device() {
    float priority = 1.0f;
    VkDeviceQueueCreateInfo qi{};
    qi.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qi.queueFamilyIndex = queue_family_;
    qi.queueCount = 1;
    qi.pQueuePriorities = &priority;

    VkPhysicalDeviceFeatures features{};
    features.samplerAnisotropy = VK_TRUE;

    VkDeviceCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    ci.queueCreateInfoCount = 1;
    ci.pQueueCreateInfos = &qi;
    ci.pEnabledFeatures = &features;

    if (vkCreateDevice(physical_device_, &ci, nullptr, &device_) != VK_SUCCESS) {
        HOLA_ERROR("VulkanDevice: vkCreateDevice failed");
        return false;
    }

    vkGetDeviceQueue(device_, queue_family_, 0, &queue_);
    return true;
}

bool VulkanDevice::init_command_pool() {
    VkCommandPoolCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    ci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    ci.queueFamilyIndex = queue_family_;
    if (vkCreateCommandPool(device_, &ci, nullptr, &command_pool_) != VK_SUCCESS) {
        HOLA_ERROR("VulkanDevice: vkCreateCommandPool failed");
        return false;
    }
    return true;
}

GpuTexturePtr VulkanDevice::create_texture(i32 width, i32 height, PixelFormat format) {
    return std::make_shared<VulkanTexture>(device_, physical_device_, command_pool_, queue_, width, height, format);
}

GpuFramebufferPtr VulkanDevice::create_framebuffer(i32 width, i32 height, PixelFormat format) {
    VkFormat vk_fmt = hola_to_vk_format(format);
    VkRenderPass rp = get_or_create_render_pass(vk_fmt);
    return std::make_shared<VulkanFramebuffer>(device_, physical_device_, command_pool_, queue_, width, height, format, rp);
}

GpuCommandBufferPtr VulkanDevice::create_command_buffer() {
    return std::make_shared<VulkanCommandBuffer>(device_, command_pool_, queue_);
}

VkFormat VulkanDevice::hola_to_vk_format(PixelFormat fmt) {
    switch (fmt) {
        case PixelFormat::RGBA8:   return VK_FORMAT_R8G8B8A8_UNORM;
        case PixelFormat::BGRA8:   return VK_FORMAT_B8G8R8A8_UNORM;
        case PixelFormat::RGB8:    return VK_FORMAT_R8G8B8_UNORM;
        case PixelFormat::RGBA16F: return VK_FORMAT_R16G16B16A16_SFLOAT;
        case PixelFormat::RGB16F:  return VK_FORMAT_R16G16B16_SFLOAT;
        case PixelFormat::RGBA32F: return VK_FORMAT_R32G32B32A32_SFLOAT;
        case PixelFormat::RGB32F:  return VK_FORMAT_R32G32B32_SFLOAT;
        case PixelFormat::R32F:    return VK_FORMAT_R32_SFLOAT;
        case PixelFormat::Alpha8:  return VK_FORMAT_R8_UNORM;
        case PixelFormat::Alpha16F:return VK_FORMAT_R16_SFLOAT;
        case PixelFormat::NV12:    return VK_FORMAT_G8_B8R8_2PLANE_420_UNORM;
        default:                   return VK_FORMAT_R8G8B8A8_UNORM;
    }
}

VkRenderPass VulkanDevice::get_or_create_render_pass(VkFormat color_format) {
    std::lock_guard<std::mutex> lock(render_pass_mutex_);
    auto it = render_pass_cache_.find(color_format);
    if (it != render_pass_cache_.end()) return it->second;

    VkAttachmentDescription att{};
    att.format = color_format;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    att.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentReference ref{};
    ref.attachment = 0;
    ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &ref;

    VkRenderPassCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    ci.attachmentCount = 1; ci.pAttachments = &att;
    ci.subpassCount = 1; ci.pSubpasses = &sub;

    VkRenderPass rp = VK_NULL_HANDLE;
    if (vkCreateRenderPass(device_, &ci, nullptr, &rp) != VK_SUCCESS) {
        HOLA_ERROR("VulkanDevice: vkCreateRenderPass failed");
    }
    render_pass_cache_[color_format] = rp;
    return rp;
}

#ifdef HOLA_WITH_SHADERC
static std::vector<uint32_t> compile_glsl_to_spirv(const std::string& source,
    shaderc_shader_kind kind, const std::string& name) {
    shaderc::Compiler compiler;
    shaderc::CompileOptions options;
    options.SetTargetEnvironment(shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_2);
    options.SetOptimizationLevel(shaderc_optimization_level_performance);
    auto result = compiler.CompileGlslToSpv(source, kind, name.c_str(), options);
    if (result.GetCompilationStatus() != shaderc_compilation_status_success) {
        HOLA_ERROR("GLSL compile error [%s]: %s", name.c_str(), result.GetErrorMessage().c_str());
        return {};
    }
    return { result.cbegin(), result.cend() };
}
#endif

GpuShaderPtr VulkanDevice::compile_shader(const std::string& name,
                                           const std::string& vertex_src,
                                           const std::string& fragment_src) {
#ifdef HOLA_WITH_SHADERC
    auto vert_spv = compile_glsl_to_spirv(vertex_src, shaderc_vertex_shader, name + ".vert");
    auto frag_spv = compile_glsl_to_spirv(fragment_src, shaderc_fragment_shader, name + ".frag");
    if (vert_spv.empty() || frag_spv.empty()) return nullptr;
#else
    // Without shaderc, assume source is already SPIR-V binary
    auto to_u32 = [](const std::string& s) -> std::vector<uint32_t> {
        std::vector<uint32_t> v(s.size() / 4);
        std::memcpy(v.data(), s.data(), v.size() * 4);
        return v;
    };
    auto vert_spv = to_u32(vertex_src);
    auto frag_spv = to_u32(fragment_src);
#endif

    auto create_module = [&](const std::vector<uint32_t>& code) -> VkShaderModule {
        VkShaderModuleCreateInfo ci{};
        ci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        ci.codeSize = code.size() * sizeof(uint32_t);
        ci.pCode = code.data();
        VkShaderModule m = VK_NULL_HANDLE;
        vkCreateShaderModule(device_, &ci, nullptr, &m);
        return m;
    };

    VkShaderModule vert_mod = create_module(vert_spv);
    VkShaderModule frag_mod = create_module(frag_spv);
    if (vert_mod == VK_NULL_HANDLE || frag_mod == VK_NULL_HANDLE) {
        if (vert_mod) vkDestroyShaderModule(device_, vert_mod, nullptr);
        if (frag_mod) vkDestroyShaderModule(device_, frag_mod, nullptr);
        return nullptr;
    }

    // Pipeline stages
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vert_mod;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = frag_mod;
    stages[1].pName = "main";

    // Vertex input (none for fullscreen triangle)
    VkPipelineVertexInputStateCreateInfo vertex_input{};
    vertex_input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo input_asm{};
    input_asm.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    input_asm.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo vp_state{};
    vp_state.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vp_state.viewportCount = 1; vp_state.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo raster{};
    raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms{};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState blend_att{};
    blend_att.blendEnable = VK_TRUE;
    blend_att.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blend_att.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend_att.colorBlendOp = VK_BLEND_OP_ADD;
    blend_att.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blend_att.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    blend_att.alphaBlendOp = VK_BLEND_OP_ADD;
    blend_att.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
                             | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo blend{};
    blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount = 1; blend.pAttachments = &blend_att;

    VkDynamicState dyn_states[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn{};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dyn.dynamicStateCount = 2; dyn.pDynamicStates = dyn_states;

    // Descriptor set layout (8 combined image samplers)
    std::array<VkDescriptorSetLayoutBinding, 8> bindings{};
    for (uint32_t i = 0; i < 8; i++) {
        bindings[i].binding = i;
        bindings[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bindings[i].descriptorCount = 1;
        bindings[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    VkDescriptorSetLayoutCreateInfo dsl_ci{};
    dsl_ci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dsl_ci.bindingCount = 8; dsl_ci.pBindings = bindings.data();
    VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
    vkCreateDescriptorSetLayout(device_, &dsl_ci, nullptr, &dsl);

    // Push constant range (128 bytes)
    VkPushConstantRange push{};
    push.stageFlags = VK_SHADER_STAGE_ALL;
    push.offset = 0; push.size = 128;

    VkPipelineLayoutCreateInfo pl_ci{};
    pl_ci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pl_ci.setLayoutCount = 1; pl_ci.pSetLayouts = &dsl;
    pl_ci.pushConstantRangeCount = 1; pl_ci.pPushConstantRanges = &push;
    VkPipelineLayout pl = VK_NULL_HANDLE;
    vkCreatePipelineLayout(device_, &pl_ci, nullptr, &pl);

    // Render pass for RGBA8 by default
    VkRenderPass rp = get_or_create_render_pass(VK_FORMAT_R8G8B8A8_UNORM);

    VkGraphicsPipelineCreateInfo gp_ci{};
    gp_ci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gp_ci.stageCount = 2; gp_ci.pStages = stages;
    gp_ci.pVertexInputState = &vertex_input;
    gp_ci.pInputAssemblyState = &input_asm;
    gp_ci.pViewportState = &vp_state;
    gp_ci.pRasterizationState = &raster;
    gp_ci.pMultisampleState = &ms;
    gp_ci.pColorBlendState = &blend;
    gp_ci.pDynamicState = &dyn;
    gp_ci.layout = pl;
    gp_ci.renderPass = rp;
    gp_ci.subpass = 0;

    VkPipeline pipeline = VK_NULL_HANDLE;
    if (vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &gp_ci, nullptr, &pipeline) != VK_SUCCESS) {
        HOLA_ERROR("VulkanDevice: vkCreateGraphicsPipelines failed for [%s]", name.c_str());
        vkDestroyPipelineLayout(device_, pl, nullptr);
        vkDestroyDescriptorSetLayout(device_, dsl, nullptr);
        vkDestroyShaderModule(device_, vert_mod, nullptr);
        vkDestroyShaderModule(device_, frag_mod, nullptr);
        return nullptr;
    }

    // Descriptor pool
    VkDescriptorPoolSize pool_size{};
    pool_size.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    pool_size.descriptorCount = 8;
    VkDescriptorPoolCreateInfo dp_ci{};
    dp_ci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dp_ci.maxSets = 1;
    dp_ci.poolSizeCount = 1; dp_ci.pPoolSizes = &pool_size;
    VkDescriptorPool dp = VK_NULL_HANDLE;
    vkCreateDescriptorPool(device_, &dp_ci, nullptr, &dp);

    return std::make_shared<VulkanShader>(device_, name, vert_mod, frag_mod, pl, pipeline, dsl, dp);
}

GpuShaderPtr VulkanDevice::compile_compute_shader(const std::string& name,
                                                   const std::string& source) {
    (void)name; (void)source;
    HOLA_WARN("VulkanDevice::compile_compute_shader not yet implemented");
    return nullptr;
}

} // namespace hola

#endif // HOLA_WITH_VULKAN
