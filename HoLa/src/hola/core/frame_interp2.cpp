// hola/core/frame_interp2.cpp - frame interpolation helpers
#include "hola/core/frame_interp2.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace hola::video {

Status frame_blend(const VideoFrame& a, const VideoFrame& b, f32 t, VideoFrame& out) {
    if (!a.is_valid() || !b.is_valid()) {
        return Status::invalid_argument("input frames must be valid", "video.frame_interp2");
    }
    if (a.width() != b.width() || a.height() != b.height() || a.format() != b.format()) {
        return Status::invalid_argument("frame dimensions/format mismatch", "video.frame_interp2");
    }
    if (out.width() != a.width() || out.height() != a.height() || out.format() != a.format()) {
        return Status::invalid_argument("output frame dimensions/format mismatch", "video.frame_interp2");
    }

    t = std::clamp(t, 0.0f, 1.0f);
    const f32 inv_t = 1.0f - t;

    const i64 total = a.total_bytes();
    const u8* sa = a.data();
    const u8* sb = b.data();
    u8* dst = out.data();

    for (i64 i = 0; i < total; ++i) {
        const f32 v = static_cast<f32>(sa[i]) * inv_t + static_cast<f32>(sb[i]) * t;
        dst[i] = static_cast<u8>(std::clamp(v + 0.5f, 0.0f, 255.0f));
    }
    return {};
}

MotionVector estimate_motion_block(
    const VideoFrame& prev, const VideoFrame& curr, i32 bx, i32 by, i32 block_size, i32 search_range) {
    MotionVector best{0.0f, 0.0f};
    if (!prev.is_valid() || !curr.is_valid()) {
        return best;
    }
    if (prev.width() != curr.width() || prev.height() != curr.height()) {
        return best;
    }
    if (prev.format() != curr.format()) {
        return best;
    }

    const i32 w = prev.width();
    const i32 h = prev.height();
    const i32 bpp = bytes_per_pixel(prev.format());
    if (bpp <= 0) {
        return best;
    }

    i64 best_sad = std::numeric_limits<i64>::max();

    for (i32 dy = -search_range; dy <= search_range; ++dy) {
        for (i32 dx = -search_range; dx <= search_range; ++dx) {
            i64 sad = 0;
            bool valid = true;

            for (i32 yy = 0; yy < block_size && valid; ++yy) {
                const i32 py = by + yy;
                const i32 cy = by + yy + dy;
                if (py < 0 || py >= h || cy < 0 || cy >= h) {
                    valid = false;
                    break;
                }

                const u8* prev_row = prev.data() + static_cast<size_t>(py) * prev.stride();
                const u8* curr_row = curr.data() + static_cast<size_t>(cy) * curr.stride();

                for (i32 xx = 0; xx < block_size && valid; ++xx) {
                    const i32 px = bx + xx;
                    const i32 cx = bx + xx + dx;
                    if (px < 0 || px >= w || cx < 0 || cx >= w) {
                        valid = false;
                        break;
                    }

                    const u8* pp = prev_row + static_cast<size_t>(px) * bpp;
                    const u8* cp = curr_row + static_cast<size_t>(cx) * bpp;

                    for (i32 c = 0; c < bpp; ++c) {
                        sad += std::abs(static_cast<i32>(pp[c]) - static_cast<i32>(cp[c]));
                    }
                }
            }

            if (valid && sad < best_sad) {
                best_sad = sad;
                best.dx = static_cast<f32>(dx);
                best.dy = static_cast<f32>(dy);
            }
        }
    }

    return best;
}

Status frame_interp_motion(
    const VideoFrame& prev, const VideoFrame& next, f32 t, VideoFrame& out, i32 block_size) {
    if (!prev.is_valid() || !next.is_valid()) {
        return Status::invalid_argument("input frames must be valid", "video.frame_interp2");
    }
    if (prev.width() != next.width() || prev.height() != next.height() || prev.format() != next.format()) {
        return Status::invalid_argument("frame dimensions/format mismatch", "video.frame_interp2");
    }
    if (out.width() != prev.width() || out.height() != prev.height() || out.format() != prev.format()) {
        return Status::invalid_argument("output frame dimensions/format mismatch", "video.frame_interp2");
    }
    if (block_size <= 0) {
        return Status::invalid_argument("block_size must be positive", "video.frame_interp2");
    }

    t = std::clamp(t, 0.0f, 1.0f);

    const i32 w = prev.width();
    const i32 h = prev.height();
    const i32 bpp = bytes_per_pixel(prev.format());
    if (bpp <= 0) {
        return Status::invalid_argument("unsupported pixel format", "video.frame_interp2");
    }

    const i32 search_range = block_size;

    for (i32 by = 0; by < h; by += block_size) {
        for (i32 bx = 0; bx < w; bx += block_size) {
            const MotionVector mv = estimate_motion_block(prev, next, bx, by, block_size, search_range);

            const i32 bw = std::min(block_size, w - bx);
            const i32 bh = std::min(block_size, h - by);

            for (i32 yy = 0; yy < bh; ++yy) {
                for (i32 xx = 0; xx < bw; ++xx) {
                    const i32 px = bx + xx;
                    const i32 py = by + yy;

                    const i32 interp_prev_x =
                        std::clamp(px + static_cast<i32>(std::round(t * mv.dx)), 0, w - 1);
                    const i32 interp_prev_y =
                        std::clamp(py + static_cast<i32>(std::round(t * mv.dy)), 0, h - 1);

                    const i32 interp_next_x = std::clamp(
                        px + static_cast<i32>(std::round(mv.dx)) -
                            static_cast<i32>(std::round((1.0f - t) * mv.dx)),
                        0,
                        w - 1);
                    const i32 interp_next_y = std::clamp(
                        py + static_cast<i32>(std::round(mv.dy)) -
                            static_cast<i32>(std::round((1.0f - t) * mv.dy)),
                        0,
                        h - 1);

                    const u8* p_prev = prev.pixel_ptr(interp_prev_x, interp_prev_y);
                    const u8* p_next = next.pixel_ptr(interp_next_x, interp_next_y);
                    u8* p_out = out.pixel_ptr(px, py);

                    if (!p_prev || !p_next || !p_out) {
                        continue;
                    }

                    const f32 inv_t = 1.0f - t;
                    for (i32 c = 0; c < bpp; ++c) {
                        const f32 v =
                            static_cast<f32>(p_prev[c]) * inv_t + static_cast<f32>(p_next[c]) * t;
                        p_out[c] = static_cast<u8>(std::clamp(v + 0.5f, 0.0f, 255.0f));
                    }
                }
            }
        }
    }

    return {};
}

} // namespace hola::video
