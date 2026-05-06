#include "hola/animation/curve_editor.h"
#include <algorithm>
#include <cmath>

namespace hola {

AnimCurve::AnimCurve(std::string name) : name_(std::move(name)) {}

void AnimCurve::add_point(CurvePoint point) {
    auto it = std::lower_bound(points_.begin(), points_.end(), point);
    points_.insert(it, point);
}

void AnimCurve::remove_point(i32 index) {
    if (index >= 0 && index < static_cast<i32>(points_.size())) {
        points_.erase(points_.begin() + index);
    }
}

void AnimCurve::move_point(i32 index, f64 new_time, f64 new_value) {
    if (index < 0 || index >= static_cast<i32>(points_.size())) return;
    points_[index].time = new_time;
    points_[index].value = new_value;
    std::sort(points_.begin(), points_.end());
}

void AnimCurve::set_tangent(i32 index, f64 in_x, f64 in_y, f64 out_x, f64 out_y) {
    if (index < 0 || index >= static_cast<i32>(points_.size())) return;
    auto& p = points_[index];
    p.in_tangent_x = in_x;
    p.in_tangent_y = in_y;
    p.out_tangent_x = out_x;
    p.out_tangent_y = out_y;
    p.tangent_mode = CurvePoint::TangentMode::Free;
}

void AnimCurve::set_tangent_mode(i32 index, CurvePoint::TangentMode mode) {
    if (index < 0 || index >= static_cast<i32>(points_.size())) return;
    points_[index].tangent_mode = mode;

    if (mode == CurvePoint::TangentMode::Flat) {
        flatten_tangents(index);
    } else if (mode == CurvePoint::TangentMode::Auto) {
        auto_tangents();
    }
}

f64 AnimCurve::evaluate(f64 time) const {
    if (points_.empty()) return 0.0;
    if (points_.size() == 1) return points_[0].value;

    f64 first = points_.front().time;
    f64 last = points_.back().time;

    // Handle extrapolation
    if (time < first) {
        return apply_extrapolation(time, pre_extrap_);
    }
    if (time > last) {
        return apply_extrapolation(time, post_extrap_);
    }

    // At or before first point
    if (time <= first) return points_.front().value;
    // At or after last point
    if (time >= last) return points_.back().value;

    // Find surrounding segment
    for (i32 i = 0; i < static_cast<i32>(points_.size()) - 1; ++i) {
        if (time >= points_[i].time && time <= points_[i + 1].time) {
            f64 seg_duration = points_[i + 1].time - points_[i].time;
            if (seg_duration < 1e-12) return points_[i].value;
            f64 local_t = (time - points_[i].time) / seg_duration;
            return evaluate_segment(points_[i], points_[i + 1], local_t);
        }
    }

    return points_.back().value;
}

f64 AnimCurve::evaluate_segment(const CurvePoint& a, const CurvePoint& b, f64 t) const {
    // Cubic Hermite interpolation using bezier tangent handles
    // Convert tangent handles to Hermite tangents scaled by segment duration
    f64 seg_duration = b.time - a.time;
    if (seg_duration < 1e-12) return a.value;

    // Out tangent of a: slope = out_tangent_y / out_tangent_x, scaled by duration
    f64 m0 = 0.0;
    if (std::abs(a.out_tangent_x) > 1e-12) {
        m0 = (a.out_tangent_y / a.out_tangent_x) * seg_duration;
    }

    // In tangent of b: slope = in_tangent_y / in_tangent_x, scaled by duration
    f64 m1 = 0.0;
    if (std::abs(b.in_tangent_x) > 1e-12) {
        m1 = (b.in_tangent_y / b.in_tangent_x) * seg_duration;
    }

    // Hermite basis functions
    f64 t2 = t * t;
    f64 t3 = t2 * t;
    f64 h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
    f64 h10 = t3 - 2.0 * t2 + t;
    f64 h01 = -2.0 * t3 + 3.0 * t2;
    f64 h11 = t3 - t2;

    return h00 * a.value + h10 * m0 + h01 * b.value + h11 * m1;
}

void AnimCurve::auto_tangents() {
    i32 n = static_cast<i32>(points_.size());
    if (n < 2) return;

    for (i32 i = 0; i < n; ++i) {
        auto& p = points_[i];
        if (p.tangent_mode != CurvePoint::TangentMode::Auto &&
            p.tangent_mode != CurvePoint::TangentMode::Aligned) {
            continue;
        }

        f64 slope = 0.0;
        if (i == 0) {
            // First point: use forward difference
            f64 dt = points_[1].time - p.time;
            if (std::abs(dt) > 1e-12) {
                slope = (points_[1].value - p.value) / dt;
            }
        } else if (i == n - 1) {
            // Last point: use backward difference
            f64 dt = p.time - points_[i - 1].time;
            if (std::abs(dt) > 1e-12) {
                slope = (p.value - points_[i - 1].value) / dt;
            }
        } else {
            // Interior: Catmull-Rom tangent = (P[i+1] - P[i-1]) / (t[i+1] - t[i-1])
            f64 dt = points_[i + 1].time - points_[i - 1].time;
            if (std::abs(dt) > 1e-12) {
                slope = (points_[i + 1].value - points_[i - 1].value) / dt;
            }
        }

        // Set tangent handles: default handle length is 1/3 of neighboring segment
        f64 left_len = (i > 0) ? (p.time - points_[i - 1].time) / 3.0 : 0.1;
        f64 right_len = (i < n - 1) ? (points_[i + 1].time - p.time) / 3.0 : 0.1;

        p.in_tangent_x = -left_len;
        p.in_tangent_y = -slope * left_len;
        p.out_tangent_x = right_len;
        p.out_tangent_y = slope * right_len;
    }
}

void AnimCurve::flatten_tangents(i32 index) {
    if (index < 0 || index >= static_cast<i32>(points_.size())) return;
    auto& p = points_[index];
    p.in_tangent_y = 0.0;
    p.out_tangent_y = 0.0;
}

f64 AnimCurve::start_time() const {
    return points_.empty() ? 0.0 : points_.front().time;
}

f64 AnimCurve::end_time() const {
    return points_.empty() ? 0.0 : points_.back().time;
}

f64 AnimCurve::apply_extrapolation(f64 time, Extrapolation mode) const {
    if (points_.size() < 2) {
        return points_.empty() ? 0.0 : points_[0].value;
    }

    f64 first = points_.front().time;
    f64 last = points_.back().time;
    f64 duration = last - first;

    if (duration < 1e-12) {
        return points_.front().value;
    }

    switch (mode) {
        case Extrapolation::Constant: {
            if (time < first) return points_.front().value;
            return points_.back().value;
        }
        case Extrapolation::Linear: {
            if (time < first) {
                // Extend using first segment's tangent
                const auto& p = points_.front();
                f64 slope = 0.0;
                if (std::abs(p.out_tangent_x) > 1e-12) {
                    slope = p.out_tangent_y / p.out_tangent_x;
                }
                return p.value + slope * (time - first);
            } else {
                // Extend using last segment's tangent
                const auto& p = points_.back();
                f64 slope = 0.0;
                if (std::abs(p.in_tangent_x) > 1e-12) {
                    slope = p.in_tangent_y / p.in_tangent_x;
                }
                return p.value + slope * (time - last);
            }
        }
        case Extrapolation::Cycle: {
            f64 offset = time - first;
            f64 wrapped = std::fmod(offset, duration);
            if (wrapped < 0.0) wrapped += duration;
            return evaluate(first + wrapped);
        }
        case Extrapolation::PingPong: {
            f64 offset = time - first;
            f64 cycle = duration * 2.0;
            f64 wrapped = std::fmod(offset, cycle);
            if (wrapped < 0.0) wrapped += cycle;
            if (wrapped > duration) {
                wrapped = cycle - wrapped;
            }
            return evaluate(first + wrapped);
        }
    }

    return 0.0;
}

std::vector<f64> AnimCurve::bake(f64 start, f64 end, f64 step) const {
    std::vector<f64> samples;
    if (step <= 0.0 || start > end) return samples;

    for (f64 t = start; t <= end + step * 0.5; t += step) {
        samples.push_back(evaluate(t));
    }
    return samples;
}

} // namespace hola
