// hola/geo/layout_semantics.cpp - unit-aware layout guides, rule grids, and snapping
#include "hola/geo/layout_semantics.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace hola::geo {

namespace {

constexpr char kLayoutSemanticsDomain[] = "geo.layout_semantics";
constexpr f32 kMillimetersPerInch = 25.4f;
constexpr f32 kPointsPerInch = 72.0f;
constexpr f32 kEpsilon = 1.0e-4f;

struct SnapCandidate {
    LayoutSnapMatch match;
    i32 priority = 0;
};

Status validate_surface(const LayoutRect& surface) {
    const LayoutRect normalized = normalize_rect(surface);
    if (normalized.empty()) {
        return Status::invalid_argument("layout surface must have positive size",
                                        kLayoutSemanticsDomain);
    }
    if (!std::isfinite(normalized.x) || !std::isfinite(normalized.y) ||
        !std::isfinite(normalized.width) || !std::isfinite(normalized.height)) {
        return Status::invalid_argument("layout surface must contain finite values",
                                        kLayoutSemanticsDomain);
    }
    return {};
}

Status validate_context(const LayoutUnitContext& context) {
    if (context.dpi <= 0.0f || !std::isfinite(context.dpi)) {
        return Status::invalid_argument("layout unit context dpi must be positive",
                                        kLayoutSemanticsDomain);
    }
    if (context.zoom <= 0.0f || !std::isfinite(context.zoom)) {
        return Status::invalid_argument("layout unit context zoom must be positive",
                                        kLayoutSemanticsDomain);
    }
    return {};
}

Status validate_rule_grid_spec(const LayoutRuleGridSpec& spec) {
    if (!spec.enabled) {
        return {};
    }
    if (!std::isfinite(spec.spacing_x) || !std::isfinite(spec.spacing_y) ||
        !std::isfinite(spec.offset_x) || !std::isfinite(spec.offset_y)) {
        return Status::invalid_argument("layout rule grid values must be finite",
                                        kLayoutSemanticsDomain);
    }
    if (spec.spacing_x < 0.0f || spec.spacing_y < 0.0f) {
        return Status::invalid_argument("layout rule grid spacing must be non-negative",
                                        kLayoutSemanticsDomain);
    }
    if (spec.spacing_x <= 0.0f && spec.spacing_y <= 0.0f) {
        return Status::invalid_argument("layout rule grid must enable at least one axis",
                                        kLayoutSemanticsDomain);
    }
    if (spec.major_every_x < 0 || spec.major_every_y < 0) {
        return Status::invalid_argument("layout rule grid major cadence must be non-negative",
                                        kLayoutSemanticsDomain);
    }
    return {};
}

Status validate_guides(const std::vector<LayoutGuide>& guides) {
    for (const auto& guide : guides) {
        if (!guide.enabled) {
            continue;
        }
        if (!std::isfinite(guide.position)) {
            return Status::invalid_argument("layout guide positions must be finite",
                                            kLayoutSemanticsDomain);
        }
    }
    return {};
}

f32 to_inches(f32 value, LayoutUnit unit, const LayoutUnitContext& context) {
    switch (unit) {
    case LayoutUnit::Pixel:
        return value / context.dpi;
    case LayoutUnit::Millimeter:
        return value / kMillimetersPerInch;
    case LayoutUnit::Point:
        return value / kPointsPerInch;
    }
    return value / context.dpi;
}

f32 from_inches(f32 inches, LayoutUnit unit, const LayoutUnitContext& context) {
    switch (unit) {
    case LayoutUnit::Pixel:
        return inches * context.dpi;
    case LayoutUnit::Millimeter:
        return inches * kMillimetersPerInch;
    case LayoutUnit::Point:
        return inches * kPointsPerInch;
    }
    return inches * context.dpi;
}

f32 to_surface_units(f32 value, LayoutUnit unit, const LayoutUnitContext& context) {
    return convert_layout_units(value, unit, context.surface_unit, context);
}

void append_line_segment(Path& path,
                         LayoutGuideOrientation orientation,
                         f32 position,
                         const LayoutRect& surface) {
    if (orientation == LayoutGuideOrientation::Vertical) {
        path.move_to(position, surface.top());
        path.line_to(position, surface.bottom());
        return;
    }
    path.move_to(surface.left(), position);
    path.line_to(surface.right(), position);
}

bool nearly_equal(f32 a, f32 b) {
    return std::fabs(a - b) <= kEpsilon;
}

std::vector<std::pair<f32, i32>> resolve_axis_positions(f32 extent,
                                                        f32 spacing,
                                                        f32 offset) {
    std::vector<std::pair<f32, i32>> positions;
    if (spacing <= 0.0f) {
        return positions;
    }

    f32 wrapped_offset = std::fmod(offset, spacing);
    if (wrapped_offset < 0.0f) {
        wrapped_offset += spacing;
    }
    if (nearly_equal(wrapped_offset, spacing)) {
        wrapped_offset = 0.0f;
    }

    i32 line_index = 0;
    for (f32 position = wrapped_offset; position <= extent + kEpsilon;
         position += spacing, ++line_index) {
        f32 clamped = position;
        if (clamped < 0.0f) {
            clamped = 0.0f;
        }
        if (clamped > extent && clamped < extent + kEpsilon) {
            clamped = extent;
        }
        positions.emplace_back(clamped, line_index);
    }

    return positions;
}

template <typename Line>
void sort_axis_lines(std::vector<Line>& lines) {
    std::stable_sort(lines.begin(), lines.end(), [](const Line& lhs, const Line& rhs) {
        if (lhs.orientation != rhs.orientation) {
            return lhs.orientation == LayoutGuideOrientation::Vertical;
        }
        if (!nearly_equal(lhs.position, rhs.position)) {
            return lhs.position < rhs.position;
        }
        return false;
    });
}

void append_candidate(std::optional<SnapCandidate>& best, SnapCandidate candidate) {
    if (!best.has_value()) {
        best = std::move(candidate);
        return;
    }

    const f32 distance_delta = candidate.match.distance - best->match.distance;
    if (distance_delta < -kEpsilon) {
        best = std::move(candidate);
        return;
    }
    if (std::fabs(distance_delta) <= kEpsilon) {
        if (candidate.priority > best->priority) {
            best = std::move(candidate);
            return;
        }
        if (candidate.priority == best->priority) {
            if (candidate.match.major && !best->match.major) {
                best = std::move(candidate);
                return;
            }
            if (candidate.match.source_index < best->match.source_index) {
                best = std::move(candidate);
            }
        }
    }
}

Result<std::vector<LayoutRuleGridLine>> build_single_rule_grid_lines(const LayoutRect& surface,
                                                                     const LayoutRuleGridSpec& spec,
                                                                     i32 grid_index,
                                                                     const LayoutUnitContext& context) {
    HOLA_TRY(validate_surface(surface));
    HOLA_TRY(validate_context(context));
    HOLA_TRY(validate_rule_grid_spec(spec));

    std::vector<LayoutRuleGridLine> lines;
    if (!spec.enabled) {
        return lines;
    }

    const LayoutRect normalized = normalize_rect(surface);
    const f32 spacing_x = to_surface_units(spec.spacing_x, spec.unit, context);
    const f32 spacing_y = to_surface_units(spec.spacing_y, spec.unit, context);
    const f32 offset_x = to_surface_units(spec.offset_x, spec.unit, context);
    const f32 offset_y = to_surface_units(spec.offset_y, spec.unit, context);

    if ((spec.spacing_x > 0.0f && spacing_x <= 0.0f) ||
        (spec.spacing_y > 0.0f && spacing_y <= 0.0f)) {
        return Status::invalid_argument("layout rule grid spacing resolves to zero in surface units",
                                        kLayoutSemanticsDomain);
    }

    auto append_grid_axis = [&](LayoutGuideOrientation orientation,
                                f32 origin,
                                f32 extent,
                                f32 spacing,
                                f32 offset,
                                i32 major_every) {
        auto positions = resolve_axis_positions(extent, spacing, offset);
        for (const auto& [relative_position, line_index] : positions) {
            LayoutRuleGridLine line;
            line.orientation = orientation;
            line.position = origin + relative_position;
            line.grid_index = grid_index;
            line.line_index = line_index;
            line.major = major_every > 0 ? (line_index % major_every == 0) : false;
            lines.push_back(line);
        }

        if (!spec.include_outer_edges) {
            return;
        }

        auto ensure_edge = [&](f32 edge_position) {
            auto it = std::find_if(lines.begin(), lines.end(), [&](const LayoutRuleGridLine& line) {
                return line.orientation == orientation && nearly_equal(line.position, edge_position);
            });
            if (it != lines.end()) {
                it->major = true;
                return;
            }
            LayoutRuleGridLine edge;
            edge.orientation = orientation;
            edge.position = edge_position;
            edge.major = true;
            edge.grid_index = grid_index;
            edge.line_index = -1;
            lines.push_back(edge);
        };

        ensure_edge(origin);
        ensure_edge(origin + extent);
    };

    if (spec.spacing_x > 0.0f) {
        append_grid_axis(LayoutGuideOrientation::Vertical,
                         normalized.left(),
                         normalized.width,
                         spacing_x,
                         offset_x,
                         spec.major_every_x);
    }
    if (spec.spacing_y > 0.0f) {
        append_grid_axis(LayoutGuideOrientation::Horizontal,
                         normalized.top(),
                         normalized.height,
                         spacing_y,
                         offset_y,
                         spec.major_every_y);
    }

    sort_axis_lines(lines);
    return lines;
}

Result<std::optional<SnapCandidate>> select_axis_match(
    f32 point_value,
    LayoutGuideOrientation orientation,
    const LayoutRect& surface,
    const std::vector<LayoutRuleGridSpec>& rule_grids,
    const std::vector<LayoutGuide>& guides,
    f32 tolerance,
    const LayoutSnapOptions& options,
    const LayoutUnitContext& context) {
    std::optional<SnapCandidate> best;

    auto consider = [&](LayoutSnapSource source,
                        f32 position,
                        i32 priority,
                        bool major,
                        i32 source_index) {
        const f32 distance = std::fabs(point_value - position);
        if (distance > tolerance + kEpsilon) {
            return;
        }
        SnapCandidate candidate;
        candidate.priority = priority;
        candidate.match.source = source;
        candidate.match.orientation = orientation;
        candidate.match.position = position;
        candidate.match.distance = distance;
        candidate.match.major = major;
        candidate.match.source_index = source_index;
        append_candidate(best, std::move(candidate));
    };

    if (options.snap_to_guides) {
        const auto guide_lines = build_layout_guide_lines(surface, guides, context);
        if (!guide_lines.ok()) {
            return guide_lines.error();
        }
        for (const auto& line : guide_lines.value()) {
            if (line.orientation != orientation) {
                continue;
            }
            consider(LayoutSnapSource::Guide, line.position, 40, true, line.guide_index);
        }
    }

    if (options.snap_to_surface_edges) {
        if (orientation == LayoutGuideOrientation::Vertical) {
            consider(LayoutSnapSource::SurfaceEdge, surface.left(), 30, true, 0);
            consider(LayoutSnapSource::SurfaceEdge, surface.right(), 30, true, 1);
        } else {
            consider(LayoutSnapSource::SurfaceEdge, surface.top(), 30, true, 0);
            consider(LayoutSnapSource::SurfaceEdge, surface.bottom(), 30, true, 1);
        }
    }

    if (options.snap_to_surface_center) {
        consider(LayoutSnapSource::SurfaceCenter,
                 orientation == LayoutGuideOrientation::Vertical ? surface.center().x
                                                                 : surface.center().y,
                 20,
                 true,
                 0);
    }

    if (options.snap_to_rule_grid) {
        const auto grid_lines = build_layout_rule_grid_lines(surface, rule_grids, context);
        if (!grid_lines.ok()) {
            return grid_lines.error();
        }
        for (const auto& line : grid_lines.value()) {
            if (line.orientation != orientation) {
                continue;
            }
            consider(LayoutSnapSource::RuleGrid,
                     line.position,
                     line.major ? 11 : 10,
                     line.major,
                     line.grid_index);
        }
    }

    return best;
}

} // namespace

