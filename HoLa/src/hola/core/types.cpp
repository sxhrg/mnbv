// hola/core/types.cpp
#include "hola/core/types.h"

namespace hola {

i64 VideoParams::frame_size_bytes() const {
    if (!is_valid()) return 0;

    i32 bytes_per_pixel = 0;
    switch (format) {
        case PixelFormat::RGBA8:
        case PixelFormat::BGRA8:    bytes_per_pixel = 4; break;
        case PixelFormat::RGB8:     bytes_per_pixel = 3; break;
        case PixelFormat::RGBA16F:  bytes_per_pixel = 8; break;
        case PixelFormat::RGB16F:   bytes_per_pixel = 6; break;
        case PixelFormat::RGBA32F:  bytes_per_pixel = 16; break;
        case PixelFormat::RGB32F:   bytes_per_pixel = 12; break;
        case PixelFormat::R32F:     bytes_per_pixel = 4; break;
        case PixelFormat::Alpha8:   bytes_per_pixel = 1; break;
        case PixelFormat::Alpha16F: bytes_per_pixel = 2; break;
        // 平面格式需要特殊计算
        case PixelFormat::YUV420P:  return static_cast<i64>(width) * height * 3 / 2;
        case PixelFormat::YUV422P:  return static_cast<i64>(width) * height * 2;
        case PixelFormat::YUV444P:  return static_cast<i64>(width) * height * 3;
        case PixelFormat::NV12:     return static_cast<i64>(width) * height * 3 / 2;
        case PixelFormat::YUV420P10: return static_cast<i64>(width) * height * 3;
        case PixelFormat::YUV422P10: return static_cast<i64>(width) * height * 4;
        case PixelFormat::YUV444P10: return static_cast<i64>(width) * height * 6;
        default: return 0;
    }
    return static_cast<i64>(width) * height * bytes_per_pixel;
}

i32 AudioParams::bytes_per_sample() const {
    switch (format) {
        case SampleFormat::U8:
        case SampleFormat::U8P:   return 1;
        case SampleFormat::S16:
        case SampleFormat::S16P:  return 2;
        case SampleFormat::S32:
        case SampleFormat::S32P:
        case SampleFormat::F32:
        case SampleFormat::F32P:  return 4;
        case SampleFormat::F64:
        case SampleFormat::F64P:  return 8;
        default: return 0;
    }
}

} // namespace hola
