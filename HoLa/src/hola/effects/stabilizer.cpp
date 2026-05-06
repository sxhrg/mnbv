#include "stabilizer.h"
#include "hola/algo/interpolation.h"
#include "hola/algo/random.h"
#include <cstring>
#include <cstdlib>
#include <cassert>
#include <span>

namespace hola {

namespace {

std::vector<f64> smooth_with_spline(std::span<const f64> values, i32 smoothness) {
    const i32 count = static_cast<i32>(values.size());
    std::vector<f64> smoothed(values.begin(), values.end());
    if (count < 3) {
        return smoothed;
    }

    const i32 window_radius = std::clamp(smoothness / 10, 1, std::max(1, count / 3));
    const i32 sample_step = std::clamp(window_radius, 1, count - 1);

    std::vector<f32> xs;
    std::vector<f32> ys;
    xs.reserve(static_cast<size_t>(count / sample_step + 2));
    ys.reserve(xs.capacity());

    auto add_anchor = [&](i32 center) {
        if (center == 0 || center == count - 1) {
            if (!xs.empty() && static_cast<i32>(xs.back()) == center) {
                ys.back() = static_cast<f32>(values[static_cast<size_t>(center)]);
                return;
            }
            xs.push_back(static_cast<f32>(center));
            ys.push_back(static_cast<f32>(values[static_cast<size_t>(center)]));
            return;
        }

        const i32 start = std::max(0, center - window_radius);
        const i32 end = std::min(count - 1, center + window_radius);
        f64 sum = 0.0;
        i32 samples = 0;
        for (i32 i = start; i <= end; ++i) {
            sum += values[static_cast<size_t>(i)];
            ++samples;
        }

        if (!xs.empty() && static_cast<i32>(xs.back()) == center) {
            ys.back() = static_cast<f32>(sum / std::max(1, samples));
            return;
        }

        xs.push_back(static_cast<f32>(center));
        ys.push_back(static_cast<f32>(sum / std::max(1, samples)));
    };

    add_anchor(0);
    for (i32 i = window_radius; i <= count - 1 - window_radius; i += sample_step) {
        add_anchor(i);
    }
    add_anchor(count - 1);

    if (xs.size() < 2) {
        return smoothed;
    }

    algo::NaturalCubicSpline spline;
    spline.build(xs, ys);
    for (i32 i = 0; i < count; ++i) {
        smoothed[static_cast<size_t>(i)] = spline.evaluate(static_cast<f32>(i));
    }

    smoothed.front() = values.front();
    smoothed.back() = values.back();
    return smoothed;
}

} // namespace

// ===========================================================================
// MotionAnalyzer
// ===========================================================================

MotionAnalyzer::MotionAnalyzer() {}
MotionAnalyzer::~MotionAnalyzer() {}

void MotionAnalyzer::compute_gradients_(const uint8_t* img, i32 w, i32 h,
                                        std::vector<f32>& Ix, std::vector<f32>& Iy) {
    Ix.resize(w * h, 0.0f);
    Iy.resize(w * h, 0.0f);
    for (i32 y = 1; y < h - 1; ++y) {
        for (i32 x = 1; x < w - 1; ++x) {
            Ix[y * w + x] = (static_cast<f32>(img[y * w + x + 1]) -
                             static_cast<f32>(img[y * w + x - 1])) * 0.5f;
            Iy[y * w + x] = (static_cast<f32>(img[(y + 1) * w + x]) -
                             static_cast<f32>(img[(y - 1) * w + x])) * 0.5f;
        }
    }
}

f32 MotionAnalyzer::harris_response_(const std::vector<f32>& Ix, const std::vector<f32>& Iy,
                                     i32 w, i32 h, i32 cx, i32 cy) {
    f32 sum_ix2 = 0, sum_iy2 = 0, sum_ixiy = 0;
    const i32 half = 2;
    for (i32 dy = -half; dy <= half; ++dy) {
        for (i32 dx = -half; dx <= half; ++dx) {
            i32 px = cx + dx;
            i32 py = cy + dy;
            if (px < 0 || px >= w || py < 0 || py >= h) continue;
            f32 ix = Ix[py * w + px];
            f32 iy = Iy[py * w + px];
            sum_ix2  += ix * ix;
            sum_iy2  += iy * iy;
            sum_ixiy += ix * iy;
        }
    }
    f32 det   = sum_ix2 * sum_iy2 - sum_ixiy * sum_ixiy;
    f32 trace = sum_ix2 + sum_iy2;
    return det - harris_k * trace * trace;
}

std::vector<FeaturePoint> MotionAnalyzer::detect_features(const uint8_t* frame, i32 w, i32 h) {
    std::vector<f32> Ix, Iy;
    compute_gradients_(frame, w, h, Ix, Iy);

    const i32 margin = 4;
    std::vector<f32> response(w * h, 0.0f);
    for (i32 y = margin; y < h - margin; ++y) {
        for (i32 x = margin; x < w - margin; ++x) {
            response[y * w + x] = harris_response_(Ix, Iy, w, h, x, y);
        }
    }

    struct Candidate { f32 x; f32 y; f32 r; };
    std::vector<Candidate> candidates;
    for (i32 y = margin; y < h - margin; ++y) {
        for (i32 x = margin; x < w - margin; ++x) {
            f32 r = response[y * w + x];
            if (r < harris_threshold) continue;
            bool is_max = true;
            for (i32 dy = -nms_radius; dy <= nms_radius && is_max; ++dy) {
                for (i32 dx = -nms_radius; dx <= nms_radius && is_max; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    i32 nx = x + dx, ny = y + dy;
                    if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                        if (response[ny * w + nx] >= r) is_max = false;
                    }
                }
            }
            if (is_max) candidates.push_back({static_cast<f32>(x), static_cast<f32>(y), r});
        }
    }

