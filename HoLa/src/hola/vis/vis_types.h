// hola/vis/vis_types.h - 可视化模块基础类型定义
#pragma once

#include "hola/core/types.h"
#include "hola/core/handle.h"

#include <algorithm>
#include <cmath>

namespace hola::vis {

// ---- VisId: 可视化对象句柄 ----
struct VisTag {};
using VisId = hola::Handle<VisTag>;

// ---- Size2D ----
struct Size2D {
    f64 width  = 0.0;
    f64 height = 0.0;

    bool is_empty() const { return width <= 0.0 || height <= 0.0; }
    f64  area()     const { return width * height; }

    bool operator==(const Size2D&) const = default;
};

// ---- Point2D ----
struct Point2D {
    f64 x = 0.0;
    f64 y = 0.0;

    Point2D operator+(const Point2D& o) const { return {x + o.x, y + o.y}; }
    Point2D operator-(const Point2D& o) const { return {x - o.x, y - o.y}; }
    Point2D operator*(f64 s)            const { return {x * s,   y * s};   }
    Point2D operator/(f64 s)            const { return {x / s,   y / s};   }

    Point2D& operator+=(const Point2D& o) { x += o.x; y += o.y; return *this; }
    Point2D& operator-=(const Point2D& o) { x -= o.x; y -= o.y; return *this; }
    Point2D& operator*=(f64 s)            { x *= s;   y *= s;   return *this; }

    f64 dot(const Point2D& o)  const { return x * o.x + y * o.y; }
    f64 length()               const { return std::sqrt(x * x + y * y); }
    f64 length_sq()            const { return x * x + y * y; }
    f64 distance(const Point2D& o) const {
        f64 dx = x - o.x, dy = y - o.y;
        return std::sqrt(dx * dx + dy * dy);
    }
    Point2D normalized() const {
        f64 len = length();
        return len > 0.0 ? Point2D{x / len, y / len} : Point2D{0.0, 0.0};
    }

    bool operator==(const Point2D&) const = default;
};

inline Point2D operator*(f64 s, const Point2D& p) { return p * s; }

// ---- Rect2D ----
struct Rect2D {
    f64 x      = 0.0;
    f64 y      = 0.0;
    f64 width  = 0.0;
    f64 height = 0.0;

    f64 left()   const { return x; }
    f64 right()  const { return x + width; }
    f64 top()    const { return y; }
    f64 bottom() const { return y + height; }

    Point2D top_left()     const { return {x,         y};          }
    Point2D top_right()    const { return {x + width,  y};          }
    Point2D bottom_left()  const { return {x,          y + height}; }
    Point2D bottom_right() const { return {x + width,  y + height}; }
    Point2D center()       const { return {x + width * 0.5, y + height * 0.5}; }
    Size2D  size()         const { return {width, height}; }

    bool is_empty() const { return width <= 0.0 || height <= 0.0; }
    f64  area()     const { return width * height; }

    bool contains(f64 px, f64 py) const {
        return px >= x && px <= x + width && py >= y && py <= y + height;
    }
    bool contains(const Point2D& p) const { return contains(p.x, p.y); }
    bool contains(const Rect2D& r)  const {
        return r.x >= x && r.y >= y &&
               r.x + r.width  <= x + width &&
               r.y + r.height <= y + height;
    }

    bool intersects(const Rect2D& r) const {
        return x < r.x + r.width  && x + width  > r.x &&
               y < r.y + r.height && y + height > r.y;
    }

    Rect2D intersected(const Rect2D& r) const {
        f64 nx = std::max(x, r.x);
        f64 ny = std::max(y, r.y);
        f64 nw = std::min(x + width,  r.x + r.width)  - nx;
        f64 nh = std::min(y + height, r.y + r.height) - ny;
        if (nw <= 0.0 || nh <= 0.0) return {0, 0, 0, 0};
        return {nx, ny, nw, nh};
    }

    Rect2D united(const Rect2D& r) const {
        if (is_empty()) return r;
        if (r.is_empty()) return *this;
        f64 nx = std::min(x, r.x);
        f64 ny = std::min(y, r.y);
        f64 nw = std::max(x + width,  r.x + r.width)  - nx;
        f64 nh = std::max(y + height, r.y + r.height) - ny;
        return {nx, ny, nw, nh};
    }

    Rect2D expanded(f64 dx, f64 dy) const {
        return {x - dx, y - dy, width + 2.0 * dx, height + 2.0 * dy};
    }
    Rect2D expanded(f64 d) const { return expanded(d, d); }

    Rect2D translated(f64 dx, f64 dy) const { return {x + dx, y + dy, width, height}; }
    Rect2D translated(const Point2D& d) const { return translated(d.x, d.y); }

    bool operator==(const Rect2D&) const = default;
};

// ---- Range1D ----
struct Range1D {
    f64 min = 0.0;
    f64 max = 1.0;

    f64  length()  const { return max - min; }
    bool is_empty() const { return max <= min; }
    f64  center()  const { return (min + max) * 0.5; }

    bool contains(f64 v) const { return v >= min && v <= max; }

    f64 clamp(f64 v) const {
        return v < min ? min : (v > max ? max : v);
    }

    // normalize v to [0,1] within this range
    f64 normalize(f64 v) const {
        f64 len = length();
        return len > 0.0 ? (v - min) / len : 0.0;
    }

    // map t in [0,1] to value in [min,max]
    f64 map(f64 t) const { return min + t * length(); }

