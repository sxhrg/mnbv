// hola/gpu/gpu_compute.h - GPU 计算内核管理
// 对标 DaVinci Resolve GPU Pipeline / Nuke GPU：
// - 着色器/计算内核编译与缓存
// - GPU 内存管理（纹理池/缓冲池）
// - 计算调度（dispatch）
// - 跨后端抽象（Vulkan/D3D12/Metal/OpenCL）
// - GPU 性能分析

#pragma once

#include "hola/core/types.h"
#include "hola/core/signal.h"

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <functional>
#include <chrono>
#include <mutex>
#include <optional>

namespace hola {

// ============================================================
// Forward declarations
// ============================================================
class GpuResourceManager;
class ComputePipeline;

// ============================================================
// Enums
// ============================================================

enum class BufferUsage : i32 {
    Vertex   = 1 << 0,
    Index    = 1 << 1,
    Uniform  = 1 << 2,
    Storage  = 1 << 3,
    Staging  = 1 << 4,
};

inline BufferUsage operator|(BufferUsage a, BufferUsage b) {
    return static_cast<BufferUsage>(static_cast<i32>(a) | static_cast<i32>(b));
}
inline bool operator&(BufferUsage a, BufferUsage b) {
    return (static_cast<i32>(a) & static_cast<i32>(b)) != 0;
}

enum class TextureFormat : i32 {
    RGBA8,
    RGBA16F,
    RGBA32F,
    R32F,
    RG32F,
};

enum class TextureUsage : i32 {
    Sampled      = 1 << 0,
    Storage      = 1 << 1,
    RenderTarget = 1 << 2,
};

inline TextureUsage operator|(TextureUsage a, TextureUsage b) {
    return static_cast<TextureUsage>(static_cast<i32>(a) | static_cast<i32>(b));
}
inline bool operator&(TextureUsage a, TextureUsage b) {
    return (static_cast<i32>(a) & static_cast<i32>(b)) != 0;
}

enum class ShaderLanguage : i32 {
    GLSL,
    HLSL,
    MSL,
    SPIRV,
};

enum class ShaderStage : i32 {
    Vertex,
    Fragment,
    Compute,
};

enum class BarrierType : i32 {
    ShaderRead,
    ShaderWrite,
    Transfer,
    General,
};

// ============================================================
// GpuBuffer
// ============================================================

class GpuBuffer {
public:
    GpuBuffer() = default;
    GpuBuffer(i64 size, BufferUsage usage);
    ~GpuBuffer();

    GpuBuffer(const GpuBuffer&) = delete;
    GpuBuffer& operator=(const GpuBuffer&) = delete;
    GpuBuffer(GpuBuffer&& other) noexcept;
    GpuBuffer& operator=(GpuBuffer&& other) noexcept;

    void* map();
    void  unmap();
    void  upload(const void* data, i64 size, i64 offset = 0);
    void  download(void* data, i64 size, i64 offset = 0) const;

    i64         size()       const { return size_; }
    BufferUsage usage()      const { return usage_; }
    void*       mapped_ptr() const { return mapped_ptr_; }
    bool        is_mapped()  const { return mapped_ptr_ != nullptr; }
    i64         handle()     const { return handle_; }

private:
    i64         size_       = 0;
    BufferUsage usage_      = BufferUsage::Storage;
    void*       mapped_ptr_ = nullptr;
    i64         handle_     = 0;
    std::vector<uint8_t> backing_store_; // CPU-side backing for stub
};
// ============================================================
// GpuTexture
// ============================================================

class GpuTexture {
public:
    GpuTexture() = default;
    GpuTexture(i32 width, i32 height, TextureFormat format,
               TextureUsage usage = TextureUsage::Sampled, i32 depth = 1, i32 mip_levels = 1);
    ~GpuTexture();

    GpuTexture(const GpuTexture&) = delete;
    GpuTexture& operator=(const GpuTexture&) = delete;
    GpuTexture(GpuTexture&& other) noexcept;
    GpuTexture& operator=(GpuTexture&& other) noexcept;

    void upload(const void* data, i64 data_size, i32 mip_level = 0);
    void download(void* data, i64 data_size, i32 mip_level = 0) const;

    i32           width()      const { return width_; }
    i32           height()     const { return height_; }
    i32           depth()      const { return depth_; }
    TextureFormat format()     const { return format_; }
    i32           mip_levels() const { return mip_levels_; }
    TextureUsage  usage()      const { return usage_; }
    i64           handle()     const { return handle_; }
    i64           memory_size() const;

