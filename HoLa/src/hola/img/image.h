#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/buffer.h"
#include "hola/img/pixel.h"
#include <memory>

namespace hola::img {

class Image {
public:
    static Result<std::shared_ptr<Image>> create(i32 width, i32 height, PixelFormat format);
    static Result<std::shared_ptr<Image>> wrap(BufferPtr buffer, i32 width, i32 height, PixelFormat format, i32 stride = 0);

    i32 width() const { return width_; }
    i32 height() const { return height_; }
    i32 stride() const { return stride_; }
    PixelFormat format() const { return format_; }
    const PixelFormatInfo& format_info() const;

    u8* data() { return buffer_->data(); }
    const u8* data() const { return buffer_->data(); }
    BufferPtr buffer() const { return buffer_; }

    u8* row(i32 y);
    const u8* row(i32 y) const;

    std::shared_ptr<Image> clone() const;

    // Fill with a solid color (RGBA floats, converted to target format)
    void fill(f32 r, f32 g, f32 b, f32 a = 1.0f);

private:
    Image() = default;
    BufferPtr buffer_;
    i32 width_ = 0;
    i32 height_ = 0;
    i32 stride_ = 0;
    PixelFormat format_ = PixelFormat::RGBA8;
};

} // namespace hola::img