    std::sort(candidates.begin(), candidates.end(),
              [](const Candidate& a, const Candidate& b) { return a.r > b.r; });
    if (static_cast<i32>(candidates.size()) > max_features)
        candidates.resize(max_features);

    std::vector<FeaturePoint> features;
    features.reserve(candidates.size());
    for (auto& c : candidates) {
        features.emplace_back(c.x, c.y, c.r, next_track_id_++);
    }
    return features;
}

void MotionAnalyzer::track_features(const uint8_t* prev_frame, const uint8_t* curr_frame,
                                    std::vector<FeaturePoint>& features, i32 w, i32 h) {
    const i32 half_win = lk_window_size / 2;
    std::vector<f32> Ix, Iy;
    compute_gradients_(prev_frame, w, h, Ix, Iy);

    for (auto& fp : features) {
        if (fp.lost) continue;
        fp.prev_x = fp.x;
        fp.prev_y = fp.y;
        f32 ux = 0.0f, uy = 0.0f;

        for (i32 iter = 0; iter < lk_max_iterations; ++iter) {
            f32 sum_ixx = 0, sum_iyy = 0, sum_ixy = 0;
            f32 sum_ixt = 0, sum_iyt = 0;

            for (i32 dy = -half_win; dy <= half_win; ++dy) {
                for (i32 dx = -half_win; dx <= half_win; ++dx) {
                    i32 px = static_cast<i32>(fp.prev_x + dx);
                    i32 py = static_cast<i32>(fp.prev_y + dy);
                    i32 qx = static_cast<i32>(fp.prev_x + ux + dx);
                    i32 qy = static_cast<i32>(fp.prev_y + uy + dy);

                    if (px < 0 || px >= w || py < 0 || py >= h) continue;
                    if (qx < 0 || qx >= w || qy < 0 || qy >= h) continue;

                    f32 ix = Ix[py * w + px];
                    f32 iy = Iy[py * w + px];
                    f32 it = static_cast<f32>(curr_frame[qy * w + qx]) -
                             static_cast<f32>(prev_frame[py * w + px]);

                    sum_ixx += ix * ix;
                    sum_iyy += iy * iy;
                    sum_ixy += ix * iy;
                    sum_ixt += ix * it;
                    sum_iyt += iy * it;
                }
            }

            f32 det = sum_ixx * sum_iyy - sum_ixy * sum_ixy;
            if (std::abs(det) < 1e-6f) {
                fp.lost = true;
                break;
            }

            f32 dux = -(sum_iyy * sum_ixt - sum_ixy * sum_iyt) / det;
            f32 duy = -(sum_ixx * sum_iyt - sum_ixy * sum_ixt) / det;
            ux += dux;
            uy += duy;

            if (std::abs(dux) < lk_epsilon && std::abs(duy) < lk_epsilon)
                break;
        }

        fp.x = fp.prev_x + ux;
        fp.y = fp.prev_y + uy;
        if (fp.x < 0 || fp.x >= w || fp.y < 0 || fp.y >= h)
            fp.lost = true;
    }
}

