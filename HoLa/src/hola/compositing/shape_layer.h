// hola/compositing/shape_layer.h - 形状图层与遮罩
// 对标 AE Shape Layer / Fusion Mask / Nuke Roto：
// - 矢量形状（矩形/椭圆/多边形/星形/自定义路径）
// - 贝塞尔路径编辑
// - 形状运算（合并/相减/相交/排除）
// - 形状描边与填充（纯色/渐变）
// - 遮罩（Alpha/Luminance）

#pragma once

// MIGRATION NOTE: This file is currently in the wrong module.
// Per the HoLa restructuring plan, it should be migrated to:
//   Target module: geo/
//   Target direction: Direction 05 - Vector
// Dependencies on this file should gradually shift to the new location.

#include "hola/core/types.h"
#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/node/node.h"

#include <vector>
#include <memory>
#include <cmath>
#include <algorithm>

namespace hola {

// ============================================================================
// Vec2 - 2D vector
// ============================================================================

struct Vec2 {
    f32 x = 0.0f;
    f32 y = 0.0f;

    Vec2() = default;
    Vec2(f32 x, f32 y) : x(x), y(y) {}

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(f32 s) const { return {x * s, y * s}; }
    Vec2 operator/(f32 s) const { return {x / s, y / s}; }

    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
    Vec2& operator*=(f32 s) { x *= s; y *= s; return *this; }
    Vec2& operator/=(f32 s) { x /= s; y /= s; return *this; }

    bool operator==(const Vec2& o) const { return x == o.x && y == o.y; }
    bool operator!=(const Vec2& o) const { return !(*this == o); }

    f32 length() const;
    Vec2 normalize() const;
    f32 dot(const Vec2& o) const;
    static Vec2 lerp(const Vec2& a, const Vec2& b, f32 t);
};

inline Vec2 operator*(f32 s, const Vec2& v) { return {v.x * s, v.y * s}; }

// ============================================================================
// PathPoint - bezier path control point
// ============================================================================

struct PathPoint {
    Vec2 position;
    Vec2 handle_in;
    Vec2 handle_out;
    bool corner = false;

    PathPoint() = default;
    PathPoint(Vec2 pos, Vec2 in, Vec2 out, bool corner = false)
        : position(pos), handle_in(in), handle_out(out), corner(corner) {}
};
// ============================================================================
// BezierPath - cubic bezier path
// ============================================================================

class BezierPath {
public:
    BezierPath() = default;

    void add_point(const PathPoint& pt);
    void insert_point(i32 index, const PathPoint& pt);
    void remove_point(i32 index);

    Vec2 evaluate_at(f32 t) const;
    Vec2 evaluate_segment(i32 segment, f32 t) const;

    f32 length() const;
    void bounding_box(Vec2& out_min, Vec2& out_max) const;
    bool contains_point(Vec2 p) const;

    void reverse();
    BezierPath offset_path(f32 distance) const;
    void subdivide(i32 segment, f32 t);

    i32 point_count() const { return static_cast<i32>(points_.size()); }
    i32 segment_count() const;

    const std::vector<PathPoint>& points() const { return points_; }
    std::vector<PathPoint>& points() { return points_; }

    bool is_closed() const { return is_closed_; }
    void set_closed(bool closed) { is_closed_ = closed; }

private:
    f32 segment_length(i32 seg, i32 depth = 0) const;

    std::vector<PathPoint> points_;
    bool is_closed_ = true;
};

// ============================================================================
// ShapeType
// ============================================================================

enum class ShapeType : i32 {
    Rectangle,
    Ellipse,
    Polygon,
    Star,
    CustomPath
};

// ============================================================================
// Shape - base shape
// ============================================================================

class Shape {
public:
    Shape(ShapeType type) : type_(type) {}
    virtual ~Shape() = default;

    virtual BezierPath to_path() const = 0;

    ShapeType type() const { return type_; }

    Vec2 position{0.0f, 0.0f};
    f32 rotation = 0.0f;
    Vec2 scale{1.0f, 1.0f};
    f32 opacity = 1.0f;

protected:
    ShapeType type_;
};
// ============================================================================
// RectangleShape
// ============================================================================

class RectangleShape : public Shape {
public:
    RectangleShape() : Shape(ShapeType::Rectangle) {}

    BezierPath to_path() const override;

    f32 width = 100.0f;
    f32 height = 100.0f;
    f32 corner_radius = 0.0f;
};

// ============================================================================
// EllipseShape
// ============================================================================

class EllipseShape : public Shape {
public:
    EllipseShape() : Shape(ShapeType::Ellipse) {}

    BezierPath to_path() const override;

    f32 radius_x = 50.0f;
    f32 radius_y = 50.0f;
};

// ============================================================================
// PolygonShape
// ============================================================================

class PolygonShape : public Shape {
public:
    PolygonShape() : Shape(ShapeType::Polygon) {}

    BezierPath to_path() const override;

