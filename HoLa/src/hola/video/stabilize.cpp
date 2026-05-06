#include "hola/video/stabilize.h"
#include "hola/img/pixel.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <cstring>
#include <algorithm>

namespace hola::video {

Result<std::vector<FrameTransform>> analyze_motion(
    const FrameSequence& sequence,
    const StabilizeParams& params)
{
    i32 count = sequence.frame_count();
    if (count < 2)
        return Status::invalid_argument("Need at least 2 frames for motion analysis", "video.stabilize");

    // Compute inter-frame motion for each consecutive pair
    std::vector<FrameTransform> raw_transforms(static_cast<size_t>(count));
    raw_transforms[0] = {}; // first frame has identity transform

    MotionEstimationParams me_params;
    me_params.block_size = 16;
    me_params.search_range = 32;
    me_params.step_size = 2; // coarse search for speed

    // Accumulate transforms
    f32 cum_dx = 0.0f;
    f32 cum_dy = 0.0f;

    for (i32 i = 1; i < count; ++i) {
        auto prev = sequence.frame_at(i - 1);
        auto curr = sequence.frame_at(i);

        if (!prev->image() || !curr->image()) {
            raw_transforms[static_cast<size_t>(i)] = {cum_dx, cum_dy, 0.0f, 1.0f};
            continue;
        }

        auto result = estimate_motion(*prev->image(), *curr->image(), me_params);
        if (!result.ok()) {
            raw_transforms[static_cast<size_t>(i)] = {cum_dx, cum_dy, 0.0f, 1.0f};
            continue;
        }

        auto global = compute_global_motion(result.value());
        cum_dx += global.x;
        cum_dy += global.y;

        FrameTransform ft;
        ft.dx = cum_dx;
        ft.dy = cum_dy;
        ft.rotation = 0.0f;
        ft.scale = 1.0f;
        raw_transforms[static_cast<size_t>(i)] = ft;
    }

    // Smooth and compute correction transforms
    auto smoothed = smooth_transforms(raw_transforms, params.smoothing);

    // Correction = smoothed - raw (what we need to apply to stabilize)
    std::vector<FrameTransform> corrections(static_cast<size_t>(count));
    for (i32 i = 0; i < count; ++i) {
        auto idx = static_cast<size_t>(i);
        corrections[idx].dx = smoothed[idx].dx - raw_transforms[idx].dx;
        corrections[idx].dy = smoothed[idx].dy - raw_transforms[idx].dy;
        corrections[idx].rotation = smoothed[idx].rotation - raw_transforms[idx].rotation;
        corrections[idx].scale = smoothed[idx].scale / std::max(raw_transforms[idx].scale, 0.001f);
    }

    return corrections;
}

std::vector<FrameTransform> smooth_transforms(
    const std::vector<FrameTransform>& raw,
    f32 smoothing)
{
    if (raw.empty()) return {};

    std::vector<FrameTransform> result = raw;
    i32 count = static_cast<i32>(raw.size());

    if (count < 2 || smoothing <= 0.0f) return result;

    // Compute kernel radius from smoothing factor
    // smoothing 0..1 maps to radius 0..count/4
    i32 radius = static_cast<i32>(smoothing * static_cast<f32>(count) / 4.0f);
    radius = std::max(radius, 1);

    // Moving average smoothing
    for (i32 i = 0; i < count; ++i) {
        f32 sum_dx = 0.0f;
        f32 sum_dy = 0.0f;
        f32 sum_rot = 0.0f;
        f32 sum_scale = 0.0f;
        i32 n = 0;

        for (i32 j = i - radius; j <= i + radius; ++j) {
            i32 idx = algo::clamp(j, 0, count - 1);
            sum_dx += raw[static_cast<size_t>(idx)].dx;
            sum_dy += raw[static_cast<size_t>(idx)].dy;
            sum_rot += raw[static_cast<size_t>(idx)].rotation;
            sum_scale += raw[static_cast<size_t>(idx)].scale;
            ++n;
        }

        if (n > 0) {
            f32 inv_n = 1.0f / static_cast<f32>(n);
            result[static_cast<size_t>(i)].dx = sum_dx * inv_n;
            result[static_cast<size_t>(i)].dy = sum_dy * inv_n;
            result[static_cast<size_t>(i)].rotation = sum_rot * inv_n;
            result[static_cast<size_t>(i)].scale = sum_scale * inv_n;
        }
    }

    return result;
}

// Bilinear sample a pixel from the source image
static void sample_bilinear(
    const img::Image& src, f32 sx, f32 sy,
    u8* out, i32 bpp)
{
    i32 w = src.width();
    i32 h = src.height();

    i32 x0 = static_cast<i32>(std::floor(sx));
    i32 y0 = static_cast<i32>(std::floor(sy));
    i32 x1 = x0 + 1;
    i32 y1 = y0 + 1;

    f32 fx = sx - static_cast<f32>(x0);
    f32 fy = sy - static_cast<f32>(y0);

    // Clamp to image bounds
    x0 = algo::clamp(x0, 0, w - 1);
    x1 = algo::clamp(x1, 0, w - 1);
    y0 = algo::clamp(y0, 0, h - 1);
    y1 = algo::clamp(y1, 0, h - 1);

    const u8* p00 = src.row(y0) + x0 * bpp;
    const u8* p10 = src.row(y0) + x1 * bpp;
    const u8* p01 = src.row(y1) + x0 * bpp;
    const u8* p11 = src.row(y1) + x1 * bpp;

    f32 w00 = (1.0f - fx) * (1.0f - fy);
    f32 w10 = fx * (1.0f - fy);
    f32 w01 = (1.0f - fx) * fy;
    f32 w11 = fx * fy;

    for (i32 c = 0; c < bpp; ++c) {
        f32 val = static_cast<f32>(p00[c]) * w00
                + static_cast<f32>(p10[c]) * w10
                + static_cast<f32>(p01[c]) * w01
                + static_cast<f32>(p11[c]) * w11;
        out[c] = static_cast<u8>(algo::clamp(val + 0.5f, 0.0f, 255.0f));
    }
}

Result<std::shared_ptr<Frame>> apply_transform(
    const Frame& frame,
    const FrameTransform& transform,
    f32 crop_ratio)
{
    auto src_img = frame.image();
    if (!src_img)
        return Status::invalid_argument("Frame has no image", "video.stabilize");

    i32 src_w = src_img->width();
    i32 src_h = src_img->height();

    // Output dimensions after cropping
    i32 dst_w = static_cast<i32>(static_cast<f32>(src_w) * crop_ratio);
    i32 dst_h = static_cast<i32>(static_cast<f32>(src_h) * crop_ratio);
    if (dst_w <= 0 || dst_h <= 0)
        return Status::invalid_argument("Crop ratio too small", "video.stabilize");

    auto result = img::Image::create(dst_w, dst_h, src_img->format());
    if (!result.ok()) return result.error();
    auto dst_img = result.value();

    const auto& info = src_img->format_info();
    i32 bpp = info.bytes_per_pixel;

    // Center offsets for crop
    f32 cx_src = static_cast<f32>(src_w) * 0.5f;
    f32 cy_src = static_cast<f32>(src_h) * 0.5f;
    f32 cx_dst = static_cast<f32>(dst_w) * 0.5f;
    f32 cy_dst = static_cast<f32>(dst_h) * 0.5f;

    // Precompute rotation sin/cos
    f32 cos_r = std::cos(-transform.rotation);
    f32 sin_r = std::sin(-transform.rotation);
    f32 inv_scale = 1.0f / std::max(transform.scale, 0.001f);

    for (i32 dy = 0; dy < dst_h; ++dy) {
        u8* dst_row = dst_img->row(dy);
        for (i32 dx = 0; dx < dst_w; ++dx) {
            // Map output pixel to source pixel (inverse transform)
            f32 px = static_cast<f32>(dx) - cx_dst;
            f32 py = static_cast<f32>(dy) - cy_dst;

            // Inverse scale
            px *= inv_scale;
            py *= inv_scale;

            // Inverse rotation
            f32 rx = px * cos_r - py * sin_r;
            f32 ry = px * sin_r + py * cos_r;

            // Inverse translation + map back to source coords
            f32 sx = rx + cx_src - transform.dx;
            f32 sy = ry + cy_src - transform.dy;

            sample_bilinear(*src_img, sx, sy, dst_row + dx * bpp, bpp);
        }
    }

    auto out_frame = Frame::create(dst_img, frame.frame_number(), frame.time_base());
    if (!out_frame) return Status::internal("Failed to create stabilized frame", "video.stabilize");
    out_frame->set_pts(frame.pts());
    out_frame->set_duration(frame.duration());
    out_frame->set_keyframe(frame.is_keyframe());
    return out_frame;
}

} // namespace hola::video
