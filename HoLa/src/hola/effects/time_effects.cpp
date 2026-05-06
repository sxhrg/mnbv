// hola/effects/time_effects.cpp
#include "hola/effects/time_effects.h"
#include "hola/effects/effects_common.h"
#include <cmath>
#include <algorithm>
#include <cstring>
#include <numeric>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace hola {

// ============================================================
// SpeedRamp
// ============================================================

SpeedRamp::SpeedRamp() {
    // Default: constant speed 1.0
    SpeedPoint pt;
    pt.time = Rational(0, 1);
    pt.speed = 1.0f;
    pt.interp = InterpMode::Linear;
    points_.push_back(pt);
}

i32 SpeedRamp::add_point(const SpeedPoint& pt) {
    // Insert sorted by time
    for (i32 i = 0; i < static_cast<i32>(points_.size()); ++i) {
        if (pt.time.to_double() < points_[i].time.to_double()) {
            points_.insert(points_.begin() + i, pt);
            changed.emit();
            return i;
        }
    }
    points_.push_back(pt);
    changed.emit();
    return static_cast<i32>(points_.size()) - 1;
}

void SpeedRamp::remove_point(i32 index) {
    if (index >= 0 && index < static_cast<i32>(points_.size()) && points_.size() > 1) {
        points_.erase(points_.begin() + index);
        changed.emit();
    }
}

void SpeedRamp::move_point(i32 index, const Rational& new_time) {
    if (index >= 0 && index < static_cast<i32>(points_.size())) {
        points_[index].time = new_time;
        // Re-sort
        std::sort(points_.begin(), points_.end(),
                  [](const SpeedPoint& a, const SpeedPoint& b) {
                      return a.time.to_double() < b.time.to_double();
                  });
        changed.emit();
    }
}

f32 SpeedRamp::interpolate_speed(const SpeedPoint& a, const SpeedPoint& b, f32 t) const {
    switch (a.interp) {
    case InterpMode::Constant:
        return a.speed;

    case InterpMode::Linear:
        return a.speed + (b.speed - a.speed) * t;

    case InterpMode::Bezier: {
        // Cubic bezier interpolation using handles
        f32 p0 = a.speed;
        f32 p3 = b.speed;
        f32 p1 = p0 + a.handle_out.y;
        f32 p2 = p3 + b.handle_in.y;
        f32 u = 1.0f - t;
        return u * u * u * p0 + 3 * u * u * t * p1 + 3 * u * t * t * p2 + t * t * t * p3;
    }

    case InterpMode::EaseIn: {
        f32 et = t * t;
        return a.speed + (b.speed - a.speed) * et;
    }

    case InterpMode::EaseOut: {
        f32 et = 1.0f - (1.0f - t) * (1.0f - t);
        return a.speed + (b.speed - a.speed) * et;
    }

    case InterpMode::EaseInOut: {
        f32 et = t * t * (3.0f - 2.0f * t);
        return a.speed + (b.speed - a.speed) * et;
    }

    default:
        return a.speed + (b.speed - a.speed) * t;
    }
}

f32 SpeedRamp::speed_at(const Rational& time) const {
    if (points_.empty()) return 1.0f;
    if (points_.size() == 1) return points_[0].speed;

    f64 t = time.to_double();

    if (t <= points_.front().time.to_double()) return points_.front().speed;
    if (t >= points_.back().time.to_double()) return points_.back().speed;

    for (i32 i = 0; i < static_cast<i32>(points_.size()) - 1; ++i) {
        f64 t0 = points_[i].time.to_double();
        f64 t1 = points_[i + 1].time.to_double();
        if (t >= t0 && t <= t1) {
            f32 frac = (t1 > t0) ? static_cast<f32>((t - t0) / (t1 - t0)) : 0.0f;
            return interpolate_speed(points_[i], points_[i + 1], frac);
        }
    }
    return points_.back().speed;
}

Rational SpeedRamp::source_time(const Rational& timeline_time) const {
    // Integrate speed curve from 0 to timeline_time
    // Using trapezoidal rule with fine steps
    const i32 steps = 1000;
    f64 tl = timeline_time.to_double();
    f64 dt = tl / steps;
    f64 source = 0;

    for (i32 i = 0; i < steps; ++i) {
        f64 t0 = i * dt;
        f64 t1 = (i + 1) * dt;
        f32 s0 = speed_at(Rational(static_cast<i64>(t0 * 10000), 10000));
        f32 s1 = speed_at(Rational(static_cast<i64>(t1 * 10000), 10000));
        source += (s0 + s1) * 0.5 * dt;
    }

    return Rational(static_cast<i64>(source * 10000), 10000);
}

