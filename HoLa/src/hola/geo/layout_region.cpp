// hola/geo/layout_region.cpp - publication layout geometry primitives
#include "hola/geo/layout_region.h"

#include <algorithm>

namespace hola::geo {

namespace {

constexpr char kLayoutRegionDomain[] = "geo.layout_region";

struct ResolvedGridMetrics {
    LayoutRect inner_frame;
    f32 cell_width = 0.0f;
    f32 cell_height = 0.0f;
};

Result<ResolvedGridMetrics> resolve_grid_metrics(const LayoutRect& frame,
                                                 const LayoutGridSpec& spec) {
    if (spec.columns <= 0) {
        return Status::invalid_argument("layout grid columns must be positive",
                                        kLayoutRegionDomain);
    }
    if (spec.rows <= 0) {
        return Status::invalid_argument("layout grid rows must be positive",
                                        kLayoutRegionDomain);
    }
    if (!spec.padding.valid()) {
        return Status::invalid_argument("layout grid padding must be non-negative",
                                        kLayoutRegionDomain);
    }
    if (spec.column_gutter < 0.0f || spec.row_gutter < 0.0f) {
        return Status::invalid_argument("layout grid gutters must be non-negative",
                                        kLayoutRegionDomain);
    }

    ResolvedGridMetrics metrics;
    metrics.inner_frame = inset_rect(frame, spec.padding);
    if (metrics.inner_frame.empty()) {
        return Status::invalid_argument("layout grid frame must have positive inner size",
                                        kLayoutRegionDomain);
    }

    const f32 usable_width =
        metrics.inner_frame.width - spec.column_gutter * static_cast<f32>(spec.columns - 1);
    const f32 usable_height =
        metrics.inner_frame.height - spec.row_gutter * static_cast<f32>(spec.rows - 1);
    if (usable_width <= 0.0f) {
        return Status::invalid_argument("layout grid gutters exceed available width",
                                        kLayoutRegionDomain);
    }
    if (usable_height <= 0.0f) {
        return Status::invalid_argument("layout grid gutters exceed available height",
                                        kLayoutRegionDomain);
    }

    metrics.cell_width = usable_width / static_cast<f32>(spec.columns);
    metrics.cell_height = usable_height / static_cast<f32>(spec.rows);
    if (metrics.cell_width <= 0.0f || metrics.cell_height <= 0.0f) {
        return Status::invalid_argument("layout grid cells must have positive size",
                                        kLayoutRegionDomain);
    }
    return metrics;
}

LayoutRect span_rect_from_metrics(const ResolvedGridMetrics& metrics,
                                  const LayoutGridSpec& spec,
                                  const LayoutGridSpan& span) {
    const f32 x = metrics.inner_frame.x +
                  static_cast<f32>(span.column) * (metrics.cell_width + spec.column_gutter);
    const f32 y = metrics.inner_frame.y +
                  static_cast<f32>(span.row) * (metrics.cell_height + spec.row_gutter);
    const f32 width =
        metrics.cell_width * static_cast<f32>(span.column_span) +
        spec.column_gutter * static_cast<f32>(span.column_span - 1);
    const f32 height =
        metrics.cell_height * static_cast<f32>(span.row_span) +
        spec.row_gutter * static_cast<f32>(span.row_span - 1);
    return {x, y, width, height};
}

Result<void> validate_grid_span(const LayoutGridSpec& spec, const LayoutGridSpan& span) {
    if (span.column < 0 || span.row < 0) {
        return Status::invalid_argument("layout grid span indices must be non-negative",
                                        kLayoutRegionDomain);
    }
    if (span.column_span <= 0 || span.row_span <= 0) {
        return Status::invalid_argument("layout grid span sizes must be positive",
                                        kLayoutRegionDomain);
    }
    if (span.column + span.column_span > spec.columns ||
        span.row + span.row_span > spec.rows) {
        return Status::invalid_argument("layout grid span exceeds the grid bounds",
                                        kLayoutRegionDomain);
    }
    return {};
}

} // namespace

LayoutRect LayoutBounds::bleed_box() const {
    return expand_rect(trim_box, bleed);
}

LayoutRect LayoutBounds::safe_box() const {
    return inset_rect(trim_box, safe_area);
}

LayoutRect normalize_rect(LayoutRect rect) {
    if (rect.width < 0.0f) {
        rect.x += rect.width;
        rect.width = -rect.width;
    }
    if (rect.height < 0.0f) {
        rect.y += rect.height;
        rect.height = -rect.height;
    }
    return rect;
}

LayoutRect inset_rect(const LayoutRect& rect, const LayoutInsets& insets) {
    LayoutRect normalized = normalize_rect(rect);
    LayoutRect inset{
        normalized.x + insets.left,
        normalized.y + insets.top,
        normalized.width - insets.horizontal(),
        normalized.height - insets.vertical()
    };

    if (inset.width < 0.0f) {
        inset.x += inset.width * 0.5f;
        inset.width = 0.0f;
    }
    if (inset.height < 0.0f) {
        inset.y += inset.height * 0.5f;
        inset.height = 0.0f;
    }
    return inset;
}

LayoutRect expand_rect(const LayoutRect& rect, const LayoutInsets& insets) {
    LayoutRect normalized = normalize_rect(rect);
    return {
        normalized.x - insets.left,
        normalized.y - insets.top,
        normalized.width + insets.horizontal(),
        normalized.height + insets.vertical()
    };
}

LayoutRect translate_rect(const LayoutRect& rect, algo::Vec2 delta) {
    return {rect.x + delta.x, rect.y + delta.y, rect.width, rect.height};
}

LayoutRect union_rect(const LayoutRect& a, const LayoutRect& b) {
    LayoutRect lhs = normalize_rect(a);
    LayoutRect rhs = normalize_rect(b);

    if (lhs.empty()) return rhs;
    if (rhs.empty()) return lhs;

    const f32 min_x = std::min(lhs.left(), rhs.left());
    const f32 min_y = std::min(lhs.top(), rhs.top());
    const f32 max_x = std::max(lhs.right(), rhs.right());
    const f32 max_y = std::max(lhs.bottom(), rhs.bottom());
    return {min_x, min_y, max_x - min_x, max_y - min_y};
}

LayoutRect intersect_rect(const LayoutRect& a, const LayoutRect& b) {
    LayoutRect lhs = normalize_rect(a);
    LayoutRect rhs = normalize_rect(b);

    const f32 min_x = std::max(lhs.left(), rhs.left());
    const f32 min_y = std::max(lhs.top(), rhs.top());
    const f32 max_x = std::min(lhs.right(), rhs.right());
    const f32 max_y = std::min(lhs.bottom(), rhs.bottom());
    if (max_x <= min_x || max_y <= min_y) {
        return {};
    }
    return {min_x, min_y, max_x - min_x, max_y - min_y};
}

LayoutBounds make_layout_bounds(const LayoutRect& trim_box,
                                const LayoutInsets& bleed,
                                const LayoutInsets& safe_area) {
    return {normalize_rect(trim_box), bleed, safe_area};
}

LayoutRect content_extent(const std::vector<LayoutRect>& rects) {
    LayoutRect extent{};
    bool has_extent = false;

    for (const LayoutRect& rect : rects) {
        LayoutRect normalized = normalize_rect(rect);
        if (normalized.empty()) {
            continue;
        }

        if (!has_extent) {
            extent = normalized;
            has_extent = true;
        } else {
            extent = union_rect(extent, normalized);
        }
    }

    return has_extent ? extent : LayoutRect{};
}

LayoutRect layout_surface_rect(const LayoutBounds& bounds, LayoutSurfaceArea area) {
    switch (area) {
    case LayoutSurfaceArea::TrimBox:
        return normalize_rect(bounds.trim_box);
    case LayoutSurfaceArea::SafeBox:
        return bounds.safe_box();
    case LayoutSurfaceArea::BleedBox:
        return bounds.bleed_box();
    }
    return normalize_rect(bounds.trim_box);
}

Result<LayoutRect> layout_grid_span_rect(const LayoutRect& frame,
                                         const LayoutGridSpec& spec,
                                         const LayoutGridSpan& span) {
    HOLA_TRY(validate_grid_span(spec, span));
    const auto metrics = resolve_grid_metrics(frame, spec);
    if (!metrics.ok()) {
        return metrics.error();
    }
    return span_rect_from_metrics(metrics.value(), spec, span);
}

Result<std::vector<LayoutGridCell>> build_layout_grid(const LayoutRect& frame,
                                                      const LayoutGridSpec& spec) {
    const auto metrics = resolve_grid_metrics(frame, spec);
    if (!metrics.ok()) {
        return metrics.error();
    }

    std::vector<LayoutGridCell> cells;
    cells.reserve(static_cast<size_t>(spec.columns) * static_cast<size_t>(spec.rows));

    auto append_cell = [&](i32 column, i32 row) {
        LayoutGridSpan span;
        span.column = column;
        span.row = row;
        cells.push_back({column, row, span_rect_from_metrics(metrics.value(), spec, span)});
    };

    if (spec.traversal == LayoutTraversal::ColumnMajor) {
        for (i32 column = 0; column < spec.columns; ++column) {
            for (i32 row = 0; row < spec.rows; ++row) {
                append_cell(column, row);
            }
        }
    } else {
        for (i32 row = 0; row < spec.rows; ++row) {
            for (i32 column = 0; column < spec.columns; ++column) {
                append_cell(column, row);
            }
        }
    }

    return cells;
}

Result<std::vector<LayoutRect>> build_layout_columns(const LayoutRect& frame,
                                                     i32 column_count,
                                                     f32 gutter,
                                                     const LayoutInsets& padding) {
    LayoutGridSpec spec;
    spec.columns = column_count;
    spec.rows = 1;
    spec.column_gutter = gutter;
    spec.padding = padding;
    spec.traversal = LayoutTraversal::ColumnMajor;

    auto cells = build_layout_grid(frame, spec);
    if (!cells.ok()) {
        return cells.error();
    }

    std::vector<LayoutRect> columns;
    columns.reserve(cells.value().size());
    for (const auto& cell : cells.value()) {
        columns.push_back(cell.frame);
    }
    return columns;
}

Result<std::vector<LayoutRect>> build_layout_rows(const LayoutRect& frame,
                                                  i32 row_count,
                                                  f32 gutter,
                                                  const LayoutInsets& padding) {
    LayoutGridSpec spec;
    spec.columns = 1;
    spec.rows = row_count;
    spec.row_gutter = gutter;
    spec.padding = padding;
    spec.traversal = LayoutTraversal::RowMajor;

    auto cells = build_layout_grid(frame, spec);
    if (!cells.ok()) {
        return cells.error();
    }

    std::vector<LayoutRect> rows;
    rows.reserve(cells.value().size());
    for (const auto& cell : cells.value()) {
        rows.push_back(cell.frame);
    }
    return rows;
}

Result<std::vector<LayoutRect>> build_layout_columns(const LayoutBounds& bounds,
                                                     i32 column_count,
                                                     f32 gutter,
                                                     LayoutSurfaceArea area,
                                                     const LayoutInsets& padding) {
    return build_layout_columns(layout_surface_rect(bounds, area), column_count, gutter, padding);
}

Result<std::vector<LayoutRect>> build_layout_rows(const LayoutBounds& bounds,
                                                  i32 row_count,
                                                  f32 gutter,
                                                  LayoutSurfaceArea area,
                                                  const LayoutInsets& padding) {
    return build_layout_rows(layout_surface_rect(bounds, area), row_count, gutter, padding);
}

bool contains_point(const LayoutRect& rect, algo::Vec2 point) {
    LayoutRect normalized = normalize_rect(rect);
    if (normalized.empty()) {
        return false;
    }
    return point.x >= normalized.left() && point.x <= normalized.right() &&
           point.y >= normalized.top() && point.y <= normalized.bottom();
}

bool contains_rect(const LayoutRect& outer, const LayoutRect& inner) {
    LayoutRect normalized_outer = normalize_rect(outer);
    LayoutRect normalized_inner = normalize_rect(inner);

    if (normalized_inner.empty()) {
        return true;
    }
    if (normalized_outer.empty()) {
        return false;
    }

    return normalized_inner.left() >= normalized_outer.left() &&
           normalized_inner.top() >= normalized_outer.top() &&
           normalized_inner.right() <= normalized_outer.right() &&
           normalized_inner.bottom() <= normalized_outer.bottom();
}

bool intersects(const LayoutRect& a, const LayoutRect& b) {
    return !intersect_rect(a, b).empty();
}

Path rect_path(const LayoutRect& rect) {
    LayoutRect normalized = normalize_rect(rect);
    return Path::rect(normalized.x, normalized.y, normalized.width, normalized.height);
}

Path rounded_rect_path(const LayoutRect& rect, f32 radius) {
    LayoutRect normalized = normalize_rect(rect);
    return Path::rounded_rect(normalized.x, normalized.y, normalized.width, normalized.height, radius);
}

} // namespace hola::geo