FrameMotion MotionAnalyzer::estimate_motion(const std::vector<FeaturePoint>& prev_features,
                                            const std::vector<FeaturePoint>& curr_features) {
    FrameMotion result;
    struct Match { f32 px, py, cx, cy; };
    std::vector<Match> matches;
    for (size_t i = 0; i < curr_features.size(); ++i) {
        if (curr_features[i].lost) continue;
        matches.push_back({curr_features[i].prev_x, curr_features[i].prev_y,
                           curr_features[i].x, curr_features[i].y});
    }

    if (matches.size() < 3) {
        result.confidence = 0.0;
        return result;
    }

    algo::RandomEngine rng(42u);
    i32 best_inliers = 0;
    f64 best_dx = 0, best_dy = 0, best_rot = 0, best_scale = 1.0;

    for (i32 iter = 0; iter < ransac_iterations; ++iter) {
        i32 i0 = rng.uniform_i32(0, static_cast<i32>(matches.size()));
        i32 i1 = rng.uniform_i32(0, static_cast<i32>(matches.size()));
        if (i0 == i1) continue;

        auto& m0 = matches[i0];
        auto& m1 = matches[i1];

        f64 dpx = m1.px - m0.px, dpy = m1.py - m0.py;
        f64 dcx = m1.cx - m0.cx, dcy = m1.cy - m0.cy;
        f64 denom = dpx * dpx + dpy * dpy;
        if (denom < 1e-8) continue;

        f64 aa = (dpx * dcx + dpy * dcy) / denom;
        f64 bb = (dpx * dcy - dpy * dcx) / denom;
        f64 tx = m0.cx - (aa * m0.px - bb * m0.py);
        f64 ty = m0.cy - (bb * m0.px + aa * m0.py);

        i32 inliers = 0;
        for (auto& m : matches) {
            f64 ex = (aa * m.px - bb * m.py + tx) - m.cx;
            f64 ey = (bb * m.px + aa * m.py + ty) - m.cy;
            f64 err = std::sqrt(ex * ex + ey * ey);
            if (err < ransac_threshold) ++inliers;
        }

        if (inliers > best_inliers) {
            best_inliers = inliers;
            best_dx    = tx;
            best_dy    = ty;
            best_rot   = std::atan2(bb, aa);
            best_scale = std::sqrt(aa * aa + bb * bb);
        }
    }

    result.dx         = best_dx;
    result.dy         = best_dy;
    result.rotation   = best_rot;
    result.scale      = best_scale;
    result.confidence = static_cast<f64>(best_inliers) / matches.size();
    return result;
}

std::vector<FrameMotion> MotionAnalyzer::full_analysis(const std::vector<const uint8_t*>& frames,
                                                       i32 w, i32 h) {
    std::vector<FrameMotion> motions;
    if (frames.size() < 2) return motions;

    auto prev_features = detect_features(frames[0], w, h);

    for (size_t i = 1; i < frames.size(); ++i) {
        auto curr_features = prev_features;
        track_features(frames[i - 1], frames[i], curr_features, w, h);
        FrameMotion fm = estimate_motion(prev_features, curr_features);
        fm.timestamp = static_cast<f64>(i);
        motions.push_back(fm);

        i32 active = 0;
        for (auto& f : curr_features) if (!f.lost) ++active;
        if (active < max_features / 3) {
            prev_features = detect_features(frames[i], w, h);
        } else {
            curr_features.erase(
                std::remove_if(curr_features.begin(), curr_features.end(),
                               [](const FeaturePoint& f) { return f.lost; }),
                curr_features.end());
            prev_features = curr_features;
        }
    }
    return motions;
}

