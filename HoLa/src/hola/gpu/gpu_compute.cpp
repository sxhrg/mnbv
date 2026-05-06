// hola/gpu/gpu_compute.cpp - GPU compute kernel management implementation
#include "hola/gpu/gpu_compute.h"

#include <algorithm>
#include <cstring>
#include <cmath>
#include <sstream>
#include <numeric>
#include <cassert>
#include <functional>

namespace hola {

// ============================================================
// Utility: simple hash combine
// ============================================================
namespace {
inline size_t hash_combine(size_t seed, size_t v) {
    return seed ^ (v + 0x9e3779b9 + (seed << 6) + (seed >> 2));
}

static i64 s_next_handle = 1;
inline i64 alloc_handle() { return s_next_handle++; }
} // anonymous namespace

// ============================================================
// GpuBuffer
// ============================================================

GpuBuffer::GpuBuffer(i64 size, BufferUsage usage)
    : size_(size), usage_(usage), handle_(alloc_handle()) {
    backing_store_.resize(static_cast<size_t>(size), 0);
}

GpuBuffer::~GpuBuffer() {
    if (mapped_ptr_) unmap();
}

GpuBuffer::GpuBuffer(GpuBuffer&& other) noexcept
    : size_(other.size_), usage_(other.usage_), mapped_ptr_(other.mapped_ptr_),
      handle_(other.handle_), backing_store_(std::move(other.backing_store_)) {
    other.size_ = 0;
    other.mapped_ptr_ = nullptr;
    other.handle_ = 0;
}

GpuBuffer& GpuBuffer::operator=(GpuBuffer&& other) noexcept {
    if (this != &other) {
        size_ = other.size_;
        usage_ = other.usage_;
        mapped_ptr_ = other.mapped_ptr_;
        handle_ = other.handle_;
        backing_store_ = std::move(other.backing_store_);
        other.size_ = 0;
        other.mapped_ptr_ = nullptr;
        other.handle_ = 0;
    }
    return *this;
}

void* GpuBuffer::map() {
    if (!mapped_ptr_ && !backing_store_.empty()) {
        mapped_ptr_ = backing_store_.data();
    }
    return mapped_ptr_;
}

void GpuBuffer::unmap() {
    mapped_ptr_ = nullptr;
}

void GpuBuffer::upload(const void* data, i64 sz, i64 offset) {
    if (!data || sz <= 0) return;
    if (offset + sz > size_) return;
    std::memcpy(backing_store_.data() + offset, data, static_cast<size_t>(sz));
}

void GpuBuffer::download(void* data, i64 sz, i64 offset) const {
    if (!data || sz <= 0) return;
    if (offset + sz > size_) return;
    std::memcpy(data, backing_store_.data() + offset, static_cast<size_t>(sz));
}
// ============================================================
// GpuTexture
// ============================================================

i32 GpuTexture::bytes_per_pixel(TextureFormat fmt) {
    switch (fmt) {
        case TextureFormat::RGBA8:   return 4;
        case TextureFormat::RGBA16F: return 8;
        case TextureFormat::RGBA32F: return 16;
        case TextureFormat::R32F:    return 4;
        case TextureFormat::RG32F:   return 8;
    }
    return 4;
}

GpuTexture::GpuTexture(i32 width, i32 height, TextureFormat format,
                       TextureUsage usage, i32 depth, i32 mip_levels)
    : width_(width), height_(height), depth_(depth), format_(format),
      mip_levels_(mip_levels), usage_(usage), handle_(alloc_handle()) {
    i64 total = memory_size();
    backing_store_.resize(static_cast<size_t>(total), 0);
}

GpuTexture::~GpuTexture() = default;

GpuTexture::GpuTexture(GpuTexture&& other) noexcept
    : width_(other.width_), height_(other.height_), depth_(other.depth_),
      format_(other.format_), mip_levels_(other.mip_levels_), usage_(other.usage_),
      handle_(other.handle_), backing_store_(std::move(other.backing_store_)) {
    other.width_ = other.height_ = other.depth_ = 0;
    other.handle_ = 0;
}

GpuTexture& GpuTexture::operator=(GpuTexture&& other) noexcept {
    if (this != &other) {
        width_ = other.width_; height_ = other.height_; depth_ = other.depth_;
        format_ = other.format_; mip_levels_ = other.mip_levels_;
        usage_ = other.usage_; handle_ = other.handle_;
        backing_store_ = std::move(other.backing_store_);
        other.width_ = other.height_ = other.depth_ = 0;
        other.handle_ = 0;
    }
    return *this;
}

i64 GpuTexture::memory_size() const {
    i64 bpp = bytes_per_pixel(format_);
    i64 total = 0;
    i32 w = width_, h = height_;
    for (i32 m = 0; m < mip_levels_; ++m) {
        total += static_cast<i64>(w) * h * depth_ * bpp;
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
    }
    return total;
}

void GpuTexture::upload(const void* data, i64 data_size, i32 mip_level) {
    if (!data || data_size <= 0 || mip_level >= mip_levels_) return;
    i64 offset = 0;
    i32 w = width_, h = height_;
    i64 bpp = bytes_per_pixel(format_);
    for (i32 m = 0; m < mip_level; ++m) {
        offset += static_cast<i64>(w) * h * depth_ * bpp;
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
    }
    i64 mip_sz = static_cast<i64>(w) * h * depth_ * bpp;
    i64 copy_sz = std::min(data_size, mip_sz);
    if (offset + copy_sz <= static_cast<i64>(backing_store_.size())) {
        std::memcpy(backing_store_.data() + offset, data, static_cast<size_t>(copy_sz));
    }
}

void GpuTexture::download(void* data, i64 data_size, i32 mip_level) const {
    if (!data || data_size <= 0 || mip_level >= mip_levels_) return;
    i64 offset = 0;
    i32 w = width_, h = height_;
    i64 bpp = bytes_per_pixel(format_);
    for (i32 m = 0; m < mip_level; ++m) {
        offset += static_cast<i64>(w) * h * depth_ * bpp;
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
    }
    i64 mip_sz = static_cast<i64>(w) * h * depth_ * bpp;
    i64 copy_sz = std::min(data_size, mip_sz);
    if (offset + copy_sz <= static_cast<i64>(backing_store_.size())) {
        std::memcpy(data, backing_store_.data() + offset, static_cast<size_t>(copy_sz));
    }
}
// ============================================================
// GpuTexturePool
// ============================================================

bool GpuTexturePool::PoolKey::operator==(const PoolKey& o) const {
    return width == o.width && height == o.height && format == o.format && usage == o.usage;
}

size_t GpuTexturePool::PoolKeyHash::operator()(const PoolKey& k) const {
    size_t h = std::hash<i32>{}(k.width);
    h = hash_combine(h, std::hash<i32>{}(k.height));
    h = hash_combine(h, std::hash<i32>{}(static_cast<i32>(k.format)));
    h = hash_combine(h, std::hash<i32>{}(static_cast<i32>(k.usage)));
    return h;
}

GpuTexturePool::GpuTexturePool(i32 max_pool_size)
    : max_pool_size_(max_pool_size) {}

GpuTexturePool::~GpuTexturePool() { clear(); }

std::shared_ptr<GpuTexture> GpuTexturePool::acquire(i32 width, i32 height,
                                                     TextureFormat format, TextureUsage usage) {
    std::lock_guard<std::mutex> lock(mutex_);
    PoolKey key{width, height, format, usage};
    auto it = pool_.find(key);
    if (it != pool_.end() && !it->second.empty()) {
        auto entry = std::move(it->second.back());
        it->second.pop_back();
        active_count_++;
        return entry.texture;
    }
    active_count_++;
    return std::make_shared<GpuTexture>(width, height, format, usage);
}

void GpuTexturePool::release(std::shared_ptr<GpuTexture> texture) {
    if (!texture) return;
    std::lock_guard<std::mutex> lock(mutex_);
    active_count_--;
    PoolKey key{texture->width(), texture->height(), texture->format(), texture->usage()};
    auto& vec = pool_[key];
    i32 total_pooled = 0;
    for (auto& kv : pool_) total_pooled += static_cast<i32>(kv.second.size());
    if (total_pooled >= max_pool_size_) {
        evict_lru_();
    }
    vec.push_back({texture, std::chrono::steady_clock::now()});
}

void GpuTexturePool::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    pool_.clear();
}

