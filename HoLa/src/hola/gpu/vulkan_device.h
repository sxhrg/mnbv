// hola/gpu/vulkan_device.h - Vulkan 后端完整实现
// 借鉴 FFmpeg hwcontext_vulkan 的设计
#pragma once

#include "hola/gpu/gpu_device.h"

#ifdef HOLA_WITH_VULKAN

#include <vulkan/vulkan.h>
#include <vector>
#include <mutex>
#include <unordered_map>

namespace hola {

// ---- VulkanTexture ----
class VulkanTexture : public GpuTexture {
public:
    VulkanTexture(VkDevice device, VkPhysicalDevice phys_device,
                  VkCommandPool cmd_pool, VkQueue queue,
                  i32 w, i32 h, PixelFormat fmt);
    ~VulkanTexture() override;

    i32 width()  const override { return width_; }
    i32 height() const override { return height_; }
    PixelFormat format() const override { return format_; }

    bool upload(const u8* data, size_t size) override;
    bool download(u8* data, size_t size) override;
    void* native_handle() const override { return (void*)(uintptr_t)image_; }

    VkImage       vk_image()      const { return image_; }
    VkImageView   vk_image_view() const { return view_; }
    VkSampler     vk_sampler()    const { return sampler_; }
    VkFormat      vk_format()     const { return vk_format_; }
    VkImageLayout current_layout() const { return layout_; }

    void transition_layout(VkCommandBuffer cmd, VkImageLayout new_layout);

private:
    bool create_image();
    u32  find_memory_type(u32 type_filter, VkMemoryPropertyFlags props);
    VkCommandBuffer begin_single_command();
    void end_single_command(VkCommandBuffer cmd);

    VkDevice          device_;
    VkPhysicalDevice  phys_device_;
    VkCommandPool     cmd_pool_;
    VkQueue           queue_;

    i32               width_;
    i32               height_;
    PixelFormat       format_;
    VkFormat          vk_format_ = VK_FORMAT_R8G8B8A8_UNORM;

    VkImage           image_   = VK_NULL_HANDLE;
    VkDeviceMemory    memory_  = VK_NULL_HANDLE;
    VkImageView       view_    = VK_NULL_HANDLE;
    VkSampler         sampler_ = VK_NULL_HANDLE;
    VkImageLayout     layout_  = VK_IMAGE_LAYOUT_UNDEFINED;
};

// ---- VulkanShader ----
class VulkanShader : public GpuShader {
public:
    VulkanShader(VkDevice device, const std::string& name,
                 VkShaderModule vert, VkShaderModule frag,
                 VkPipelineLayout layout, VkPipeline pipeline,
                 VkDescriptorSetLayout desc_layout, VkDescriptorPool desc_pool);
    ~VulkanShader() override;

    const std::string& name() const override { return name_; }

    void set_int(const std::string& n, i32 value) override;
    void set_float(const std::string& n, f32 value) override;
    void set_vec2(const std::string& n, f32 x, f32 y) override;
    void set_vec4(const std::string& n, f32 x, f32 y, f32 z, f32 w) override;
    void set_mat4(const std::string& n, const f32* data) override;
    void set_texture(const std::string& n, GpuTexturePtr tex, i32 unit) override;

    VkPipeline        vk_pipeline()        const { return pipeline_; }
    VkPipelineLayout  vk_pipeline_layout() const { return layout_; }
    VkDescriptorSet   vk_descriptor_set()  const { return desc_set_; }
    const u8*         push_data()          const { return push_data_; }
    size_t            push_size()          const { return push_offset_; }

private:
    VkDevice              device_;
    std::string           name_;
    VkShaderModule        vert_module_ = VK_NULL_HANDLE;
    VkShaderModule        frag_module_ = VK_NULL_HANDLE;
    VkPipelineLayout      layout_      = VK_NULL_HANDLE;
    VkPipeline            pipeline_    = VK_NULL_HANDLE;
    VkDescriptorSetLayout desc_layout_ = VK_NULL_HANDLE;
    VkDescriptorPool      desc_pool_   = VK_NULL_HANDLE;
    VkDescriptorSet       desc_set_    = VK_NULL_HANDLE;