f32 convert_layout_units(f32 value,
                         LayoutUnit from,
                         LayoutUnit to,
                         const LayoutUnitContext& context) {
    if (from == to) {
        return value;
    }

    if (context.dpi <= 0.0f || !std::isfinite(context.dpi) || !std::isfinite(value)) {
        return value;
    }

    const f32 inches = to_inches(value, from, context);
    return from_inches(inches, to, context);
}

Result<std::vector<LayoutRuleGridLine>> build_layout_rule_grid_lines(
    const LayoutRect& surface,
    const LayoutRuleGridSpec& spec,
    const LayoutUnitContext& context) {
    return build_single_rule_grid_lines(surface, spec, 0, context);
}

Result<std::vector<LayoutRuleGridLine>> build_layout_rule_grid_lines(
    const LayoutRect& surface,
    const std::vector<LayoutRuleGridSpec>& specs,
    const LayoutUnitContext& context) {
    HOLA_TRY(validate_surface(surface));
    HOLA_TRY(validate_context(context));

    std::vector<LayoutRuleGridLine> lines;
    for (size_t i = 0; i < specs.size(); ++i) {
        const auto grid_lines =
            build_single_rule_grid_lines(surface, specs[i], static_cast<i32>(i), context);
        if (!grid_lines.ok()) {
            return grid_lines.error();
        }
        const auto& batch = grid_lines.value();
        lines.insert(lines.end(), batch.begin(), batch.end());
    }

    sort_axis_lines(lines);
    return lines;
}