TexturePoolStats GpuTexturePool::stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    TexturePoolStats s;
    s.active_textures = active_count_;
    for (auto& kv : pool_) {
        s.pooled_textures += static_cast<i32>(kv.second.size());
        for (auto& e : kv.second) {
            s.pooled_memory += e.texture->memory_size();
        }
    }
    s.total_textures = s.active_textures + s.pooled_textures;
    s.total_memory = s.pooled_memory; // active memory not tracked here
    return s;
}

void GpuTexturePool::evict_lru_() {
    // Find oldest entry across all buckets
    auto oldest_time = std::chrono::steady_clock::time_point::max();
    PoolKey oldest_key{};
    size_t oldest_idx = 0;
    bool found = false;
    for (auto& kv : pool_) {
        for (size_t i = 0; i < kv.second.size(); ++i) {
            if (kv.second[i].last_used < oldest_time) {
                oldest_time = kv.second[i].last_used;
                oldest_key = kv.first;
                oldest_idx = i;
                found = true;
            }
        }
    }
    if (found) {
        auto& vec = pool_[oldest_key];
        vec.erase(vec.begin() + static_cast<ptrdiff_t>(oldest_idx));
        if (vec.empty()) pool_.erase(oldest_key);
    }
}

// ============================================================
// GpuBufferPool
// ============================================================