    i32 sides = 6;
    f32 radius = 50.0f;
};

// ============================================================================
// StarShape
// ============================================================================

class StarShape : public Shape {
public:
    StarShape() : Shape(ShapeType::Star) {}

    BezierPath to_path() const override;

    i32 points_count = 5;
    f32 outer_radius = 50.0f;
    f32 inner_radius = 25.0f;
};

// ============================================================================
// PathShape
// ============================================================================

class PathShape : public Shape {
public:
    PathShape() : Shape(ShapeType::CustomPath) {}

    BezierPath to_path() const override { return path; }

    BezierPath path;
};
// ============================================================================
// BooleanOp / ShapeBoolean
// ============================================================================

enum class BooleanOp : i32 {
    Union,
    Subtract,
    Intersect,
    Exclude
};

class ShapeBoolean {
public:
    static BezierPath operate(const BezierPath& a, const BezierPath& b, BooleanOp op);
};

// ============================================================================
// FillType / GradientStop / FillStyle
// ============================================================================

enum class FillType : i32 {
    None,
    Solid,
    LinearGradient,
    RadialGradient
};

struct GradientStop {
    f32 position = 0.0f;
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    f32 a = 1.0f;

    GradientStop() = default;
    GradientStop(f32 pos, f32 r, f32 g, f32 b, f32 a = 1.0f)
        : position(pos), r(r), g(g), b(b), a(a) {}
};

struct FillStyle {
    FillType type = FillType::Solid;
    f32 color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    std::vector<GradientStop> gradient;
    Vec2 gradient_start{0.0f, 0.0f};
    Vec2 gradient_end{1.0f, 0.0f};
    f32 opacity = 1.0f;
};

// ============================================================================
// StrokeCap / StrokeJoin / StrokeStyle
// ============================================================================

enum class StrokeCap : i32 {
    Butt,
    Round,
    Square
};

enum class StrokeJoin : i32 {
    Miter,
    RoundJoin,
    Bevel
};

struct StrokeStyle {
    f32 color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    f32 width = 2.0f;
    StrokeCap cap = StrokeCap::Butt;
    StrokeJoin join = StrokeJoin::Miter;
    std::vector<f32> dash_pattern;
    f32 dash_offset = 0.0f;
    f32 opacity = 1.0f;
};
// ============================================================================
// ShapeRenderer
// ============================================================================

class ShapeRenderer {
public:
    static void fill_path(uint8_t* buffer, i32 width, i32 height,
                          const BezierPath& path, const FillStyle& style);

    static void stroke_path(uint8_t* buffer, i32 width, i32 height,
                            const BezierPath& path, const StrokeStyle& style);

    static void render_shape(uint8_t* buffer, i32 width, i32 height,
                             Shape* shape, const FillStyle& fill,
                             const StrokeStyle& stroke);

private:
    struct Edge {
        f32 x_start, y_start;
        f32 x_end, y_end;
        f32 x_current;
        f32 inv_slope;
        i32 direction;
    };

    static std::vector<Vec2> flatten_bezier(const BezierPath& path, f32 tolerance = 0.5f);
    static std::vector<Edge> build_edge_table(const std::vector<Vec2>& polygon);
    static void scanline_fill(uint8_t* buffer, i32 width, i32 height,
                              const std::vector<Edge>& edges, const FillStyle& style,
                              const BezierPath& path);
    static void sample_gradient(const FillStyle& style, Vec2 point,
                                f32& r, f32& g, f32& b, f32& a);
};

// ============================================================================
// MaskMode / Mask / MaskStack
// ============================================================================

enum class MaskMode : i32 {
    Add,
    Subtract,
    Intersect,
    Difference
};

class Mask {
public:
    Mask() = default;

    BezierPath path;
    MaskMode mode = MaskMode::Add;
    f32 opacity = 1.0f;
    f32 feather = 0.0f;
    f32 expansion = 0.0f;
    bool inverted = false;
};

class MaskStack {
public:
    MaskStack() = default;

    f32 evaluate(f32 x, f32 y) const;
    void render_mask(f32* alpha_buffer, i32 width, i32 height) const;

    std::vector<Mask> masks;

private:
    static void box_blur(f32* buffer, i32 width, i32 height, f32 radius);
    static f32 point_to_path_distance(Vec2 point, const BezierPath& path);
};

// ============================================================================
// ShapeLayerNode
// ============================================================================

class ShapeLayerNode : public Node {
public:
    ShapeLayerNode();
    ~ShapeLayerNode() override = default;

    void add_shape(std::unique_ptr<Shape> shape);
    Shape* get_shape(i32 index) const;
    i32 shape_count() const { return static_cast<i32>(shapes_.size()); }

    void render(uint8_t* buffer, i32 width, i32 height);

    FillStyle default_fill;
    StrokeStyle default_stroke;
    MaskStack masks;

    Signal<i32> on_shape_added;
    Signal<i32> on_shape_removed;

private:
    std::vector<std::unique_ptr<Shape>> shapes_;
};

} // namespace hola
