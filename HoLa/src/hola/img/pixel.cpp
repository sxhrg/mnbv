#include "hola/img/pixel.h"
#include <cassert>

namespace hola::img {

static const PixelFormatInfo s_format_table[] = {
    // None
    {PixelFormat::None, 0, 0, 0, false, false, false, "None"},
    // RGBA8
    {PixelFormat::RGBA8, 4, 8, 4, false, true, false, "RGBA8"},
    // BGRA8
    {PixelFormat::BGRA8, 4, 8, 4, false, true, false, "BGRA8"},
    // RGB8
    {PixelFormat::RGB8, 3, 8, 3, false, false, false, "RGB8"},
    // YUV420P
    {PixelFormat::YUV420P, 3, 8, 1, false, false, true, "YUV420P"},
    // YUV422P
    {PixelFormat::YUV422P, 3, 8, 1, false, false, true, "YUV422P"},
    // YUV444P
    {PixelFormat::YUV444P, 3, 8, 1, false, false, true, "YUV444P"},
    // NV12
    {PixelFormat::NV12, 3, 8, 1, false, false, true, "NV12"},
    // YUV420P10
    {PixelFormat::YUV420P10, 3, 10, 2, false, false, true, "YUV420P10"},
    // YUV422P10
    {PixelFormat::YUV422P10, 3, 10, 2, false, false, true, "YUV422P10"},
    // YUV444P10
    {PixelFormat::YUV444P10, 3, 10, 2, false, false, true, "YUV444P10"},
    // RGBA16F
    {PixelFormat::RGBA16F, 4, 16, 8, true, true, false, "RGBA16F"},
    // RGB16F
    {PixelFormat::RGB16F, 3, 16, 6, true, false, false, "RGB16F"},
    // RGBA32F
    {PixelFormat::RGBA32F, 4, 32, 16, true, true, false, "RGBA32F"},
    // RGB32F
    {PixelFormat::RGB32F, 3, 32, 12, true, false, false, "RGB32F"},
    // R32F
    {PixelFormat::R32F, 1, 32, 4, true, false, false, "R32F"},
    // Alpha8
    {PixelFormat::Alpha8, 1, 8, 1, false, true, false, "Alpha8"},
    // Alpha16F
    {PixelFormat::Alpha16F, 1, 16, 2, true, true, false, "Alpha16F"},
};

const PixelFormatInfo& get_format_info(PixelFormat fmt) {
    // None is -1, map it to index 0; enum values 0..N map to index 1..N+1
    if (fmt == PixelFormat::None) return s_format_table[0];
    i32 idx = static_cast<i32>(fmt) + 1;
    assert(idx >= 0 && idx < static_cast<i32>(std::size(s_format_table)));
    return s_format_table[idx];
}

i32 calc_stride(i32 width, PixelFormat fmt, i32 alignment) {
    const auto& info = get_format_info(fmt);
    i32 raw = width * info.bytes_per_pixel;
    if (alignment <= 1) return raw;
    return (raw + alignment - 1) / alignment * alignment;
}

i64 calc_buffer_size(i32 width, i32 height, PixelFormat fmt, i32 alignment) {
    return static_cast<i64>(calc_stride(width, fmt, alignment)) * height;
}

} // namespace hola::img