GpuBufferPool::GpuBufferPool(i32 max_pool_size)
    : max_pool_size_(max_pool_size) {}

GpuBufferPool::~GpuBufferPool() { clear(); }

std::shared_ptr<GpuBuffer> GpuBufferPool::acquire(i64 size, BufferUsage usage) {
    std::lock_guard<std::mutex> lock(mutex_);
    // Find a buffer that is >= requested size with matching usage
    for (auto it = pool_.begin(); it != pool_.end(); ++it) {
        if (it->buffer->size() >= size && it->buffer->usage() == usage) {
            auto buf = it->buffer;
            pool_.erase(it);
            return buf;
        }
    }
    return std::make_shared<GpuBuffer>(size, usage);
}

void GpuBufferPool::release(std::shared_ptr<GpuBuffer> buffer) {
    if (!buffer) return;
    std::lock_guard<std::mutex> lock(mutex_);
    if (static_cast<i32>(pool_.size()) >= max_pool_size_) {
        evict_lru_();
    }
    pool_.push_back({buffer, std::chrono::steady_clock::now()});
}

void GpuBufferPool::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    pool_.clear();
}

void GpuBufferPool::evict_lru_() {
    if (pool_.empty()) return;
    auto oldest = pool_.begin();
    for (auto it = pool_.begin(); it != pool_.end(); ++it) {
        if (it->last_used < oldest->last_used) oldest = it;
    }
    pool_.erase(oldest);
}
// ============================================================
// CompiledShader
// ============================================================

CompiledShader::CompiledShader(std::vector<uint8_t> binary, ShaderReflection reflection)
    : binary_(std::move(binary)), reflection_(std::move(reflection)) {}

// ============================================================
// ShaderCompiler
// ============================================================

ShaderCompiler::ShaderCompiler() = default;
ShaderCompiler::~ShaderCompiler() = default;

std::string ShaderCompiler::compute_hash_(const ShaderSource& source,
                                          const std::unordered_map<std::string, std::string>& defines) const {
    // Simple hash: combine code + language + stage + defines
    std::ostringstream oss;
    oss << static_cast<i32>(source.language) << ":" << static_cast<i32>(source.stage)
        << ":" << source.entry_point << ":" << source.code;
    for (auto& kv : defines) {
        oss << ":" << kv.first << "=" << kv.second;
    }
    std::string s = oss.str();
    // FNV-1a hash
    size_t h = 14695981039346656037ULL;
    for (char c : s) {
        h ^= static_cast<size_t>(c);
        h *= 1099511628211ULL;
    }
    std::ostringstream hex;
    hex << std::hex << h;
    return hex.str();
}