    static i32 bytes_per_pixel(TextureFormat fmt);

private:
    i32           width_      = 0;
    i32           height_     = 0;
    i32           depth_      = 1;
    TextureFormat format_     = TextureFormat::RGBA8;
    i32           mip_levels_ = 1;
    TextureUsage  usage_      = TextureUsage::Sampled;
    i64           handle_     = 0;
    std::vector<uint8_t> backing_store_;
};

struct TexturePoolStats {
    i32 total_textures   = 0;
    i32 active_textures  = 0;
    i32 pooled_textures  = 0;
    i64 total_memory     = 0;
    i64 pooled_memory    = 0;
};

class GpuTexturePool {
public:
    explicit GpuTexturePool(i32 max_pool_size = 64);
    ~GpuTexturePool();

    std::shared_ptr<GpuTexture> acquire(i32 width, i32 height, TextureFormat format,
                                         TextureUsage usage = TextureUsage::Sampled);
    void release(std::shared_ptr<GpuTexture> texture);
    void clear();

    TexturePoolStats stats() const;
    i32  max_pool_size() const { return max_pool_size_; }
    void set_max_pool_size(i32 size) { max_pool_size_ = size; }

private:
    struct PoolKey {
        i32           width;
        i32           height;
        TextureFormat format;
        TextureUsage  usage;
        bool operator==(const PoolKey& o) const;
    };
    struct PoolKeyHash {
        size_t operator()(const PoolKey& k) const;
    };

    struct PoolEntry {
        std::shared_ptr<GpuTexture> texture;
        std::chrono::steady_clock::time_point last_used;
    };

    i32 max_pool_size_;
    mutable std::mutex mutex_;
    std::unordered_map<PoolKey, std::vector<PoolEntry>, PoolKeyHash> pool_;
    i32 active_count_ = 0;
    void evict_lru_();
};

class GpuBufferPool {
public:
    explicit GpuBufferPool(i32 max_pool_size = 128);
    ~GpuBufferPool();

    std::shared_ptr<GpuBuffer> acquire(i64 size, BufferUsage usage = BufferUsage::Storage);
    void release(std::shared_ptr<GpuBuffer> buffer);
    void clear();

private:
    struct PoolEntry {
        std::shared_ptr<GpuBuffer> buffer;
        std::chrono::steady_clock::time_point last_used;
    };

    i32 max_pool_size_;
    mutable std::mutex mutex_;
    std::vector<PoolEntry> pool_;
    void evict_lru_();
};
// ============================================================
// ShaderSource / CompiledShader / ShaderCompiler
// ============================================================

struct ShaderSource {
    std::string    code;
    ShaderLanguage language    = ShaderLanguage::GLSL;
    ShaderStage    stage       = ShaderStage::Compute;
    std::string    entry_point = "main";
};

struct UniformInfo {
    std::string name;
    std::string type;
    i32         binding  = -1;
    i32         offset   = 0;
    i32         size     = 0;
};

struct BindingInfo {
    std::string name;
    i32         binding = 0;
    enum class Type { UniformBuffer, StorageBuffer, SampledTexture, StorageTexture } type;
};

struct ShaderReflection {
    std::vector<UniformInfo> uniforms;
    std::vector<BindingInfo> bindings;
    i32 local_size_x = 1;
    i32 local_size_y = 1;
    i32 local_size_z = 1;
};

class CompiledShader {
public:
    CompiledShader() = default;
    CompiledShader(std::vector<uint8_t> binary, ShaderReflection reflection);

    const std::vector<uint8_t>& binary()     const { return binary_; }
    const ShaderReflection&     reflection() const { return reflection_; }
    bool                        is_valid()   const { return !binary_.empty(); }

private:
    std::vector<uint8_t>  binary_;
    ShaderReflection      reflection_;
};

class ShaderCompiler {
public:
    ShaderCompiler();
    ~ShaderCompiler();

    CompiledShader compile(const ShaderSource& source);
    CompiledShader compile(const ShaderSource& source,
                           const std::unordered_map<std::string, std::string>& defines);

    void set_include_callback(std::function<std::string(const std::string&)> callback);
    void clear_cache();
    i32  cache_size() const;

private:
    std::string compute_hash_(const ShaderSource& source,
                              const std::unordered_map<std::string, std::string>& defines) const;
    std::string preprocess_(const std::string& code,
                            const std::unordered_map<std::string, std::string>& defines) const;

    mutable std::mutex cache_mutex_;
    std::unordered_map<std::string, CompiledShader> cache_;
    std::function<std::string(const std::string&)> include_callback_;
};

// ============================================================
// ComputeKernel
// ============================================================

struct DispatchParams {
    i32 groups_x = 1;
    i32 groups_y = 1;
    i32 groups_z = 1;
};

class ComputeKernel {
public:
    ComputeKernel() = default;
    explicit ComputeKernel(const std::string& name);
    ~ComputeKernel();

    void set_shader(std::shared_ptr<CompiledShader> shader);

    void set_uniform(const std::string& name, f32 value);
    void set_uniform(const std::string& name, i32 value);
    void set_uniform(const std::string& name, const f32* data, i32 count);

    void bind_texture(i32 binding, std::shared_ptr<GpuTexture> texture);
    void bind_buffer(i32 binding, std::shared_ptr<GpuBuffer> buffer);