// ===========================================================================
// MotionSmoother
// ===========================================================================

MotionSmoother::MotionSmoother() {}
MotionSmoother::~MotionSmoother() {}

std::vector<f64> MotionSmoother::gaussian_kernel_(i32 radius) {
    std::vector<f64> kernel(2 * radius + 1);
    f64 sigma = radius / 3.0;
    f64 sum = 0;
    for (i32 i = -radius; i <= radius; ++i) {
        kernel[i + radius] = std::exp(-0.5 * (i * i) / (sigma * sigma));
        sum += kernel[i + radius];
    }
    for (auto& v : kernel) v /= sum;
    return kernel;
}

void MotionSmoother::smooth_gaussian_(const std::vector<FrameMotion>& in,
                                      std::vector<FrameMotion>& out) {
    i32 n = static_cast<i32>(in.size());
    out.resize(n);
    i32 radius = std::max(1, static_cast<i32>(smoothness * 0.6));
    auto kernel = gaussian_kernel_(radius);

    for (i32 i = 0; i < n; ++i) {
        f64 sdx = 0, sdy = 0, srot = 0, sscale = 0, sw = 0;
        for (i32 k = -radius; k <= radius; ++k) {
            i32 j = std::clamp(i + k, 0, n - 1);
            f64 w = kernel[k + radius];
            sdx    += in[j].dx * w;
            sdy    += in[j].dy * w;
            srot   += in[j].rotation * w;
            sscale += in[j].scale * w;
            sw     += w;
        }
        out[i].dx        = sdx / sw;
        out[i].dy        = sdy / sw;
        out[i].rotation  = srot / sw;
        out[i].scale     = sscale / sw;
        out[i].confidence = in[i].confidence;
        out[i].timestamp  = in[i].timestamp;
    }
}

void MotionSmoother::smooth_spline_(const std::vector<FrameMotion>& in,
                                    std::vector<FrameMotion>& out) {
    i32 n = static_cast<i32>(in.size());
    out.resize(n);
    if (n < 3) { out = in; return; }

    std::vector<f64> dx_vals(n), dy_vals(n), rot_vals(n), scale_vals(n);
    for (i32 i = 0; i < n; ++i) {
        dx_vals[i]    = in[i].dx;
        dy_vals[i]    = in[i].dy;
        rot_vals[i]   = in[i].rotation;
        scale_vals[i] = in[i].scale;
    }

    dx_vals = smooth_with_spline(dx_vals, smoothness);
    dy_vals = smooth_with_spline(dy_vals, smoothness);
    rot_vals = smooth_with_spline(rot_vals, smoothness);
    scale_vals = smooth_with_spline(scale_vals, smoothness);

    for (i32 i = 0; i < n; ++i) {
        out[i].dx        = dx_vals[i];
        out[i].dy        = dy_vals[i];
        out[i].rotation  = rot_vals[i];
        out[i].scale     = std::max(scale_vals[i], 1e-6);
        out[i].confidence = in[i].confidence;
        out[i].timestamp  = in[i].timestamp;
    }
}

void MotionSmoother::smooth_no_motion_(const std::vector<FrameMotion>& in,
                                       std::vector<FrameMotion>& out) {
    i32 n = static_cast<i32>(in.size());
    out.resize(n);
    for (i32 i = 0; i < n; ++i) {
        out[i] = FrameMotion();
        out[i].timestamp = in[i].timestamp;
        out[i].confidence = in[i].confidence;
    }
}