std::string ShaderCompiler::preprocess_(const std::string& code,
                                        const std::unordered_map<std::string, std::string>& defines) const {
    std::string result = code;
    // Insert defines at the beginning
    std::ostringstream defs;
    for (auto& kv : defines) {
        defs << "#define " << kv.first << " " << kv.second << "\n";
    }
    // Simple include resolution
    if (include_callback_) {
        size_t pos = 0;
        std::string inc_tag = "#include ";
        while ((pos = result.find(inc_tag, pos)) != std::string::npos) {
            size_t eol = result.find("\n", pos);
            if (eol == std::string::npos) eol = result.size();
            std::string line = result.substr(pos, eol - pos);
            size_t start = line.find_first_of("\'<");
            size_t end = line.find_last_of("\'>");
            if (start != std::string::npos && end != std::string::npos && end > start) {
                std::string filename = line.substr(start + 1, end - start - 1);
                std::string included = include_callback_(filename);
                result.replace(pos, eol - pos, included);
            }
            pos += 1;
        }
    }
    return defs.str() + result;
}

CompiledShader ShaderCompiler::compile(const ShaderSource& source) {
    return compile(source, {});
}

CompiledShader ShaderCompiler::compile(const ShaderSource& source,
                                       const std::unordered_map<std::string, std::string>& defines) {
    std::string hash = compute_hash_(source, defines);
    {
        std::lock_guard<std::mutex> lock(cache_mutex_);
        auto it = cache_.find(hash);
        if (it != cache_.end()) return it->second;
    }
    std::string processed = preprocess_(source.code, defines);
    // Stub compilation: store processed source as binary blob
    std::vector<uint8_t> binary(processed.begin(), processed.end());
    ShaderReflection refl;
    refl.local_size_x = 16;
    refl.local_size_y = 16;
    refl.local_size_z = 1;
    CompiledShader compiled(std::move(binary), std::move(refl));
    {
        std::lock_guard<std::mutex> lock(cache_mutex_);
        cache_[hash] = compiled;
    }
    return compiled;
}

void ShaderCompiler::set_include_callback(std::function<std::string(const std::string&)> callback) {
    include_callback_ = std::move(callback);
}

void ShaderCompiler::clear_cache() {
    std::lock_guard<std::mutex> lock(cache_mutex_);
    cache_.clear();
}

i32 ShaderCompiler::cache_size() const {
    std::lock_guard<std::mutex> lock(cache_mutex_);
    return static_cast<i32>(cache_.size());
}
// ============================================================
// ComputeKernel
// ============================================================

ComputeKernel::ComputeKernel(const std::string& name) : name_(name) {}
ComputeKernel::~ComputeKernel() = default;

void ComputeKernel::set_shader(std::shared_ptr<CompiledShader> shader) {
    shader_ = std::move(shader);
}

void ComputeKernel::set_uniform(const std::string& name, f32 value) {
    UniformValue uv;
    uv.name = name;
    uv.data.resize(sizeof(f32));
    std::memcpy(uv.data.data(), &value, sizeof(f32));
    // Replace existing or add new
    for (auto& u : uniforms_) {
        if (u.name == name) { u = std::move(uv); return; }
    }
    uniforms_.push_back(std::move(uv));
}

void ComputeKernel::set_uniform(const std::string& name, i32 value) {
    UniformValue uv;
    uv.name = name;
    uv.data.resize(sizeof(i32));
    std::memcpy(uv.data.data(), &value, sizeof(i32));
    for (auto& u : uniforms_) {
        if (u.name == name) { u = std::move(uv); return; }
    }
    uniforms_.push_back(std::move(uv));
}

void ComputeKernel::set_uniform(const std::string& name, const f32* data, i32 count) {
    UniformValue uv;
    uv.name = name;
    uv.data.resize(static_cast<size_t>(count) * sizeof(f32));
    std::memcpy(uv.data.data(), data, uv.data.size());
    for (auto& u : uniforms_) {
        if (u.name == name) { u = std::move(uv); return; }
    }
    uniforms_.push_back(std::move(uv));
}

