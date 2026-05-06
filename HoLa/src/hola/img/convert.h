#pragma once
#include "hola/img/image.h"

namespace hola::img {

// Convert image to a different pixel format
Result<std::shared_ptr<Image>> convert(const Image& src, PixelFormat dst_format);

// Convert a single pixel (4 floats RGBA normalized 0-1) to target format bytes
void pack_pixel(f32 r, f32 g, f32 b, f32 a, PixelFormat fmt, u8* out);

// Unpack a pixel from source format to 4 floats RGBA normalized 0-1
void unpack_pixel(const u8* src, PixelFormat fmt, f32& r, f32& g, f32& b, f32& a);

// Premultiply alpha
Result<std::shared_ptr<Image>> premultiply_alpha(const Image& src);

// Unpremultiply alpha
Result<std::shared_ptr<Image>> unpremultiply_alpha(const Image& src);

} // namespace hola::img
