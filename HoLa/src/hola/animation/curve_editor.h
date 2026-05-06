#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/rational.h"
#include <vector>
#include <string>
#include <functional>

namespace hola {

// A control point on an animation curve
struct CurvePoint {
    f64 time = 0;
    f64 value = 0;

    // Bezier tangent handles (relative to point)
    f64 in_tangent_x = -0.1;
    f64 in_tangent_y = 0;
    f64 out_tangent_x = 0.1;
    f64 out_tangent_y = 0;

    enum class TangentMode { Free, Aligned, Flat, Linear, Auto } tangent_mode = TangentMode::Auto;

    bool operator<(const CurvePoint& other) const { return time < other.time; }
};

// An animation curve (f64 -> f64 mapping)
class AnimCurve {
public:
    AnimCurve() = default;
    explicit AnimCurve(std::string name);

    const std::string& name() const { return name_; }

    // Edit points
    void add_point(CurvePoint point);
    void remove_point(i32 index);
    void move_point(i32 index, f64 new_time, f64 new_value);
    void set_tangent(i32 index, f64 in_x, f64 in_y, f64 out_x, f64 out_y);
    void set_tangent_mode(i32 index, CurvePoint::TangentMode mode);

    // Evaluate
    f64 evaluate(f64 time) const;

    // Auto-compute tangents for smooth curves (Catmull-Rom style)
    void auto_tangents();

    // Flatten tangents (make horizontal)
    void flatten_tangents(i32 index);

    // Points
    const std::vector<CurvePoint>& points() const { return points_; }
    i32 point_count() const { return static_cast<i32>(points_.size()); }

    // Time range
    f64 start_time() const;
    f64 end_time() const;

    // Pre/post infinity behavior
    enum class Extrapolation { Constant, Linear, Cycle, PingPong };
    void set_pre_extrapolation(Extrapolation e) { pre_extrap_ = e; }
    void set_post_extrapolation(Extrapolation e) { post_extrap_ = e; }
    Extrapolation pre_extrapolation() const { return pre_extrap_; }
    Extrapolation post_extrapolation() const { return post_extrap_; }

    // Bake curve to uniform samples
    std::vector<f64> bake(f64 start, f64 end, f64 step) const;

private:
    std::string name_;
    std::vector<CurvePoint> points_;
    Extrapolation pre_extrap_ = Extrapolation::Constant;
    Extrapolation post_extrap_ = Extrapolation::Constant;

    f64 evaluate_segment(const CurvePoint& a, const CurvePoint& b, f64 t) const;
    f64 apply_extrapolation(f64 time, Extrapolation mode) const;
};

} // namespace hola
