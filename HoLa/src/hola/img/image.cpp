#include "hola/img/image.h"
#include "hola/img/convert.h"
#include <cstring>

namespace hola::img {

Result<std::shared_ptr<Image>> Image::create(i32 width, i32 height, PixelFormat format) {
    if (width <= 0 || height <= 0)
        return Status::invalid_argument("Image dimensions must be positive", "img");
    if (format == PixelFormat::None)
        return Status::invalid_argument("Invalid pixel format", "img");

    const auto& info = get_format_info(format);
    i64 size = static_cast<i64>(width) * info.bytes_per_pixel * height;
    auto buf = Buffer::Alloc(static_cast<size_t>(size));
    if (!buf)
        return Status::internal("Failed to allocate image buffer", "img");

    std::memset(buf->data(), 0, buf->size());

    auto img = std::shared_ptr<Image>(new Image());
    img->buffer_ = buf;
    img->width_ = width;
    img->height_ = height;
    img->stride_ = width * info.bytes_per_pixel;
    img->format_ = format;
    return img;
}

Result<std::shared_ptr<Image>> Image::wrap(BufferPtr buffer, i32 width, i32 height, PixelFormat format, i32 stride) {
    if (!buffer)
        return Status::invalid_argument("Null buffer", "img");
    if (width <= 0 || height <= 0)
        return Status::invalid_argument("Image dimensions must be positive", "img");

    const auto& info = get_format_info(format);
    if (stride <= 0) stride = width * info.bytes_per_pixel;

    i64 required = static_cast<i64>(stride) * height;
    if (static_cast<i64>(buffer->size()) < required)
        return Status::invalid_argument("Buffer too small for image dimensions", "img");

    auto img = std::shared_ptr<Image>(new Image());
    img->buffer_ = buffer;
    img->width_ = width;
    img->height_ = height;
    img->stride_ = stride;
    img->format_ = format;
    return img;
}

const PixelFormatInfo& Image::format_info() const {
    return get_format_info(format_);
}

u8* Image::row(i32 y) {
    return buffer_->data() + static_cast<i64>(y) * stride_;
}

const u8* Image::row(i32 y) const {
    return buffer_->data() + static_cast<i64>(y) * stride_;
}

std::shared_ptr<Image> Image::clone() const {
    auto result = create(width_, height_, format_);
    if (!result.ok()) return nullptr;
    auto dst = result.value();
    for (i32 y = 0; y < height_; ++y) {
        std::memcpy(dst->row(y), row(y), static_cast<size_t>(width_) * format_info().bytes_per_pixel);
    }
    return dst;
}

void Image::fill(f32 r, f32 g, f32 b, f32 a) {
    const auto& info = format_info();
    // Pack one pixel
    u8 pixel[64] = {};
    pack_pixel(r, g, b, a, format_, pixel);

    i32 bpp = info.bytes_per_pixel;
    for (i32 y = 0; y < height_; ++y) {
        u8* dst = row(y);
        for (i32 x = 0; x < width_; ++x) {
            std::memcpy(dst + x * bpp, pixel, bpp);
        }
    }
}

} // namespace hola::img