    Range1D expand(f64 v) const {
        return {std::min(min, v), std::max(max, v)};
    }

    Range1D expanded(f64 margin) const {
        return {min - margin, max + margin};
    }

    Range1D united(const Range1D& r) const {
        return {std::min(min, r.min), std::max(max, r.max)};
    }

    bool intersects(const Range1D& r) const { return min < r.max && max > r.min; }

    bool operator==(const Range1D&) const = default;
};

// ---- Margins ----
struct Margins {
    f64 top    = 0.0;
    f64 right  = 0.0;
    f64 bottom = 0.0;
    f64 left   = 0.0;

    static Margins uniform(f64 v) { return {v, v, v, v}; }
    static Margins symmetric(f64 h, f64 v) { return {v, h, v, h}; }

    f64 horizontal() const { return left + right; }
    f64 vertical()   const { return top + bottom; }

    Rect2D apply(const Rect2D& r) const {
        return {r.x + left, r.y + top,
                r.width  - left - right,
                r.height - top  - bottom};
    }

    bool operator==(const Margins&) const = default;
};

// ---- 坐标系 ----
enum class CoordSystem {
    Cartesian,
    Polar,
    LogX,
    LogY,
    LogLog,
    Custom
};

// ---- 刻度类型 ----
enum class ScaleType {
    Linear,
    Log10,
    Log2,
    Ln,
    Symlog,
    Logit,
    Power,
    Custom
};

// ---- 坐标轴位置 ----
enum class AxisPosition {
    Left,
    Right,
    Top,
    Bottom,
    Center
};

// ---- 图例位置 ----
enum class LegendPosition {
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
    Outside,
    Custom
};

// ---- 图表类型 ----
enum class PlotType {
    Line,
    Scatter,
    Bar,
    Histogram,
    Area,
    Step,
    Stem,
    ErrorBar,
    BoxPlot,
    Violin,
    Heatmap,
    Contour,
    ContourFilled,
    Pie,
    Donut,
    Polar,
    PolarBar,
    Quiver,
    StreamLine,
    Bubble,
    Waterfall,
    Radar,
    Candlestick,
    OHLC,
    Sankey,
    Treemap,
    Sunburst,
    Parallel,
    Custom
};

// ---- 线型 ----
enum class LineStyle {
    Solid,
    Dash,
    Dot,
    DashDot,
    DashDotDot,
    None
};

// ---- 标记形状 ----
enum class MarkerShape {
    None,
    Circle,
    Square,
    Diamond,
    Triangle,
    TriangleDown,
    TriangleLeft,
    TriangleRight,
    Cross,
    Plus,
    Star,
    Pentagon,
    Hexagon,
    Octagon,
    Custom
};

// ---- 填充模式 ----
enum class FillMode {
    None,
    Solid,
    HatchHorizontal,
    HatchVertical,
    HatchForwardDiag,
    HatchBackDiag,
    HatchCross,
    HatchDiagCross,
    Gradient
};

// ---- 文本水平对齐 ----
enum class TextHAlign {
    Left,
    Center,
    Right
};

// ---- 文本垂直对齐 ----
enum class TextVAlign {
    Top,
    Middle,
    Bottom,
    Baseline
};

// ---- 字体粗细 ----
enum class FontWeight : i32 {
    Thin      = 100,
    Light     = 300,
    Regular   = 400,
    Medium    = 500,
    SemiBold  = 600,
    Bold      = 700,
    ExtraBold = 800,
    Black     = 900
};

// ---- 刻度方向 ----
enum class TickDirection {
    Inside,
    Outside,
    Both
};

// ---- 网格线类型 ----
enum class GridStyle {
    None,
    Major,
    Minor,
    Both
};

// ---- 插值方式 ----
enum class InterpolationMode {
    Linear,
    CubicSpline,
    MonotoneCubic,
    Bezier,
    CatmullRom,
    BSpline,
    Step,
    StepBefore,
    StepAfter,
    None
};

// ---- 二维仿射变换 ----
struct Transform2D {
    f64 scale_x  = 1.0;
    f64 scale_y  = 1.0;
    f64 offset_x = 0.0;
    f64 offset_y = 0.0;
    f64 rotation = 0.0;  // 弧度

    Point2D apply(const Point2D& p) const {
        f64 c = std::cos(rotation), s = std::sin(rotation);
        f64 sx = p.x * scale_x, sy = p.y * scale_y;
        return {sx * c - sy * s + offset_x,
                sx * s + sy * c + offset_y};
    }

    Point2D apply_inverse(const Point2D& p) const {
        f64 c = std::cos(-rotation), s = std::sin(-rotation);
        f64 dx = p.x - offset_x, dy = p.y - offset_y;
        f64 rx = dx * c - dy * s, ry = dx * s + dy * c;
        f64 inv_sx = (std::abs(scale_x) > 1e-15) ? 1.0 / scale_x : 0.0;
        f64 inv_sy = (std::abs(scale_y) > 1e-15) ? 1.0 / scale_y : 0.0;
        return {rx * inv_sx, ry * inv_sy};
    }

    static Transform2D identity() { return {}; }
    static Transform2D translation(f64 dx, f64 dy) {
        Transform2D t; t.offset_x = dx; t.offset_y = dy; return t;
    }
    static Transform2D scaling(f64 sx, f64 sy) {
        Transform2D t; t.scale_x = sx; t.scale_y = sy; return t;
    }
};

} // namespace hola::vis