Rational SpeedRamp::timeline_time(const Rational& source_time) const {
    // Binary search for timeline time that maps to given source time
    f64 target = source_time.to_double();
    f64 lo = 0, hi = target * 10.0;  // Upper bound estimate
    
    for (i32 iter = 0; iter < 50; ++iter) {
        f64 mid = (lo + hi) * 0.5;
        Rational mapped = this->source_time(Rational(static_cast<i64>(mid * 10000), 10000));
        if (mapped.to_double() < target) lo = mid;
        else hi = mid;
    }

    f64 result = (lo + hi) * 0.5;
    return Rational(static_cast<i64>(result * 10000), 10000);
}

Rational SpeedRamp::output_duration(const Rational& input_duration) const {
    return timeline_time(input_duration);
}

SpeedRamp SpeedRamp::constant(f32 speed) {
    SpeedRamp ramp;
    ramp.points_.clear();
    SpeedPoint pt;
    pt.time = Rational(0, 1);
    pt.speed = speed;
    pt.interp = InterpMode::Constant;
    ramp.points_.push_back(pt);
    return ramp;
}

SpeedRamp SpeedRamp::ease_in(f32 from_speed, f32 to_speed, const Rational& duration) {
    SpeedRamp ramp;
    ramp.points_.clear();
    SpeedPoint p0, p1;
    p0.time = Rational(0, 1); p0.speed = from_speed; p0.interp = InterpMode::EaseIn;
    p1.time = duration; p1.speed = to_speed; p1.interp = InterpMode::Linear;
    ramp.points_ = {p0, p1};
    return ramp;
}

SpeedRamp SpeedRamp::ease_out(f32 from_speed, f32 to_speed, const Rational& duration) {
    SpeedRamp ramp;
    ramp.points_.clear();
    SpeedPoint p0, p1;
    p0.time = Rational(0, 1); p0.speed = from_speed; p0.interp = InterpMode::EaseOut;
    p1.time = duration; p1.speed = to_speed; p1.interp = InterpMode::Linear;
    ramp.points_ = {p0, p1};
    return ramp;
}

SpeedRamp SpeedRamp::speed_ramp(f32 normal_speed, f32 slow_speed,
                                 const Rational& ramp_in, const Rational& hold,
                                 const Rational& ramp_out) {
    SpeedRamp ramp;
    ramp.points_.clear();

    f64 t0 = 0;
    f64 t1 = ramp_in.to_double();
    f64 t2 = t1 + hold.to_double();
    f64 t3 = t2 + ramp_out.to_double();

    SpeedPoint p0, p1, p2, p3;
    p0.time = Rational(0, 1); p0.speed = normal_speed; p0.interp = InterpMode::EaseInOut;
    p1.time = ramp_in; p1.speed = slow_speed; p1.interp = InterpMode::Constant;
    p2.time = Rational(static_cast<i64>(t2 * 1000), 1000); p2.speed = slow_speed; p2.interp = InterpMode::EaseInOut;
    p3.time = Rational(static_cast<i64>(t3 * 1000), 1000); p3.speed = normal_speed; p3.interp = InterpMode::Linear;
    ramp.points_ = {p0, p1, p2, p3};
    return ramp;
}

// ============================================================
// OpticalFlowEngine
// ============================================================

OpticalFlowEngine::OpticalFlowEngine() = default;

void OpticalFlowEngine::set_quality(Quality q) {
    switch (q) {
    case Quality::Fast:
        pyramid_levels_ = 3;
        window_size_ = 11;
        iterations_ = 2;
        break;
    case Quality::Good:
        pyramid_levels_ = 4;
        window_size_ = 15;
        iterations_ = 3;
        break;
    case Quality::Best:
        pyramid_levels_ = 5;
        window_size_ = 21;
        iterations_ = 5;
        break;
    }
}

