// hola/core/video_frame.cpp - 视频帧表示与帧对象池实现
#include "hola/core/video_frame.h"

#include <algorithm>
#include <cstring>

namespace hola::video {

VideoFrame::VideoFrame(i32 w, i32 h, PixelFormat fmt)
    : width_(w), height_(h), format_(fmt)
{
    i32 bpp = bytes_per_pixel(fmt);
    stride_ = w * bpp;
    if (stride_ > 0 && h > 0) {
        data_.resize(static_cast<size_t>(stride_) * static_cast<size_t>(h), 0);
    }
}

Result<VideoFrame> VideoFrame::create(i32 w, i32 h, PixelFormat fmt) {
    if (w <= 0 || h <= 0)
        return Status::invalid_argument("width and height must be positive", "video.video_frame");
    i32 bpp = bytes_per_pixel(fmt);
    if (bpp <= 0)
        return Status::invalid_argument("unsupported pixel format", "video.video_frame");
    return VideoFrame(w, h, fmt);
}

u8* VideoFrame::pixel_ptr(i32 x, i32 y) {
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return nullptr;
    i32 bpp = bytes_per_pixel(format_);
    return data_.data() + static_cast<size_t>(y) * stride_ + static_cast<size_t>(x) * bpp;
}

const u8* VideoFrame::pixel_ptr(i32 x, i32 y) const {
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return nullptr;
    i32 bpp = bytes_per_pixel(format_);
    return data_.data() + static_cast<size_t>(y) * stride_ + static_cast<size_t>(x) * bpp;
}

void VideoFrame::fill(u8 value) {
    std::memset(data_.data(), value, data_.size());
}

Status VideoFrame::copy_from(const VideoFrame& other) {
    if (width_ != other.width_ || height_ != other.height_ || format_ != other.format_)
        return Status::invalid_argument("frame dimensions or format mismatch", "video.video_frame");
    std::memcpy(data_.data(), other.data_.data(), data_.size());
    pts_ = other.pts_;
    duration_ = other.duration_;
    return {};
}

bool VideoFrame::is_valid() const {
    return width_ > 0 && height_ > 0 && format_ != PixelFormat::None
        && stride_ > 0 && !data_.empty();
}

i64 VideoFrame::total_bytes() const {
    return static_cast<i64>(data_.size());
}

// ---- FramePool ----

std::shared_ptr<VideoFrame> FramePool::acquire(i32 w, i32 h, PixelFormat fmt) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = pool_.begin(); it != pool_.end(); ++it) {
        auto& f = *it;
        if (f->width() == w && f->height() == h && f->format() == fmt) {
            auto frame = std::move(f);
            pool_.erase(it);
            return frame;
        }
    }
    auto result = VideoFrame::create(w, h, fmt);
    if (!result.ok()) return nullptr;
    return std::make_shared<VideoFrame>(std::move(result.value()));
}

void FramePool::release(std::shared_ptr<VideoFrame> frame) {
    if (!frame) return;
    std::lock_guard<std::mutex> lock(mutex_);
    pool_.push_back(std::move(frame));
}

void FramePool::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    pool_.clear();
}

i32 FramePool::pool_size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(pool_.size());
}

} // namespace hola::video
