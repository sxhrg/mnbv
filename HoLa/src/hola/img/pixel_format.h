// hola/img/pixel_format.h - 像素格式工具集与图像描述符
#pragma once

#include "hola/core/types.h"

#include <string>
#include <string_view>

namespace hola::img {

struct PixelFormatInfo {
    PixelFormat format;
    std::string name;
    i32 channels;
    i32 bits_per_channel;
    i32 bits_per_pixel;
    bool is_float;
    bool has_alpha;
    bool is_planar;
    bool is_yuv;
};

const PixelFormatInfo& pixel_format_info(PixelFormat fmt);
PixelFormat pixel_format_from_name(std::string_view name);
i32 bytes_per_pixel(PixelFormat fmt);
bool can_convert(PixelFormat from, PixelFormat to);

struct ImageDesc {
    i32 width = 0;
    i32 height = 0;
    PixelFormat format = PixelFormat::None;
    i32 stride = 0; // 0 = auto

    i32 computed_stride() const;
    i64 total_bytes() const;
    bool is_valid() const;
};

} // namespace hola::img
