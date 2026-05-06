// hola/geo/layout_region.h - publication layout geometry primitives
#pragma once

#include "hola/algo/vec.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/geo/path.h"

#include <vector>

namespace hola::geo {

enum class LayoutUnit : u8 {
    Pixel = 0,
    Millimeter,
    Point,
};

enum class LayoutSurfaceArea : u8 {
    TrimBox = 0,
    SafeBox,
    BleedBox,
};

enum class LayoutTraversal : u8 {
    RowMajor = 0,
    ColumnMajor,
};

struct LayoutInsets {
    f32 left = 0.0f;
    f32 top = 0.0f;
    f32 right = 0.0f;
    f32 bottom = 0.0f;

    static constexpr LayoutInsets uniform(f32 value) {
        return {value, value, value, value};
    }

    constexpr bool empty() const {
        return left == 0.0f && top == 0.0f && right == 0.0f && bottom == 0.0f;
    }

    constexpr bool valid() const {
        return left >= 0.0f && top >= 0.0f && right >= 0.0f && bottom >= 0.0f;
    }

    constexpr f32 horizontal() const { return left + right; }
    constexpr f32 vertical() const { return top + bottom; }
};

struct LayoutRect {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 width = 0.0f;
    f32 height = 0.0f;

    constexpr bool empty() const { return width <= 0.0f || height <= 0.0f; }

    constexpr f32 left() const { return x; }
    constexpr f32 top() const { return y; }
    constexpr f32 right() const { return x + width; }
    constexpr f32 bottom() const { return y + height; }

    constexpr algo::Vec2 origin() const { return {x, y}; }
    constexpr algo::Vec2 size() const { return {width, height}; }
    constexpr algo::Vec2 center() const { return {x + width * 0.5f, y + height * 0.5f}; }
};

struct LayoutBounds {
    LayoutRect trim_box;
    LayoutInsets bleed;
    LayoutInsets safe_area;

    LayoutRect bleed_box() const;
    LayoutRect safe_box() const;
};

struct LayoutGridSpec {
    i32 columns = 1;
    i32 rows = 1;
    f32 column_gutter = 0.0f;
    f32 row_gutter = 0.0f;
    LayoutInsets padding;
    LayoutTraversal traversal = LayoutTraversal::RowMajor;
};

struct LayoutGridCell {
    i32 column = 0;
    i32 row = 0;
    LayoutRect frame;
};

struct LayoutGridSpan {
    i32 column = 0;
    i32 row = 0;
    i32 column_span = 1;
    i32 row_span = 1;
};

LayoutRect normalize_rect(LayoutRect rect);
LayoutRect inset_rect(const LayoutRect& rect, const LayoutInsets& insets);
LayoutRect expand_rect(const LayoutRect& rect, const LayoutInsets& insets);
LayoutRect translate_rect(const LayoutRect& rect, algo::Vec2 delta);
LayoutRect union_rect(const LayoutRect& a, const LayoutRect& b);
LayoutRect intersect_rect(const LayoutRect& a, const LayoutRect& b);
LayoutBounds make_layout_bounds(const LayoutRect& trim_box,
                                const LayoutInsets& bleed = {},
                                const LayoutInsets& safe_area = {});
LayoutRect content_extent(const std::vector<LayoutRect>& rects);
LayoutRect layout_surface_rect(const LayoutBounds& bounds,
                               LayoutSurfaceArea area = LayoutSurfaceArea::TrimBox);

Result<LayoutRect> layout_grid_span_rect(const LayoutRect& frame,
                                         const LayoutGridSpec& spec,
                                         const LayoutGridSpan& span);
Result<std::vector<LayoutGridCell>> build_layout_grid(const LayoutRect& frame,
                                                      const LayoutGridSpec& spec);
Result<std::vector<LayoutRect>> build_layout_columns(const LayoutRect& frame,
                                                     i32 column_count,
                                                     f32 gutter = 0.0f,
                                                     const LayoutInsets& padding = {});
Result<std::vector<LayoutRect>> build_layout_rows(const LayoutRect& frame,
                                                  i32 row_count,
                                                  f32 gutter = 0.0f,
                                                  const LayoutInsets& padding = {});
Result<std::vector<LayoutRect>> build_layout_columns(const LayoutBounds& bounds,
                                                     i32 column_count,
                                                     f32 gutter = 0.0f,
                                                     LayoutSurfaceArea area = LayoutSurfaceArea::SafeBox,
                                                     const LayoutInsets& padding = {});
Result<std::vector<LayoutRect>> build_layout_rows(const LayoutBounds& bounds,
                                                  i32 row_count,
                                                  f32 gutter = 0.0f,
                                                  LayoutSurfaceArea area = LayoutSurfaceArea::SafeBox,
                                                  const LayoutInsets& padding = {});

bool contains_point(const LayoutRect& rect, algo::Vec2 point);
bool contains_rect(const LayoutRect& outer, const LayoutRect& inner);
bool intersects(const LayoutRect& a, const LayoutRect& b);

Path rect_path(const LayoutRect& rect);
Path rounded_rect_path(const LayoutRect& rect, f32 radius);

} // namespace hola::geo