void OpticalFlowEngine::downsample(const f32* src, f32* dst, i32 src_w, i32 src_h) const {
    i32 dst_w = src_w / 2, dst_h = src_h / 2;
    for (i32 y = 0; y < dst_h; ++y) {
        for (i32 x = 0; x < dst_w; ++x) {
            i32 sx = x * 2, sy = y * 2;
            f32 sum = src[sy * src_w + sx];
            sum += src[sy * src_w + std::min(sx + 1, src_w - 1)];
            sum += src[std::min(sy + 1, src_h - 1) * src_w + sx];
            sum += src[std::min(sy + 1, src_h - 1) * src_w + std::min(sx + 1, src_w - 1)];
            dst[y * dst_w + x] = sum * 0.25f;
        }
    }
}

void OpticalFlowEngine::upsample_flow(const f32* src_x, const f32* src_y,
                                        f32* dst_x, f32* dst_y,
                                        i32 src_w, i32 src_h) const {
    i32 dst_w = src_w * 2, dst_h = src_h * 2;
    for (i32 y = 0; y < dst_h; ++y) {
        for (i32 x = 0; x < dst_w; ++x) {
            f32 sx = x * 0.5f, sy = y * 0.5f;
            i32 ix = std::min(static_cast<i32>(sx), src_w - 1);
            i32 iy = std::min(static_cast<i32>(sy), src_h - 1);
            // Scale flow vectors by 2 since coordinates doubled
            dst_x[y * dst_w + x] = src_x[iy * src_w + ix] * 2.0f;
            dst_y[y * dst_w + x] = src_y[iy * src_w + ix] * 2.0f;
        }
    }
}

void OpticalFlowEngine::compute_flow_level(const f32* gray_a, const f32* gray_b,
                                             i32 width, i32 height,
                                             f32* flow_x, f32* flow_y) const {
    // Lucas-Kanade optical flow with window
    i32 half_w = window_size_ / 2;

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            f64 sum_ixx = 0, sum_iyy = 0, sum_ixy = 0;
            f64 sum_ixt = 0, sum_iyt = 0;

            for (i32 wy = -half_w; wy <= half_w; ++wy) {
                for (i32 wx = -half_w; wx <= half_w; ++wx) {
                    i32 px = std::max(0, std::min(width - 1, x + wx));
                    i32 py = std::max(0, std::min(height - 1, y + wy));

                    // Spatial gradients (Sobel-like)
                    i32 px1 = std::max(0, px - 1), px2 = std::min(width - 1, px + 1);
                    i32 py1 = std::max(0, py - 1), py2 = std::min(height - 1, py + 1);

                    f32 ix = (gray_a[py * width + px2] - gray_a[py * width + px1]) * 0.5f;
                    f32 iy = (gray_a[py2 * width + px] - gray_a[py1 * width + px]) * 0.5f;
                    f32 it = gray_b[py * width + px] - gray_a[py * width + px];

                    // Warp by current flow estimate
                    f32 warped_x = px + flow_x[py * width + px];
                    f32 warped_y = py + flow_y[py * width + px];
                    i32 wx2 = std::max(0, std::min(width - 1, static_cast<i32>(warped_x)));
                    i32 wy2 = std::max(0, std::min(height - 1, static_cast<i32>(warped_y)));
                    it = gray_b[wy2 * width + wx2] - gray_a[py * width + px];

                    sum_ixx += ix * ix;
                    sum_iyy += iy * iy;
                    sum_ixy += ix * iy;
                    sum_ixt += ix * it;
                    sum_iyt += iy * it;
                }
            }

            // Solve 2x2 system: [Ixx Ixy; Ixy Iyy] * [u; v] = -[Ixt; Iyt]
            f64 det = sum_ixx * sum_iyy - sum_ixy * sum_ixy;
            if (std::abs(det) > 1e-10) {
                f64 inv_det = 1.0 / det;
                f32 du = static_cast<f32>((-sum_iyy * sum_ixt + sum_ixy * sum_iyt) * inv_det);
                f32 dv = static_cast<f32>((sum_ixy * sum_ixt - sum_ixx * sum_iyt) * inv_det);
                flow_x[y * width + x] += du;
                flow_y[y * width + x] += dv;
            }
        }
    }
}