    u8     push_data_[128] = {};
    size_t push_offset_ = 0;
};

// ---- VulkanFramebuffer ----
class VulkanFramebuffer : public GpuFramebuffer {
public:
    VulkanFramebuffer(VkDevice device, VkPhysicalDevice phys_device,
                      VkCommandPool cmd_pool, VkQueue queue,
                      i32 w, i32 h, PixelFormat fmt, VkRenderPass render_pass);
    ~VulkanFramebuffer() override;

    i32 width()  const override { return width_; }
    i32 height() const override { return height_; }
    GpuTexturePtr color_attachment(i32 index) const override;

    void bind() override {}
    void unbind() override {}

    VkFramebuffer vk_framebuffer() const { return framebuffer_; }
    VkRenderPass  vk_render_pass() const { return render_pass_; }

private:
    VkDevice          device_;
    i32               width_;
    i32               height_;
    VkFramebuffer     framebuffer_ = VK_NULL_HANDLE;
    VkRenderPass      render_pass_ = VK_NULL_HANDLE;
    GpuTexturePtr     color_tex_;
};

// ---- VulkanCommandBuffer ----
class VulkanCommandBuffer : public GpuCommandBuffer {
public:
    VulkanCommandBuffer(VkDevice device, VkCommandPool pool, VkQueue queue);
    ~VulkanCommandBuffer() override;

    void begin() override;
    void end() override;
    void draw_fullscreen(GpuShaderPtr shader, GpuFramebufferPtr target) override;
    void blit(GpuTexturePtr src, GpuTexturePtr dst) override;
    void submit_and_wait() override;

    VkCommandBuffer vk_command_buffer() const { return cmd_; }

private:
    VkDevice        device_;
    VkCommandPool   pool_;
    VkQueue         queue_;
    VkCommandBuffer cmd_   = VK_NULL_HANDLE;
    VkFence         fence_ = VK_NULL_HANDLE;
};

// ---- VulkanDevice ----
class VulkanDevice : public GpuDevice {
public:
    explicit VulkanDevice(GpuDeviceRequest request = {});
    ~VulkanDevice() override;

    GpuBackend backend() const override { return GpuBackend::Vulkan; }
    GpuDeviceInfo info() const override;

    GpuTexturePtr create_texture(i32 width, i32 height, PixelFormat format) override;
    GpuShaderPtr compile_shader(const std::string& name,
                                 const std::string& vertex_src,
                                 const std::string& fragment_src) override;
    GpuShaderPtr compile_compute_shader(const std::string& name,
                                         const std::string& source) override;
    GpuFramebufferPtr create_framebuffer(i32 width, i32 height, PixelFormat format) override;
    GpuCommandBufferPtr create_command_buffer() override;

    void wait_idle() override;

    VkInstance       vk_instance()        const { return instance_; }
    VkPhysicalDevice vk_physical_device() const { return physical_device_; }
    VkDevice         vk_device()          const { return device_; }
    VkQueue          vk_queue()           const { return queue_; }
    VkCommandPool    vk_command_pool()    const { return command_pool_; }

    VkRenderPass get_or_create_render_pass(VkFormat color_format);
    VkFormat hola_to_vk_format(PixelFormat fmt);

private:
    bool init_instance();
    bool pick_physical_device();
    bool init_device();
    bool init_command_pool();

    VkInstance               instance_        = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debug_messenger_ = VK_NULL_HANDLE;
    VkPhysicalDevice         physical_device_ = VK_NULL_HANDLE;
    VkDevice                 device_          = VK_NULL_HANDLE;
    VkQueue                  queue_           = VK_NULL_HANDLE;
    VkCommandPool            command_pool_    = VK_NULL_HANDLE;
    u32                      queue_family_    = 0;

    GpuDeviceRequest         request_;
    GpuDeviceInfo            info_;
    bool                     valid_ = false;

    std::unordered_map<VkFormat, VkRenderPass> render_pass_cache_;
    std::mutex render_pass_mutex_;
};

} // namespace hola

#endif // HOLA_WITH_VULKAN
