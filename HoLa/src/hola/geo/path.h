// hola/geo/path.h - 2D vector path
#pragma once

#include "hola/algo/vec.h"
#include "hola/algo/matrix.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>

namespace hola::geo {

using hola::f32;
using hola::i32;
using hola::u8;

// Path command types
enum class PathCmd : u8 {
    MoveTo,     // move to point (1 point)
    LineTo,     // line to point (1 point)
    QuadTo,     // quadratic bezier (control + end = 2 points)
    CubicTo,    // cubic bezier (ctrl1 + ctrl2 + end = 3 points)
    Close,      // close subpath (0 points)
};

// A 2D vector path (like SVG path or PostScript path)
class Path {
public:
    Path() = default;

    // Building commands
    void move_to(f32 x, f32 y);
    void line_to(f32 x, f32 y);
    void quad_to(f32 cx, f32 cy, f32 x, f32 y);
    void cubic_to(f32 c1x, f32 c1y, f32 c2x, f32 c2y, f32 x, f32 y);
    void close();

    // Convenience: common shapes
    static Path rect(f32 x, f32 y, f32 w, f32 h);
    static Path rounded_rect(f32 x, f32 y, f32 w, f32 h, f32 radius);
    static Path circle(f32 cx, f32 cy, f32 radius, i32 segments = 64);
    static Path ellipse(f32 cx, f32 cy, f32 rx, f32 ry, i32 segments = 64);

    // Queries
    bool empty() const;
    i32 command_count() const;
    i32 point_count() const;

    // Bounding box
    struct BBox { f32 min_x, min_y, max_x, max_y; };
    BBox bounding_box() const;

    // Length of the path (approximate for curves)
    f32 length() const;

    // Point at parameter t along the path (0 = start, 1 = end)
    algo::Vec2 point_at(f32 t) const;

    // Transform all points
    void transform(const algo::Mat3& matrix);

    // Reverse winding direction
    void reverse();

    // Flatten curves to line segments (for rasterization)
    Path flatten(f32 tolerance = 0.25f) const;

    // Access raw data
    const std::vector<PathCmd>& commands() const { return commands_; }
    const std::vector<algo::Vec2>& points() const { return points_; }

private:
    std::vector<PathCmd> commands_;
    std::vector<algo::Vec2> points_;
};

} // namespace hola::geo