void OpticalFlowEngine::compute_flow_pyramid(const f32* gray_a, const f32* gray_b,
                                               i32 width, i32 height,
                                               f32* out_flow_x, f32* out_flow_y) const {
    // Build image pyramids
    struct Level { std::vector<f32> img_a, img_b; i32 w, h; };
    std::vector<Level> pyramid(pyramid_levels_);

    pyramid[0].img_a.assign(gray_a, gray_a + width * height);
    pyramid[0].img_b.assign(gray_b, gray_b + width * height);
    pyramid[0].w = width;
    pyramid[0].h = height;

    for (i32 l = 1; l < pyramid_levels_; ++l) {
        i32 pw = pyramid[l-1].w / 2, ph = pyramid[l-1].h / 2;
        if (pw < 4 || ph < 4) { pyramid.resize(l); break; }
        pyramid[l].w = pw;
        pyramid[l].h = ph;
        pyramid[l].img_a.resize(pw * ph);
        pyramid[l].img_b.resize(pw * ph);
        downsample(pyramid[l-1].img_a.data(), pyramid[l].img_a.data(), pyramid[l-1].w, pyramid[l-1].h);
        downsample(pyramid[l-1].img_b.data(), pyramid[l].img_b.data(), pyramid[l-1].w, pyramid[l-1].h);
    }

    // Coarse-to-fine flow estimation
    i32 top = static_cast<i32>(pyramid.size()) - 1;
    std::vector<f32> fx(pyramid[top].w * pyramid[top].h, 0.0f);
    std::vector<f32> fy(pyramid[top].w * pyramid[top].h, 0.0f);

    for (i32 l = top; l >= 0; --l) {
        i32 lw = pyramid[l].w, lh = pyramid[l].h;

        if (l < top) {
            // Upsample flow from coarser level
            std::vector<f32> ufx(lw * lh), ufy(lw * lh);
            upsample_flow(fx.data(), fy.data(), ufx.data(), ufy.data(),
                          pyramid[l+1].w, pyramid[l+1].h);
            fx = std::move(ufx);
            fy = std::move(ufy);
        }

        // Refine at this level
        for (i32 iter = 0; iter < iterations_; ++iter) {
            compute_flow_level(pyramid[l].img_a.data(), pyramid[l].img_b.data(),
                               lw, lh, fx.data(), fy.data());
        }
    }

    std::memcpy(out_flow_x, fx.data(), width * height * sizeof(f32));
    std::memcpy(out_flow_y, fy.data(), width * height * sizeof(f32));
}

OpticalFlowField OpticalFlowEngine::compute_flow(const f32* frame_a, const f32* frame_b,
                                                   i32 width, i32 height) const {
    OpticalFlowField field;
    field.width = width;
    field.height = height;
    i32 npx = width * height;
    field.flow_x.resize(npx, 0.0f);
    field.flow_y.resize(npx, 0.0f);
    field.confidence.resize(npx, 1.0f);

    // Convert to grayscale
    std::vector<f32> gray_a(npx), gray_b(npx);
    for (i32 i = 0; i < npx; ++i) {
        gray_a[i] = 0.299f * frame_a[i*4] + 0.587f * frame_a[i*4+1] + 0.114f * frame_a[i*4+2];
        gray_b[i] = 0.299f * frame_b[i*4] + 0.587f * frame_b[i*4+1] + 0.114f * frame_b[i*4+2];
    }

    compute_flow_pyramid(gray_a.data(), gray_b.data(), width, height,
                          field.flow_x.data(), field.flow_y.data());

    // Compute confidence based on flow magnitude consistency
    for (i32 i = 0; i < npx; ++i) {
        f32 mag = std::sqrt(field.flow_x[i] * field.flow_x[i] + field.flow_y[i] * field.flow_y[i]);
        field.confidence[i] = std::exp(-mag * 0.05f);
    }

    return field;
}

void OpticalFlowEngine::detect_occlusions(const OpticalFlowField& flow_ab,
                                            const OpticalFlowField& flow_ba,
                                            std::vector<f32>& occlusion_mask,
                                            i32 width, i32 height) const {
    i32 npx = width * height;
    occlusion_mask.resize(npx, 0.0f);

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            i32 idx = y * width + x;
            f32 fx = flow_ab.flow_x[idx];
            f32 fy = flow_ab.flow_y[idx];

            // Where does this pixel land in frame B?
            i32 bx = std::max(0, std::min(width - 1, static_cast<i32>(x + fx)));
            i32 by = std::max(0, std::min(height - 1, static_cast<i32>(y + fy)));
            i32 bidx = by * width + bx;

            // Forward-backward consistency check
            f32 bfx = flow_ba.flow_x[bidx];
            f32 bfy = flow_ba.flow_y[bidx];

            f32 diff_x = fx + bfx;
            f32 diff_y = fy + bfy;
            f32 diff = std::sqrt(diff_x * diff_x + diff_y * diff_y);
            f32 mag = std::sqrt(fx * fx + fy * fy) + std::sqrt(bfx * bfx + bfy * bfy);

            // Occlusion if forward-backward error is large relative to flow magnitude
            if (diff > 0.5f + 0.05f * mag) {
                occlusion_mask[idx] = 1.0f;
            }
        }
    }
}

