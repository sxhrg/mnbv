// hola/gpu/texture.cpp - Texture management (CPU-side fallback)
#include "hola/gpu/texture.h"
#include "hola/img/pixel.h"

#include <algorithm>
#include <cstring>

namespace hola {

u64 Texture::next_id_ = 1;

// ============================================================
// TextureFormat2 helpers
// ============================================================

i32 texture_format_bytes_per_pixel(TextureFormat2 fmt) {
    switch (fmt) {
        case TextureFormat2::RGBA8:           return 4;
        case TextureFormat2::BGRA8:           return 4;
        case TextureFormat2::RGBA16F:         return 8;
        case TextureFormat2::RGBA32F:         return 16;
        case TextureFormat2::R8:              return 1;
        case TextureFormat2::R16F:            return 2;
        case TextureFormat2::R32F:            return 4;
        case TextureFormat2::RG8:             return 2;
        case TextureFormat2::RG16F:           return 4;
        case TextureFormat2::RG32F:           return 8;
        case TextureFormat2::Depth24Stencil8: return 4;
        case TextureFormat2::Depth32F:        return 4;
    }
    return 4;
}

const char* texture_format_name(TextureFormat2 fmt) {
    switch (fmt) {
        case TextureFormat2::RGBA8:           return "RGBA8";
        case TextureFormat2::BGRA8:           return "BGRA8";
        case TextureFormat2::RGBA16F:         return "RGBA16F";
        case TextureFormat2::RGBA32F:         return "RGBA32F";
        case TextureFormat2::R8:              return "R8";
        case TextureFormat2::R16F:            return "R16F";
        case TextureFormat2::R32F:            return "R32F";
        case TextureFormat2::RG8:             return "RG8";
        case TextureFormat2::RG16F:           return "RG16F";
        case TextureFormat2::RG32F:           return "RG32F";
        case TextureFormat2::Depth24Stencil8: return "Depth24Stencil8";
        case TextureFormat2::Depth32F:        return "Depth32F";
    }
    return "Unknown";
}

// ============================================================
// Texture
// ============================================================

Result<std::shared_ptr<Texture>> Texture::create(const TextureDesc& desc) {
    if (desc.width <= 0 || desc.height <= 0) {
        return Status::invalid_argument("Texture dimensions must be positive", "gpu");
    }
    if (desc.mip_levels < 1) {
        return Status::invalid_argument("Texture must have at least 1 mip level", "gpu");
    }

    auto tex = std::shared_ptr<Texture>(new Texture());
    tex->desc_ = desc;
    tex->id_ = next_id_++;

    // Allocate CPU-side buffer for all mip levels
    i64 total = tex->estimated_memory();
    tex->cpu_data_.resize(static_cast<size_t>(total), 0);

    return tex;
}

Result<std::shared_ptr<Texture>> Texture::from_image(const img::Image& image) {
    TextureDesc desc;
    desc.width = image.width();
    desc.height = image.height();

    // Map PixelFormat to TextureFormat2
    switch (image.format()) {
        case PixelFormat::RGBA8:   desc.format = TextureFormat2::RGBA8; break;
        case PixelFormat::BGRA8:   desc.format = TextureFormat2::BGRA8; break;
        case PixelFormat::RGBA16F: desc.format = TextureFormat2::RGBA16F; break;
        case PixelFormat::RGBA32F: desc.format = TextureFormat2::RGBA32F; break;
        case PixelFormat::R32F:    desc.format = TextureFormat2::R32F; break;
        case PixelFormat::Alpha8:  desc.format = TextureFormat2::R8; break;
        default:
            desc.format = TextureFormat2::RGBA8;
            break;
    }

    auto result = create(desc);
    if (!result.ok()) return result.error();

    auto tex = result.value();

    // Upload image data row by row
    i32 bpp = texture_format_bytes_per_pixel(desc.format);
    i32 dst_stride = desc.width * bpp;
    i32 src_stride = image.stride();
    i32 copy_bytes = std::min(dst_stride, src_stride);

    for (i32 y = 0; y < desc.height; ++y) {
        const u8* src_row = image.row(y);
        u8* dst_row = tex->cpu_data_.data() + static_cast<size_t>(y) * dst_stride;
        std::memcpy(dst_row, src_row, static_cast<size_t>(copy_bytes));
    }

    return tex;
}

Result<void> Texture::upload(const u8* data, i32 row_stride) {
    if (!data) {
        return Status::invalid_argument("Upload data is null", "gpu");
    }

    i32 bpp = texture_format_bytes_per_pixel(desc_.format);
    i32 dst_stride = desc_.width * bpp;
    i32 src_stride = (row_stride > 0) ? row_stride : dst_stride;

    for (i32 y = 0; y < desc_.height; ++y) {
        const u8* src_row = data + static_cast<size_t>(y) * src_stride;
        u8* dst_row = cpu_data_.data() + static_cast<size_t>(y) * dst_stride;
        std::memcpy(dst_row, src_row, static_cast<size_t>(dst_stride));
    }

    return {};
}

Result<std::shared_ptr<img::Image>> Texture::download() const {
    PixelFormat pf;
    switch (desc_.format) {
        case TextureFormat2::RGBA8:   pf = PixelFormat::RGBA8; break;
        case TextureFormat2::BGRA8:   pf = PixelFormat::BGRA8; break;
        case TextureFormat2::RGBA16F: pf = PixelFormat::RGBA16F; break;
        case TextureFormat2::RGBA32F: pf = PixelFormat::RGBA32F; break;
        case TextureFormat2::R32F:    pf = PixelFormat::R32F; break;
        case TextureFormat2::R8:      pf = PixelFormat::Alpha8; break;
        default:
            return Status::unsupported("Cannot download this texture format to Image", "gpu");
    }

    auto img_result = img::Image::create(desc_.width, desc_.height, pf);
    if (!img_result.ok()) return img_result.error();

    auto image = img_result.value();
    i32 bpp = texture_format_bytes_per_pixel(desc_.format);
    i32 src_stride = desc_.width * bpp;

    for (i32 y = 0; y < desc_.height; ++y) {
        const u8* src_row = cpu_data_.data() + static_cast<size_t>(y) * src_stride;
        u8* dst_row = image->row(y);
        i32 copy_bytes = std::min(src_stride, image->stride());
        std::memcpy(dst_row, src_row, static_cast<size_t>(copy_bytes));
    }

    return image;
}

Result<void> Texture::generate_mipmaps() {
    if (desc_.mip_levels <= 1) {
        return {};
    }

    i32 bpp = texture_format_bytes_per_pixel(desc_.format);
    i32 channels = 0;
    bool is_float = false;
    switch (desc_.format) {
        case TextureFormat2::RGBA8:  channels = 4; break;
        case TextureFormat2::BGRA8:  channels = 4; break;
        case TextureFormat2::R8:     channels = 1; break;
        case TextureFormat2::RG8:    channels = 2; break;
        case TextureFormat2::RGBA32F: channels = 4; is_float = true; break;
        case TextureFormat2::R32F:   channels = 1; is_float = true; break;
        case TextureFormat2::RG32F:  channels = 2; is_float = true; break;
        default:
            return Status::unsupported("Mipmap generation not supported for this format", "gpu");
    }

    i64 offset = 0;
    i32 prev_w = desc_.width;
    i32 prev_h = desc_.height;

    for (i32 mip = 1; mip < desc_.mip_levels; ++mip) {
        i64 prev_size = static_cast<i64>(prev_w) * prev_h * bpp;
        const u8* src = cpu_data_.data() + offset;
        offset += prev_size;

        i32 cur_w = std::max(1, prev_w / 2);
        i32 cur_h = std::max(1, prev_h / 2);
        u8* dst = cpu_data_.data() + offset;

        // Box filter downsample
        if (is_float) {
            i32 float_channels = bpp / static_cast<i32>(sizeof(f32));
            for (i32 y = 0; y < cur_h; ++y) {
                for (i32 x = 0; x < cur_w; ++x) {
                    i32 sx = std::min(x * 2, prev_w - 1);
                    i32 sy = std::min(y * 2, prev_h - 1);
                    i32 sx1 = std::min(sx + 1, prev_w - 1);
                    i32 sy1 = std::min(sy + 1, prev_h - 1);

                    const f32* p00 = reinterpret_cast<const f32*>(src + (static_cast<size_t>(sy)  * prev_w + sx)  * bpp);
                    const f32* p10 = reinterpret_cast<const f32*>(src + (static_cast<size_t>(sy)  * prev_w + sx1) * bpp);
                    const f32* p01 = reinterpret_cast<const f32*>(src + (static_cast<size_t>(sy1) * prev_w + sx)  * bpp);
                    const f32* p11 = reinterpret_cast<const f32*>(src + (static_cast<size_t>(sy1) * prev_w + sx1) * bpp);
                    f32* out = reinterpret_cast<f32*>(dst + (static_cast<size_t>(y) * cur_w + x) * bpp);

                    for (i32 c = 0; c < float_channels; ++c) {
                        out[c] = (p00[c] + p10[c] + p01[c] + p11[c]) * 0.25f;
                    }
                }
            }
        } else {
            for (i32 y = 0; y < cur_h; ++y) {
                for (i32 x = 0; x < cur_w; ++x) {
                    i32 sx = std::min(x * 2, prev_w - 1);
                    i32 sy = std::min(y * 2, prev_h - 1);
                    i32 sx1 = std::min(sx + 1, prev_w - 1);
                    i32 sy1 = std::min(sy + 1, prev_h - 1);

                    const u8* p00 = src + (static_cast<size_t>(sy)  * prev_w + sx)  * bpp;
                    const u8* p10 = src + (static_cast<size_t>(sy)  * prev_w + sx1) * bpp;
                    const u8* p01 = src + (static_cast<size_t>(sy1) * prev_w + sx)  * bpp;
                    const u8* p11 = src + (static_cast<size_t>(sy1) * prev_w + sx1) * bpp;
                    u8* out = dst + (static_cast<size_t>(y) * cur_w + x) * bpp;

                    for (i32 c = 0; c < channels; ++c) {
                        out[c] = static_cast<u8>((static_cast<i32>(p00[c]) + p10[c] + p01[c] + p11[c] + 2) / 4);
                    }
                }
            }
        }

        prev_w = cur_w;
        prev_h = cur_h;
    }

    return {};
}

i64 Texture::estimated_memory() const {
    i32 bpp = texture_format_bytes_per_pixel(desc_.format);
    i64 total = 0;
    i32 w = desc_.width;
    i32 h = desc_.height;
    for (i32 m = 0; m < desc_.mip_levels; ++m) {
        total += static_cast<i64>(w) * h * bpp;
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
    }
    return total;
}

// ============================================================
// TextureCache
// ============================================================

TextureCache::TextureCache(i64 max_memory)
    : max_memory_(max_memory) {}

std::shared_ptr<Texture> TextureCache::get_or_create(const TextureDesc& desc, const std::string& key) {
    // Look for existing entry
    for (auto& entry : entries_) {
        if (entry.key == key) {
            entry.last_access = ++access_counter_;
            return entry.texture;
        }
    }

    // Create new texture
    auto result = Texture::create(desc);
    if (!result.ok()) return nullptr;

    auto tex = result.value();
    entries_.push_back({tex, key, ++access_counter_});

    // Evict if over budget
    evict_to_budget();

    return tex;
}

void TextureCache::release(const std::string& key) {
    entries_.erase(
        std::remove_if(entries_.begin(), entries_.end(),
            [&](const Entry& e) { return e.key == key; }),
        entries_.end());
}

i64 TextureCache::used_memory() const {
    i64 total = 0;
    for (auto& entry : entries_) {
        if (entry.texture) {
            total += entry.texture->estimated_memory();
        }
    }
    return total;
}

i32 TextureCache::texture_count() const {
    return static_cast<i32>(entries_.size());
}

void TextureCache::evict_to_budget() {
    while (!entries_.empty() && used_memory() > max_memory_) {
        // Find LRU entry
        auto lru = entries_.begin();
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->last_access < lru->last_access) {
                lru = it;
            }
        }
        entries_.erase(lru);
    }
}

void TextureCache::clear() {
    entries_.clear();
}

} // namespace hola