void ComputeKernel::bind_texture(i32 binding, std::shared_ptr<GpuTexture> texture) {
    bound_textures_[binding] = std::move(texture);
}

void ComputeKernel::bind_buffer(i32 binding, std::shared_ptr<GpuBuffer> buffer) {
    bound_buffers_[binding] = std::move(buffer);
}

void ComputeKernel::dispatch(i32 groups_x, i32 groups_y, i32 groups_z) {
    // Stub: in a real implementation this would submit GPU work
    // Validate state
    assert(shader_ && shader_->is_valid());
    assert(groups_x > 0 && groups_y > 0 && groups_z > 0);
    // GPU dispatch would happen here
}

void ComputeKernel::dispatch(const DispatchParams& params) {
    dispatch(params.groups_x, params.groups_y, params.groups_z);
}

// ============================================================
// ComputePipeline
// ============================================================

ComputePipeline::ComputePipeline(const std::string& name) : name_(name) {}
ComputePipeline::~ComputePipeline() = default;

void ComputePipeline::add_pass(std::shared_ptr<ComputeKernel> kernel,
                               const DispatchParams& dispatch_size) {
    PassInfo info;
    info.kernel = std::move(kernel);
    info.dispatch_size = dispatch_size;
    info.barrier_before = BarrierType::General;
    passes_.push_back(std::move(info));
}

void ComputePipeline::add_pass(const PassInfo& pass) {
    passes_.push_back(pass);
}

void ComputePipeline::execute() {
    insert_barriers_();
    for (auto& pass : passes_) {
        if (pass.kernel) {
            pass.kernel->dispatch(pass.dispatch_size);
        }
    }
}

void ComputePipeline::clear() {
    passes_.clear();
}

void ComputePipeline::insert_barriers_() {
    // Automatic barrier insertion between passes
    // In a real implementation, this would analyze resource dependencies
    // and insert appropriate memory/execution barriers
    for (size_t i = 1; i < passes_.size(); ++i) {
        // Default: general barrier between all passes
        if (passes_[i].barrier_before == BarrierType::General) {
            // Insert a full pipeline barrier (stub)
        }
    }
}
// ============================================================
// GpuProfiler
// ============================================================

GpuProfiler::GpuProfiler() = default;
GpuProfiler::~GpuProfiler() = default;

void GpuProfiler::begin_event(const std::string& name) {
    if (!enabled_) return;
    std::lock_guard<std::mutex> lock(mutex_);
    EventEntry entry;
    entry.name = name;
    entry.start = std::chrono::steady_clock::now();
    entry.depth = current_depth_;
    current_frame_events_.push_back(entry);
    current_depth_++;
}

void GpuProfiler::end_event(const std::string& name) {
    if (!enabled_) return;
    std::lock_guard<std::mutex> lock(mutex_);
    current_depth_--;
    // Find the matching begin event (search backwards)
    for (auto it = current_frame_events_.rbegin(); it != current_frame_events_.rend(); ++it) {
        if (it->name == name && it->end == std::chrono::steady_clock::time_point{}) {
            it->end = std::chrono::steady_clock::now();
            break;
        }
    }
}

void GpuProfiler::begin_frame() {
    if (!enabled_) return;
    std::lock_guard<std::mutex> lock(mutex_);
    current_frame_events_.clear();
    current_depth_ = 0;
}

void GpuProfiler::end_frame() {
    if (!enabled_) return;
    std::lock_guard<std::mutex> lock(mutex_);
    last_frame_events_ = current_frame_events_;
}