void OpticalFlowEngine::interpolate_frame(const f32* frame_a, const f32* frame_b,
                                            const OpticalFlowField& flow_ab,
                                            const OpticalFlowField& flow_ba,
                                            f32 t, f32* output,
                                            i32 width, i32 height) const {
    // Detect occlusions
    std::vector<f32> occ_mask;
    detect_occlusions(flow_ab, flow_ba, occ_mask, width, height);

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            i32 idx = y * width + x;

            // Warp from A toward B by t
            f32 ax = x + flow_ab.flow_x[idx] * t;
            f32 ay = y + flow_ab.flow_y[idx] * t;

            // Warp from B toward A by (1-t)
            f32 bx = x - flow_ba.flow_x[idx] * (1.0f - t);
            f32 by = y - flow_ba.flow_y[idx] * (1.0f - t);

            // Clamp
            ax = std::max(0.0f, std::min(static_cast<f32>(width - 1), ax));
            ay = std::max(0.0f, std::min(static_cast<f32>(height - 1), ay));
            bx = std::max(0.0f, std::min(static_cast<f32>(width - 1), bx));
            by = std::max(0.0f, std::min(static_cast<f32>(height - 1), by));

            // Bilinear sample from both frames
            f32 sa[4], sb[4];
            fx::sample_bilinear(frame_a, width, height, ax, ay, sa);
            fx::sample_bilinear(frame_b, width, height, bx, by, sb);

            // Blend based on t and occlusion
            f32 w_a = 1.0f - t;
            f32 w_b = t;

            // Adjust weights for occluded regions
            if (occ_mask[idx] > 0.5f) {
                // In occluded regions, prefer the frame with higher confidence
                if (flow_ab.confidence[idx] > flow_ba.confidence[idx]) {
                    w_a = 1.0f; w_b = 0.0f;
                } else {
                    w_a = 0.0f; w_b = 1.0f;
                }
            }

            i32 oidx = idx * 4;
            for (i32 c = 0; c < 4; ++c) {
                output[oidx + c] = sa[c] * w_a + sb[c] * w_b;
            }
        }
    }
}

void OpticalFlowEngine::generate_intermediate(const f32* frame_a, const f32* frame_b,
                                                f32 t, f32* output,
                                                i32 width, i32 height) const {
    OpticalFlowField flow_ab = compute_flow(frame_a, frame_b, width, height);
    OpticalFlowField flow_ba = compute_flow(frame_b, frame_a, width, height);
    interpolate_frame(frame_a, frame_b, flow_ab, flow_ba, t, output, width, height);
}

// ============================================================
// TimeRemapNode
// ============================================================

TimeRemapNode::TimeRemapNode() {
    add_input({"source", "Source", ValueType::Texture, {}, false, false, true});
    // Initialize time curve: identity mapping (output time = input time)
    Keyframe k0;
    k0.time = Rational(0, 1);
    k0.value = 0.0f;
    k0.interp = InterpMode::Linear;
    time_curve_.add_keyframe(k0);

    Keyframe k1;
    k1.time = Rational(10, 1);  // 10 seconds
    k1.value = 10.0f;
    k1.interp = InterpMode::Linear;
    time_curve_.add_keyframe(k1);
}

NodePtr TimeRemapNode::copy() const {
    auto c = std::make_shared<TimeRemapNode>();
    c->time_curve_ = time_curve_;
    c->interp_ = interp_;
    return c;
}

Rational TimeRemapNode::adjust_input_time(const Rational& time) const {
    f32 mapped = time_curve_.evaluate_float(time);
    return Rational(static_cast<i64>(mapped * 10000), 10000);
}

void TimeRemapNode::value(const NodeValueTable& input_values,
                           const NodeGlobals& /*globals*/,
                           NodeValueTable& output) const {
    // Pass through the source texture (time adjustment happens via adjust_input_time)
    auto tex = input_values.get("source");
    if (!tex.is_null()) {
        output.push("texture", tex);
    }
}

