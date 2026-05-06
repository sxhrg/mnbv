#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/img/image.h"
#include <memory>
#include <string>
#include <vector>

namespace hola {

// Texture format (GPU-side)
enum class TextureFormat2 : u8 {
    RGBA8,
    BGRA8,
    RGBA16F,
    RGBA32F,
    R8,
    R16F,
    R32F,
    RG8,
    RG16F,
    RG32F,
    Depth24Stencil8,
    Depth32F,
};

i32 texture_format_bytes_per_pixel(TextureFormat2 fmt);
const char* texture_format_name(TextureFormat2 fmt);

// Texture descriptor
struct TextureDesc {
    i32 width = 0;
    i32 height = 0;
    TextureFormat2 format = TextureFormat2::RGBA8;
    i32 mip_levels = 1;
    bool render_target = false;
    std::string label;              // debug label
};

// Abstract texture handle (CPU-side representation)
class Texture {
public:
    static Result<std::shared_ptr<Texture>> create(const TextureDesc& desc);
    static Result<std::shared_ptr<Texture>> from_image(const img::Image& image);

    const TextureDesc& desc() const { return desc_; }
    i32 width() const { return desc_.width; }
    i32 height() const { return desc_.height; }
    TextureFormat2 format() const { return desc_.format; }

    // Upload pixel data
    Result<void> upload(const u8* data, i32 row_stride = 0);

    // Download to CPU image
    Result<std::shared_ptr<img::Image>> download() const;

    // Generate mipmaps
    Result<void> generate_mipmaps();

    // Get estimated GPU memory usage
    i64 estimated_memory() const;

    // Unique ID for tracking
    u64 id() const { return id_; }

private:
    Texture() = default;
    TextureDesc desc_;
    std::vector<u8> cpu_data_;      // CPU-side copy (for software fallback)
    u64 id_ = 0;
    static u64 next_id_;
};

// Texture cache (LRU eviction)
class TextureCache {
public:
    explicit TextureCache(i64 max_memory = 512 * 1024 * 1024); // 512MB default

    std::shared_ptr<Texture> get_or_create(const TextureDesc& desc, const std::string& key);
    void release(const std::string& key);

    i64 used_memory() const;
    i64 max_memory() const { return max_memory_; }
    i32 texture_count() const;
    void evict_to_budget();
    void clear();

private:
    struct Entry {
        std::shared_ptr<Texture> texture;
        std::string key;
        i64 last_access = 0;
    };
    std::vector<Entry> entries_;
    i64 max_memory_;
    i64 access_counter_ = 0;
};

} // namespace hola
