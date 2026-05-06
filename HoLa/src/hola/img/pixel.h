#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <cstddef>

namespace hola::img {

struct PixelFormatInfo {
    PixelFormat format;
    i32 channels;
    i32 bits_per_channel;
    i32 bytes_per_pixel;
    bool is_float;
    bool has_alpha;
    bool is_planar;
    const char* name;
};

const PixelFormatInfo& get_format_info(PixelFormat fmt);

// Calculate stride (bytes per row) with optional alignment
i32 calc_stride(i32 width, PixelFormat fmt, i32 alignment = 1);

// Calculate total buffer size for an image
i64 calc_buffer_size(i32 width, i32 height, PixelFormat fmt, i32 alignment = 1);

} // namespace hola::img