// ============================================================
// SpeedEffectNode
// ============================================================

SpeedEffectNode::SpeedEffectNode() {
    add_input({"source", "Source", ValueType::Texture, {}, false, false, true});
}

NodePtr SpeedEffectNode::copy() const {
    auto c = std::make_shared<SpeedEffectNode>();
    c->speed_ramp_ = speed_ramp_;
    c->interp_ = interp_;
    c->reverse_ = reverse_;
    return c;
}

Rational SpeedEffectNode::adjust_input_time(const Rational& time) const {
    Rational source = speed_ramp_.source_time(time);
    if (reverse_) {
        // Reverse: map to (duration - source_time)
        // Caller should set duration appropriately
        return Rational(-source.num(), source.den());
    }
    return source;
}

void SpeedEffectNode::value(const NodeValueTable& input_values,
                             const NodeGlobals& /*globals*/,
                             NodeValueTable& output) const {
    auto tex = input_values.get("source");
    if (!tex.is_null()) {
        output.push("texture", tex);
    }
}

// ============================================================
// FreezeFrameNode
// ============================================================

FreezeFrameNode::FreezeFrameNode() {
    add_input({"source", "Source", ValueType::Texture, {}, false, false, true});
}

NodePtr FreezeFrameNode::copy() const {
    auto c = std::make_shared<FreezeFrameNode>();
    c->freeze_time_ = freeze_time_;
    return c;
}

Rational FreezeFrameNode::adjust_input_time(const Rational& /*time*/) const {
    return freeze_time_;
}

void FreezeFrameNode::value(const NodeValueTable& input_values,
                             const NodeGlobals& /*globals*/,
                             NodeValueTable& output) const {
    auto tex = input_values.get("source");
    if (!tex.is_null()) {
        output.push("texture", tex);
    }
}

// ============================================================
// StrobeNode
// ============================================================

StrobeNode::StrobeNode() {
    add_input({"source", "Source", ValueType::Texture, {}, false, false, true});
}

NodePtr StrobeNode::copy() const {
    auto c = std::make_shared<StrobeNode>();
    c->interval_ = interval_;
    c->random_phase_ = random_phase_;
    c->mode_ = mode_;
    std::memcpy(c->strobe_color, strobe_color, sizeof(strobe_color));
    return c;
}

void StrobeNode::value(const NodeValueTable& input_values,
                        const NodeGlobals& globals,
                        NodeValueTable& output) const {
    auto tex = input_values.get("source");
    if (tex.is_null()) return;

    // Determine if this is a strobe frame
    f64 frame = globals.time.to_double() * 24.0;  // Approximate frame number
    i32 frame_i = static_cast<i32>(frame);

    bool is_strobe_frame;
    if (random_phase_) {
        // Hash-based pseudo-random
        u32 seed = static_cast<u32>(frame_i * 2654435761u);
        is_strobe_frame = (seed % static_cast<u32>(interval_)) == 0;
    } else {
        is_strobe_frame = (frame_i % static_cast<i32>(interval_)) == 0;
    }

    if (is_strobe_frame || mode_ == StrobeMode::FreezeAndBlend) {
        output.push("texture", tex);
    } else {
        // Non-strobe frame
        i32 w = globals.video_params.width;
        i32 h = globals.video_params.height;
        if (w <= 0 || h <= 0) return;

        switch (mode_) {
        case StrobeMode::MakeTransparent: {
            // Output transparent frame
            std::vector<f32> buffer(static_cast<i64>(w) * h * 4, 0.0f);
            output.push("texture", NodeValue(ValueType::Texture, std::move(buffer)));
            break;
        }
        case StrobeMode::ColorOnly: {
            // Output solid color
            std::vector<f32> buffer(static_cast<i64>(w) * h * 4);
            for (i32 i = 0; i < w * h; ++i) {
                buffer[i * 4 + 0] = strobe_color[0];
                buffer[i * 4 + 1] = strobe_color[1];
                buffer[i * 4 + 2] = strobe_color[2];
                buffer[i * 4 + 3] = strobe_color[3];
            }
            output.push("texture", NodeValue(ValueType::Texture, std::move(buffer)));
            break;
        }
        default:
            output.push("texture", tex);
            break;
        }
    }
}

} // namespace hola