TimingResult GpuProfiler::frame_stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    TimingResult root;
    root.name = "Frame";
    root.gpu_ms = 0.0;
    // Build hierarchical timing from flat event list
    std::vector<TimingResult*> stack;
    stack.push_back(&root);
    for (auto& ev : last_frame_events_) {
        auto duration = std::chrono::duration<f64, std::milli>(ev.end - ev.start);
        TimingResult tr;
        tr.name = ev.name;
        tr.gpu_ms = duration.count();
        // Adjust stack to correct depth
        while (static_cast<i32>(stack.size()) > ev.depth + 1) {
            stack.pop_back();
        }
        stack.back()->children.push_back(tr);
        stack.push_back(&stack.back()->children.back());
    }
    // Sum root timing
    for (auto& child : root.children) {
        root.gpu_ms += child.gpu_ms;
    }
    return root;
}

std::vector<TimingResult> GpuProfiler::all_events() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<TimingResult> results;
    for (auto& ev : last_frame_events_) {
        auto duration = std::chrono::duration<f64, std::milli>(ev.end - ev.start);
        TimingResult tr;
        tr.name = ev.name;
        tr.gpu_ms = duration.count();
        results.push_back(tr);
    }
    return results;
}

std::string GpuProfiler::bottleneck_report() const {
    auto stats = frame_stats();
    std::ostringstream oss;
    oss << "GPU Frame Report: " << stats.gpu_ms << "ms total\n";
    // Find the slowest event
    f64 max_ms = 0.0;
    std::string slowest;
    for (auto& child : stats.children) {
        if (child.gpu_ms > max_ms) {
            max_ms = child.gpu_ms;
            slowest = child.name;
        }
    }
    if (!slowest.empty()) {
        oss << "Bottleneck: " << slowest << " (" << max_ms << "ms, "
            << (stats.gpu_ms > 0 ? (max_ms / stats.gpu_ms * 100.0) : 0.0) << "%)\n";
    }
    return oss.str();
}
// ============================================================
// GpuResourceManager
// ============================================================

GpuResourceManager::GpuResourceManager() = default;
GpuResourceManager::~GpuResourceManager() = default;

void GpuResourceManager::set_memory_budget(i64 bytes) {
    memory_budget_ = bytes;
    check_memory_budget_();
}

f32 GpuResourceManager::usage_ratio() const {
    if (memory_budget_ <= 0) return 0.0f;
    return static_cast<f32>(current_usage_) / static_cast<f32>(memory_budget_);
}

void GpuResourceManager::garbage_collect() {
    auto tex_stats = texture_pool_.stats();
    if (tex_stats.pooled_textures > tex_stats.active_textures) {
        texture_pool_.clear();
    }
    buffer_pool_.clear();
    check_memory_budget_();
}

void GpuResourceManager::defragment() {
    garbage_collect();
}

void GpuResourceManager::check_memory_budget_() {
    if (memory_budget_ > 0 && current_usage_ > static_cast<i64>(memory_budget_ * 0.9)) {
        on_memory_warning.emit(current_usage_);
    }
}

