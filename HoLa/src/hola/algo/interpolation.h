#pragma once

#include "hola/algo/types.h"

#include <vector>

namespace hola::algo {

f32 clampf(f32 v, f32 lo, f32 hi);
f32 lerpf(f32 a, f32 b, f32 t);
f32 smoothstep(f32 edge0, f32 edge1, f32 x);

f32 ease_in(f32 t);
f32 ease_out(f32 t);
f32 ease_in_out(f32 t);

f32 catmull_rom(f32 p0, f32 p1, f32 p2, f32 p3, f32 t);

f32 cubic_bezier(f32 p0, f32 p1, f32 p2, f32 p3, f32 t);
f32 cubic_bezier_derivative(f32 p0, f32 p1, f32 p2, f32 p3, f32 t);
f32 solve_cubic_bezier_parameter(f32 x, f32 x0, f32 x1, f32 x2, f32 x3);

f32 damped_spring(f32 t, f32 v0, f32 v1, f32 stiffness, f32 damping, f32 mass);

class NaturalCubicSpline {
public:
    void build(const std::vector<f32>& xs, const std::vector<f32>& ys);
    f32 evaluate(f32 x) const;
    void build_lut(std::vector<f32>& lut, i32 size = 1024) const;
    bool empty() const { return segments_.empty(); }

private:
    struct Segment {
        f32 a = 0.0f;
        f32 b = 0.0f;
        f32 c = 0.0f;
        f32 d = 0.0f;
        f32 x0 = 0.0f;
    };

    std::vector<Segment> segments_;
    f32 x_min_ = 0.0f;
    f32 x_max_ = 1.0f;
};

} // namespace hola::algo
