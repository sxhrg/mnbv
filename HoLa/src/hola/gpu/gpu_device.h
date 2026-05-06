// hola/gpu/gpu_device.h - GPU 设备抽象层
// 借鉴 FFmpeg 的硬件加速抽象 (hwcontext) 设计：
// 统一 Vulkan/D3D12/Metal 后端，核心引擎不直接依赖任何图形 API
#pragma once

#include "hola/core/types.h"
#include "hola/core/buffer.h"
#include <string>
#include <vector>
#include <memory>

namespace hola {

// ---- GPU 纹理 ----
class GpuTexture {
public:
    virtual ~GpuTexture() = default;

    virtual i32 width()  const = 0;
    virtual i32 height() const = 0;
    virtual PixelFormat format() const = 0;

    // 上传 CPU 数据到 GPU
    virtual bool upload(const u8* data, size_t size) = 0;
    // 下载 GPU 数据到 CPU
    virtual bool download(u8* data, size_t size) = 0;

    // 原生句柄（Vulkan: VkImage, D3D12: ID3D12Resource*, Metal: id<MTLTexture>）
    virtual void* native_handle() const = 0;
};

using GpuTexturePtr = std::shared_ptr<GpuTexture>;

// ---- GPU 着色器 ----
class GpuShader {
public:
    virtual ~GpuShader() = default;

    virtual const std::string& name() const = 0;

    // 设置 uniform 参数
    virtual void set_int(const std::string& name, i32 value) = 0;
    virtual void set_float(const std::string& name, f32 value) = 0;
    virtual void set_vec2(const std::string& name, f32 x, f32 y) = 0;
    virtual void set_vec4(const std::string& name, f32 x, f32 y, f32 z, f32 w) = 0;
    virtual void set_mat4(const std::string& name, const f32* data) = 0;
    virtual void set_texture(const std::string& name, GpuTexturePtr tex, i32 unit) = 0;
};

using GpuShaderPtr = std::shared_ptr<GpuShader>;

// ---- GPU 帧缓冲 ----
class GpuFramebuffer {
public:
    virtual ~GpuFramebuffer() = default;

    virtual i32 width()  const = 0;
    virtual i32 height() const = 0;
    virtual GpuTexturePtr color_attachment(i32 index = 0) const = 0;

    virtual void bind() = 0;
    virtual void unbind() = 0;
};

using GpuFramebufferPtr = std::shared_ptr<GpuFramebuffer>;

// ---- GPU 命令缓冲 ----
class GpuCommandBuffer {
public:
    virtual ~GpuCommandBuffer() = default;

    virtual void begin() = 0;
    virtual void end() = 0;

    // 绘制全屏四边形（后处理常用）
    virtual void draw_fullscreen(GpuShaderPtr shader, GpuFramebufferPtr target) = 0;

    // 拷贝纹理
    virtual void blit(GpuTexturePtr src, GpuTexturePtr dst) = 0;

    // 提交并等待完成
    virtual void submit_and_wait() = 0;
};

using GpuCommandBufferPtr = std::shared_ptr<GpuCommandBuffer>;

// ---- GPU 设备信息 ----
struct GpuDeviceInfo {
    std::string name;
    std::string vendor;
    std::string driver_version;
    std::string api;
    GpuBackend  backend = GpuBackend::None;
    u64         vram_bytes = 0;
    u64         shared_memory_bytes = 0;
    i32         max_texture_size = 0;
    i32         max_compute_work_group_size = 0;
    i32         max_compute_work_groups = 0;
    bool        supports_compute = false;
    bool        supports_video_decode = false;
    bool        supports_video_encode = false;
    bool        supports_f16 = false;
    bool        supports_f64 = false;
    bool        supports_int64_atomics = false;
    bool        supports_bc_compression = false;
    bool        supports_astc_compression = false;
    i32         compute_units = 0;
    i32         clock_mhz = 0;
    f64         estimated_tflops = 0.0;

    enum class Tier : i32 {
        Unsupported = 0,
        Basic,
        Standard,
        High,
        Ultra,
    } tier = Tier::Unsupported;
};

// ---- GPU 设备（核心抽象接口）----
struct GpuDeviceRequest {
    GpuBackend  backend = GpuBackend::None;
    std::string device_name;
    u64         device_vram_bytes = 0;
    bool        strict_identity_match = false;
};

class GpuDevice {
public:
    virtual ~GpuDevice() = default;

    virtual GpuBackend backend() const = 0;
    virtual GpuDeviceInfo info() const = 0;

    // 资源创建
    virtual GpuTexturePtr create_texture(i32 width, i32 height, PixelFormat format) = 0;
    virtual GpuShaderPtr compile_shader(const std::string& name,
                                         const std::string& vertex_src,
                                         const std::string& fragment_src) = 0;
    virtual GpuShaderPtr compile_compute_shader(const std::string& name,
                                                 const std::string& source) = 0;
    virtual GpuFramebufferPtr create_framebuffer(i32 width, i32 height,
                                                  PixelFormat format) = 0;
    virtual GpuCommandBufferPtr create_command_buffer() = 0;

    // 同步
    virtual void wait_idle() = 0;

    // 工厂方法：创建指定后端的设备
    static std::unique_ptr<GpuDevice> create(const GpuDeviceRequest& request);
    static std::unique_ptr<GpuDevice> create(GpuBackend backend);

    // 枚举可用设备
    static std::vector<GpuDeviceInfo> enumerate();
};

} // namespace hola