std::vector<FrameMotion> MotionSmoother::smooth(const std::vector<FrameMotion>& raw_motions) {
    std::vector<FrameMotion> result;
    i32 n = static_cast<i32>(raw_motions.size());
    std::vector<FrameMotion> cumulative(n);
    if (n > 0) {
        cumulative[0] = raw_motions[0];
        for (i32 i = 1; i < n; ++i) {
            cumulative[i].dx       = cumulative[i-1].dx + raw_motions[i].dx;
            cumulative[i].dy       = cumulative[i-1].dy + raw_motions[i].dy;
            cumulative[i].rotation = cumulative[i-1].rotation + raw_motions[i].rotation;
            cumulative[i].scale    = cumulative[i-1].scale * raw_motions[i].scale;
            cumulative[i].timestamp = raw_motions[i].timestamp;
            cumulative[i].confidence = raw_motions[i].confidence;
        }
    }

    std::vector<FrameMotion> smoothed_cum;
    switch (method) {
        case SmoothMethod::Gaussian:     smooth_gaussian_(cumulative, smoothed_cum); break;
        case SmoothMethod::Spline:       smooth_spline_(cumulative, smoothed_cum); break;
        case SmoothMethod::NoMotion:     smooth_no_motion_(cumulative, smoothed_cum); break;
        case SmoothMethod::SubspaceStab: smooth_gaussian_(cumulative, smoothed_cum); break;
    }

    result.resize(n);
    if (n > 0) {
        result[0] = smoothed_cum[0];
        for (i32 i = 1; i < n; ++i) {
            result[i].dx       = smoothed_cum[i].dx - smoothed_cum[i-1].dx;
            result[i].dy       = smoothed_cum[i].dy - smoothed_cum[i-1].dy;
            result[i].rotation = smoothed_cum[i].rotation - smoothed_cum[i-1].rotation;
            result[i].scale    = (smoothed_cum[i-1].scale != 0.0)
                                 ? smoothed_cum[i].scale / smoothed_cum[i-1].scale : 1.0;
            result[i].timestamp  = raw_motions[i].timestamp;
            result[i].confidence = raw_motions[i].confidence;
        }
    }
    return result;
}

std::vector<FrameMotion> MotionSmoother::compute_correction(const std::vector<FrameMotion>& raw,
                                                            const std::vector<FrameMotion>& smoothed) {
    i32 n = static_cast<i32>(raw.size());
    std::vector<FrameMotion> corrections(n);
    for (i32 i = 0; i < n; ++i) {
        corrections[i].dx       = smoothed[i].dx - raw[i].dx;
        corrections[i].dy       = smoothed[i].dy - raw[i].dy;
        corrections[i].rotation = smoothed[i].rotation - raw[i].rotation;
        corrections[i].scale    = (raw[i].scale != 0.0) ? smoothed[i].scale / raw[i].scale : 1.0;
        corrections[i].timestamp  = raw[i].timestamp;
        corrections[i].confidence = raw[i].confidence;
    }
    return corrections;
}

// ===========================================================================
// RollingShutterCorrector
// ===========================================================================

RollingShutterCorrector::RollingShutterCorrector() {}
RollingShutterCorrector::~RollingShutterCorrector() {}

FrameMotion RollingShutterCorrector::interpolate_scanline_(const FrameMotion& motion,
                                                           f32 scanline_frac) {
    FrameMotion result;
    f32 t = scanline_frac * readout_time * correction_strength;
    result.dx       = motion.dx * t;
    result.dy       = motion.dy * t;
    result.rotation = motion.rotation * t;
    result.scale    = 1.0 + (motion.scale - 1.0) * t;
    return result;
}

void RollingShutterCorrector::correct(uint8_t* frame, const FrameMotion& motion, i32 w, i32 h) {
    std::vector<uint8_t> temp(w * h);
    std::memcpy(temp.data(), frame, w * h);

    for (i32 y = 0; y < h; ++y) {
        f32 frac = static_cast<f32>(y) / static_cast<f32>(h);
        FrameMotion line_motion = interpolate_scanline_(motion, frac);

        f64 cos_r = std::cos(-line_motion.rotation);
        f64 sin_r = std::sin(-line_motion.rotation);
        f64 inv_s = 1.0 / line_motion.scale;
        f64 cx = w * 0.5, cy = h * 0.5;

        for (i32 x = 0; x < w; ++x) {
            f64 sx = x - cx - line_motion.dx;
            f64 sy = y - cy - line_motion.dy;
            f64 rx = (cos_r * sx - sin_r * sy) * inv_s + cx;
            f64 ry = (sin_r * sx + cos_r * sy) * inv_s + cy;

            i32 ix = static_cast<i32>(rx + 0.5);
            i32 iy = static_cast<i32>(ry + 0.5);
            if (ix >= 0 && ix < w && iy >= 0 && iy < h) {
                frame[y * w + x] = temp[iy * w + ix];
            }
        }
    }
}