std::shared_ptr<ComputeKernel> GpuResourceManager::get_builtin_kernel(BuiltinKernel kernel) {
    init_builtin_kernels_();
    auto it = builtin_kernels_.find(static_cast<i32>(kernel));
    if (it != builtin_kernels_.end()) return it->second;
    return nullptr;
}
void GpuResourceManager::init_builtin_kernels_() {
    if (builtins_initialized_) return;
    builtins_initialized_ = true;

    // --- Blit kernel ---
    {
        auto kernel = std::make_shared<ComputeKernel>("builtin_blit");
        ShaderSource src;
        src.code =
            "// Blit: copy src texture to dst texture\n"
            "layout(local_size_x=16, local_size_y=16) in;\n"
            "layout(binding=0) uniform sampler2D src_tex;\n"
            "layout(binding=1, rgba32f) uniform image2D dst_tex;\n"
            "void main() {\n"
            "    ivec2 pos = ivec2(gl_GlobalInvocationID.xy);\n"
            "    vec4 color = texelFetch(src_tex, pos, 0);\n"
            "    imageStore(dst_tex, pos, color);\n"
            "}\n";
        auto compiled = std::make_shared<CompiledShader>(compiler_.compile(src));
        kernel->set_shader(compiled);
        builtin_kernels_[static_cast<i32>(BuiltinKernel::Blit)] = kernel;
    }

    // --- Color convert kernel ---
    {
        auto kernel = std::make_shared<ComputeKernel>("builtin_color_convert");
        ShaderSource src;
        src.code =
            "// Color space conversion (sRGB, Linear, Rec709, ACEScg)\n"
            "layout(local_size_x=16, local_size_y=16) in;\n"
            "uniform int src_space; uniform int dst_space;\n"
            "vec3 srgb_to_linear(vec3 c) { return pow(c, vec3(2.2)); }\n"
            "vec3 linear_to_srgb(vec3 c) { return pow(c, vec3(1.0/2.2)); }\n"
            "void main() { /* dispatch per pixel */ }\n";
        auto compiled = std::make_shared<CompiledShader>(compiler_.compile(src));
        kernel->set_shader(compiled);
        builtin_kernels_[static_cast<i32>(BuiltinKernel::ColorConvert)] = kernel;
    }

    // --- Resize kernel ---
    {
        auto kernel = std::make_shared<ComputeKernel>("builtin_resize");
        ShaderSource src;
        src.code =
            "// Resize with bilinear/bicubic/lanczos filter\n"
            "layout(local_size_x=16, local_size_y=16) in;\n"
            "uniform vec2 src_size; uniform vec2 dst_size;\n"
            "uniform int filter_type; // 0=bilinear, 1=bicubic, 2=lanczos\n"
            "float lanczos(float x, float a) {\n"
            "    if (x == 0.0) return 1.0;\n"
            "    float px = 3.14159265 * x;\n"
            "    return a * sin(px) * sin(px/a) / (px * px);\n"
            "}\n"
            "void main() { /* dispatch per dst pixel */ }\n";
        auto compiled = std::make_shared<CompiledShader>(compiler_.compile(src));
        kernel->set_shader(compiled);
        builtin_kernels_[static_cast<i32>(BuiltinKernel::Resize)] = kernel;
    }
    // --- Gaussian blur kernel ---
    {
        auto kernel = std::make_shared<ComputeKernel>("builtin_gaussian_blur");
        ShaderSource src;
        src.code =
            "// Two-pass separable Gaussian blur\n"
            "layout(local_size_x=256) in;\n"
            "uniform float radius;\n"
            "uniform int direction;\n"
            "shared vec4 shared_data[320];\n"
            "float gaussian(float x, float sigma) {\n"
            "    return exp(-x*x / (2.0*sigma*sigma));\n"
            "}\n"
            "void main() { /* shared memory optimized blur */ }\n";
        auto compiled = std::make_shared<CompiledShader>(compiler_.compile(src));
        kernel->set_shader(compiled);
        builtin_kernels_[static_cast<i32>(BuiltinKernel::GaussianBlur)] = kernel;
    }

    // --- Alpha composite kernel ---
    {
        auto kernel = std::make_shared<ComputeKernel>("builtin_alpha_composite");
        ShaderSource src;
        src.code =
            "// Porter-Duff alpha compositing (over operation)\n"
            "layout(local_size_x=16, local_size_y=16) in;\n"
            "uniform float opacity;\n"
            "void main() {\n"
            "    // dst = fg*fg.a*opacity + bg*(1-fg.a*opacity)\n"
            "}\n";
        auto compiled = std::make_shared<CompiledShader>(compiler_.compile(src));
        kernel->set_shader(compiled);
        builtin_kernels_[static_cast<i32>(BuiltinKernel::AlphaComposite)] = kernel;
    }
}
// ============================================================
// Convenience operations
// ============================================================

void GpuResourceManager::blit(std::shared_ptr<GpuTexture> src, std::shared_ptr<GpuTexture> dst) {
    profiler_.begin_event("blit");
    auto kernel = get_builtin_kernel(BuiltinKernel::Blit);
    if (kernel) {
        kernel->bind_texture(0, src);
        kernel->bind_texture(1, dst);
        i32 gx = (dst->width() + 15) / 16;
        i32 gy = (dst->height() + 15) / 16;
        kernel->dispatch(gx, gy, 1);
    }
    profiler_.end_event("blit");
}

