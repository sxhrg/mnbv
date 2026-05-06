#pragma once
#include "hola/img/image.h"
#include "hola/algo/vec.h"
#include "hola/core/status.h"
#include <vector>

namespace hola::cv {

struct Contour {
    std::vector<algo::Vec2> points;
    f32 area = 0;
    f32 perimeter = 0;
    bool is_hole = false;
    i32 parent = -1;    // index of parent contour (-1 = top level)

    // Bounding box
    f32 bbox_x = 0, bbox_y = 0, bbox_w = 0, bbox_h = 0;

    // Centroid
    algo::Vec2 centroid() const;

    // Circularity (4*pi*area / perimeter^2, 1.0 = perfect circle)
    f32 circularity() const;

    // Convexity (area / convex_hull_area)
    f32 convexity() const;
};

// Find contours in a binary image (Suzuki-Abe algorithm simplified)
Result<std::vector<Contour>> find_contours(const img::Image& binary);

// Approximate contour with fewer points (Douglas-Peucker)
std::vector<algo::Vec2> approximate_contour(const std::vector<algo::Vec2>& contour, f32 epsilon);

// Fit minimum bounding rectangle (rotated)
struct RotatedRect {
    algo::Vec2 center;
    f32 width, height;
    f32 angle;  // radians
};
RotatedRect min_area_rect(const std::vector<algo::Vec2>& points);

// Fit minimum enclosing circle
struct Circle {
    algo::Vec2 center;
    f32 radius;
};
Circle min_enclosing_circle(const std::vector<algo::Vec2>& points);

// Match contour shapes (Hu moments comparison)
f32 match_shapes(const Contour& a, const Contour& b);

// Compute Hu moments for a contour
struct HuMoments {
    f64 h[7]{};
};
HuMoments compute_hu_moments(const std::vector<algo::Vec2>& contour);

} // namespace hola::cv