Result<Path> build_layout_rule_grid_path(const LayoutRect& surface,
                                         const LayoutRuleGridSpec& spec,
                                         const LayoutUnitContext& context) {
    const auto lines = build_layout_rule_grid_lines(surface, spec, context);
    if (!lines.ok()) {
        return lines.error();
    }

    Path path;
    const LayoutRect normalized = normalize_rect(surface);
    for (const auto& line : lines.value()) {
        append_line_segment(path, line.orientation, line.position, normalized);
    }
    return path;
}

Result<Path> build_layout_rule_grid_path(const LayoutRect& surface,
                                         const std::vector<LayoutRuleGridSpec>& specs,
                                         const LayoutUnitContext& context) {
    const auto lines = build_layout_rule_grid_lines(surface, specs, context);
    if (!lines.ok()) {
        return lines.error();
    }

    Path path;
    const LayoutRect normalized = normalize_rect(surface);
    for (const auto& line : lines.value()) {
        append_line_segment(path, line.orientation, line.position, normalized);
    }
    return path;
}

Result<std::vector<LayoutGuideLine>> build_layout_guide_lines(
    const LayoutRect& surface,
    const std::vector<LayoutGuide>& guides,
    const LayoutUnitContext& context) {
    HOLA_TRY(validate_surface(surface));
    HOLA_TRY(validate_context(context));
    HOLA_TRY(validate_guides(guides));

    const LayoutRect normalized = normalize_rect(surface);
    std::vector<LayoutGuideLine> lines;
    lines.reserve(guides.size());

    for (size_t i = 0; i < guides.size(); ++i) {
        const auto& guide = guides[i];
        if (!guide.enabled) {
            continue;
        }

        LayoutGuideLine line;
        line.orientation = guide.orientation;
        line.position = (guide.orientation == LayoutGuideOrientation::Vertical
                             ? normalized.left()
                             : normalized.top()) +
                        to_surface_units(guide.position, guide.unit, context);
        line.guide_index = static_cast<i32>(i);
        lines.push_back(line);
    }

    sort_axis_lines(lines);
    return lines;
}