void GpuResourceManager::color_convert(std::shared_ptr<GpuTexture> src,
                                       std::shared_ptr<GpuTexture> dst,
                                       const std::string& src_space,
                                       const std::string& dst_space) {
    profiler_.begin_event("color_convert");
    auto kernel = get_builtin_kernel(BuiltinKernel::ColorConvert);
    if (kernel) {
        kernel->bind_texture(0, src);
        kernel->bind_texture(1, dst);
        auto space_id = [](const std::string& s) -> i32 {
            if (s == "sRGB") return 0;
            if (s == "Linear") return 1;
            if (s == "Rec709") return 2;
            if (s == "ACEScg") return 3;
            return 0;
        };
        kernel->set_uniform("src_space", space_id(src_space));
        kernel->set_uniform("dst_space", space_id(dst_space));
        i32 gx = (dst->width() + 15) / 16;
        i32 gy = (dst->height() + 15) / 16;
        kernel->dispatch(gx, gy, 1);
    }
    profiler_.end_event("color_convert");
}
void GpuResourceManager::resize(std::shared_ptr<GpuTexture> src,
                                std::shared_ptr<GpuTexture> dst,
                                const std::string& filter) {
    profiler_.begin_event("resize");
    auto kernel = get_builtin_kernel(BuiltinKernel::Resize);
    if (kernel) {
        kernel->bind_texture(0, src);
        kernel->bind_texture(1, dst);
        f32 src_sz[2] = {static_cast<f32>(src->width()), static_cast<f32>(src->height())};
        f32 dst_sz[2] = {static_cast<f32>(dst->width()), static_cast<f32>(dst->height())};
        kernel->set_uniform("src_size", src_sz, 2);
        kernel->set_uniform("dst_size", dst_sz, 2);
        i32 filter_type = 0;
        if (filter == "bicubic") filter_type = 1;
        else if (filter == "lanczos") filter_type = 2;
        kernel->set_uniform("filter_type", filter_type);
        i32 gx = (dst->width() + 15) / 16;
        i32 gy = (dst->height() + 15) / 16;
        kernel->dispatch(gx, gy, 1);
    }
    profiler_.end_event("resize");
}

void GpuResourceManager::gaussian_blur(std::shared_ptr<GpuTexture> src,
                                       std::shared_ptr<GpuTexture> dst,
                                       f32 radius) {
    profiler_.begin_event("gaussian_blur");
    auto kernel = get_builtin_kernel(BuiltinKernel::GaussianBlur);
    if (kernel) {
        auto temp = texture_pool_.acquire(src->width(), src->height(), src->format(),
                                          TextureUsage::Storage);
        kernel->bind_texture(0, src);
        kernel->bind_texture(1, temp);
        kernel->set_uniform("radius", radius);
        kernel->set_uniform("direction", 0);
        i32 gx = (src->width() + 255) / 256;
        kernel->dispatch(gx, src->height(), 1);

        kernel->bind_texture(0, temp);
        kernel->bind_texture(1, dst);
        kernel->set_uniform("direction", 1);
        i32 gy = (src->height() + 255) / 256;
        kernel->dispatch(src->width(), gy, 1);

        texture_pool_.release(temp);
    }
    profiler_.end_event("gaussian_blur");
}

void GpuResourceManager::alpha_composite(std::shared_ptr<GpuTexture> fg,
                                         std::shared_ptr<GpuTexture> bg,
                                         std::shared_ptr<GpuTexture> dst,
                                         f32 opacity) {
    profiler_.begin_event("alpha_composite");
    auto kernel = get_builtin_kernel(BuiltinKernel::AlphaComposite);
    if (kernel) {
        kernel->bind_texture(0, fg);
        kernel->bind_texture(1, bg);
        kernel->bind_texture(2, dst);
        kernel->set_uniform("opacity", opacity);
        i32 gx = (dst->width() + 15) / 16;
        i32 gy = (dst->height() + 15) / 16;
        kernel->dispatch(gx, gy, 1);
    }
    profiler_.end_event("alpha_composite");
}

} // namespace hola
