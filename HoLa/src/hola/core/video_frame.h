// hola/core/video_frame.h - video frame storage and pooling
#pragma once

#include "hola/core/status.h"
#include "hola/core/types.h"

#include <memory>
#include <mutex>
#include <vector>

namespace hola::video {

// Bytes per pixel for packed formats.
inline i32 bytes_per_pixel(PixelFormat fmt) {
    switch (fmt) {
    case PixelFormat::RGBA8:
    case PixelFormat::BGRA8: return 4;
    case PixelFormat::RGB8: return 3;
    case PixelFormat::RGBA16F: return 8;
    case PixelFormat::RGB16F: return 6;
    case PixelFormat::RGBA32F: return 16;
    case PixelFormat::RGB32F: return 12;
    case PixelFormat::R32F: return 4;
    case PixelFormat::Alpha8: return 1;
    case PixelFormat::Alpha16F: return 2;
    default: return 0;
    }
}

class VideoFrame {
public:
    VideoFrame() = default;
    VideoFrame(i32 w, i32 h, PixelFormat fmt);

    static Result<VideoFrame> create(i32 w, i32 h, PixelFormat fmt);

    u8* pixel_ptr(i32 x, i32 y);
    const u8* pixel_ptr(i32 x, i32 y) const;

    void fill(u8 value);
    Status copy_from(const VideoFrame& other);
    bool is_valid() const;
    i64 total_bytes() const;

    i32 width() const { return width_; }
    i32 height() const { return height_; }
    PixelFormat format() const { return format_; }
    i32 stride() const { return stride_; }

    i64 pts() const { return pts_; }
    void set_pts(i64 v) { pts_ = v; }

    i64 duration() const { return duration_; }
    void set_duration(i64 v) { duration_ = v; }

    u8* data() { return data_.data(); }
    const u8* data() const { return data_.data(); }

private:
    i32 width_ = 0;
    i32 height_ = 0;
    PixelFormat format_ = PixelFormat::None;
    i64 pts_ = 0;
    i64 duration_ = 0;
    i32 stride_ = 0;
    std::vector<u8> data_;
};

class FramePool {
public:
    std::shared_ptr<VideoFrame> acquire(i32 w, i32 h, PixelFormat fmt);
    void release(std::shared_ptr<VideoFrame> frame);
    void clear();
    i32 pool_size() const;

private:
    mutable std::mutex mutex_;
    std::vector<std::shared_ptr<VideoFrame>> pool_;
};

} // namespace hola::video