Result<Path> build_layout_guide_path(const LayoutRect& surface,
                                     const std::vector<LayoutGuide>& guides,
                                     const LayoutUnitContext& context) {
    const auto lines = build_layout_guide_lines(surface, guides, context);
    if (!lines.ok()) {
        return lines.error();
    }

    Path path;
    const LayoutRect normalized = normalize_rect(surface);
    for (const auto& line : lines.value()) {
        append_line_segment(path, line.orientation, line.position, normalized);
    }
    return path;
}

Result<LayoutSnapResult> snap_layout_point(
    algo::Vec2 point,
    const LayoutRect& surface,
    const std::vector<LayoutRuleGridSpec>& rule_grids,
    const std::vector<LayoutGuide>& guides,
    const LayoutSnapOptions& options,
    const LayoutUnitContext& context) {
    HOLA_TRY(validate_surface(surface));
    HOLA_TRY(validate_context(context));
    HOLA_TRY(validate_guides(guides));
    if (options.screen_tolerance < 0.0f || !std::isfinite(options.screen_tolerance)) {
        return Status::invalid_argument("layout snap tolerance must be non-negative",
                                        kLayoutSemanticsDomain);
    }

    const LayoutRect normalized = normalize_rect(surface);
    const f32 tolerance_surface_units =
        convert_layout_units(options.screen_tolerance / context.zoom,
                             LayoutUnit::Pixel,
                             context.surface_unit,
                             context);

    LayoutSnapResult result;
    result.original_point = point;
    result.snapped_point = point;

    if (options.snap_x) {
        const auto x_match = select_axis_match(point.x,
                                               LayoutGuideOrientation::Vertical,
                                               normalized,
                                               rule_grids,
                                               guides,
                                               tolerance_surface_units,
                                               options,
                                               context);
        if (!x_match.ok()) {
            return x_match.error();
        }
        if (x_match.value().has_value()) {
            result.snapped_x = true;
            result.x_match = x_match.value()->match;
            result.snapped_point.x = result.x_match.position;
        }
    }

    if (options.snap_y) {
        const auto y_match = select_axis_match(point.y,
                                               LayoutGuideOrientation::Horizontal,
                                               normalized,
                                               rule_grids,
                                               guides,
                                               tolerance_surface_units,
                                               options,
                                               context);
        if (!y_match.ok()) {
            return y_match.error();
        }
        if (y_match.value().has_value()) {
            result.snapped_y = true;
            result.y_match = y_match.value()->match;
            result.snapped_point.y = result.y_match.position;
        }
    }

    return result;
}

} // namespace hola::geo
