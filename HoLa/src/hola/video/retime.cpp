#include "hola/video/retime.h"
#include "hola/img/pixel.h"
#include <cstring>
#include <cmath>
#include <algorithm>

namespace hola::video {

Result<std::shared_ptr<Frame>> retime_frame(
    const FrameSequence& source,
    const Rational& target_time,
    const RetimeParams& params)
{
    if (source.frame_count() == 0)
        return Status::invalid_argument("Empty source sequence", "video.retime");

    // Map target_time through speed factor to get source time
    Rational source_time = Rational::from_double(target_time.to_double() * params.speed_factor);

    switch (params.method) {
    case RetimeMethod::NearestFrame: {
        auto frame = source.frame_at_time(source_time);
        if (!frame)
            return Status::not_found("No frame found at requested time", "video.retime");
        return frame;
    }

    case RetimeMethod::FrameBlend: {
        // Find the two bracketing frames
        f64 src_t = source_time.to_double();
        i32 count = source.frame_count();

        // Find the frame just before and just after
        i32 idx_a = -1;
        i32 idx_b = -1;
        f64 best_before = -1e30;
        f64 best_after = 1e30;

        for (i32 i = 0; i < count; ++i) {
            f64 ft = source.frame_at(i)->pts().to_double();
            if (ft <= src_t && ft > best_before) {
                best_before = ft;
                idx_a = i;
            }
            if (ft >= src_t && ft < best_after) {
                best_after = ft;
                idx_b = i;
            }
        }

        if (idx_a < 0) idx_a = 0;
        if (idx_b < 0) idx_b = count - 1;

        if (idx_a == idx_b) {
            return source.frame_at(idx_a);
        }

        f64 range = best_after - best_before;
        f32 weight = (range > 0.0) ? static_cast<f32>((src_t - best_before) / range) : 0.0f;

        return blend_frames(*source.frame_at(idx_a), *source.frame_at(idx_b), weight);
    }

    case RetimeMethod::OpticalFlow:
        return Status::unsupported("Optical flow retime not yet implemented", "video.retime");
    }

    return Status::internal("Unknown retime method", "video.retime");
}

Result<std::shared_ptr<Frame>> blend_frames(
    const Frame& a, const Frame& b, f32 weight)
{
    auto img_a = a.image();
    auto img_b = b.image();
    if (!img_a || !img_b)
        return Status::invalid_argument("Null image in frame", "video.retime");

    if (img_a->width() != img_b->width() || img_a->height() != img_b->height())
        return Status::invalid_argument("Frame dimensions must match for blending", "video.retime");

    if (img_a->format() != img_b->format())
        return Status::invalid_argument("Frame formats must match for blending", "video.retime");

    auto result = img::Image::create(img_a->width(), img_a->height(), img_a->format());
    if (!result.ok()) return result.error();
    auto dst = result.value();

    const auto& info = img_a->format_info();
    i32 bpp = info.bytes_per_pixel;
    f32 wa = 1.0f - weight;
    f32 wb = weight;

    for (i32 y = 0; y < img_a->height(); ++y) {
        const u8* row_a = img_a->row(y);
        const u8* row_b = img_b->row(y);
        u8* row_dst = dst->row(y);

        if (info.is_float && info.bits_per_channel == 32) {
            // 32-bit float blending
            i32 floats_per_row = img_a->width() * info.channels;
            const f32* fa = reinterpret_cast<const f32*>(row_a);
            const f32* fb = reinterpret_cast<const f32*>(row_b);
            f32* fd = reinterpret_cast<f32*>(row_dst);
            for (i32 i = 0; i < floats_per_row; ++i) {
                fd[i] = fa[i] * wa + fb[i] * wb;
            }
        } else {
            // 8-bit integer blending
            i32 bytes_per_row = img_a->width() * bpp;
            for (i32 i = 0; i < bytes_per_row; ++i) {
                row_dst[i] = static_cast<u8>(
                    static_cast<f32>(row_a[i]) * wa +
                    static_cast<f32>(row_b[i]) * wb + 0.5f);
            }
        }
    }

    // Create output frame with metadata from frame a
    auto out_frame = Frame::create(dst, a.frame_number(), a.time_base());
    if (!out_frame) return Status::internal("Failed to create blended frame", "video.retime");
    out_frame->set_pts(a.pts());
    out_frame->set_duration(a.duration());
    return out_frame;
}

FrameSequence reverse_sequence(const FrameSequence& source) {
    FrameSequence result;
    i32 count = source.frame_count();
    if (count == 0) return result;

    // Get the time base from the first frame
    Rational tb = source.frame_at(0)->time_base();

    for (i32 i = count - 1; i >= 0; --i) {
        auto src = source.frame_at(i);
        i64 new_number = static_cast<i64>(count - 1 - i);
        auto frame = Frame::create(src->image(), new_number, tb);
        if (frame) {
            frame->set_pts(Rational::from_frame(new_number, tb));
            frame->set_duration(src->duration());
            frame->set_keyframe(src->is_keyframe());
            frame->set_field_order(src->field_order());
            result.add_frame(frame);
        }
    }
    return result;
}

Result<Rational> compute_retimed_source_time(
    const Rational& output_time,
    const Rational& total_duration,
    const std::vector<std::pair<f64, f64>>& speed_curve)
{
    if (speed_curve.empty())
        return Status::invalid_argument("Speed curve must not be empty", "video.retime");

    f64 total_dur = total_duration.to_double();
    if (total_dur <= 0.0)
        return Status::invalid_argument("Total duration must be positive", "video.retime");

    f64 out_t = output_time.to_double();
    f64 t_norm = out_t / total_dur;
    t_norm = std::clamp(t_norm, 0.0, 1.0);

    // Numerically integrate speed curve from 0 to t_norm
    // using trapezoidal rule with small steps
    constexpr i32 num_steps = 1000;
    f64 dt = t_norm / num_steps;
    f64 source_t = 0.0;

    auto sample_speed = [&](f64 t) -> f64 {
        // Linear interpolation through the speed curve keypoints
        if (speed_curve.size() == 1) return speed_curve[0].second;

        if (t <= speed_curve.front().first) return speed_curve.front().second;
        if (t >= speed_curve.back().first) return speed_curve.back().second;

        for (size_t i = 0; i + 1 < speed_curve.size(); ++i) {
            if (t >= speed_curve[i].first && t <= speed_curve[i + 1].first) {
                f64 range = speed_curve[i + 1].first - speed_curve[i].first;
                if (range <= 0.0) return speed_curve[i].second;
                f64 frac = (t - speed_curve[i].first) / range;
                return speed_curve[i].second + frac * (speed_curve[i + 1].second - speed_curve[i].second);
            }
        }
        return speed_curve.back().second;
    };

    // Trapezoidal integration
    f64 prev_speed = sample_speed(0.0);
    for (i32 i = 1; i <= num_steps; ++i) {
        f64 cur_t = dt * i;
        f64 cur_speed = sample_speed(cur_t);
        source_t += 0.5 * (prev_speed + cur_speed) * dt;
        prev_speed = cur_speed;
    }

    // source_t is in normalized [0..N] space, scale back to duration
    return Rational::from_double(source_t * total_dur);
}

} // namespace hola::video