    void dispatch(i32 groups_x, i32 groups_y = 1, i32 groups_z = 1);
    void dispatch(const DispatchParams& params);

    const std::string& name() const { return name_; }

private:
    std::string name_;
    std::shared_ptr<CompiledShader> shader_;

    struct UniformValue {
        std::string name;
        std::vector<uint8_t> data;
    };
    std::vector<UniformValue> uniforms_;
    std::unordered_map<i32, std::shared_ptr<GpuTexture>> bound_textures_;
    std::unordered_map<i32, std::shared_ptr<GpuBuffer>>  bound_buffers_;
};

// ============================================================
// ComputePipeline
// ============================================================

class ComputePipeline {
public:
    ComputePipeline() = default;
    explicit ComputePipeline(const std::string& name);
    ~ComputePipeline();

    struct PassInfo {
        std::shared_ptr<ComputeKernel> kernel;
        DispatchParams                 dispatch_size;
        BarrierType                    barrier_before = BarrierType::General;
    };

    void add_pass(std::shared_ptr<ComputeKernel> kernel, const DispatchParams& dispatch_size);
    void add_pass(const PassInfo& pass);
    void execute();
    void clear();

    const std::string& name() const { return name_; }
    i32 pass_count() const { return static_cast<i32>(passes_.size()); }

private:
    void insert_barriers_();

    std::string name_;
    std::vector<PassInfo> passes_;
};
// ============================================================
// GpuProfiler
// ============================================================

struct TimingResult {
    std::string name;
    f64         gpu_ms       = 0.0;
    i64         memory_bytes = 0;
    std::vector<TimingResult> children;
};

class GpuProfiler {
public:
    GpuProfiler();
    ~GpuProfiler();

    void begin_event(const std::string& name);
    void end_event(const std::string& name);

    void begin_frame();
    void end_frame();

    TimingResult              frame_stats() const;
    std::vector<TimingResult> all_events() const;
    std::string               bottleneck_report() const;

    void set_enabled(bool enabled) { enabled_ = enabled; }
    bool is_enabled() const { return enabled_; }

private:
    struct EventEntry {
        std::string name;
        std::chrono::steady_clock::time_point start;
        std::chrono::steady_clock::time_point end;
        i32 depth = 0;
    };

    bool enabled_ = true;
    i32  current_depth_ = 0;
    std::vector<EventEntry> current_frame_events_;
    std::vector<EventEntry> last_frame_events_;
    mutable std::mutex mutex_;
};

// ============================================================
// GpuResourceManager
// ============================================================

enum class BuiltinKernel : i32 {
    Blit,
    ColorConvert,
    Resize,
    GaussianBlur,
    AlphaComposite,
};

class GpuResourceManager {
public:
    GpuResourceManager();
    ~GpuResourceManager();

    // Pools
    GpuTexturePool& texture_pool() { return texture_pool_; }
    GpuBufferPool&  buffer_pool()  { return buffer_pool_; }

    // Memory budget
    void set_memory_budget(i64 bytes);
    i64  memory_budget()   const { return memory_budget_; }
    i64  current_usage()   const { return current_usage_; }
    f32  usage_ratio()     const;

    // Maintenance
    void garbage_collect();
    void defragment();

    // Built-in kernels
    std::shared_ptr<ComputeKernel> get_builtin_kernel(BuiltinKernel kernel);

    // Profiler
    GpuProfiler& profiler() { return profiler_; }

    // Convenience operations using built-in kernels
    void blit(std::shared_ptr<GpuTexture> src, std::shared_ptr<GpuTexture> dst);
    void color_convert(std::shared_ptr<GpuTexture> src, std::shared_ptr<GpuTexture> dst,
                       const std::string& src_space, const std::string& dst_space);
    void resize(std::shared_ptr<GpuTexture> src, std::shared_ptr<GpuTexture> dst,
                const std::string& filter = "bilinear");
    void gaussian_blur(std::shared_ptr<GpuTexture> src, std::shared_ptr<GpuTexture> dst,
                       f32 radius);
    void alpha_composite(std::shared_ptr<GpuTexture> fg, std::shared_ptr<GpuTexture> bg,
                         std::shared_ptr<GpuTexture> dst, f32 opacity = 1.0f);

    Signal<i64> on_memory_warning; // emitted when usage > 90% budget

private:
    void init_builtin_kernels_();
    void check_memory_budget_();

    GpuTexturePool texture_pool_;
    GpuBufferPool  buffer_pool_;
    GpuProfiler    profiler_;
    ShaderCompiler compiler_;

    i64 memory_budget_  = 2LL * 1024 * 1024 * 1024; // 2 GB default
    i64 current_usage_  = 0;

    std::unordered_map<i32, std::shared_ptr<ComputeKernel>> builtin_kernels_;
    bool builtins_initialized_ = false;
};

} // namespace hola
