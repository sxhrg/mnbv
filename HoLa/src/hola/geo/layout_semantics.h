// hola/geo/layout_semantics.h - unit-aware layout guides, rule grids, and snapping
#pragma once

#include "hola/geo/layout_region.h"

#include <vector>

namespace hola::geo {

enum class LayoutGuideOrientation : u8 {
    Vertical = 0,
    Horizontal,
};

struct LayoutUnitContext {
    LayoutUnit surface_unit = LayoutUnit::Pixel;
    f32 dpi = 96.0f;
    f32 zoom = 1.0f;
};

struct LayoutRuleGridSpec {
    bool enabled = true;
    LayoutUnit unit = LayoutUnit::Pixel;
    f32 spacing_x = 0.0f;
    f32 spacing_y = 0.0f;
    f32 offset_x = 0.0f;
    f32 offset_y = 0.0f;
    i32 major_every_x = 0;
    i32 major_every_y = 0;
    bool include_outer_edges = false;

    bool has_active_axis() const {
        return enabled && (spacing_x > 0.0f || spacing_y > 0.0f);
    }
};

// Guide positions are expressed relative to the surface origin in the chosen unit system.
struct LayoutGuide {
    LayoutGuideOrientation orientation = LayoutGuideOrientation::Vertical;
    LayoutUnit unit = LayoutUnit::Pixel;
    f32 position = 0.0f;
    bool enabled = true;
};

struct LayoutRuleGridLine {
    LayoutGuideOrientation orientation = LayoutGuideOrientation::Vertical;
    f32 position = 0.0f;
    i32 grid_index = 0;
    i32 line_index = 0;
    bool major = false;
};

struct LayoutGuideLine {
    LayoutGuideOrientation orientation = LayoutGuideOrientation::Vertical;
    f32 position = 0.0f;
    i32 guide_index = 0;
};

enum class LayoutSnapSource : u8 {
    None = 0,
    Guide,
    SurfaceEdge,
    SurfaceCenter,
    RuleGrid,
};

struct LayoutSnapMatch {
    LayoutSnapSource source = LayoutSnapSource::None;
    LayoutGuideOrientation orientation = LayoutGuideOrientation::Vertical;
    f32 position = 0.0f;
    f32 distance = 0.0f;
    bool major = false;
    i32 source_index = -1;

    bool valid() const { return source != LayoutSnapSource::None; }
};

struct LayoutSnapOptions {
    bool snap_x = true;
    bool snap_y = true;
    bool snap_to_guides = true;
    bool snap_to_surface_edges = true;
    bool snap_to_surface_center = true;
    bool snap_to_rule_grid = true;
    f32 screen_tolerance = 6.0f;
};

struct LayoutSnapResult {
    algo::Vec2 original_point{0.0f, 0.0f};
    algo::Vec2 snapped_point{0.0f, 0.0f};
    bool snapped_x = false;
    bool snapped_y = false;
    LayoutSnapMatch x_match;
    LayoutSnapMatch y_match;

    bool snapped() const { return snapped_x || snapped_y; }
};

f32 convert_layout_units(f32 value,
                         LayoutUnit from,
                         LayoutUnit to,
                         const LayoutUnitContext& context);

Result<std::vector<LayoutRuleGridLine>> build_layout_rule_grid_lines(
    const LayoutRect& surface,
    const LayoutRuleGridSpec& spec,
    const LayoutUnitContext& context);

Result<std::vector<LayoutRuleGridLine>> build_layout_rule_grid_lines(
    const LayoutRect& surface,
    const std::vector<LayoutRuleGridSpec>& specs,
    const LayoutUnitContext& context);

Result<Path> build_layout_rule_grid_path(const LayoutRect& surface,
                                         const LayoutRuleGridSpec& spec,
                                         const LayoutUnitContext& context);

Result<Path> build_layout_rule_grid_path(const LayoutRect& surface,
                                         const std::vector<LayoutRuleGridSpec>& specs,
                                         const LayoutUnitContext& context);

Result<std::vector<LayoutGuideLine>> build_layout_guide_lines(
    const LayoutRect& surface,
    const std::vector<LayoutGuide>& guides,
    const LayoutUnitContext& context);

Result<Path> build_layout_guide_path(const LayoutRect& surface,
                                     const std::vector<LayoutGuide>& guides,
                                     const LayoutUnitContext& context);

Result<LayoutSnapResult> snap_layout_point(
    algo::Vec2 point,
    const LayoutRect& surface,
    const std::vector<LayoutRuleGridSpec>& rule_grids,
    const std::vector<LayoutGuide>& guides,
    const LayoutSnapOptions& options,
    const LayoutUnitContext& context);

} // namespace hola::geo