// ===========================================================================
// StabilizerNode
// ===========================================================================

StabilizerNode::StabilizerNode() {}
StabilizerNode::~StabilizerNode() {}

void StabilizerNode::analyze_pass(const std::vector<const uint8_t*>& frames, i32 w, i32 h) {
    raw_motions_ = analyzer.full_analysis(frames, w, h);
    auto smoothed = smoother.smooth(raw_motions_);
    corrections_ = smoother.compute_correction(raw_motions_, smoothed);
    analyzed_ = true;
    if (on_progress) on_progress(1.0f);
}

uint8_t StabilizerNode::sample_border_(const uint8_t* src, i32 w, i32 h,
                                       i32 x, i32 y, i32 ch) {
    (void)ch;
    switch (border_mode) {
        case SynthesisBorder::Crop:
            return 0;
        case SynthesisBorder::Zoom:
            x = std::clamp(x, 0, w - 1);
            y = std::clamp(y, 0, h - 1);
            return src[y * w + x];
        case SynthesisBorder::Mirror:
            if (x < 0) x = -x;
            if (x >= w) x = 2 * w - x - 2;
            if (y < 0) y = -y;
            if (y >= h) y = 2 * h - y - 2;
            x = std::clamp(x, 0, w - 1);
            y = std::clamp(y, 0, h - 1);
            return src[y * w + x];
        case SynthesisBorder::Smear:
            x = std::clamp(x, 0, w - 1);
            y = std::clamp(y, 0, h - 1);
            return src[y * w + x];
    }
    return 0;
}

void StabilizerNode::apply_affine_transform_(const uint8_t* src, uint8_t* dst,
                                             i32 w, i32 h,
                                             f64 dx, f64 dy, f64 rotation, f64 scale) {
    f64 cos_r = std::cos(-rotation);
    f64 sin_r = std::sin(-rotation);
    f64 inv_s = 1.0 / scale;
    f64 cx = w * 0.5, cy = h * 0.5;

    f64 zoom = zoom_to_fill ? (1.0 / crop_ratio) : 1.0;
    inv_s *= zoom;

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f64 sx = (x - cx) * inv_s;
            f64 sy = (y - cy) * inv_s;
            f64 rx = cos_r * sx - sin_r * sy + cx - dx;
            f64 ry = sin_r * sx + cos_r * sy + cy - dy;

            i32 ix = static_cast<i32>(rx + 0.5);
            i32 iy = static_cast<i32>(ry + 0.5);

            if (ix >= 0 && ix < w && iy >= 0 && iy < h) {
                dst[y * w + x] = src[iy * w + ix];
            } else {
                dst[y * w + x] = sample_border_(src, w, h, ix, iy, 0);
            }
        }
    }
}

void StabilizerNode::stabilize_frame(const uint8_t* input, uint8_t* output,
                                     i32 frame_index, i32 w, i32 h) {
    if (!analyzed_ || frame_index < 0 ||
        frame_index >= static_cast<i32>(corrections_.size())) {
        std::memcpy(output, input, w * h);
        return;
    }

    f64 cum_dx = 0, cum_dy = 0, cum_rot = 0, cum_scale = 1.0;
    for (i32 i = 0; i <= frame_index; ++i) {
        cum_dx  += corrections_[i].dx;
        cum_dy  += corrections_[i].dy;
        cum_rot += corrections_[i].rotation;
        cum_scale *= corrections_[i].scale;
    }

    std::vector<uint8_t> temp;
    const uint8_t* src = input;
    if (enable_rolling_shutter && frame_index < static_cast<i32>(raw_motions_.size())) {
        temp.resize(w * h);
        std::memcpy(temp.data(), input, w * h);
        rs_corrector.correct(temp.data(), raw_motions_[frame_index], w, h);
        src = temp.data();
    }

    apply_affine_transform_(src, output, w, h, cum_dx, cum_dy, cum_rot, cum_scale);
}

} // namespace hola
