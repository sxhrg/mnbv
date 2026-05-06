#include "hola/video/frame_interp.h"
#include "hola/video/retime.h"
#include "hola/img/pixel.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>

namespace hola::video {

// ---- Simple blend interpolation ----

static Result<std::shared_ptr<Frame>> interpolate_blend(
    const Frame& frame_a,
    const Frame& frame_b,
    f32 t)
{
    return blend_frames(frame_a, frame_b, t);
}

// ---- Flow-based interpolation ----

static Result<std::shared_ptr<Frame>> interpolate_flow_based(
    const Frame& frame_a,
    const Frame& frame_b,
    f32 t,
    const OpticalFlowParams& flow_params)
{
    auto img_a = frame_a.image();
    auto img_b = frame_b.image();
    if (!img_a || !img_b)
        return Status::invalid_argument("Null image in frame", "video.frame_interp");

    if (img_a->width() != img_b->width() || img_a->height() != img_b->height())
        return Status::invalid_argument("Frame dimensions must match", "video.frame_interp");

    if (img_a->format() != img_b->format())
        return Status::invalid_argument("Frame formats must match", "video.frame_interp");

    i32 w = img_a->width();
    i32 h = img_a->height();

    // Compute forward flow (A -> B) and backward flow (B -> A)
    auto fwd_result = compute_optical_flow(*img_a, *img_b, flow_params);
    if (!fwd_result.ok()) return fwd_result.error();
    auto flow_fwd = fwd_result.value();

    auto bwd_result = compute_optical_flow(*img_b, *img_a, flow_params);
    if (!bwd_result.ok()) return bwd_result.error();
    auto flow_bwd = bwd_result.value();

    // Create output image
    auto img_result = img::Image::create(w, h, img_a->format());
    if (!img_result.ok()) return img_result.error();
    auto dst = img_result.value();

    const auto& info = img_a->format_info();
    i32 bpp = info.bytes_per_pixel;

    for (i32 y = 0; y < h; ++y) {
        u8* dst_row = dst->row(y);
        for (i32 x = 0; x < w; ++x) {
            // Warp A forward by t * flow_forward
            auto vf = flow_fwd->at(x, y);
            f32 ax = static_cast<f32>(x) + t * vf.x;
            f32 ay = static_cast<f32>(y) + t * vf.y;

            // Warp B backward by (1-t) * flow_backward
            auto vb = flow_bwd->at(x, y);
            f32 bx = static_cast<f32>(x) + (1.0f - t) * vb.x;
            f32 by = static_cast<f32>(y) + (1.0f - t) * vb.y;

            // Clamp source coordinates
            ax = algo::clamp(ax, 0.0f, static_cast<f32>(w - 1));
            ay = algo::clamp(ay, 0.0f, static_cast<f32>(h - 1));
            bx = algo::clamp(bx, 0.0f, static_cast<f32>(w - 1));
            by = algo::clamp(by, 0.0f, static_cast<f32>(h - 1));

            // Occlusion check: forward + backward flow should cancel
            // At pixel (x,y), check if flow_fwd(x,y) + flow_bwd(warped_pos) ~ 0
            i32 check_x = algo::clamp(static_cast<i32>(std::round(ax)), 0, w - 1);
            i32 check_y = algo::clamp(static_cast<i32>(std::round(ay)), 0, h - 1);
            auto vb_check = flow_bwd->at(check_x, check_y);
            f32 consistency_fwd = (vf + vb_check).length_sq();

            check_x = algo::clamp(static_cast<i32>(std::round(bx)), 0, w - 1);
            check_y = algo::clamp(static_cast<i32>(std::round(by)), 0, h - 1);
            auto vf_check = flow_fwd->at(check_x, check_y);
            f32 consistency_bwd = (vb + vf_check).length_sq();

            // Threshold for consistency
            f32 threshold = 0.01f * (vf.length_sq() + vb.length_sq()) + 0.5f;

            // Determine blend weight based on occlusion
            f32 weight_a, weight_b;
            bool fwd_ok = consistency_fwd < threshold;
            bool bwd_ok = consistency_bwd < threshold;

            if (fwd_ok && bwd_ok) {
                weight_a = 1.0f - t;
                weight_b = t;
            } else if (fwd_ok) {
                weight_a = 1.0f;
                weight_b = 0.0f;
            } else if (bwd_ok) {
                weight_a = 0.0f;
                weight_b = 1.0f;
            } else {
                weight_a = 1.0f - t;
                weight_b = t;
            }

            // Bilinear sample from A at (ax, ay)
            i32 ax0 = static_cast<i32>(std::floor(ax));
            i32 ay0 = static_cast<i32>(std::floor(ay));
            i32 ax1 = ax0 + 1;
            i32 ay1 = ay0 + 1;
            f32 afx = ax - static_cast<f32>(ax0);
            f32 afy = ay - static_cast<f32>(ay0);
            ax0 = algo::clamp(ax0, 0, w - 1);
            ax1 = algo::clamp(ax1, 0, w - 1);
            ay0 = algo::clamp(ay0, 0, h - 1);
            ay1 = algo::clamp(ay1, 0, h - 1);

            // Bilinear sample from B at (bx, by)
            i32 bx0 = static_cast<i32>(std::floor(bx));
            i32 by0 = static_cast<i32>(std::floor(by));
            i32 bx1 = bx0 + 1;
            i32 by1 = by0 + 1;
            f32 bfx = bx - static_cast<f32>(bx0);
            f32 bfy = by - static_cast<f32>(by0);
            bx0 = algo::clamp(bx0, 0, w - 1);
            bx1 = algo::clamp(bx1, 0, w - 1);
            by0 = algo::clamp(by0, 0, h - 1);
            by1 = algo::clamp(by1, 0, h - 1);

            u8* dp = dst_row + x * bpp;

            if (info.is_float && info.bits_per_channel == 32) {
                for (i32 c = 0; c < info.channels; ++c) {
                    // Sample A
                    f32 a00 = reinterpret_cast<const f32*>(img_a->row(ay0))[ax0 * info.channels + c];
                    f32 a10 = reinterpret_cast<const f32*>(img_a->row(ay0))[ax1 * info.channels + c];
                    f32 a01 = reinterpret_cast<const f32*>(img_a->row(ay1))[ax0 * info.channels + c];
                    f32 a11 = reinterpret_cast<const f32*>(img_a->row(ay1))[ax1 * info.channels + c];
                    f32 va = a00 * (1 - afx) * (1 - afy) + a10 * afx * (1 - afy)
                           + a01 * (1 - afx) * afy + a11 * afx * afy;

                    // Sample B
                    f32 b00 = reinterpret_cast<const f32*>(img_b->row(by0))[bx0 * info.channels + c];
                    f32 b10 = reinterpret_cast<const f32*>(img_b->row(by0))[bx1 * info.channels + c];
                    f32 b01 = reinterpret_cast<const f32*>(img_b->row(by1))[bx0 * info.channels + c];
                    f32 b11 = reinterpret_cast<const f32*>(img_b->row(by1))[bx1 * info.channels + c];
                    f32 vb_val = b00 * (1 - bfx) * (1 - bfy) + b10 * bfx * (1 - bfy)
                               + b01 * (1 - bfx) * bfy + b11 * bfx * bfy;

                    reinterpret_cast<f32*>(dp)[c] = va * weight_a + vb_val * weight_b;
                }
            } else {
                for (i32 c = 0; c < bpp; ++c) {
                    // Sample A
                    f32 a00 = static_cast<f32>(img_a->row(ay0)[ax0 * bpp + c]);
                    f32 a10 = static_cast<f32>(img_a->row(ay0)[ax1 * bpp + c]);
                    f32 a01 = static_cast<f32>(img_a->row(ay1)[ax0 * bpp + c]);
                    f32 a11 = static_cast<f32>(img_a->row(ay1)[ax1 * bpp + c]);
                    f32 va = a00 * (1 - afx) * (1 - afy) + a10 * afx * (1 - afy)
                           + a01 * (1 - afx) * afy + a11 * afx * afy;

                    // Sample B
                    f32 b00 = static_cast<f32>(img_b->row(by0)[bx0 * bpp + c]);
                    f32 b10 = static_cast<f32>(img_b->row(by0)[bx1 * bpp + c]);
                    f32 b01 = static_cast<f32>(img_b->row(by1)[bx0 * bpp + c]);
                    f32 b11 = static_cast<f32>(img_b->row(by1)[bx1 * bpp + c]);
                    f32 vb_val = b00 * (1 - bfx) * (1 - bfy) + b10 * bfx * (1 - bfy)
                               + b01 * (1 - bfx) * bfy + b11 * bfx * bfy;

                    f32 blended = va * weight_a + vb_val * weight_b;
                    dp[c] = static_cast<u8>(algo::clamp(blended + 0.5f, 0.0f, 255.0f));
                }
            }
        }
    }

    auto out_frame = Frame::create(dst, frame_a.frame_number(), frame_a.time_base());
    if (!out_frame) return Status::internal("Failed to create interpolated frame", "video.frame_interp");
    // Set PTS as interpolated between A and B
    f64 pts_a = frame_a.pts().to_double();
    f64 pts_b = frame_b.pts().to_double();
    out_frame->set_pts(Rational::from_double(pts_a + t * (pts_b - pts_a)));
    out_frame->set_duration(frame_a.duration());
    return out_frame;
}

// ---- Public API ----

Result<std::shared_ptr<Frame>> interpolate_frame(
    const Frame& frame_a,
    const Frame& frame_b,
    const FrameInterpParams& params)
{
    f32 t = algo::clamp(params.t, 0.0f, 1.0f);

    switch (params.method) {
    case InterpMethod::Blend:
        return interpolate_blend(frame_a, frame_b, t);

    case InterpMethod::FlowBased:
        return interpolate_flow_based(frame_a, frame_b, t, params.flow_params);
    }

    return Status::internal("Unknown interpolation method", "video.frame_interp");
}

Result<std::vector<std::shared_ptr<Frame>>> interpolate_sequence(
    const Frame& frame_a,
    const Frame& frame_b,
    i32 num_frames,
    InterpMethod method)
{
    if (num_frames <= 0)
        return Status::invalid_argument("num_frames must be positive", "video.frame_interp");

    std::vector<std::shared_ptr<Frame>> frames;
    frames.reserve(static_cast<size_t>(num_frames));

    for (i32 i = 0; i < num_frames; ++i) {
        f32 t = static_cast<f32>(i + 1) / static_cast<f32>(num_frames + 1);

        FrameInterpParams params;
        params.method = method;
        params.t = t;

        auto result = interpolate_frame(frame_a, frame_b, params);
        if (!result.ok()) return result.error();
        frames.push_back(result.value());
    }

    return frames;
}

} // namespace hola::video
